/* the PaStream class */
#include "common.h"

static JSClassID js_pastream_class_id;

/* Opened with a NULL stream callback(blocking I/O) so JS is only ever
 * invoked from the interpreter thread, driving the stream via read()/
 * write() -- calling back into QuickJS from PortAudio's own realtime
 * audio thread would not be thread-safe. */
typedef struct {
  PaStream* stream;
  int32_t numInputChannels;
  int32_t numOutputChannels;
  PaSampleFormat sampleFormat;
} JSPaStream;

static uint8_t*
js_pastream_get_buffer(JSContext* ctx, JSValueConst val, size_t* plen, TypedArrayKind* pkind) {
  size_t byte_offset = 0, byte_length = 0, bytes_per_element = 0;
  JSValue buf = JS_GetTypedArrayBuffer(ctx, val, &byte_offset, &byte_length, &bytes_per_element);

  if(!JS_IsException(buf)) {
    size_t ab_size = 0;
    uint8_t* ab_data = JS_GetArrayBuffer(ctx, &ab_size, buf);
    JS_FreeValue(ctx, buf);
    if(!ab_data)
      return NULL;
    *plen = byte_length;
    if(pkind)
      *pkind = js_typedarray_kind_from_bpe(bytes_per_element);
    return ab_data + byte_offset;
  }

  /* a plain ArrayBuffer has no element kind */
  if(pkind)
    *pkind = TYPEDARRAY_NONE;
  return JS_GetArrayBuffer(ctx, plen, val);
}

/* Maps a PortAudio PaSampleFormat to the TypedArrayKind a caller should pass
 * to .read()/.write() for that stream. paCustomFormat and paNonInterleaved
 * have no single element kind; a stream opened with them rejects every
 * TypedArray (only a plain ArrayBuffer is accepted). */
static TypedArrayKind
js_pastream_format_kind(PaSampleFormat format) {
  switch(format) {
    case paFloat32: return TYPEDARRAY_FLOAT32;
    case paInt32:   return TYPEDARRAY_INT32;
    case paInt16:   return TYPEDARRAY_INT16;
    case paInt8:    return TYPEDARRAY_INT8;
    case paUInt8:   return TYPEDARRAY_UINT8;
    case paCustomFormat:
    case paNonInterleaved:
      break;
  }
  return TYPEDARRAY_NONE;
}

/* Parses a plain {device, channelCount, sampleFormat, suggestedLatency}
 * object into a stack PaStreamParameters - used only at Pa_OpenStream()/
 * Pa_IsFormatSupported() call time, so this is a duck-typed value
 * conversion(skill section 6), not a resource class. Returns FALSE(obj
 * is not an object, e.g. null/undefined) to mean "pass NULL for this
 * side", matching Pa_OpenStream()'s own NULL-parameter convention. */
static int
js_pastreamparameters_fromobj(JSContext* ctx, JSValueConst obj, PaStreamParameters* out) {
  if(!JS_IsObject(obj))
    return 0;

  *out = (PaStreamParameters){-1, 2, paFloat32, 0.001, NULL};

  if(js_prop_int32(ctx, obj, "device", &out->device))
    return -1;
  if(js_prop_int32(ctx, obj, "channelCount", &out->channelCount))
    return -1;
  if(js_prop_uint32(ctx, obj, "sampleFormat", (uint32_t*)&out->sampleFormat))
    return -1;
  if(js_prop_float64(ctx, obj, "suggestedLatency", &out->suggestedLatency))
    return -1;

  return 1;
}

