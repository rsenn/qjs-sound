/* WvOut: realtime and network output */
#include "common.hpp"

namespace stkjs {

static JSClassID js_stkwvout_class_id;
static JSValue stkwvout_proto;
static JSValue rtwvout_proto;
static JSValue inetwvout_proto;

/* ============================================================ */
/* stk::WvOut -- RtWvOut, InetWvOut                        */
/* ============================================================ */

enum {
  INSTANCE_WVOUT_RTWVOUT = 0,
  INSTANCE_WVOUT_INETWVOUT,
};

static const qjsx::ctor_def stkwvout_ctors[] = {
  { "RtWvOut", 0, INSTANCE_WVOUT_RTWVOUT },
  { "InetWvOut", 0, INSTANCE_WVOUT_INETWVOUT },
};

static JSValue
js_stkwvout_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkWvOutPtr w;

  try {
    switch(magic) {
      case INSTANCE_WVOUT_RTWVOUT: {
        uint32_t nChannels = 1;
        double sampleRate = stk::Stk::sampleRate();
        int32_t deviceIndex = 0, bufferFrames = stk::RT_BUFFER_SIZE, nBuffers = 20;

        if(qjsx::args_from(ctx, 0, argc, argv, nChannels, sampleRate, deviceIndex, bufferFrames, nBuffers))
          return JS_EXCEPTION;

        w = std::make_shared<stk::RtWvOut>(nChannels, sampleRate, deviceIndex, bufferFrames, nBuffers);
        break;
      }
      case INSTANCE_WVOUT_INETWVOUT: {
        int32_t packetFrames = 1024;

        if(qjsx::args_from(ctx, 0, argc, argv, packetFrames))
          return JS_EXCEPTION;

        /* InetWvOut also has an(int port, ...) overload that opens a
         * connection immediately; without this cast to unsigned long an
         * int argument here binds to that overload instead, silently
         * attempting to connect to port `packetFrames`. */
        w = std::make_shared<stk::InetWvOut>(static_cast<unsigned long>(packetFrames));
        break;
      }
    }
  } catch(const std::exception& e) {
    return js_stk_throw(ctx, e);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkWvOutPtr>(ctx, new_target, js_stkwvout_class_id, std::move(w))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkwvout_ctors, magic));
  return obj;
}

enum {
  METHOD_WVOUT_TICK = 0,
  METHOD_WVOUT_CLIP_STATUS,
  METHOD_WVOUT_RESET_CLIP_STATUS,
};

static JSValue
js_stkwvout_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkWvOutPtr* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = qjsx::self<StkWvOutPtr>(ctx, this_val, js_stkwvout_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_WVOUT_TICK: {
      StkFramesPtr* a;

      if(argc > 0 && (a = frames_opaque(argv[0]))) {
        (*w)->tick(*a->get());
        break;
      }

      double sample = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, sample))
        return JS_EXCEPTION;
      (*w)->tick(sample);
      break;
    }
    case METHOD_WVOUT_CLIP_STATUS: {
      ret = JS_NewBool(ctx, (*w)->clipStatus());
      break;
    }
    case METHOD_WVOUT_RESET_CLIP_STATUS: {
      (*w)->resetClipStatus();
      break;
    }
  }

  return ret;
}

enum {
  PROP_WVOUT_FRAME_COUNT = 0,
  PROP_WVOUT_TIME,
};

static JSValue
js_stkwvout_get(JSContext* ctx, JSValueConst this_val, int magic) {
  StkWvOutPtr* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = qjsx::self<StkWvOutPtr>(ctx, this_val, js_stkwvout_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_WVOUT_FRAME_COUNT: {
      ret = JS_NewUint32(ctx, (*w)->getFrameCount());
      break;
    }
    case PROP_WVOUT_TIME: {
      ret = JS_NewFloat64(ctx, (*w)->getTime());
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkwvout_class = {
  .class_name = "StkWvOut",
  .finalizer = qjsx::finalize<StkWvOutPtr, js_stkwvout_class_id>,
};

static const JSCFunctionListEntry js_stkwvout_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 1, guarded<js_stkwvout_method>, METHOD_WVOUT_TICK),
  JS_CFUNC_MAGIC_DEF("clipStatus", 0, guarded<js_stkwvout_method>, METHOD_WVOUT_CLIP_STATUS),
  JS_CFUNC_MAGIC_DEF("resetClipStatus", 0, guarded<js_stkwvout_method>, METHOD_WVOUT_RESET_CLIP_STATUS),
  JS_CGETSET_MAGIC_DEF("frameCount", js_stkwvout_get, 0, PROP_WVOUT_FRAME_COUNT),
  JS_CGETSET_MAGIC_DEF("time", js_stkwvout_get, 0, PROP_WVOUT_TIME),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "StkWvOut", JS_PROP_CONFIGURABLE),
};

