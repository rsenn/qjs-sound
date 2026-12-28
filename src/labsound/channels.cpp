/* stereo panner, channel merger and splitter */
#include "common.hpp"

namespace lsjs {

JSClassID js_channelmergernode_class_id;
JSClassID js_channelsplitternode_class_id;
JSClassID js_stereopannernode_class_id;

/* ---------- StereoPannerNode ---------- */

JSValue
js_stereopanner_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "StereoPannerNode", js_stereopannernode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::StereoPannerNode> {
    static const node_option<lab::StereoPannerNode> options[] = {
      { "pan", param_option<lab::StereoPannerNode, &lab::StereoPannerNode::pan> },
    };
    auto sp = std::make_shared<lab::StereoPannerNode>(ac);

    /* LabSound starts pan at 0.5, Web Audio at 0 (centre) */
    sp->pan()->setValue(0.f);

    return apply_options(ctx, opts, *sp, options) ? nullptr : sp;
  });
}

static JSValue
js_stereopanner_get_pan(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::StereoPannerNode> sp;

  if(node_as(ctx, this_val, sp))
    return JS_EXCEPTION;

  /* LabSound's pan default is 0.5, Web Audio's is 0 */
  JSValue pan;
  if(!JS_IsException(pan = make_audio_param_js(ctx, sp->pan())))
    JS_DefinePropertyValueStr(ctx, pan, "__defaultValue", JS_NewFloat64(ctx, 0), 0);
  return pan;
}

JSClassDef js_stereopannernode_class = {
  .class_name = "StereoPannerNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_stereopannernode_class_id>,
};

static const JSCFunctionListEntry js_stereopannernode_funcs[] = {
  JS_CGETSET_DEF("pan", js_stereopanner_get_pan, NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "StereoPannerNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_stereopannernode_members = class_members<js_stereopannernode_funcs>;

/* ---------- ChannelMergerNode ---------- */
/* Web Audio ChannelMergerNode: channel 0 of input i goes to output
   channel i. The input count is fixed at construction (1..32, default
   6), and channelCount is 1 in explicit channelCountMode. */

/* lab::ChannelMergerNode renders into output 0 but never adds it */
struct MergerNode : lab::ChannelMergerNode {
  MergerNode(lab::AudioContext& ac, int inputs) : lab::ChannelMergerNode(ac, inputs) {
    addOutput(std::unique_ptr<lab::AudioNodeOutput>(new lab::AudioNodeOutput(this, inputs)));
  }
};

JSValue
js_channelmerger_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "ChannelMergerNode", js_channelmergernode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<MergerNode> {
    int numberOfInputs = 6;
    if(JS_IsObject(opts)) {
      double d = 0;
      int r;
      if((r = qjsx::option(ctx, opts, "numberOfInputs", d)) < 0)
        return nullptr;
      if(r > 0) {
        if(d != (double)(int)d) {
          JS_ThrowRangeError(ctx, "ChannelMergerNode numberOfInputs must be an integer");
          return nullptr;
        }
        numberOfInputs = (int)d;
      }
    }

    if(numberOfInputs < 1 || numberOfInputs > 32) {
      JS_ThrowRangeError(ctx, "ChannelMergerNode numberOfInputs must be in [1, 32]");
      return nullptr;
    }

    auto cm = std::make_shared<MergerNode>(ac, numberOfInputs);

    return cm;
  });
}

static JSValue
js_channelmerger_get_channelcount(JSContext* ctx, JSValueConst this_val) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_channelmergernode_class_id))
    return JS_EXCEPTION;
  return JS_NewInt32(ctx, 1);
}

static JSValue
js_channelmerger_set_channelcount(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_channelmergernode_class_id))
    return JS_EXCEPTION;
  return JS_ThrowTypeError(ctx, "channelCount is fixed at 1");
}

