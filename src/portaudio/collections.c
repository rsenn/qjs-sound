/* the devices and hostApis array-like objects */
#include "common.h"

/* a PortAudio count, which is an error code before Pa_Initialize() */
static uint32_t
js_pa_count(int count) {
  return count < 0 ? 0 : count;
}

static JSClassID js_padevices_class_id;

static BOOL
js_padevices_get_own_property(JSContext* ctx, JSPropertyDescriptor* pdesc, JSValueConst obj, JSAtom prop) {

  if(prop & (1 << 31)) {
    int32_t index;

    if((index = prop & (~(1 << 31))) >= 0) {
      const PaDeviceInfo* info;

      if(!(info = Pa_GetDeviceInfo(index)))
        return FALSE;

      if(pdesc) {
          pdesc->flags = JS_PROP_ENUMERABLE;
          JSValue proto = JS_GetClassProto(ctx, js_padeviceinfo_class_id);

          pdesc->value = js_padeviceinfo_wrap(ctx, proto, *info);
          JS_FreeValue(ctx, proto);
          pdesc->getter = JS_UNDEFINED;
          pdesc->setter = JS_UNDEFINED;
        }

      return TRUE;
    }
  }

  const char* key;
  BOOL ret = FALSE;

  if((key = JS_AtomToCString(ctx, prop))) {
    if(!strcmp(key, "length")) {
      if(pdesc) {
        pdesc->flags = JS_PROP_ENUMERABLE;
        pdesc->value = JS_NewUint32(ctx, js_pa_count(Pa_GetDeviceCount()));
        pdesc->getter = JS_UNDEFINED;
        pdesc->setter = JS_UNDEFINED;
      }

      ret = TRUE;
    } else if(!strcmp(key, "defaultInput")) {
      if(pdesc) {
        pdesc->flags = JS_PROP_ENUMERABLE;
        pdesc->value = JS_NewInt32(ctx, Pa_GetDefaultInputDevice());
        pdesc->getter = JS_UNDEFINED;
        pdesc->setter = JS_UNDEFINED;
      }

      ret = TRUE;
    } else if(!strcmp(key, "defaultOutput")) {
      if(pdesc) {
        pdesc->flags = JS_PROP_ENUMERABLE;
        pdesc->value = JS_NewInt32(ctx, Pa_GetDefaultOutputDevice());
        pdesc->getter = JS_UNDEFINED;
        pdesc->setter = JS_UNDEFINED;
      }

      ret = TRUE;
    }

    JS_FreeCString(ctx, key);
  }

  return ret;
}

static int
js_padevices_get_own_property_names(JSContext* ctx, JSPropertyEnum** ptab, uint32_t* plen, JSValueConst obj) {
  uint32_t i, len = js_pa_count(Pa_GetDeviceCount());
  JSPropertyEnum* props;

  if(!(props = js_malloc(ctx, sizeof(JSPropertyEnum) * (len ? len : 1))))
    return -1;

  for(i = 0; i < len; i++) {
    props[i].is_enumerable = TRUE;
    props[i].atom = JS_NewAtomUInt32(ctx, i);
  }

  *ptab = props;
  *plen = len;
  return 0;
}

static void
js_padevices_finalizer(JSRuntime* rt, JSValue val) {
  /*PaDevices* sp;

  if((sp = JS_GetOpaque(val, js_padevices_class_id))) {
    js_free_rt(rt, sp);
  }*/
}

static JSClassExoticMethods js_padevices_exotic_methods = {
    .get_own_property = js_padevices_get_own_property,
    .get_own_property_names = js_padevices_get_own_property_names,
};

static JSClassDef js_padevices_class = {
    .class_name = "PaDevices",
    .finalizer = js_padevices_finalizer,
    .exotic = &js_padevices_exotic_methods,
};

static const JSRuntimeClass js_padevices_classes[] = {
    {&js_padevices_class_id, &js_padevices_class}};

static const JSCFunctionListEntry js_padevices_funcs[] = {
    JS_PROP_STRING_DEF("[Symbol.toStringTag]", "PaDevices", JS_PROP_CONFIGURABLE),
};

static JSClassID js_pahostapis_class_id;