/* RtWvOut-only controls. */
enum {
  METHOD_RTWVOUT_START = 0,
  METHOD_RTWVOUT_STOP,
};

static JSValue
js_rtwvout_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkWvOutPtr* w;

  if(!(w = qjsx::self<StkWvOutPtr>(ctx, this_val, js_stkwvout_class_id)))
    return JS_EXCEPTION;

  stk::RtWvOut* r;
  if(!(r = qjsx::require<stk::RtWvOut>(ctx, w->get(), "not a RtWvOut")))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_RTWVOUT_START: r->start(); break;
    case METHOD_RTWVOUT_STOP: r->stop(); break;
  }

  return JS_UNDEFINED;
}

static const JSCFunctionListEntry js_rtwvout_funcs[] = {
  JS_CFUNC_MAGIC_DEF("start", 0, guarded<js_rtwvout_method>, METHOD_RTWVOUT_START),
  JS_CFUNC_MAGIC_DEF("stop", 0, guarded<js_rtwvout_method>, METHOD_RTWVOUT_STOP),
};

/* InetWvOut-only controls. */
enum {
  METHOD_INETWVOUT_CONNECT = 0,
  METHOD_INETWVOUT_DISCONNECT,
};

static JSValue
js_inetwvout_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkWvOutPtr* w;

  if(!(w = qjsx::self<StkWvOutPtr>(ctx, this_val, js_stkwvout_class_id)))
    return JS_EXCEPTION;

  stk::InetWvOut* n;
  if(!(n = qjsx::require<stk::InetWvOut>(ctx, w->get(), "not a InetWvOut")))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_INETWVOUT_CONNECT: {
      int32_t port = 0, protocol = stk::Socket::PROTO_TCP;
      uint32_t nChannels = 1, format = stk::Stk::STK_SINT16;
      std::string hostname = "localhost";

      if(qjsx::args_from(ctx, 0, argc, argv, port, protocol))
        return JS_EXCEPTION;
      if(argc > 2 && qjsx::with(ctx, argv[2], [&](const char* s) {
        hostname = s;
      }))
        return JS_EXCEPTION;
      if(argc > 3 && qjsx::args_from(ctx, 3, argc, argv, nChannels))
        return JS_EXCEPTION;
      if(argc > 4 && qjsx::args_from(ctx, 4, argc, argv, format))
        return JS_EXCEPTION;

      JSValue exc = JS_UNDEFINED;
      try {
        n->connect(port, (stk::Socket::ProtocolType)protocol, hostname.c_str(), nChannels, format);
      } catch(const std::exception& e) {
        exc = js_stk_throw(ctx, e);
      }

      if(JS_IsException(exc))
        return exc;
      break;
    }
    case METHOD_INETWVOUT_DISCONNECT: {
      n->disconnect();
      break;
    }
  }

  return JS_UNDEFINED;
}

static const JSCFunctionListEntry js_inetwvout_funcs[] = {
  JS_CFUNC_MAGIC_DEF("connect", 1, guarded<js_inetwvout_method>, METHOD_INETWVOUT_CONNECT),
  JS_CFUNC_MAGIC_DEF("disconnect", 0, guarded<js_inetwvout_method>, METHOD_INETWVOUT_DISCONNECT),
};

void
js_stk_wvout_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, stkwvout_ctors);
}

void
js_stk_wvout_init(JSContext* ctx, JSModuleDef* m) {
  /* stk::WvOut(RtWvOut, InetWvOut) */
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkwvout_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkwvout_class_id, &js_stkwvout_class);

  stkwvout_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, stkwvout_proto, js_stkwvout_funcs, countof(js_stkwvout_funcs));
  JS_SetClassProto(ctx, js_stkwvout_class_id, stkwvout_proto);

  rtwvout_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, rtwvout_proto, stkwvout_proto);
  JS_SetPropertyFunctionList(ctx, rtwvout_proto, js_rtwvout_funcs, countof(js_rtwvout_funcs));

  inetwvout_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, inetwvout_proto, stkwvout_proto);
  JS_SetPropertyFunctionList(ctx, inetwvout_proto, js_inetwvout_funcs, countof(js_inetwvout_funcs));

  if(m) {
    js_stk_bind_ctor(ctx, m, js_stkwvout_constructor, rtwvout_proto, stkwvout_ctors[INSTANCE_WVOUT_RTWVOUT]);
    js_stk_bind_ctor(ctx, m, js_stkwvout_constructor, inetwvout_proto, stkwvout_ctors[INSTANCE_WVOUT_INETWVOUT]);
  }
}

} // namespace stkjs
