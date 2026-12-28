/* RtAudio */
#include "common.hpp"

namespace stkjs {

static JSClassID js_rtaudio_class_id;
static JSValue rtaudio_proto;
static JSValue rtaudio_ctor;

/* ============================================================ */
/* RtAudio -- RtAudio                                         */
/* Device enumeration and stream lifecycle only: bridging         */
/* RtAudio's realtime audio callback into the JS engine would     */
/* mean calling back into QuickJS from RtAudio's own audio        */
/* thread, which is not safe(QuickJS is not thread-safe). Use    */
/* RtWvIn/RtWvOut for actual realtime audio I/O instead.    */
/* ============================================================ */

static JSValue
js_rtaudio_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  int32_t api = RtAudio::UNSPECIFIED;
  if(qjsx::args_from(ctx, 0, argc, argv, api))
    return JS_EXCEPTION;

  RtAudio* a = new RtAudio((RtAudio::Api)api);

  JSValue proto = JS_DupValue(ctx, rtaudio_proto);
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, js_rtaudio_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj)) {
    delete a;
    return obj;
  }

  JS_SetOpaque(obj, a);
  js_set_tostringtag(ctx, obj, "RtAudio");
  return obj;
}

enum {
  METHOD_RTAUDIO_GET_CURRENT_API = 0,
  METHOD_RTAUDIO_GET_DEVICE_COUNT,
  METHOD_RTAUDIO_GET_DEVICE_IDS,
  METHOD_RTAUDIO_GET_DEVICE_NAMES,
  METHOD_RTAUDIO_GET_DEVICE_INFO,
  METHOD_RTAUDIO_GET_DEFAULT_OUTPUT_DEVICE,
  METHOD_RTAUDIO_GET_DEFAULT_INPUT_DEVICE,
  METHOD_RTAUDIO_CLOSE_STREAM,
  METHOD_RTAUDIO_START_STREAM,
  METHOD_RTAUDIO_STOP_STREAM,
  METHOD_RTAUDIO_ABORT_STREAM,
  METHOD_RTAUDIO_GET_ERROR_TEXT,
  METHOD_RTAUDIO_IS_STREAM_OPEN,
  METHOD_RTAUDIO_IS_STREAM_RUNNING,
  METHOD_RTAUDIO_GET_STREAM_TIME,
  METHOD_RTAUDIO_SET_STREAM_TIME,
  METHOD_RTAUDIO_GET_STREAM_LATENCY,
  METHOD_RTAUDIO_GET_STREAM_SAMPLE_RATE,
  METHOD_RTAUDIO_SHOW_WARNINGS,
};

static JSValue
js_rtaudio_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  RtAudio* a;
  JSValue ret = JS_UNDEFINED;

  if(!(a = qjsx::self<RtAudio>(ctx, this_val, js_rtaudio_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_RTAUDIO_GET_CURRENT_API: {
      ret = JS_NewInt32(ctx, a->getCurrentApi());
      break;
    }
    case METHOD_RTAUDIO_GET_DEVICE_COUNT: {
      ret = JS_NewUint32(ctx, a->getDeviceCount());
      break;
    }
    case METHOD_RTAUDIO_GET_DEVICE_IDS: {
      std::vector<unsigned int> ids = a->getDeviceIds();
      JSValue arr = JS_NewArray(ctx);
      for(size_t i = 0; i < ids.size(); i++)
        JS_SetPropertyUint32(ctx, arr, i, JS_NewUint32(ctx, ids[i]));
      ret = arr;
      break;
    }
    case METHOD_RTAUDIO_GET_DEVICE_NAMES: {
      std::vector<std::string> names = a->getDeviceNames();
      JSValue arr = JS_NewArray(ctx);
      for(size_t i = 0; i < names.size(); i++)
        JS_SetPropertyUint32(ctx, arr, i, JS_NewStringLen(ctx, names[i].c_str(), names[i].size()));
      ret = arr;
      break;
    }
    case METHOD_RTAUDIO_GET_DEVICE_INFO: {
      uint32_t deviceId = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, deviceId))
        return JS_EXCEPTION;
      RtAudio::DeviceInfo info = a->getDeviceInfo(deviceId);

      JSValue obj = JS_NewObject(ctx);
      JS_SetPropertyStr(ctx, obj, "id", JS_NewUint32(ctx, info.ID));
      JS_SetPropertyStr(ctx, obj, "name", JS_NewStringLen(ctx, info.name.c_str(), info.name.size()));
      JS_SetPropertyStr(ctx, obj, "outputChannels", JS_NewUint32(ctx, info.outputChannels));
      JS_SetPropertyStr(ctx, obj, "inputChannels", JS_NewUint32(ctx, info.inputChannels));
      JS_SetPropertyStr(ctx, obj, "duplexChannels", JS_NewUint32(ctx, info.duplexChannels));
      JS_SetPropertyStr(ctx, obj, "isDefaultOutput", JS_NewBool(ctx, info.isDefaultOutput));
      JS_SetPropertyStr(ctx, obj, "isDefaultInput", JS_NewBool(ctx, info.isDefaultInput));

      JSValue rates = JS_NewArray(ctx);
      for(size_t i = 0; i < info.sampleRates.size(); i++)
        JS_SetPropertyUint32(ctx, rates, i, JS_NewUint32(ctx, info.sampleRates[i]));
      JS_SetPropertyStr(ctx, obj, "sampleRates", rates);

      JS_SetPropertyStr(ctx, obj, "currentSampleRate", JS_NewUint32(ctx, info.currentSampleRate));
      JS_SetPropertyStr(ctx, obj, "preferredSampleRate", JS_NewUint32(ctx, info.preferredSampleRate));
      JS_SetPropertyStr(ctx, obj, "nativeFormats", JS_NewUint32(ctx, info.nativeFormats));
      ret = obj;
      break;
    }
    case METHOD_RTAUDIO_GET_DEFAULT_OUTPUT_DEVICE: {
      ret = JS_NewUint32(ctx, a->getDefaultOutputDevice());
      break;
    }
    case METHOD_RTAUDIO_GET_DEFAULT_INPUT_DEVICE: {
      ret = JS_NewUint32(ctx, a->getDefaultInputDevice());
      break;
    }
    case METHOD_RTAUDIO_CLOSE_STREAM: {
      a->closeStream();
      break;
    }
    case METHOD_RTAUDIO_START_STREAM: {
      ret = JS_NewInt32(ctx, a->startStream());
      break;
    }
    case METHOD_RTAUDIO_STOP_STREAM: {
      ret = JS_NewInt32(ctx, a->stopStream());
      break;
    }
    case METHOD_RTAUDIO_ABORT_STREAM: {
      ret = JS_NewInt32(ctx, a->abortStream());
      break;
    }
    case METHOD_RTAUDIO_GET_ERROR_TEXT: {
      std::string text = a->getErrorText();
      ret = JS_NewStringLen(ctx, text.c_str(), text.size());
      break;
    }
    case METHOD_RTAUDIO_IS_STREAM_OPEN: {
      ret = JS_NewBool(ctx, a->isStreamOpen());
      break;
    }
    case METHOD_RTAUDIO_IS_STREAM_RUNNING: {
      ret = JS_NewBool(ctx, a->isStreamRunning());
      break;
    }
    case METHOD_RTAUDIO_GET_STREAM_TIME: {
      ret = JS_NewFloat64(ctx, a->getStreamTime());
      break;
    }
    case METHOD_RTAUDIO_SET_STREAM_TIME: {
      double t = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, t))
        return JS_EXCEPTION;
      a->setStreamTime(t);
      break;
    }
    case METHOD_RTAUDIO_GET_STREAM_LATENCY: {
      ret = JS_NewInt64(ctx, a->getStreamLatency());
      break;
    }
    case METHOD_RTAUDIO_GET_STREAM_SAMPLE_RATE: {
      ret = JS_NewUint32(ctx, a->getStreamSampleRate());
      break;
    }
    case METHOD_RTAUDIO_SHOW_WARNINGS: {
      BOOL value = TRUE;
      if(argc > 0)
        value = JS_ToBool(ctx, argv[0]);
      a->showWarnings(value);
      break;
    }
  }

  return ret;
}

