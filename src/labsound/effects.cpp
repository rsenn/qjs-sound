/* gain, biquad, delay, IIR, wave shaper, convolver and compressor */
#include "common.hpp"

namespace lsjs {

JSClassID js_dynamicscompressornode_class_id;
JSClassID js_convolvernode_class_id;
JSClassID js_waveshapernode_class_id;
JSClassID js_delaynode_class_id;
JSClassID js_iirfilternode_class_id;
JSClassID js_biquadfilternode_class_id;
JSClassID js_gainnode_class_id;

/* ---------- GainNode ---------- */

JSValue
js_gain_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "GainNode", js_gainnode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::GainNode> {
    static const node_option<lab::GainNode> options[] = {
      { "gain", param_option<lab::GainNode, &lab::GainNode::gain> },
    };
    auto g = std::make_shared<lab::GainNode>(ac);

    return apply_options(ctx, opts, *g, options) ? nullptr : g;
  });
}

JSClassDef js_gainnode_class = {
  .class_name = "GainNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_gainnode_class_id>,
};

static const JSCFunctionListEntry js_gainnode_funcs[] = {
  JS_CGETSET_DEF("gain", (get_prop<lab::GainNode, &lab::GainNode::gain>), NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "GainNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_gainnode_members = class_members<js_gainnode_funcs>;

/* ---------- BiquadFilterNode ---------- */

/* indexed by lab::FilterType */
static constexpr const char* filter_types[] = {
  nullptr, "lowpass", "highpass", "bandpass", "lowshelf", "highshelf", "peaking", "notch", "allpass",
};

JSValue
js_biquadfilter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "BiquadFilterNode", js_biquadfilternode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::BiquadFilterNode> {
    static const node_option<lab::BiquadFilterNode> options[] = {
      { "type", enum_option<lab::BiquadFilterNode, &lab::BiquadFilterNode::setType, filter_types> },
      { "frequency", param_option<lab::BiquadFilterNode, &lab::BiquadFilterNode::frequency> },
      { "Q", param_option<lab::BiquadFilterNode, &lab::BiquadFilterNode::q> },
      { "detune", param_option<lab::BiquadFilterNode, &lab::BiquadFilterNode::detune> },
      { "gain", param_option<lab::BiquadFilterNode, &lab::BiquadFilterNode::gain> },
    };
    auto bfn = std::make_shared<lab::BiquadFilterNode>(ac);

    return apply_options(ctx, opts, *bfn, options) ? nullptr : bfn;
  });
}

JSClassDef js_biquadfilternode_class = {
  .class_name = "BiquadFilterNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_biquadfilternode_class_id>,
};

static const JSCFunctionListEntry js_biquadfilternode_funcs[] = {
  JS_CGETSET_DEF("type", (get_enum<lab::BiquadFilterNode, &lab::BiquadFilterNode::type, filter_types>), (set_enum<lab::BiquadFilterNode, &lab::BiquadFilterNode::setType, filter_types>)),
  JS_CGETSET_DEF("frequency", (get_prop<lab::BiquadFilterNode, &lab::BiquadFilterNode::frequency>), NULL),
  JS_CGETSET_DEF("Q", (get_prop<lab::BiquadFilterNode, &lab::BiquadFilterNode::q>), NULL),
  JS_CGETSET_DEF("detune", (get_prop<lab::BiquadFilterNode, &lab::BiquadFilterNode::detune>), NULL),
  JS_CGETSET_DEF("gain", (get_prop<lab::BiquadFilterNode, &lab::BiquadFilterNode::gain>), NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "BiquadFilterNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_biquadfilternode_members = class_members<js_biquadfilternode_funcs>;

/* ---------- DelayNode ---------- */

JSValue
js_delay_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "DelayNode", js_delaynode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::DelayNode> {
    static const node_option<lab::DelayNode> options[] = {
      { "delayTime",
        [](JSContext* ctx, JSValueConst value, lab::DelayNode& node) {
          float v;
          if(qjsx::value(ctx, value, v))
            return -1;
          node.delayTime()->setFloat(v);
          return 0;
        } },
    };
    double maxDelay = 2.0;

    if(qjsx::option(ctx, opts, "maxDelayTime", maxDelay) < 0)
      return nullptr;

    auto d = std::make_shared<lab::DelayNode>(ac, maxDelay);

    return apply_options(ctx, opts, *d, options) ? nullptr : d;
  });
}

