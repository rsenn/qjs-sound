/* AudioBufferSourceNode */
#include "common.hpp"

namespace lsjs {

JSClassID js_audiobuffersourcenode_class_id;

/* ---------- AudioBufferSourceNode(lab::SampledAudioNode) ---------- */

/* loop flag, kept in a hidden own property: the `loop` accessor must not
 * read its own name, that recurses and leaves a pending exception */
static bool
absource_load_loop(JSContext* ctx, JSValueConst obj) {
  JSValue v = JS_GetPropertyStr(ctx, obj, "__loop");
  bool loop = JS_ToBool(ctx, v) > 0;

  JS_FreeValue(ctx, v);
  return loop;
}

static void
absource_store_loop(JSContext* ctx, JSValueConst obj, bool loop) {
  JS_DefinePropertyValueStr(ctx, obj, "__loop", loop ? JS_TRUE : JS_FALSE, JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
}

JSValue
js_absource_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  bool wantLoop = false;
  JSValue bufval = JS_UNDEFINED;

  JSValue ret = construct_node(
      ctx, new_target, argc, argv, "AudioBufferSourceNode", js_audiobuffersourcenode_class_id,
      [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::SampledAudioNode> {
        static const node_option<lab::SampledAudioNode> options[] = {
          { "playbackRate", param_option<lab::SampledAudioNode, &lab::SampledAudioNode::playbackRate> },
          { "detune", param_option<lab::SampledAudioNode, &lab::SampledAudioNode::detune> },
        };
        auto src = std::make_shared<lab::SampledAudioNode>(ac);

        if(JS_IsObject(opts)) {
          bufval = JS_GetPropertyStr(ctx, opts, "buffer");

          if(qjsx::option(ctx, opts, "loop", wantLoop) < 0)
            return nullptr;
        }

        if(apply_options(ctx, opts, *src, options))
          return nullptr;

        return src;
      },
      [&](JSValueConst obj) {
        if(!JS_IsUndefined(bufval) && JS_SetPropertyStr(ctx, obj, "buffer", std::exchange(bufval, JS_UNDEFINED)) < 0)
          return -1;
        if(wantLoop)
          absource_store_loop(ctx, obj, true);
        return 0;
      }
  );

  /* still set when the buffer never reached the node */
  JS_FreeValue(ctx, bufval);
  return ret;
}

static JSValue
js_absource_start(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  std::shared_ptr<lab::SampledAudioNode> src;

  if(node_as(ctx, this_val, src))
    return JS_EXCEPTION;

  double when = 0, offset = 0;
  if(argc > 0 && qjsx::value(ctx, argv[0], when))
    return JS_EXCEPTION;
  if(argc > 1 && qjsx::value(ctx, argv[1], offset))
    return JS_EXCEPTION;

  if(src->getBus() && ended_started(ctx, this_val))
    return JS_EXCEPTION;
  bool wantLoop = absource_load_loop(ctx, this_val);
  int loopCount = wantLoop ? -1 : 0;

  if(offset > 0)
    src->start(engine_when(*src, when), (float)offset, loopCount);
  else
    src->start(engine_when(*src, when), loopCount);
  return JS_UNDEFINED;
}

/* buffer: the AudioBuffer being played; the JS object is kept in __buffer so the getter returns the same one.
 *
 * ```js
 * src.buffer = ctx.createBuffer(1, 128, 44100);
 * src.buffer = null;
 * ```
 *
 * throws TypeError for a value that is not an AudioBuffer
 */
static JSValue
js_absource_get_buffer(JSContext* ctx, JSValueConst this_val) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_audiobuffersourcenode_class_id))
    return JS_EXCEPTION;

  JSValue buf = JS_GetPropertyStr(ctx, this_val, "__buffer");
  return JS_IsUndefined(buf) ? JS_NULL : buf;
}

static JSValue
js_absource_set_buffer(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<lab::SampledAudioNode> src;
  JsAudioBuffer* ab = nullptr;

  if(node_as(ctx, this_val, src))
    return JS_EXCEPTION;

  if(!JS_IsNull(value) && !JS_IsUndefined(value) && !(ab = qjsx::self<JsAudioBuffer>(ctx, value, js_audiobuffer_class_id)))
    return JS_EXCEPTION;

  src->setBus(ab ? ab->bus : nullptr);
  JS_DefinePropertyValueStr(ctx, this_val, "__buffer", ab ? JS_DupValue(ctx, value) : JS_NULL, JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
  return JS_UNDEFINED;
}

JSClassDef js_audiobuffersourcenode_class = {
  .class_name = "AudioBufferSourceNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_audiobuffersourcenode_class_id>,
};

static JSValue
js_absource_get_loop(JSContext* ctx, JSValueConst this_val) {
  return absource_load_loop(ctx, this_val) ? JS_TRUE : JS_FALSE;
}

static JSValue
js_absource_set_loop(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  bool loop;
  if(qjsx::value(ctx, value, loop))
    return JS_EXCEPTION;
  absource_store_loop(ctx, this_val, loop);
  return JS_UNDEFINED;
}

static const JSCFunctionListEntry js_audiobuffersourcenode_funcs[] = {
  JS_CFUNC_DEF("start", 0, js_absource_start),
  JS_CGETSET_DEF("buffer", js_absource_get_buffer, js_absource_set_buffer),
  JS_CGETSET_DEF("playbackRate", (get_prop<lab::SampledAudioNode, &lab::SampledAudioNode::playbackRate>), NULL),
  JS_CGETSET_DEF("detune", (get_prop<lab::SampledAudioNode, &lab::SampledAudioNode::detune>), NULL),
  JS_CGETSET_DEF("loop", js_absource_get_loop, js_absource_set_loop),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioBufferSourceNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_audiobuffersourcenode_members = class_members<js_audiobuffersourcenode_funcs>;

} // namespace lsjs
