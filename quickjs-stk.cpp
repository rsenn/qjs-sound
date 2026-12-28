#include <quickjs-compat.h>
#ifndef QUICKJS_NG
#include <cutils.h>
#endif

#include <vector>
#include <algorithm>
#include <memory>
#include <cmath>
#include <cstring>
#include <cinttypes>

#include "defines.h"
#include "js-utils.hpp"
#include "js-typedarray.h"
#include "Stk.h"
#include "Generator.h"
#include "Filter.h"
#include "Effect.h"
#include "FM.h"
#include "Instrmnt.h"

/* stk::Filter */
#include "BiQuad.h"
#include "DelayA.h"
#include "DelayL.h"
#include "Delay.h"
#include "Fir.h"
#include "FormSwep.h"
#include "Iir.h"
#include "OnePole.h"
#include "OneZero.h"
#include "PoleZero.h"
#include "TapDelay.h"
#include "TwoPole.h"
#include "TwoZero.h"

/* stk::Function */
#include "Function.h"
#include "Cubic.h"
#include "BowTable.h"
#include "JetTable.h"
#include "ReedTable.h"

/* stk::Generator */
#include "ADSR.h"
#include "Asymp.h"
#include "BlitSaw.h"
#include "BlitSquare.h"
#include "Blit.h"
#include "Envelope.h"
#include "Granulate.h"
#include "Modulate.h"
#include "Noise.h"
#include "SineWave.h"
#include "SingWave.h"

/* stk::Effect */
#include "Chorus.h"
#include "Echo.h"
#include "FreeVerb.h"
#include "JCRev.h"
#include "LentPitShift.h"
#include "NRev.h"
#include "PRCRev.h"
#include "PitShift.h"

/* stk::FM */
#include "BeeThree.h"
#include "FMVoices.h"
#include "HevyMetl.h"
#include "PercFlut.h"
#include "Rhodey.h"
#include "TubeBell.h"
#include "Wurley.h"

/* stk::Instr */
#include "BandedWG.h"
#include "BlowBotl.h"
#include "BlowHole.h"
#include "Bowed.h"
#include "Brass.h"
#include "Clarinet.h"
#include "Drummer.h"
#include "FM.h"
#include "Flute.h"
#include "Guitar.h"
#include "Mandolin.h"
#include "Mesh2D.h"
#include "Modal.h"
#include "Plucked.h"
#include "Modal.h"
#include "ModalBar.h"
#include "Moog.h"
#include "Recorder.h"
#include "Resonate.h"
#include "Sampler.h"
#include "Saxofony.h"
#include "Shakers.h"
#include "Simple.h"
#include "Sitar.h"
#include "StifKarp.h"
#include "Twang.h"
#include "VoicForm.h"
#include "Whistle.h"

#include "Sampler.h"
#include "Moog.h"

/* stk::IO(realtime audio/MIDI, streaming, and MIDI file support) */
#include "WvIn.h"
#include "FileWvIn.h"
#include "FileLoop.h"
#include "Voicer.h"
#include "WvOut.h"
#include "RtAudio.h"
#include "RtWvIn.h"
#include "RtWvOut.h"
#include "InetWvIn.h"
#include "InetWvOut.h"
#include "MidiFileIn.h"
#include "RtMidi.h"

#include <memory>

using stk::Stk;

static JSClassID js_stkframes_class_id, js_stk_class_id, js_stkfilter_class_id, js_stkgenerator_class_id, js_stkeffect_class_id,
    js_stkfm_class_id, js_stkinstrmnt_class_id, js_stkfunction_class_id, js_stkwvin_class_id, js_stkwvout_class_id,
    js_midifilein_class_id, js_rtmidiin_class_id, js_rtmidiout_class_id, js_rtaudio_class_id,
    js_stkguitar_class_id, js_stktwang_class_id, js_stkvoicer_class_id, js_stkfileloop_class_id;
static JSValue stkframes_proto, stkframes_ctor, stk_proto, stk_ctor, stkfilter_proto, stkfilter_ctor, stkgenerator_proto,
    stkgenerator_ctor, stkeffect_proto, stkeffect_ctor, stkfm_proto, stkfm_ctor, stkinstrmnt_proto, stkinstrmnt_ctor,
    stkfunction_proto, stkfunction_ctor, twintdrum_proto, tr909bassdrum_proto, tr909percussion_proto, stkwvin_proto,
    rtwvin_proto, inetwvin_proto, stkwvout_proto, rtwvout_proto, inetwvout_proto, midifilein_proto, rtmidiin_proto,
    rtmidiout_proto, rtaudio_proto, rtaudio_ctor,
    stkguitar_proto, stkguitar_ctor, stktwang_proto, stktwang_ctor, stkvoicer_proto, filewvin_proto, fileloop_proto;

typedef std::shared_ptr<stk::Stk> StkPtr;
typedef std::shared_ptr<stk::StkFrames> StkFramesPtr;

/* wasm: StkFrames.buffer is a mirror that is synced only for frames a call touches; elsewhere no-ops.
 *
 * ```c
 * frames_opaque(argv[0]); // marks argv[0]'s data as read or written by this call
 * ```
 */
#ifdef __EMSCRIPTEN__
extern "C" void qjs_mirror_hint(void*), qjs_mirror_touch(void*);
#else
static inline void qjs_mirror_hint(void*) {}
static inline void qjs_mirror_touch(void*) {}
#endif

static inline StkFramesPtr*
frames_touch(StkFramesPtr* f) {
  if(f && !(*f)->empty())
    qjs_mirror_touch(&(**f)[0]);
  return f;
}

static inline StkFramesPtr*
frames_self(JSContext* ctx, JSValueConst this_val) {
  return frames_touch(qjsx::self<StkFramesPtr>(ctx, this_val, js_stkframes_class_id));
}

static inline StkFramesPtr*
frames_opaque(JSValueConst value) {
  return frames_touch(qjsx::opaque<StkFramesPtr>(value, js_stkframes_class_id));
}
typedef std::shared_ptr<stk::Generator> StkGeneratorPtr;
typedef std::shared_ptr<stk::Filter> StkFilterPtr;
typedef std::shared_ptr<stk::Effect> StkEffectPtr;
typedef std::shared_ptr<stk::FM> StkFMPtr;
typedef std::shared_ptr<stk::Instrmnt> StkInstrmntPtr;
typedef std::shared_ptr<stk::Function> StkFunctionPtr;
typedef std::shared_ptr<stk::WvIn> StkWvInPtr;
typedef std::shared_ptr<stk::WvOut> StkWvOutPtr;
typedef std::shared_ptr<stk::Guitar> StkGuitarPtr;
typedef std::shared_ptr<stk::Twang> StkTwangPtr;

/* Stk::oStream_ is a protected static buffer that handleError() fills but
 * does not clear when it throws, so the next error message would start
 * with the text of every earlier one. */
struct StkBuffer : stk::Stk {
  static void
  clear() {
    oStream_.str(std::string());
  }
};

/* stk::StkError and RtMidiError both derive from std::exception; the
 * realtime/streaming I/O constructors below are far more likely to fail in
 * ordinary use(missing device, bad host, no MIDI ports) than the DSP
 * classes bound elsewhere in this file, so their exceptions are translated
 * into JS exceptions instead of being left to propagate as C++ exceptions. */
static JSValue
js_stk_throw(JSContext* ctx, const std::exception& e) {
  const RtMidiError* midi;
  JSValue ret;

  /* a MIDI backend or port failure is no fault of the argument types */
  if(!(midi = dynamic_cast<const RtMidiError*>(&e)))
    ret = JS_ThrowTypeError(ctx, "%s", e.what());
  else if(midi->getType() == RtMidiError::INVALID_PARAMETER)
    ret = JS_ThrowRangeError(ctx, "%s", e.what());
  else
    ret = JS_ThrowInternalError(ctx, "%s", e.what());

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
static JSValue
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
static int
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

/* guarded: wraps a magic method dispatcher so a C++ exception thrown by
 * STK or RtMidi becomes a JS exception instead of terminating the process.
 *
 * ```c
 * JS_CFUNC_MAGIC_DEF("noteOn", 2, guarded<js_stkinstrmnt_method>, METHOD_NOTE_ON)
 * ```
 */
template <JSValue (*F)(JSContext*, JSValueConst, int, JSValueConst*, int)>
static JSValue
guarded(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst* argv, int magic) {
  try {
    return F(ctx, this_val, argc, argv, magic);
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  } catch(const std::exception& e) {
    return js_stk_throw(ctx, e);
  }
}

/* js_stk_channel: reads the optional channel argument of tick().
 *
 *   JSValueConst  v          the argument; undefined keeps channel 0
 *   uint32_t      nchannels  channels available, from StkFrames::channels()
 *   uint32_t*     out        receives the channel
 *
 *   returns  0, or -1 with a RangeError thrown for a channel outside 0..nchannels-1
 */
static int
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

enum {
  PROP_SAMPLERATE = 0,
};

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

enum {
  INSTANCE_ADSR = 0,
  INSTANCE_ASYMP,
  INSTANCE_BLIT_SAW,
  INSTANCE_BLIT_SQUARE,
  INSTANCE_BLIT,
  INSTANCE_ENVELOPE,
  INSTANCE_GRANULATE,
  INSTANCE_MODULATE,
  INSTANCE_NOISE,
  INSTANCE_SINE_WAVE,
  INSTANCE_SING_WAVE,
};

static const qjsx::ctor_def stkgenerator_ctors[] = {
  { "ADSR", 0, INSTANCE_ADSR },
  { "Asymp", 0, INSTANCE_ASYMP },
  { "BlitSaw", 0, INSTANCE_BLIT_SAW },
  { "BlitSquare", 0, INSTANCE_BLIT_SQUARE },
  { "Blit", 0, INSTANCE_BLIT },
  { "Envelope", 0, INSTANCE_ENVELOPE },
  { "Granulate", 0, INSTANCE_GRANULATE },
  { "Modulate", 0, INSTANCE_MODULATE },
  { "Noise", 0, INSTANCE_NOISE },
  { "SineWave", 0, INSTANCE_SINE_WAVE },
  { "SingWave", 0, INSTANCE_SING_WAVE },
};
/* The ctor_def tables are indexed by magic in the constructors (the INSTANCE
 * enums are the magic), so the table order must match the enum order or the
 * toStringTag is wrong: before this, BlitSaw reported "Blit", BlitSquare
 * "BlitSaw" and Blit "BlitSquare". */

static JSValue
js_stkgenerator_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkGeneratorPtr g;
  double arg = 0;

  if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, arg))
    return JS_EXCEPTION;

  try {
    switch(magic) {
      case INSTANCE_ADSR: {
        g = std::make_shared<stk::ADSR>();
        break;
      }
      case INSTANCE_ASYMP: {
        g = std::make_shared<stk::Asymp>();
        break;
      }
      case INSTANCE_BLIT: {
        g = std::make_shared<stk::Blit>(argc > 0 ? arg : 220.0);
        break;
      }
      case INSTANCE_BLIT_SAW: {
        g = std::make_shared<stk::BlitSaw>(argc > 0 ? arg : 220.0);
        break;
      }
      case INSTANCE_BLIT_SQUARE: {
        g = std::make_shared<stk::BlitSquare>(argc > 0 ? arg : 220.0);
        break;
      }
      case INSTANCE_ENVELOPE: {
        g = std::make_shared<stk::Envelope>();
        break;
      }
      case INSTANCE_GRANULATE: {
        if(argc > 1) {
          uint32_t nvoices = 0;
          const char* cstr;
          if(!(cstr = JS_ToCString(ctx, argv[1])))
            return JS_EXCEPTION;
          std::string filename(cstr);
          JS_FreeCString(ctx, cstr);
          BOOL raw = FALSE;
          if(qjsx::args_from(ctx, 0, argc, argv, nvoices))
            return JS_EXCEPTION;
          if(argc > 2)
            raw = JS_ToBool(ctx, argv[2]);
          g = std::make_shared<stk::Granulate>(nvoices, filename, raw);
        } else {
          g = std::make_shared<stk::Granulate>();
        }
        break;
      }
      case INSTANCE_MODULATE: {
        g = std::make_shared<stk::Modulate>();
        break;
      }
      case INSTANCE_NOISE: {
        g = std::make_shared<stk::Noise>(argc > 0 ? arg : 0);
        break;
      }
      case INSTANCE_SINE_WAVE: {
        g = std::make_shared<stk::SineWave>();
        break;
      }
      case INSTANCE_SING_WAVE: {
        const char* cstr;
        if(!(cstr = JS_ToCString(ctx, argv[0])))
          return JS_EXCEPTION;
        std::string filename(cstr);
        JS_FreeCString(ctx, cstr);
        BOOL raw = FALSE;
        if(argc > 1)
          raw = JS_ToBool(ctx, argv[1]);
        g = std::make_shared<stk::SingWave>(filename, raw);

        break;
      }
    }
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkGeneratorPtr>(ctx, new_target, js_stkgenerator_class_id, std::move(g))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkgenerator_ctors, magic));

  return obj;
}

enum {
  METHOD_TICK = 0,
  METHOD_GEN_SET_FREQUENCY,
  METHOD_GEN_SET_HARMONICS,
  METHOD_GEN_RESET,
  METHOD_GEN_SET_RATE,
  METHOD_GEN_ADD_TIME,
  METHOD_GEN_ADD_PHASE,
  METHOD_GEN_ADD_PHASE_OFFSET,
  METHOD_GEN_KEY_ON,
  METHOD_GEN_KEY_OFF,
  METHOD_GEN_SET_TARGET,
  METHOD_GEN_SET_VALUE,
  METHOD_GEN_SET_TIME,
  METHOD_GEN_SET_TAU,
  METHOD_GEN_SET_T60,
  METHOD_GEN_SET_ATTACK_RATE,
  METHOD_GEN_SET_ATTACK_TARGET,
  METHOD_GEN_SET_DECAY_RATE,
  METHOD_GEN_SET_SUSTAIN_LEVEL,
  METHOD_GEN_SET_RELEASE_RATE,
  METHOD_GEN_SET_ATTACK_TIME,
  METHOD_GEN_SET_DECAY_TIME,
  METHOD_GEN_SET_RELEASE_TIME,
  METHOD_GEN_SET_ALL_TIMES,
  METHOD_GEN_GET_STATE,
};

static const char* const stkgenerator_method_names[] = {
  "tick", "setFrequency", "setHarmonics", "reset", "setRate", "addTime", "addPhase", "addPhaseOffset", "keyOn", "keyOff",
  "setTarget", "setValue", "setTime", "setTau", "setT60", "setAttackRate", "setAttackTarget", "setDecayRate",
  "setSustainLevel", "setReleaseRate", "setAttackTime", "setDecayTime", "setReleaseTime", "setAllTimes", "getState",
};

/* number of numeric arguments each generator method requires; keyOn/keyOff take an optional one */
static const int stkgenerator_method_args[] = {
  0, 1, 1, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 4, 0,
};

static JSValue
js_stkgenerator_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkGeneratorPtr* f;
  JSValue ret = JS_UNDEFINED;

  if(!(f = qjsx::self<StkGeneratorPtr>(ctx, this_val, js_stkgenerator_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_TICK: {
      StkFramesPtr* a;
      uint32_t channel = 0;

      if(argc > 0 && (a = frames_opaque(argv[0]))) {
        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*a->get()).channels(), &channel))
          return JS_EXCEPTION;

        (*f)->tick(*a->get(), channel);

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      /* stk::Generator only declares the StkFrames& overload virtually; each
       * subclass adds its own non-virtual single-sample tick() on top, so
       * dispatch by type for the scalar path. */
      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, (*f)->channelsOut(), &channel))
        return JS_EXCEPTION;

      stk::Generator* g = f->get();
      double sample = 0;
      bool matched;

      if(!(matched = qjsx::dispatch<
               stk::Granulate, stk::ADSR, stk::Asymp, stk::BlitSaw, stk::BlitSquare, stk::Blit, stk::Envelope, stk::Modulate,
               stk::Noise, stk::SineWave, stk::SingWave>(g, [&](auto* p) {
             if constexpr(std::is_same_v<decltype(p), stk::Granulate*>)
               sample = p->tick(channel);
             else
               sample = p->tick();
           }))) {
        JS_ThrowTypeError(ctx, "tick requires a generator with a scalar tick()");
        return JS_EXCEPTION;
      }

      ret = JS_NewFloat64(ctx, sample);
      break;
    }
    default: {
      /* setters of the oscillators and envelopes: they exist on some leaf classes only, so each
       * is dispatched by type and any other generator throws a TypeError */
      stk::Generator* g = f->get();
      const int need = stkgenerator_method_args[magic];
      double v[4] = {0, 0, 0, 0};
      bool matched = false, has_opt = false;

      if(argc < need)
        return JS_ThrowTypeError(ctx, "%s requires %d argument%s", stkgenerator_method_names[magic], need, need == 1 ? "" : "s");

      for(int i = 0; i < need; i++)
        if(JS_ToFloat64(ctx, &v[i], argv[i]))
          return JS_EXCEPTION;

      /* keyOn(target) / keyOff(target) of an Envelope */
      if((magic == METHOD_GEN_KEY_ON || magic == METHOD_GEN_KEY_OFF) && argc > 0 && !JS_IsUndefined(argv[0])) {
        has_opt = true;
        if(JS_ToFloat64(ctx, &v[0], argv[0]))
          return JS_EXCEPTION;
      }

      switch(magic) {
        case METHOD_GEN_SET_FREQUENCY:
          matched = qjsx::dispatch<stk::SineWave, stk::Blit, stk::BlitSaw, stk::BlitSquare>(g, [&](auto* p) { p->setFrequency(v[0]); });
          break;
        case METHOD_GEN_SET_HARMONICS:
          matched = qjsx::dispatch<stk::Blit, stk::BlitSaw, stk::BlitSquare>(g, [&](auto* p) { p->setHarmonics(static_cast<unsigned>(v[0])); });
          break;
        case METHOD_GEN_RESET:
          matched = qjsx::dispatch<stk::SineWave, stk::Blit, stk::BlitSaw, stk::BlitSquare>(g, [&](auto* p) { p->reset(); });
          break;
        case METHOD_GEN_SET_RATE:
          matched = qjsx::dispatch<stk::SineWave, stk::Envelope>(g, [&](auto* p) { p->setRate(v[0]); });
          break;
        case METHOD_GEN_ADD_TIME:
          matched = qjsx::dispatch<stk::SineWave>(g, [&](auto* p) { p->addTime(v[0]); });
          break;
        case METHOD_GEN_ADD_PHASE:
          matched = qjsx::dispatch<stk::SineWave>(g, [&](auto* p) { p->addPhase(v[0]); });
          break;
        case METHOD_GEN_ADD_PHASE_OFFSET:
          matched = qjsx::dispatch<stk::SineWave>(g, [&](auto* p) { p->addPhaseOffset(v[0]); });
          break;
        case METHOD_GEN_KEY_ON:
          matched = qjsx::dispatch<stk::Envelope>(g, [&](auto* p) { p->keyOn(has_opt ? v[0] : 1.0); }) ||
                    qjsx::dispatch<stk::ADSR, stk::Asymp>(g, [&](auto* p) { p->keyOn(); });
          break;
        case METHOD_GEN_KEY_OFF:
          matched = qjsx::dispatch<stk::Envelope>(g, [&](auto* p) { p->keyOff(has_opt ? v[0] : 0.0); }) ||
                    qjsx::dispatch<stk::ADSR, stk::Asymp>(g, [&](auto* p) { p->keyOff(); });
          break;
        case METHOD_GEN_SET_TARGET:
          matched = qjsx::dispatch<stk::ADSR, stk::Asymp, stk::Envelope>(g, [&](auto* p) { p->setTarget(v[0]); });
          break;
        case METHOD_GEN_SET_VALUE:
          matched = qjsx::dispatch<stk::ADSR, stk::Asymp, stk::Envelope>(g, [&](auto* p) { p->setValue(v[0]); });
          break;
        case METHOD_GEN_SET_TIME:
          matched = qjsx::dispatch<stk::Asymp, stk::Envelope>(g, [&](auto* p) { p->setTime(v[0]); });
          break;
        case METHOD_GEN_SET_TAU:
          matched = qjsx::dispatch<stk::Asymp>(g, [&](auto* p) { p->setTau(v[0]); });
          break;
        case METHOD_GEN_SET_T60:
          matched = qjsx::dispatch<stk::Asymp>(g, [&](auto* p) { p->setT60(v[0]); });
          break;
        case METHOD_GEN_SET_ATTACK_RATE:
          matched = qjsx::dispatch<stk::ADSR>(g, [&](auto* p) { p->setAttackRate(v[0]); });
          break;
        case METHOD_GEN_SET_ATTACK_TARGET:
          matched = qjsx::dispatch<stk::ADSR>(g, [&](auto* p) { p->setAttackTarget(v[0]); });
          break;
        case METHOD_GEN_SET_DECAY_RATE:
          matched = qjsx::dispatch<stk::ADSR>(g, [&](auto* p) { p->setDecayRate(v[0]); });
          break;
        case METHOD_GEN_SET_SUSTAIN_LEVEL:
          matched = qjsx::dispatch<stk::ADSR>(g, [&](auto* p) { p->setSustainLevel(v[0]); });
          break;
        case METHOD_GEN_SET_RELEASE_RATE:
          matched = qjsx::dispatch<stk::ADSR>(g, [&](auto* p) { p->setReleaseRate(v[0]); });
          break;
        case METHOD_GEN_SET_ATTACK_TIME:
          matched = qjsx::dispatch<stk::ADSR>(g, [&](auto* p) { p->setAttackTime(v[0]); });
          break;
        case METHOD_GEN_SET_DECAY_TIME:
          matched = qjsx::dispatch<stk::ADSR>(g, [&](auto* p) { p->setDecayTime(v[0]); });
          break;
        case METHOD_GEN_SET_RELEASE_TIME:
          matched = qjsx::dispatch<stk::ADSR>(g, [&](auto* p) { p->setReleaseTime(v[0]); });
          break;
        case METHOD_GEN_SET_ALL_TIMES:
          matched = qjsx::dispatch<stk::ADSR>(g, [&](auto* p) { p->setAllTimes(v[0], v[1], v[2], v[3]); });
          break;
        case METHOD_GEN_GET_STATE:
          matched = qjsx::dispatch<stk::ADSR, stk::Asymp, stk::Envelope>(g, [&](auto* p) { ret = JS_NewInt32(ctx, p->getState()); });
          break;
      }

      if(!matched)
        return JS_ThrowTypeError(ctx, "%s is not supported by this generator", stkgenerator_method_names[magic]);
      break;
    }
  }

  return ret;
}

enum {
  PROP_CHANNELS_OUT = 0,
};