JSClassDef js_delaynode_class = {
  .class_name = "DelayNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_delaynode_class_id>,
};

static const JSCFunctionListEntry js_delaynode_funcs[] = {
  JS_CGETSET_DEF("delayTime", (get_prop<lab::DelayNode, &lab::DelayNode::delayTime>), NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "DelayNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_delaynode_members = class_members<js_delaynode_funcs>;

/* ---------- IIRFilterNode ---------- */

JSValue
js_iirfilter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  if(argc < 2 || !JS_IsObject(argv[1]))
    return JS_ThrowTypeError(ctx, "IIRFilterNode requires(context, {feedforward, feedback})");
  return construct_node(ctx, new_target, argc, argv, "IIRFilterNode", js_iirfilternode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::IIRFilterNode> {
    std::vector<double> coeffs[2];
    const char* keys[2] = { "feedforward", "feedback" };
    for(int i = 0; i < 2; i++) {
      JSValue v = JS_GetPropertyStr(ctx, opts, keys[i]);
      int err = qjsx::read_array(ctx, v, coeffs[i]);
      JS_FreeValue(ctx, v);
      if(err)
        return nullptr;
    }

    std::shared_ptr<lab::IIRFilterNode> f;
    try {
      f = std::make_shared<lab::IIRFilterNode>(ac, coeffs[0], coeffs[1]);
    } catch(const std::invalid_argument& e) {
      JS_ThrowRangeError(ctx, "%s", e.what());
      return nullptr;
    }

    return f;
  });
}

static JSValue
js_iirfilter_get_frequency_response(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  std::shared_ptr<lab::IIRFilterNode> f;
  JsAudioNode* w;

  if(node_as(ctx, this_val, f, &w))
    return JS_EXCEPTION;

  if(argc < 3)
    return JS_ThrowTypeError(ctx, "getFrequencyResponse requires(frequencyHz, magResponse, phaseResponse)");

  qjsx::array_view<float> freq, mag, phase;
  if(qjsx::get_array(ctx, argv[0], freq) || qjsx::get_array(ctx, argv[1], mag) || qjsx::get_array(ctx, argv[2], phase))
    return JS_EXCEPTION;

  size_t n = std::min({ freq.size, mag.size, phase.size });
  std::vector<float> hz(freq.begin(), freq.begin() + n), m(n), p(n);
  {
    lab::ContextRenderLock rLock(w->ctx.get(), "IIRFilterNode.getFrequencyResponse");
    f->getFrequencyResponse(rLock, hz, m, p);
  }
  std::copy(m.begin(), m.end(), mag.begin());
  std::copy(p.begin(), p.end(), phase.begin());
  return JS_UNDEFINED;
}

JSClassDef js_iirfilternode_class = {
  .class_name = "IIRFilterNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_iirfilternode_class_id>,
};

static const JSCFunctionListEntry js_iirfilternode_funcs[] = {
  JS_CFUNC_DEF("getFrequencyResponse", 3, js_iirfilter_get_frequency_response),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "IIRFilterNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_iirfilternode_members = class_members<js_iirfilternode_funcs>;

/* ---------- WaveShaperNode ---------- */

/* indexed by lab::OverSampleType */
static constexpr const char* oversample_types[] = { "none", "2x", "4x" };

JSValue
js_waveshaper_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "WaveShaperNode", js_waveshapernode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::WaveShaperNode> {
    static const node_option<lab::WaveShaperNode> options[] = {
      { "oversample", enum_option<lab::WaveShaperNode, &lab::WaveShaperNode::setOversample, oversample_types> },
    };
    auto ws = std::make_shared<lab::WaveShaperNode>(ac);

    if(JS_IsObject(opts)) {
      JSValue v;
      if(!JS_IsUndefined(v = JS_GetPropertyStr(ctx, opts, "curve")) && !JS_IsNull(v)) {
        std::vector<float> curve;
        if(read_float_array(ctx, v, curve) == 0 && !curve.empty())
          ws->setCurve(curve);
      }
      JS_FreeValue(ctx, v);
    }

    return apply_options(ctx, opts, *ws, options) ? nullptr : ws;
  });
}

