/* delivery of the 'ended' event */
#include "common.hpp"

namespace lsjs {

/* ids of ended nodes, from the engine thread to the JS thread */
struct EndedQueue {
  std::mutex lock;
  std::vector<uint32_t> ids; // 0: no more events can come
  int fd[2] = { -1, -1 };    // the reader is woken by one byte per id
  uint32_t pending = 0;      // JS thread only

  ~EndedQueue() {
    if(fd[0] >= 0)
      close(fd[0]), close(fd[1]);
  }

  void
  push(uint32_t id) {
    {
      std::lock_guard<std::mutex> g(lock);
      ids.push_back(id);
    }
    char c = 0;
    if(write(fd[1], &c, 1) < 0) {
    } // a full pipe already has a wake-up in it
  }
};

static thread_local std::map<lab::AudioContext*, std::shared_ptr<EndedQueue>> ended_queues;
static thread_local uint32_t ended_last_id;

/* runs the engine's queued events; `done` when no further one can come */
void
ended_dispatch(lab::AudioContext& ac, bool done) {
  ac.dispatchEvents();
  auto it = ended_queues.find(&ac);
  if(done && it != ended_queues.end())
    it->second->push(0);
}

/* os.setReadHandler(fd, fn), imported once per context; fn null removes */
static int
ended_set_read_handler(JSContext* ctx, JSValueConst ac_obj, int fd, JSValueConst fn) {
  JSValue set;

  if(JS_IsUndefined(set = JS_GetPropertyStr(ctx, ac_obj, "__setReadHandler"))) {
    static const char src[] = "export { setReadHandler } from 'os';";
    JSValue mod;
    if(JS_IsException(mod = JS_Eval(ctx, src, sizeof(src) - 1, "<onended>", JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY)))
      return -1;
    JSModuleDef* def = static_cast<JSModuleDef*>(JS_VALUE_GET_PTR(mod));
    JSValue r; // consumes mod
    if(JS_IsException(r = JS_EvalFunction(ctx, mod)))
      return -1;
    JS_FreeValue(ctx, r);
    JSValue ns = JS_GetModuleNamespace(ctx, def);
    set = JS_GetPropertyStr(ctx, ns, "setReadHandler");
    JS_FreeValue(ctx, ns);
    JS_DefinePropertyValueStr(ctx, ac_obj, "__setReadHandler", JS_DupValue(ctx, set), 0);
  }

  JSValueConst args[2] = { JS_NewInt32(ctx, fd), fn };
  JSValue r = JS_Call(ctx, set, JS_UNDEFINED, 2, args);
  JS_FreeValue(ctx, set);
  if(JS_IsException(r))
    return -1;
  JS_FreeValue(ctx, r);
  return 0;
}

/* forgets a pending node; 1 when it was pending */
static int
ended_drop(JSContext* ctx, JSValueConst map, uint32_t id) {
  JSAtom key = JS_NewAtomUInt32(ctx, id);
  int had;
  if((had = JS_HasProperty(ctx, map, key)) > 0)
    JS_DeleteProperty(ctx, map, key, 0);
  JS_FreeAtom(ctx, key);
  return had > 0;
}

/* unregisters once nothing is pending */
static int
ended_idle(JSContext* ctx, JSValueConst ac_obj, lab::AudioContext* ac) {
  auto it = ended_queues.find(ac);
  if(it == ended_queues.end() || it->second->pending)
    return 0;
  int r = ended_set_read_handler(ctx, ac_obj, it->second->fd[0], JS_NULL);
  ended_queues.erase(ac);
  return r;
}

/* the read handler: calls onended of every node whose id has arrived */
static JSValue
ended_drain(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic, JSValue* data) {
  AudioContextPtr* sac = qjsx::opaque<AudioContextPtr>(data[0], js_audiocontext_class_id);
  auto it = ended_queues.find(sac->get());
  if(it == ended_queues.end())
    return JS_UNDEFINED;

  std::shared_ptr<EndedQueue> q = it->second;
  char buf[64];
  if(read(q->fd[0], buf, sizeof(buf)) < 0)
    return JS_UNDEFINED;

  std::vector<uint32_t> ids;
  {
    std::lock_guard<std::mutex> g(q->lock);
    ids.swap(q->ids);
  }

  JSValue map = JS_GetPropertyStr(ctx, data[0], "__ended"), error = JS_UNINITIALIZED;

  for(uint32_t id : ids) {
    if(id == 0) {
      q->pending = 0;
      JS_SetPropertyStr(ctx, data[0], "__ended", JS_NewObject(ctx));
      break;
    }

    JSValue node;
    if(JS_IsUndefined(node = JS_GetPropertyUint32(ctx, map, id)) || !ended_drop(ctx, map, id)) {
      JS_FreeValue(ctx, node);
      continue;
    }
    q->pending--;

    JSValue fn;
    if(JS_IsFunction(ctx, (fn = JS_GetPropertyStr(ctx, node, "__onended")))) {
      JSValue ev = JS_NewObject(ctx);
      JS_SetPropertyStr(ctx, ev, "type", JS_NewString(ctx, "ended"));
      JS_SetPropertyStr(ctx, ev, "target", JS_DupValue(ctx, node));
      JSValue r;
      if(JS_IsException(r = JS_Call(ctx, fn, node, 1, &ev))) { // keep delivering, rethrow the last one
        JS_FreeValue(ctx, error);
        error = JS_GetException(ctx);
      }
      JS_FreeValue(ctx, r);
      JS_FreeValue(ctx, ev);
    }
    JS_FreeValue(ctx, fn);
    JS_FreeValue(ctx, node);
  }

  JS_FreeValue(ctx, map);
  if(ended_idle(ctx, data[0], sac->get()))
    return JS_EXCEPTION;
  if(!JS_IsUninitialized(error))
    return JS_Throw(ctx, error);
  return JS_UNDEFINED;
}

/* makes the node pending or not, after onended or start() changed it.
 * `starting`: the engine's start() has not run yet */
int
ended_arm(JSContext* ctx, JSValueConst node_obj, bool starting) {
  JsAudioNode* w = any_audio_node(node_obj);
  auto s = std::dynamic_pointer_cast<lab::AudioScheduledSourceNode>(w->node);
  if(!s)
    return 0;

  lab::SchedulingState state = s->playbackState();
  bool ended = !starting && (state == lab::SchedulingState::UNSCHEDULED || state == lab::SchedulingState::FINISHED);

  JSValue ac_obj = JS_GetPropertyStr(ctx, node_obj, "context");
  JSValue fn = JS_GetPropertyStr(ctx, node_obj, "__onended");
  JSValue map = JS_GetPropertyStr(ctx, ac_obj, "__ended");
  uint32_t id = qjsx::property_default(ctx, node_obj, "__ended_id", 0u);
  bool want = JS_IsFunction(ctx, fn) && qjsx::property_default(ctx, node_obj, "__started", false) && !ended &&
              !offline_is_done(ctx, ac_obj);
  int ret = 0;

  if(!JS_IsObject(map)) {
    JS_FreeValue(ctx, map);
    map = JS_NewObject(ctx);
    JS_DefinePropertyValueStr(ctx, ac_obj, "__ended", JS_DupValue(ctx, map), JS_PROP_WRITABLE);
  }

  auto it = ended_queues.find(w->ctx.get());
  auto q = it != ended_queues.end() ? it->second : nullptr;

  if(want) {
    if(!q) {
      q = std::make_shared<EndedQueue>();
      if(pipe(q->fd)) {
        JS_ThrowInternalError(ctx, "onended: cannot create a pipe");
        ret = -1;
      } else {
        fcntl(q->fd[1], F_SETFL, O_NONBLOCK);
        JSValue drain = JS_NewCFunctionData(ctx, ended_drain, 0, 0, 1, &ac_obj);
        ret = ended_set_read_handler(ctx, ac_obj, q->fd[0], drain);
        JS_FreeValue(ctx, drain);
        if(!ret)
          ended_queues[w->ctx.get()] = q;
      }
    }
    if(!ret) {
      if(!id) {
        id = ++ended_last_id;
        JS_DefinePropertyValueStr(ctx, node_obj, "__ended_id", JS_NewUint32(ctx, id), JS_PROP_WRITABLE);
      }
      JSValue held;
      if(JS_IsUndefined(held = JS_GetPropertyUint32(ctx, map, id))) {
        q->pending++;
        JS_SetPropertyUint32(ctx, map, id, JS_DupValue(ctx, node_obj));
      }
      JS_FreeValue(ctx, held);
      lab::ContextRenderLock rLock(w->ctx.get(), "onended");
      s->setOnEnded([q, id] { q->push(id); });
    }
  } else if(q && id && ended_drop(ctx, map, id)) {
    q->pending--;
    ret = ended_idle(ctx, ac_obj, w->ctx.get());
  }

  JS_FreeValue(ctx, map);
  JS_FreeValue(ctx, fn);
  JS_FreeValue(ctx, ac_obj);
  return ret;
}

/* to be called by every start(), before the engine's */
int
ended_started(JSContext* ctx, JSValueConst node_obj) {
  JS_DefinePropertyValueStr(ctx, node_obj, "__started", JS_TRUE, 0);
  return ended_arm(ctx, node_obj, true);
}

} // namespace lsjs
