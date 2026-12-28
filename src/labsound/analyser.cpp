/* AnalyserNode */
#include "common.hpp"

namespace lsjs {

JSClassID js_analysernode_class_id;

/* ---------- AnalyserNode ---------- */

/* js_analyser_fftsize: reads an fftSize, a power of two in [32, 32768].
 *
 * returns 0, or -1 with a RangeError (or the conversion's error) thrown
 */
static int
js_analyser_fftsize(JSContext* ctx, JSValueConst value, int32_t* out) {
  double d;

  if(JS_ToFloat64(ctx, &d, value))
    return -1;

  if(!(d >= 32 && d <= 32768) || d != (double)(int32_t)d || ((int32_t)d & ((int32_t)d - 1))) {
    JS_ThrowRangeError(ctx, "AnalyserNode.fftSize must be a power of two in [32, 32768]");
    return -1;
  }

  *out = (int32_t)d;
  return 0;
}

JSValue
js_analyser_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return construct_node(ctx, new_target, argc, argv, "AnalyserNode", js_analysernode_class_id, [&](lab::AudioContext& ac, JSValueConst opts) -> std::shared_ptr<lab::AnalyserNode> {
    static const node_option<lab::AnalyserNode> options[] = {
      { "minDecibels", value_option<lab::AnalyserNode, &lab::AnalyserNode::setMinDecibels> },
      { "maxDecibels", value_option<lab::AnalyserNode, &lab::AnalyserNode::setMaxDecibels> },
      { "smoothingTimeConstant", value_option<lab::AnalyserNode, &lab::AnalyserNode::setSmoothingTimeConstant> },
    };
    int32_t fftSize = -1;

    if(JS_IsObject(opts)) {
      JSValue v;
      if(JS_IsException(v = JS_GetPropertyStr(ctx, opts, "fftSize")))
        return nullptr;
      int err = JS_IsUndefined(v) ? 0 : js_analyser_fftsize(ctx, v, &fftSize);
      JS_FreeValue(ctx, v);
      if(err)
        return nullptr;
    }

    auto an = fftSize == -1 ? std::make_shared<lab::AnalyserNode>(ac) : std::make_shared<lab::AnalyserNode>(ac, fftSize);

    if(apply_options(ctx, opts, *an, options))
      return nullptr;

    // Per LabSound's AnalyserNode.h: an analyser not connected to destination
    // must be registered as an automatic pull node, or it never processes.
    ac.addAutomaticPullNode(an);

    return an;
  });
}

static JSValue
js_analyser_set_fftsize(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<lab::AnalyserNode> an;
  JsAudioNode* w;
  int32_t fftSize;

  if(node_as(ctx, this_val, an, &w) || js_analyser_fftsize(ctx, value, &fftSize))
    return JS_EXCEPTION;

  lab::ContextRenderLock renderLock(w->ctx.get(), "AnalyserNode.fftSize");
  an->setFftSize(renderLock, fftSize);
  return JS_UNDEFINED;
}

enum {
  AN_METHOD_GET_FLOAT_FREQUENCY_DATA,
  AN_METHOD_GET_BYTE_FREQUENCY_DATA,
  AN_METHOD_GET_FLOAT_TIME_DOMAIN_DATA,
  AN_METHOD_GET_BYTE_TIME_DOMAIN_DATA,
};

// Fills the caller's T array(Float32Array or Uint8Array) with at most limit
// values produced by fill(vector<T>&); throws if the argument is another type.
template <class T, class F>
static JSValue
analyser_fill(JSContext* ctx, JSValueConst dest_val, size_t limit, F fill) {
  qjsx::array_view<T> dest;
  if(qjsx::get_array(ctx, dest_val, dest))
    return JS_EXCEPTION;

  std::vector<T> data(std::min(dest.size, limit));
  fill(data);
  std::copy(data.begin(), data.end(), dest.begin());
  return JS_UNDEFINED;
}

static JSValue
js_analyser_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  std::shared_ptr<lab::AnalyserNode> an;

  if(node_as(ctx, this_val, an))
    return JS_EXCEPTION;

  if(argc < 1)
    return JS_ThrowTypeError(ctx, "requires a typed array argument");

  // required size per spec: frequencyBinCount for frequency-domain data,
  // fftSize for time-domain data. Only fill as many values as the smaller
  // of that and what the caller's array can hold, per spec.
  switch(magic) {
    case AN_METHOD_GET_FLOAT_FREQUENCY_DATA:
      return analyser_fill<float>(ctx, argv[0], an->frequencyBinCount(), [&](std::vector<float>& d) {
        an->getFloatFrequencyData(d);
      });
    case AN_METHOD_GET_BYTE_FREQUENCY_DATA: {
      bool resample = false;
      if(argc > 1 && qjsx::value(ctx, argv[1], resample))
        return JS_EXCEPTION;
      return analyser_fill<uint8_t>(ctx, argv[0], an->frequencyBinCount(), [&](std::vector<uint8_t>& d) {
        an->getByteFrequencyData(d, resample);
      });
    }
    case AN_METHOD_GET_FLOAT_TIME_DOMAIN_DATA:
      return analyser_fill<float>(ctx, argv[0], an->fftSize(), [&](std::vector<float>& d) { an->getFloatTimeDomainData(d); });
    case AN_METHOD_GET_BYTE_TIME_DOMAIN_DATA:
      return analyser_fill<uint8_t>(ctx, argv[0], an->fftSize(), [&](std::vector<uint8_t>& d) { an->getByteTimeDomainData(d); });
  }
  return JS_UNDEFINED;
}

JSClassDef js_analysernode_class = {
  .class_name = "AnalyserNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_analysernode_class_id>,
};

static const JSCFunctionListEntry js_analysernode_funcs[] = {
  JS_CGETSET_DEF("fftSize", (get_prop<lab::AnalyserNode, &lab::AnalyserNode::fftSize>), js_analyser_set_fftsize),
  JS_CGETSET_DEF("frequencyBinCount", (get_prop<lab::AnalyserNode, &lab::AnalyserNode::frequencyBinCount>), NULL),
  JS_CGETSET_DEF("minDecibels", (get_prop<lab::AnalyserNode, &lab::AnalyserNode::minDecibels>), (set_prop<lab::AnalyserNode, &lab::AnalyserNode::setMinDecibels>)),
  JS_CGETSET_DEF("maxDecibels", (get_prop<lab::AnalyserNode, &lab::AnalyserNode::maxDecibels>), (set_prop<lab::AnalyserNode, &lab::AnalyserNode::setMaxDecibels>)),
  JS_CGETSET_DEF("smoothingTimeConstant", (get_prop<lab::AnalyserNode, &lab::AnalyserNode::smoothingTimeConstant>), (set_prop<lab::AnalyserNode, &lab::AnalyserNode::setSmoothingTimeConstant>)),
  JS_CFUNC_MAGIC_DEF("getFloatFrequencyData", 1, js_analyser_method, AN_METHOD_GET_FLOAT_FREQUENCY_DATA),
  JS_CFUNC_MAGIC_DEF("getByteFrequencyData", 1, js_analyser_method, AN_METHOD_GET_BYTE_FREQUENCY_DATA),
  JS_CFUNC_MAGIC_DEF("getFloatTimeDomainData", 1, js_analyser_method, AN_METHOD_GET_FLOAT_TIME_DOMAIN_DATA),
  JS_CFUNC_MAGIC_DEF("getByteTimeDomainData", 1, js_analyser_method, AN_METHOD_GET_BYTE_TIME_DOMAIN_DATA),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AnalyserNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_analysernode_members = class_members<js_analysernode_funcs>;

} // namespace lsjs
