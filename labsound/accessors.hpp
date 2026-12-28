/* templates for node wrappers, their properties and constructor options;
 * included by common.hpp */
#ifndef LABSOUND_ACCESSORS_HPP
#define LABSOUND_ACCESSORS_HPP

#include "common.hpp"

namespace lsjs {

/* node_class: JS class name and id of each node type node_as() accepts */
template <class T> struct node_class;

template <> struct node_class<lab::GainNode> {
  static constexpr const char* name = "GainNode";
  static constexpr JSClassID* id = &js_gainnode_class_id;
};

template <> struct node_class<lab::BiquadFilterNode> {
  static constexpr const char* name = "BiquadFilterNode";
  static constexpr JSClassID* id = &js_biquadfilternode_class_id;
};

template <> struct node_class<lab::SampledAudioNode> {
  static constexpr const char* name = "SampledAudioNode";
  static constexpr JSClassID* id = &js_audiobuffersourcenode_class_id;
};

template <> struct node_class<lab::NoiseNode> {
  static constexpr const char* name = "NoiseNode";
  static constexpr JSClassID* id = &js_noisenode_class_id;
};

template <> struct node_class<lab::DelayNode> {
  static constexpr const char* name = "DelayNode";
  static constexpr JSClassID* id = &js_delaynode_class_id;
};

template <> struct node_class<lab::IIRFilterNode> {
  static constexpr const char* name = "IIRFilterNode";
  static constexpr JSClassID* id = &js_iirfilternode_class_id;
};

template <> struct node_class<lab::WaveShaperNode> {
  static constexpr const char* name = "WaveShaperNode";
  static constexpr JSClassID* id = &js_waveshapernode_class_id;
};

template <> struct node_class<lab::StereoPannerNode> {
  static constexpr const char* name = "StereoPannerNode";
  static constexpr JSClassID* id = &js_stereopannernode_class_id;
};

template <> struct node_class<lab::ConvolverNode> {
  static constexpr const char* name = "ConvolverNode";
  static constexpr JSClassID* id = &js_convolvernode_class_id;
};

template <> struct node_class<lab::AnalyserNode> {
  static constexpr const char* name = "AnalyserNode";
  static constexpr JSClassID* id = &js_analysernode_class_id;
};

template <> struct node_class<lab::DynamicsCompressorNode> {
  static constexpr const char* name = "DynamicsCompressorNode";
  static constexpr JSClassID* id = &js_dynamicscompressornode_class_id;
};

template <> struct node_class<lab::ConstantSourceNode> {
  static constexpr const char* name = "ConstantSourceNode";
  static constexpr JSClassID* id = &js_constantsourcenode_class_id;
};

template <> struct node_class<lab::OscillatorNode> {
  static constexpr const char* name = "OscillatorNode";
  static constexpr JSClassID* id = &js_oscillatornode_class_id;
};

/* this_val's node as a T, e.g. lab::GainNode from the type of out.
 *
 *   JsAudioNode**  wrapper  optional, receives this_val's wrapper
 *
 *   returns  0, or -1 with an exception thrown
 */
template <class T>
int
node_as(JSContext* ctx, JSValueConst this_val, std::shared_ptr<T>& out, JsAudioNode** wrapper = nullptr) {
  JsAudioNode* w;

  if(!(w = qjsx::self<JsAudioNode>(ctx, this_val, *node_class<T>::id)))
    return -1;

  if(!(out = qjsx::cast_shared<T>(ctx, w->node, node_class<T>::name)))
    return -1;

  if(wrapper)
    *wrapper = w;

  return 0;
}

/* the body of a node constructor: `new <name>(context, options)`.
 *
 *   Make  make  (ac, options) -> node, nullptr with an exception thrown.
 *               options is argv[1], JS_UNDEFINED unless it is an object
 *   Init  init  (obj) -> 0, or -1 with an exception thrown
 */
template <class Make, class Init>
JSValue
construct_node(
    JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], const char* name, JSClassID class_id, Make make,
    Init init
) {
  AudioContextPtr ac;
  JSValue obj;

  if(argc < 1)
    return JS_ThrowTypeError(ctx, "%s requires an AudioContext", name);

  if(qjsx::get_opaque(ctx, argv[0], js_audiocontext_class_id, ac))
    return JS_EXCEPTION;

  auto node = make(*ac, argc > 1 && JS_IsObject(argv[1]) ? argv[1] : JS_UNDEFINED);

  if(!node)
    return JS_EXCEPTION;

  if(JS_IsException(obj = qjsx::wrap(ctx, new_target, class_id, JsAudioNode{ std::static_pointer_cast<lab::AudioNode>(node), ac })))
    return obj;

  if(init(obj)) {
    JS_FreeValue(ctx, obj);
    return JS_EXCEPTION;
  }

  anchor_node_in_context(ctx, argv[0], obj);
  return obj;
}

template <class Make>
JSValue
construct_node(
    JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], const char* name, JSClassID class_id, Make make
) {
  return construct_node(ctx, new_target, argc, argv, name, class_id, make, [](JSValueConst) { return 0; });
}

/* ---------- node property accessors ----------
 *
 * ```c++
 * (get_prop<lab::GainNode, &lab::GainNode::gain>)          // AudioParam
 * (set_prop<lab::ConvolverNode, &lab::ConvolverNode::setNormalize>)
 * (get_enum<T, &T::type, names>), (set_enum<T, &T::setType, names>)
 * ```
 */

