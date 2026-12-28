/* StkFrames */
#include "common.hpp"

namespace stkjs {

JSClassID js_stkframes_class_id;
JSValue stkframes_proto;
static JSValue stkframes_ctor;

static JSValue
js_stkframes_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  double value = 0;
  uint32_t nframes = 0, nchannels = 0;
  int i = 0;

  if(argc > 2) {
    if(qjsx::args_from(ctx, 0, argc, argv, value))
      return JS_EXCEPTION;
    i = 1;
  }

  if(argc > i) {
    if(qjsx::args_from(ctx, i, argc, argv, nframes))
      return JS_EXCEPTION;
    i++;
  }

  if(argc > i) {
    if(qjsx::args_from(ctx, i, argc, argv, nchannels))
      return JS_EXCEPTION;
  }

  StkFramesPtr f = (argc > 2)
    ? std::make_shared<stk::StkFrames>(value, nframes, nchannels)
    : std::make_shared<stk::StkFrames>(nframes, nchannels);

  return qjsx::wrap<StkFramesPtr>(ctx, new_target, js_stkframes_class_id, std::move(f));
}

enum {
  METHOD_RESIZE = 0,
  METHOD_INTERPOLATE,
  METHOD_GETCHANNEL,
  METHOD_SETCHANNEL,
  METHOD_TO_FLOAT32,
  METHOD_FROM_FLOAT32,
};

static JSValue
js_stkframes_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkFramesPtr* f;
  JSValue ret = JS_UNDEFINED;

  if(!(f = frames_self(ctx, this_val)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_RESIZE: {
      uint32_t nframes, nchannels = 1;
      double value = 0;

      if(qjsx::args_from(ctx, 0, argc, argv, nframes))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, nchannels))
        return JS_EXCEPTION;
      if(argc > 2 && qjsx::args_from(ctx, 2, argc, argv, value))
        return JS_EXCEPTION;

      if(argc > 2)
        (*f)->resize(nframes, nchannels, value);
      else
        (*f)->resize(nframes, nchannels);

      break;
    }
    case METHOD_INTERPOLATE: {
      double frame;
      uint32_t channel = 0;

      if(qjsx::args_from(ctx, 0, argc, argv, frame))
        return JS_EXCEPTION;
      if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*f)->channels(), &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*f)->interpolate(frame, channel));
      break;
    }
    case METHOD_GETCHANNEL: {
      uint32_t channel, dstChannel;
      StkFramesPtr* a;

      if(qjsx::args_from(ctx, 0, argc, argv, channel))
        return JS_EXCEPTION;

      if(!(a = frames_opaque(argv[1])))
        return JS_ThrowTypeError(ctx, "argument 2 must be StkFrames");

      if(qjsx::args_from(ctx, 2, argc, argv, dstChannel))
        return JS_EXCEPTION;

      (*f)->getChannel(channel, *a->get(), dstChannel);
      ret = JS_DupValue(ctx, argv[1]);
      break;
    }
    case METHOD_SETCHANNEL: {
      uint32_t channel, srcChannel;
      StkFramesPtr* a;

      if(qjsx::args_from(ctx, 0, argc, argv, channel))
        return JS_EXCEPTION;

      if(!(a = frames_opaque(argv[1])))
        return JS_ThrowTypeError(ctx, "argument 2 must be StkFrames");

      if(qjsx::args_from(ctx, 2, argc, argv, srcChannel))
        return JS_EXCEPTION;

      (*f)->setChannel(channel, *a->get(), srcChannel);
      break;
    }
    case METHOD_TO_FLOAT32: {
      /* toFloat32(out?): copies every sample into a Float32Array, narrowing
       * from stk::StkFloat; allocates one when `out` is omitted. */
      size_t n = (*f)->size();

      if(argc > 0 && !JS_IsUndefined(argv[0])) {
        qjsx::array_view<float> view;
        if(qjsx::get_array(ctx, argv[0], view, n))
          return JS_EXCEPTION;

        for(size_t i = 0; i < n; i++)
          view[i] = static_cast<float>((**f)[i]);

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      float* dst;
      if(!(dst = static_cast<float*>(js_malloc(ctx, (n ? n : 1) * sizeof(float)))))
        return JS_EXCEPTION;
      for(size_t i = 0; i < n; i++)
        dst[i] = static_cast<float>((**f)[i]);

      ret = js_typedarray_malloc(ctx, dst, n, TYPEDARRAY_FLOAT32);
      break;
    }
    case METHOD_FROM_FLOAT32: {
      /* fromFloat32(src): copies a Float32Array into the first src.length
       * samples, widening to stk::StkFloat; returns this. */
      qjsx::array_view<float> view;
      if(argc < 1 || qjsx::get_array(ctx, argv[0], view))
        return JS_EXCEPTION;

      size_t n;
      if(view.size > (n = (*f)->size()))
        return JS_ThrowRangeError(ctx, "source has %zu elements, StkFrames holds %zu", view.size, n);

      for(size_t i = 0; i < view.size; i++)
        (**f)[i] = static_cast<stk::StkFloat>(view[i]);

      ret = JS_DupValue(ctx, this_val);
      break;
    }
  }

  return ret;
}

