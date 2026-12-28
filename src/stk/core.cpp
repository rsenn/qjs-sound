/* errors, argument helpers and the Stk base class */
#include "common.hpp"

namespace stkjs {

static JSClassID js_stk_class_id;
static JSValue stk_proto;
static JSValue stk_ctor;

/* stk::StkError and RtMidiError both derive from std::exception; the
 * realtime/streaming I/O constructors below are far more likely to fail in
 * ordinary use(missing device, bad host, no MIDI ports) than the DSP
 * classes bound elsewhere in this file, so their exceptions are translated
 * into JS exceptions instead of being left to propagate as C++ exceptions. */
JSValue
js_stk_throw(JSContext* ctx, const std::exception& e) {
  JSValue ret;

#ifdef SOUND_NO_REALTIME
  ret = JS_ThrowTypeError(ctx, "%s", e.what());
#else
  const RtMidiError* midi;

  /* a MIDI backend or port failure is no fault of the argument types */
  if(!(midi = dynamic_cast<const RtMidiError*>(&e)))
    ret = JS_ThrowTypeError(ctx, "%s", e.what());
  else if(midi->getType() == RtMidiError::INVALID_PARAMETER)
    ret = JS_ThrowRangeError(ctx, "%s", e.what());
  else
    ret = JS_ThrowInternalError(ctx, "%s", e.what());
#endif

  StkBuffer::clear();
  return ret;
}

/* js_throw_stkerror: throws an stk::StkError as a JS exception.
 *
 *   FUNCTION_ARGUMENT -> RangeError, MEMORY_ALLOCATION -> out of memory,
 *   anything else -> InternalError with the STK message
 *
 *   stk::StkError&  err  the caught error (getType is not const)
 *
 *   returns  JS_EXCEPTION
 */
JSValue
js_throw_stkerror(JSContext* ctx, stk::StkError& err) {
  JSValue ret;

  switch(err.getType()) {
    case stk::StkError::FUNCTION_ARGUMENT: ret = JS_ThrowRangeError(ctx, "%s", err.what()); break;
    case stk::StkError::MEMORY_ALLOCATION: ret = JS_ThrowOutOfMemory(ctx); break;
    default: ret = JS_ThrowInternalError(ctx, "%s", err.what()); break;
  }

  StkBuffer::clear();
  return ret;
}

/* js_stk_count: reads a frame count, rejecting negatives with a RangeError. */
int
js_stk_count(JSContext* ctx, JSValueConst v, uint32_t* out) {
  int64_t n;

  if(JS_ToInt64(ctx, &n, v))
    return -1;
  if(n < 0 || n > 0x7fffffff) {
    JS_ThrowRangeError(ctx, "frame count out of range");
    return -1;
  }

  *out = n;
  return 0;
}

/* js_stk_channel: reads the optional channel argument of tick().
 *
 *   JSValueConst  v          the argument; undefined keeps channel 0
 *   uint32_t      nchannels  channels available, from StkFrames::channels()
 *   uint32_t*     out        receives the channel
 *
 *   returns  0, or -1 with a RangeError thrown for a channel outside 0..nchannels-1
 */
int
js_stk_channel(JSContext* ctx, JSValueConst v, uint32_t nchannels, uint32_t* out) {
  int64_t channel = 0;

  if(!JS_IsUndefined(v) && JS_ToInt64(ctx, &channel, v))
    return -1;
  if(channel < 0 || channel >= nchannels) {
    JS_ThrowRangeError(ctx, "channel %" PRId64 " out of range (0..%u)", channel, nchannels ? nchannels - 1 : 0);
    return -1;
  }

  *out = channel;
  return 0;
}

static JSValue
js_stk_get(JSContext* ctx, JSValueConst this_val, int magic) {
  StkPtr* s;
  JSValue ret = JS_UNDEFINED;

  if(!(s = qjsx::self<StkPtr>(ctx, this_val, js_stk_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_SAMPLERATE: {
      ret = JS_NewFloat64(ctx, (*s)->sampleRate());
      break;
    }
  }

  return ret;
}

static JSValue
js_stk_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  StkPtr* s;

  if(!(s = qjsx::self<StkPtr>(ctx, this_val, js_stk_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_SAMPLERATE: {
      double rate = 0;
      if(qjsx::args(ctx, 1, &value, rate))
        return JS_EXCEPTION;
      (*s)->setSampleRate(rate);
      break;
    }
  }

  return JS_UNDEFINED;
}

static JSClassDef js_stk_class = {
  .class_name = "Stk",
  .finalizer = qjsx::finalize<StkPtr, js_stk_class_id>,
};

static const JSCFunctionListEntry js_stk_funcs[] = {
  JS_CGETSET_MAGIC_DEF("sampleRate", js_stk_get, js_stk_set, PROP_SAMPLERATE),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Stk", JS_PROP_CONFIGURABLE),
};

/* Several STK classes(the FM family, SingWave, Whistle, Brass, Flute, ...)
 * load .raw wavetable files from disk at construction time, resolved
 * relative to stk::Stk::rawwavePath() (default "../../rawwaves/", relative
 * to the process cwd) - a missing/incorrect path throws a raw stk::StkError
 * that terminates the process(uncaught C++ exception), not a catchable JS
 * error. Expose it so JS can point it at third_party/stk/rawwaves(or
 * wherever rawwaves/ was installed) before constructing such a class. */
static JSValue
js_stk_set_rawwave_path(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  const char* path;
  if(!(path = JS_ToCString(ctx, argv[0])))
    return JS_EXCEPTION;
  stk::Stk::setRawwavePath(path);
  JS_FreeCString(ctx, path);
  return JS_UNDEFINED;
}

static JSValue
js_stk_get_rawwave_path(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  return JS_NewString(ctx, stk::Stk::rawwavePath().c_str());
}

/* Stk.sampleRate() / Stk.setSampleRate(rate): the rate every STK object created afterwards uses.
 *
 * ```js
 * Stk.setSampleRate(48000);
 * Stk.sampleRate(); // 48000
 * ```
 */
static JSValue
js_stk_static_sample_rate(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  return JS_NewFloat64(ctx, stk::Stk::sampleRate());
}

static JSValue
js_stk_static_set_sample_rate(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  double rate;

  if(argc < 1 || JS_ToFloat64(ctx, &rate, argv[0]))
    return argc < 1 ? JS_ThrowTypeError(ctx, "setSampleRate requires a rate") : JS_EXCEPTION;
  if(!(rate > 0))
    return JS_ThrowRangeError(ctx, "sample rate must be positive");

  stk::Stk::setSampleRate(rate);
  return JS_UNDEFINED;
}

static const JSCFunctionListEntry js_stk_static_funcs[] = {
  JS_CFUNC_DEF("sampleRate", 0, js_stk_static_sample_rate),
  JS_CFUNC_DEF("setSampleRate", 1, js_stk_static_set_sample_rate),
  JS_CFUNC_DEF("setRawwavePath", 1, js_stk_set_rawwave_path),
  JS_CFUNC_DEF("rawwavePath", 0, js_stk_get_rawwave_path),
};

void
js_stk_core_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "Stk");
}

void
js_stk_core_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_stk_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stk_class_id, &js_stk_class);

  stk_ctor = JS_NewObject(ctx); // JS_NewCFunction2(ctx, js_stk_constructor,
                                // "Stk", 1, JS_CFUNC_constructor, 0);
  JS_SetPropertyFunctionList(ctx, stk_ctor, js_stk_static_funcs, countof(js_stk_static_funcs));
  stk_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stk_proto, js_stk_funcs, countof(js_stk_funcs));

  JS_SetClassProto(ctx, js_stk_class_id, stk_proto);

  if(m)
    JS_SetModuleExport(ctx, m, "Stk", stk_ctor);
}

} // namespace stkjs
