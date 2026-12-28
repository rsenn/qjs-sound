/* WvIn: realtime, network and file input */
#include "common.hpp"

namespace stkjs {

static JSClassID js_stkwvin_class_id;
static JSValue stkwvin_proto;
static JSValue rtwvin_proto;
static JSValue inetwvin_proto;
static JSValue filewvin_proto;

/* ============================================================ */
/* stk::WvIn -- RtWvIn, InetWvIn                           */
/* ============================================================ */

enum {
#ifndef SOUND_NO_REALTIME
  INSTANCE_WVIN_RTWVIN = 0,
  INSTANCE_WVIN_INETWVIN,
#endif
  INSTANCE_WVIN_FILEWVIN,
};

static const qjsx::ctor_def stkwvin_ctors[] = {
#ifndef SOUND_NO_REALTIME
  { "RtWvIn", 0, INSTANCE_WVIN_RTWVIN },
  { "InetWvIn", 0, INSTANCE_WVIN_INETWVIN },
#endif
  { "FileWvIn", 0, INSTANCE_WVIN_FILEWVIN },
};

/* js_stk_file_args: reads the constructor arguments of FileWvIn and FileLoop.
 *
 * `(name, raw, normalize, chunkThreshold, chunkSize, int2float)`; an absent
 * or undefined argument keeps the default of o.
 *
 *   JSContext*     ctx   context, for the exception
 *   int            argc  number of arguments passed
 *   JSValueConst   argv  the arguments
 *   std::string&   name  receives the file name, stays empty without one
 *   StkFileOpts&   o     receives the options
 *
 *   returns  0, or -1 with the exception thrown
 */
int
js_stk_file_args(JSContext* ctx, int argc, JSValueConst argv[], std::string& name, StkFileOpts& o) {
  if(qjsx::present(argc, argv, 0)) {
    const char* s;

    if(!(s = JS_ToCString(ctx, argv[0])))
      return -1;
    name = s;
    JS_FreeCString(ctx, s);
  }

  return qjsx::args_from(ctx, 1, argc, argv, o.raw, o.normalize, o.chunkThreshold, o.chunkSize, o.int2float);
}

/* js_stk_bind_ctor: binds one constructor of a table to its own prototype.
 *
 * qjsx::bind_ctors gives every constructor of a table the same prototype; the I/O classes
 * (RtWvIn, InetWvIn, ...) each have a prototype of their own.
 *
 *   JSCFunctionMagic*  fn     the C function shared by the family
 *   JSValueConst       proto  prototype of this class
 *   ctor_def&          def    its row of the constructor table
 */
void
js_stk_bind_ctor(JSContext* ctx, JSModuleDef* m, JSCFunctionMagic* fn, JSValueConst proto, const qjsx::ctor_def& def) {
  JSValue ctor = JS_NewCFunctionMagic(ctx, fn, def.name, def.length, JS_CFUNC_constructor_magic, def.magic);

  JS_DefinePropertyValueStr(ctx, ctor, "prototype", JS_DupValue(ctx, proto), 0);
  JS_SetModuleExport(ctx, m, def.export_name ? def.export_name : def.name, ctor);
}

static JSValue
js_stkwvin_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkWvInPtr w;

  try {
    switch(magic) {
#ifndef SOUND_NO_REALTIME
      case INSTANCE_WVIN_RTWVIN: {
        uint32_t nChannels = 1;
        double sampleRate = stk::Stk::sampleRate();
        int32_t deviceIndex = 0, bufferFrames = stk::RT_BUFFER_SIZE, nBuffers = 20;

        if(qjsx::args_from(ctx, 0, argc, argv, nChannels, sampleRate, deviceIndex, bufferFrames, nBuffers))
          return JS_EXCEPTION;

        w = std::make_shared<stk::RtWvIn>(nChannels, sampleRate, deviceIndex, bufferFrames, nBuffers);
        break;
      }
      case INSTANCE_WVIN_INETWVIN: {
        int32_t bufferFrames = 1024, nBuffers = 8;

        if(qjsx::args_from(ctx, 0, argc, argv, bufferFrames, nBuffers))
          return JS_EXCEPTION;

        w = std::make_shared<stk::InetWvIn>(bufferFrames, nBuffers);
        break;
      }
#endif
      case INSTANCE_WVIN_FILEWVIN: {
        std::string name;
        StkFileOpts o;

        if(js_stk_file_args(ctx, argc, argv, name, o))
          return JS_EXCEPTION;

        if(name.empty())
          w = std::make_shared<stk::FileWvIn>(o.chunkThreshold, o.chunkSize);
        else
          w = std::make_shared<stk::FileWvIn>(name, o.raw, o.normalize, o.chunkThreshold, o.chunkSize, o.int2float);
        break;
      }
    }
  } catch(const std::exception& e) {
    return js_stk_throw(ctx, e);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkWvInPtr>(ctx, new_target, js_stkwvin_class_id, std::move(w))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkwvin_ctors, magic));
  return obj;
}