static JSValue
js_channelmerger_get_channelcountmode(JSContext* ctx, JSValueConst this_val) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_channelmergernode_class_id))
    return JS_EXCEPTION;
  return JS_NewString(ctx, "explicit");
}

static JSValue
js_channelmerger_set_channelcountmode(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_channelmergernode_class_id))
    return JS_EXCEPTION;
  return JS_ThrowTypeError(ctx, "channelCountMode is fixed at 'explicit'");
}

JSClassDef js_channelmergernode_class = {
  .class_name = "ChannelMergerNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_channelmergernode_class_id>,
};

static const JSCFunctionListEntry js_channelmergernode_funcs[] = {
  JS_CGETSET_DEF("channelCount", js_channelmerger_get_channelcount, js_channelmerger_set_channelcount),
  JS_CGETSET_DEF("channelCountMode", js_channelmerger_get_channelcountmode, js_channelmerger_set_channelcountmode),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "ChannelMergerNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_channelmergernode_members = class_members<js_channelmergernode_funcs>;

/* ---------- ChannelSplitterNode ---------- */
/* ChannelSplitterNode: channel i of the input on mono output i.
 *
 * ```js
 * const split = new ChannelSplitterNode(ctx, { numberOfOutputs: 2 });
 * split.connect(gain, 1); // the second channel
 * ```
 *
 *   AudioContext  context                  the owning context
 *   number        options.numberOfOutputs  1 to 32, default 6
 *
 * throws RangeError for a count outside [1, 32].
 * channelCount, channelCountMode and channelInterpretation are fixed.
 */
JSValue
js_channelsplitter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "ChannelSplitterNode", js_channelsplitternode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::ChannelSplitterNode> {
    double d = 6;
    if(JS_IsObject(opts) && qjsx::option(ctx, opts, "numberOfOutputs", d) < 0)
      return nullptr;
    if(!(d >= 1 && d <= 32 && d == static_cast<int>(d))) {
      JS_ThrowRangeError(ctx, "ChannelSplitterNode numberOfOutputs must be an integer in [1, 32]");
      return nullptr;
    }

    auto cs = std::make_shared<lab::ChannelSplitterNode>(ac, static_cast<int>(d));

    return cs;
  });
}

enum {
  CS_CHANNEL_COUNT,
  CS_CHANNEL_COUNT_MODE,
  CS_CHANNEL_INTERPRETATION,
};

static JSValue
js_channelsplitter_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioNode* w;
  if(!(w = qjsx::self<JsAudioNode>(ctx, this_val, js_channelsplitternode_class_id)))
    return JS_EXCEPTION;
  if(magic == CS_CHANNEL_COUNT)
    return JS_NewInt32(ctx, w->node->numberOfOutputs());
  return JS_NewString(ctx, magic == CS_CHANNEL_COUNT_MODE ? "explicit" : "discrete");
}

static JSValue
js_channelsplitter_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  if(!qjsx::self<JsAudioNode>(ctx, this_val, js_channelsplitternode_class_id))
    return JS_EXCEPTION;
  return JS_ThrowTypeError(ctx, "the channel properties of a ChannelSplitterNode are fixed");
}

JSClassDef js_channelsplitternode_class = {
  .class_name = "ChannelSplitterNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_channelsplitternode_class_id>,
};

static const JSCFunctionListEntry js_channelsplitternode_funcs[] = {
  JS_CGETSET_MAGIC_DEF("channelCount", js_channelsplitter_get, js_channelsplitter_set, CS_CHANNEL_COUNT),
  JS_CGETSET_MAGIC_DEF("channelCountMode", js_channelsplitter_get, js_channelsplitter_set, CS_CHANNEL_COUNT_MODE),
  JS_CGETSET_MAGIC_DEF("channelInterpretation", js_channelsplitter_get, js_channelsplitter_set, CS_CHANNEL_INTERPRETATION),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "ChannelSplitterNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_channelsplitternode_members = class_members<js_channelsplitternode_funcs>;

} // namespace lsjs
