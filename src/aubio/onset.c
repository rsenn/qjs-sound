/* the AubioOnset class */
#include "common.h"

/* ---------- AubioOnset ---------- */

typedef struct {
  aubio_onset_t* obj;
  uint_t hop_size;
} JSAubioOnset;

static JSClassID js_aubioonset_class_id;

static JSValue
js_aubioonset_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  JSValue proto, obj = JS_UNDEFINED;
  char_t method[64];
  uint32_t buf_size = 1024, hop_size = 256, samplerate = 44100;
  JSAubioOnset* w = 0;

  js_aubio_get_method(ctx, argc, argv, method, sizeof(method));

  if(js_arg_uint32(ctx, argc, argv, 1, &buf_size))
    return JS_EXCEPTION;
  if(js_arg_uint32(ctx, argc, argv, 2, &hop_size))
    return JS_EXCEPTION;
  if(js_arg_uint32(ctx, argc, argv, 3, &samplerate))
    return JS_EXCEPTION;

  aubio_onset_t* onset = new_aubio_onset(method, buf_size, hop_size, samplerate);

  if(!onset) {
    JS_ThrowInternalError(ctx, "aubio: failed to create onset detection object");
    goto fail;
  }

  if(!(w = js_mallocz(ctx, sizeof(JSAubioOnset)))) {
    del_aubio_onset(onset);
    goto fail;
  }

  w->obj = onset;
  w->hop_size = hop_size;

  proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if(JS_IsException(proto))
    goto fail;
  if(!JS_IsObject(proto)) {
    JS_FreeValue(ctx, proto);
    proto = JS_GetClassProto(ctx, js_aubioonset_class_id);
  }

  obj = JS_NewObjectProtoClass(ctx, proto, js_aubioonset_class_id);
  JS_FreeValue(ctx, proto);
  if(JS_IsException(obj))
    goto fail;

  JS_SetOpaque(obj, w);
  return obj;

fail:
  if(w) {
    del_aubio_onset(w->obj);
    js_free(ctx, w);
  }
  JS_FreeValue(ctx, obj);
  return JS_EXCEPTION;
}

enum {
  PROP_ONSET_LAST = 0,
  PROP_ONSET_LAST_S,
  PROP_ONSET_LAST_MS,
  PROP_ONSET_AWHITENING,
  PROP_ONSET_COMPRESSION,
  PROP_ONSET_SILENCE,
  PROP_ONSET_DESCRIPTOR,
  PROP_ONSET_THRESHOLDED_DESCRIPTOR,
  PROP_ONSET_THRESHOLD,
  PROP_ONSET_MINIOI,
  PROP_ONSET_MINIOI_S,
  PROP_ONSET_MINIOI_MS,
  PROP_ONSET_DELAY,
  PROP_ONSET_DELAY_S,
  PROP_ONSET_DELAY_MS,
};

static JSValue
js_aubioonset_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JSAubioOnset* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubioonset_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_ONSET_LAST: ret = JS_NewUint32(ctx, aubio_onset_get_last(w->obj)); break;
    case PROP_ONSET_LAST_S: ret = JS_NewFloat64(ctx, aubio_onset_get_last_s(w->obj)); break;
    case PROP_ONSET_LAST_MS: ret = JS_NewFloat64(ctx, aubio_onset_get_last_ms(w->obj)); break;
    case PROP_ONSET_AWHITENING: ret = JS_NewFloat64(ctx, aubio_onset_get_awhitening(w->obj)); break;
    case PROP_ONSET_COMPRESSION: ret = JS_NewFloat64(ctx, aubio_onset_get_compression(w->obj)); break;
    case PROP_ONSET_SILENCE: ret = JS_NewFloat64(ctx, aubio_onset_get_silence(w->obj)); break;
    case PROP_ONSET_DESCRIPTOR: ret = JS_NewFloat64(ctx, aubio_onset_get_descriptor(w->obj)); break;
    case PROP_ONSET_THRESHOLDED_DESCRIPTOR: ret = JS_NewFloat64(ctx, aubio_onset_get_thresholded_descriptor(w->obj)); break;
    case PROP_ONSET_THRESHOLD: ret = JS_NewFloat64(ctx, aubio_onset_get_threshold(w->obj)); break;
    case PROP_ONSET_MINIOI: ret = JS_NewUint32(ctx, aubio_onset_get_minioi(w->obj)); break;
    case PROP_ONSET_MINIOI_S: ret = JS_NewFloat64(ctx, aubio_onset_get_minioi_s(w->obj)); break;
    case PROP_ONSET_MINIOI_MS: ret = JS_NewFloat64(ctx, aubio_onset_get_minioi_ms(w->obj)); break;
    case PROP_ONSET_DELAY: ret = JS_NewUint32(ctx, aubio_onset_get_delay(w->obj)); break;
    case PROP_ONSET_DELAY_S: ret = JS_NewFloat64(ctx, aubio_onset_get_delay_s(w->obj)); break;
    case PROP_ONSET_DELAY_MS: ret = JS_NewFloat64(ctx, aubio_onset_get_delay_ms(w->obj)); break;
  }

  return ret;
}