/* js_stkwvin_channels: channels the input yields right now.
 *
 * A FileWvIn keeps the channel count of its last file in channelsOut() after
 * closeFile(), when it has no frames any more; its lastFrame() tells.
 *
 *   StkWvInPtr&  w  the input
 *
 *   returns  channelsOut(), 0 for a FileWvIn without a file
 */
static uint32_t
js_stkwvin_channels(const StkWvInPtr& w) {
  if(const stk::FileWvIn* f = dynamic_cast<const stk::FileWvIn*>(w.get()))
    return f->lastFrame().channels();

  return w->channelsOut();
}

enum {
  METHOD_WVIN_TICK = 0,
};

static JSValue
js_stkwvin_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkWvInPtr* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = qjsx::self<StkWvInPtr>(ctx, this_val, js_stkwvin_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_WVIN_TICK: {
      StkFramesPtr* a;
      uint32_t channel = 0;

      /* a FileWvIn without a file has no channels and yields silence */
      const uint32_t nch = js_stkwvin_channels(*w);

      if(argc > 0 && (a = frames_opaque(argv[0]))) {
        const uint32_t fch = (*a->get()).channels();

        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, fch, &channel))
          return JS_EXCEPTION;

        /* tick(frames) writes nch values per frame, from channel on */
        if(channel + nch > fch)
          return JS_ThrowRangeError(ctx, "frames has %u channel%s, tick needs %u from channel %u", fch, fch == 1 ? "" : "s", nch, channel);

        if(nch)
          (*w)->tick(*a->get(), channel);

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      if(!nch) {
        ret = JS_NewFloat64(ctx, 0);
        break;
      }

      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, nch, &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*w)->tick(channel));
      break;
    }
  }

  return ret;
}

enum {
  PROP_WVIN_CHANNELS_OUT = 0,
  PROP_WVIN_LAST_FRAME,
};

static JSValue
js_stkwvin_get(JSContext* ctx, JSValueConst this_val, int magic) {
  StkWvInPtr* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = qjsx::self<StkWvInPtr>(ctx, this_val, js_stkwvin_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_WVIN_CHANNELS_OUT: {
      ret = JS_NewUint32(ctx, js_stkwvin_channels(*w));
      break;
    }
    case PROP_WVIN_LAST_FRAME: {
      const stk::StkFrames& lf = (*w)->lastFrame();
      unsigned int nch = lf.channels();
      JSValue arr = JS_NewArray(ctx);
      for(unsigned int c = 0; c < nch; c++)
        JS_SetPropertyUint32(ctx, arr, c, JS_NewFloat64(ctx, lf[c]));
      ret = arr;
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkwvin_class = {
  .class_name = "StkWvIn",
  .finalizer = qjsx::finalize<StkWvInPtr, js_stkwvin_class_id>,
};

static const JSCFunctionListEntry js_stkwvin_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 1, guarded<js_stkwvin_method>, METHOD_WVIN_TICK),
  JS_CGETSET_MAGIC_DEF("channelsOut", js_stkwvin_get, 0, PROP_WVIN_CHANNELS_OUT),
  JS_CGETSET_MAGIC_DEF("lastFrame", js_stkwvin_get, 0, PROP_WVIN_LAST_FRAME),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "StkWvIn", JS_PROP_CONFIGURABLE),
};

#ifndef SOUND_NO_REALTIME
/* RtWvIn-only controls(RtWvIn::start/stop are not declared on the
 * WvIn base, so dispatch via dynamic_cast same as the TwinTDrum/Tr909
 * instrument subclasses above). */
enum {
  METHOD_RTWVIN_START = 0,
  METHOD_RTWVIN_STOP,
};

static JSValue
js_rtwvin_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkWvInPtr* w;

  if(!(w = qjsx::self<StkWvInPtr>(ctx, this_val, js_stkwvin_class_id)))
    return JS_EXCEPTION;

  stk::RtWvIn* r;
  if(!(r = qjsx::require<stk::RtWvIn>(ctx, w->get(), "not a RtWvIn")))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_RTWVIN_START: r->start(); break;
    case METHOD_RTWVIN_STOP: r->stop(); break;
  }

  return JS_UNDEFINED;
}