static JSValue
js_waveshaper_set_curve(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<lab::WaveShaperNode> ws;

  if(node_as(ctx, this_val, ws))
    return JS_EXCEPTION;

  std::vector<float> curve;
  if(read_float_array(ctx, value, curve) == 0 && !curve.empty())
    ws->setCurve(curve);
  return JS_UNDEFINED;
}

JSClassDef js_waveshapernode_class = {
  .class_name = "WaveShaperNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_waveshapernode_class_id>,
};

static const JSCFunctionListEntry js_waveshapernode_funcs[] = {
  JS_CGETSET_DEF("oversample", (get_enum<lab::WaveShaperNode, &lab::WaveShaperNode::oversample, oversample_types>), (set_enum<lab::WaveShaperNode, &lab::WaveShaperNode::setOversample, oversample_types, true>)),
  JS_CGETSET_DEF("curve", NULL, js_waveshaper_set_curve),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "WaveShaperNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_waveshapernode_members = class_members<js_waveshapernode_funcs>;

/* ---------- ConvolverNode ---------- */

JSValue
js_convolver_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "ConvolverNode", js_convolvernode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::ConvolverNode> {
    static const node_option<lab::ConvolverNode> options[] = {
      { "normalize", value_option<lab::ConvolverNode, &lab::ConvolverNode::setNormalize> },
    };
    auto conv = std::make_shared<lab::ConvolverNode>(ac);

    if(JS_IsObject(opts)) {
      JSValue v;
      if(JS_IsObject(v = JS_GetPropertyStr(ctx, opts, "buffer"))) {
        JsAudioBuffer* buf;
        if((buf = qjsx::self<JsAudioBuffer>(ctx, v, js_audiobuffer_class_id)) && buf->bus)
          conv->setImpulse(buf->bus);
      }
      JS_FreeValue(ctx, v);
    }

    return apply_options(ctx, opts, *conv, options) ? nullptr : conv;
  });
}

static JSValue
js_convolver_get_buffer(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::ConvolverNode> conv;
  std::shared_ptr<lab::AudioBus> impulse;

  if(node_as(ctx, this_val, conv))
    return JS_EXCEPTION;

  if(!(impulse = conv->getImpulse()))
    return JS_NULL;

  /* the AudioBuffer that was assigned, while the node still holds the impulse it made from it: c.buffer === ab
   * (setImpulse keeps its own copy, so the copy's address marks which impulse the kept wrapper belongs to;
   * kept as a BigInt, since Android tags heap pointers in the top byte and a Number loses those bits) */
  JSValue kept = JS_GetPropertyStr(ctx, this_val, "__buffer"), mark = JS_GetPropertyStr(ctx, this_val, "__bufferImpulse");
  int64_t at = 0;
  bool same = JS_IsObject(kept) && !JS_ToBigInt64(ctx, &at, mark) &&
              static_cast<uint64_t>(at) == reinterpret_cast<uintptr_t>(impulse.get());

  JS_FreeValue(ctx, mark);
  if(same)
    return kept;
  JS_FreeValue(ctx, kept);
  return make_audio_buffer_js(ctx, impulse);
}

