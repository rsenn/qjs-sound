/* FileLoop */
#include "common.hpp"

namespace stkjs {

static JSClassID js_stkfileloop_class_id;
static JSValue fileloop_proto;

/* ============================================================ */
/* stk::FileLoop -- a looping sample player                      */
/* ============================================================ */

/* stk::FileLoop derives from FileWvIn with protected access, so it is not a
 * WvIn (no conversion to the base) and cannot join the StkWvIn family.
 * loaded() tells whether it has frames: channelsOut() keeps the count of the
 * last file after closeFile(), lastFrame() does not. */
struct StkFileLoop : stk::FileLoop {
  using stk::FileLoop::FileLoop;

  bool
  loaded() const {
    return lastFrame_.channels() > 0;
  }

  unsigned int
  channels() const {
    return loaded() ? channelsOut() : 0;
  }
};

typedef std::shared_ptr<StkFileLoop> StkFileLoopPtr;

static JSValue
js_stkfileloop_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkFileLoopPtr l;
  std::string name;
  StkFileOpts o;

  if(js_stk_file_args(ctx, argc, argv, name, o))
    return JS_EXCEPTION;

  try {
    if(name.empty())
      l = std::make_shared<StkFileLoop>(o.chunkThreshold, o.chunkSize);
    else
      l = std::make_shared<StkFileLoop>(name, o.raw, o.normalize, o.chunkThreshold, o.chunkSize, o.int2float);
  } catch(const std::exception& e) {
    return js_stk_throw(ctx, e);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkFileLoopPtr>(ctx, new_target, js_stkfileloop_class_id, std::move(l))))
    return obj;

  js_set_tostringtag(ctx, obj, "FileLoop");
  return obj;
}

enum {
  METHOD_FILELOOP_TICK = 0,
  METHOD_FILELOOP_OPEN_FILE,
  METHOD_FILELOOP_CLOSE_FILE,
  METHOD_FILELOOP_RESET,
  METHOD_FILELOOP_NORMALIZE,
  METHOD_FILELOOP_GET_SIZE,
  METHOD_FILELOOP_GET_FILE_RATE,
  METHOD_FILELOOP_SET_RATE,
  METHOD_FILELOOP_SET_FREQUENCY,
  METHOD_FILELOOP_ADD_TIME,
  METHOD_FILELOOP_ADD_PHASE,
  METHOD_FILELOOP_ADD_PHASE_OFFSET,
  METHOD_FILELOOP_LAST_OUT,
};

static JSValue
js_stkfileloop_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkFileLoopPtr* l;
  JSValue ret = JS_UNDEFINED;

  if(!(l = qjsx::self<StkFileLoopPtr>(ctx, this_val, js_stkfileloop_class_id)))
    return JS_EXCEPTION;

  /* without a file there are no channels: tick gives silence, lastOut 0 */
  const uint32_t nch = (*l)->channels();

  switch(magic) {
    case METHOD_FILELOOP_TICK: {
      StkFramesPtr* a;
      uint32_t channel = 0;

      if(argc > 0 && (a = frames_opaque(argv[0]))) {
        const uint32_t fch = (*a->get()).channels();

        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, fch, &channel))
          return JS_EXCEPTION;

        /* tick(frames) writes nch values per frame, from channel on */
        if(channel + nch > fch)
          return JS_ThrowRangeError(ctx, "frames has %u channel%s, tick needs %u from channel %u", fch, fch == 1 ? "" : "s", nch, channel);

        if(nch)
          (*l)->tick(*a->get(), channel);

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      if(!nch) {
        ret = JS_NewFloat64(ctx, 0);
        break;
      }

      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, nch, &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*l)->tick(channel));
      break;
    }
    case METHOD_FILELOOP_OPEN_FILE: {
      std::string name;
      StkFileOpts o;

      if(!qjsx::present(argc, argv, 0))
        return JS_ThrowTypeError(ctx, "openFile requires a file name");
      if(js_stk_file_args(ctx, argc, argv, name, o))
        return JS_EXCEPTION;

      (*l)->openFile(name, o.raw, o.normalize, o.int2float);
      break;
    }
    case METHOD_FILELOOP_CLOSE_FILE: (*l)->closeFile(); break;
    case METHOD_FILELOOP_RESET: (*l)->reset(); break;
    case METHOD_FILELOOP_NORMALIZE: {
      double peak = 1.0;

      if(qjsx::args(ctx, argc, argv, peak))
        return JS_EXCEPTION;

      (*l)->normalize(peak);
      break;
    }
    case METHOD_FILELOOP_GET_SIZE: ret = JS_NewInt64(ctx, nch ? (*l)->getSize() : 0); break;
    case METHOD_FILELOOP_GET_FILE_RATE: ret = JS_NewFloat64(ctx, (*l)->getFileRate()); break;
    case METHOD_FILELOOP_SET_RATE:
    case METHOD_FILELOOP_SET_FREQUENCY:
    case METHOD_FILELOOP_ADD_TIME:
    case METHOD_FILELOOP_ADD_PHASE:
    case METHOD_FILELOOP_ADD_PHASE_OFFSET: {
      double v = 0;

      if(argc < 1)
        return JS_ThrowTypeError(ctx, "argument required");
      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      /* these divide by the file size or index the data: no file, no effect */
      if(!nch)
        break;

      switch(magic) {
        case METHOD_FILELOOP_SET_RATE: (*l)->setRate(v); break;
        case METHOD_FILELOOP_SET_FREQUENCY: (*l)->setFrequency(v); break;
        case METHOD_FILELOOP_ADD_TIME: (*l)->addTime(v); break;
        case METHOD_FILELOOP_ADD_PHASE: (*l)->addPhase(v); break;
        case METHOD_FILELOOP_ADD_PHASE_OFFSET: (*l)->addPhaseOffset(v); break;
      }
      break;
    }
    case METHOD_FILELOOP_LAST_OUT: {
      uint32_t channel = 0;

      if(!nch) {
        ret = JS_NewFloat64(ctx, 0);
        break;
      }
      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, nch, &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*l)->lastOut(channel));
      break;
    }
  }

  return ret;
}