static const JSCFunctionListEntry js_rtwvin_funcs[] = {
  JS_CFUNC_MAGIC_DEF("start", 0, guarded<js_rtwvin_method>, METHOD_RTWVIN_START),
  JS_CFUNC_MAGIC_DEF("stop", 0, guarded<js_rtwvin_method>, METHOD_RTWVIN_STOP),
};

/* InetWvIn-only controls. */
enum {
  METHOD_INETWVIN_LISTEN = 0,
  METHOD_INETWVIN_IS_CONNECTED,
};

static JSValue
js_inetwvin_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkWvInPtr* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = qjsx::self<StkWvInPtr>(ctx, this_val, js_stkwvin_class_id)))
    return JS_EXCEPTION;

  stk::InetWvIn* n;
  if(!(n = qjsx::require<stk::InetWvIn>(ctx, w->get(), "not a InetWvIn")))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_INETWVIN_LISTEN: {
      int32_t port = 2006, protocol = stk::Socket::PROTO_TCP;
      uint32_t nChannels = 1, format = stk::Stk::STK_SINT16;

      if(qjsx::args_from(ctx, 0, argc, argv, port, nChannels, format, protocol))
        return JS_EXCEPTION;

      try {
        n->listen(port, nChannels, format, (stk::Socket::ProtocolType)protocol);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      break;
    }
    case METHOD_INETWVIN_IS_CONNECTED: {
      ret = JS_NewBool(ctx, n->isConnected());
      break;
    }
  }

  return ret;
}

static const JSCFunctionListEntry js_inetwvin_funcs[] = {
  JS_CFUNC_MAGIC_DEF("listen", 0, guarded<js_inetwvin_method>, METHOD_INETWVIN_LISTEN),
  JS_CFUNC_MAGIC_DEF("isConnected", 0, guarded<js_inetwvin_method>, METHOD_INETWVIN_IS_CONNECTED),
};
#endif

/* FileWvIn-only controls: the file, the read rate and the read position.
 * FileLoop below has the same names but is not a WvIn, so it has its own
 * class. */
enum {
  METHOD_FILEWVIN_OPEN_FILE = 0,
  METHOD_FILEWVIN_CLOSE_FILE,
  METHOD_FILEWVIN_RESET,
  METHOD_FILEWVIN_NORMALIZE,
  METHOD_FILEWVIN_GET_SIZE,
  METHOD_FILEWVIN_GET_FILE_RATE,
  METHOD_FILEWVIN_IS_OPEN,
  METHOD_FILEWVIN_IS_FINISHED,
  METHOD_FILEWVIN_SET_RATE,
  METHOD_FILEWVIN_ADD_TIME,
  METHOD_FILEWVIN_SET_INTERPOLATE,
  METHOD_FILEWVIN_LAST_OUT,
};

static JSValue
js_filewvin_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkWvInPtr* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = qjsx::self<StkWvInPtr>(ctx, this_val, js_stkwvin_class_id)))
    return JS_EXCEPTION;

  stk::FileWvIn* f;
  if(!(f = qjsx::require<stk::FileWvIn>(ctx, w->get(), "not a FileWvIn")))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_FILEWVIN_OPEN_FILE: {
      std::string name;
      StkFileOpts o;

      if(!qjsx::present(argc, argv, 0))
        return JS_ThrowTypeError(ctx, "openFile requires a file name");
      if(js_stk_file_args(ctx, argc, argv, name, o))
        return JS_EXCEPTION;

      /* chunkThreshold and chunkSize can only be given to the constructor */
      f->openFile(name, o.raw, o.normalize, o.int2float);
      break;
    }
    case METHOD_FILEWVIN_CLOSE_FILE: f->closeFile(); break;
    case METHOD_FILEWVIN_RESET: f->reset(); break;
    case METHOD_FILEWVIN_NORMALIZE: {
      double peak = 1.0;

      if(qjsx::args(ctx, argc, argv, peak))
        return JS_EXCEPTION;

      f->normalize(peak);
      break;
    }
    /* stk leaves the size uninitialized until a file is opened, and keeps the old one after closeFile */
    case METHOD_FILEWVIN_GET_SIZE: ret = JS_NewInt64(ctx, js_stkwvin_channels(*w) ? f->getSize() : 0); break;
    case METHOD_FILEWVIN_GET_FILE_RATE: ret = JS_NewFloat64(ctx, f->getFileRate()); break;
    case METHOD_FILEWVIN_IS_OPEN: ret = JS_NewBool(ctx, f->isOpen()); break;
    case METHOD_FILEWVIN_IS_FINISHED: ret = JS_NewBool(ctx, f->isFinished()); break;
    case METHOD_FILEWVIN_SET_RATE:
    case METHOD_FILEWVIN_ADD_TIME: {
      double v = 0;

      if(argc < 1)
        return JS_ThrowTypeError(ctx, "argument required");
      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      if(magic == METHOD_FILEWVIN_SET_RATE)
        f->setRate(v);
      else
        f->addTime(v);
      break;
    }
    case METHOD_FILEWVIN_SET_INTERPOLATE: {
      bool on = true;

      if(qjsx::args(ctx, argc, argv, on))
        return JS_EXCEPTION;

      f->setInterpolate(on);
      break;
    }
    case METHOD_FILEWVIN_LAST_OUT: {
      uint32_t channel = 0;

      const uint32_t nch = js_stkwvin_channels(*w);

      if(!nch) {
        ret = JS_NewFloat64(ctx, 0);
        break;
      }
      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, nch, &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, f->lastOut(channel));
      break;
    }
  }

  return ret;
}