static JSValue
js_stkgenerator_get(JSContext* ctx, JSValueConst this_val, int magic) {
  StkGeneratorPtr* g;
  JSValue ret = JS_UNDEFINED;

  if(!(g = qjsx::self<StkGeneratorPtr>(ctx, this_val, js_stkgenerator_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_CHANNELS_OUT: {
      ret = JS_NewUint32(ctx, (*g)->channelsOut());
      break;
    }
  }

  return ret;
}

static JSValue
js_stkgenerator_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  StkGeneratorPtr* g;
  JSValue ret = JS_UNDEFINED;

  if(!(g = qjsx::self<StkGeneratorPtr>(ctx, this_val, js_stkgenerator_class_id)))
    return JS_EXCEPTION;

  switch(magic) {}

  return ret;
}

static JSClassDef js_stkgenerator_class = {
  .class_name = "Generator",
  .finalizer = qjsx::finalize<StkGeneratorPtr, js_stkgenerator_class_id>,
};

static const JSCFunctionListEntry js_stkgenerator_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 1, guarded<js_stkgenerator_method>, METHOD_TICK),
  JS_CFUNC_MAGIC_DEF("setFrequency", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("setHarmonics", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_HARMONICS),
  JS_CFUNC_MAGIC_DEF("reset", 0, guarded<js_stkgenerator_method>, METHOD_GEN_RESET),
  JS_CFUNC_MAGIC_DEF("setRate", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_RATE),
  JS_CFUNC_MAGIC_DEF("addTime", 1, guarded<js_stkgenerator_method>, METHOD_GEN_ADD_TIME),
  JS_CFUNC_MAGIC_DEF("addPhase", 1, guarded<js_stkgenerator_method>, METHOD_GEN_ADD_PHASE),
  JS_CFUNC_MAGIC_DEF("addPhaseOffset", 1, guarded<js_stkgenerator_method>, METHOD_GEN_ADD_PHASE_OFFSET),
  JS_CFUNC_MAGIC_DEF("keyOn", 0, guarded<js_stkgenerator_method>, METHOD_GEN_KEY_ON),
  JS_CFUNC_MAGIC_DEF("keyOff", 0, guarded<js_stkgenerator_method>, METHOD_GEN_KEY_OFF),
  JS_CFUNC_MAGIC_DEF("setTarget", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_TARGET),
  JS_CFUNC_MAGIC_DEF("setValue", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_VALUE),
  JS_CFUNC_MAGIC_DEF("setTime", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_TIME),
  JS_CFUNC_MAGIC_DEF("setTau", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_TAU),
  JS_CFUNC_MAGIC_DEF("setT60", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_T60),
  JS_CFUNC_MAGIC_DEF("setAttackRate", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_ATTACK_RATE),
  JS_CFUNC_MAGIC_DEF("setAttackTarget", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_ATTACK_TARGET),
  JS_CFUNC_MAGIC_DEF("setDecayRate", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_DECAY_RATE),
  JS_CFUNC_MAGIC_DEF("setSustainLevel", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_SUSTAIN_LEVEL),
  JS_CFUNC_MAGIC_DEF("setReleaseRate", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_RELEASE_RATE),
  JS_CFUNC_MAGIC_DEF("setAttackTime", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_ATTACK_TIME),
  JS_CFUNC_MAGIC_DEF("setDecayTime", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_DECAY_TIME),
  JS_CFUNC_MAGIC_DEF("setReleaseTime", 1, guarded<js_stkgenerator_method>, METHOD_GEN_SET_RELEASE_TIME),
  JS_CFUNC_MAGIC_DEF("setAllTimes", 4, guarded<js_stkgenerator_method>, METHOD_GEN_SET_ALL_TIMES),
  JS_CFUNC_MAGIC_DEF("getState", 0, guarded<js_stkgenerator_method>, METHOD_GEN_GET_STATE),
  JS_CGETSET_MAGIC_DEF("channelsOut", js_stkgenerator_get, js_stkgenerator_set, PROP_SAMPLERATE),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Generator", JS_PROP_CONFIGURABLE),
};

enum {
  INSTANCE_BIQUAD = 0,
  INSTANCE_DELAY,
  INSTANCE_DELAY_A,
  INSTANCE_DELAY_L,
  INSTANCE_FIR,
  INSTANCE_FORM_SWEP,
  INSTANCE_IIR,
  INSTANCE_ONE_POLE,
  INSTANCE_ONE_ZERO,
  INSTANCE_POLE_ZERO,
  INSTANCE_TAP_DELAY,
  INSTANCE_TWO_POLE,
  INSTANCE_TWO_ZERO,
};

static const qjsx::ctor_def stkfilter_ctors[] = {
  { "BiQuad", 0, INSTANCE_BIQUAD },
  { "DelayA", 0, INSTANCE_DELAY_A },
  { "DelayL", 0, INSTANCE_DELAY_L },
  { "Delay", 0, INSTANCE_DELAY },
  { "Fir", 1, INSTANCE_FIR },
  { "FormSwep", 0, INSTANCE_FORM_SWEP },
  { "Iir", 0, INSTANCE_IIR },
  { "OnePole", 0, INSTANCE_ONE_POLE },
  { "OneZero", 0, INSTANCE_ONE_ZERO },
  { "PoleZero", 0, INSTANCE_POLE_ZERO },
  { "TapDelay", 0, INSTANCE_TAP_DELAY },
  { "TwoPole", 0, INSTANCE_TWO_POLE },
  { "TwoZero", 0, INSTANCE_TWO_ZERO },
};

static JSValue
js_stkfilter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkFilterPtr f;

  try {
    switch(magic) {
      case INSTANCE_DELAY:
      case INSTANCE_DELAY_A:
      case INSTANCE_DELAY_L: {
        double delay = 0, maxDelay = 4095;
        if(qjsx::args_from(ctx, 0, argc, argv, delay))
          return JS_EXCEPTION;
        if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, maxDelay))
          return JS_EXCEPTION;

        if(delay < 0 || maxDelay < 0)
          return JS_ThrowRangeError(ctx, "delay and maximum delay must not be negative");

        switch(magic) {
          case INSTANCE_DELAY: {
            f = std::make_shared<stk::Delay>(static_cast<unsigned long>(delay), static_cast<unsigned long>(maxDelay));
            break;
          }
          case INSTANCE_DELAY_A: {
            f = std::make_shared<stk::DelayA>(delay, maxDelay);
            break;
          }
          case INSTANCE_DELAY_L: {
            f = std::make_shared<stk::DelayL>(delay, maxDelay);
            break;
          }
        }

        break;
      }

      case INSTANCE_FIR: {
        if(argc > 0) {
          std::vector<double> coeff;
          if(qjsx::read_array(ctx, argv[0], coeff))
            return JS_EXCEPTION;
          f = std::make_shared<stk::Fir>(coeff);
        } else {
          f = std::make_shared<stk::Fir>();
        }

        break;
      }
      case INSTANCE_IIR: {
        std::vector<double> acoeff, bcoeff;

        if(argc > 0) {
          if(qjsx::read_array(ctx, argv[0], bcoeff) || (argc > 1 && qjsx::read_array(ctx, argv[1], acoeff)))
            return JS_EXCEPTION;

          f = std::make_shared<stk::Iir>(bcoeff, acoeff);
        } else {
          f = std::make_shared<stk::Iir>();
        }

        break;
      }
      case INSTANCE_TAP_DELAY: {
        std::vector<unsigned long> taps;

        if(argc > 0) {
          uint32_t maxDelay = 4095;
          std::vector<uint32_t> tapValues;

          if(qjsx::read_array(ctx, argv[0], tapValues))
            return JS_EXCEPTION;
          taps.assign(tapValues.begin(), tapValues.end());
          if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, maxDelay))
            return JS_EXCEPTION;

          f = std::make_shared<stk::TapDelay>(taps, maxDelay);
        } else {
          f = std::make_shared<stk::TapDelay>();
        }

        break;
      }

      default: {
        double arg = 0;
        if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, arg))
          return JS_EXCEPTION;

        switch(magic) {
          case INSTANCE_BIQUAD: {
            f = std::make_shared<stk::BiQuad>();
            break;
          }
          case INSTANCE_FORM_SWEP: {
            f = std::make_shared<stk::FormSwep>();
            break;
          }
          case INSTANCE_ONE_POLE: {
            f = std::make_shared<stk::OnePole>(arg);
            break;
          }
          case INSTANCE_ONE_ZERO: {
            f = std::make_shared<stk::OneZero>(arg);
            break;
          }
          case INSTANCE_POLE_ZERO: {
            f = std::make_shared<stk::PoleZero>();
            break;
          }
          case INSTANCE_TWO_POLE: {
            f = std::make_shared<stk::TwoPole>();
            break;
          }
          case INSTANCE_TWO_ZERO: {
            f = std::make_shared<stk::TwoZero>();
            break;
          }
        }

        break;
      }
    }
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkFilterPtr>(ctx, new_target, js_stkfilter_class_id, std::move(f))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkfilter_ctors, magic));

  return obj;
}

enum {
  METHOD_FILTER_TICK = 0,
  METHOD_FILTER_SET_GAIN,
  METHOD_FILTER_GET_GAIN,
  METHOD_FILTER_CLEAR,
  METHOD_FILTER_SET_COEFFICIENTS,
  METHOD_FILTER_SET_POLE,
  METHOD_FILTER_SET_ZERO,
  METHOD_FILTER_SET_ALLPASS,
  METHOD_FILTER_SET_BLOCK_ZERO,
  METHOD_FILTER_SET_RESONANCE,
  METHOD_FILTER_SET_NOTCH,
  METHOD_FILTER_SET_LOWPASS,
  METHOD_FILTER_SET_HIGHPASS,
  METHOD_FILTER_SET_BANDPASS,
  METHOD_FILTER_SET_BANDREJECT,
  METHOD_FILTER_SET_BIQUAD_ALLPASS,
  METHOD_FILTER_SET_EQUAL_GAIN_ZEROES,
  METHOD_FILTER_SET_DELAY,
  METHOD_FILTER_GET_DELAY,
  METHOD_FILTER_SET_MAX_DELAY,
  METHOD_FILTER_GET_MAX_DELAY,
  METHOD_FILTER_TAP_IN,
  METHOD_FILTER_TAP_OUT,
  METHOD_FILTER_ADD_TO,
  METHOD_FILTER_NEXT_OUT,
  METHOD_FILTER_ENERGY,
  METHOD_FILTER_SET_TAP_DELAYS,
  METHOD_FILTER_GET_TAP_DELAYS,
};

static const char* const stkfilter_method_names[] = {
  "tick", "setGain", "getGain", "clear", "setCoefficients", "setPole", "setZero", "setAllpass", "setBlockZero",
  "setResonance", "setNotch", "setLowPass", "setHighPass", "setBandPass", "setBandReject", "setAllPass",
  "setEqualGainZeroes", "setDelay", "getDelay", "setMaximumDelay", "getMaximumDelay", "tapIn", "tapOut", "addTo",
  "nextOut", "energy", "setTapDelays", "getTapDelays",
};

/* number of numeric arguments each setter takes before its optional ones; -1 for setCoefficients,
 * whose count depends on the filter */
static const int stkfilter_method_args[] = {
  1, 1, 0, 0, -1, 1, 1, 1, 0, 2, 2, 1, 1, 2, 2, 2, 0, 1, 0, 1, 0, 2, 1, 2, 0, 0, 0, 0,
};

static JSValue
js_stkfilter_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkFilterPtr* f;
  JSValue ret = JS_UNDEFINED;

  if(!(f = qjsx::self<StkFilterPtr>(ctx, this_val, js_stkfilter_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_FILTER_TICK: {
      StkFramesPtr* a;

      if((a = frames_opaque(argv[0]))) {
        uint32_t channel = 0;
        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*a->get()).channels(), &channel))
          return JS_EXCEPTION;

        (*f)->tick(*a->get(), channel);

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      double input = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, input))
        return JS_EXCEPTION;

      /* Filter subclasses only expose a polymorphic StkFrames& tick(); route a
       * single sample through a one-frame buffer so any filter type works here. */
      stk::StkFrames frame(1, 1);
      frame[0] = input;
      (*f)->tick(frame, 0);

      ret = JS_NewFloat64(ctx, frame[0]);
      break;
    }
    case METHOD_FILTER_GET_GAIN: {
      ret = JS_NewFloat64(ctx, (*f)->getGain());
      break;
    }
    case METHOD_FILTER_CLEAR: {
      (*f)->clear();
      break;
    }
    case METHOD_FILTER_SET_TAP_DELAYS: {
      std::vector<uint32_t> taps;

      if(argc < 1 || qjsx::read_array(ctx, argv[0], taps))
        return argc < 1 ? JS_ThrowTypeError(ctx, "setTapDelays requires an array") : JS_EXCEPTION;

      if(!qjsx::dispatch<stk::TapDelay>(f->get(), [&](auto* p) { p->setTapDelays(std::vector<unsigned long>(taps.begin(), taps.end())); }))
        return JS_ThrowTypeError(ctx, "setTapDelays is not supported by this filter");
      break;
    }
    case METHOD_FILTER_GET_TAP_DELAYS: {
      std::vector<unsigned long> taps;

      if(!qjsx::dispatch<stk::TapDelay>(f->get(), [&](auto* p) { taps = p->getTapDelays(); }))
        return JS_ThrowTypeError(ctx, "getTapDelays is not supported by this filter");

      ret = JS_NewArray(ctx);
      for(size_t i = 0; i < taps.size(); i++)
        JS_SetPropertyUint32(ctx, ret, i, JS_NewFloat64(ctx, static_cast<double>(taps[i])));
      break;
    }
    default: {
      /* the other setters exist on some filter types only: each is dispatched by type and any
       * other filter throws a TypeError; trailing arguments are the optional ones of the C++ call */
      stk::Filter* flt = f->get();
      const char* name = stkfilter_method_names[magic];
      double v[5] = {0, 0, 0, 0, 0};
      int need = stkfilter_method_args[magic];
      bool matched = false, flag = false;

      if(magic == METHOD_FILTER_SET_COEFFICIENTS) {
        if(!(need = dynamic_cast<stk::BiQuad*>(flt) ? 5
                    : dynamic_cast<stk::TwoPole*>(flt) || dynamic_cast<stk::TwoZero*>(flt) || dynamic_cast<stk::PoleZero*>(flt) ? 3
                    : dynamic_cast<stk::OnePole*>(flt) || dynamic_cast<stk::OneZero*>(flt) ? 2
                                                                                           : 0))
          return JS_ThrowTypeError(ctx, "%s is not supported by this filter", name);
      }

      if(argc < need)
        return JS_ThrowTypeError(ctx, "%s requires %d arguments", name, need);

      for(int i = 0; i < need; i++)
        if(JS_ToFloat64(ctx, &v[i], argv[i]))
          return JS_EXCEPTION;

      /* optional last argument: radius normalisation, clearState, or a default pole/Q */
      double opt = 0;
      bool has_opt;
      if((has_opt = argc > need && !JS_IsUndefined(argv[need]))) {
        flag = JS_ToBool(ctx, argv[need]) > 0;
        if(magic == METHOD_FILTER_SET_BLOCK_ZERO || magic == METHOD_FILTER_SET_LOWPASS || magic == METHOD_FILTER_SET_HIGHPASS) {
          if(JS_ToFloat64(ctx, &opt, argv[need]))
            return JS_EXCEPTION;
        }
      }

      switch(magic) {
        case METHOD_FILTER_SET_GAIN:
          (*f)->setGain(v[0]);
          matched = true;
          break;
        case METHOD_FILTER_SET_COEFFICIENTS:
          if(need == 5)
            matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], v[2], v[3], v[4], flag); });
          else if(need == 3)
            matched = qjsx::dispatch<stk::TwoPole>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], v[2], flag); }) ||
                      qjsx::dispatch<stk::TwoZero>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], v[2], flag); }) ||
                      qjsx::dispatch<stk::PoleZero>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], v[2], flag); });
          else
            matched = qjsx::dispatch<stk::OnePole>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], flag); }) ||
                      qjsx::dispatch<stk::OneZero>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], flag); });
          break;
        case METHOD_FILTER_SET_POLE:
          matched = qjsx::dispatch<stk::OnePole>(flt, [&](auto* p) { p->setPole(v[0]); });
          break;
        case METHOD_FILTER_SET_ZERO:
          matched = qjsx::dispatch<stk::OneZero>(flt, [&](auto* p) { p->setZero(v[0]); });
          break;
        case METHOD_FILTER_SET_ALLPASS:
          matched = qjsx::dispatch<stk::PoleZero>(flt, [&](auto* p) { p->setAllpass(v[0]); });
          break;
        case METHOD_FILTER_SET_BLOCK_ZERO:
          matched = qjsx::dispatch<stk::PoleZero>(flt, [&](auto* p) { p->setBlockZero(has_opt ? opt : 0.99); });
          break;
        case METHOD_FILTER_SET_RESONANCE:
          matched = qjsx::dispatch<stk::TwoPole, stk::BiQuad>(flt, [&](auto* p) { p->setResonance(v[0], v[1], flag); });
          break;
        case METHOD_FILTER_SET_NOTCH:
          matched = qjsx::dispatch<stk::TwoZero, stk::BiQuad>(flt, [&](auto* p) { p->setNotch(v[0], v[1]); });
          break;
        case METHOD_FILTER_SET_LOWPASS:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { has_opt ? p->setLowPass(v[0], opt) : p->setLowPass(v[0]); });
          break;
        case METHOD_FILTER_SET_HIGHPASS:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { has_opt ? p->setHighPass(v[0], opt) : p->setHighPass(v[0]); });
          break;
        case METHOD_FILTER_SET_BANDPASS:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { p->setBandPass(v[0], v[1]); });
          break;
        case METHOD_FILTER_SET_BANDREJECT:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { p->setBandReject(v[0], v[1]); });
          break;
        case METHOD_FILTER_SET_BIQUAD_ALLPASS:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { p->setAllPass(v[0], v[1]); });
          break;
        case METHOD_FILTER_SET_EQUAL_GAIN_ZEROES:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { p->setEqualGainZeroes(); });
          break;
        case METHOD_FILTER_SET_DELAY:
          if(v[0] < 0)
            return JS_ThrowRangeError(ctx, "delay must not be negative");
          matched = qjsx::dispatch<stk::Delay>(flt, [&](auto* p) { p->setDelay(static_cast<unsigned long>(v[0])); }) ||
                    qjsx::dispatch<stk::DelayA, stk::DelayL>(flt, [&](auto* p) { p->setDelay(v[0]); });
          break;
        case METHOD_FILTER_GET_DELAY:
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, static_cast<double>(p->getDelay())); });
          break;
        case METHOD_FILTER_SET_MAX_DELAY:
          if(v[0] < 0)
            return JS_ThrowRangeError(ctx, "maximum delay must not be negative");
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL, stk::TapDelay>(flt, [&](auto* p) { p->setMaximumDelay(static_cast<unsigned long>(v[0])); });
          break;
        case METHOD_FILTER_GET_MAX_DELAY:
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, static_cast<double>(p->getMaximumDelay())); });
          break;
        case METHOD_FILTER_TAP_IN:
          if(v[1] < 0)
            return JS_ThrowRangeError(ctx, "tap delay must not be negative");
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL>(flt, [&](auto* p) { p->tapIn(v[0], static_cast<unsigned long>(v[1])); });
          break;
        case METHOD_FILTER_TAP_OUT:
          if(v[0] < 0)
            return JS_ThrowRangeError(ctx, "tap delay must not be negative");
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, p->tapOut(static_cast<unsigned long>(v[0]))); });
          break;
        case METHOD_FILTER_ADD_TO:
          if(v[1] < 0)
            return JS_ThrowRangeError(ctx, "tap delay must not be negative");
          matched = qjsx::dispatch<stk::Delay>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, p->addTo(v[0], static_cast<unsigned long>(v[1]))); });
          break;
        case METHOD_FILTER_NEXT_OUT:
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, p->nextOut()); });
          break;
        case METHOD_FILTER_ENERGY:
          matched = qjsx::dispatch<stk::Delay>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, p->energy()); });
          break;
      }

      if(!matched)
        return JS_ThrowTypeError(ctx, "%s is not supported by this filter", name);
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkfilter_class = {
  .class_name = "Filter",
  .finalizer = qjsx::finalize<StkFilterPtr, js_stkfilter_class_id>,
};

static const JSCFunctionListEntry js_stkfilter_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 1, guarded<js_stkfilter_method>, METHOD_FILTER_TICK),
  JS_CFUNC_MAGIC_DEF("setGain", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_GAIN),
  JS_CFUNC_MAGIC_DEF("getGain", 0, guarded<js_stkfilter_method>, METHOD_FILTER_GET_GAIN),
  JS_CFUNC_MAGIC_DEF("clear", 0, guarded<js_stkfilter_method>, METHOD_FILTER_CLEAR),
  JS_CFUNC_MAGIC_DEF("setCoefficients", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_COEFFICIENTS),
  JS_CFUNC_MAGIC_DEF("setPole", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_POLE),
  JS_CFUNC_MAGIC_DEF("setZero", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_ZERO),
  JS_CFUNC_MAGIC_DEF("setAllpass", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_ALLPASS),
  JS_CFUNC_MAGIC_DEF("setBlockZero", 0, guarded<js_stkfilter_method>, METHOD_FILTER_SET_BLOCK_ZERO),
  JS_CFUNC_MAGIC_DEF("setResonance", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_RESONANCE),
  JS_CFUNC_MAGIC_DEF("setNotch", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_NOTCH),
  JS_CFUNC_MAGIC_DEF("setLowPass", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_LOWPASS),
  JS_CFUNC_MAGIC_DEF("setHighPass", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_HIGHPASS),
  JS_CFUNC_MAGIC_DEF("setBandPass", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_BANDPASS),
  JS_CFUNC_MAGIC_DEF("setBandReject", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_BANDREJECT),
  JS_CFUNC_MAGIC_DEF("setAllPass", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_BIQUAD_ALLPASS),
  JS_CFUNC_MAGIC_DEF("setEqualGainZeroes", 0, guarded<js_stkfilter_method>, METHOD_FILTER_SET_EQUAL_GAIN_ZEROES),
  JS_CFUNC_MAGIC_DEF("setDelay", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_DELAY),
  JS_CFUNC_MAGIC_DEF("getDelay", 0, guarded<js_stkfilter_method>, METHOD_FILTER_GET_DELAY),
  JS_CFUNC_MAGIC_DEF("setMaximumDelay", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_MAX_DELAY),
  JS_CFUNC_MAGIC_DEF("getMaximumDelay", 0, guarded<js_stkfilter_method>, METHOD_FILTER_GET_MAX_DELAY),
  JS_CFUNC_MAGIC_DEF("tapIn", 2, guarded<js_stkfilter_method>, METHOD_FILTER_TAP_IN),
  JS_CFUNC_MAGIC_DEF("tapOut", 1, guarded<js_stkfilter_method>, METHOD_FILTER_TAP_OUT),
  JS_CFUNC_MAGIC_DEF("addTo", 2, guarded<js_stkfilter_method>, METHOD_FILTER_ADD_TO),
  JS_CFUNC_MAGIC_DEF("nextOut", 0, guarded<js_stkfilter_method>, METHOD_FILTER_NEXT_OUT),
  JS_CFUNC_MAGIC_DEF("energy", 0, guarded<js_stkfilter_method>, METHOD_FILTER_ENERGY),
  JS_CFUNC_MAGIC_DEF("setTapDelays", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_TAP_DELAYS),
  JS_CFUNC_MAGIC_DEF("getTapDelays", 0, guarded<js_stkfilter_method>, METHOD_FILTER_GET_TAP_DELAYS),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Filter", JS_PROP_CONFIGURABLE),
};