/* the JS value of what a node getter returns */
template <class V>
JSValue
new_prop(JSContext* ctx, V v) {
  if constexpr(std::is_same_v<V, bool>)
    return JS_NewBool(ctx, v);
  else if constexpr(std::is_floating_point_v<V>)
    return JS_NewFloat64(ctx, v);
  else
    return JS_NewInt64(ctx, static_cast<int64_t>(v));
}

inline JSValue
new_prop(JSContext* ctx, std::shared_ptr<lab::AudioParam> param) {
  return make_audio_param_js(ctx, std::move(param));
}

inline JSValue
new_prop(JSContext* ctx, std::shared_ptr<lab::AudioSetting> setting) {
  return make_audio_setting_js(ctx, std::move(setting));
}

/* names the argument type of a setter, never called */
template <class C, class A> A setter_arg(void (C::*)(A));

/* index of s in names, of the first name when s is none of them.
 * names is indexed by the enum value, nullptr for a value without name */
template <size_t N>
int
enum_value(const char* s, const char* const (&names)[N]) {
  int first = -1;

  for(size_t i = 0; i < N; i++) {
    if(!names[i])
      continue;
    if(s && !strcmp(s, names[i]))
      return i;
    if(first < 0)
      first = i;
  }

  return first;
}

template <class T, auto Get>
JSValue
get_prop(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<T> n;

  if(node_as(ctx, this_val, n))
    return JS_EXCEPTION;

  return new_prop(ctx, ((*n).*Get)());
}

template <class T, auto Set>
JSValue
set_prop(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<T> n;
  decltype(setter_arg(Set)) v;

  if(node_as(ctx, this_val, n) || qjsx::value(ctx, value, v))
    return JS_EXCEPTION;

  ((*n).*Set)(v);
  return JS_UNDEFINED;
}

template <class T, auto Get, auto& Names>
JSValue
get_enum(JSContext* ctx, JSValueConst this_val) {
  std::shared_ptr<T> n;
  int v;

  if(node_as(ctx, this_val, n))
    return JS_EXCEPTION;

  v = static_cast<int>(((*n).*Get)());

  if(v < 0 || v >= static_cast<int>(std::size(Names)) || !Names[v])
    v = enum_value(nullptr, Names);

  return JS_NewString(ctx, Names[v]);
}

/* Strict throws TypeError for a value that is not a string, else it is
 * converted */
template <class T, auto Set, auto& Names, bool Strict = false>
JSValue
set_enum(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  std::shared_ptr<T> n;
  const char* s = nullptr;

  if(node_as(ctx, this_val, n))
    return JS_EXCEPTION;

  if constexpr(Strict) {
    if(qjsx::value(ctx, value, s))
      return JS_EXCEPTION;
  } else if(!(s = JS_ToCString(ctx, value))) {
    return JS_EXCEPTION;
  }

  ((*n).*Set)(static_cast<decltype(setter_arg(Set))>(enum_value(s, Names)));
  JS_FreeCString(ctx, s);
  return JS_UNDEFINED;
}

/* ---------- node constructor options ----------
 *
 * ```c++
 * static const node_option<lab::GainNode> options[] = {
 *     {"gain", param_option<lab::GainNode, &lab::GainNode::gain>},
 * };
 * ```
 */

/* one member of a node's options object */
template <class T> struct node_option {
  const char* name;
  int (*apply)(JSContext*, JSValueConst, T&); /**< 0, or -1 with an exception */
};

/* sets the value of the AudioParam Get returns */
template <class T, auto Get>
int
param_option(JSContext* ctx, JSValueConst value, T& node) {
  float v;

  if(qjsx::value(ctx, value, v))
    return -1;

  (node.*Get)()->setValue(v);
  return 0;
}

template <class T, auto Set>
int
value_option(JSContext* ctx, JSValueConst value, T& node) {
  decltype(setter_arg(Set)) v;

  if(qjsx::value(ctx, value, v))
    return -1;

  (node.*Set)(v);
  return 0;
}

/* a value that is not a string throws TypeError */
template <class T, auto Set, auto& Names>
int
enum_option(JSContext* ctx, JSValueConst value, T& node) {
  const char* s;

  if(qjsx::value(ctx, value, s))
    return -1;

  (node.*Set)(static_cast<decltype(setter_arg(Set))>(enum_value(s, Names)));
  qjsx::release(ctx, s);
  return 0;
}

/* applies each member of opts that is not undefined, in table order.
 * returns 0, or -1 with an exception thrown */
template <class T, size_t N>
int
apply_options(JSContext* ctx, JSValueConst opts, T& node, const node_option<T> (&table)[N]) {
  JSValue v;
  int err;

  if(!JS_IsObject(opts))
    return 0;

  for(const node_option<T>& o : table) {
    if(JS_IsException(v = JS_GetPropertyStr(ctx, opts, o.name)))
      return -1;

    err = JS_IsUndefined(v) ? 0 : o.apply(ctx, v, node);
    JS_FreeValue(ctx, v);

    if(err)
      return -1;
  }

  return 0;
}

} // namespace lsjs

#endif /* LABSOUND_ACCESSORS_HPP */