static const JSCFunctionListEntry js_filewvin_funcs[] = {
  JS_CFUNC_MAGIC_DEF("openFile", 1, guarded<js_filewvin_method>, METHOD_FILEWVIN_OPEN_FILE),
  JS_CFUNC_MAGIC_DEF("closeFile", 0, guarded<js_filewvin_method>, METHOD_FILEWVIN_CLOSE_FILE),
  JS_CFUNC_MAGIC_DEF("reset", 0, guarded<js_filewvin_method>, METHOD_FILEWVIN_RESET),
  JS_CFUNC_MAGIC_DEF("normalize", 0, guarded<js_filewvin_method>, METHOD_FILEWVIN_NORMALIZE),
  JS_CFUNC_MAGIC_DEF("getSize", 0, guarded<js_filewvin_method>, METHOD_FILEWVIN_GET_SIZE),
  JS_CFUNC_MAGIC_DEF("getFileRate", 0, guarded<js_filewvin_method>, METHOD_FILEWVIN_GET_FILE_RATE),
  JS_CFUNC_MAGIC_DEF("isOpen", 0, guarded<js_filewvin_method>, METHOD_FILEWVIN_IS_OPEN),
  JS_CFUNC_MAGIC_DEF("isFinished", 0, guarded<js_filewvin_method>, METHOD_FILEWVIN_IS_FINISHED),
  JS_CFUNC_MAGIC_DEF("setRate", 1, guarded<js_filewvin_method>, METHOD_FILEWVIN_SET_RATE),
  JS_CFUNC_MAGIC_DEF("addTime", 1, guarded<js_filewvin_method>, METHOD_FILEWVIN_ADD_TIME),
  JS_CFUNC_MAGIC_DEF("setInterpolate", 1, guarded<js_filewvin_method>, METHOD_FILEWVIN_SET_INTERPOLATE),
  JS_CFUNC_MAGIC_DEF("lastOut", 0, guarded<js_filewvin_method>, METHOD_FILEWVIN_LAST_OUT),
};

void
js_stk_wvin_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, stkwvin_ctors);
}

void
js_stk_wvin_init(JSContext* ctx, JSModuleDef* m) {
  /* stk::WvIn(RtWvIn, InetWvIn) */
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkwvin_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkwvin_class_id, &js_stkwvin_class);

  stkwvin_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, stkwvin_proto, js_stkwvin_funcs, countof(js_stkwvin_funcs));
  JS_SetClassProto(ctx, js_stkwvin_class_id, stkwvin_proto);

#ifndef SOUND_NO_REALTIME
  rtwvin_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, rtwvin_proto, stkwvin_proto);
  JS_SetPropertyFunctionList(ctx, rtwvin_proto, js_rtwvin_funcs, countof(js_rtwvin_funcs));

  inetwvin_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, inetwvin_proto, stkwvin_proto);
  JS_SetPropertyFunctionList(ctx, inetwvin_proto, js_inetwvin_funcs, countof(js_inetwvin_funcs));
#endif

  filewvin_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, filewvin_proto, stkwvin_proto);
  JS_SetPropertyFunctionList(ctx, filewvin_proto, js_filewvin_funcs, countof(js_filewvin_funcs));

  if(m) {
#ifndef SOUND_NO_REALTIME
    js_stk_bind_ctor(ctx, m, js_stkwvin_constructor, rtwvin_proto, stkwvin_ctors[INSTANCE_WVIN_RTWVIN]);
    js_stk_bind_ctor(ctx, m, js_stkwvin_constructor, inetwvin_proto, stkwvin_ctors[INSTANCE_WVIN_INETWVIN]);
#endif
    js_stk_bind_ctor(ctx, m, js_stkwvin_constructor, filewvin_proto, stkwvin_ctors[INSTANCE_WVIN_FILEWVIN]);
  }
}

} // namespace stkjs