enum {
  INSTANCE_CHORUS = 0,
  INSTANCE_ECHO,
  INSTANCE_FREEVERB,
  INSTANCE_JCREV,
  INSTANCE_LENTPITSHIFT,
  INSTANCE_NREV,
  INSTANCE_PITSHIFT,
  INSTANCE_PRCREV,
};

static const qjsx::ctor_def stkeffect_ctors[] = {
  { "Chorus", 0, INSTANCE_CHORUS },
  { "Echo", 0, INSTANCE_ECHO },
  { "FreeVerb", 0, INSTANCE_FREEVERB },
  { "JCRev", 0, INSTANCE_JCREV },
  { "LentPitShift", 0, INSTANCE_LENTPITSHIFT },
  { "NRev", 0, INSTANCE_NREV },
  { "PitShift", 0, INSTANCE_PITSHIFT },
  { "PRCRev", 0, INSTANCE_PRCREV },
};

static JSValue
js_stkeffect_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkEffectPtr e;
  double arg = 0;
  int32_t tmax = stk::RT_BUFFER_SIZE;

  if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, arg))
    return JS_EXCEPTION;
  if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, tmax))
    return JS_EXCEPTION;

  try {
    switch(magic) {
      case INSTANCE_CHORUS: {
        if(argc > 0 && arg <= 0)
          return JS_ThrowRangeError(ctx, "Chorus delay cannot be zero");
        e = std::make_shared<stk::Chorus>(argc > 0 ? arg : 6000);
        break;
      }
      case INSTANCE_ECHO: {
        if(argc > 0 && arg <= 0)
          return JS_ThrowRangeError(ctx, "Echo delay cannot be zero");
        e = std::make_shared<stk::Echo>(argc > 0 ? arg : stk::Stk::sampleRate());
        break;
      }
      case INSTANCE_FREEVERB: {
        e = std::make_shared<stk::FreeVerb>();
        break;
      }
      case INSTANCE_JCREV: {
        e = std::make_shared<stk::JCRev>(argc > 0 ? arg : 1.0);
        break;
      }
      case INSTANCE_LENTPITSHIFT: {
        e = std::make_shared<stk::LentPitShift>(argc > 0 ? arg : 1.0, tmax);
        break;
      }
      case INSTANCE_NREV: {
        e = std::make_shared<stk::NRev>(argc > 0 ? arg : 1.0);
        break;
      }
      case INSTANCE_PITSHIFT: {
        e = std::make_shared<stk::PitShift>();
        break;
      }
      case INSTANCE_PRCREV: {
        e = std::make_shared<stk::PRCRev>(argc > 0 ? arg : 1.0);
        break;
      }
    }
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkEffectPtr>(ctx, new_target, js_stkeffect_class_id, std::move(e))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkeffect_ctors, magic));

  return obj;
}

enum {
  METHOD_EFFECT_TICK = 0,
  METHOD_EFFECT_SET_MIX,
  METHOD_EFFECT_CLEAR,
  METHOD_EFFECT_SET_DELAY,
  METHOD_EFFECT_SET_MAX_DELAY,
};

static JSValue
js_stkeffect_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkEffectPtr* e;
  JSValue ret = JS_UNDEFINED;

  if(!(e = qjsx::self<StkEffectPtr>(ctx, this_val, js_stkeffect_class_id)))
    return JS_EXCEPTION;

  stk::Effect* eff = e->get();

  switch(magic) {
    case METHOD_EFFECT_TICK: {
      StkFramesPtr* a;

      if((a = frames_opaque(argv[0]))) {
        uint32_t channel = 0;
        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*a->get()).channels(), &channel))
          return JS_EXCEPTION;

        /* Effect subclasses don't share a common virtual tick() either, so
         * dispatch by type same as the scalar path below. */
        qjsx::dispatch<stk::FreeVerb, stk::JCRev, stk::PRCRev, stk::NRev, stk::Chorus, stk::Echo, stk::PitShift, stk::LentPitShift>(eff,
          [&](auto* p) { p->tick(*a->get(), channel); });

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      double in1 = 0, in2 = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, in1))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, in2))
        return JS_EXCEPTION;

      /* Effect subclasses don't share a common tick() signature(some are
       * mono, some stereo, FreeVerb takes two inputs), so dispatch by type
       * and then read back through the(shared) lastFrame() accessor. */
      qjsx::dispatch<stk::FreeVerb, stk::JCRev, stk::PRCRev, stk::NRev, stk::Chorus, stk::Echo, stk::PitShift, stk::LentPitShift>(eff,
        [&](auto* p) {
          if constexpr(std::is_same_v<decltype(p), stk::FreeVerb*>)
            p->tick(in1, in2);
          else
            p->tick(in1);
        });

      const stk::StkFrames& last = eff->lastFrame();
      unsigned int nch;

      if((nch = eff->channelsOut()) > 1) {
        JSValue arr = JS_NewArray(ctx);
        for(unsigned int c = 0; c < nch; c++)
          JS_SetPropertyUint32(ctx, arr, c, JS_NewFloat64(ctx, last[c]));
        ret = arr;
      } else {
        ret = JS_NewFloat64(ctx, last[0]);
      }

      break;
    }
    case METHOD_EFFECT_SET_MIX: {
      double mix = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, mix))
        return JS_EXCEPTION;
      eff->setEffectMix(mix);
      break;
    }
    case METHOD_EFFECT_CLEAR: {
      eff->clear();
      break;
    }
    case METHOD_EFFECT_SET_DELAY:
    case METHOD_EFFECT_SET_MAX_DELAY: {
      double n = 0;
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "%s requires an argument", magic == METHOD_EFFECT_SET_DELAY ? "setDelay" : "setMaximumDelay");
      if(qjsx::args(ctx, argc, argv, n))
        return JS_EXCEPTION;
      if(n < 0)
        return JS_ThrowRangeError(ctx, "delay must not be negative");

      if(!qjsx::dispatch<stk::Echo>(eff, [&](auto* p) {
           if(magic == METHOD_EFFECT_SET_DELAY)
             p->setDelay(static_cast<unsigned long>(n));
           else
             p->setMaximumDelay(static_cast<unsigned long>(n));
         }))
        return JS_ThrowTypeError(ctx, "%s is not supported by this effect", magic == METHOD_EFFECT_SET_DELAY ? "setDelay" : "setMaximumDelay");
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkeffect_class = {
  .class_name = "Effect",
  .finalizer = qjsx::finalize<StkEffectPtr, js_stkeffect_class_id>,
};

static const JSCFunctionListEntry js_stkeffect_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 1, guarded<js_stkeffect_method>, METHOD_EFFECT_TICK),
  JS_CFUNC_MAGIC_DEF("setEffectMix", 1, guarded<js_stkeffect_method>, METHOD_EFFECT_SET_MIX),
  JS_CFUNC_MAGIC_DEF("clear", 0, guarded<js_stkeffect_method>, METHOD_EFFECT_CLEAR),
  JS_CFUNC_MAGIC_DEF("setDelay", 1, guarded<js_stkeffect_method>, METHOD_EFFECT_SET_DELAY),
  JS_CFUNC_MAGIC_DEF("setMaximumDelay", 1, guarded<js_stkeffect_method>, METHOD_EFFECT_SET_MAX_DELAY),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Effect", JS_PROP_CONFIGURABLE),
};

enum {
  INSTANCE_BEETHREE = 0,
  INSTANCE_FMVOICES,
  INSTANCE_HEVYMETL,
  INSTANCE_PERCFLUT,
  INSTANCE_RHODEY,
  INSTANCE_TUBEBELL,
  INSTANCE_WURLEY,
};

static const qjsx::ctor_def stkfm_ctors[] = {
  { "BeeThree", 0, INSTANCE_BEETHREE },
  { "FMVoices", 0, INSTANCE_FMVOICES },
  { "HevyMetl", 0, INSTANCE_HEVYMETL },
  { "PercFlut", 0, INSTANCE_PERCFLUT },
  { "Rhodey", 0, INSTANCE_RHODEY },
  { "TubeBell", 0, INSTANCE_TUBEBELL },
  { "Wurley", 0, INSTANCE_WURLEY },
};

/* FM instrument whose protected ADSRs and feedback gain are reachable.
 *
 *   setAdsr(i, a, d, s, r)  ADSR of operator i, times in seconds, s a level
 *   setFeedback(g)          gain of the twozero_ feedback filter
 */
struct FmTunable {
  virtual ~FmTunable() {}
  virtual void setAdsr(unsigned i, stk::StkFloat a, stk::StkFloat d, stk::StkFloat s, stk::StkFloat r) = 0;
  virtual void setFeedback(stk::StkFloat g) = 0;
};

template<class T> struct FmX : public T, public FmTunable {
  void
  setAdsr(unsigned i, stk::StkFloat a, stk::StkFloat d, stk::StkFloat s, stk::StkFloat r) {
    this->adsr_[i]->setAllTimes(a, d, s, r);
  }

  void
  setFeedback(stk::StkFloat g) {
    this->twozero_.setGain(g);
  }
};

static JSValue
js_stkfm_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkFMPtr fm;

  try {
    switch(magic) {
      case INSTANCE_BEETHREE: {
        fm = std::make_shared<FmX<stk::BeeThree>>();
        break;
      }
      case INSTANCE_FMVOICES: {
        fm = std::make_shared<FmX<stk::FMVoices>>();
        break;
      }
      case INSTANCE_HEVYMETL: {
        fm = std::make_shared<FmX<stk::HevyMetl>>();
        break;
      }
      case INSTANCE_PERCFLUT: {
        fm = std::make_shared<FmX<stk::PercFlut>>();
        break;
      }
      case INSTANCE_RHODEY: {
        fm = std::make_shared<FmX<stk::Rhodey>>();
        break;
      }
      case INSTANCE_TUBEBELL: {
        fm = std::make_shared<FmX<stk::TubeBell>>();
        break;
      }
      case INSTANCE_WURLEY: {
        fm = std::make_shared<FmX<stk::Wurley>>();
        break;
      }
    }
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkFMPtr>(ctx, new_target, js_stkfm_class_id, std::move(fm))))
    return obj;
  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkfm_ctors, magic));

  return obj;
}

enum {
  METHOD_FM_TICK = 0,
  METHOD_FM_NOTE_ON,
  METHOD_FM_NOTE_OFF,
  METHOD_FM_CONTROL_CHANGE,
  METHOD_FM_SET_FREQUENCY,
  METHOD_FM_KEY_ON,
  METHOD_FM_KEY_OFF,
  METHOD_FM_SET_RATIO,
  METHOD_FM_SET_GAIN,
  METHOD_FM_SET_MODULATION_SPEED,
  METHOD_FM_SET_MODULATION_DEPTH,
  METHOD_FM_SET_CONTROL1,
  METHOD_FM_SET_CONTROL2,
  METHOD_FM_CLEAR,
  METHOD_FM_SET_ADSR,
  METHOD_FM_SET_FEEDBACK,
};

/* stk::FM extends stk::Instrmnt(FM.h), so tick/noteOn/noteOff/
 * controlChange are the same inherited Instrmnt API js_stkinstrmnt_method
 * dispatches - mirrored here rather than shared since the opaque payload
 * type(StkFMPtr vs StkInstrmntPtr) differs. */
static JSValue
js_stkfm_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkFMPtr* fm;
  JSValue ret = JS_UNDEFINED;

  if(!(fm = qjsx::self<StkFMPtr>(ctx, this_val, js_stkfm_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_FM_TICK: {
      StkFramesPtr* a;
      uint32_t channel = 0;

      if(argc > 0 && (a = frames_opaque(argv[0]))) {
        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*a->get()).channels(), &channel))
          return JS_EXCEPTION;

        (*fm)->tick(*a->get(), channel);

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, (*fm)->channelsOut(), &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*fm)->tick(channel));
      break;
    }
    case METHOD_FM_NOTE_ON: {
      double frequency = 0, amplitude = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, frequency))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, amplitude))
        return JS_EXCEPTION;

      (*fm)->noteOn(frequency, amplitude);
      break;
    }
    case METHOD_FM_NOTE_OFF: {
      double amplitude = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, amplitude))
        return JS_EXCEPTION;

      (*fm)->noteOff(amplitude);
      break;
    }
    case METHOD_FM_CONTROL_CHANGE: {
      int32_t number = 0;
      double value = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, number))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, value))
        return JS_EXCEPTION;

      (*fm)->controlChange(number, value);
      break;
    }
    case METHOD_FM_KEY_ON:
      (*fm)->keyOn();
      break;
    case METHOD_FM_KEY_OFF:
      (*fm)->keyOff();
      break;
    case METHOD_FM_CLEAR:
      (*fm)->clear();
      break;
    case METHOD_FM_SET_ADSR:
    case METHOD_FM_SET_FEEDBACK: {
      FmTunable* bt;
      uint32_t index = 0;
      double a = 0, d = 0, sl = 0, r = 0;

      if(!(bt = dynamic_cast<FmTunable*>(fm->get())))
        return JS_ThrowTypeError(ctx, "%s is not available on this instrument", magic == METHOD_FM_SET_ADSR ? "setAdsr" : "setFeedback");

      if(magic == METHOD_FM_SET_FEEDBACK) {
        if(argc < 1)
          return JS_ThrowTypeError(ctx, "setFeedback requires a gain");
        if(qjsx::args(ctx, argc, argv, a))
          return JS_EXCEPTION;
        bt->setFeedback(a);
        break;
      }

      if(argc < 5)
        return JS_ThrowTypeError(ctx, "setAdsr requires an operator index, attack, decay, sustain and release");
      if(qjsx::args(ctx, argc, argv, index, a, d, sl, r))
        return JS_EXCEPTION;
      if(index > 3)
        return JS_ThrowRangeError(ctx, "operator index must be 0 to 3");

      bt->setAdsr(index, a, d, sl, r);
      break;
    }
    case METHOD_FM_SET_RATIO:
    case METHOD_FM_SET_GAIN: {
      /* setRatio(waveIndex, ratio), setGain(waveIndex, gain): waveIndex 0 to 3 */
      uint32_t index = 0;
      double value = 0;
      if(argc < 2)
        return JS_ThrowTypeError(ctx, "%s requires an operator index and a value", magic == METHOD_FM_SET_RATIO ? "setRatio" : "setGain");
      if(qjsx::args(ctx, argc, argv, index, value))
        return JS_EXCEPTION;
      if(index > 3)
        return JS_ThrowRangeError(ctx, "operator index must be 0 to 3");

      if(magic == METHOD_FM_SET_RATIO)
        (*fm)->setRatio(index, value);
      else
        (*fm)->setGain(index, value);
      break;
    }
    default: {
      double v = 0;
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "argument required");
      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      switch(magic) {
        case METHOD_FM_SET_FREQUENCY: (*fm)->setFrequency(v); break;
        case METHOD_FM_SET_MODULATION_SPEED: (*fm)->setModulationSpeed(v); break;
        case METHOD_FM_SET_MODULATION_DEPTH: (*fm)->setModulationDepth(v); break;
        case METHOD_FM_SET_CONTROL1: (*fm)->setControl1(v); break;
        case METHOD_FM_SET_CONTROL2: (*fm)->setControl2(v); break;
      }
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkfm_class = {
  .class_name = "StkFM",
  .finalizer = qjsx::finalize<StkFMPtr, js_stkfm_class_id>,
};

static const JSCFunctionListEntry js_stkfm_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 0, guarded<js_stkfm_method>, METHOD_FM_TICK),
  JS_CFUNC_MAGIC_DEF("noteOn", 2, guarded<js_stkfm_method>, METHOD_FM_NOTE_ON),
  JS_CFUNC_MAGIC_DEF("noteOff", 1, guarded<js_stkfm_method>, METHOD_FM_NOTE_OFF),
  JS_CFUNC_MAGIC_DEF("controlChange", 2, guarded<js_stkfm_method>, METHOD_FM_CONTROL_CHANGE),
  JS_CFUNC_MAGIC_DEF("setFrequency", 1, guarded<js_stkfm_method>, METHOD_FM_SET_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("keyOn", 0, guarded<js_stkfm_method>, METHOD_FM_KEY_ON),
  JS_CFUNC_MAGIC_DEF("keyOff", 0, guarded<js_stkfm_method>, METHOD_FM_KEY_OFF),
  JS_CFUNC_MAGIC_DEF("setRatio", 2, guarded<js_stkfm_method>, METHOD_FM_SET_RATIO),
  JS_CFUNC_MAGIC_DEF("setGain", 2, guarded<js_stkfm_method>, METHOD_FM_SET_GAIN),
  JS_CFUNC_MAGIC_DEF("setModulationSpeed", 1, guarded<js_stkfm_method>, METHOD_FM_SET_MODULATION_SPEED),
  JS_CFUNC_MAGIC_DEF("setModulationDepth", 1, guarded<js_stkfm_method>, METHOD_FM_SET_MODULATION_DEPTH),
  JS_CFUNC_MAGIC_DEF("setControl1", 1, guarded<js_stkfm_method>, METHOD_FM_SET_CONTROL1),
  JS_CFUNC_MAGIC_DEF("setControl2", 1, guarded<js_stkfm_method>, METHOD_FM_SET_CONTROL2),
  JS_CFUNC_MAGIC_DEF("clear", 0, guarded<js_stkfm_method>, METHOD_FM_CLEAR),
  JS_CFUNC_MAGIC_DEF("setAdsr", 5, guarded<js_stkfm_method>, METHOD_FM_SET_ADSR),
  JS_CFUNC_MAGIC_DEF("setFeedback", 1, guarded<js_stkfm_method>, METHOD_FM_SET_FEEDBACK),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "StkFM", JS_PROP_CONFIGURABLE),
};

/* stk::Guitar is a digital waveguide string model that does NOT inherit from
 * stk::Instrmnt (its noteOn/noteOff/controlChange take a per-string argument
 * and it has no breath/pressure controls), so it gets its own class here
 * rather than joining the stkinstrmnt family. */
typedef std::shared_ptr<stk::Guitar> StkGuitarPtr;

enum {
  INSTANCE_GUITAR = 0,
};

static JSValue
js_stkguitar_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkGuitarPtr g;
  uint32_t nStrings = 6;
  const char* bodyfile = "";

  if(argc > 0 && qjsx::present(argc, argv, 0))
    if(qjsx::args_from(ctx, 0, argc, argv, nStrings))
      return JS_EXCEPTION;
  if(argc > 1) {
    if(!(bodyfile = JS_ToCString(ctx, argv[1])))
      return JS_EXCEPTION;
  }

  try {
    g = std::make_shared<stk::Guitar>(nStrings, bodyfile);
  } catch(stk::StkError& err) {
    if(argc > 1)
      JS_FreeCString(ctx, bodyfile);
    return js_throw_stkerror(ctx, err);
  }
  if(argc > 1)
    JS_FreeCString(ctx, bodyfile);

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkGuitarPtr>(ctx, new_target, js_stkguitar_class_id, std::move(g))))
    return obj;
  js_set_tostringtag(ctx, obj, "Guitar");
  return obj;
}

enum {
  METHOD_GUITAR_TICK = 0,
  METHOD_GUITAR_NOTE_ON,
  METHOD_GUITAR_NOTE_OFF,
  METHOD_GUITAR_CONTROL_CHANGE,
  METHOD_GUITAR_SET_BODY_FILE,
  METHOD_GUITAR_SET_PLUCK_POSITION,
  METHOD_GUITAR_SET_LOOP_GAIN,
  METHOD_GUITAR_SET_FREQUENCY,
  METHOD_GUITAR_CLEAR,
};

static JSValue
js_stkguitar_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkGuitarPtr* g;
  JSValue ret = JS_UNDEFINED;

  if(!(g = qjsx::self<StkGuitarPtr>(ctx, this_val, js_stkguitar_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_GUITAR_TICK: {
      double input = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, input))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*g)->tick(input));
      break;
    }
    case METHOD_GUITAR_NOTE_ON: {
      double frequency = 0, amplitude = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, frequency))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, amplitude))
        return JS_EXCEPTION;

      /* optional third argument: the string, 0 to nStrings - 1 */
      uint32_t string = 0;
      if(argc > 2 && qjsx::args_from(ctx, 2, argc, argv, string))
        return JS_EXCEPTION;

      (*g)->noteOn(frequency, amplitude, string);
      break;
    }
    case METHOD_GUITAR_NOTE_OFF: {
      double amplitude = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, amplitude))
        return JS_EXCEPTION;

      uint32_t string = 0;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, string))
        return JS_EXCEPTION;

      (*g)->noteOff(amplitude, string);
      break;
    }
    case METHOD_GUITAR_CONTROL_CHANGE: {
      int32_t number = 0;
      double value = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, number))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, value))
        return JS_EXCEPTION;

      int32_t string = -1;
      if(argc > 2 && qjsx::args_from(ctx, 2, argc, argv, string))
        return JS_EXCEPTION;

      (*g)->controlChange(number, value, string);
      break;
    }
    case METHOD_GUITAR_CLEAR:
      (*g)->clear();
      break;
    case METHOD_GUITAR_SET_BODY_FILE: {
      const char* file;
      if(!(file = argc > 0 ? JS_ToCString(ctx, argv[0]) : ""))
        return JS_EXCEPTION;
      std::string name(file);
      if(argc > 0)
        JS_FreeCString(ctx, file);
      (*g)->setBodyFile(name);
      break;
    }
    default: {
      /* setPluckPosition(position, string = -1), setLoopGain(gain, string = -1), setFrequency(hz, string = 0) */
      double v = 0;
      int32_t string = magic == METHOD_GUITAR_SET_FREQUENCY ? 0 : -1;
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "argument required");
      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, string))
        return JS_EXCEPTION;

      switch(magic) {
        case METHOD_GUITAR_SET_PLUCK_POSITION: (*g)->setPluckPosition(v, string); break;
        case METHOD_GUITAR_SET_LOOP_GAIN: (*g)->setLoopGain(v, string); break;
        case METHOD_GUITAR_SET_FREQUENCY: (*g)->setFrequency(v, string < 0 ? 0 : string); break;
      }
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkguitar_class = {
  .class_name = "Guitar",
  .finalizer = qjsx::finalize<StkGuitarPtr, js_stkguitar_class_id>,
};

