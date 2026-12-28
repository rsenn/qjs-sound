/* the Pa_* module functions and the PortAudio error helper */
#include "common.h"

enum {
  FUNC_INITIALIZE = 0,
  FUNC_TERMINATE,
  FUNC_SLEEP,
  FUNC_GETSAMPLESIZE,
  FUNC_GETVERSION,
  FUNC_GETVERSIONTEXT,
  FUNC_GETLASTHOSTERRORINFO,
};

JSValue
js_portaudio_error(JSContext* ctx, PaError err) {
  return err < 0 ? JS_ThrowInternalError(ctx, "PaError: %s", Pa_GetErrorText(err)) : err == 0 ? JS_UNDEFINED : JS_NewInt32(ctx, err);
}

static JSValue
js_portaudio_function(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  JSValue ret = JS_UNDEFINED;

  switch(magic) {
    case FUNC_INITIALIZE: {
      ret = js_portaudio_error(ctx, Pa_Initialize());
      break;
    }
    case FUNC_TERMINATE: {
      ret = js_portaudio_error(ctx, Pa_Terminate());
      break;
    }
    case FUNC_SLEEP: {
      int64_t msec = -1;
      if(js_arg_int64(ctx, argc, argv, 0, &msec))
        return JS_EXCEPTION;
      Pa_Sleep(msec);
      break;
    }

    case FUNC_GETSAMPLESIZE: {
      uint32_t u = 0;

      if(js_arg_uint32(ctx, argc, argv, 0, &u))
        return JS_EXCEPTION;

      PaError r = Pa_GetSampleSize(u);

      ret = js_portaudio_error(ctx, r);
      break;
    }

    case FUNC_GETVERSION: {
      ret = JS_NewInt32(ctx, Pa_GetVersion());
      break;
    }

    case FUNC_GETVERSIONTEXT: {
      ret = JS_NewString(ctx, Pa_GetVersionText());
      break;
    }

    case FUNC_GETLASTHOSTERRORINFO: {
      const PaHostErrorInfo* info = Pa_GetLastHostErrorInfo();

      ret = JS_NewObject(ctx);
      JS_SetPropertyStr(ctx, ret, "hostApiType", JS_NewInt32(ctx, info->hostApiType));
      JS_SetPropertyStr(ctx, ret, "errorCode", JS_NewInt64(ctx, info->errorCode));
      JS_SetPropertyStr(ctx, ret, "errorText", JS_NewString(ctx, info->errorText));
      break;
    }
  }

  return ret;
}

static const JSCFunctionListEntry js_portaudio_funcs[] = {
    JS_CFUNC_MAGIC_DEF("Pa_Initialize", 0, js_portaudio_function, FUNC_INITIALIZE),
    JS_CFUNC_MAGIC_DEF("Pa_Terminate", 0, js_portaudio_function, FUNC_TERMINATE),
    JS_CFUNC_MAGIC_DEF("Pa_Sleep", 1, js_portaudio_function, FUNC_SLEEP),
    JS_CFUNC_MAGIC_DEF("Pa_GetSampleSize", 1, js_portaudio_function, FUNC_GETSAMPLESIZE),
    JS_CFUNC_MAGIC_DEF("Pa_GetVersion", 0, js_portaudio_function, FUNC_GETVERSION),
    JS_CFUNC_MAGIC_DEF("Pa_GetVersionText", 0, js_portaudio_function, FUNC_GETVERSIONTEXT),
    JS_CFUNC_MAGIC_DEF("Pa_GetLastHostErrorInfo", 0, js_portaudio_function, FUNC_GETLASTHOSTERRORINFO),

    JS_PROP_INT32_DEF("paNoDevice", paNoDevice, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paUseHostApiSpecificDeviceSpecification", paUseHostApiSpecificDeviceSpecification, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paContinue", paContinue, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paComplete", paComplete, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paAbort", paAbort, JS_PROP_CONFIGURABLE),

    JS_PROP_INT32_DEF("paInputUnderflow", paInputUnderflow, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paInputOverflow", paInputOverflow, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paOutputUnderflow", paOutputUnderflow, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paOutputOverflow", paOutputOverflow, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paPrimingOutput", paPrimingOutput, JS_PROP_CONFIGURABLE),

    JS_PROP_INT32_DEF("paNoFlag", paNoFlag, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paClipOff", paClipOff, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paDitherOff", paDitherOff, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paNeverDropInput", paNeverDropInput, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paPrimeOutputBuffersUsingStreamCallback", paPrimeOutputBuffersUsingStreamCallback, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paPlatformSpecificFlags", paPlatformSpecificFlags, JS_PROP_CONFIGURABLE),

    JS_PROP_INT32_DEF("paFloat32", paFloat32, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paInt32", paInt32, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paInt24", paInt24, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paInt16", paInt16, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paInt8", paInt8, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paUInt8", paUInt8, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paCustomFormat", paCustomFormat, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paNonInterleaved", paNonInterleaved, JS_PROP_CONFIGURABLE),

    JS_PROP_INT32_DEF("paFramesPerBufferUnspecified", paFramesPerBufferUnspecified, JS_PROP_CONFIGURABLE),

    JS_PROP_INT32_DEF("paInDevelopment", paInDevelopment, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paDirectSound", paDirectSound, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paMME", paMME, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paASIO", paASIO, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paSoundManager", paSoundManager, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paCoreAudio", paCoreAudio, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paOSS", paOSS, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paALSA", paALSA, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paAL", paAL, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paBeOS", paBeOS, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paWDMKS", paWDMKS, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paJACK", paJACK, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paWASAPI", paWASAPI, JS_PROP_CONFIGURABLE),
    JS_PROP_INT32_DEF("paAudioScienceHPI", paAudioScienceHPI, JS_PROP_CONFIGURABLE),
};

void
js_portaudio_functions_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExportList(ctx, m, js_portaudio_funcs, countof(js_portaudio_funcs));
}

int
js_portaudio_functions_init(JSContext* ctx, JSModuleDef* m) {
  if(m)
    JS_SetModuleExportList(ctx, m, js_portaudio_funcs, countof(js_portaudio_funcs));

  return 0;
}
