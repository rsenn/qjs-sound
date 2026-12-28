/* RtMidiIn and RtMidiOut */
#include "common.hpp"

namespace stkjs {

static JSClassID js_rtmidiin_class_id;
static JSClassID js_rtmidiout_class_id;
static JSValue rtmidiin_proto;
static JSValue rtmidiout_proto;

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

void
js_stk_rtmidi_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "RtMidiIn");
  JS_AddModuleExport(ctx, m, "RtMidiOut");
}

void
js_stk_rtmidi_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor;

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
}

} // namespace stkjs
