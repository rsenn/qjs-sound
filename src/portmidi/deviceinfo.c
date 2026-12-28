/* the PmDeviceInfo class */
#include "common.h"

static JSClassID js_pmdeviceinfo_class_id;

/* ---- PmDeviceInfo: read-only value class -------------------------------
 *
 * Owns copies of the interf/name strings: PortMidi's own PmDeviceInfo
 * pointer is only guaranteed valid between Pm_Initialize()/Pm_Terminate(),
 * so a wrapped instance must not keep pointing into it.
 */

typedef struct {
  char* interf;
  char* name;
  int input;
  int output;
  int opened;
} JSPmDeviceInfo;

JSValue
js_pmdeviceinfo_wrap(JSContext* ctx, const PmDeviceInfo* info) {
  JSPmDeviceInfo* di;
  JSValue proto, obj;

  if(!(di = js_mallocz(ctx, sizeof(JSPmDeviceInfo))))
    return JS_EXCEPTION;

  if(info->interf)
    di->interf = js_strdup(ctx, info->interf);
  if(info->name)
    di->name = js_strdup(ctx, info->name);

  di->input = info->input;
  di->output = info->output;
  di->opened = info->opened;

  proto = JS_GetClassProto(ctx, js_pmdeviceinfo_class_id);
  obj = JS_NewObjectProtoClass(ctx, proto, js_pmdeviceinfo_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj)) {
    js_free(ctx, di->interf);
    js_free(ctx, di->name);
    js_free(ctx, di);
    return obj;
  }

  JS_SetOpaque(obj, di);
  return obj;
}

enum {
  PMDEVICEINFO_INTERF = 0,
  PMDEVICEINFO_NAME,
  PMDEVICEINFO_INPUT,
  PMDEVICEINFO_OUTPUT,
  PMDEVICEINFO_OPENED,
};

static JSValue
js_pmdeviceinfo_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JSPmDeviceInfo* di;

  if(!(di = JS_GetOpaque2(ctx, this_val, js_pmdeviceinfo_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PMDEVICEINFO_INTERF: return di->interf ? JS_NewString(ctx, di->interf) : JS_NULL;
    case PMDEVICEINFO_NAME: return di->name ? JS_NewString(ctx, di->name) : JS_NULL;
    case PMDEVICEINFO_INPUT: return JS_NewBool(ctx, di->input);
    case PMDEVICEINFO_OUTPUT: return JS_NewBool(ctx, di->output);
    case PMDEVICEINFO_OPENED: return JS_NewBool(ctx, di->opened);
  }

  return JS_UNDEFINED;
}

static void
js_pmdeviceinfo_finalizer(JSRuntime* rt, JSValue val) {
  JSPmDeviceInfo* di;

  if((di = JS_GetOpaque(val, js_pmdeviceinfo_class_id))) {
    js_free_rt(rt, di->interf);
    js_free_rt(rt, di->name);
    js_free_rt(rt, di);
  }
}

static JSClassDef js_pmdeviceinfo_class = {
    .class_name = "PmDeviceInfo",
    .finalizer = js_pmdeviceinfo_finalizer,
};

static const JSRuntimeClass js_pmdeviceinfo_classes[] = {
    {&js_pmdeviceinfo_class_id, &js_pmdeviceinfo_class}};

static const JSCFunctionListEntry js_pmdeviceinfo_funcs[] = {
    JS_CGETSET_MAGIC_DEF("interf", js_pmdeviceinfo_get, 0, PMDEVICEINFO_INTERF),
    JS_CGETSET_MAGIC_FLAGS_DEF("name", js_pmdeviceinfo_get, 0, PMDEVICEINFO_NAME, JS_PROP_ENUMERABLE),
    JS_CGETSET_MAGIC_DEF("input", js_pmdeviceinfo_get, 0, PMDEVICEINFO_INPUT),
    JS_CGETSET_MAGIC_DEF("output", js_pmdeviceinfo_get, 0, PMDEVICEINFO_OUTPUT),
    JS_CGETSET_MAGIC_DEF("opened", js_pmdeviceinfo_get, 0, PMDEVICEINFO_OPENED),
    JS_PROP_STRING_DEF("[Symbol.toStringTag]", "PmDeviceInfo", JS_PROP_CONFIGURABLE),
};

void
js_portmidi_deviceinfo_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "PmDeviceInfo");
}

int
js_portmidi_deviceinfo_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor, proto;

  if(js_runtime_classes(ctx, js_pmdeviceinfo_classes, countof(js_pmdeviceinfo_classes)))
    return -1;

  proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, proto, js_pmdeviceinfo_funcs, countof(js_pmdeviceinfo_funcs));
  JS_SetClassProto(ctx, js_pmdeviceinfo_class_id, proto);
  /* no public constructor either: only produced by getDeviceInfo()/devices[i] */
  ctor = JS_NewObjectProto(ctx, JS_NULL);
  JS_SetConstructor(ctx, ctor, proto);

  if(m)
    JS_SetModuleExport(ctx, m, "PmDeviceInfo", ctor);

  return 0;
}
