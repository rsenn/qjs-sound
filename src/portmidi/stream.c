/* the PortMidiStream class */
#include "common.h"

/* ---- shared ArrayBuffer/TypedArray-or-view argument helper ------------ */

static uint8_t*
js_portmidi_get_buffer(JSContext* ctx, JSValueConst val, size_t* plen) {
  size_t byte_offset = 0, byte_length = 0, bytes_per_element = 0;
  JSValue buf = JS_GetTypedArrayBuffer(ctx, val, &byte_offset, &byte_length, &bytes_per_element);

  if(!JS_IsException(buf)) {
    size_t ab_size = 0;
    uint8_t* ab_data = JS_GetArrayBuffer(ctx, &ab_size, buf);
    JS_FreeValue(ctx, buf);
    if(!ab_data)
      return NULL;
    *plen = byte_length;
    return ab_data + byte_offset;
  }

  /* not a typed array/DataView: discard the probe exception, try a plain ArrayBuffer */
  JS_FreeValue(ctx, JS_GetException(ctx));
  return JS_GetArrayBuffer(ctx, plen, val);
}

/* ---- PortMidiStream: opaque-pointer class, opened via static factories */

static JSClassID js_portmidistream_class_id;

typedef struct {
  PortMidiStream* stream;
  int32_t deviceId;
  BOOL isOutput;
} JSPortMidiStream;

enum {
  STATIC_OPENINPUT = 0,
  STATIC_OPENOUTPUT,
};

static JSValue
js_portmidistream_open(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  int32_t deviceId = -1;
  int32_t bufferSize = magic == STATIC_OPENOUTPUT ? 256 : 4096;
  int32_t latency = 0;
  PortMidiStream* stream = NULL;
  PmError err;
  JSPortMidiStream* s;
  JSValue proto, obj;

  if(js_arg_int32(ctx, argc, argv, 0, &deviceId))
    return JS_EXCEPTION;
  if(js_arg_int32(ctx, argc, argv, 1, &bufferSize))
    return JS_EXCEPTION;
  if(magic == STATIC_OPENOUTPUT && js_arg_int32(ctx, argc, argv, 2, &latency))
    return JS_EXCEPTION;

  if(magic == STATIC_OPENOUTPUT)
    err = Pm_OpenOutput(&stream, deviceId, NULL, bufferSize, NULL, NULL, latency);
  else
    err = Pm_OpenInput(&stream, deviceId, NULL, bufferSize, NULL, NULL);

  if(err != pmNoError)
    return js_portmidi_throw(ctx, err);

  if(!(s = js_mallocz(ctx, sizeof(JSPortMidiStream)))) {
    Pm_Close(stream);
    return JS_EXCEPTION;
  }

  s->stream = stream;
  s->deviceId = deviceId;
  s->isOutput = magic == STATIC_OPENOUTPUT;

  proto = JS_GetClassProto(ctx, js_portmidistream_class_id);
  obj = JS_NewObjectProtoClass(ctx, proto, js_portmidistream_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj)) {
    Pm_Close(stream);
    js_free(ctx, s);
    return obj;
  }

  JS_SetOpaque(obj, s);
  return obj;
}

static JSPortMidiStream*
js_portmidistream_data2(JSContext* ctx, JSValueConst val) {
  return JS_GetOpaque2(ctx, val, js_portmidistream_class_id);
}

static JSValue
js_pmevent_wrap(JSContext* ctx, const PmEvent* ev) {
  JSValue obj = JS_NewObject(ctx);

  JS_SetPropertyStr(ctx, obj, "status", JS_NewInt32(ctx, Pm_MessageStatus(ev->message)));
  JS_SetPropertyStr(ctx, obj, "data1", JS_NewInt32(ctx, Pm_MessageData1(ev->message)));
  JS_SetPropertyStr(ctx, obj, "data2", JS_NewInt32(ctx, Pm_MessageData2(ev->message)));
  JS_SetPropertyStr(ctx, obj, "timestamp", JS_NewInt32(ctx, ev->timestamp));
  return obj;
}

static int
js_pmevent_unwrap(JSContext* ctx, PmEvent* ev, JSValueConst val) {
  int32_t status = 0, data1 = 0, data2 = 0, timestamp = 0;

  if(js_prop_int32(ctx, val, "status", &status))
    return -1;
  if(js_prop_int32(ctx, val, "data1", &data1))
    return -1;
  if(js_prop_int32(ctx, val, "data2", &data2))
    return -1;
  if(js_prop_int32(ctx, val, "timestamp", &timestamp))
    return -1;

  ev->message = Pm_Message(status, data1, data2);
  ev->timestamp = timestamp;
  return 0;
}