static JSValue
js_stkfileloop_get(JSContext* ctx, JSValueConst this_val, int magic) {
  StkFileLoopPtr* l;

  if(!(l = qjsx::self<StkFileLoopPtr>(ctx, this_val, js_stkfileloop_class_id)))
    return JS_EXCEPTION;

  return JS_NewUint32(ctx, (*l)->channels());
}

static JSClassDef js_stkfileloop_class = {
  .class_name = "FileLoop",
  .finalizer = qjsx::finalize<StkFileLoopPtr, js_stkfileloop_class_id>,
};

static const JSCFunctionListEntry js_stkfileloop_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 0, guarded<js_stkfileloop_method>, METHOD_FILELOOP_TICK),
  JS_CFUNC_MAGIC_DEF("openFile", 1, guarded<js_stkfileloop_method>, METHOD_FILELOOP_OPEN_FILE),
  JS_CFUNC_MAGIC_DEF("closeFile", 0, guarded<js_stkfileloop_method>, METHOD_FILELOOP_CLOSE_FILE),
  JS_CFUNC_MAGIC_DEF("reset", 0, guarded<js_stkfileloop_method>, METHOD_FILELOOP_RESET),
  JS_CFUNC_MAGIC_DEF("normalize", 0, guarded<js_stkfileloop_method>, METHOD_FILELOOP_NORMALIZE),
  JS_CFUNC_MAGIC_DEF("getSize", 0, guarded<js_stkfileloop_method>, METHOD_FILELOOP_GET_SIZE),
  JS_CFUNC_MAGIC_DEF("getFileRate", 0, guarded<js_stkfileloop_method>, METHOD_FILELOOP_GET_FILE_RATE),
  JS_CFUNC_MAGIC_DEF("setRate", 1, guarded<js_stkfileloop_method>, METHOD_FILELOOP_SET_RATE),
  JS_CFUNC_MAGIC_DEF("setFrequency", 1, guarded<js_stkfileloop_method>, METHOD_FILELOOP_SET_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("addTime", 1, guarded<js_stkfileloop_method>, METHOD_FILELOOP_ADD_TIME),
  JS_CFUNC_MAGIC_DEF("addPhase", 1, guarded<js_stkfileloop_method>, METHOD_FILELOOP_ADD_PHASE),
  JS_CFUNC_MAGIC_DEF("addPhaseOffset", 1, guarded<js_stkfileloop_method>, METHOD_FILELOOP_ADD_PHASE_OFFSET),
  JS_CFUNC_MAGIC_DEF("lastOut", 0, guarded<js_stkfileloop_method>, METHOD_FILELOOP_LAST_OUT),
  JS_CGETSET_MAGIC_DEF("channelsOut", js_stkfileloop_get, 0, 0),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "FileLoop", JS_PROP_CONFIGURABLE),
};

void
js_stk_fileloop_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "FileLoop");
}

void
js_stk_fileloop_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor;

  /* stk::FileLoop (not a WvIn: protected base) */
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkfileloop_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkfileloop_class_id, &js_stkfileloop_class);

  fileloop_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, fileloop_proto, js_stkfileloop_funcs, countof(js_stkfileloop_funcs));
  JS_SetClassProto(ctx, js_stkfileloop_class_id, fileloop_proto);

  if(m) {
    ctor = JS_NewCFunctionMagic(ctx, js_stkfileloop_constructor, "FileLoop", 0, JS_CFUNC_constructor_magic, 0);
    JS_DefinePropertyValueStr(ctx, ctor, "prototype", JS_DupValue(ctx, fileloop_proto), 0);
    JS_SetModuleExport(ctx, m, "FileLoop", ctor);
  }
}

} // namespace stkjs
