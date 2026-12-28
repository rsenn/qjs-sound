/* the methods every scheduled source shares */
#include "common.hpp"

namespace lsjs {

float
engine_when(lab::AudioScheduledSourceNode&, double when) {
  return static_cast<float>(std::max(0.0, when));
}

static JSValue
js_scheduledsource_get_onended(JSContext* ctx, JSValueConst this_val) {
  if(!any_audio_node(this_val))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  JSValue fn = JS_GetPropertyStr(ctx, this_val, "__onended");
  return JS_IsUndefined(fn) ? JS_NULL : fn;
}

static JSValue
js_scheduledsource_set_onended(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  if(!any_audio_node(this_val))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  JS_DefinePropertyValueStr(ctx, this_val, "__onended", JS_IsFunction(ctx, value) ? JS_DupValue(ctx, value) : JS_NULL, JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
  return ended_arm(ctx, this_val, false) ? JS_EXCEPTION : JS_UNDEFINED;
}

/* indexed by lab::SchedulingState */
static const char* const playback_states[] = { "unscheduled", "scheduled", "fade_in",   "playing",
                                               "stopping",    "resetting", "finishing", "finished" };

enum {
  SS_PLAYBACK_STATE,
  SS_HAS_FINISHED,
  SS_PLAYING_OR_SCHEDULED,
  SS_START_WHEN,
};

static JSValue
js_scheduledsource_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioNode* w = any_audio_node(this_val);
  auto s = w ? std::dynamic_pointer_cast<lab::AudioScheduledSourceNode>(w->node) : nullptr;
  if(!s)
    return JS_ThrowTypeError(ctx, "this is not an AudioScheduledSourceNode");

  switch(magic) {
    case SS_PLAYBACK_STATE: return JS_NewString(ctx, playback_states[static_cast<int>(s->playbackState())]);
    case SS_HAS_FINISHED: return JS_NewBool(ctx, s->hasFinished());
    case SS_PLAYING_OR_SCHEDULED: return JS_NewBool(ctx, s->isPlayingOrScheduled());
  }
  return JS_NewInt64(ctx, static_cast<int64_t>(s->startWhen())); // -1: not scheduled
}

/* ---------- shared AudioScheduledSourceNode methods ---------- */
// start(when)/stop(when) are defined on lab::AudioScheduledSourceNode itself,
// so Oscillator/Noise/AudioBufferSource can all share one implementation.
// AudioBufferSourceNode overrides start() on its own proto for its extra
// offset/loop arguments but still inherits this stop().

static JSValue
js_scheduledsource_start(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioNode* w;
  if(!(w = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  auto s = std::dynamic_pointer_cast<lab::AudioScheduledSourceNode>(w->node);
  if(!s)
    return JS_ThrowInternalError(ctx, "not a scheduled source node");
  float when = 0.0f;
  if(argc > 0) {
    double t;
    if(qjsx::value(ctx, argv[0], t))
      return JS_EXCEPTION;
    when = engine_when(*s, t);
  }
  if(ended_started(ctx, this_val))
    return JS_EXCEPTION;
  s->start(when);
  return JS_UNDEFINED;
}

static JSValue
js_scheduledsource_stop(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioNode* w;
  if(!(w = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  auto s = std::dynamic_pointer_cast<lab::AudioScheduledSourceNode>(w->node);
  if(!s)
    return JS_ThrowInternalError(ctx, "not a scheduled source node");
  float when = 0.0f;
  if(argc > 0) {
    double t;
    if(qjsx::value(ctx, argv[0], t))
      return JS_EXCEPTION;
    when = engine_when(*s, t);
  }
  s->stop(when);
  return JS_UNDEFINED;
}

static const JSCFunctionListEntry js_audioscheduledsourcenode_funcs[] = {
  JS_CFUNC_DEF("start", 0, js_scheduledsource_start),
  JS_CFUNC_DEF("stop", 0, js_scheduledsource_stop),
  JS_CGETSET_DEF("onended", js_scheduledsource_get_onended, js_scheduledsource_set_onended),
  JS_CGETSET_MAGIC_DEF("playbackState", js_scheduledsource_get, 0, SS_PLAYBACK_STATE),
  JS_CGETSET_MAGIC_DEF("hasFinished", js_scheduledsource_get, 0, SS_HAS_FINISHED),
  JS_CGETSET_MAGIC_DEF("isPlayingOrScheduled", js_scheduledsource_get, 0, SS_PLAYING_OR_SCHEDULED),
  JS_CGETSET_MAGIC_DEF("startWhen", js_scheduledsource_get, 0, SS_START_WHEN),
};

class_members_fn* const js_audioscheduledsourcenode_members = class_members<js_audioscheduledsourcenode_funcs>;

} // namespace lsjs
