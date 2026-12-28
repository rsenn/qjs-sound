/* the HostApiInfo class */
#include "common.h"

const char*
pa_hostapitype_name(PaHostApiTypeId id) {
  switch(id) {
    case paInDevelopment: return "InDevelopment";
    case paDirectSound: return "DirectSound";
    case paMME: return "MME";
    case paASIO: return "ASIO";
    case paSoundManager: return "SoundManager";
    case paCoreAudio: return "CoreAudio";
    case paOSS: return "OSS";
    case paALSA: return "ALSA";
    case paAL: return "AL";
    case paBeOS: return "BeOS";
    case paWDMKS: return "WDMKS";
    case paJACK: return "JACK";
    case paWASAPI: return "WASAPI";
    case paAudioScienceHPI: return "AudioScienceHPI";
  }
  return NULL;
}

JSClassID js_hostapiinfo_class_id;

static JSValue
js_hostapiinfo_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  JSValue proto, obj = JS_UNDEFINED;

  PaHostApiInfo* hi = js_mallocz(ctx, sizeof(PaHostApiInfo));

  if(argc > 0) {
    int32_t index = -1;
    if(js_arg_int32(ctx, argc, argv, 0, &index))
      return JS_EXCEPTION;
    const PaHostApiInfo* info;

    if((info = Pa_GetHostApiInfo(index))) {
      *hi = *info;
      if(hi->name)
        hi->name = js_strdup(ctx, hi->name);
    }
  }

  /* using new_target to get the prototype is necessary when the class is
   * extended. */
  proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if(JS_IsException(proto))
    goto fail;

  if(!JS_IsObject(proto)) {
    JS_FreeValue(ctx, proto);
    proto = JS_GetClassProto(ctx, js_hostapiinfo_class_id);
  }

  /* using new_target to get the prototype is necessary when the class is
   * extended. */
  obj = JS_NewObjectProtoClass(ctx, proto, js_hostapiinfo_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj))
    goto fail;

  JS_SetOpaque(obj, hi);
  return obj;

fail:
  js_free(ctx, hi);
  JS_FreeValue(ctx, obj);
  return JS_EXCEPTION;
}

JSValue
js_hostapiinfo_wrap(JSContext* ctx, JSValueConst proto, PaHostApiInfo info) {
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, js_hostapiinfo_class_id);

  PaHostApiInfo* hi;

  if(!(hi = js_mallocz(ctx, sizeof(PaHostApiInfo))))
    goto fail;

  if(info.name)
    info.name = js_strdup(ctx, info.name);

  *hi = info;

  JS_SetOpaque(obj, hi);
  return obj;

fail:
  JS_FreeValue(ctx, obj);
  return JS_EXCEPTION;
}

enum {
  HAPROP_STRUCTVERSION = 0,
  HAPROP_TYPE,
  HAPROP_TYPENAME,
  HAPROP_NAME,
  HAPROP_DEVICECOUNT,
  HAPROP_DEFAULTINPUTDEVICE,
  HAPROP_DEFAULTOUTPUTDEVICE,
};

static JSValue
js_hostapiinfo_get(JSContext* ctx, JSValueConst this_val, int magic) {
  PaHostApiInfo* hi;
  JSValue ret = JS_UNDEFINED;

  if(!(hi = JS_GetOpaque2(ctx, this_val, js_hostapiinfo_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case HAPROP_STRUCTVERSION: {
      ret = JS_NewInt32(ctx, hi->structVersion);
      break;
    }
    case HAPROP_TYPE: {
      ret = JS_NewInt32(ctx, hi->type);
      break;
    }
    case HAPROP_TYPENAME: {
      const char* str = pa_hostapitype_name(hi->type);
      ret = str ? JS_NewString(ctx, str) : JS_NULL;
      break;
    }
    case HAPROP_NAME: {
      ret = hi->name ? JS_NewString(ctx, hi->name) : JS_NULL;
      break;
    }
    case HAPROP_DEVICECOUNT: {
      ret = JS_NewInt32(ctx, hi->deviceCount);
      break;
    }
    case HAPROP_DEFAULTINPUTDEVICE: {
      ret = JS_NewInt32(ctx, hi->defaultInputDevice);
      break;
    }
    case HAPROP_DEFAULTOUTPUTDEVICE: {
      ret = JS_NewInt32(ctx, hi->defaultOutputDevice);
      break;
    }
  }

  return ret;
}

static void
js_hostapiinfo_finalizer(JSRuntime* rt, JSValue val) {
  PaHostApiInfo* hi;

  if((hi = JS_GetOpaque(val, js_hostapiinfo_class_id))) {
    js_free_rt(rt, (void*)hi->name);
    js_free_rt(rt, hi);
  }
}

static JSClassDef js_hostapiinfo_class = {
    .class_name = "HostApiInfo",
    .finalizer = js_hostapiinfo_finalizer,
};

static const JSRuntimeClass js_hostapiinfo_classes[] = {
    {&js_hostapiinfo_class_id, &js_hostapiinfo_class}};

static const JSCFunctionListEntry js_hostapiinfo_funcs[] = {
    JS_CGETSET_MAGIC_DEF("structVersion", js_hostapiinfo_get, 0, HAPROP_STRUCTVERSION),
    JS_CGETSET_MAGIC_DEF("type", js_hostapiinfo_get, 0, HAPROP_TYPE),
    JS_CGETSET_MAGIC_DEF("typeName", js_hostapiinfo_get, 0, HAPROP_TYPENAME),
    JS_CGETSET_MAGIC_FLAGS_DEF("name", js_hostapiinfo_get, 0, HAPROP_NAME, JS_PROP_ENUMERABLE),
    JS_CGETSET_MAGIC_DEF("deviceCount", js_hostapiinfo_get, 0, HAPROP_DEVICECOUNT),
    JS_CGETSET_MAGIC_DEF("defaultInputDevice", js_hostapiinfo_get, 0, HAPROP_DEFAULTINPUTDEVICE),
    JS_CGETSET_MAGIC_DEF("defaultOutputDevice", js_hostapiinfo_get, 0, HAPROP_DEFAULTOUTPUTDEVICE),
    JS_PROP_STRING_DEF("[Symbol.toStringTag]", "HostApiInfo", JS_PROP_CONFIGURABLE),
};

void
js_portaudio_hostapiinfo_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "HostApiInfo");
}

int
js_portaudio_hostapiinfo_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor, proto;

  if(js_runtime_classes(ctx, js_hostapiinfo_classes, countof(js_hostapiinfo_classes)))
    return -1;

  ctor = JS_NewCFunction2(ctx, js_hostapiinfo_constructor, "HostApiInfo", 1, JS_CFUNC_constructor, 0);
  proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, proto, js_hostapiinfo_funcs, countof(js_hostapiinfo_funcs));
  JS_SetClassProto(ctx, js_hostapiinfo_class_id, proto);

  if(m)
    JS_SetModuleExport(ctx, m, "HostApiInfo", ctor);

  return 0;
}