enum {
  METHOD_READ = 0,
  METHOD_WRITE,
  METHOD_WRITESHORT,
  METHOD_WRITESYSEX,
  METHOD_POLL,
  METHOD_ABORT,
  METHOD_CLOSE,
  METHOD_SETFILTER,
  METHOD_SETCHANNELMASK,
  METHOD_SYNCHRONIZE,
};

static JSValue
js_portmidistream_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  JSPortMidiStream* s;
  JSValue ret = JS_UNDEFINED;

  if(!(s = js_portmidistream_data2(ctx, this_val)))
    return JS_EXCEPTION;

  if(!s->stream && magic != METHOD_CLOSE)
    return JS_ThrowTypeError(ctx, "PortMidiStream is closed");

  switch(magic) {
    case METHOD_READ: {
      int32_t maxEvents = 1024;
      PmEvent* buf;
      int n;

      if(js_arg_int32(ctx, argc, argv, 0, &maxEvents))
        return JS_EXCEPTION;
      if(maxEvents <= 0)
        maxEvents = 1;

      if(!(buf = js_mallocz(ctx, sizeof(PmEvent) * maxEvents)))
        return JS_EXCEPTION;

      if((n = Pm_Read(s->stream, buf, maxEvents)) < 0) {
        js_free(ctx, buf);
        return js_portmidi_throw(ctx, (PmError)n);
      }

      ret = JS_NewArray(ctx);

      for(int i = 0; i < n; i++)
        JS_SetPropertyUint32(ctx, ret, i, js_pmevent_wrap(ctx, &buf[i]));

      js_free(ctx, buf);
      break;
    }

    case METHOD_WRITE: {
      int64_t len = 0;
      PmEvent* buf;
      JSValue lenv;

      if(argc < 1)
        return JS_ThrowTypeError(ctx, "argument 1 must be an array of events");

      len = js_array_length(ctx, argv[0]);

      if(!(buf = js_mallocz(ctx, sizeof(PmEvent) * (len > 0 ? len : 1))))
        return JS_EXCEPTION;

      for(int64_t i = 0; i < len; i++) {
        JSValue ev = JS_GetPropertyUint32(ctx, argv[0], i);
        js_pmevent_unwrap(ctx, &buf[i], ev);
        JS_FreeValue(ctx, ev);
      }

      PmError err = Pm_Write(s->stream, buf, len);
      js_free(ctx, buf);

      if(err != pmNoError)
        return js_portmidi_throw(ctx, err);
      break;
    }

    case METHOD_WRITESHORT: {
      int32_t status = 0, data1 = 0, data2 = 0, when = 0;
      PmError err;

      if(js_arg_int32(ctx, argc, argv, 0, &status))
        return JS_EXCEPTION;
      if(js_arg_int32(ctx, argc, argv, 1, &data1))
        return JS_EXCEPTION;
      if(js_arg_int32(ctx, argc, argv, 2, &data2))
        return JS_EXCEPTION;
      if(js_arg_int32(ctx, argc, argv, 3, &when))
        return JS_EXCEPTION;

      err = Pm_WriteShort(s->stream, when, Pm_Message(status, data1, data2));

      if(err != pmNoError)
        return js_portmidi_throw(ctx, err);
      break;
    }

    case METHOD_WRITESYSEX: {
      int32_t when = 0;
      size_t len = 0;
      uint8_t* ptr;
      PmError err;

      if(js_arg_int32(ctx, argc, argv, 0, &when))
        return JS_EXCEPTION;

      if(argc < 2 || !(ptr = js_portmidi_get_buffer(ctx, argv[1], &len)))
        return JS_ThrowTypeError(ctx, "argument 2 must be a Uint8Array/DataView or ArrayBuffer");

      /* Pm_WriteSysEx scans for the EOX(0xF7) byte itself; it has no
       * explicit length parameter, so the buffer must already end with it. */
      err = Pm_WriteSysEx(s->stream, when, ptr);

      if(err != pmNoError)
        return js_portmidi_throw(ctx, err);
      break;
    }

    case METHOD_POLL: {
      PmError r = Pm_Poll(s->stream);

      if(r < 0)
        return js_portmidi_throw(ctx, r);

      ret = JS_NewBool(ctx, r == TRUE);
      break;
    }

    case METHOD_ABORT: {
      PmError err = Pm_Abort(s->stream);

      if(err != pmNoError)
        return js_portmidi_throw(ctx, err);
      break;
    }

    case METHOD_CLOSE: {
      if(s->stream) {
        PmError err = Pm_Close(s->stream);
        s->stream = NULL;

        if(err != pmNoError)
          return js_portmidi_throw(ctx, err);
      }
      break;
    }

    case METHOD_SETFILTER: {
      int32_t mask = 0;
      PmError err;

      if(js_arg_int32(ctx, argc, argv, 0, &mask))
        return JS_EXCEPTION;

      err = Pm_SetFilter(s->stream, mask);

      if(err != pmNoError)
        return js_portmidi_throw(ctx, err);
      break;
    }

    case METHOD_SETCHANNELMASK: {
      int32_t mask = 0;
      PmError err;

      if(js_arg_int32(ctx, argc, argv, 0, &mask))
        return JS_EXCEPTION;

      err = Pm_SetChannelMask(s->stream, mask);

      if(err != pmNoError)
        return js_portmidi_throw(ctx, err);
      break;
    }

    case METHOD_SYNCHRONIZE: {
      Pm_Synchronize(s->stream);
      break;
    }
  }

  return ret;
}

