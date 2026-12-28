/* the devices array-like object */
#include "common.h"

/* ---- devices: live exotic array view over Pm_GetDeviceInfo() ---------- */

static JSClassID js_pmdevices_class_id;

static BOOL
js_pmdevices_get_own_property(JSContext* ctx, JSPropertyDescriptor* pdesc, JSValueConst obj, JSAtom prop) {

  if(prop & (1 << 31)) {
    int32_t index;

    if((index = prop & (~(1 << 31))) >= 0) {
      const PmDeviceInfo* info;

      if((info = Pm_GetDeviceInfo(index)))
        if(pdesc) {
          pdesc->flags = JS_PROP_ENUMERABLE;
          pdesc->value = js_pmdeviceinfo_wrap(ctx, info);
          pdesc->getter = JS_UNDEFINED;
          pdesc->setter = JS_UNDEFINED;
        }

      return info != NULL;
    }
  }

  const char* key;
  BOOL ret = FALSE;

  if((key = JS_AtomToCString(ctx, prop))) {
    if(!strcmp(key, "length")) {
      if(pdesc) {
        pdesc->flags = JS_PROP_ENUMERABLE;
        pdesc->value = JS_NewUint32(ctx, Pm_CountDevices());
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
js_pmdevices_get_own_property_names(JSContext* ctx, JSPropertyEnum** ptab, uint32_t* plen, JSValueConst obj) {
  uint32_t i, len = Pm_CountDevices();
  JSPropertyEnum* props;

  if((props = js_malloc(ctx, sizeof(JSPropertyEnum) * len))) {
    for(i = 0; i < len; i++) {
      props[i].is_enumerable = TRUE;
      props[i].atom = JS_NewAtomUInt32(ctx, i);
    }

    *ptab = props;
    *plen = len;
  }

  return 0;
}

static void
js_pmdevices_finalizer(JSRuntime* rt, JSValue val) {
  /* no opaque data: state lives entirely in PortMidi's own device table */
}

static JSClassExoticMethods js_pmdevices_exotic_methods = {
    .get_own_property = js_pmdevices_get_own_property,
    .get_own_property_names = js_pmdevices_get_own_property_names,
};

static JSClassDef js_pmdevices_class = {
    .class_name = "PmDevices",
    .finalizer = js_pmdevices_finalizer,
    .exotic = &js_pmdevices_exotic_methods,
};

static const JSRuntimeClass js_pmdevices_classes[] = {
    {&js_pmdevices_class_id, &js_pmdevices_class}};

static const JSCFunctionListEntry js_pmdevices_funcs[] = {
    JS_PROP_STRING_DEF("[Symbol.toStringTag]", "PmDevices", JS_PROP_CONFIGURABLE),
};

void
js_portmidi_devices_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "devices");
}

int
js_portmidi_devices_init(JSContext* ctx, JSModuleDef* m) {
  JSValue proto;

  if(js_runtime_classes(ctx, js_pmdevices_classes, countof(js_pmdevices_classes)))
    return -1;

  proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, proto, js_pmdevices_funcs, countof(js_pmdevices_funcs));
  JS_SetClassProto(ctx, js_pmdevices_class_id, proto);

  if(m)
    JS_SetModuleExport(ctx, m, "devices", JS_NewObjectProtoClass(ctx, proto, js_pmdevices_class_id));

  return 0;
}
