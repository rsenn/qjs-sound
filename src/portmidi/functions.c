/* the portmidi module functions and the PmError thrower */
#include "common.h"

/* ---- PmError -> JS exception ------------------------------------------ */

JSValue
js_portmidi_throw(JSContext* ctx, PmError err) {
  JSValue e = JS_NewError(ctx);
  char msg[512];

  if(err == pmHostError) {
    char host[PM_HOST_ERROR_MSG_LEN];
    Pm_GetHostErrorText(host, sizeof(host));
    snprintf(msg, sizeof(msg), "%s: %s", Pm_GetErrorText(err), host);
  } else {
    snprintf(msg, sizeof(msg), "%s", Pm_GetErrorText(err));
  }

  JS_SetPropertyStr(ctx, e, "name", JS_NewString(ctx, "PmError"));
  JS_SetPropertyStr(ctx, e, "message", JS_NewString(ctx, msg));
  JS_SetPropertyStr(ctx, e, "code", JS_NewInt32(ctx, err));
  return JS_Throw(ctx, e);
}

/* ---- module-level functions -------------------------------------------- */

enum {
  FUNC_INITIALIZE = 0,
  FUNC_TERMINATE,
  FUNC_COUNTDEVICES,
  FUNC_GETDEFAULTINPUTDEVICEID,
  FUNC_GETDEFAULTOUTPUTDEVICEID,
  FUNC_GETDEVICEINFO,
  FUNC_TIME,
  FUNC_GETERRORTEXT,
  FUNC_CHANNEL,
};

static JSValue
js_portmidi_function(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  JSValue ret = JS_UNDEFINED;

  switch(magic) {
    case FUNC_INITIALIZE: {
      PmError err;
      if((err = Pm_Initialize()) != pmNoError)
        return js_portmidi_throw(ctx, err);
      break;
    }
    case FUNC_TERMINATE: {
      PmError err;
      if((err = Pm_Terminate()) != pmNoError)
        return js_portmidi_throw(ctx, err);
      break;
    }
    case FUNC_COUNTDEVICES: {
      ret = JS_NewInt32(ctx, Pm_CountDevices());
      break;
    }
    case FUNC_GETDEFAULTINPUTDEVICEID: {
      ret = JS_NewInt32(ctx, Pm_GetDefaultInputDeviceID());
      break;
    }
    case FUNC_GETDEFAULTOUTPUTDEVICEID: {
      ret = JS_NewInt32(ctx, Pm_GetDefaultOutputDeviceID());
      break;
    }
    case FUNC_GETDEVICEINFO: {
      int32_t id = -1;
      const PmDeviceInfo* info;

      if(js_arg_int32(ctx, argc, argv, 0, &id))
        return JS_EXCEPTION;

      if(!(info = Pm_GetDeviceInfo(id)))
        return JS_NULL;

      ret = js_pmdeviceinfo_wrap(ctx, info);
      break;
    }
    case FUNC_TIME: {
      ret = JS_NewInt32(ctx, Pt_Time());
      break;
    }
    case FUNC_GETERRORTEXT: {
      int32_t code = 0;

      if(js_arg_int32(ctx, argc, argv, 0, &code))
        return JS_EXCEPTION;

      ret = JS_NewString(ctx, Pm_GetErrorText((PmError)code));
      break;
    }
    case FUNC_CHANNEL: {
      int32_t n = 0;

      if(js_arg_int32(ctx, argc, argv, 0, &n))
        return JS_EXCEPTION;

      ret = JS_NewInt32(ctx, Pm_Channel(n));
      break;
    }
  }

  return ret;
}

/* ---- module functions/constants ---------------------------------------- */

static const JSCFunctionListEntry js_portmidi_funcs[] = {
    JS_CFUNC_MAGIC_DEF("initialize", 0, js_portmidi_function, FUNC_INITIALIZE),
    JS_CFUNC_MAGIC_DEF("terminate", 0, js_portmidi_function, FUNC_TERMINATE),
    JS_CFUNC_MAGIC_DEF("countDevices", 0, js_portmidi_function, FUNC_COUNTDEVICES),
    JS_CFUNC_MAGIC_DEF("getDefaultInputDeviceID", 0, js_portmidi_function, FUNC_GETDEFAULTINPUTDEVICEID),
    JS_CFUNC_MAGIC_DEF("getDefaultOutputDeviceID", 0, js_portmidi_function, FUNC_GETDEFAULTOUTPUTDEVICEID),
    JS_CFUNC_MAGIC_DEF("getDeviceInfo", 1, js_portmidi_function, FUNC_GETDEVICEINFO),
    JS_CFUNC_MAGIC_DEF("time", 0, js_portmidi_function, FUNC_TIME),
    JS_CFUNC_MAGIC_DEF("getErrorText", 1, js_portmidi_function, FUNC_GETERRORTEXT),
    JS_CFUNC_MAGIC_DEF("channel", 1, js_portmidi_function, FUNC_CHANNEL),

    JS_PROP_INT32_DEF("pmNoError", pmNoError, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmGotData", pmGotData, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmHostError", pmHostError, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmInvalidDeviceId", pmInvalidDeviceId, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmInsufficientMemory", pmInsufficientMemory, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmBufferTooSmall", pmBufferTooSmall, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmBufferOverflow", pmBufferOverflow, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmBadPtr", pmBadPtr, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmBadData", pmBadData, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmInternalError", pmInternalError, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmBufferMaxSize", pmBufferMaxSize, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("pmNoDevice", pmNoDevice, JS_PROP_CONFIGURABLE),

    JS_PROP_INT32_DEF("PM_FILT_ACTIVE", PM_FILT_ACTIVE, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_SYSEX", PM_FILT_SYSEX, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_CLOCK", PM_FILT_CLOCK, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_PLAY", PM_FILT_PLAY, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_TICK", PM_FILT_TICK, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_FD", PM_FILT_FD, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_UNDEFINED", PM_FILT_UNDEFINED, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_RESET", PM_FILT_RESET, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_REALTIME", PM_FILT_REALTIME, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_NOTE", PM_FILT_NOTE, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_CHANNEL_AFTERTOUCH", PM_FILT_CHANNEL_AFTERTOUCH, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_POLY_AFTERTOUCH", PM_FILT_POLY_AFTERTOUCH, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_AFTERTOUCH", PM_FILT_AFTERTOUCH, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_PROGRAM", PM_FILT_PROGRAM, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_CONTROL", PM_FILT_CONTROL, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_PITCHBEND", PM_FILT_PITCHBEND, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_MTC", PM_FILT_MTC, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_SONG_POSITION", PM_FILT_SONG_POSITION, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_SONG_SELECT", PM_FILT_SONG_SELECT, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_TUNE", PM_FILT_TUNE, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("PM_FILT_SYSTEMCOMMON", PM_FILT_SYSTEMCOMMON, JS_PROP_CONFIGURABLE),
};

void
js_portmidi_functions_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExportList(ctx, m, js_portmidi_funcs, countof(js_portmidi_funcs));
}

int
js_portmidi_functions_init(JSContext* ctx, JSModuleDef* m) {
  if(m)
    JS_SetModuleExportList(ctx, m, js_portmidi_funcs, countof(js_portmidi_funcs));

  return 0;
}