static JSValue
js_convolver_set_buffer(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<lab::ConvolverNode> conv;

  if(node_as(ctx, this_val, conv))
    return JS_EXCEPTION;

  JsAudioBuffer* buf;
  if(!(buf = qjsx::self<JsAudioBuffer>(ctx, value, js_audiobuffer_class_id)))
    return JS_EXCEPTION;
  conv->setImpulse(buf->bus);
  JS_DefinePropertyValueStr(ctx, this_val, "__buffer", JS_DupValue(ctx, value), JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
  JS_DefinePropertyValueStr(
      ctx, this_val, "__bufferImpulse", JS_NewBigUint64(ctx, reinterpret_cast<uintptr_t>(conv->getImpulse().get())),
      JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE
  );
  return JS_UNDEFINED;
}

JSClassDef js_convolvernode_class = {
  .class_name = "ConvolverNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_convolvernode_class_id>,
};

static const JSCFunctionListEntry js_convolvernode_funcs[] = {
  JS_CGETSET_DEF("buffer", js_convolver_get_buffer, js_convolver_set_buffer),
  JS_CGETSET_DEF("normalize", (get_prop<lab::ConvolverNode, &lab::ConvolverNode::normalize>), (set_prop<lab::ConvolverNode, &lab::ConvolverNode::setNormalize>)),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "ConvolverNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_convolvernode_members = class_members<js_convolvernode_funcs>;

/* ---------- DynamicsCompressorNode ---------- */

JSValue
js_compressor_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "DynamicsCompressorNode", js_dynamicscompressornode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::DynamicsCompressorNode> {
    static const node_option<lab::DynamicsCompressorNode> options[] = {
      { "threshold", param_option<lab::DynamicsCompressorNode, &lab::DynamicsCompressorNode::threshold> },
      { "knee", param_option<lab::DynamicsCompressorNode, &lab::DynamicsCompressorNode::knee> },
      { "ratio", param_option<lab::DynamicsCompressorNode, &lab::DynamicsCompressorNode::ratio> },
      { "attack", param_option<lab::DynamicsCompressorNode, &lab::DynamicsCompressorNode::attack> },
      { "release", param_option<lab::DynamicsCompressorNode, &lab::DynamicsCompressorNode::release> },
    };
    auto comp = std::make_shared<lab::DynamicsCompressorNode>(ac);

    return apply_options(ctx, opts, *comp, options) ? nullptr : comp;
  });
}

static JSValue
js_compressor_get_reduction(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<lab::DynamicsCompressorNode> comp;

  if(node_as(ctx, this_val, comp))
    return JS_EXCEPTION;

  return JS_NewFloat64(ctx, comp->reduction()->value());
}

JSClassDef js_dynamicscompressornode_class = {
  .class_name = "DynamicsCompressorNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_dynamicscompressornode_class_id>,
};

static const JSCFunctionListEntry js_dynamicscompressornode_funcs[] = {
  JS_CGETSET_DEF("threshold", (get_prop<lab::DynamicsCompressorNode, &lab::DynamicsCompressorNode::threshold>), NULL),
  JS_CGETSET_DEF("knee", (get_prop<lab::DynamicsCompressorNode, &lab::DynamicsCompressorNode::knee>), NULL),
  JS_CGETSET_DEF("ratio", (get_prop<lab::DynamicsCompressorNode, &lab::DynamicsCompressorNode::ratio>), NULL),
  JS_CGETSET_DEF("attack", (get_prop<lab::DynamicsCompressorNode, &lab::DynamicsCompressorNode::attack>), NULL),
  JS_CGETSET_DEF("release", (get_prop<lab::DynamicsCompressorNode, &lab::DynamicsCompressorNode::release>), NULL),
  JS_CGETSET_DEF("reduction", js_compressor_get_reduction, NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "DynamicsCompressorNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_dynamicscompressornode_members = class_members<js_dynamicscompressornode_funcs>;

} // namespace lsjs