static const JSCFunctionListEntry js_stkguitar_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 0, guarded<js_stkguitar_method>, METHOD_GUITAR_TICK),
  JS_CFUNC_MAGIC_DEF("noteOn", 2, guarded<js_stkguitar_method>, METHOD_GUITAR_NOTE_ON),
  JS_CFUNC_MAGIC_DEF("noteOff", 1, guarded<js_stkguitar_method>, METHOD_GUITAR_NOTE_OFF),
  JS_CFUNC_MAGIC_DEF("controlChange", 2, guarded<js_stkguitar_method>, METHOD_GUITAR_CONTROL_CHANGE),
  JS_CFUNC_MAGIC_DEF("setBodyFile", 0, guarded<js_stkguitar_method>, METHOD_GUITAR_SET_BODY_FILE),
  JS_CFUNC_MAGIC_DEF("setPluckPosition", 1, guarded<js_stkguitar_method>, METHOD_GUITAR_SET_PLUCK_POSITION),
  JS_CFUNC_MAGIC_DEF("setLoopGain", 1, guarded<js_stkguitar_method>, METHOD_GUITAR_SET_LOOP_GAIN),
  JS_CFUNC_MAGIC_DEF("setFrequency", 1, guarded<js_stkguitar_method>, METHOD_GUITAR_SET_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("clear", 0, guarded<js_stkguitar_method>, METHOD_GUITAR_CLEAR),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Guitar", JS_PROP_CONFIGURABLE),
};

static const qjsx::ctor_def stk_guitar_ctors[] = {
  { "Guitar", 0, INSTANCE_GUITAR },
};

/* stk::Twang inherits from Stk (not Instrmnt), so it gets its own class like Guitar. */
typedef std::shared_ptr<stk::Twang> StkTwangPtr;

enum {
  INSTANCE_TWANG = 0,
};

static JSValue
js_stktwang_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkTwangPtr t;
  double arg = 50.0;
  if(argc > 0 && qjsx::present(argc, argv, 0))
    if(qjsx::args_from(ctx, 0, argc, argv, arg))
      return JS_EXCEPTION;

  try {
    t = std::make_shared<stk::Twang>(arg);
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkTwangPtr>(ctx, new_target, js_stktwang_class_id, std::move(t))))
    return obj;
  js_set_tostringtag(ctx, obj, "Twang");
  return obj;
}

enum {
  METHOD_TWANG_TICK = 0,
  METHOD_TWANG_SET_FREQUENCY,
  METHOD_TWANG_SET_PLUCK_POSITION,
  METHOD_TWANG_SET_LOOP_GAIN,
  METHOD_TWANG_SET_LOWEST_FREQUENCY,
  METHOD_TWANG_SET_LOOP_FILTER,
  METHOD_TWANG_CLEAR,
};

static JSValue
js_stktwang_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkTwangPtr* t;
  JSValue ret = JS_UNDEFINED;

  if(!(t = qjsx::self<StkTwangPtr>(ctx, this_val, js_stktwang_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_TWANG_TICK: {
      double input = 0;
      if(argc > 0 && qjsx::present(argc, argv, 0))
        if(qjsx::args_from(ctx, 0, argc, argv, input))
          return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*t)->tick(input));
      break;
    }
    case METHOD_TWANG_SET_FREQUENCY: {
      double frequency = 0;
      if(qjsx::args(ctx, argc, argv, frequency))
        return JS_EXCEPTION;
      (*t)->setFrequency(frequency);
      break;
    }
    case METHOD_TWANG_SET_PLUCK_POSITION: {
      double position = 0;
      if(qjsx::args(ctx, argc, argv, position))
        return JS_EXCEPTION;
      (*t)->setPluckPosition(position);
      break;
    }
    case METHOD_TWANG_SET_LOOP_GAIN: {
      double loopGain = 0;
      if(qjsx::args(ctx, argc, argv, loopGain))
        return JS_EXCEPTION;
      (*t)->setLoopGain(loopGain);
      break;
    }
    case METHOD_TWANG_SET_LOWEST_FREQUENCY: {
      double frequency = 0;
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "setLowestFrequency requires a frequency");
      if(qjsx::args(ctx, argc, argv, frequency))
        return JS_EXCEPTION;
      (*t)->setLowestFrequency(frequency);
      break;
    }
    case METHOD_TWANG_SET_LOOP_FILTER: {
      /* setLoopFilter(coefficients): FIR coefficients of the loop filter, an array of numbers */
      std::vector<double> coeffs;
      if(argc < 1 || qjsx::copy_array(ctx, argv[0], coeffs))
        return argc < 1 ? JS_ThrowTypeError(ctx, "setLoopFilter requires an array") : JS_EXCEPTION;
      (*t)->setLoopFilter(std::vector<stk::StkFloat>(coeffs.begin(), coeffs.end()));
      break;
    }
    case METHOD_TWANG_CLEAR:
      (*t)->clear();
      break;
  }

  return ret;
}

static void
js_stktwang_finalizer(JSRuntime* rt, JSValue val) {
  StkTwangPtr* t;

  if((t = static_cast<StkTwangPtr*>(JS_GetOpaque(val, js_stktwang_class_id)))) {
    t->~StkTwangPtr();
    js_free_rt(rt, t);
  }
}

static JSClassDef js_stktwang_class = {
  .class_name = "Twang",
  .finalizer = js_stktwang_finalizer,
};

static const JSCFunctionListEntry js_stktwang_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 0, guarded<js_stktwang_method>, METHOD_TWANG_TICK),
  JS_CFUNC_MAGIC_DEF("setFrequency", 1, guarded<js_stktwang_method>, METHOD_TWANG_SET_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("setPluckPosition", 1, guarded<js_stktwang_method>, METHOD_TWANG_SET_PLUCK_POSITION),
  JS_CFUNC_MAGIC_DEF("setLoopGain", 1, guarded<js_stktwang_method>, METHOD_TWANG_SET_LOOP_GAIN),
  JS_CFUNC_MAGIC_DEF("setLowestFrequency", 1, guarded<js_stktwang_method>, METHOD_TWANG_SET_LOWEST_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("setLoopFilter", 1, guarded<js_stktwang_method>, METHOD_TWANG_SET_LOOP_FILTER),
  JS_CFUNC_MAGIC_DEF("clear", 0, guarded<js_stktwang_method>, METHOD_TWANG_CLEAR),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Twang", JS_PROP_CONFIGURABLE),
};

static const qjsx::ctor_def stk_twang_ctors[] = {
  { "Twang", 0, INSTANCE_TWANG },
};

enum {
  INSTANCE_BANDEDWG = 0,
  INSTANCE_BLOWBOTL,
  INSTANCE_BLOWHOLE,
  INSTANCE_BOWED,
  INSTANCE_BRASS,
  INSTANCE_CLARINET,
  INSTANCE_DRUMMER,
  INSTANCE_FLUTE,
  INSTANCE_MANDOLIN,
  INSTANCE_MESH2D,
  INSTANCE_MODALBAR,
  INSTANCE_MOOG,
  INSTANCE_PLUCKED,
  INSTANCE_RECORDER,
  INSTANCE_RESONATE,
  INSTANCE_SAXOFONY,
  INSTANCE_SHAKERS,
  INSTANCE_SIMPLE,
  INSTANCE_SITAR,
  INSTANCE_STIFKARP,
  INSTANCE_VOICFORM,
  INSTANCE_WHISTLE,
};

static const qjsx::ctor_def stkinstrmnt_ctors[] = {
  { "BandedWG", 0, INSTANCE_BANDEDWG },
  { "BlowBotl", 0, INSTANCE_BLOWBOTL },
  { "BlowHole", 0, INSTANCE_BLOWHOLE },
  { "Bowed", 0, INSTANCE_BOWED },
  { "Brass", 0, INSTANCE_BRASS },
  { "Clarinet", 0, INSTANCE_CLARINET },
  { "Drummer", 0, INSTANCE_DRUMMER },
  { "Flute", 0, INSTANCE_FLUTE },
  { "Mandolin", 0, INSTANCE_MANDOLIN },
  { "Mesh2D", 0, INSTANCE_MESH2D },
  { "ModalBar", 0, INSTANCE_MODALBAR },
  { "Moog", 0, INSTANCE_MOOG },
  { "Plucked", 0, INSTANCE_PLUCKED },
  { "Recorder", 0, INSTANCE_RECORDER },
  { "Resonate", 0, INSTANCE_RESONATE },
  { "Saxofony", 0, INSTANCE_SAXOFONY },
  { "Shakers", 0, INSTANCE_SHAKERS },
  { "Simple", 0, INSTANCE_SIMPLE },
  { "Sitar", 0, INSTANCE_SITAR },
  { "StifKarp", 0, INSTANCE_STIFKARP },
  { "VoicForm", 0, INSTANCE_VOICFORM },
  { "Whistle", 0, INSTANCE_WHISTLE },
};

static JSValue
js_stkinstrmnt_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkInstrmntPtr i;
  double arg = 0;
  if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, arg))
    return JS_EXCEPTION;

  try {
    switch(magic) {
      case INSTANCE_BANDEDWG: {
        i = std::make_shared<stk::BandedWG>();
        break;
      }
      case INSTANCE_BLOWBOTL: {
        i = std::make_shared<stk::BlowBotl>();
        break;
      }
      case INSTANCE_BLOWHOLE: {
        i = std::make_shared<stk::BlowHole>(arg);
        break;
      }
      case INSTANCE_BOWED: {
        i = std::make_shared<stk::Bowed>(argc > 0 ? arg : 8.0);
        break;
      }
      case INSTANCE_BRASS: {
        i = std::make_shared<stk::Brass>(argc > 0 ? arg : 8.0);
        break;
      }
      case INSTANCE_CLARINET: {
        i = std::make_shared<stk::Clarinet>(argc > 0 ? arg : 8.0);
        break;
      }
      case INSTANCE_DRUMMER: {
        i = std::make_shared<stk::Drummer>();
        break;
      }
      case INSTANCE_FLUTE: {
        i = std::make_shared<stk::Flute>(arg);
        break;
      }
      case INSTANCE_MANDOLIN: {
        i = std::make_shared<stk::Mandolin>(arg);
        break;
      }
      case INSTANCE_MESH2D: {
        uint32_t nx = 0, ny = 0;
        if(qjsx::args_from(ctx, 0, argc, argv, nx) || qjsx::args_from(ctx, 1, argc, argv, ny))
          return JS_EXCEPTION;
        i = std::make_shared<stk::Mesh2D>(nx, ny);
        break;
      }
      case INSTANCE_MODALBAR: {
        i = std::make_shared<stk::ModalBar>();
        break;
      }
      case INSTANCE_MOOG: {
        i = std::make_shared<stk::Moog>();
        break;
      }
      case INSTANCE_PLUCKED: {
        i = std::make_shared<stk::Plucked>(argc > 0 ? arg : 10.0);
        break;
      }
      case INSTANCE_RECORDER: {
        i = std::make_shared<stk::Recorder>();
        break;
      }
      case INSTANCE_RESONATE: {
        i = std::make_shared<stk::Resonate>();
        break;
      }
      // case INSTANCE_SAMPLER: { i = std::make_shared<stk::Sampler>(); break; }
      case INSTANCE_SAXOFONY: {
        i = std::make_shared<stk::Saxofony>(arg);
        break;
      }
      case INSTANCE_SHAKERS: {
        i = std::make_shared<stk::Shakers>(argc > 0 ? arg : 0);
        break;
      }
      case INSTANCE_SIMPLE: {
        i = std::make_shared<stk::Simple>();
        break;
      }
      case INSTANCE_SITAR: {
        i = std::make_shared<stk::Sitar>(argc > 0 ? arg : 8.0);
        break;
      }
      case INSTANCE_STIFKARP: {
        i = std::make_shared<stk::StifKarp>(argc > 0 ? arg : 10.0);
        break;
      }
      case INSTANCE_VOICFORM: {
        i = std::make_shared<stk::VoicForm>();
        break;
      }
      case INSTANCE_WHISTLE: {
        i = std::make_shared<stk::Whistle>();
        break;
      }
    }
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkInstrmntPtr>(ctx, new_target, js_stkinstrmnt_class_id, std::move(i))))
    return obj;
  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkinstrmnt_ctors, magic));
  return obj;
}

enum {
  METHOD_INSTRMNT_TICK = 0,
  METHOD_INSTRMNT_NOTE_ON,
  METHOD_INSTRMNT_NOTE_OFF,
  METHOD_INSTRMNT_CONTROL_CHANGE,
  METHOD_INSTRMNT_SET_FREQUENCY,
  METHOD_INSTRMNT_CLEAR,
  METHOD_INSTRMNT_PLUCK,
  METHOD_INSTRMNT_START_BLOWING,
  METHOD_INSTRMNT_STOP_BLOWING,
  METHOD_INSTRMNT_START_BOWING,
  METHOD_INSTRMNT_STOP_BOWING,
  METHOD_INSTRMNT_KEY_ON,
  METHOD_INSTRMNT_KEY_OFF,
  METHOD_INSTRMNT_STRIKE,
  METHOD_INSTRMNT_DAMP,
  METHOD_INSTRMNT_SET_RATIO_AND_RADIUS,
  METHOD_INSTRMNT_SET_MASTER_GAIN,
  METHOD_INSTRMNT_SET_DIRECT_GAIN,
  METHOD_INSTRMNT_SET_MODE_GAIN,
  METHOD_INSTRMNT_SET_PRESET,
  METHOD_INSTRMNT_SET_STRIKE_POSITION,
  METHOD_INSTRMNT_SET_STICK_HARDNESS,
  METHOD_INSTRMNT_SET_MODULATION_DEPTH,
  METHOD_INSTRMNT_SET_MODULATION_SPEED,
  METHOD_INSTRMNT_SET_VIBRATO,
  METHOD_INSTRMNT_SET_LIP,
  METHOD_INSTRMNT_SET_TONEHOLE,
  METHOD_INSTRMNT_SET_VENT,
  METHOD_INSTRMNT_SET_JET_REFLECTION,
  METHOD_INSTRMNT_SET_END_REFLECTION,
  METHOD_INSTRMNT_SET_JET_DELAY,
  METHOD_INSTRMNT_SET_DETUNE,
  METHOD_INSTRMNT_SET_BODY_SIZE,
  METHOD_INSTRMNT_SET_PLUCK_POSITION,
  METHOD_INSTRMNT_SET_NX,
  METHOD_INSTRMNT_SET_NY,
  METHOD_INSTRMNT_SET_INPUT_POSITION,
  METHOD_INSTRMNT_SET_DECAY,
  METHOD_INSTRMNT_ENERGY,
  METHOD_INSTRMNT_INPUT_TICK,
  METHOD_INSTRMNT_SET_BLOW_PRESSURE,
  METHOD_INSTRMNT_SET_VIBRATO_GAIN,
  METHOD_INSTRMNT_SET_VIBRATO_FREQUENCY,
  METHOD_INSTRMNT_SET_NOISE_GAIN,
  METHOD_INSTRMNT_SET_BREATH_CUTOFF,
  METHOD_INSTRMNT_SET_SOFTNESS,
  METHOD_INSTRMNT_SET_BLOW_POSITION,
  METHOD_INSTRMNT_SET_STRETCH,
  METHOD_INSTRMNT_SET_PICKUP_POSITION,
  METHOD_INSTRMNT_SET_BASE_LOOP_GAIN,
  METHOD_INSTRMNT_SET_RESONANCE,
  METHOD_INSTRMNT_SET_NOTCH,
  METHOD_INSTRMNT_SET_EQUAL_GAIN_ZEROES,
  METHOD_INSTRMNT_SET_VOICED,
  METHOD_INSTRMNT_SET_UN_VOICED,
  METHOD_INSTRMNT_SET_FILTER_SWEEP_RATE,
  METHOD_INSTRMNT_SET_PITCH_SWEEP_RATE,
  METHOD_INSTRMNT_QUIET,
  METHOD_INSTRMNT_SET_PHONEME,
};

static const char* const stkinstrmnt_method_names[] = {
  "tick", "noteOn", "noteOff", "controlChange", "setFrequency", "clear", "pluck", "startBlowing", "stopBlowing", "startBowing", "stopBowing", "keyOn", "keyOff", "strike", "damp", "setRatioAndRadius", "setMasterGain", "setDirectGain", "setModeGain", "setPreset", "setStrikePosition", "setStickHardness", "setModulationDepth", "setModulationSpeed", "setVibrato", "setLip", "setTonehole", "setVent", "setJetReflection", "setEndReflection", "setJetDelay", "setDetune", "setBodySize", "setPluckPosition", "setNX", "setNY", "setInputPosition", "setDecay", "energy", "inputTick", "setBlowPressure", "setVibratoGain", "setVibratoFrequency", "setNoiseGain", "setBreathCutoff", "setSoftness", "setBlowPosition", "setStretch", "setPickupPosition", "setBaseLoopGain", "setResonance", "setNotch", "setEqualGainZeroes", "setVoiced", "setUnVoiced", "setFilterSweepRate", "setPitchSweepRate", "quiet", "setPhoneme",
};

/* numeric arguments each method requires (pluck takes an optional second one) */
static const int stkinstrmnt_method_args[] = {
  0, 2, 1, 2, 1, 0, 1, 2, 1, 2, 1, 0, 0, 1, 1, 3, 1, 1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 0, 1, 1, 2, 1, 0, 1,
};

