/* offline rendering, suspend, resume and close */
#include "common.hpp"

namespace lsjs {

static JSValue
resolved_promise(JSContext* ctx) {
  JSValue resolving[2], undef = JS_UNDEFINED;
  JSValue promise = JS_NewPromiseCapability(ctx, resolving);
  JS_FreeValue(ctx, JS_Call(ctx, resolving[0], JS_UNDEFINED, 1, &undef));
  JS_FreeValue(ctx, resolving[0]);
  JS_FreeValue(ctx, resolving[1]);
  return promise;
}

/* OfflineAudioContext rendering: startRendering() renders quantum by quantum until a scheduled suspend(t) frame
 * is reached, resolves that suspend promise and stops; resume() carries on, the last quantum resolves the
 * startRendering() promise.
 *
 * ```js
 * ctx.suspend(0.5).then(() => { read(analyser); ctx.resume(); });
 * const buf = await ctx.startRendering();
 * ```
 *
 * state is kept per lab::AudioContext, in offline_state, until rendering has finished.
 */
struct OfflineRender {
  std::shared_ptr<lab::AudioBus> result, scratch;
  int length = 0, rendered = 0, channels = 0;
  bool started = false, suspended = false;
  JSValue done[2] = { JS_UNDEFINED, JS_UNDEFINED }; // startRendering promise: resolve, reject
  std::map<int, std::array<JSValue, 2>> suspends;   // quantum frame -> suspend promise: resolve, reject
};

static std::map<lab::AudioContext*, OfflineRender> offline_state;

static void
offline_free(JSRuntime* rt, OfflineRender& st) {
  for(JSValue& v : st.done)
    JS_FreeValueRT(rt, v);
  for(auto& [frame, funcs] : st.suspends)
    for(JSValue& v : funcs)
      JS_FreeValueRT(rt, v);
}

static JSValue
rejected_promise(JSContext* ctx, const char* name, const char* message) {
  JSValue resolving[2];
  JSValue promise = JS_NewPromiseCapability(ctx, resolving);
  JSValue err = JS_NewError(ctx);
  JS_SetPropertyStr(ctx, err, "name", JS_NewString(ctx, name));
  JS_SetPropertyStr(ctx, err, "message", JS_NewString(ctx, message));
  JS_FreeValue(ctx, JS_Call(ctx, resolving[1], JS_UNDEFINED, 1, &err));
  JS_FreeValue(ctx, err);
  JS_FreeValue(ctx, resolving[0]);
  JS_FreeValue(ctx, resolving[1]);
  return promise;
}

/* renders until the next suspend frame or the end; settles the promise of whichever it reached.
 * returns true once the render has finished, so the caller can mark the context as done. */
static bool
offline_run(JSContext* ctx, AudioContextPtr ac, OfflineRender& st) {
  const int quantum = lab::AudioNode::ProcessingSizeInFrames;
  auto dest = ac->destinationNode();

  while(st.rendered < st.length) {
    auto it = st.suspends.find(st.rendered);

    if(it != st.suspends.end()) {
      JSValue undef = JS_UNDEFINED;
      JS_FreeValue(ctx, JS_Call(ctx, it->second[0], JS_UNDEFINED, 1, &undef));
      JS_FreeValue(ctx, it->second[0]);
      JS_FreeValue(ctx, it->second[1]);
      st.suspends.erase(it);
      ended_dispatch(*ac, false);
      st.suspended = true;
      return false;
    }

    dest->offlineRender(st.scratch.get(), quantum);
    int n = std::min(quantum, st.length - st.rendered);
    for(int c = 0; c < st.channels; c++)
      memcpy(st.result->channel(c)->mutableData() + st.rendered, st.scratch->channel(c)->data(), n * sizeof(float));
    st.rendered += n;
  }

  ended_dispatch(*ac, true);
  JSValue ab = make_audio_buffer_js(ctx, st.result);
  JS_FreeValue(ctx, JS_Call(ctx, st.done[0], JS_UNDEFINED, 1, &ab));
  JS_FreeValue(ctx, ab);
  offline_free(JS_GetRuntime(ctx), st);
  offline_state.erase(ac.get());
  return true;
}

/* a context that has rendered rejects suspend() and a second startRendering(); the flag lives on the JS object. */
static void
offline_mark_done(JSContext* ctx, JSValueConst this_val) {
  JS_DefinePropertyValueStr(ctx, this_val, "__offlineDone", JS_TRUE, 0);
}

bool
offline_is_done(JSContext* ctx, JSValueConst this_val) {
  return qjsx::property_default(ctx, this_val, "__offlineDone", false);
}

/* suspend(t): pauses an offline render at the first quantum boundary at or after t seconds.
 * rejects with InvalidStateError for a time that is rendered already, taken or beyond the length. */
static JSValue
js_offline_suspend(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], AudioContextPtr ac) {
  double t = 0;
  if(argc < 1 || qjsx::value(ctx, argv[0], t))
    return argc < 1 ? JS_ThrowTypeError(ctx, "suspend requires a time in seconds") : JS_EXCEPTION;
  if(!(t >= 0))
    return JS_ThrowRangeError(ctx, "suspend time must not be negative");
  if(offline_is_done(ctx, this_val))
    return rejected_promise(ctx, "InvalidStateError", "cannot suspend an offline context that has finished rendering");

  const int quantum = lab::AudioNode::ProcessingSizeInFrames;
  int32_t length = qjsx::property_default(ctx, this_val, "__offlineLength", 0);
  OfflineRender& st = offline_state[ac.get()];
  int frame; // 1e-6: 8 * 128 / 44100 s stays 8 quanta

  if((frame = static_cast<int>(std::ceil(t * ac->sampleRate() / quantum - 1e-6)) * quantum) < st.rendered ||
     (st.started && frame == st.rendered) || frame >= length || st.suspends.count(frame))
    return rejected_promise(ctx, "InvalidStateError", "cannot schedule a suspend at that time");

  JSValue promise = JS_NewPromiseCapability(ctx, st.suspends[frame].data());
  return promise;
}