static JSValue
js_aubioonset_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  JSAubioOnset* w;
  double d;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubioonset_class_id)))
    return JS_EXCEPTION;

  if(JS_ToFloat64(ctx, &d, value))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_ONSET_AWHITENING: aubio_onset_set_awhitening(w->obj, (uint_t)d); break;
    case PROP_ONSET_COMPRESSION: aubio_onset_set_compression(w->obj, (smpl_t)d); break;
    case PROP_ONSET_SILENCE: aubio_onset_set_silence(w->obj, (smpl_t)d); break;
    case PROP_ONSET_THRESHOLD: aubio_onset_set_threshold(w->obj, (smpl_t)d); break;
    case PROP_ONSET_MINIOI: aubio_onset_set_minioi(w->obj, (uint_t)d); break;
    case PROP_ONSET_MINIOI_S: aubio_onset_set_minioi_s(w->obj, (smpl_t)d); break;
    case PROP_ONSET_MINIOI_MS: aubio_onset_set_minioi_ms(w->obj, (smpl_t)d); break;
    case PROP_ONSET_DELAY: aubio_onset_set_delay(w->obj, (uint_t)d); break;
    case PROP_ONSET_DELAY_S: aubio_onset_set_delay_s(w->obj, (smpl_t)d); break;
    case PROP_ONSET_DELAY_MS: aubio_onset_set_delay_ms(w->obj, (smpl_t)d); break;
  }

  return JS_UNDEFINED;
}

enum {
  METHOD_ONSET_PROCESS = 0,
  METHOD_ONSET_SET_DEFAULT_PARAMETERS,
  METHOD_ONSET_RESET,
};

static JSValue
js_aubioonset_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  JSAubioOnset* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubioonset_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_ONSET_PROCESS: {
      float* data;
      uint32_t len;

      if(argc < 1 || js_aubio_get_fvec_ptr(ctx, argv[0], &data, &len))
        return JS_ThrowTypeError(ctx, "argument 1 must be a Float32Array");

      if(len != w->hop_size)
        return JS_ThrowRangeError(ctx, "input length(%u) must equal hop_size(%u)", len, w->hop_size);

      fvec_t input = { len, data };
      float out_data[1] = { 0 };
      fvec_t output = { 1, out_data };

      aubio_onset_do(w->obj, &input, &output);

      ret = js_float32array_copy(ctx, out_data, 1);
      break;
    }

    case METHOD_ONSET_SET_DEFAULT_PARAMETERS: {
      const char* mode = argc > 0 ? JS_ToCString(ctx, argv[0]) : 0;

      ret = JS_NewUint32(ctx, aubio_onset_set_default_parameters(w->obj, mode ? mode : "default"));

      if(mode)
        JS_FreeCString(ctx, mode);
      break;
    }

    case METHOD_ONSET_RESET: {
      aubio_onset_reset(w->obj);
      break;
    }
  }

  return ret;
}