static BOOL
js_pahostapis_get_own_property(JSContext* ctx, JSPropertyDescriptor* pdesc, JSValueConst obj, JSAtom prop) {

  if(prop & (1 << 31)) {
    int32_t index;

    if((index = prop & (~(1 << 31))) >= 0) {
      const PaHostApiInfo* info;

      if(!(info = Pa_GetHostApiInfo(index)))
        return FALSE;

      if(pdesc) {
          pdesc->flags = JS_PROP_ENUMERABLE;
          JSValue proto = JS_GetClassProto(ctx, js_hostapiinfo_class_id);

          pdesc->value = js_hostapiinfo_wrap(ctx, proto, *info);
          JS_FreeValue(ctx, proto);
          pdesc->getter = JS_UNDEFINED;
          pdesc->setter = JS_UNDEFINED;
        }

      return TRUE;
    }
  }

  const char* key;
  BOOL ret = FALSE;

  if((key = JS_AtomToCString(ctx, prop))) {
    if(!strcmp(key, "length")) {
      if(pdesc) {
        pdesc->flags = JS_PROP_ENUMERABLE;
        pdesc->value = JS_NewUint32(ctx, js_pa_count(Pa_GetHostApiCount()));
        pdesc->getter = JS_UNDEFINED;
        pdesc->setter = JS_UNDEFINED;
      }

      ret = TRUE;
    } else if(!strcmp(key, "default")) {
      if(pdesc) {
        pdesc->flags = JS_PROP_ENUMERABLE;
        pdesc->value = JS_NewInt32(ctx, Pa_GetDefaultHostApi());
        pdesc->getter = JS_UNDEFINED;
        pdesc->setter = JS_UNDEFINED;
      }

      ret = TRUE;
    }

    JS_FreeCString(ctx, key);
  }

  return ret;
}

static int
js_pahostapis_get_own_property_names(JSContext* ctx, JSPropertyEnum** ptab, uint32_t* plen, JSValueConst obj) {
  uint32_t i, len = js_pa_count(Pa_GetHostApiCount());
  JSPropertyEnum* props;

  if(!(props = js_malloc(ctx, sizeof(JSPropertyEnum) * (len ? len : 1))))
    return -1;

  for(i = 0; i < len; i++) {
    props[i].is_enumerable = TRUE;
    props[i].atom = JS_NewAtomUInt32(ctx, i);
  }

  *ptab = props;
  *plen = len;
  return 0;
}

static void
js_pahostapis_finalizer(JSRuntime* rt, JSValue val) {
}

static JSClassExoticMethods js_pahostapis_exotic_methods = {
    .get_own_property = js_pahostapis_get_own_property,
    .get_own_property_names = js_pahostapis_get_own_property_names,
};

static JSClassDef js_pahostapis_class = {
    .class_name = "PaHostApis",
    .finalizer = js_pahostapis_finalizer,
    .exotic = &js_pahostapis_exotic_methods,
};

static const JSRuntimeClass js_pahostapis_classes[] = {
    {&js_pahostapis_class_id, &js_pahostapis_class}};

static const JSCFunctionListEntry js_pahostapis_funcs[] = {
    JS_PROP_STRING_DEF("[Symbol.toStringTag]", "PaHostApis", JS_PROP_CONFIGURABLE),
};

void
js_portaudio_collections_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "devices");
  JS_AddModuleExport(ctx, m, "hostApis");
}

int
js_portaudio_collections_init(JSContext* ctx, JSModuleDef* m) {
  JSValue devices_proto, hostapis_proto;

  if(js_runtime_classes(ctx, js_padevices_classes, countof(js_padevices_classes)))
    return -1;

  devices_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, devices_proto, js_padevices_funcs, countof(js_padevices_funcs));
  JS_SetClassProto(ctx, js_padevices_class_id, devices_proto);

  if(js_runtime_classes(ctx, js_pahostapis_classes, countof(js_pahostapis_classes)))
    return -1;

  hostapis_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, hostapis_proto, js_pahostapis_funcs, countof(js_pahostapis_funcs));
  JS_SetClassProto(ctx, js_pahostapis_class_id, hostapis_proto);

  if(m) {
    JS_SetModuleExport(ctx, m, "devices", JS_NewObjectProtoClass(ctx, devices_proto, js_padevices_class_id));
    JS_SetModuleExport(ctx, m, "hostApis", JS_NewObjectProtoClass(ctx, hostapis_proto, js_pahostapis_class_id));
  }

  return 0;
}