enum {
  PROP_HASHOSTERROR = 0,
  PROP_DEVICEID,
  PROP_ISOUTPUT,
};

static JSValue
js_portmidistream_get(JSContext* ctx, JSValueConst this_val, int magic) {
  JSPortMidiStream* s;

  if(!(s = js_portmidistream_data2(ctx, this_val)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_HASHOSTERROR: return JS_NewBool(ctx, s->stream ? Pm_HasHostError(s->stream) : FALSE);
    case PROP_DEVICEID: return JS_NewInt32(ctx, s->deviceId);
    case PROP_ISOUTPUT: return JS_NewBool(ctx, s->isOutput);
  }

  return JS_UNDEFINED;
}

static void
js_portmidistream_finalizer(JSRuntime* rt, JSValue val) {
  JSPortMidiStream* s;

  if((s = JS_GetOpaque(val, js_portmidistream_class_id))) {
    if(s->stream)
      Pm_Close(s->stream);
    js_free_rt(rt, s);
  }
}

static JSClassDef js_portmidistream_class = {
    .class_name = "PortMidiStream",
    .finalizer = js_portmidistream_finalizer,
};

static const JSRuntimeClass js_portmidistream_classes[] = {
    {&js_portmidistream_class_id, &js_portmidistream_class}};

static const JSCFunctionListEntry js_portmidistream_funcs[] = {
    JS_CGETSET_MAGIC_DEF("hasHostError", js_portmidistream_get, 0, PROP_HASHOSTERROR),
    JS_CGETSET_MAGIC_DEF("deviceId", js_portmidistream_get, 0, PROP_DEVICEID),
    JS_CGETSET_MAGIC_DEF("isOutput", js_portmidistream_get, 0, PROP_ISOUTPUT),
    JS_CFUNC_MAGIC_DEF("read", 0, js_portmidistream_method, METHOD_READ),
    JS_CFUNC_MAGIC_DEF("write", 1, js_portmidistream_method, METHOD_WRITE),
    JS_CFUNC_MAGIC_DEF("writeShort", 1, js_portmidistream_method, METHOD_WRITESHORT),
    JS_CFUNC_MAGIC_DEF("writeSysEx", 2, js_portmidistream_method, METHOD_WRITESYSEX),
    JS_CFUNC_MAGIC_DEF("poll", 0, js_portmidistream_method, METHOD_POLL),
    JS_CFUNC_MAGIC_DEF("abort", 0, js_portmidistream_method, METHOD_ABORT),
    JS_CFUNC_MAGIC_DEF("close", 0, js_portmidistream_method, METHOD_CLOSE),
    JS_CFUNC_MAGIC_DEF("setFilter", 1, js_portmidistream_method, METHOD_SETFILTER),
    JS_CFUNC_MAGIC_DEF("setChannelMask", 1, js_portmidistream_method, METHOD_SETCHANNELMASK),
    JS_CFUNC_MAGIC_DEF("synchronize", 0, js_portmidistream_method, METHOD_SYNCHRONIZE),
    JS_PROP_STRING_DEF("[Symbol.toStringTag]", "PortMidiStream", JS_PROP_CONFIGURABLE),
};

static const JSCFunctionListEntry js_portmidistream_static_funcs[] = {
    JS_CFUNC_MAGIC_DEF("openInput", 1, js_portmidistream_open, STATIC_OPENINPUT),
    JS_CFUNC_MAGIC_DEF("openOutput", 1, js_portmidistream_open, STATIC_OPENOUTPUT),
};

void
js_portmidi_stream_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "PortMidiStream");
}

int
js_portmidi_stream_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor, proto;

  if(js_runtime_classes(ctx, js_portmidistream_classes, countof(js_portmidistream_classes)))
    return -1;

  proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, proto, js_portmidistream_funcs, countof(js_portmidistream_funcs));
  JS_SetClassProto(ctx, js_portmidistream_class_id, proto);
  /* no public constructor: instances are only produced by openInput()/openOutput() */
  ctor = JS_NewObjectProto(ctx, JS_NULL);
  JS_SetConstructor(ctx, ctor, proto);
  JS_SetPropertyFunctionList(ctx, ctor, js_portmidistream_static_funcs, countof(js_portmidistream_static_funcs));

  if(m)
    JS_SetModuleExport(ctx, m, "PortMidiStream", ctor);

  return 0;
}