static JSValue
js_stkinstrmnt_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkInstrmntPtr* i;
  JSValue ret = JS_UNDEFINED;

  if(!(i = qjsx::self<StkInstrmntPtr>(ctx, this_val, js_stkinstrmnt_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_INSTRMNT_TICK: {
      StkFramesPtr* a;
      uint32_t channel = 0;

      if(argc > 0 && (a = frames_opaque(argv[0]))) {
        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*a->get()).channels(), &channel))
          return JS_EXCEPTION;

        (*i)->tick(*a->get(), channel);

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, (*i)->channelsOut(), &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*i)->tick(channel));
      break;
    }
    case METHOD_INSTRMNT_NOTE_ON: {
      double frequency = 0, amplitude = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, frequency))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, amplitude))
        return JS_EXCEPTION;

      (*i)->noteOn(frequency, amplitude);
      break;
    }
    case METHOD_INSTRMNT_NOTE_OFF: {
      double amplitude = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, amplitude))
        return JS_EXCEPTION;

      (*i)->noteOff(amplitude);
      break;
    }
    case METHOD_INSTRMNT_CONTROL_CHANGE: {
      int32_t number = 0;
      double value = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, number))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, value))
        return JS_EXCEPTION;

      (*i)->controlChange(number, value);
      break;
    }
    case METHOD_INSTRMNT_SET_PHONEME: {
      /* setPhoneme(name): VoicForm vowel or consonant; returns false for an unknown name */
      const char* name;
      if(!(name = argc > 0 ? JS_ToCString(ctx, argv[0]) : nullptr))
        return argc > 0 ? JS_EXCEPTION : JS_ThrowTypeError(ctx, "setPhoneme requires a name");

      bool ok = false;
      bool matched = qjsx::dispatch<stk::VoicForm>(i->get(), [&](auto* p) { ok = p->setPhoneme(name); });
      JS_FreeCString(ctx, name);

      if(!matched)
        return JS_ThrowTypeError(ctx, "setPhoneme is not supported by this instrument");
      ret = JS_NewBool(ctx, ok);
      break;
    }
    default: {
      /* control methods of the leaf classes: each is dispatched by type and an instrument
       * that lacks it throws a TypeError */
      stk::Instrmnt* ins = i->get();
      const int need = stkinstrmnt_method_args[magic];
      double v[3] = {0, 0, 0};
      bool matched = false, has2 = argc > 1 && magic == METHOD_INSTRMNT_PLUCK;

      if(argc < need)
        return JS_ThrowTypeError(ctx, "%s requires %d argument%s", stkinstrmnt_method_names[magic], need, need == 1 ? "" : "s");

      for(int k = 0; k < need + (has2 ? 1 : 0); k++)
        if(JS_ToFloat64(ctx, &v[k], argv[k]))
          return JS_EXCEPTION;

      switch(magic) {
        case METHOD_INSTRMNT_SET_FREQUENCY:
          matched = qjsx::dispatch<stk::BandedWG, stk::BlowBotl, stk::BlowHole, stk::Bowed, stk::Brass, stk::Clarinet, stk::Flute, stk::Mandolin, stk::Modal, stk::Moog, stk::Plucked, stk::Recorder, stk::Saxofony, stk::Simple, stk::Sitar, stk::StifKarp, stk::VoicForm, stk::Whistle>(ins, [&](auto* p) { p->setFrequency(v[0]); });
          break;
        case METHOD_INSTRMNT_CLEAR:
          (*i)->clear();
          matched = true;
          break;
        case METHOD_INSTRMNT_PLUCK:
          matched = qjsx::dispatch<stk::Mandolin>(ins, [&](auto* p) { has2 ? p->pluck(v[0], v[1]) : p->pluck(v[0]); }) ||
                    qjsx::dispatch<stk::BandedWG, stk::Plucked, stk::Sitar, stk::StifKarp>(ins, [&](auto* p) { p->pluck(v[0]); });
          break;
        case METHOD_INSTRMNT_START_BLOWING:
          matched = qjsx::dispatch<stk::BlowBotl, stk::BlowHole, stk::Brass, stk::Clarinet, stk::Flute, stk::Recorder, stk::Saxofony, stk::Whistle>(ins, [&](auto* p) { p->startBlowing(v[0], v[1]); });
          break;
        case METHOD_INSTRMNT_STOP_BLOWING:
          matched = qjsx::dispatch<stk::BlowBotl, stk::BlowHole, stk::Brass, stk::Clarinet, stk::Flute, stk::Recorder, stk::Saxofony, stk::Whistle>(ins, [&](auto* p) { p->stopBlowing(v[0]); });
          break;
        case METHOD_INSTRMNT_START_BOWING:
          matched = qjsx::dispatch<stk::BandedWG, stk::Bowed>(ins, [&](auto* p) { p->startBowing(v[0], v[1]); });
          break;
        case METHOD_INSTRMNT_STOP_BOWING:
          matched = qjsx::dispatch<stk::BandedWG, stk::Bowed>(ins, [&](auto* p) { p->stopBowing(v[0]); });
          break;
        case METHOD_INSTRMNT_KEY_ON:
          matched = qjsx::dispatch<stk::Resonate, stk::Simple>(ins, [&](auto* p) { p->keyOn(); });
          break;
        case METHOD_INSTRMNT_KEY_OFF:
          matched = qjsx::dispatch<stk::Resonate, stk::Simple>(ins, [&](auto* p) { p->keyOff(); });
          break;
        case METHOD_INSTRMNT_STRIKE:
          matched = qjsx::dispatch<stk::Modal>(ins, [&](auto* p) { p->strike(v[0]); });
          break;
        case METHOD_INSTRMNT_DAMP:
          matched = qjsx::dispatch<stk::Modal>(ins, [&](auto* p) { p->damp(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_RATIO_AND_RADIUS:
          matched = qjsx::dispatch<stk::Modal>(ins, [&](auto* p) { p->setRatioAndRadius(static_cast<unsigned>(v[0]), v[1], v[2]); });
          break;
        case METHOD_INSTRMNT_SET_MASTER_GAIN:
          matched = qjsx::dispatch<stk::Modal>(ins, [&](auto* p) { p->setMasterGain(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_DIRECT_GAIN:
          matched = qjsx::dispatch<stk::Modal>(ins, [&](auto* p) { p->setDirectGain(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_MODE_GAIN:
          matched = qjsx::dispatch<stk::Modal>(ins, [&](auto* p) { p->setModeGain(static_cast<unsigned>(v[0]), v[1]); });
          break;
        case METHOD_INSTRMNT_SET_PRESET:
          matched = qjsx::dispatch<stk::BandedWG, stk::ModalBar>(ins, [&](auto* p) { p->setPreset(static_cast<int>(v[0])); });
          break;
        case METHOD_INSTRMNT_SET_STRIKE_POSITION:
          matched = qjsx::dispatch<stk::BandedWG, stk::ModalBar>(ins, [&](auto* p) { p->setStrikePosition(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_STICK_HARDNESS:
          matched = qjsx::dispatch<stk::ModalBar>(ins, [&](auto* p) { p->setStickHardness(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_MODULATION_DEPTH:
          matched = qjsx::dispatch<stk::ModalBar, stk::Moog>(ins, [&](auto* p) { p->setModulationDepth(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_MODULATION_SPEED:
          matched = qjsx::dispatch<stk::Moog>(ins, [&](auto* p) { p->setModulationSpeed(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_VIBRATO:
          matched = qjsx::dispatch<stk::Bowed>(ins, [&](auto* p) { p->setVibrato(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_LIP:
          matched = qjsx::dispatch<stk::Brass>(ins, [&](auto* p) { p->setLip(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_TONEHOLE:
          matched = qjsx::dispatch<stk::BlowHole>(ins, [&](auto* p) { p->setTonehole(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_VENT:
          matched = qjsx::dispatch<stk::BlowHole>(ins, [&](auto* p) { p->setVent(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_JET_REFLECTION:
          matched = qjsx::dispatch<stk::Flute>(ins, [&](auto* p) { p->setJetReflection(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_END_REFLECTION:
          matched = qjsx::dispatch<stk::Flute>(ins, [&](auto* p) { p->setEndReflection(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_JET_DELAY:
          matched = qjsx::dispatch<stk::Flute>(ins, [&](auto* p) { p->setJetDelay(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_DETUNE:
          matched = qjsx::dispatch<stk::Mandolin>(ins, [&](auto* p) { p->setDetune(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_BODY_SIZE:
          matched = qjsx::dispatch<stk::Mandolin>(ins, [&](auto* p) { p->setBodySize(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_PLUCK_POSITION:
          matched = qjsx::dispatch<stk::Mandolin>(ins, [&](auto* p) { p->setPluckPosition(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_NX:
          matched = qjsx::dispatch<stk::Mesh2D>(ins, [&](auto* p) { p->setNX(static_cast<unsigned short>(v[0])); });
          break;
        case METHOD_INSTRMNT_SET_NY:
          matched = qjsx::dispatch<stk::Mesh2D>(ins, [&](auto* p) { p->setNY(static_cast<unsigned short>(v[0])); });
          break;
        case METHOD_INSTRMNT_SET_INPUT_POSITION:
          matched = qjsx::dispatch<stk::Mesh2D>(ins, [&](auto* p) { p->setInputPosition(v[0], v[1]); });
          break;
        case METHOD_INSTRMNT_SET_DECAY:
          matched = qjsx::dispatch<stk::Mesh2D>(ins, [&](auto* p) { p->setDecay(v[0]); });
          break;
        case METHOD_INSTRMNT_ENERGY:
          matched = qjsx::dispatch<stk::Mesh2D>(ins, [&](auto* p) { ret = JS_NewFloat64(ctx, p->energy()); });
          break;
        case METHOD_INSTRMNT_INPUT_TICK:
          matched = qjsx::dispatch<stk::Mesh2D>(ins, [&](auto* p) { ret = JS_NewFloat64(ctx, p->inputTick(v[0])); });
          break;
        case METHOD_INSTRMNT_SET_BLOW_PRESSURE:
          matched = qjsx::dispatch<stk::Recorder>(ins, [&](auto* p) { p->setBlowPressure(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_VIBRATO_GAIN:
          matched = qjsx::dispatch<stk::Recorder>(ins, [&](auto* p) { p->setVibratoGain(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_VIBRATO_FREQUENCY:
          matched = qjsx::dispatch<stk::Recorder>(ins, [&](auto* p) { p->setVibratoFrequency(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_NOISE_GAIN:
          matched = qjsx::dispatch<stk::Recorder>(ins, [&](auto* p) { p->setNoiseGain(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_BREATH_CUTOFF:
          matched = qjsx::dispatch<stk::Recorder>(ins, [&](auto* p) { p->setBreathCutoff(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_SOFTNESS:
          matched = qjsx::dispatch<stk::Recorder>(ins, [&](auto* p) { p->setSoftness(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_BLOW_POSITION:
          matched = qjsx::dispatch<stk::Saxofony>(ins, [&](auto* p) { p->setBlowPosition(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_STRETCH:
          matched = qjsx::dispatch<stk::StifKarp>(ins, [&](auto* p) { p->setStretch(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_PICKUP_POSITION:
          matched = qjsx::dispatch<stk::StifKarp>(ins, [&](auto* p) { p->setPickupPosition(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_BASE_LOOP_GAIN:
          matched = qjsx::dispatch<stk::StifKarp>(ins, [&](auto* p) { p->setBaseLoopGain(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_RESONANCE:
          matched = qjsx::dispatch<stk::Resonate>(ins, [&](auto* p) { p->setResonance(v[0], v[1]); });
          break;
        case METHOD_INSTRMNT_SET_NOTCH:
          matched = qjsx::dispatch<stk::Resonate>(ins, [&](auto* p) { p->setNotch(v[0], v[1]); });
          break;
        case METHOD_INSTRMNT_SET_EQUAL_GAIN_ZEROES:
          matched = qjsx::dispatch<stk::Resonate>(ins, [&](auto* p) { p->setEqualGainZeroes(); });
          break;
        case METHOD_INSTRMNT_SET_VOICED:
          matched = qjsx::dispatch<stk::VoicForm>(ins, [&](auto* p) { p->setVoiced(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_UN_VOICED:
          matched = qjsx::dispatch<stk::VoicForm>(ins, [&](auto* p) { p->setUnVoiced(v[0]); });
          break;
        case METHOD_INSTRMNT_SET_FILTER_SWEEP_RATE:
          matched = qjsx::dispatch<stk::VoicForm>(ins, [&](auto* p) { p->setFilterSweepRate(static_cast<unsigned>(v[0]), v[1]); });
          break;
        case METHOD_INSTRMNT_SET_PITCH_SWEEP_RATE:
          matched = qjsx::dispatch<stk::VoicForm>(ins, [&](auto* p) { p->setPitchSweepRate(v[0]); });
          break;
        case METHOD_INSTRMNT_QUIET:
          matched = qjsx::dispatch<stk::VoicForm>(ins, [&](auto* p) { p->quiet(); });
          break;
      }

      if(!matched)
        return JS_ThrowTypeError(ctx, "%s is not supported by this instrument", stkinstrmnt_method_names[magic]);
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkinstrmnt_class = {
  .class_name = "StkInstrmnt",
  .finalizer = qjsx::finalize<StkInstrmntPtr, js_stkinstrmnt_class_id>,
};

static const JSCFunctionListEntry js_stkinstrmnt_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 0, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_TICK),
  JS_CFUNC_MAGIC_DEF("noteOn", 2, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_NOTE_ON),
  JS_CFUNC_MAGIC_DEF("noteOff", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_NOTE_OFF),
  JS_CFUNC_MAGIC_DEF("controlChange", 2, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_CONTROL_CHANGE),
  JS_CFUNC_MAGIC_DEF("setFrequency", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("clear", 0, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_CLEAR),
  JS_CFUNC_MAGIC_DEF("pluck", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_PLUCK),
  JS_CFUNC_MAGIC_DEF("startBlowing", 2, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_START_BLOWING),
  JS_CFUNC_MAGIC_DEF("stopBlowing", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_STOP_BLOWING),
  JS_CFUNC_MAGIC_DEF("startBowing", 2, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_START_BOWING),
  JS_CFUNC_MAGIC_DEF("stopBowing", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_STOP_BOWING),
  JS_CFUNC_MAGIC_DEF("keyOn", 0, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_KEY_ON),
  JS_CFUNC_MAGIC_DEF("keyOff", 0, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_KEY_OFF),
  JS_CFUNC_MAGIC_DEF("strike", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_STRIKE),
  JS_CFUNC_MAGIC_DEF("damp", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_DAMP),
  JS_CFUNC_MAGIC_DEF("setRatioAndRadius", 3, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_RATIO_AND_RADIUS),
  JS_CFUNC_MAGIC_DEF("setMasterGain", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_MASTER_GAIN),
  JS_CFUNC_MAGIC_DEF("setDirectGain", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_DIRECT_GAIN),
  JS_CFUNC_MAGIC_DEF("setModeGain", 2, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_MODE_GAIN),
  JS_CFUNC_MAGIC_DEF("setPreset", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_PRESET),
  JS_CFUNC_MAGIC_DEF("setStrikePosition", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_STRIKE_POSITION),
  JS_CFUNC_MAGIC_DEF("setStickHardness", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_STICK_HARDNESS),
  JS_CFUNC_MAGIC_DEF("setModulationDepth", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_MODULATION_DEPTH),
  JS_CFUNC_MAGIC_DEF("setModulationSpeed", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_MODULATION_SPEED),
  JS_CFUNC_MAGIC_DEF("setVibrato", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_VIBRATO),
  JS_CFUNC_MAGIC_DEF("setLip", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_LIP),
  JS_CFUNC_MAGIC_DEF("setTonehole", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_TONEHOLE),
  JS_CFUNC_MAGIC_DEF("setVent", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_VENT),
  JS_CFUNC_MAGIC_DEF("setJetReflection", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_JET_REFLECTION),
  JS_CFUNC_MAGIC_DEF("setEndReflection", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_END_REFLECTION),
  JS_CFUNC_MAGIC_DEF("setJetDelay", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_JET_DELAY),
  JS_CFUNC_MAGIC_DEF("setDetune", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_DETUNE),
  JS_CFUNC_MAGIC_DEF("setBodySize", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_BODY_SIZE),
  JS_CFUNC_MAGIC_DEF("setPluckPosition", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_PLUCK_POSITION),
  JS_CFUNC_MAGIC_DEF("setNX", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_NX),
  JS_CFUNC_MAGIC_DEF("setNY", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_NY),
  JS_CFUNC_MAGIC_DEF("setInputPosition", 2, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_INPUT_POSITION),
  JS_CFUNC_MAGIC_DEF("setDecay", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_DECAY),
  JS_CFUNC_MAGIC_DEF("energy", 0, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_ENERGY),
  JS_CFUNC_MAGIC_DEF("inputTick", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_INPUT_TICK),
  JS_CFUNC_MAGIC_DEF("setBlowPressure", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_BLOW_PRESSURE),
  JS_CFUNC_MAGIC_DEF("setVibratoGain", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_VIBRATO_GAIN),
  JS_CFUNC_MAGIC_DEF("setVibratoFrequency", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_VIBRATO_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("setNoiseGain", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_NOISE_GAIN),
  JS_CFUNC_MAGIC_DEF("setBreathCutoff", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_BREATH_CUTOFF),
  JS_CFUNC_MAGIC_DEF("setSoftness", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_SOFTNESS),
  JS_CFUNC_MAGIC_DEF("setBlowPosition", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_BLOW_POSITION),
  JS_CFUNC_MAGIC_DEF("setStretch", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_STRETCH),
  JS_CFUNC_MAGIC_DEF("setPickupPosition", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_PICKUP_POSITION),
  JS_CFUNC_MAGIC_DEF("setBaseLoopGain", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_BASE_LOOP_GAIN),
  JS_CFUNC_MAGIC_DEF("setResonance", 2, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_RESONANCE),
  JS_CFUNC_MAGIC_DEF("setNotch", 2, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_NOTCH),
  JS_CFUNC_MAGIC_DEF("setEqualGainZeroes", 0, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_EQUAL_GAIN_ZEROES),
  JS_CFUNC_MAGIC_DEF("setVoiced", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_VOICED),
  JS_CFUNC_MAGIC_DEF("setUnVoiced", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_UN_VOICED),
  JS_CFUNC_MAGIC_DEF("setFilterSweepRate", 2, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_FILTER_SWEEP_RATE),
  JS_CFUNC_MAGIC_DEF("setPitchSweepRate", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_PITCH_SWEEP_RATE),
  JS_CFUNC_MAGIC_DEF("quiet", 0, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_QUIET),
  JS_CFUNC_MAGIC_DEF("setPhoneme", 1, guarded<js_stkinstrmnt_method>, METHOD_INSTRMNT_SET_PHONEME),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "StkInstrmnt", JS_PROP_CONFIGURABLE),
};

enum {
  INSTANCE_CUBIC = 0,
  INSTANCE_BOWTABLE,
  INSTANCE_JETTABLE,
  INSTANCE_REEDTABLE,
};

static const qjsx::ctor_def stkfunction_ctors[] = {
  { "Cubic", 0, INSTANCE_CUBIC },
  { "BowTable", 0, INSTANCE_BOWTABLE },
  { "JetTable", 0, INSTANCE_JETTABLE },
  { "ReedTable", 0, INSTANCE_REEDTABLE },
};

static JSValue
js_stkfunction_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkFunctionPtr g;

  try {
    switch(magic) {
      case INSTANCE_CUBIC: {
        g = std::make_shared<stk::Cubic>();
        break;
      }
      case INSTANCE_BOWTABLE: {
        g = std::make_shared<stk::BowTable>();
        break;
      }
      case INSTANCE_JETTABLE: {
        g = std::make_shared<stk::JetTable>();
        break;
      }
      case INSTANCE_REEDTABLE: {
        g = std::make_shared<stk::ReedTable>();
        break;
      }
    }
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkFunctionPtr>(ctx, new_target, js_stkfunction_class_id, std::move(g))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkfunction_ctors, magic));

  return obj;
}

enum {
  METHOD_FUNCTION_TICK = 0,
  METHOD_FUNCTION_SET_A1,
  METHOD_FUNCTION_SET_A2,
  METHOD_FUNCTION_SET_A3,
  METHOD_FUNCTION_SET_GAIN,
  METHOD_FUNCTION_SET_THRESHOLD,
  METHOD_FUNCTION_SET_OFFSET,
  METHOD_FUNCTION_SET_SLOPE,
  METHOD_FUNCTION_SET_MIN_OUTPUT,
  METHOD_FUNCTION_SET_MAX_OUTPUT,
};

static JSValue
js_stkfunction_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkFunctionPtr* g;
  JSValue ret = JS_UNDEFINED;

  if(!(g = qjsx::self<StkFunctionPtr>(ctx, this_val, js_stkfunction_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_FUNCTION_TICK: {
      StkFramesPtr* a;

      if((a = frames_opaque(argv[0]))) {
        uint32_t channel = 0;
        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*a->get()).channels(), &channel))
          return JS_EXCEPTION;

        /* stk::Function doesn't declare a virtual StkFrames& tick(), so
         * dispatch to the overload of each bound subclass. */
        stk::StkFrames& frames = *a->get();

        /* BowTable::tick(StkFrames&) limits the output to 1 only, where
         * tick(StkFloat) keeps it within minOutput..maxOutput: use the latter. */
        if(stk::BowTable* bow = dynamic_cast<stk::BowTable*>(g->get())) {
          for(size_t i = 0; i < frames.frames(); i++)
            frames(i, channel) = bow->tick(frames(i, channel));

          ret = JS_DupValue(ctx, argv[0]);
          break;
        }

        if(!qjsx::dispatch<stk::Cubic, stk::JetTable, stk::ReedTable>(
               *g, [&](auto* p) { p->tick(frames, channel); }))
          return JS_ThrowTypeError(ctx, "tick(frames) is not supported by this function");

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      double input = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, input))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*g)->tick(input));
      break;
    }
    /* Cubic-specific shaping controls(Cubic is presently the only bound
     * stk::Function subclass). */
    case METHOD_FUNCTION_SET_A1:
    case METHOD_FUNCTION_SET_A2:
    case METHOD_FUNCTION_SET_A3:
    case METHOD_FUNCTION_SET_GAIN:
    case METHOD_FUNCTION_SET_THRESHOLD: {
      double value = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, value))
        return JS_EXCEPTION;

      stk::Cubic* cubic;
      if(!(cubic = qjsx::require<stk::Cubic>(ctx, g->get(), "setA1/setA2/setA3/setGain/setThreshold needs a Cubic")))
        return JS_EXCEPTION;

      switch(magic) {
        case METHOD_FUNCTION_SET_A1: cubic->setA1(value); break;
        case METHOD_FUNCTION_SET_A2: cubic->setA2(value); break;
        case METHOD_FUNCTION_SET_A3: cubic->setA3(value); break;
        case METHOD_FUNCTION_SET_GAIN: cubic->setGain(value); break;
        case METHOD_FUNCTION_SET_THRESHOLD: cubic->setThreshold(value); break;
      }

      break;
    }
    /* BowTable and ReedTable: setOffset/setSlope; BowTable only: setMinOutput/setMaxOutput */
    case METHOD_FUNCTION_SET_OFFSET:
    case METHOD_FUNCTION_SET_SLOPE:
    case METHOD_FUNCTION_SET_MIN_OUTPUT:
    case METHOD_FUNCTION_SET_MAX_OUTPUT: {
      double value = 0;
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "argument required");
      if(qjsx::args_from(ctx, 0, argc, argv, value))
        return JS_EXCEPTION;

      if(magic == METHOD_FUNCTION_SET_OFFSET || magic == METHOD_FUNCTION_SET_SLOPE) {
        bool slope = magic == METHOD_FUNCTION_SET_SLOPE;

        if(!qjsx::dispatch<stk::BowTable, stk::ReedTable>(
               *g, [&](auto* p) { slope ? p->setSlope(value) : p->setOffset(value); }))
          return JS_ThrowTypeError(ctx, "setOffset/setSlope needs a BowTable or ReedTable");
        break;
      }

      stk::BowTable* bow;
      if(!(bow = qjsx::require<stk::BowTable>(ctx, g->get(), "setMinOutput/setMaxOutput needs a BowTable")))
        return JS_EXCEPTION;

      if(magic == METHOD_FUNCTION_SET_MIN_OUTPUT)
        bow->setMinOutput(value);
      else
        bow->setMaxOutput(value);
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkfunction_class = {
  .class_name = "Function",
  .finalizer = qjsx::finalize<StkFunctionPtr, js_stkfunction_class_id>,
};

static const JSCFunctionListEntry js_stkfunction_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_TICK),
  JS_CFUNC_MAGIC_DEF("setA1", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_A1),
  JS_CFUNC_MAGIC_DEF("setA2", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_A2),
  JS_CFUNC_MAGIC_DEF("setA3", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_A3),
  JS_CFUNC_MAGIC_DEF("setGain", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_GAIN),
  JS_CFUNC_MAGIC_DEF("setThreshold", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_THRESHOLD),
  JS_CFUNC_MAGIC_DEF("setOffset", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_OFFSET),
  JS_CFUNC_MAGIC_DEF("setSlope", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_SLOPE),
  JS_CFUNC_MAGIC_DEF("setMinOutput", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_MIN_OUTPUT),
  JS_CFUNC_MAGIC_DEF("setMaxOutput", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_MAX_OUTPUT),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Function", JS_PROP_CONFIGURABLE),
};

/* ============================================================ */
/* stk::Voicer -- polyphony over a set of instruments             */
/* ============================================================ */

/* stk::Voicer keeps raw pointers to its instruments and never deletes them,
 * so the object holds a reference to each one as well; `held` comes first
 * so it is destroyed after the voicer. */
struct StkVoicerState {
  std::vector<StkInstrmntPtr> held;
  stk::Voicer voicer;

  explicit StkVoicerState(double decayTime) : voicer(decayTime) {}
};

typedef std::shared_ptr<StkVoicerState> StkVoicerPtr;

/* js_stkvoicer_instrument: the instrument behind a JS value.
 *
 *   JSContext*    ctx  context, for the exception
 *   JSValueConst  v    a Clarinet, Moog, FM voice, ... (any stk::Instrmnt)
 *
 *   returns  the instrument, or null with a TypeError thrown
 */
static StkInstrmntPtr
js_stkvoicer_instrument(JSContext* ctx, JSValueConst v) {
  if(StkInstrmntPtr* i = static_cast<StkInstrmntPtr*>(JS_GetOpaque(v, js_stkinstrmnt_class_id)))
    return *i;

  if(StkFMPtr* f = static_cast<StkFMPtr*>(JS_GetOpaque(v, js_stkfm_class_id)))
    return *f;

  JS_ThrowTypeError(ctx, "argument is not an instrument");
  return nullptr;
}

static JSValue
js_stkvoicer_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  StkVoicerPtr v;
  double decayTime = 0.2;

  if(qjsx::args(ctx, argc, argv, decayTime))
    return JS_EXCEPTION;

  try {
    v = std::make_shared<StkVoicerState>(decayTime);
  } catch(const std::exception& e) {
    return js_stk_throw(ctx, e);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkVoicerPtr>(ctx, new_target, js_stkvoicer_class_id, std::move(v))))
    return obj;

  js_set_tostringtag(ctx, obj, "Voicer");
  return obj;
}

enum {
  METHOD_VOICER_ADD_INSTRUMENT = 0,
  METHOD_VOICER_REMOVE_INSTRUMENT,
  METHOD_VOICER_NOTE_ON,
  METHOD_VOICER_NOTE_OFF,
  METHOD_VOICER_NOTE_OFF_TAG,
  METHOD_VOICER_SET_FREQUENCY,
  METHOD_VOICER_SET_FREQUENCY_TAG,
  METHOD_VOICER_PITCH_BEND,
  METHOD_VOICER_PITCH_BEND_TAG,
  METHOD_VOICER_CONTROL_CHANGE,
  METHOD_VOICER_CONTROL_CHANGE_TAG,
  METHOD_VOICER_SILENCE,
  METHOD_VOICER_TICK,
  METHOD_VOICER_LAST_OUT,
};

/* number of arguments each method needs, indexed by magic */
static const int stkvoicer_method_args[] = {
  1, 1, 2, 2, 2, 1, 2, 1, 2, 2, 3, 0, 0, 0,
};

static JSValue
js_stkvoicer_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkVoicerPtr* p;
  JSValue ret = JS_UNDEFINED;

  if(!(p = qjsx::self<StkVoicerPtr>(ctx, this_val, js_stkvoicer_class_id)))
    return JS_EXCEPTION;

  StkVoicerState& s = **p;
  stk::Voicer& v = s.voicer;

  if(argc < stkvoicer_method_args[magic])
    return JS_ThrowTypeError(ctx, "%d argument%s required", stkvoicer_method_args[magic], stkvoicer_method_args[magic] == 1 ? "" : "s");

  switch(magic) {
    case METHOD_VOICER_ADD_INSTRUMENT: {
      StkInstrmntPtr i;
      int32_t group = 0;

      if(!(i = js_stkvoicer_instrument(ctx, argv[0])))
        return JS_EXCEPTION;
      if(qjsx::args_from(ctx, 1, argc, argv, group))
        return JS_EXCEPTION;

      for(const StkInstrmntPtr& h : s.held)
        if(h == i)
          return JS_ThrowTypeError(ctx, "instrument already added");

      v.addInstrument(i.get(), group);
      s.held.push_back(std::move(i));
      break;
    }
    case METHOD_VOICER_REMOVE_INSTRUMENT: {
      StkInstrmntPtr i;

      if(!(i = js_stkvoicer_instrument(ctx, argv[0])))
        return JS_EXCEPTION;

      /* an instrument that is not held would only make stk print a warning */
      auto it = std::find(s.held.begin(), s.held.end(), i);

      if(it == s.held.end()) {
        ret = JS_FALSE;
        break;
      }

      v.removeInstrument(i.get());
      s.held.erase(it);
      ret = JS_TRUE;
      break;
    }
    case METHOD_VOICER_NOTE_ON:
    case METHOD_VOICER_NOTE_OFF: {
      double note = 0, amplitude = 0;
      int32_t group = 0;

      if(qjsx::args(ctx, argc, argv, note, amplitude, group))
        return JS_EXCEPTION;

      if(magic == METHOD_VOICER_NOTE_ON)
        ret = JS_NewInt64(ctx, v.noteOn(note, amplitude, group));
      else
        v.noteOff(note, amplitude, group);
      break;
    }
    case METHOD_VOICER_NOTE_OFF_TAG: {
      int64_t tag = 0;
      double amplitude = 0;

      if(qjsx::args(ctx, argc, argv, tag, amplitude))
        return JS_EXCEPTION;

      v.noteOff((long)tag, amplitude);
      break;
    }
    case METHOD_VOICER_SET_FREQUENCY:
    case METHOD_VOICER_PITCH_BEND: {
      double value = 0;
      int32_t group = 0;

      if(qjsx::args(ctx, argc, argv, value, group))
        return JS_EXCEPTION;

      if(magic == METHOD_VOICER_SET_FREQUENCY)
        v.setFrequency(value, group);
      else
        v.pitchBend(value, group);
      break;
    }
    case METHOD_VOICER_SET_FREQUENCY_TAG:
    case METHOD_VOICER_PITCH_BEND_TAG: {
      int64_t tag = 0;
      double value = 0;

      if(qjsx::args(ctx, argc, argv, tag, value))
        return JS_EXCEPTION;

      if(magic == METHOD_VOICER_SET_FREQUENCY_TAG)
        v.setFrequency((long)tag, value);
      else
        v.pitchBend((long)tag, value);
      break;
    }
    case METHOD_VOICER_CONTROL_CHANGE: {
      int32_t number = 0, group = 0;
      double value = 0;

      if(qjsx::args(ctx, argc, argv, number, value, group))
        return JS_EXCEPTION;

      v.controlChange(number, value, group);
      break;
    }
    case METHOD_VOICER_CONTROL_CHANGE_TAG: {
      int64_t tag = 0;
      int32_t number = 0;
      double value = 0;

      if(qjsx::args(ctx, argc, argv, tag, number, value))
        return JS_EXCEPTION;

      v.controlChange((long)tag, number, value);
      break;
    }
    case METHOD_VOICER_SILENCE: v.silence(); break;
    case METHOD_VOICER_TICK: {
      StkFramesPtr* a;
      uint32_t channel = 0;
      const uint32_t nch = v.channelsOut();

      if(argc > 0 && (a = frames_opaque(argv[0]))) {
        const uint32_t fch = (*a->get()).channels();

        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, fch, &channel))
          return JS_EXCEPTION;

        /* tick(frames) writes nch values per frame, from channel on */
        if(channel + nch > fch)
          return JS_ThrowRangeError(ctx, "frames has %u channel%s, tick needs %u from channel %u", fch, fch == 1 ? "" : "s", nch, channel);

        v.tick(*a->get(), channel);
        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, nch, &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, v.tick(channel));
      break;
    }
    case METHOD_VOICER_LAST_OUT: {
      uint32_t channel = 0;

      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, v.channelsOut(), &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, v.lastOut(channel));
      break;
    }
  }

  return ret;
}

enum {
  PROP_VOICER_CHANNELS_OUT = 0,
  PROP_VOICER_LAST_FRAME,
};

static JSValue
js_stkvoicer_get(JSContext* ctx, JSValueConst this_val, int magic) {
  StkVoicerPtr* p;
  JSValue ret = JS_UNDEFINED;

  if(!(p = qjsx::self<StkVoicerPtr>(ctx, this_val, js_stkvoicer_class_id)))
    return JS_EXCEPTION;

  stk::Voicer& v = (*p)->voicer;

  switch(magic) {
    case PROP_VOICER_CHANNELS_OUT: {
      ret = JS_NewUint32(ctx, v.channelsOut());
      break;
    }
    case PROP_VOICER_LAST_FRAME: {
      const stk::StkFrames& lf = v.lastFrame();
      ret = JS_NewArray(ctx);

      for(unsigned int c = 0; c < lf.channels(); c++)
        JS_SetPropertyUint32(ctx, ret, c, JS_NewFloat64(ctx, lf[c]));
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkvoicer_class = {
  .class_name = "Voicer",
  .finalizer = qjsx::finalize<StkVoicerPtr, js_stkvoicer_class_id>,
};

static const JSCFunctionListEntry js_stkvoicer_funcs[] = {
  JS_CFUNC_MAGIC_DEF("addInstrument", 1, guarded<js_stkvoicer_method>, METHOD_VOICER_ADD_INSTRUMENT),
  JS_CFUNC_MAGIC_DEF("removeInstrument", 1, guarded<js_stkvoicer_method>, METHOD_VOICER_REMOVE_INSTRUMENT),
  JS_CFUNC_MAGIC_DEF("noteOn", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_NOTE_ON),
  JS_CFUNC_MAGIC_DEF("noteOff", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_NOTE_OFF),
  JS_CFUNC_MAGIC_DEF("noteOffTag", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_NOTE_OFF_TAG),
  JS_CFUNC_MAGIC_DEF("setFrequency", 1, guarded<js_stkvoicer_method>, METHOD_VOICER_SET_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("setFrequencyTag", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_SET_FREQUENCY_TAG),
  JS_CFUNC_MAGIC_DEF("pitchBend", 1, guarded<js_stkvoicer_method>, METHOD_VOICER_PITCH_BEND),
  JS_CFUNC_MAGIC_DEF("pitchBendTag", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_PITCH_BEND_TAG),
  JS_CFUNC_MAGIC_DEF("controlChange", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_CONTROL_CHANGE),
  JS_CFUNC_MAGIC_DEF("controlChangeTag", 3, guarded<js_stkvoicer_method>, METHOD_VOICER_CONTROL_CHANGE_TAG),
  JS_CFUNC_MAGIC_DEF("silence", 0, guarded<js_stkvoicer_method>, METHOD_VOICER_SILENCE),
  JS_CFUNC_MAGIC_DEF("tick", 0, guarded<js_stkvoicer_method>, METHOD_VOICER_TICK),
  JS_CFUNC_MAGIC_DEF("lastOut", 0, guarded<js_stkvoicer_method>, METHOD_VOICER_LAST_OUT),
  JS_CGETSET_MAGIC_DEF("channelsOut", js_stkvoicer_get, 0, PROP_VOICER_CHANNELS_OUT),
  JS_CGETSET_MAGIC_DEF("lastFrame", js_stkvoicer_get, 0, PROP_VOICER_LAST_FRAME),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Voicer", JS_PROP_CONFIGURABLE),
};

/* TwinTDrum, Tr909BassDrum, the DRIVE_* enum and analog_drive() live in
 * analog-drums.hpp -- see that file for the DSP model notes. */
#include "analog-drums.hpp"

static JSValue
js_twintdrum_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  double frequency = 200.0;
  if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, frequency))
    return JS_EXCEPTION;

  StkInstrmntPtr i;

  try {
    i = std::make_shared<TwinTDrum>(frequency);
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkInstrmntPtr>(ctx, new_target, js_stkinstrmnt_class_id, std::move(i))))
    return obj;

  js_set_tostringtag(ctx, obj, "TwinTDrum");
  return obj;
}

enum {
  METHOD_TWINT_SET_FREQUENCY = 0,
  METHOD_TWINT_SET_DECAY,
  METHOD_TWINT_SET_DRIVE,
  METHOD_TWINT_SET_PITCH_DROP,
  METHOD_TWINT_SET_SECONDARY,
  METHOD_TWINT_SET_CLICK,
  METHOD_TWINT_STRIKE,
  METHOD_TWINT_RENDER,
};

static JSValue
js_twintdrum_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkInstrmntPtr* p;
  JSValue ret = JS_UNDEFINED;

  if(!(p = qjsx::self<StkInstrmntPtr>(ctx, this_val, js_stkinstrmnt_class_id)))
    return JS_EXCEPTION;

  TwinTDrum* d;
  if(!(d = qjsx::require<TwinTDrum>(ctx, p->get(), "not a TwinTDrum")))
    return JS_EXCEPTION;

  double a = 0, b = 0;
  if(qjsx::args_from(ctx, 0, argc, argv, a, b))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_TWINT_SET_FREQUENCY: d->setFrequency(a); break;
    case METHOD_TWINT_SET_DECAY: d->setDecay(a); break;
    case METHOD_TWINT_SET_DRIVE: d->setDrive(a, argc > 1 ? (int)b : DRIVE_TANH); break;
    case METHOD_TWINT_SET_PITCH_DROP: d->setPitchDrop(a, argc > 1 ? b : 0.03); break;
    case METHOD_TWINT_SET_SECONDARY: d->setSecondary(a, argc > 1 ? b : 0.0); break;
    case METHOD_TWINT_SET_CLICK: d->setClick(a); break;
    case METHOD_TWINT_STRIKE: d->strike(argc > 0 ? a : 1.0); break;
    case METHOD_TWINT_RENDER: {
      if(a < 0 || a > 0x7fffffff)
        return JS_ThrowRangeError(ctx, "frame count out of range");
      uint32_t n = (uint32_t)a;
      double amp = argc > 1 ? b : 1.0;
      StkFramesPtr f = std::make_shared<stk::StkFrames>(n, 1);
      stk::StkFrames& fr = *f;
      d->strike(amp);
      for(uint32_t k = 0; k < n; k++)
        fr[k] = d->tick();
      ret = qjsx::wrap_proto<StkFramesPtr>(ctx, stkframes_proto, js_stkframes_class_id, std::move(f));
      break;
    }
  }

  return ret;
}

static const JSCFunctionListEntry js_twintdrum_funcs[] = {
  JS_CFUNC_MAGIC_DEF("setFrequency", 1, guarded<js_twintdrum_method>, METHOD_TWINT_SET_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("setDecay", 1, guarded<js_twintdrum_method>, METHOD_TWINT_SET_DECAY),
  JS_CFUNC_MAGIC_DEF("setDrive", 1, guarded<js_twintdrum_method>, METHOD_TWINT_SET_DRIVE),
  JS_CFUNC_MAGIC_DEF("setPitchDrop", 2, guarded<js_twintdrum_method>, METHOD_TWINT_SET_PITCH_DROP),
  JS_CFUNC_MAGIC_DEF("setSecondary", 2, guarded<js_twintdrum_method>, METHOD_TWINT_SET_SECONDARY),
  JS_CFUNC_MAGIC_DEF("setClick", 1, guarded<js_twintdrum_method>, METHOD_TWINT_SET_CLICK),
  JS_CFUNC_MAGIC_DEF("strike", 1, guarded<js_twintdrum_method>, METHOD_TWINT_STRIKE),
  JS_CFUNC_MAGIC_DEF("render", 2, guarded<js_twintdrum_method>, METHOD_TWINT_RENDER),
};

static JSValue
js_tr909bassdrum_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  StkInstrmntPtr i;

  try {
    i = std::make_shared<Tr909BassDrum>();
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkInstrmntPtr>(ctx, new_target, js_stkinstrmnt_class_id, std::move(i))))
    return obj;

  js_set_tostringtag(ctx, obj, "Tr909BassDrum");
  return obj;
}

static int
parse_drive_type(JSContext* ctx, JSValueConst v) {
  if(JS_IsUndefined(v))
    return DRIVE_TANH;

  const char* s;
  int type = DRIVE_TANH;

  if((s = JS_ToCString(ctx, v))) {
    if(!strcmp(s, "cubic"))
      type = DRIVE_CUBIC;
    else if(!strcmp(s, "fold"))
      type = DRIVE_FOLD;
    JS_FreeCString(ctx, s);
  }

  return type;
}

static bool
parse_curve_linear(JSContext* ctx, JSValueConst v) {
  if(JS_IsUndefined(v))
    return false;

  const char* s = JS_ToCString(ctx, v);
  bool linear = s && !strcmp(s, "linear");

  if(s)
    JS_FreeCString(ctx, s);

  return linear;
}

static int
parse_tr909_waveform(JSContext* ctx, JSValueConst v) {
  if(JS_IsUndefined(v))
    return TR909_WAVE_SINE;

  const char* s = JS_ToCString(ctx, v);
  int type = (s && !strcmp(s, "triangle")) ? TR909_WAVE_TRIANGLE : TR909_WAVE_SINE;

  if(s)
    JS_FreeCString(ctx, s);

  return type;
}

static int
parse_perc_filter_type(JSContext* ctx, JSValueConst v) {
  if(JS_IsUndefined(v))
    return PERC_FILTER_BANDPASS;

  const char* s;
  int type = PERC_FILTER_BANDPASS;

  if((s = JS_ToCString(ctx, v))) {
    if(!strcmp(s, "highpass"))
      type = PERC_FILTER_HIGHPASS;
    else if(!strcmp(s, "lowpass"))
      type = PERC_FILTER_LOWPASS;
    JS_FreeCString(ctx, s);
  }

  return type;
}

enum {
  METHOD_TR909_SET_PITCH_ENV = 0,
  METHOD_TR909_SET_PITCH_SPIKE,
  METHOD_TR909_SET_AMP_ENV,
  METHOD_TR909_SET_PUNCH,
  METHOD_TR909_SET_DRIVE,
  METHOD_TR909_SET_WAVEFORM,
  METHOD_TR909_SET_TONE,
  METHOD_TR909_SET_TONE_RESONANCE,
  METHOD_TR909_SET_CLICK,
  METHOD_TR909_SET_SUB,
  METHOD_TR909_SET_TUNE,
  METHOD_TR909_TRIGGER,
  METHOD_TR909_RENDER,
};

static JSValue
js_tr909bassdrum_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkInstrmntPtr* p;
  JSValue ret = JS_UNDEFINED;

  if(!(p = qjsx::self<StkInstrmntPtr>(ctx, this_val, js_stkinstrmnt_class_id)))
    return JS_EXCEPTION;

  Tr909BassDrum* d;
  if(!(d = qjsx::require<Tr909BassDrum>(ctx, p->get(), "not a Tr909BassDrum")))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_TR909_SET_PITCH_ENV: {
      double start = 0, end = 0, decay = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, start, end, decay))
        return JS_EXCEPTION;
      d->setPitchEnvelope(start, end, decay, argc > 3 ? parse_curve_linear(ctx, argv[3]) : false);
      break;
    }
    case METHOD_TR909_SET_PITCH_SPIKE: {
      double semitones = 0, time = 0.005;
      if(qjsx::args_from(ctx, 0, argc, argv, semitones))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, time))
        return JS_EXCEPTION;
      d->setPitchSpike(semitones, time);
      break;
    }
    case METHOD_TR909_SET_AMP_ENV: {
      double decay = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, decay))
        return JS_EXCEPTION;
      d->setAmpEnvelope(decay, argc > 1 ? parse_curve_linear(ctx, argv[1]) : false);
      break;
    }
    case METHOD_TR909_SET_PUNCH: {
      double amount = 0, time = 0.01;
      if(qjsx::args_from(ctx, 0, argc, argv, amount))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, time))
        return JS_EXCEPTION;
      d->setPunch(amount, time);
      break;
    }
    case METHOD_TR909_SET_DRIVE: {
      double amount = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, amount))
        return JS_EXCEPTION;
      d->setDrive(amount, argc > 1 ? parse_drive_type(ctx, argv[1]) : DRIVE_TANH);
      break;
    }
    case METHOD_TR909_SET_WAVEFORM: {
      d->setWaveform(parse_tr909_waveform(ctx, argv[0]));
      break;
    }
    case METHOD_TR909_SET_TONE: {
      double cutoff = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, cutoff))
        return JS_EXCEPTION;
      d->setTone(cutoff);
      break;
    }
    case METHOD_TR909_SET_TONE_RESONANCE: {
      double amount = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, amount))
        return JS_EXCEPTION;
      d->setToneResonance(amount);
      break;
    }
    case METHOD_TR909_SET_CLICK: {
      double level = 0, decay = 0.04;
      if(qjsx::args_from(ctx, 0, argc, argv, level))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, decay))
        return JS_EXCEPTION;
      d->setClick(level, decay);
      break;
    }
    case METHOD_TR909_SET_SUB: {
      double mix = 0, octave = 1.0;
      if(qjsx::args_from(ctx, 0, argc, argv, mix))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, octave))
        return JS_EXCEPTION;
      d->setSub(mix, octave);
      break;
    }
    case METHOD_TR909_SET_TUNE: {
      double t = 1.0;
      if(qjsx::args_from(ctx, 0, argc, argv, t))
        return JS_EXCEPTION;
      d->setTune(t);
      break;
    }
    case METHOD_TR909_TRIGGER: {
      double v = 1.0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, v))
        return JS_EXCEPTION;
      d->trigger(v);
      break;
    }
    case METHOD_TR909_RENDER: {
      uint32_t n = 0;
      double v = 1.0;
      if(argc < 1 || js_stk_count(ctx, argv[0], &n))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, v))
        return JS_EXCEPTION;

      StkFramesPtr f = std::make_shared<stk::StkFrames>(n, 1);
      stk::StkFrames& fr = *f;
      d->trigger(v);
      for(uint32_t k = 0; k < n; k++)
        fr[k] = d->tick();
      ret = qjsx::wrap_proto<StkFramesPtr>(ctx, stkframes_proto, js_stkframes_class_id, std::move(f));
      break;
    }
  }

  return ret;
}

static const JSCFunctionListEntry js_tr909bassdrum_funcs[] = {
  JS_CFUNC_MAGIC_DEF("setPitchEnvelope", 4, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_PITCH_ENV),
  JS_CFUNC_MAGIC_DEF("setPitchSpike", 2, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_PITCH_SPIKE),
  JS_CFUNC_MAGIC_DEF("setAmpEnvelope", 2, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_AMP_ENV),
  JS_CFUNC_MAGIC_DEF("setPunch", 2, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_PUNCH),
  JS_CFUNC_MAGIC_DEF("setDrive", 2, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_DRIVE),
  JS_CFUNC_MAGIC_DEF("setWaveform", 1, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_WAVEFORM),
  JS_CFUNC_MAGIC_DEF("setTone", 1, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_TONE),
  JS_CFUNC_MAGIC_DEF("setToneResonance", 1, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_TONE_RESONANCE),
  JS_CFUNC_MAGIC_DEF("setClick", 2, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_CLICK),
  JS_CFUNC_MAGIC_DEF("setSub", 2, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_SUB),
  JS_CFUNC_MAGIC_DEF("setTune", 1, guarded<js_tr909bassdrum_method>, METHOD_TR909_SET_TUNE),
  JS_CFUNC_MAGIC_DEF("trigger", 1, guarded<js_tr909bassdrum_method>, METHOD_TR909_TRIGGER),
  JS_CFUNC_MAGIC_DEF("render", 2, guarded<js_tr909bassdrum_method>, METHOD_TR909_RENDER),
};

static JSValue
js_tr909percussion_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  StkInstrmntPtr i;

  try {
    i = std::make_shared<Tr909Percussion>();
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkInstrmntPtr>(ctx, new_target, js_stkinstrmnt_class_id, std::move(i))))
    return obj;

  js_set_tostringtag(ctx, obj, "Tr909Percussion");
  return obj;
}

enum {
  METHOD_PERC_SET_TONE = 0,
  METHOD_PERC_SET_METALLIC,
  METHOD_PERC_SET_NOISE,
  METHOD_PERC_SET_NOISE_FILTER,
  METHOD_PERC_SET_CRUNCH,
  METHOD_PERC_SET_CLAP,
  METHOD_PERC_SET_TUNE,
  METHOD_PERC_TRIGGER,
  METHOD_PERC_RENDER,
};

static JSValue
js_tr909percussion_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkInstrmntPtr* p;
  JSValue ret = JS_UNDEFINED;

  if(!(p = qjsx::self<StkInstrmntPtr>(ctx, this_val, js_stkinstrmnt_class_id)))
    return JS_EXCEPTION;

  Tr909Percussion* d;
  if(!(d = qjsx::require<Tr909Percussion>(ctx, p->get(), "not a Tr909Percussion")))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_PERC_SET_TONE: {
      double freq1 = 0, freq2 = 0, mix = 0, decay = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, freq1, freq2, mix, decay))
        return JS_EXCEPTION;
      d->setTone(freq1, freq2, mix, decay);
      break;
    }
    case METHOD_PERC_SET_METALLIC: {
      double base = 0, mix = 0, decay = 0, brightness = 7000;
      if(qjsx::args_from(ctx, 0, argc, argv, base, mix, decay))
        return JS_EXCEPTION;
      if(argc > 3 && qjsx::args_from(ctx, 3, argc, argv, brightness))
        return JS_EXCEPTION;
      d->setMetallic(base, mix, decay, brightness);
      break;
    }
    case METHOD_PERC_SET_NOISE: {
      double mix = 0, decay = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, mix, decay))
        return JS_EXCEPTION;
      d->setNoise(mix, decay);
      break;
    }
    case METHOD_PERC_SET_NOISE_FILTER: {
      double cutoff = 0, q = 1.0;
      if(qjsx::args_from(ctx, 0, argc, argv, cutoff))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, q))
        return JS_EXCEPTION;
      d->setNoiseFilter(cutoff, q, argc > 2 ? parse_perc_filter_type(ctx, argv[2]) : PERC_FILTER_BANDPASS);
      break;
    }
    case METHOD_PERC_SET_CRUNCH: {
      double amount = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, amount))
        return JS_EXCEPTION;
      d->setCrunch(amount, argc > 1 ? parse_drive_type(ctx, argv[1]) : DRIVE_TANH);
      break;
    }
    case METHOD_PERC_SET_CLAP: {
      uint32_t hits = 1;
      double spacing = 0.01;
      if(qjsx::args_from(ctx, 0, argc, argv, hits))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, spacing))
        return JS_EXCEPTION;
      d->setClap((int)hits, spacing);
      break;
    }
    case METHOD_PERC_SET_TUNE: {
      double t = 1.0;
      if(qjsx::args_from(ctx, 0, argc, argv, t))
        return JS_EXCEPTION;
      d->setTune(t);
      break;
    }
    case METHOD_PERC_TRIGGER: {
      double v = 1.0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, v))
        return JS_EXCEPTION;
      d->trigger(v);
      break;
    }
    case METHOD_PERC_RENDER: {
      uint32_t n = 0;
      double v = 1.0;
      if(argc < 1 || js_stk_count(ctx, argv[0], &n))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, v))
        return JS_EXCEPTION;

      StkFramesPtr f = std::make_shared<stk::StkFrames>(n, 1);
      stk::StkFrames& fr = *f;
      d->trigger(v);
      for(uint32_t k = 0; k < n; k++)
        fr[k] = d->tick();
      ret = qjsx::wrap_proto<StkFramesPtr>(ctx, stkframes_proto, js_stkframes_class_id, std::move(f));
      break;
    }
  }

  return ret;
}

static const JSCFunctionListEntry js_tr909percussion_funcs[] = {
  JS_CFUNC_MAGIC_DEF("setTone", 4, guarded<js_tr909percussion_method>, METHOD_PERC_SET_TONE),
  JS_CFUNC_MAGIC_DEF("setMetallic", 3, guarded<js_tr909percussion_method>, METHOD_PERC_SET_METALLIC),
  JS_CFUNC_MAGIC_DEF("setNoise", 2, guarded<js_tr909percussion_method>, METHOD_PERC_SET_NOISE),
  JS_CFUNC_MAGIC_DEF("setNoiseFilter", 1, guarded<js_tr909percussion_method>, METHOD_PERC_SET_NOISE_FILTER),
  JS_CFUNC_MAGIC_DEF("setCrunch", 1, guarded<js_tr909percussion_method>, METHOD_PERC_SET_CRUNCH),
  JS_CFUNC_MAGIC_DEF("setClap", 1, guarded<js_tr909percussion_method>, METHOD_PERC_SET_CLAP),
  JS_CFUNC_MAGIC_DEF("setTune", 1, guarded<js_tr909percussion_method>, METHOD_PERC_SET_TUNE),
  JS_CFUNC_MAGIC_DEF("trigger", 1, guarded<js_tr909percussion_method>, METHOD_PERC_TRIGGER),
  JS_CFUNC_MAGIC_DEF("render", 2, guarded<js_tr909percussion_method>, METHOD_PERC_RENDER),
};

/* ============================================================ */
/* stk::WvIn -- RtWvIn, InetWvIn                           */
/* ============================================================ */

enum {
  INSTANCE_WVIN_RTWVIN = 0,
  INSTANCE_WVIN_INETWVIN,
  INSTANCE_WVIN_FILEWVIN,
};

static const qjsx::ctor_def stkwvin_ctors[] = {
  { "RtWvIn", 0, INSTANCE_WVIN_RTWVIN },
  { "InetWvIn", 0, INSTANCE_WVIN_INETWVIN },
  { "FileWvIn", 0, INSTANCE_WVIN_FILEWVIN },
};

/* options of FileWvIn/FileLoop after the file name; the defaults are stk's */
struct StkFileOpts {
  bool raw = false, normalize = true, int2float = true;
  uint32_t chunkThreshold = 1000000, chunkSize = 1024;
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
static int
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
static void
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

/* ============================================================ */
/* stk::MidiFileIn -- MidiFileIn                              */
/* ============================================================ */

static JSValue
js_midifilein_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  const char* fileName;
  if(!(fileName = JS_ToCString(ctx, argv[0])))
    return JS_EXCEPTION;

  stk::MidiFileIn* mf = nullptr;
  try {
    mf = new stk::MidiFileIn(fileName);
  } catch(const std::exception& e) {
    JS_FreeCString(ctx, fileName);
    return js_stk_throw(ctx, e);
  }
  JS_FreeCString(ctx, fileName);

  JSValue proto = JS_DupValue(ctx, midifilein_proto);
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, js_midifilein_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj)) {
    delete mf;
    return obj;
  }

  JS_SetOpaque(obj, mf);
  js_set_tostringtag(ctx, obj, "MidiFileIn");
  return obj;
}

enum {
  METHOD_MIDIFILE_REWIND_TRACK = 0,
  METHOD_MIDIFILE_GET_TICK_SECONDS,
  METHOD_MIDIFILE_GET_NEXT_EVENT,
  METHOD_MIDIFILE_GET_NEXT_MIDI_EVENT,
};

static JSValue
js_midifilein_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  stk::MidiFileIn* mf;
  JSValue ret = JS_UNDEFINED;

  if(!(mf = qjsx::self<stk::MidiFileIn>(ctx, this_val, js_midifilein_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_MIDIFILE_REWIND_TRACK: {
      uint32_t track = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, track))
        return JS_EXCEPTION;
      try {
        mf->rewindTrack(track);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      break;
    }
    case METHOD_MIDIFILE_GET_TICK_SECONDS: {
      uint32_t track = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, track))
        return JS_EXCEPTION;
      try {
        ret = JS_NewFloat64(ctx, mf->getTickSeconds(track));
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      break;
    }
    case METHOD_MIDIFILE_GET_NEXT_EVENT:
    case METHOD_MIDIFILE_GET_NEXT_MIDI_EVENT: {
      uint32_t track = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, track))
        return JS_EXCEPTION;

      std::vector<unsigned char> event;
      unsigned long deltaTime;
      try {
        deltaTime = magic == METHOD_MIDIFILE_GET_NEXT_EVENT ? mf->getNextEvent(&event, track)
                                                            : mf->getNextMidiEvent(&event, track);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }

      JSValue data = JS_NewArray(ctx);
      for(size_t i = 0; i < event.size(); i++)
        JS_SetPropertyUint32(ctx, data, i, JS_NewUint32(ctx, event[i]));

      JSValue obj = JS_NewObject(ctx);
      JS_SetPropertyStr(ctx, obj, "deltaTime", JS_NewInt64(ctx, deltaTime));
      JS_SetPropertyStr(ctx, obj, "data", data);
      ret = obj;
      break;
    }
  }

  return ret;
}

enum {
  PROP_MIDIFILE_FORMAT = 0,
  PROP_MIDIFILE_NUM_TRACKS,
  PROP_MIDIFILE_DIVISION,
};

static JSValue
js_midifilein_get(JSContext* ctx, JSValueConst this_val, int magic) {
  stk::MidiFileIn* mf;
  JSValue ret = JS_UNDEFINED;

  if(!(mf = qjsx::self<stk::MidiFileIn>(ctx, this_val, js_midifilein_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_MIDIFILE_FORMAT: ret = JS_NewInt32(ctx, mf->getFileFormat()); break;
    case PROP_MIDIFILE_NUM_TRACKS: ret = JS_NewUint32(ctx, mf->getNumberOfTracks()); break;
    case PROP_MIDIFILE_DIVISION: ret = JS_NewInt32(ctx, mf->getDivision()); break;
  }

  return ret;
}

static JSClassDef js_midifilein_class = {
  .class_name = "MidiFileIn",
  .finalizer = qjsx::finalize_delete<stk::MidiFileIn, js_midifilein_class_id>,
};

static const JSCFunctionListEntry js_midifilein_funcs[] = {
  JS_CFUNC_MAGIC_DEF("rewindTrack", 0, guarded<js_midifilein_method>, METHOD_MIDIFILE_REWIND_TRACK),
  JS_CFUNC_MAGIC_DEF("getTickSeconds", 0, guarded<js_midifilein_method>, METHOD_MIDIFILE_GET_TICK_SECONDS),
  JS_CFUNC_MAGIC_DEF("getNextEvent", 0, guarded<js_midifilein_method>, METHOD_MIDIFILE_GET_NEXT_EVENT),
  JS_CFUNC_MAGIC_DEF("getNextMidiEvent", 0, guarded<js_midifilein_method>, METHOD_MIDIFILE_GET_NEXT_MIDI_EVENT),
  JS_CGETSET_MAGIC_DEF("format", js_midifilein_get, 0, PROP_MIDIFILE_FORMAT),
  JS_CGETSET_MAGIC_DEF("numberOfTracks", js_midifilein_get, 0, PROP_MIDIFILE_NUM_TRACKS),
  JS_CGETSET_MAGIC_DEF("division", js_midifilein_get, 0, PROP_MIDIFILE_DIVISION),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "MidiFileIn", JS_PROP_CONFIGURABLE),
};

/* ============================================================ */
/* RtMidiIn / RtMidiOut -- RtMidiIn, RtMidiOut              */
/* NOTE: RtAudio.h/RtMidi.h declare their classes in the global   */
/* namespace, not inside namespace stk.                          */
/* ============================================================ */

static JSValue
js_rtmidiin_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  int32_t api = RtMidi::UNSPECIFIED;
  std::string clientName = "RtMidi Input Client";
  uint32_t queueSizeLimit = 100;

  if(qjsx::args_from(ctx, 0, argc, argv, api))
    return JS_EXCEPTION;
  if(argc > 1) {
    const char* s;
    if(!(s = JS_ToCString(ctx, argv[1])))
      return JS_EXCEPTION;
    clientName = s;
    JS_FreeCString(ctx, s);
  }
  if(argc > 2 && qjsx::args_from(ctx, 2, argc, argv, queueSizeLimit))
    return JS_EXCEPTION;

  RtMidiIn* r = nullptr;
  try {
    r = new RtMidiIn((RtMidi::Api)api, clientName, queueSizeLimit);
  } catch(const std::exception& e) {
    return js_stk_throw(ctx, e);
  }

  JSValue proto = JS_DupValue(ctx, rtmidiin_proto);
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, js_rtmidiin_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj)) {
    delete r;
    return obj;
  }

  JS_SetOpaque(obj, r);
  js_set_tostringtag(ctx, obj, "RtMidiIn");
  return obj;
}

enum {
  METHOD_RTMIDIIN_OPEN_PORT = 0,
  METHOD_RTMIDIIN_OPEN_VIRTUAL_PORT,
  METHOD_RTMIDIIN_CLOSE_PORT,
  METHOD_RTMIDIIN_IS_PORT_OPEN,
  METHOD_RTMIDIIN_GET_PORT_COUNT,
  METHOD_RTMIDIIN_GET_PORT_NAME,
  METHOD_RTMIDIIN_IGNORE_TYPES,
  METHOD_RTMIDIIN_GET_MESSAGE,
  METHOD_RTMIDIIN_GET_CURRENT_API,
};

static JSValue
js_rtmidiin_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  RtMidiIn* r;
  JSValue ret = JS_UNDEFINED;

  if(!(r = qjsx::self<RtMidiIn>(ctx, this_val, js_rtmidiin_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_RTMIDIIN_OPEN_PORT: {
      uint32_t portNumber = 0;
      std::string portName = "RtMidi Input";
      if(qjsx::args_from(ctx, 0, argc, argv, portNumber))
        return JS_EXCEPTION;
      if(argc > 1) {
        const char* s;
        if((s = JS_ToCString(ctx, argv[1]))) {
          portName = s;
          JS_FreeCString(ctx, s);
        }
      }
      try {
        r->openPort(portNumber, portName);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      break;
    }
    case METHOD_RTMIDIIN_OPEN_VIRTUAL_PORT: {
      std::string portName = "RtMidi Input";
      if(argc > 0) {
        const char* s;
        if((s = JS_ToCString(ctx, argv[0]))) {
          portName = s;
          JS_FreeCString(ctx, s);
        }
      }
      try {
        r->openVirtualPort(portName);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      break;
    }
    case METHOD_RTMIDIIN_CLOSE_PORT: {
      r->closePort();
      break;
    }
    case METHOD_RTMIDIIN_IS_PORT_OPEN: {
      ret = JS_NewBool(ctx, r->isPortOpen());
      break;
    }
    case METHOD_RTMIDIIN_GET_PORT_COUNT: {
      ret = JS_NewUint32(ctx, r->getPortCount());
      break;
    }
    case METHOD_RTMIDIIN_GET_PORT_NAME: {
      uint32_t portNumber = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, portNumber))
        return JS_EXCEPTION;
      std::string name;
      try {
        name = r->getPortName(portNumber);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      ret = JS_NewStringLen(ctx, name.c_str(), name.size());
      break;
    }
    case METHOD_RTMIDIIN_IGNORE_TYPES: {
      BOOL sysex = TRUE, time = TRUE, sense = TRUE;
      if(argc > 0)
        sysex = JS_ToBool(ctx, argv[0]);
      if(argc > 1)
        time = JS_ToBool(ctx, argv[1]);
      if(argc > 2)
        sense = JS_ToBool(ctx, argv[2]);
      r->ignoreTypes(sysex, time, sense);
      break;
    }
    case METHOD_RTMIDIIN_GET_MESSAGE: {
      std::vector<unsigned char> message;
      double timeStamp;
      try {
        timeStamp = r->getMessage(&message);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }

      JSValue data = JS_NewArray(ctx);
      for(size_t i = 0; i < message.size(); i++)
        JS_SetPropertyUint32(ctx, data, i, JS_NewUint32(ctx, message[i]));

      JSValue obj = JS_NewObject(ctx);
      JS_SetPropertyStr(ctx, obj, "timeStamp", JS_NewFloat64(ctx, timeStamp));
      JS_SetPropertyStr(ctx, obj, "data", data);
      ret = obj;
      break;
    }
    case METHOD_RTMIDIIN_GET_CURRENT_API: {
      ret = JS_NewInt32(ctx, r->getCurrentApi());
      break;
    }
  }

  return ret;
}

static JSClassDef js_rtmidiin_class = {
  .class_name = "RtMidiIn",
  .finalizer = qjsx::finalize_delete<RtMidiIn, js_rtmidiin_class_id>,
};

static const JSCFunctionListEntry js_rtmidiin_funcs[] = {
  JS_CFUNC_MAGIC_DEF("openPort", 0, guarded<js_rtmidiin_method>, METHOD_RTMIDIIN_OPEN_PORT),
  JS_CFUNC_MAGIC_DEF("openVirtualPort", 0, guarded<js_rtmidiin_method>, METHOD_RTMIDIIN_OPEN_VIRTUAL_PORT),
  JS_CFUNC_MAGIC_DEF("closePort", 0, guarded<js_rtmidiin_method>, METHOD_RTMIDIIN_CLOSE_PORT),
  JS_CFUNC_MAGIC_DEF("isPortOpen", 0, guarded<js_rtmidiin_method>, METHOD_RTMIDIIN_IS_PORT_OPEN),
  JS_CFUNC_MAGIC_DEF("getPortCount", 0, guarded<js_rtmidiin_method>, METHOD_RTMIDIIN_GET_PORT_COUNT),
  JS_CFUNC_MAGIC_DEF("getPortName", 0, guarded<js_rtmidiin_method>, METHOD_RTMIDIIN_GET_PORT_NAME),
  JS_CFUNC_MAGIC_DEF("ignoreTypes", 0, guarded<js_rtmidiin_method>, METHOD_RTMIDIIN_IGNORE_TYPES),
  JS_CFUNC_MAGIC_DEF("getMessage", 0, guarded<js_rtmidiin_method>, METHOD_RTMIDIIN_GET_MESSAGE),
  JS_CFUNC_MAGIC_DEF("getCurrentApi", 0, guarded<js_rtmidiin_method>, METHOD_RTMIDIIN_GET_CURRENT_API),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "RtMidiIn", JS_PROP_CONFIGURABLE),
};

static JSValue
js_rtmidiout_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  int32_t api = RtMidi::UNSPECIFIED;
  std::string clientName = "RtMidi Output Client";

  if(qjsx::args_from(ctx, 0, argc, argv, api))
    return JS_EXCEPTION;
  if(argc > 1) {
    const char* s;
    if((s = JS_ToCString(ctx, argv[1]))) {
      clientName = s;
      JS_FreeCString(ctx, s);
    }
  }

  RtMidiOut* r = nullptr;
  try {
    r = new RtMidiOut((RtMidi::Api)api, clientName);
  } catch(const std::exception& e) {
    return js_stk_throw(ctx, e);
  }

  JSValue proto = JS_DupValue(ctx, rtmidiout_proto);
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, js_rtmidiout_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj)) {
    delete r;
    return obj;
  }

  JS_SetOpaque(obj, r);
  js_set_tostringtag(ctx, obj, "RtMidiOut");
  return obj;
}

enum {
  METHOD_RTMIDIOUT_OPEN_PORT = 0,
  METHOD_RTMIDIOUT_OPEN_VIRTUAL_PORT,
  METHOD_RTMIDIOUT_CLOSE_PORT,
  METHOD_RTMIDIOUT_IS_PORT_OPEN,
  METHOD_RTMIDIOUT_GET_PORT_COUNT,
  METHOD_RTMIDIOUT_GET_PORT_NAME,
  METHOD_RTMIDIOUT_SEND_MESSAGE,
  METHOD_RTMIDIOUT_GET_CURRENT_API,
};

static JSValue
js_rtmidiout_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  RtMidiOut* r;
  JSValue ret = JS_UNDEFINED;

  if(!(r = qjsx::self<RtMidiOut>(ctx, this_val, js_rtmidiout_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_RTMIDIOUT_OPEN_PORT: {
      uint32_t portNumber = 0;
      std::string portName = "RtMidi Output";
      if(qjsx::args_from(ctx, 0, argc, argv, portNumber))
        return JS_EXCEPTION;
      if(argc > 1) {
        const char* s;
        if((s = JS_ToCString(ctx, argv[1]))) {
          portName = s;
          JS_FreeCString(ctx, s);
        }
      }
      try {
        r->openPort(portNumber, portName);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      break;
    }
    case METHOD_RTMIDIOUT_OPEN_VIRTUAL_PORT: {
      std::string portName = "RtMidi Output";
      if(argc > 0) {
        const char* s;
        if((s = JS_ToCString(ctx, argv[0]))) {
          portName = s;
          JS_FreeCString(ctx, s);
        }
      }
      try {
        r->openVirtualPort(portName);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      break;
    }
    case METHOD_RTMIDIOUT_CLOSE_PORT: {
      r->closePort();
      break;
    }
    case METHOD_RTMIDIOUT_IS_PORT_OPEN: {
      ret = JS_NewBool(ctx, r->isPortOpen());
      break;
    }
    case METHOD_RTMIDIOUT_GET_PORT_COUNT: {
      ret = JS_NewUint32(ctx, r->getPortCount());
      break;
    }
    case METHOD_RTMIDIOUT_GET_PORT_NAME: {
      uint32_t portNumber = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, portNumber))
        return JS_EXCEPTION;
      std::string name;
      try {
        name = r->getPortName(portNumber);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      ret = JS_NewStringLen(ctx, name.c_str(), name.size());
      break;
    }
    case METHOD_RTMIDIOUT_SEND_MESSAGE: {
      std::vector<unsigned char> message;
      if(argc < 1 || qjsx::read_array(ctx, argv[0], message))
        return JS_EXCEPTION;
      try {
        r->sendMessage(&message);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      break;
    }
    case METHOD_RTMIDIOUT_GET_CURRENT_API: {
      ret = JS_NewInt32(ctx, r->getCurrentApi());
      break;
    }
  }

  return ret;
}

static JSClassDef js_rtmidiout_class = {
  .class_name = "RtMidiOut",
  .finalizer = qjsx::finalize_delete<RtMidiOut, js_rtmidiout_class_id>,
};

static const JSCFunctionListEntry js_rtmidiout_funcs[] = {
  JS_CFUNC_MAGIC_DEF("openPort", 0, guarded<js_rtmidiout_method>, METHOD_RTMIDIOUT_OPEN_PORT),
  JS_CFUNC_MAGIC_DEF("openVirtualPort", 0, guarded<js_rtmidiout_method>, METHOD_RTMIDIOUT_OPEN_VIRTUAL_PORT),
  JS_CFUNC_MAGIC_DEF("closePort", 0, guarded<js_rtmidiout_method>, METHOD_RTMIDIOUT_CLOSE_PORT),
  JS_CFUNC_MAGIC_DEF("isPortOpen", 0, guarded<js_rtmidiout_method>, METHOD_RTMIDIOUT_IS_PORT_OPEN),
  JS_CFUNC_MAGIC_DEF("getPortCount", 0, guarded<js_rtmidiout_method>, METHOD_RTMIDIOUT_GET_PORT_COUNT),
  JS_CFUNC_MAGIC_DEF("getPortName", 0, guarded<js_rtmidiout_method>, METHOD_RTMIDIOUT_GET_PORT_NAME),
  JS_CFUNC_MAGIC_DEF("sendMessage", 1, guarded<js_rtmidiout_method>, METHOD_RTMIDIOUT_SEND_MESSAGE),
  JS_CFUNC_MAGIC_DEF("getCurrentApi", 0, guarded<js_rtmidiout_method>, METHOD_RTMIDIOUT_GET_CURRENT_API),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "RtMidiOut", JS_PROP_CONFIGURABLE),
};

/* ============================================================ */
/* RtAudio -- RtAudio                                         */
/* Device enumeration and stream lifecycle only: bridging         */
/* RtAudio's realtime audio callback into the JS engine would     */
/* mean calling back into QuickJS from RtAudio's own audio        */
/* thread, which is not safe(QuickJS is not thread-safe). Use    */
/* RtWvIn/RtWvOut for actual realtime audio I/O instead.    */
/* ============================================================ */

static JSValue
js_rtaudio_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  int32_t api = RtAudio::UNSPECIFIED;
  if(qjsx::args_from(ctx, 0, argc, argv, api))
    return JS_EXCEPTION;

  RtAudio* a = new RtAudio((RtAudio::Api)api);

  JSValue proto = JS_DupValue(ctx, rtaudio_proto);
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, js_rtaudio_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj)) {
    delete a;
    return obj;
  }

  JS_SetOpaque(obj, a);
  js_set_tostringtag(ctx, obj, "RtAudio");
  return obj;
}

enum {
  METHOD_RTAUDIO_GET_CURRENT_API = 0,
  METHOD_RTAUDIO_GET_DEVICE_COUNT,
  METHOD_RTAUDIO_GET_DEVICE_IDS,
  METHOD_RTAUDIO_GET_DEVICE_NAMES,
  METHOD_RTAUDIO_GET_DEVICE_INFO,
  METHOD_RTAUDIO_GET_DEFAULT_OUTPUT_DEVICE,
  METHOD_RTAUDIO_GET_DEFAULT_INPUT_DEVICE,
  METHOD_RTAUDIO_CLOSE_STREAM,
  METHOD_RTAUDIO_START_STREAM,
  METHOD_RTAUDIO_STOP_STREAM,
  METHOD_RTAUDIO_ABORT_STREAM,
  METHOD_RTAUDIO_GET_ERROR_TEXT,
  METHOD_RTAUDIO_IS_STREAM_OPEN,
  METHOD_RTAUDIO_IS_STREAM_RUNNING,
  METHOD_RTAUDIO_GET_STREAM_TIME,
  METHOD_RTAUDIO_SET_STREAM_TIME,
  METHOD_RTAUDIO_GET_STREAM_LATENCY,
  METHOD_RTAUDIO_GET_STREAM_SAMPLE_RATE,
  METHOD_RTAUDIO_SHOW_WARNINGS,
};

static JSValue
js_rtaudio_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  RtAudio* a;
  JSValue ret = JS_UNDEFINED;

  if(!(a = qjsx::self<RtAudio>(ctx, this_val, js_rtaudio_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_RTAUDIO_GET_CURRENT_API: {
      ret = JS_NewInt32(ctx, a->getCurrentApi());
      break;
    }
    case METHOD_RTAUDIO_GET_DEVICE_COUNT: {
      ret = JS_NewUint32(ctx, a->getDeviceCount());
      break;
    }
    case METHOD_RTAUDIO_GET_DEVICE_IDS: {
      std::vector<unsigned int> ids = a->getDeviceIds();
      JSValue arr = JS_NewArray(ctx);
      for(size_t i = 0; i < ids.size(); i++)
        JS_SetPropertyUint32(ctx, arr, i, JS_NewUint32(ctx, ids[i]));
      ret = arr;
      break;
    }
    case METHOD_RTAUDIO_GET_DEVICE_NAMES: {
      std::vector<std::string> names = a->getDeviceNames();
      JSValue arr = JS_NewArray(ctx);
      for(size_t i = 0; i < names.size(); i++)
        JS_SetPropertyUint32(ctx, arr, i, JS_NewStringLen(ctx, names[i].c_str(), names[i].size()));
      ret = arr;
      break;
    }
    case METHOD_RTAUDIO_GET_DEVICE_INFO: {
      uint32_t deviceId = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, deviceId))
        return JS_EXCEPTION;
      RtAudio::DeviceInfo info = a->getDeviceInfo(deviceId);

      JSValue obj = JS_NewObject(ctx);
      JS_SetPropertyStr(ctx, obj, "id", JS_NewUint32(ctx, info.ID));
      JS_SetPropertyStr(ctx, obj, "name", JS_NewStringLen(ctx, info.name.c_str(), info.name.size()));
      JS_SetPropertyStr(ctx, obj, "outputChannels", JS_NewUint32(ctx, info.outputChannels));
      JS_SetPropertyStr(ctx, obj, "inputChannels", JS_NewUint32(ctx, info.inputChannels));
      JS_SetPropertyStr(ctx, obj, "duplexChannels", JS_NewUint32(ctx, info.duplexChannels));
      JS_SetPropertyStr(ctx, obj, "isDefaultOutput", JS_NewBool(ctx, info.isDefaultOutput));
      JS_SetPropertyStr(ctx, obj, "isDefaultInput", JS_NewBool(ctx, info.isDefaultInput));

      JSValue rates = JS_NewArray(ctx);
      for(size_t i = 0; i < info.sampleRates.size(); i++)
        JS_SetPropertyUint32(ctx, rates, i, JS_NewUint32(ctx, info.sampleRates[i]));
      JS_SetPropertyStr(ctx, obj, "sampleRates", rates);

      JS_SetPropertyStr(ctx, obj, "currentSampleRate", JS_NewUint32(ctx, info.currentSampleRate));
      JS_SetPropertyStr(ctx, obj, "preferredSampleRate", JS_NewUint32(ctx, info.preferredSampleRate));
      JS_SetPropertyStr(ctx, obj, "nativeFormats", JS_NewUint32(ctx, info.nativeFormats));
      ret = obj;
      break;
    }
    case METHOD_RTAUDIO_GET_DEFAULT_OUTPUT_DEVICE: {
      ret = JS_NewUint32(ctx, a->getDefaultOutputDevice());
      break;
    }
    case METHOD_RTAUDIO_GET_DEFAULT_INPUT_DEVICE: {
      ret = JS_NewUint32(ctx, a->getDefaultInputDevice());
      break;
    }
    case METHOD_RTAUDIO_CLOSE_STREAM: {
      a->closeStream();
      break;
    }
    case METHOD_RTAUDIO_START_STREAM: {
      ret = JS_NewInt32(ctx, a->startStream());
      break;
    }
    case METHOD_RTAUDIO_STOP_STREAM: {
      ret = JS_NewInt32(ctx, a->stopStream());
      break;
    }
    case METHOD_RTAUDIO_ABORT_STREAM: {
      ret = JS_NewInt32(ctx, a->abortStream());
      break;
    }
    case METHOD_RTAUDIO_GET_ERROR_TEXT: {
      std::string text = a->getErrorText();
      ret = JS_NewStringLen(ctx, text.c_str(), text.size());
      break;
    }
    case METHOD_RTAUDIO_IS_STREAM_OPEN: {
      ret = JS_NewBool(ctx, a->isStreamOpen());
      break;
    }
    case METHOD_RTAUDIO_IS_STREAM_RUNNING: {
      ret = JS_NewBool(ctx, a->isStreamRunning());
      break;
    }
    case METHOD_RTAUDIO_GET_STREAM_TIME: {
      ret = JS_NewFloat64(ctx, a->getStreamTime());
      break;
    }
    case METHOD_RTAUDIO_SET_STREAM_TIME: {
      double t = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, t))
        return JS_EXCEPTION;
      a->setStreamTime(t);
      break;
    }
    case METHOD_RTAUDIO_GET_STREAM_LATENCY: {
      ret = JS_NewInt64(ctx, a->getStreamLatency());
      break;
    }
    case METHOD_RTAUDIO_GET_STREAM_SAMPLE_RATE: {
      ret = JS_NewUint32(ctx, a->getStreamSampleRate());
      break;
    }
    case METHOD_RTAUDIO_SHOW_WARNINGS: {
      BOOL value = TRUE;
      if(argc > 0)
        value = JS_ToBool(ctx, argv[0]);
      a->showWarnings(value);
      break;
    }
  }

  return ret;
}

static JSClassDef js_rtaudio_class = {
  .class_name = "RtAudio",
  .finalizer = qjsx::finalize_delete<RtAudio, js_rtaudio_class_id>,
};

static const JSCFunctionListEntry js_rtaudio_funcs[] = {
  JS_CFUNC_MAGIC_DEF("getCurrentApi", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_CURRENT_API),
  JS_CFUNC_MAGIC_DEF("getDeviceCount", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEVICE_COUNT),
  JS_CFUNC_MAGIC_DEF("getDeviceIds", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEVICE_IDS),
  JS_CFUNC_MAGIC_DEF("getDeviceNames", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEVICE_NAMES),
  JS_CFUNC_MAGIC_DEF("getDeviceInfo", 1, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEVICE_INFO),
  JS_CFUNC_MAGIC_DEF("getDefaultOutputDevice", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEFAULT_OUTPUT_DEVICE),
  JS_CFUNC_MAGIC_DEF("getDefaultInputDevice", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_DEFAULT_INPUT_DEVICE),
  JS_CFUNC_MAGIC_DEF("closeStream", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_CLOSE_STREAM),
  JS_CFUNC_MAGIC_DEF("startStream", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_START_STREAM),
  JS_CFUNC_MAGIC_DEF("stopStream", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_STOP_STREAM),
  JS_CFUNC_MAGIC_DEF("abortStream", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_ABORT_STREAM),
  JS_CFUNC_MAGIC_DEF("getErrorText", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_ERROR_TEXT),
  JS_CFUNC_MAGIC_DEF("isStreamOpen", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_IS_STREAM_OPEN),
  JS_CFUNC_MAGIC_DEF("isStreamRunning", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_IS_STREAM_RUNNING),
  JS_CFUNC_MAGIC_DEF("getStreamTime", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_STREAM_TIME),
  JS_CFUNC_MAGIC_DEF("setStreamTime", 1, guarded<js_rtaudio_method>, METHOD_RTAUDIO_SET_STREAM_TIME),
  JS_CFUNC_MAGIC_DEF("getStreamLatency", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_STREAM_LATENCY),
  JS_CFUNC_MAGIC_DEF("getStreamSampleRate", 0, guarded<js_rtaudio_method>, METHOD_RTAUDIO_GET_STREAM_SAMPLE_RATE),
  JS_CFUNC_MAGIC_DEF("showWarnings", 1, guarded<js_rtaudio_method>, METHOD_RTAUDIO_SHOW_WARNINGS),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "RtAudio", JS_PROP_CONFIGURABLE),
};

int
js_stk_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_stk_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stk_class_id, &js_stk_class);

  stk_ctor = JS_NewObject(ctx); // JS_NewCFunction2(ctx, js_stk_constructor,
                                // "Stk", 1, JS_CFUNC_constructor, 0);
  JS_SetPropertyFunctionList(ctx, stk_ctor, js_stk_static_funcs, countof(js_stk_static_funcs));
  stk_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stk_proto, js_stk_funcs, countof(js_stk_funcs));

  JS_SetClassProto(ctx, js_stk_class_id, stk_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_stkframes_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkframes_class_id, &js_stkframes_class);

  stkframes_ctor = JS_NewCFunction2(ctx, js_stkframes_constructor, "StkFrames", 1, JS_CFUNC_constructor, 0);
  stkframes_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkframes_proto, js_stkframes_funcs, countof(js_stkframes_funcs));

  JS_SetClassProto(ctx, js_stkframes_class_id, stkframes_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_stkfilter_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkfilter_class_id, &js_stkfilter_class);

  stkfilter_ctor = JS_NewObject(ctx); // JS_NewCFunction2(ctx, js_stkfilter_constructor,
                                      // "Generator", 1, JS_CFUNC_constructor, 0);
  stkfilter_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkfilter_proto, js_stkfilter_funcs, countof(js_stkfilter_funcs));

  JS_SetClassProto(ctx, js_stkfilter_class_id, stkfilter_proto);

  JSValue ctor;

  if(m)
    qjsx::bind_ctors(ctx, m, js_stkfilter_constructor, stkfilter_proto, stkfilter_ctors);

  JS_NewClassID(JS_GetRuntime(ctx), &js_stkgenerator_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkgenerator_class_id, &js_stkgenerator_class);

  stkgenerator_ctor = JS_NewObject(ctx); // JS_NewCFunction2(ctx, js_stkgenerator_constructor,
                                         // "Filter", 1, JS_CFUNC_constructor, 0);
  stkgenerator_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkgenerator_proto, js_stkgenerator_funcs, countof(js_stkgenerator_funcs));

  JS_SetClassProto(ctx, js_stkgenerator_class_id, stkgenerator_proto);

  if(m)
    qjsx::bind_ctors(ctx, m, js_stkgenerator_constructor, stkgenerator_proto, stkgenerator_ctors);

  JS_NewClassID(JS_GetRuntime(ctx), &js_stkeffect_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkeffect_class_id, &js_stkeffect_class);

  stkeffect_ctor = JS_NewObject(ctx); // JS_NewCFunction2(ctx, js_stkeffect_constructor,
                                      // "Generator", 1, JS_CFUNC_constructor, 0);
  stkeffect_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkeffect_proto, js_stkeffect_funcs, countof(js_stkeffect_funcs));

  JS_SetClassProto(ctx, js_stkeffect_class_id, stkeffect_proto);

  if(m) {
    qjsx::bind_ctors(ctx, m, js_stkeffect_constructor, stkeffect_proto, stkeffect_ctors);

    JS_SetModuleExport(ctx, m, "Effect", stkeffect_ctor);
  }

  JS_NewClassID(JS_GetRuntime(ctx), &js_stkfm_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkfm_class_id, &js_stkfm_class);

  stkfm_ctor = JS_NewObject(ctx);
  stkfm_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkfm_proto, js_stkfm_funcs, countof(js_stkfm_funcs));

  JS_SetClassProto(ctx, js_stkfm_class_id, stkfm_proto);

  if(m) {
    qjsx::bind_ctors(ctx, m, js_stkfm_constructor, stkfm_proto, stkfm_ctors);

    JS_SetModuleExport(ctx, m, "FM", stkfm_ctor);
  }

  JS_NewClassID(JS_GetRuntime(ctx), &js_stkguitar_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkguitar_class_id, &js_stkguitar_class);

  stkguitar_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, stkguitar_proto, js_stkguitar_funcs, countof(js_stkguitar_funcs));
  JS_SetClassProto(ctx, js_stkguitar_class_id, stkguitar_proto);

  if(m) {
    stkguitar_ctor = JS_NewCFunctionMagic(ctx, js_stkguitar_constructor, "Guitar", 0, JS_CFUNC_constructor_magic, INSTANCE_GUITAR);
    JS_DefinePropertyValueStr(ctx, stkguitar_ctor, "prototype", JS_DupValue(ctx, stkguitar_proto), 0);
    JS_SetModuleExport(ctx, m, "Guitar", stkguitar_ctor);
  }

  JS_NewClassID(JS_GetRuntime(ctx), &js_stktwang_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stktwang_class_id, &js_stktwang_class);

  stktwang_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, stktwang_proto, js_stktwang_funcs, countof(js_stktwang_funcs));
  JS_SetClassProto(ctx, js_stktwang_class_id, stktwang_proto);

  if(m) {
    stktwang_ctor = JS_NewCFunctionMagic(ctx, js_stktwang_constructor, "Twang", 0, JS_CFUNC_constructor_magic, INSTANCE_TWANG);
    JS_DefinePropertyValueStr(ctx, stktwang_ctor, "prototype", JS_DupValue(ctx, stktwang_proto), 0);
    JS_SetModuleExport(ctx, m, "Twang", stktwang_ctor);
  }

  JS_NewClassID(JS_GetRuntime(ctx), &js_stkinstrmnt_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkinstrmnt_class_id, &js_stkinstrmnt_class);

  stkinstrmnt_ctor = JS_NewObject(ctx); // JS_NewCFunction2(ctx, js_stkinstrmnt_constructor,
                                        // "Generator", 1, JS_CFUNC_constructor, 0);
  stkinstrmnt_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkinstrmnt_proto, js_stkinstrmnt_funcs, countof(js_stkinstrmnt_funcs));

  JS_SetClassProto(ctx, js_stkinstrmnt_class_id, stkinstrmnt_proto);

  if(m) {
    qjsx::bind_ctors(ctx, m, js_stkinstrmnt_constructor, stkinstrmnt_proto, stkinstrmnt_ctors);

    JS_SetModuleExport(ctx, m, "Stk", stk_ctor);
    JS_SetModuleExport(ctx, m, "StkFrames", stkframes_ctor);
    JS_SetModuleExport(ctx, m, "Generator", stkgenerator_ctor);
    JS_SetModuleExport(ctx, m, "Filter", stkfilter_ctor);
  }

  /* TwinTDrum, Tr909BassDrum and Tr909Percussion are ordinary stk::Instrmnt
   * subclasses, so they share js_stkinstrmnt_class_id/finalizer above;
   * only their own prototype(chained onto stkinstrmnt_proto) differs,
   * carrying their extra controls. */
  twintdrum_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, twintdrum_proto, stkinstrmnt_proto);
  JS_SetPropertyFunctionList(ctx, twintdrum_proto, js_twintdrum_funcs, countof(js_twintdrum_funcs));

  tr909bassdrum_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, tr909bassdrum_proto, stkinstrmnt_proto);
  JS_SetPropertyFunctionList(ctx, tr909bassdrum_proto, js_tr909bassdrum_funcs, countof(js_tr909bassdrum_funcs));

  tr909percussion_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, tr909percussion_proto, stkinstrmnt_proto);
  JS_SetPropertyFunctionList(ctx, tr909percussion_proto, js_tr909percussion_funcs, countof(js_tr909percussion_funcs));

  if(m) {
    ctor = JS_NewCFunction2(ctx, js_twintdrum_constructor, "TwinTDrum", 1, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, twintdrum_proto);
    JS_SetModuleExport(ctx, m, "TwinTDrum", ctor);

    ctor = JS_NewCFunction2(ctx, js_tr909bassdrum_constructor, "Tr909BassDrum", 0, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, tr909bassdrum_proto);
    JS_SetModuleExport(ctx, m, "Tr909BassDrum", ctor);

    ctor = JS_NewCFunction2(ctx, js_tr909percussion_constructor, "Tr909Percussion", 0, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, tr909percussion_proto);
    JS_SetModuleExport(ctx, m, "Tr909Percussion", ctor);
  }

  JS_NewClassID(JS_GetRuntime(ctx), &js_stkfunction_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkfunction_class_id, &js_stkfunction_class);

  stkfunction_ctor = JS_NewObject(ctx);
  stkfunction_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkfunction_proto, js_stkfunction_funcs, countof(js_stkfunction_funcs));

  JS_SetClassProto(ctx, js_stkfunction_class_id, stkfunction_proto);

  if(m) {
    qjsx::bind_ctors(ctx, m, js_stkfunction_constructor, stkfunction_proto, stkfunction_ctors);
    JS_SetModuleExport(ctx, m, "Function", stkfunction_ctor);
  }

  /* stk::WvIn(RtWvIn, InetWvIn) */
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkwvin_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkwvin_class_id, &js_stkwvin_class);

  stkwvin_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, stkwvin_proto, js_stkwvin_funcs, countof(js_stkwvin_funcs));
  JS_SetClassProto(ctx, js_stkwvin_class_id, stkwvin_proto);

  rtwvin_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, rtwvin_proto, stkwvin_proto);
  JS_SetPropertyFunctionList(ctx, rtwvin_proto, js_rtwvin_funcs, countof(js_rtwvin_funcs));

  inetwvin_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, inetwvin_proto, stkwvin_proto);
  JS_SetPropertyFunctionList(ctx, inetwvin_proto, js_inetwvin_funcs, countof(js_inetwvin_funcs));

  filewvin_proto = JS_NewObject(ctx);
  JS_SetPrototype(ctx, filewvin_proto, stkwvin_proto);
  JS_SetPropertyFunctionList(ctx, filewvin_proto, js_filewvin_funcs, countof(js_filewvin_funcs));

  if(m) {
    js_stk_bind_ctor(ctx, m, js_stkwvin_constructor, rtwvin_proto, stkwvin_ctors[INSTANCE_WVIN_RTWVIN]);
    js_stk_bind_ctor(ctx, m, js_stkwvin_constructor, inetwvin_proto, stkwvin_ctors[INSTANCE_WVIN_INETWVIN]);
    js_stk_bind_ctor(ctx, m, js_stkwvin_constructor, filewvin_proto, stkwvin_ctors[INSTANCE_WVIN_FILEWVIN]);
  }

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

  /* stk::Voicer */
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkvoicer_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkvoicer_class_id, &js_stkvoicer_class);

  stkvoicer_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, stkvoicer_proto, js_stkvoicer_funcs, countof(js_stkvoicer_funcs));
  JS_SetClassProto(ctx, js_stkvoicer_class_id, stkvoicer_proto);

  if(m) {
    ctor = JS_NewCFunction2(ctx, js_stkvoicer_constructor, "Voicer", 0, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, stkvoicer_proto);
    JS_SetModuleExport(ctx, m, "Voicer", ctor);
  }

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

  /* stk::MidiFileIn */
  JS_NewClassID(JS_GetRuntime(ctx), &js_midifilein_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_midifilein_class_id, &js_midifilein_class);

  midifilein_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, midifilein_proto, js_midifilein_funcs, countof(js_midifilein_funcs));
  JS_SetClassProto(ctx, js_midifilein_class_id, midifilein_proto);

  if(m) {
    ctor = JS_NewCFunction2(ctx, js_midifilein_constructor, "MidiFileIn", 1, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, midifilein_proto);
    JS_SetModuleExport(ctx, m, "MidiFileIn", ctor);
  }

  /* RtMidiIn / RtMidiOut */
  JS_NewClassID(JS_GetRuntime(ctx), &js_rtmidiin_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_rtmidiin_class_id, &js_rtmidiin_class);

  rtmidiin_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, rtmidiin_proto, js_rtmidiin_funcs, countof(js_rtmidiin_funcs));
  JS_SetClassProto(ctx, js_rtmidiin_class_id, rtmidiin_proto);

  JS_NewClassID(JS_GetRuntime(ctx), &js_rtmidiout_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_rtmidiout_class_id, &js_rtmidiout_class);

  rtmidiout_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, rtmidiout_proto, js_rtmidiout_funcs, countof(js_rtmidiout_funcs));
  JS_SetClassProto(ctx, js_rtmidiout_class_id, rtmidiout_proto);

  if(m) {
    ctor = JS_NewCFunction2(ctx, js_rtmidiin_constructor, "RtMidiIn", 0, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, rtmidiin_proto);
    JS_SetModuleExport(ctx, m, "RtMidiIn", ctor);

    ctor = JS_NewCFunction2(ctx, js_rtmidiout_constructor, "RtMidiOut", 0, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, rtmidiout_proto);
    JS_SetModuleExport(ctx, m, "RtMidiOut", ctor);
  }

  /* RtAudio */
  JS_NewClassID(JS_GetRuntime(ctx), &js_rtaudio_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_rtaudio_class_id, &js_rtaudio_class);

  rtaudio_ctor = JS_NewObject(ctx);
  rtaudio_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, rtaudio_proto, js_rtaudio_funcs, countof(js_rtaudio_funcs));
  JS_SetClassProto(ctx, js_rtaudio_class_id, rtaudio_proto);

  if(m) {
    ctor = JS_NewCFunction2(ctx, js_rtaudio_constructor, "RtAudio", 0, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, rtaudio_proto);
    JS_SetModuleExport(ctx, m, "RtAudio", ctor);
  }

  return 0;
}

