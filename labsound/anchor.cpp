/* keeping nodes alive in their context, and sweeping them */
#include "common.hpp"

namespace lsjs {

#ifndef QUICKJS_NG
/* reference count of an object, wherever this QuickJS keeps it
 *
 * ```c
 * js_refcount_of(JS_VALUE_GET_PTR(v), 0); // header at ptr - 4 (__js_rc) or at ptr (vanilla)
 * ```
 */
template <class P>
static auto
js_refcount_of(P ptr, int) -> decltype(__js_rc(ptr)->ref_count) {
  return __js_rc(ptr)->ref_count;
}

template <class P>
static int
js_refcount_of(P ptr, long) {
  return static_cast<JSRefCountHeader*>(ptr)->ref_count;
}
#endif

/* The anchor array is the only thing keeping a node alive once JS drops its references, so short-lived voices(a note's
   oscillators and gains) would pile up for the life of the context. A node can be released once JS can no longer reach
   it(the array holds its last reference) AND the graph no longer needs it:
   - a scheduled source that has stopped is silent, so it is cut from the graph;
   - any other node with no connected inputs or params only produces silence, so it is cut too, which lets a stopped
     voice's gain chain follow its oscillators in the next pass of the loop.
   Nodes are only ever cut from the graph while nothing in JS can reach them, and the graph edges hold raw node
   pointers, so the edges are removed under the render and graph locks before the wrappers are freed. */
static void
sweep_anchored_nodes(JSContext* ctx, JSValueConst ac_jsval, JSValueConst arr, uint32_t len) {
  AudioContextPtr* sac;
  if(!(sac = qjsx::opaque<AudioContextPtr>(ac_jsval, js_audiocontext_class_id)))
    return;
  AudioContextPtr ac = *sac;

  std::vector<JSValue> vals(len);
  std::vector<char> dead(len, 0);

  qjsx::iterator it{ ctx, arr }, end{};
  std::copy(it, end, vals.begin());

  /*for(uint32_t i = 0; i < len; i++)
    vals[i] = JS_GetPropertyUint32(ctx, arr, i);*/

  /* The array's reference plus the one just taken above. */
  /* quickjs-ng keeps the reference count in its allocator header, not behind the object: not readable, so every node
   * counts as reachable and none is swept (nodes stay anchored until the context goes) */
  auto reachable_from_js = [](JSValueConst v) {
#ifdef QUICKJS_NG
    (void)v;
    return true;
#else
    return JS_IsObject(v) && js_refcount_of(JS_VALUE_GET_PTR(v), 0) > 2;
#endif
  };

  {
    lab::ContextRenderLock rLock(ac.get(), "AudioContext.sweepNodes");
    /* Apply queued connects first, or a node about to be connected would look orphaned. */
    ac->handlePreRenderTasks(rLock);
    lab::ContextGraphLock gLock(ac.get(), "AudioContext.sweepNodes");

    bool changed;
    do {
      changed = false;
      for(uint32_t i = 0; i < len; i++) {
        if(dead[i] || reachable_from_js(vals[i]))
          continue;
        JsAudioNode* w;
        if(!(w = any_audio_node(vals[i])) || !w->node)
          continue;
        const auto& nd = w->node;

        bool releasable = true;
        if(nd->isScheduledNode()) {
          auto st = nd->schedulingState();
          /* A stopped node is no longer pulled by the engine, so it can sit in STOPPING forever; past its stop time it is
           * silent. */
          bool past_stop = st == lab::SchedulingState::STOPPING &&
                           SchedulerAccess::stop_seconds(static_cast<lab::AudioScheduledSourceNode&>(*nd)) < ac->currentTime();
          /* a played out buffer source is UNSCHEDULED, but PLAYING in an engine without the patch; its cursor
           * is -1 in every quantum that renders nothing, and a started source renders in the quantum it starts */
          auto* sampled = dynamic_cast<lab::SampledAudioNode*>(nd.get());
          bool played_out = sampled && st == lab::SchedulingState::PLAYING && sampled->getCursor() < 0;
          releasable = st == lab::SchedulingState::UNSCHEDULED || st == lab::SchedulingState::FINISHED || past_stop || played_out;
        } else {
          for(int k = 0; k < nd->numberOfInputs() && releasable; k++) {
            std::shared_ptr<lab::AudioNodeInput> in;

            if((in = nd->input(k)) && in->numberOfConnections() > 0)
              releasable = false;
          }
          for(const auto& p : nd->params()) {
            if(p && p->numberOfConnections() > 0)
              releasable = false;
          }
        }
        if(!releasable)
          continue;

        for(int k = 0; k < nd->numberOfOutputs(); k++) {
          auto out = nd->output(k);
          if(out)
            lab::AudioNodeOutput::disconnectAll(gLock, out);
        }
        dead[i] = 1;
        changed = true;
      }
    } while(changed);
  }

  JSValue kept = JS_NewArray(ctx);
  uint32_t n = 0;
  for(uint32_t i = 0; i < len; i++)
    if(!dead[i])
      JS_SetPropertyUint32(ctx, kept, n++, JS_DupValue(ctx, vals[i]));
  JS_SetPropertyStr(ctx, ac_jsval, "__nodes", kept);
  /* Freeing the last references here runs the finalizers, outside the locks. */
  for(uint32_t i = 0; i < len; i++)
    JS_FreeValue(ctx, vals[i]);
}

// Anchor a node JS object into a hidden "__nodes" array on its AudioContext
// AND give the node a JS-level "context" back-reference. lab's graph holds
// raw back-pointers to nodes, so letting QuickJS finalize a node wrapper
// while audio is still rendering corrupts the graph. The cycle node→context→
// __nodes→node is fine -QuickJS's cycle collector handles it, and as long
// as anything from the outside reaches one node, the whole graph stays live.
void
anchor_node_in_context(JSContext* ctx, JSValueConst ac_jsval, JSValueConst node_jsval) {
  if(JS_IsUndefined(ac_jsval) || !JS_IsObject(ac_jsval))
    return;

  JS_SetPropertyStr(ctx, node_jsval, "context", JS_DupValue(ctx, ac_jsval));

  /* the engine starts a node at its output channel count (1), Web Audio
     at 2 */
  JsAudioNode* node;
  if((node = any_audio_node(node_jsval)) && NodeAccess::channel_count(*node->node) == 1 &&
     node->node->channelCountMode() == lab::ChannelCountMode::Max) {
    lab::ContextGraphLock gLock(node->ctx.get(), "AudioNode.channelCount");
    node->node->setChannelCount(gLock, 2);
  }

  JSValue arr;
  if(JS_IsUndefined(arr = JS_GetPropertyStr(ctx, ac_jsval, "__nodes")) || JS_IsException(arr)) {
    JS_FreeValue(ctx, arr);
    arr = JS_NewArray(ctx);
    JS_SetPropertyStr(ctx, ac_jsval, "__nodes", JS_DupValue(ctx, arr));
  }

  int64_t len = js_array_length(ctx, arr);

  /* Sweeping before the append keeps the node being created out of the sweep; the threshold doubles as a floor so a
     long-lived graph is not rescanned on every creation. */
  JSValue next_v = JS_GetPropertyStr(ctx, ac_jsval, "__nextSweep");
  uint32_t next = 64;
  if(JS_IsNumber(next_v))
    JS_ToUint32(ctx, &next, next_v);
  JS_FreeValue(ctx, next_v);
  if(len >= next) {
    sweep_anchored_nodes(ctx, ac_jsval, arr, len);
    JS_FreeValue(ctx, arr);
    arr = JS_GetPropertyStr(ctx, ac_jsval, "__nodes");
    len = js_array_length(ctx, arr);
    JS_SetPropertyStr(ctx, ac_jsval, "__nextSweep", JS_NewUint32(ctx, len + 64));
  }

  JS_SetPropertyUint32(ctx, arr, len, JS_DupValue(ctx, node_jsval));
  JS_FreeValue(ctx, arr);
}

} // namespace lsjs