static void
js_aubioonset_finalizer(JSRuntime* rt, JSValue val) {
  JSAubioOnset* w;

  if((w = JS_GetOpaque(val, js_aubioonset_class_id))) {
    del_aubio_onset(w->obj);
    js_free_rt(rt, w);
  }
}

static JSClassDef js_aubioonset_class = {
  .class_name = "AubioOnset",
  .finalizer = js_aubioonset_finalizer,
};

static const JSRuntimeClass js_aubioonset_classes[] = {
    {&js_aubioonset_class_id, &js_aubioonset_class}};

static const JSCFunctionListEntry js_aubioonset_funcs[] = {
  JS_CGETSET_MAGIC_DEF("last", js_aubioonset_get, 0, PROP_ONSET_LAST),
  JS_CGETSET_MAGIC_DEF("lastS", js_aubioonset_get, 0, PROP_ONSET_LAST_S),
  JS_CGETSET_MAGIC_DEF("lastMs", js_aubioonset_get, 0, PROP_ONSET_LAST_MS),
  JS_CGETSET_MAGIC_DEF("awhitening", js_aubioonset_get, js_aubioonset_set, PROP_ONSET_AWHITENING),
  JS_CGETSET_MAGIC_DEF("compression", js_aubioonset_get, js_aubioonset_set, PROP_ONSET_COMPRESSION),
  JS_CGETSET_MAGIC_DEF("silence", js_aubioonset_get, js_aubioonset_set, PROP_ONSET_SILENCE),
  JS_CGETSET_MAGIC_DEF("descriptor", js_aubioonset_get, 0, PROP_ONSET_DESCRIPTOR),
  JS_CGETSET_MAGIC_DEF("thresholdedDescriptor", js_aubioonset_get, 0, PROP_ONSET_THRESHOLDED_DESCRIPTOR),
  JS_CGETSET_MAGIC_DEF("threshold", js_aubioonset_get, js_aubioonset_set, PROP_ONSET_THRESHOLD),
  JS_CGETSET_MAGIC_DEF("minioi", js_aubioonset_get, js_aubioonset_set, PROP_ONSET_MINIOI),
  JS_CGETSET_MAGIC_DEF("minioiS", js_aubioonset_get, js_aubioonset_set, PROP_ONSET_MINIOI_S),
  JS_CGETSET_MAGIC_DEF("minioiMs", js_aubioonset_get, js_aubioonset_set, PROP_ONSET_MINIOI_MS),
  JS_CGETSET_MAGIC_DEF("delay", js_aubioonset_get, js_aubioonset_set, PROP_ONSET_DELAY),
  JS_CGETSET_MAGIC_DEF("delayS", js_aubioonset_get, js_aubioonset_set, PROP_ONSET_DELAY_S),
  JS_CGETSET_MAGIC_DEF("delayMs", js_aubioonset_get, js_aubioonset_set, PROP_ONSET_DELAY_MS),
  JS_CFUNC_MAGIC_DEF("process", 1, js_aubioonset_method, METHOD_ONSET_PROCESS),
  JS_CFUNC_MAGIC_DEF("setDefaultParameters", 1, js_aubioonset_method, METHOD_ONSET_SET_DEFAULT_PARAMETERS),
  JS_CFUNC_MAGIC_DEF("reset", 0, js_aubioonset_method, METHOD_ONSET_RESET),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AubioOnset", JS_PROP_CONFIGURABLE),
};

void
js_aubio_onset_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "AubioOnset");
}

int
js_aubio_onset_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor, proto;

  if(js_runtime_classes(ctx, js_aubioonset_classes, countof(js_aubioonset_classes)))
    return -1;

  ctor = JS_NewCFunction2(ctx, js_aubioonset_constructor, "AubioOnset", 1, JS_CFUNC_constructor, 0);
  proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, proto, js_aubioonset_funcs, countof(js_aubioonset_funcs));
  JS_SetClassProto(ctx, js_aubioonset_class_id, proto);
  JS_SetConstructor(ctx, ctor, proto);

  if(m)
    JS_SetModuleExport(ctx, m, "AubioOnset", ctor);

  return 0;
}
