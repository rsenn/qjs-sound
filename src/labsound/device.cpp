/* destination, listener and device */
#include "common.hpp"

namespace lsjs {

JSClassID js_audiodevice_class_id;
JSClassID js_audiolistener_class_id;
JSClassID js_audiodestinationnode_class_id;

/* ---------- AudioDestinationNode ---------- */

static JSValue
js_audiodestinationnode_get_name(JSContext* ctx, JSValueConst this_val) {
  JsAudioNode* w;
  if(!(w = qjsx::self<JsAudioNode>(ctx, this_val, js_audiodestinationnode_class_id)))
    return JS_EXCEPTION;
  return JS_NewString(ctx, w->node->name());
}

JSValue
js_audiodestinationnode_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return JS_ThrowTypeError(ctx, "use AudioContext.destination instead");
}

JSClassDef js_audiodestinationnode_class = {
  .class_name = "AudioDestinationNode",
  .finalizer = qjsx::finalize<JsAudioNode, js_audiodestinationnode_class_id>,
};

static const JSCFunctionListEntry js_audiodestinationnode_funcs[] = {
  JS_CGETSET_DEF("name", js_audiodestinationnode_get_name, NULL),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioDestinationNode", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_audiodestinationnode_members = class_members<js_audiodestinationnode_funcs>;

/* ---------- AudioListener(kept minimal) ---------- */

JSValue
js_audiolistener_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  AudioListenerPtr al(std::make_shared<lab::AudioListener>());
  JSValue obj;
  if(JS_IsException(obj = qjsx::wrap<AudioListenerPtr>(ctx, new_target, js_audiolistener_class_id, std::move(al))))
    return obj;
  return obj;
}

JSClassDef js_audiolistener_class = {
  .class_name = "AudioListener",
  .finalizer = qjsx::finalize<AudioListenerPtr, js_audiolistener_class_id>,
};

static const JSCFunctionListEntry js_audiolistener_funcs[] = {
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioListener", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_audiolistener_members = class_members<js_audiolistener_funcs>;

/* ---------- AudioDevice(kept) ---------- */

JSValue
js_audiodevice_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
#ifdef SOUND_NO_REALTIME
  return JS_ThrowInternalError(ctx, "AudioDevice: no real-time audio on this platform");
#else
  AudioDevicePtr ad;
  /* RtAudio throws when the machine has no audio device; uncaught it aborts the process */
  try {
    auto cfg = get_default_device_config();
    ad = std::make_shared<lab::AudioDevice_RtAudio>(cfg.first, cfg.second);
  } catch(const std::exception& e) {
    return JS_ThrowInternalError(ctx, "AudioDevice: %s", e.what());
  }
  JSValue obj;
  if(JS_IsException(obj = qjsx::wrap<AudioDevicePtr>(ctx, new_target, js_audiodevice_class_id, std::move(ad))))
    return obj;
  return obj;
#endif
}

enum {
  DEVICE_DESTINATION_NODE,
};

static JSValue
js_audiodevice_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  AudioDevicePtr* sad;
  if(!(sad = qjsx::self<AudioDevicePtr>(ctx, this_val, js_audiodevice_class_id)))
    return JS_EXCEPTION;
  if(magic == DEVICE_DESTINATION_NODE) {
    JsAudioNode* w;
    if(!(w = qjsx::self<JsAudioNode>(ctx, value, js_audiodestinationnode_class_id)))
      return JS_ThrowInternalError(ctx, "value must be AudioDestinationNode");
    auto dest = std::dynamic_pointer_cast<lab::AudioDestinationNode>(w->node);
    if(!dest)
      return JS_ThrowInternalError(ctx, "value must be AudioDestinationNode");
    (*sad)->setDestinationNode(dest);
  }
  return JS_UNDEFINED;
}

JSClassDef js_audiodevice_class = {
  .class_name = "AudioDevice",
  .finalizer = qjsx::finalize<AudioDevicePtr, js_audiodevice_class_id>,
};

static const JSCFunctionListEntry js_audiodevice_funcs[] = {
  JS_CGETSET_MAGIC_DEF("destinationNode", 0, js_audiodevice_set, DEVICE_DESTINATION_NODE),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioDevice", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_audiodevice_members = class_members<js_audiodevice_funcs>;

} // namespace lsjs