extern "C" VISIBLE void
js_stk_add_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, stkfilter_ctors);
  qjsx::declare_ctors(ctx, m, stkgenerator_ctors);
  qjsx::declare_ctors(ctx, m, stkinstrmnt_ctors);
  qjsx::declare_ctors(ctx, m, stkeffect_ctors);
  qjsx::declare_ctors(ctx, m, stkfm_ctors);
  qjsx::declare_ctors(ctx, m, stkwvin_ctors);
  qjsx::declare_ctors(ctx, m, stkwvout_ctors);
  qjsx::declare_ctors(ctx, m, stkfunction_ctors);

  JS_AddModuleExport(ctx, m, "FileLoop");
  JS_AddModuleExport(ctx, m, "Voicer");
  JS_AddModuleExport(ctx, m, "Effect");
  JS_AddModuleExport(ctx, m, "Guitar");
  JS_AddModuleExport(ctx, m, "Twang");
  JS_AddModuleExport(ctx, m, "FM");
  JS_AddModuleExport(ctx, m, "TwinTDrum");
  JS_AddModuleExport(ctx, m, "Tr909BassDrum");
  JS_AddModuleExport(ctx, m, "Tr909Percussion");
  JS_AddModuleExport(ctx, m, "Function");
  JS_AddModuleExport(ctx, m, "Stk");
  JS_AddModuleExport(ctx, m, "StkFrames");
  JS_AddModuleExport(ctx, m, "Generator");
  JS_AddModuleExport(ctx, m, "Filter");
  JS_AddModuleExport(ctx, m, "MidiFileIn");
  JS_AddModuleExport(ctx, m, "RtMidiIn");
  JS_AddModuleExport(ctx, m, "RtMidiOut");
  JS_AddModuleExport(ctx, m, "RtAudio");
}

#ifdef JS_SHARED_LIBRARY
#define JS_INIT_MODULE js_init_module
#else
#define JS_INIT_MODULE js_init_module_stk
#endif

extern "C" VISIBLE JSModuleDef*
JS_INIT_MODULE(JSContext* ctx, const char* module_name) {
  JSModuleDef* m;

  if((m = JS_NewCModule(ctx, module_name, js_stk_init))) {
#ifdef USE_STK
    js_stk_add_exports(ctx, m);
#endif
  }

  return m;
}
