/* the AubioTempo class */
#include "common.h"

/* ---------- AubioTempo ---------- */

typedef struct {
  aubio_tempo_t* obj;
  uint_t hop_size;
} JSAubioTempo;

static JSClassID js_aubiotempo_class_id;

static JSValue
js_aubiotempo_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  JSValue proto, obj = JS_UNDEFINED;
  char_t method[64];
  uint32_t buf_size = 1024, hop_size = 256, samplerate = 44100;
  JSAubioTempo* w = 0;

  js_aubio_get_method(ctx, argc, argv, method, sizeof(method));

  if(js_arg_uint32(ctx, argc, argv, 1, &buf_size))
    return JS_EXCEPTION;
  if(js_arg_uint32(ctx, argc, argv, 2, &hop_size))
    return JS_EXCEPTION;
  if(js_arg_uint32(ctx, argc, argv, 3, &samplerate))
    return JS_EXCEPTION;

  aubio_tempo_t* tempo = new_aubio_tempo(method, buf_size, hop_size, samplerate);

  if(!tempo)
    return JS_ThrowInternalError(ctx, "aubio: failed to create tempo tracking object");

  if(!(w = js_mallocz(ctx, sizeof(JSAubioTempo)))) {
    del_aubio_tempo(tempo);
    return JS_EXCEPTION;
  }

  w->obj = tempo;
  w->hop_size = hop_size;

  proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if(JS_IsException(proto))
    goto fail;
  if(!JS_IsObject(proto)) {
    JS_FreeValue(ctx, proto);
    proto = JS_GetClassProto(ctx, js_aubiotempo_class_id);
  }

  obj = JS_NewObjectProtoClass(ctx, proto, js_aubiotempo_class_id);
  JS_FreeValue(ctx, proto);
  if(JS_IsException(obj))
    goto fail;

  JS_SetOpaque(obj, w);
  return obj;

fail:
  del_aubio_tempo(w->obj);
  js_free(ctx, w);
  JS_FreeValue(ctx, obj);
  return JS_EXCEPTION;
}

enum {
  PROP_TEMPO_THRESHOLD = 0,
  PROP_TEMPO_SILENCE,
  PROP_TEMPO_DELAY,
  PROP_TEMPO_DELAY_S,
  PROP_TEMPO_DELAY_MS,
  PROP_TEMPO_LAST,
  PROP_TEMPO_LAST_S,
  PROP_TEMPO_LAST_MS,
  PROP_TEMPO_PERIOD,
  PROP_TEMPO_PERIOD_S,
  PROP_TEMPO_BPM,
  PROP_TEMPO_CONFIDENCE,
  PROP_TEMPO_LAST_TATUM,
  PROP_TEMPO_TATUM_SIGNATURE,
};

static JSValue
js_aubiotempo_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JSAubioTempo* w;
  aubio_tempo_t* o;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubiotempo_class_id)))
    return JS_EXCEPTION;

  o = w->obj;

  switch(magic) {
    case PROP_TEMPO_THRESHOLD: return JS_NewFloat64(ctx, aubio_tempo_get_threshold(o));
    case PROP_TEMPO_SILENCE: return JS_NewFloat64(ctx, aubio_tempo_get_silence(o));
    case PROP_TEMPO_DELAY: return JS_NewUint32(ctx, aubio_tempo_get_delay(o));
    case PROP_TEMPO_DELAY_S: return JS_NewFloat64(ctx, aubio_tempo_get_delay_s(o));
    case PROP_TEMPO_DELAY_MS: return JS_NewFloat64(ctx, aubio_tempo_get_delay_ms(o));
    case PROP_TEMPO_LAST: return JS_NewUint32(ctx, aubio_tempo_get_last(o));
    case PROP_TEMPO_LAST_S: return JS_NewFloat64(ctx, aubio_tempo_get_last_s(o));
    case PROP_TEMPO_LAST_MS: return JS_NewFloat64(ctx, aubio_tempo_get_last_ms(o));
    case PROP_TEMPO_PERIOD: return JS_NewFloat64(ctx, aubio_tempo_get_period(o));
    case PROP_TEMPO_PERIOD_S: return JS_NewFloat64(ctx, aubio_tempo_get_period_s(o));
    case PROP_TEMPO_BPM: return JS_NewFloat64(ctx, aubio_tempo_get_bpm(o));
    case PROP_TEMPO_CONFIDENCE: return JS_NewFloat64(ctx, aubio_tempo_get_confidence(o));
    case PROP_TEMPO_LAST_TATUM: return JS_NewFloat64(ctx, aubio_tempo_get_last_tatum(o));
  }

  return JS_UNDEFINED;
}

static JSValue
js_aubiotempo_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  JSAubioTempo* w;
  double d;
  uint_t err = 0;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubiotempo_class_id)))
    return JS_EXCEPTION;

  if(JS_ToFloat64(ctx, &d, value))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_TEMPO_THRESHOLD: err = aubio_tempo_set_threshold(w->obj, (smpl_t)d); break;
    case PROP_TEMPO_SILENCE: err = aubio_tempo_set_silence(w->obj, (smpl_t)d); break;
    case PROP_TEMPO_DELAY: err = aubio_tempo_set_delay(w->obj, (sint_t)d); break;
    case PROP_TEMPO_DELAY_S: err = aubio_tempo_set_delay_s(w->obj, (smpl_t)d); break;
    case PROP_TEMPO_DELAY_MS: err = aubio_tempo_set_delay_ms(w->obj, (smpl_t)d); break;
    case PROP_TEMPO_TATUM_SIGNATURE: err = aubio_tempo_set_tatum_signature(w->obj, (uint_t)d); break;
  }

  if(err)
    return JS_ThrowRangeError(ctx, "aubio: value %g rejected", d);

  return JS_UNDEFINED;
}