static JSValue
js_pastream_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  JSValue proto, obj = JS_UNDEFINED;
  PaStream* st = NULL;
  JSPaStream* w = NULL;
  PaError r;

  int32_t numInputChannels = 0, numOutputChannels = 2;
  uint32_t sampleFormat = paFloat32;

  if(argc > 0 && JS_IsObject(argv[0])) {
    PaStreamParameters inParams, outParams;
    JSValue inVal = JS_GetPropertyStr(ctx, argv[0], "input");
    JSValue outVal = JS_GetPropertyStr(ctx, argv[0], "output");
    int hasIn = js_pastreamparameters_fromobj(ctx, inVal, &inParams);
    int hasOut = js_pastreamparameters_fromobj(ctx, outVal, &outParams);
    if(hasIn < 0 || hasOut < 0) {
      JS_FreeValue(ctx, inVal);
      JS_FreeValue(ctx, outVal);
      return JS_EXCEPTION;
    }
    JS_FreeValue(ctx, inVal);
    JS_FreeValue(ctx, outVal);

    double sampleRate = 44100;
    uint32_t framesPerBuffer = paFramesPerBufferUnspecified;
    uint32_t flags = paNoFlag;
    JSValue v;

    if(js_prop_float64(ctx, argv[0], "sampleRate", &sampleRate))
      return JS_EXCEPTION;
    if(js_prop_uint32(ctx, argv[0], "framesPerBuffer", &framesPerBuffer))
      return JS_EXCEPTION;
    if(js_prop_uint32(ctx, argv[0], "flags", &flags))
      return JS_EXCEPTION;

    r = Pa_OpenStream(&st, hasIn ? &inParams : NULL, hasOut ? &outParams : NULL, sampleRate, framesPerBuffer, flags, NULL, NULL);

    numInputChannels = hasIn ? inParams.channelCount : 0;
    numOutputChannels = hasOut ? outParams.channelCount : 0;
    sampleFormat = hasIn ? inParams.sampleFormat : hasOut ? outParams.sampleFormat : paFloat32;
  } else {
    double sampleRate = 44100;
    uint32_t framesPerBuffer = paFramesPerBufferUnspecified;

    if(js_arg_int32(ctx, argc, argv, 0, &numInputChannels))
      return JS_EXCEPTION;
    if(js_arg_int32(ctx, argc, argv, 1, &numOutputChannels))
      return JS_EXCEPTION;
    if(js_arg_uint32(ctx, argc, argv, 2, &sampleFormat))
      return JS_EXCEPTION;
    if(js_arg_float64(ctx, argc, argv, 3, &sampleRate))
      return JS_EXCEPTION;
    if(js_arg_uint32(ctx, argc, argv, 4, &framesPerBuffer))
      return JS_EXCEPTION;

    r = Pa_OpenDefaultStream(&st, numInputChannels, numOutputChannels, sampleFormat, sampleRate, framesPerBuffer, NULL, NULL);
  }

  if(r != paNoError) {
    JS_ThrowInternalError(ctx, "PortAudio error: %s", Pa_GetErrorText(r));
    goto fail;
  }

  if(!(w = js_mallocz(ctx, sizeof(JSPaStream)))) {
    Pa_CloseStream(st);
    goto fail;
  }

  w->stream = st;
  w->numInputChannels = numInputChannels;
  w->numOutputChannels = numOutputChannels;
  w->sampleFormat = sampleFormat;

  /* using new_target to get the prototype is necessary when the class is
   * extended. */
  proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if(JS_IsException(proto))
    goto fail;

  if(!JS_IsObject(proto)) {
    JS_FreeValue(ctx, proto);
    proto = JS_GetClassProto(ctx, js_pastream_class_id);
  }

  /* using new_target to get the prototype is necessary when the class is
   * extended. */
  obj = JS_NewObjectProtoClass(ctx, proto, js_pastream_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj))
    goto fail;

  JS_SetOpaque(obj, w);
  return obj;

fail:
  if(w) {
    Pa_CloseStream(w->stream);
    js_free(ctx, w);
  }
  JS_FreeValue(ctx, obj);
  return JS_EXCEPTION;
}

static JSValue
js_pastream_isformatsupported(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  PaStreamParameters inParams, outParams;
  int hasIn = argc > 0 ? js_pastreamparameters_fromobj(ctx, argv[0], &inParams) : 0;
  int hasOut = argc > 1 ? js_pastreamparameters_fromobj(ctx, argv[1], &outParams) : 0;
  double sampleRate = 44100;

  if(hasIn < 0 || hasOut < 0)
    return JS_EXCEPTION;
  if(js_arg_float64(ctx, argc, argv, 2, &sampleRate))
    return JS_EXCEPTION;

  return js_portaudio_error(ctx, Pa_IsFormatSupported(hasIn ? &inParams : NULL, hasOut ? &outParams : NULL, sampleRate));
}

enum {
  PROP_ACTIVE = 0,
  PROP_STOPPED,
  PROP_INPUTLATENCY,
  PROP_OUTPUTLATENCY,
  PROP_SAMPLERATE,
  PROP_TIME,
  PROP_CPULOAD,
  PROP_READAVAILABLE,
  PROP_WRITEAVAILABLE,
  PROP_HOSTAPITYPE,
};