/* resume(): continues an offline render that is paused at a suspend time. */
static JSValue
js_offline_resume(JSContext* ctx, JSValueConst this_val, AudioContextPtr ac) {
  auto it = offline_state.find(ac.get());

  if(it != offline_state.end() && it->second.suspended) {
    it->second.suspended = false;
    if(offline_run(ctx, ac, it->second))
      offline_mark_done(ctx, this_val);
  }
  return resolved_promise(ctx);
}

/* An offline context is driven by startRendering(), suspend(t) and resume(); close() is a no-op there. */
JSValue
js_audiocontext_lifecycle(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  AudioContextPtr* sac;
  if(!(sac = qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id)))
    return JS_EXCEPTION;
  if((*sac)->isOfflineContext()) {
    switch(magic) {
      case CL_SUSPEND: return js_offline_suspend(ctx, this_val, argc, argv, *sac);
      case CL_RESUME: return js_offline_resume(ctx, this_val, *sac);
    }
  } else {
    switch(magic) {
      /* lazyInitialize also spawns the graph update thread; resume() alone would only restart the device stream. */
      case CL_RESUME:
        (*sac)->lazyInitialize();
        (*sac)->resume();
        break;
      case CL_SUSPEND: (*sac)->suspend(); break;
      case CL_CLOSE:
        (*sac)->close();
        ended_dispatch(**sac, true);
        break;
    }
  }
  return resolved_promise(ctx);
}

JSValue
js_audiocontext_start_rendering(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  AudioContextPtr* sac;
  if(!(sac = qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id)))
    return JS_EXCEPTION;
  AudioContextPtr ac;
  if(!(ac = *sac)->isOfflineContext())
    return JS_ThrowTypeError(ctx, "startRendering is only valid on an offline AudioContext");

  auto dest = ac->destinationNode();
  if(!dest || !dest->device())
    return JS_ThrowInternalError(ctx, "offline AudioContext has no destination");

  int32_t length;
  if((length = qjsx::property_default(ctx, this_val, "__offlineLength", 0)) <= 0)
    return JS_ThrowTypeError(ctx, "offline AudioContext has no render length");

  if(offline_is_done(ctx, this_val))
    return rejected_promise(ctx, "InvalidStateError", "startRendering was already called");

  OfflineRender& st = offline_state[ac.get()];
  if(st.started)
    return rejected_promise(ctx, "InvalidStateError", "startRendering was already called");

  st.channels = static_cast<int>(dest->device()->getOutputConfig().desired_channels);
  st.result = std::make_shared<lab::AudioBus>(st.channels, length, true);
  st.result->setSampleRate(ac->sampleRate());
  st.scratch = std::make_shared<lab::AudioBus>(st.channels, lab::AudioNode::ProcessingSizeInFrames, true);
  st.length = length;
  st.started = true;

  JSValue promise = JS_NewPromiseCapability(ctx, st.done);
  if(offline_run(ctx, ac, st))
    offline_mark_done(ctx, this_val);
  return promise;
}

} // namespace lsjs
