/* the AubioPitch class */
#include "common.h"

/* ---------- AubioPitch ---------- */

typedef struct {
  aubio_pitch_t* obj;
  uint_t hop_size;
} JSAubioPitch;

static JSClassID js_aubiopitch_class_id;

static JSValue
js_aubiopitch_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  JSValue proto, obj = JS_UNDEFINED;
  char_t method[64];
  uint32_t buf_size = 1024, hop_size = 256, samplerate = 44100;
  JSAubioPitch* w = 0;

  js_aubio_get_method(ctx, argc, argv, method, sizeof(method));

  if(js_arg_uint32(ctx, argc, argv, 1, &buf_size))
    return JS_EXCEPTION;
  if(js_arg_uint32(ctx, argc, argv, 2, &hop_size))
    return JS_EXCEPTION;
  if(js_arg_uint32(ctx, argc, argv, 3, &samplerate))
    return JS_EXCEPTION;

  aubio_pitch_t* pitch = new_aubio_pitch(method, buf_size, hop_size, samplerate);

  if(!pitch) {
    JS_ThrowInternalError(ctx, "aubio: failed to create pitch detection object");
    goto fail;
  }

  if(!(w = js_mallocz(ctx, sizeof(JSAubioPitch)))) {
    del_aubio_pitch(pitch);
    goto fail;
  }

  w->obj = pitch;
  w->hop_size = hop_size;

  proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if(JS_IsException(proto))
    goto fail;
  if(!JS_IsObject(proto)) {
    JS_FreeValue(ctx, proto);
    proto = JS_GetClassProto(ctx, js_aubiopitch_class_id);
  }

  obj = JS_NewObjectProtoClass(ctx, proto, js_aubiopitch_class_id);
  JS_FreeValue(ctx, proto);
  if(JS_IsException(obj))
    goto fail;

  JS_SetOpaque(obj, w);
  return obj;

fail:
  if(w) {
    del_aubio_pitch(w->obj);
    js_free(ctx, w);
  }
  JS_FreeValue(ctx, obj);
  return JS_EXCEPTION;
}

enum {
  PROP_PITCH_TOLERANCE = 0,
  PROP_PITCH_SILENCE,
  PROP_PITCH_CONFIDENCE,
};

static JSValue
js_aubiopitch_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JSAubioPitch* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubiopitch_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_PITCH_TOLERANCE: ret = JS_NewFloat64(ctx, aubio_pitch_get_tolerance(w->obj)); break;
    case PROP_PITCH_SILENCE: ret = JS_NewFloat64(ctx, aubio_pitch_get_silence(w->obj)); break;
    case PROP_PITCH_CONFIDENCE: ret = JS_NewFloat64(ctx, aubio_pitch_get_confidence(w->obj)); break;
  }

  return ret;
}

static JSValue
js_aubiopitch_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  JSAubioPitch* w;
  double d;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubiopitch_class_id)))
    return JS_EXCEPTION;

  if(JS_ToFloat64(ctx, &d, value))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_PITCH_TOLERANCE: aubio_pitch_set_tolerance(w->obj, (smpl_t)d); break;
    case PROP_PITCH_SILENCE: aubio_pitch_set_silence(w->obj, (smpl_t)d); break;
  }

  return JS_UNDEFINED;
}

enum {
  METHOD_PITCH_PROCESS = 0,
  METHOD_PITCH_SET_UNIT,
};

static JSValue
js_aubiopitch_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  JSAubioPitch* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubiopitch_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_PITCH_PROCESS: {
      float* data;
      uint32_t len;

      if(argc < 1 || js_aubio_get_fvec_ptr(ctx, argv[0], &data, &len))
        return JS_ThrowTypeError(ctx, "argument 1 must be a Float32Array");

      if(len != w->hop_size)
        return JS_ThrowRangeError(ctx, "input length(%u) must equal hop_size(%u)", len, w->hop_size);

      fvec_t input = { len, data };
      float out_data[1] = { 0 };
      fvec_t output = { 1, out_data };

      aubio_pitch_do(w->obj, &input, &output);

      ret = js_float32array_copy(ctx, out_data, 1);
      break;
    }

    case METHOD_PITCH_SET_UNIT: {
      const char* mode = argc > 0 ? JS_ToCString(ctx, argv[0]) : 0;

      if(!mode)
        return JS_ThrowTypeError(ctx, "argument 1 must be a string");

      ret = JS_NewUint32(ctx, aubio_pitch_set_unit(w->obj, mode));
      JS_FreeCString(ctx, mode);
      break;
    }
  }

  return ret;
}

static void
js_aubiopitch_finalizer(JSRuntime* rt, JSValue val) {
  JSAubioPitch* w;

  if((w = JS_GetOpaque(val, js_aubiopitch_class_id))) {
    del_aubio_pitch(w->obj);
    js_free_rt(rt, w);
  }
}

static JSClassDef js_aubiopitch_class = {
  .class_name = "AubioPitch",
  .finalizer = js_aubiopitch_finalizer,
};

static const JSRuntimeClass js_aubiopitch_classes[] = {
    {&js_aubiopitch_class_id, &js_aubiopitch_class}};

static const JSCFunctionListEntry js_aubiopitch_funcs[] = {
  JS_CGETSET_MAGIC_DEF("tolerance", js_aubiopitch_get, js_aubiopitch_set, PROP_PITCH_TOLERANCE),
  JS_CGETSET_MAGIC_DEF("silence", js_aubiopitch_get, js_aubiopitch_set, PROP_PITCH_SILENCE),
  JS_CGETSET_MAGIC_DEF("confidence", js_aubiopitch_get, 0, PROP_PITCH_CONFIDENCE),
  JS_CFUNC_MAGIC_DEF("process", 1, js_aubiopitch_method, METHOD_PITCH_PROCESS),
  JS_CFUNC_MAGIC_DEF("setUnit", 1, js_aubiopitch_method, METHOD_PITCH_SET_UNIT),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AubioPitch", JS_PROP_CONFIGURABLE),
};

void
js_aubio_pitch_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "AubioPitch");
}

int
js_aubio_pitch_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor, proto;

  if(js_runtime_classes(ctx, js_aubiopitch_classes, countof(js_aubiopitch_classes)))
    return -1;

  ctor = JS_NewCFunction2(ctx, js_aubiopitch_constructor, "AubioPitch", 1, JS_CFUNC_constructor, 0);
  proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, proto, js_aubiopitch_funcs, countof(js_aubiopitch_funcs));
  JS_SetClassProto(ctx, js_aubiopitch_class_id, proto);
  JS_SetConstructor(ctx, ctor, proto);

  if(m)
    JS_SetModuleExport(ctx, m, "AubioPitch", ctor);

  return 0;
}