static JSValue
js_pastream_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JSPaStream* w;
  PaStream* st;
  JSValue ret = JS_UNDEFINED;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_pastream_class_id)))
    return JS_EXCEPTION;

  st = w->stream;

  switch(magic) {
    case PROP_ACTIVE:
    case PROP_STOPPED:
    case PROP_INPUTLATENCY:
    case PROP_OUTPUTLATENCY:
    case PROP_SAMPLERATE:
    case PROP_TIME:
    case PROP_CPULOAD:
    case PROP_READAVAILABLE:
    case PROP_WRITEAVAILABLE:
      if(!st)
        return JS_ThrowTypeError(ctx, "PaStream is closed");
      break;
  }

  switch(magic) {
    case PROP_ACTIVE: {
      ret = JS_NewBool(ctx, Pa_IsStreamActive(st));
      break;
    }
    case PROP_STOPPED: {
      ret = JS_NewBool(ctx, Pa_IsStreamStopped(st));
      break;
    }
    case PROP_INPUTLATENCY: {
      const PaStreamInfo* si;
      if((si = Pa_GetStreamInfo(st)))
        ret = JS_NewFloat64(ctx, si->inputLatency);
      break;
    }
    case PROP_OUTPUTLATENCY: {
      const PaStreamInfo* si;
      if((si = Pa_GetStreamInfo(st)))
        ret = JS_NewFloat64(ctx, si->outputLatency);
      break;
    }
    case PROP_SAMPLERATE: {
      const PaStreamInfo* si;
      if((si = Pa_GetStreamInfo(st)))
        ret = JS_NewFloat64(ctx, si->sampleRate);
      break;
    }
    case PROP_TIME: {
      ret = JS_NewFloat64(ctx, Pa_GetStreamTime(st));
      break;
    }
    case PROP_CPULOAD: {
      ret = JS_NewFloat64(ctx, Pa_GetStreamCpuLoad(st));
      break;
    }
    case PROP_READAVAILABLE: {
      ret = JS_NewInt64(ctx, Pa_GetStreamReadAvailable(st));
      break;
    }
    case PROP_WRITEAVAILABLE: {
      ret = JS_NewInt64(ctx, Pa_GetStreamWriteAvailable(st));
      break;
    }
#ifdef HAVE_GETSTREAMHOSTAPITYPE
    case PROP_HOSTAPITYPE: {
      const char* str = pa_hostapitype_name(Pa_GetStreamHostApiType(st));

      if(str)
        ret = JS_NewString(ctx, str);

      break;
    }
#endif
  }

  return ret;
}

static JSValue
js_pastream_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  JSPaStream* w;
  JSValue ret = JS_UNDEFINED;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_pastream_class_id)))
    return JS_EXCEPTION;

  switch(magic) {}

  return ret;
}

enum {
  METHOD_READ = 0,
  METHOD_WRITE,
  METHOD_START,
  METHOD_STOP,
  METHOD_ABORT,
  METHOD_CLOSE,
};

static JSValue
js_pastream_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  JSPaStream* w;
  PaStream* st;
  JSValue ret = JS_UNDEFINED;

  if(!(w = JS_GetOpaque2(ctx, this_val, js_pastream_class_id)))
    return JS_EXCEPTION;

  st = w->stream;

  if(!st)
    return magic == METHOD_CLOSE ? JS_UNDEFINED : JS_ThrowTypeError(ctx, "PaStream is closed");

  switch(magic) {
    case METHOD_READ: {
      size_t len;
      uint8_t* ptr;
      TypedArrayKind kind = TYPEDARRAY_NONE;
      uint32_t frames = 0;

      if(argc < 1 || !(ptr = js_pastream_get_buffer(ctx, argv[0], &len, &kind)))
        return JS_ThrowTypeError(ctx, "argument 1 must be an ArrayBuffer or TypedArray");

      if(kind != TYPEDARRAY_NONE && kind != js_pastream_format_kind(w->sampleFormat))
        return JS_ThrowTypeError(ctx, "argument 1 must be a TypedArray matching the stream's sampleFormat");

      if(argc > 1) {
        if(js_arg_uint32(ctx, argc, argv, 1, &frames))
          return JS_EXCEPTION;
      } else {
        int32_t channels = w->numInputChannels > 0 ? w->numInputChannels : 1;
        PaError sampleSize = Pa_GetSampleSize(w->sampleFormat);
        if(sampleSize > 0)
          frames = len / (channels * sampleSize);
      }

      ret = js_portaudio_error(ctx, Pa_ReadStream(st, ptr, frames));
      break;
    }

    case METHOD_WRITE: {
      size_t len;
      uint8_t* ptr;
      TypedArrayKind kind = TYPEDARRAY_NONE;
      uint32_t frames = 0;

      if(argc < 1 || !(ptr = js_pastream_get_buffer(ctx, argv[0], &len, &kind)))
        return JS_ThrowTypeError(ctx, "argument 1 must be an ArrayBuffer or TypedArray");

      if(kind != TYPEDARRAY_NONE && kind != js_pastream_format_kind(w->sampleFormat))
        return JS_ThrowTypeError(ctx, "argument 1 must be a TypedArray matching the stream's sampleFormat");

      if(argc > 1) {
        if(js_arg_uint32(ctx, argc, argv, 1, &frames))
          return JS_EXCEPTION;
      } else {
        int32_t channels = w->numOutputChannels > 0 ? w->numOutputChannels : 1;
        PaError sampleSize = Pa_GetSampleSize(w->sampleFormat);
        if(sampleSize > 0)
          frames = len / (channels * sampleSize);
      }

      ret = js_portaudio_error(ctx, Pa_WriteStream(st, ptr, frames));
      break;
    }

    case METHOD_START: {
      ret = js_portaudio_error(ctx, Pa_StartStream(st));
      break;
    }
    case METHOD_STOP: {
      ret = js_portaudio_error(ctx, Pa_StopStream(st));
      break;
    }
    case METHOD_ABORT: {
      ret = js_portaudio_error(ctx, Pa_AbortStream(st));
      break;
    }
    case METHOD_CLOSE: {
      ret = js_portaudio_error(ctx, Pa_CloseStream(st));
      w->stream = NULL;
      break;
    }
  }

  return ret;
}

