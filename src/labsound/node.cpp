/* the methods every AudioNode shares */
#include "common.hpp"

namespace lsjs {

/* ---------- shared AudioNode methods ---------- */

static JSValue
js_audionode_connect(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioNode* src;
  if(!(src = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  if(argc < 1)
    return JS_ThrowTypeError(ctx, "connect requires a destination");

  JsAudioNode* dst;
  if((dst = any_audio_node(argv[0]))) {
    int32_t srcIdx, dstIdx;
    if(get_index(ctx, argc, argv, 1, src->node->numberOfOutputs(), "output", srcIdx) ||
       get_index(ctx, argc, argv, 2, dst->node->numberOfInputs(), "input", dstIdx))
      return JS_EXCEPTION;
    src->ctx->connect(dst->node, src->node, dstIdx, srcIdx);
    return JS_DupValue(ctx, argv[0]);
  }

  JsAudioParam* dstParam;
  if((dstParam = any_audio_param(argv[0]))) {
    int32_t srcIdx;
    if(get_index(ctx, argc, argv, 1, src->node->numberOfOutputs(), "output", srcIdx))
      return JS_EXCEPTION;
    src->ctx->connectParam(dstParam->param, src->node, srcIdx);
    return JS_UNDEFINED;
  }

  return JS_ThrowTypeError(ctx, "destination must be an AudioNode or AudioParam");
}

/* The engine's queued disconnect is deferred and ramps the node out, so a connect() issued right after it is applied
   first and then wiped by the pending disconnect(and the ramp leaves a pass-through node stopped). WebAudio code
   calls disconnect() and connect() back to back, so flush the queued connections and cut the edges here, in program
   order. A null `dst` cuts every edge; an index of -1 means every output or input. */
static void
disconnect_now(
    const AudioContextPtr& ac, const std::shared_ptr<lab::AudioNode>& src, const std::shared_ptr<lab::AudioNode>& dst,
    int srcIdx, int dstIdx
) {
  lab::ContextRenderLock rLock(ac.get(), "AudioNode.disconnect");
  ac->handlePreRenderTasks(rLock);
  lab::ContextGraphLock gLock(ac.get(), "AudioNode.disconnect");

  for(int o = 0; o < src->numberOfOutputs(); o++) {
    auto out = src->output(o);
    if(!out || (srcIdx >= 0 && o != srcIdx))
      continue;
    if(!dst) {
      lab::AudioNodeOutput::disconnectAll(gLock, out);
      continue;
    }
    for(int i = 0; i < dst->numberOfInputs(); i++) {
      auto in = dst->input(i);
      if(in && (dstIdx < 0 || i == dstIdx))
        lab::AudioNodeInput::disconnect(gLock, in, out);
    }
  }
}

static JSValue
js_audionode_disconnect(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioNode* src;
  if(!(src = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");

  int outputs = src->node->numberOfOutputs();
  int32_t output = -1, input = -1;

  if(argc < 1 || JS_IsUndefined(argv[0])) {
    disconnect_now(src->ctx, src->node, nullptr, -1, -1);
    return JS_UNDEFINED;
  }

  if(JS_IsNumber(argv[0])) {
    if(get_index(ctx, argc, argv, 0, outputs, "output", output))
      return JS_EXCEPTION;
    disconnect_now(src->ctx, src->node, nullptr, output, -1);
    return JS_UNDEFINED;
  }

  bool has_output;
  if((has_output = argc > 1 && !JS_IsUndefined(argv[1])) && get_index(ctx, argc, argv, 1, outputs, "output", output))
    return JS_EXCEPTION;

  JsAudioNode* dst;
  if((dst = any_audio_node(argv[0]))) {
    if(argc > 2 && !JS_IsUndefined(argv[2]) && get_index(ctx, argc, argv, 2, dst->node->numberOfInputs(), "input", input))
      return JS_EXCEPTION;
    disconnect_now(src->ctx, src->node, dst->node, output, input);
    return JS_UNDEFINED;
  }

  JsAudioParam* dstParam;
  if((dstParam = any_audio_param(argv[0]))) {
    for(int o = 0; o < outputs; o++)
      if(!has_output || o == output)
        src->ctx->disconnectParam(dstParam->param, src->node, o);
    return JS_UNDEFINED;
  }

  return JS_ThrowTypeError(ctx, "destination must be an AudioNode or AudioParam");
}

static JSValue
js_audionode_io_count(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioNode* w;
  if(!(w = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");
  return JS_NewInt32(ctx, magic == 0 ? w->node->numberOfInputs() : w->node->numberOfOutputs());
}

static const char* const channel_count_modes[] = { "max", "clamped-max", "explicit" };
static const char* const channel_interpretations[] = { "speakers", "discrete" };

enum {
  CHANNEL_COUNT,
  CHANNEL_COUNT_MODE,
  CHANNEL_INTERPRETATION,
};

static JSValue
js_audionode_get_channel(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioNode* w;
  if(!(w = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");

  switch(magic) {
    case CHANNEL_COUNT: {
      int n = NodeAccess::channel_count(*w->node);
      return JS_NewInt32(ctx, n ? n : 2);
    }
    case CHANNEL_COUNT_MODE: return JS_NewString(ctx, channel_count_modes[static_cast<int>(w->node->channelCountMode())]);
  }
  return JS_NewString(ctx, channel_interpretations[static_cast<int>(w->node->channelInterpretation())]);
}

static JSValue
js_audionode_set_channel(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  JsAudioNode* w;
  if(!(w = any_audio_node(this_val)))
    return JS_ThrowTypeError(ctx, "this is not an AudioNode");

  if(magic == CHANNEL_COUNT) {
    double d;
    if(JS_ToFloat64(ctx, &d, value))
      return JS_EXCEPTION;
    if(!(d >= 1 && d <= 32 && d == static_cast<int>(d)))
      return JS_ThrowRangeError(ctx, "channelCount must be an integer in [1, 32]");
    lab::ContextGraphLock gLock(w->ctx.get(), "AudioNode.channelCount");
    w->node->setChannelCount(gLock, static_cast<int>(d));
    return JS_UNDEFINED;
  }

  const char* s;
  if(!(s = JS_ToCString(ctx, value)))
    return JS_EXCEPTION;

  if(magic == CHANNEL_COUNT_MODE) {
    for(int i = 0; i < 3; i++)
      if(!strcmp(s, channel_count_modes[i])) {
        lab::ContextGraphLock gLock(w->ctx.get(), "AudioNode.channelCountMode");
        if(i != 0 && NodeAccess::channel_count(*w->node) == 0)
          w->node->setChannelCount(gLock, 2);
        w->node->setChannelCountMode(gLock, static_cast<lab::ChannelCountMode>(i));
      }
  } else {
    for(int i = 0; i < 2; i++)
      if(!strcmp(s, channel_interpretations[i]))
        w->node->setChannelInterpretation(static_cast<lab::ChannelInterpretation>(i));
  }

  JS_FreeCString(ctx, s);
  return JS_UNDEFINED;
}

static const JSCFunctionListEntry js_audionode_funcs[] = {
  JS_CFUNC_DEF("connect", 1, js_audionode_connect),
  JS_CFUNC_DEF("disconnect", 0, js_audionode_disconnect),
  JS_CGETSET_MAGIC_DEF("numberOfInputs", js_audionode_io_count, 0, 0),
  JS_CGETSET_MAGIC_DEF("numberOfOutputs", js_audionode_io_count, 0, 1),
  JS_CGETSET_MAGIC_DEF("channelCount", js_audionode_get_channel, js_audionode_set_channel, CHANNEL_COUNT),
  JS_CGETSET_MAGIC_DEF("channelCountMode", js_audionode_get_channel, js_audionode_set_channel, CHANNEL_COUNT_MODE),
  JS_CGETSET_MAGIC_DEF("channelInterpretation", js_audionode_get_channel, js_audionode_set_channel, CHANNEL_INTERPRETATION),
};

class_members_fn* const js_audionode_members = class_members<js_audionode_funcs>;

} // namespace lsjs
