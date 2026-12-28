/* the PaDeviceInfo class */
#include "common.h"

JSClassID js_padeviceinfo_class_id;

static JSValue
js_padeviceinfo_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  JSValue proto, obj = JS_UNDEFINED;

  PaDeviceInfo* di = js_mallocz(ctx, sizeof(PaDeviceInfo));

  if(argc > 0) {
    int32_t index = -1;
    if(js_arg_int32(ctx, argc, argv, 0, &index))
      return JS_EXCEPTION;
    const PaDeviceInfo* info;

    if((info = Pa_GetDeviceInfo(index)))
      *di = *info;
  }

  /* using new_target to get the prototype is necessary when the class is
   * extended. */
  proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if(JS_IsException(proto))
    goto fail;

  if(!JS_IsObject(proto)) {
    JS_FreeValue(ctx, proto);
    proto = JS_GetClassProto(ctx, js_padeviceinfo_class_id);
  }

  /* using new_target to get the prototype is necessary when the class is
   * extended. */
  obj = JS_NewObjectProtoClass(ctx, proto, js_padeviceinfo_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj))
    goto fail;

  JS_SetOpaque(obj, di);
  return obj;

fail:
  JS_FreeValue(ctx, obj);
  return JS_EXCEPTION;
}

JSValue
js_padeviceinfo_wrap(JSContext* ctx, JSValueConst proto, PaDeviceInfo info) {
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, js_padeviceinfo_class_id);

  PaDeviceInfo* di;

  if(!(di = js_mallocz(ctx, sizeof(PaDeviceInfo))))
    goto fail;

  if(info.name)
    info.name = js_strdup(ctx, info.name);

  *di = info;

  JS_SetOpaque(obj, di);
  return obj;

fail:
  JS_FreeValue(ctx, obj);
  return JS_EXCEPTION;
}

enum {
  PROP_STRUCTVERSION,
  PROP_NAME,
  PROP_HOSTAPI,
  PROP_MAXINPUTCHANNELS,
  PROP_MAXOUTPUTCHANNELS,
  PROP_DEFAULTLOWINPUTLATENCY,
  PROP_DEFAULTLOWOUTPUTLATENCY,
  PROP_DEFAULTHIGHINPUTLATENCY,
  PROP_DEFAULTHIGHOUTPUTLATENCY,
  PROP_DEFAULTSAMPLERATE,

};

