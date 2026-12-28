/* the AubioNotes class */
#include "common.h"

/* ---------- AubioNotes ---------- */

typedef struct {
  aubio_notes_t* obj;
  uint_t hop_size;
} JSAubioNotes;

static JSClassID js_aubionotes_class_id;

static JSValue
js_aubionotes_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  JSValue proto, obj = JS_UNDEFINED;
  char_t method[64];
  uint32_t buf_size = 1024, hop_size = 256, samplerate = 44100;
  JSAubioNotes* w = 0;

  js_aubio_get_method(ctx, argc, argv, method, sizeof(method));

  if(js_arg_uint32(ctx, argc, argv, 1, &buf_size))
    return JS_EXCEPTION;
  if(js_arg_uint32(ctx, argc, argv, 2, &hop_size))
    return JS_EXCEPTION;
  if(js_arg_uint32(ctx, argc, argv, 3, &samplerate))
    return JS_EXCEPTION;

  aubio_notes_t* notes = new_aubio_notes(method, buf_size, hop_size, samplerate);

  if(!notes) {
    JS_ThrowInternalError(ctx, "aubio: failed to create notes detection object");
    goto fail;
  }

  if(!(w = js_mallocz(ctx, sizeof(JSAubioNotes)))) {
    del_aubio_notes(notes);
    goto fail;
  }

  w->obj = notes;
  w->hop_size = hop_size;

  proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if(JS_IsException(proto))
    goto fail;
  if(!JS_IsObject(proto)) {
    JS_FreeValue(ctx, proto);
    proto = JS_GetClassProto(ctx, js_aubionotes_class_id);
  }

  obj = JS_NewObjectProtoClass(ctx, proto, js_aubionotes_class_id);
  JS_FreeValue(ctx, proto);
  if(JS_IsException(obj))
    goto fail;

  JS_SetOpaque(obj, w);
  return obj;

fail:
  if(w) {
    del_aubio_notes(w->obj);
    js_free(ctx, w);
  }
  JS_FreeValue(ctx, obj);
  return JS_EXCEPTION;
}

enum {
  PROP_NOTES_SILENCE = 0,
  PROP_NOTES_MINIOI_MS,
  PROP_NOTES_RELEASE_DROP,
};

static JSValue
js_aubionotes_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JSAubioNotes* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubionotes_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_NOTES_SILENCE: ret = JS_NewFloat64(ctx, aubio_notes_get_silence(w->obj)); break;
    case PROP_NOTES_MINIOI_MS: ret = JS_NewFloat64(ctx, aubio_notes_get_minioi_ms(w->obj)); break;
    case PROP_NOTES_RELEASE_DROP: ret = JS_NewFloat64(ctx, aubio_notes_get_release_drop(w->obj)); break;
  }

  return ret;
}

static JSValue
js_aubionotes_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  JSAubioNotes* w;
  double d;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubionotes_class_id)))
    return JS_EXCEPTION;

  if(JS_ToFloat64(ctx, &d, value))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_NOTES_SILENCE: aubio_notes_set_silence(w->obj, (smpl_t)d); break;
    case PROP_NOTES_MINIOI_MS: aubio_notes_set_minioi_ms(w->obj, (smpl_t)d); break;
    case PROP_NOTES_RELEASE_DROP: aubio_notes_set_release_drop(w->obj, (smpl_t)d); break;
  }

  return JS_UNDEFINED;
}

enum {
  METHOD_NOTES_PROCESS = 0,
};

static JSValue
js_aubionotes_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  JSAubioNotes* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_aubionotes_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_NOTES_PROCESS: {
      float* data;
      uint32_t len;

      if(argc < 1 || js_aubio_get_fvec_ptr(ctx, argv[0], &data, &len))
        return JS_ThrowTypeError(ctx, "argument 1 must be a Float32Array");

      if(len != w->hop_size)
        return JS_ThrowRangeError(ctx, "input length(%u) must equal hop_size(%u)", len, w->hop_size);

      fvec_t input = { len, data };
      float out_data[3] = { 0, 0, 0 };
      fvec_t output = { 3, out_data };

      aubio_notes_do(w->obj, &input, &output);

      ret = js_float32array_copy(ctx, out_data, 3);
      break;
    }
  }

  return ret;
}

static void
js_aubionotes_finalizer(JSRuntime* rt, JSValue val) {
  JSAubioNotes* w;

  if((w = JS_GetOpaque(val, js_aubionotes_class_id))) {
    del_aubio_notes(w->obj);
    js_free_rt(rt, w);
  }
}

static JSClassDef js_aubionotes_class = {
  .class_name = "AubioNotes",
  .finalizer = js_aubionotes_finalizer,
};

static const JSRuntimeClass js_aubionotes_classes[] = {
    {&js_aubionotes_class_id, &js_aubionotes_class}};

static const JSCFunctionListEntry js_aubionotes_funcs[] = {
  JS_CGETSET_MAGIC_DEF("silence", js_aubionotes_get, js_aubionotes_set, PROP_NOTES_SILENCE),
  JS_CGETSET_MAGIC_DEF("minioiMs", js_aubionotes_get, js_aubionotes_set, PROP_NOTES_MINIOI_MS),
  JS_CGETSET_MAGIC_DEF("releaseDrop", js_aubionotes_get, js_aubionotes_set, PROP_NOTES_RELEASE_DROP),
  JS_CFUNC_MAGIC_DEF("process", 1, js_aubionotes_method, METHOD_NOTES_PROCESS),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AubioNotes", JS_PROP_CONFIGURABLE),
};

void
js_aubio_notes_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "AubioNotes");
}

int
js_aubio_notes_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor, proto;

  if(js_runtime_classes(ctx, js_aubionotes_classes, countof(js_aubionotes_classes)))
    return -1;

  ctor = JS_NewCFunction2(ctx, js_aubionotes_constructor, "AubioNotes", 1, JS_CFUNC_constructor, 0);
  proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, proto, js_aubionotes_funcs, countof(js_aubionotes_funcs));
  JS_SetClassProto(ctx, js_aubionotes_class_id, proto);
  JS_SetConstructor(ctx, ctor, proto);

  if(m)
    JS_SetModuleExport(ctx, m, "AubioNotes", ctor);

  return 0;
}