static JSClassDef js_rtaudio_class = {
  .class_name = "RtAudio",
  .finalizer = qjsx::finalize_delete<RtAudio, js_rtaudio_class_id>,
};

static const JSCFunctionListEntry js_rtaudio_funcs[] = {
  JS_CFUNC_MAGIC_DEF("getCurrentApi", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_CURRENT_API),
  JS_CFUNC_MAGIC_DEF("getDeviceCount", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEVICE_COUNT),
  JS_CFUNC_MAGIC_DEF("getDeviceIds", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEVICE_IDS),
  JS_CFUNC_MAGIC_DEF("getDeviceNames", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEVICE_NAMES),
  JS_CFUNC_MAGIC_DEF("getDeviceInfo", 1, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEVICE_INFO),
  JS_CFUNC_MAGIC_DEF("getDefaultOutputDevice", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEFAULT_OUTPUT_DEVICE),
  JS_CFUNC_MAGIC_DEF("getDefaultInputDevice", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEFAULT_INPUT_DEVICE),
  JS_CFUNC_MAGIC_DEF("closeStream", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_CLOSE_STREAM),
  JS_CFUNC_MAGIC_DEF("startStream", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_START_STREAM),
  JS_CFUNC_MAGIC_DEF("stopStream", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_STOP_STREAM),
  JS_CFUNC_MAGIC_DEF("abortStream", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_ABORT_STREAM),
  JS_CFUNC_MAGIC_DEF("getErrorText", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_ERROR_TEXT),
  JS_CFUNC_MAGIC_DEF("isStreamOpen", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_IS_STREAM_OPEN),
  JS_CFUNC_MAGIC_DEF("isStreamRunning", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_IS_STREAM_RUNNING),
  JS_CFUNC_MAGIC_DEF("getStreamTime", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_STREAM_TIME),
  JS_CFUNC_MAGIC_DEF("setStreamTime", 1, guarded<js_rtaudio_method>, METHOD_RTAUDIO_SET_STREAM_TIME),
  JS_CFUNC_MAGIC_DEF("getStreamLatency", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_STREAM_LATENCY),
  JS_CFUNC_MAGIC_DEF("getStreamSampleRate", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_STREAM_SAMPLE_RATE),
  JS_CFUNC_MAGIC_DEF("showWarnings", 1, guarded<js_rtaudio_method>, METHOD_RTAUDIO_SHOW_WARNINGS),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "RtAudio", JS_PROP_CONFIGURABLE),
};

void
js_stk_rtaudio_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "RtAudio");
}

void
js_stk_rtaudio_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor;

  /* RtAudio */
  JS_NewClassID(JS_GetRuntime(ctx), &js_rtaudio_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_rtaudio_class_id, &js_rtaudio_class);

  rtaudio_ctor = JS_NewObject(ctx);
  rtaudio_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, rtaudio_proto, js_rtaudio_funcs, countof(js_rtaudio_funcs));
  JS_SetClassProto(ctx, js_rtaudio_class_id, rtaudio_proto);

  if(m) {
    ctor = JS_NewCFunction2(ctx, js_rtaudio_constructor, "RtAudio", 0, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, rtaudio_proto);
    JS_SetModuleExport(ctx, m, "RtAudio", ctor);
  }
}

} // namespace stkjs