static void
js_pastream_finalizer(JSRuntime* rt, JSValue val) {
  JSPaStream* w;

  if((w = JS_GetOpaque(val, js_pastream_class_id))) {
    if(w->stream)
      Pa_CloseStream(w->stream);
    js_free_rt(rt, w);
  }
}

static JSClassDef js_pastream_class = {
    .class_name = "PaStream",
    .finalizer = js_pastream_finalizer,
};

static const JSRuntimeClass js_pastream_classes[] = {
    {&js_pastream_class_id, &js_pastream_class}};

static const JSCFunctionListEntry js_pastream_funcs[] = {
    JS_CGETSET_MAGIC_DEF("active", js_pastream_get, 0, PROP_ACTIVE),
    JS_CGETSET_MAGIC_DEF("stopped", js_pastream_get, 0, PROP_STOPPED),
    JS_CGETSET_MAGIC_DEF("inputLatency", js_pastream_get, 0, PROP_INPUTLATENCY),
    JS_CGETSET_MAGIC_DEF("outputLatency", js_pastream_get, 0, PROP_OUTPUTLATENCY),
    JS_CGETSET_MAGIC_DEF("sampleRate", js_pastream_get, 0, PROP_SAMPLERATE),
    JS_CGETSET_MAGIC_DEF("time", js_pastream_get, 0, PROP_TIME),
    JS_CGETSET_MAGIC_DEF("cpuLoad", js_pastream_get, 0, PROP_CPULOAD),
    JS_CGETSET_MAGIC_DEF("readAvailable", js_pastream_get, 0, PROP_READAVAILABLE),
    JS_CGETSET_MAGIC_DEF("writeAvailable", js_pastream_get, 0, PROP_WRITEAVAILABLE),
#ifdef HAVE_GETSTREAMHOSTAPITYPE
    JS_CGETSET_MAGIC_DEF("hostApiType", js_pastream_get, 0, PROP_HOSTAPITYPE),
#endif
    JS_CFUNC_MAGIC_DEF("read", 1, js_pastream_method, METHOD_READ),
    JS_CFUNC_MAGIC_DEF("write", 1, js_pastream_method, METHOD_WRITE),
    JS_CFUNC_MAGIC_DEF("start", 0, js_pastream_method, METHOD_START),
    JS_CFUNC_MAGIC_DEF("stop", 0, js_pastream_method, METHOD_STOP),
    JS_CFUNC_MAGIC_DEF("abort", 0, js_pastream_method, METHOD_ABORT),
    JS_CFUNC_MAGIC_DEF("close", 0, js_pastream_method, METHOD_CLOSE),

    JS_PROP_STRING_DEF("[Symbol.toStringTag]", "PaStream", JS_PROP_CONFIGURABLE),
};

void
js_portaudio_stream_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "PaStream");
}

int
js_portaudio_stream_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor, proto;

  if(js_runtime_classes(ctx, js_pastream_classes, countof(js_pastream_classes)))
    return -1;

  ctor = JS_NewCFunction2(ctx, js_pastream_constructor, "PaStream", 1, JS_CFUNC_constructor, 0);
  proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, proto, js_pastream_funcs, countof(js_pastream_funcs));
  JS_SetClassProto(ctx, js_pastream_class_id, proto);
  JS_SetPropertyStr(ctx, ctor, "isFormatSupported", JS_NewCFunction(ctx, js_pastream_isformatsupported, "isFormatSupported", 3));

  if(m)
    JS_SetModuleExport(ctx, m, "PaStream", ctor);

  return 0;
}