enum {
  METHOD_TEMPO_PROCESS = 0,
  METHOD_TEMPO_WAS_TATUM,
};

static JSValue
js_aubiotempo_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  JSAubioTempo* w;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubiotempo_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_TEMPO_PROCESS: {
      float* data;
      uint32_t len;

      if(argc < 1 || js_aubio_get_fvec_ptr(ctx, argv[0], &data, &len))
        return JS_ThrowTypeError(ctx, "argument 1 must be a Float32Array");

      if(len != w->hop_size)
        return JS_ThrowRangeError(ctx, "input length(%u) must equal hop_size(%u)", len, w->hop_size);

      fvec_t input = { len, data };
      float out_data[1] = { 0 };
      fvec_t output = { 1, out_data };

      aubio_tempo_do(w->obj, &input, &output);

      return js_float32array_copy(ctx, out_data, 1);
    }

    case METHOD_TEMPO_WAS_TATUM: return JS_NewUint32(ctx, aubio_tempo_was_tatum(w->obj));
  }

  return JS_UNDEFINED;
}

static void
js_aubiotempo_finalizer(JSRuntime* rt, JSValue val) {
  JSAubioTempo* w;

  if((w = JS_GetOpaque(val, js_aubiotempo_class_id))) {
    del_aubio_tempo(w->obj);
    js_free_rt(rt, w);
  }
}

static JSClassDef js_aubiotempo_class = {
  .class_name = "AubioTempo",
  .finalizer = js_aubiotempo_finalizer,
};

static const JSRuntimeClass js_aubiotempo_classes[] = {
    {&js_aubiotempo_class_id, &js_aubiotempo_class}};

static const JSCFunctionListEntry js_aubiotempo_funcs[] = {
  JS_CGETSET_MAGIC_DEF("threshold", js_aubiotempo_get, js_aubiotempo_set, PROP_TEMPO_THRESHOLD),
  JS_CGETSET_MAGIC_DEF("silence", js_aubiotempo_get, js_aubiotempo_set, PROP_TEMPO_SILENCE),
  JS_CGETSET_MAGIC_DEF("delay", js_aubiotempo_get, js_aubiotempo_set, PROP_TEMPO_DELAY),
  JS_CGETSET_MAGIC_DEF("delayS", js_aubiotempo_get, js_aubiotempo_set, PROP_TEMPO_DELAY_S),
  JS_CGETSET_MAGIC_DEF("delayMs", js_aubiotempo_get, js_aubiotempo_set, PROP_TEMPO_DELAY_MS),
  JS_CGETSET_MAGIC_DEF("last", js_aubiotempo_get, 0, PROP_TEMPO_LAST),
  JS_CGETSET_MAGIC_DEF("lastS", js_aubiotempo_get, 0, PROP_TEMPO_LAST_S),
  JS_CGETSET_MAGIC_DEF("lastMs", js_aubiotempo_get, 0, PROP_TEMPO_LAST_MS),
  JS_CGETSET_MAGIC_DEF("period", js_aubiotempo_get, 0, PROP_TEMPO_PERIOD),
  JS_CGETSET_MAGIC_DEF("periodS", js_aubiotempo_get, 0, PROP_TEMPO_PERIOD_S),
  JS_CGETSET_MAGIC_DEF("bpm", js_aubiotempo_get, 0, PROP_TEMPO_BPM),
  JS_CGETSET_MAGIC_DEF("confidence", js_aubiotempo_get, 0, PROP_TEMPO_CONFIDENCE),
  JS_CGETSET_MAGIC_DEF("lastTatum", js_aubiotempo_get, 0, PROP_TEMPO_LAST_TATUM),
  JS_CGETSET_MAGIC_DEF("tatumSignature", 0, js_aubiotempo_set, PROP_TEMPO_TATUM_SIGNATURE),
  JS_CFUNC_MAGIC_DEF("process", 1, js_aubiotempo_method, METHOD_TEMPO_PROCESS),
  JS_CFUNC_MAGIC_DEF("wasTatum", 0, js_aubiotempo_method, METHOD_TEMPO_WAS_TATUM),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AubioTempo", JS_PROP_CONFIGURABLE),
};

void
js_aubio_tempo_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "AubioTempo");
}

int
js_aubio_tempo_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor, proto;

  if(js_runtime_classes(ctx, js_aubiotempo_classes, countof(js_aubiotempo_classes)))
    return -1;

  ctor = JS_NewCFunction2(ctx, js_aubiotempo_constructor, "AubioTempo", 1, JS_CFUNC_constructor, 0);
  proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, proto, js_aubiotempo_funcs, countof(js_aubiotempo_funcs));
  JS_SetClassProto(ctx, js_aubiotempo_class_id, proto);
  JS_SetConstructor(ctx, ctor, proto);

  if(m)
    JS_SetModuleExport(ctx, m, "AubioTempo", ctor);

  return 0;
}