static JSValue
js_padeviceinfo_get(JSContext* ctx, JSValueConst this_val, int magic) {
  PaDeviceInfo* di;
  JSValue ret = JS_UNDEFINED;

  if(!(di = JS_GetOpaque2(ctx, this_val, js_padeviceinfo_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_STRUCTVERSION: {
      ret = JS_NewInt32(ctx, di->structVersion);
      break;
    }
    case PROP_NAME: {
      ret = di->name ? JS_NewString(ctx, di->name) : JS_NULL;
      break;
    }
    case PROP_HOSTAPI: {
      ret = JS_NewInt32(ctx, di->hostApi);
      break;
    }
    case PROP_MAXINPUTCHANNELS: {
      ret = JS_NewInt32(ctx, di->maxInputChannels);
      break;
    }
    case PROP_MAXOUTPUTCHANNELS: {
      ret = JS_NewInt32(ctx, di->maxOutputChannels);
      break;
    }
    case PROP_DEFAULTLOWINPUTLATENCY: {
      ret = JS_NewFloat64(ctx, di->defaultLowInputLatency);
      break;
    }
    case PROP_DEFAULTLOWOUTPUTLATENCY: {
      ret = JS_NewFloat64(ctx, di->defaultLowOutputLatency);
      break;
    }
    case PROP_DEFAULTHIGHINPUTLATENCY: {
      ret = JS_NewFloat64(ctx, di->defaultHighInputLatency);
      break;
    }
    case PROP_DEFAULTHIGHOUTPUTLATENCY: {
      ret = JS_NewFloat64(ctx, di->defaultHighOutputLatency);
      break;
    }
    case PROP_DEFAULTSAMPLERATE: {
      ret = JS_NewFloat64(ctx, di->defaultSampleRate);
      break;
    }
  }

  return ret;
}

static JSValue
js_padeviceinfo_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  PaDeviceInfo* di;
  JSValue ret = JS_UNDEFINED;

  if(!(di = JS_GetOpaque2(ctx, this_val, js_padeviceinfo_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_STRUCTVERSION: {
      break;
    }
    case PROP_NAME: {
      const char* str;
      if((str = JS_ToCString(ctx, value))) {
        if(di->name)
          js_free(ctx, di->name);
        di->name = js_strdup(ctx, str);
      }
      break;
    }
    case PROP_HOSTAPI: {
      int32_t n;
      if(js_value_int32(ctx, value, &n))
        return JS_EXCEPTION;
      di->hostApi = n;
      break;
    }
    case PROP_MAXINPUTCHANNELS: {
      int32_t n;
      if(js_value_int32(ctx, value, &n))
        return JS_EXCEPTION;
      di->maxInputChannels = n;

      break;
    }
    case PROP_MAXOUTPUTCHANNELS: {
      int32_t n;
      if(js_value_int32(ctx, value, &n))
        return JS_EXCEPTION;
      di->maxOutputChannels = n;
      break;
    }
    case PROP_DEFAULTLOWINPUTLATENCY: {
      double d;
      if(js_value_float64(ctx, value, &d))
        return JS_EXCEPTION;
      di->defaultLowInputLatency = d;
      break;
    }
    case PROP_DEFAULTLOWOUTPUTLATENCY: {
      double d;
      if(js_value_float64(ctx, value, &d))
        return JS_EXCEPTION;
      di->defaultLowOutputLatency = d;
      break;
    }
    case PROP_DEFAULTHIGHINPUTLATENCY: {
      double d;
      if(js_value_float64(ctx, value, &d))
        return JS_EXCEPTION;
      di->defaultHighInputLatency = d;
      break;
    }
    case PROP_DEFAULTHIGHOUTPUTLATENCY: {
      double d;
      if(js_value_float64(ctx, value, &d))
        return JS_EXCEPTION;
      di->defaultHighOutputLatency = d;
      break;
    }
    case PROP_DEFAULTSAMPLERATE: {
      double d;
      if(js_value_float64(ctx, value, &d))
        return JS_EXCEPTION;
      di->defaultSampleRate = d;
      break;
    }
  }

  return ret;
}

static void
js_padeviceinfo_finalizer(JSRuntime* rt, JSValue val) {
  PaDeviceInfo* di;

  if((di = JS_GetOpaque(val, js_padeviceinfo_class_id))) {
    js_free_rt(rt, di->name);
    js_free_rt(rt, di);
  }
}

static JSClassDef js_padeviceinfo_class = {
    .class_name = "PaDeviceInfo",
    .finalizer = js_padeviceinfo_finalizer,
};

static const JSRuntimeClass js_padeviceinfo_classes[] = {
    {&js_padeviceinfo_class_id, &js_padeviceinfo_class}};

static const JSCFunctionListEntry js_padeviceinfo_funcs[] = {
    JS_CGETSET_MAGIC_DEF("structVersion", js_padeviceinfo_get, js_padeviceinfo_set, PROP_STRUCTVERSION),
    JS_CGETSET_MAGIC_FLAGS_DEF("name", js_padeviceinfo_get, js_padeviceinfo_set, PROP_NAME, JS_PROP_ENUMERABLE),
    JS_CGETSET_MAGIC_DEF("hostApi", js_padeviceinfo_get, js_padeviceinfo_set, PROP_HOSTAPI),
    JS_CGETSET_MAGIC_DEF("maxInputChannels", js_padeviceinfo_get, js_padeviceinfo_set, PROP_MAXINPUTCHANNELS),
    JS_CGETSET_MAGIC_DEF("maxOutputChannels", js_padeviceinfo_get, js_padeviceinfo_set, PROP_MAXOUTPUTCHANNELS),
    JS_CGETSET_MAGIC_DEF("defaultLowInputLatency", js_padeviceinfo_get, js_padeviceinfo_set, PROP_DEFAULTLOWINPUTLATENCY),
    JS_CGETSET_MAGIC_DEF("defaultLowOutputLatency", js_padeviceinfo_get, js_padeviceinfo_set, PROP_DEFAULTLOWOUTPUTLATENCY),
    JS_CGETSET_MAGIC_DEF("defaultHighInputLatency", js_padeviceinfo_get, js_padeviceinfo_set, PROP_DEFAULTHIGHINPUTLATENCY),
    JS_CGETSET_MAGIC_DEF("defaultHighOutputLatency", js_padeviceinfo_get, js_padeviceinfo_set, PROP_DEFAULTHIGHOUTPUTLATENCY),
    JS_CGETSET_MAGIC_DEF("defaultSampleRate", js_padeviceinfo_get, js_padeviceinfo_set, PROP_DEFAULTSAMPLERATE),
    JS_PROP_STRING_DEF("[Symbol.toStringTag]", "PaDeviceInfo", JS_PROP_CONFIGURABLE),
};

void
js_portaudio_deviceinfo_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "PaDeviceInfo");
}

int
js_portaudio_deviceinfo_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor, proto;

  if(js_runtime_classes(ctx, js_padeviceinfo_classes, countof(js_padeviceinfo_classes)))
    return -1;

  ctor = JS_NewCFunction2(ctx, js_padeviceinfo_constructor, "PaDeviceInfo", 1, JS_CFUNC_constructor, 0);
  proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, proto, js_padeviceinfo_funcs, countof(js_padeviceinfo_funcs));
  JS_SetClassProto(ctx, js_padeviceinfo_class_id, proto);

  if(m)
    JS_SetModuleExport(ctx, m, "PaDeviceInfo", ctor);

  return 0;
}