enum {
  PROP_SIZE = 0,
  PROP_EMPTY,
  PROP_CHANNELS,
  PROP_FRAMES,
  PROP_DATA_RATE,
  PROP_BUFFER,
  PROP_SAMPLE_TYPE,
};

static void
js_stkframes_free_buf(JSRuntime* rt, void* opaque, void* ptr) {
  StkFramesPtr* f = static_cast<StkFramesPtr*>(opaque);
  f->~StkFramesPtr();
  js_free_rt(rt, f);
}

static JSValue
js_stkframes_get(JSContext* ctx, JSValueConst this_val, int magic) {
  StkFramesPtr* f;
  JSValue ret = JS_UNDEFINED;

  if(!(f = frames_self(ctx, this_val)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_SIZE: {
      ret = JS_NewUint32(ctx, (*f)->size());
      break;
    }
    case PROP_EMPTY: {
      ret = JS_NewBool(ctx, (*f)->empty());
      break;
    }
    case PROP_CHANNELS: {
      ret = JS_NewUint32(ctx, (*f)->channels());
      break;
    }
    case PROP_FRAMES: {
      ret = JS_NewUint32(ctx, (*f)->frames());
      break;
    }
    case PROP_DATA_RATE: {
      ret = JS_NewFloat64(ctx, (*f)->dataRate());
      break;
    }
    case PROP_SAMPLE_TYPE: {
      /* element type of `buffer`: Float64Array for 'f64', Float32Array for 'f32' */
      ret = JS_NewString(ctx, sizeof(stk::StkFloat) == sizeof(double) ? "f64" : "f32");
      break;
    }
    case PROP_BUFFER: {
      stk::StkFloat* ptr = &((*(*f))[0]);
      size_t len = (*f)->size();

      StkFramesPtr* opaque = static_cast<StkFramesPtr*>(js_mallocz(ctx, sizeof(StkFramesPtr)));

      new(opaque) StkFramesPtr(*f);

      qjs_mirror_hint(ptr);
      ret = JS_NewArrayBuffer(ctx, reinterpret_cast<uint8_t*>(ptr), sizeof(stk::StkFloat) * len, js_stkframes_free_buf, opaque, FALSE);
      break;
    }
  }

  return ret;
}

static JSValue
js_stkframes_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  StkFramesPtr* f;

  if(!(f = frames_self(ctx, this_val)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_DATA_RATE: {
      double rate = 0;
      if(qjsx::args(ctx, 1, &value, rate))
        return JS_EXCEPTION;
      (*f)->setDataRate(rate);
      break;
    }
  }

  return JS_UNDEFINED;
}

static JSClassDef js_stkframes_class = {
  .class_name = "StkFrames",
  .finalizer = qjsx::finalize<StkFramesPtr, js_stkframes_class_id>,
};

static const JSCFunctionListEntry js_stkframes_funcs[] = {
  JS_CFUNC_MAGIC_DEF("resize", 1, guarded<js_stkframes_method>, METHOD_RESIZE),
  JS_CFUNC_MAGIC_DEF("interpolate", 1, guarded<js_stkframes_method>, METHOD_INTERPOLATE),
  JS_CFUNC_MAGIC_DEF("getChannel", 3, guarded<js_stkframes_method>, METHOD_GETCHANNEL),
  JS_CFUNC_MAGIC_DEF("setChannel", 3, guarded<js_stkframes_method>, METHOD_SETCHANNEL),
  JS_CFUNC_MAGIC_DEF("toFloat32", 0, guarded<js_stkframes_method>, METHOD_TO_FLOAT32),
  JS_CFUNC_MAGIC_DEF("fromFloat32", 1, guarded<js_stkframes_method>, METHOD_FROM_FLOAT32),
  JS_CGETSET_MAGIC_DEF("size", js_stkframes_get, 0, PROP_SIZE),
  JS_CGETSET_MAGIC_DEF("empty", js_stkframes_get, 0, PROP_EMPTY),
  JS_CGETSET_MAGIC_DEF("channels", js_stkframes_get, 0, PROP_CHANNELS),
  JS_CGETSET_MAGIC_DEF("frames", js_stkframes_get, 0, PROP_FRAMES),
  JS_CGETSET_MAGIC_DEF("dataRate", js_stkframes_get, js_stkframes_set, PROP_DATA_RATE),
  JS_CGETSET_MAGIC_DEF("buffer", js_stkframes_get, 0, PROP_BUFFER),
  JS_CGETSET_MAGIC_DEF("sampleType", js_stkframes_get, 0, PROP_SAMPLE_TYPE),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "StkFrames", JS_PROP_CONFIGURABLE),
};

void
js_stk_frames_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "StkFrames");
}

void
js_stk_frames_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkframes_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkframes_class_id, &js_stkframes_class);

  stkframes_ctor = JS_NewCFunction2(ctx, js_stkframes_constructor, "StkFrames", 1, JS_CFUNC_constructor, 0);
  stkframes_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkframes_proto, js_stkframes_funcs, countof(js_stkframes_funcs));

  JS_SetClassProto(ctx, js_stkframes_class_id, stkframes_proto);

  if(m)
    JS_SetModuleExport(ctx, m, "StkFrames", stkframes_ctor);
}

} // namespace stkjs
