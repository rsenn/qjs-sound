/* shared state and the wrappers that make JS objects */
#include "common.hpp"

namespace lsjs {

/* ---------- helpers ---------- */

qjsx::class_group<JsAudioNode> audio_nodes;

JsAudioNode*
any_audio_node(JSValueConst v) {
  return audio_nodes.get(v);
}

JsAudioParam*
any_audio_param(JSValueConst v) {
  return qjsx::opaque<JsAudioParam>(v, js_audioparam_class_id);
}

JSValue
make_audio_setting_js(JSContext* ctx, std::shared_ptr<lab::AudioSetting> s) {
  return qjsx::own<JsAudioSetting>(ctx, JS_NewObjectClass(ctx, js_audiosetting_class_id), std::move(s));
}

// Read a 1-D float buffer from either a Float32Array or a plain Array.
int
read_float_array(JSContext* ctx, JSValueConst val, std::vector<float>& out) {
  return qjsx::copy_array(ctx, val, out) ? -1 : 0;
}

JSValue
make_audio_buffer_js(JSContext* ctx, std::shared_ptr<lab::AudioBus> bus) {
  return qjsx::own<JsAudioBuffer>(ctx, JS_NewObjectClass(ctx, js_audiobuffer_class_id), std::move(bus));
}

JSValue
make_audio_node_js(JSContext* ctx, JSClassID class_id, std::shared_ptr<lab::AudioNode> node, AudioContextPtr ac) {
  return qjsx::own<JsAudioNode>(ctx, JS_NewObjectClass(ctx, class_id), std::move(node), std::move(ac));
}

JSValue
make_audio_param_js(JSContext* ctx, std::shared_ptr<lab::AudioParam> param) {
  return qjsx::own<JsAudioParam>(ctx, JS_NewObjectClass(ctx, js_audioparam_class_id), std::move(param));
}

} // namespace lsjs
