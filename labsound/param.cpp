/* AudioParam and the AudioSetting shim */
#include "common.hpp"

namespace lsjs {

JSClassID js_audioparam_class_id;
JSClassID js_audiosetting_class_id;

/* ---------- AudioParam ---------- */

static JSValue
js_audioparam_get_value(JSContext* ctx, JSValueConst this_val) {
  JsAudioParam* w;
  if(!(w = qjsx::self<JsAudioParam>(ctx, this_val, js_audioparam_class_id)))
    return JS_EXCEPTION;
  return JS_NewFloat64(ctx, w->param->value());
}

static JSValue
js_audioparam_set_value(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  JsAudioParam* w;
  if(!(w = qjsx::self<JsAudioParam>(ctx, this_val, js_audioparam_class_id)))
    return JS_EXCEPTION;
  double f = 0;
  if(qjsx::value(ctx, value, f))
    return JS_EXCEPTION;
  w->param->setValue((float)f);

  /* ConstantSourceNode renders the smoothed value, which would glide */
  if(w->param->name() == "offset")
    w->param->resetSmoothedValue();

  return JS_UNDEFINED;
}

enum {
  AP_METHOD_SET_VALUE_AT_TIME,
  AP_METHOD_LINEAR_RAMP,
  AP_METHOD_EXPONENTIAL_RAMP,
  AP_METHOD_SET_TARGET_AT_TIME,
  AP_METHOD_CANCEL_SCHEDULED,
};

static JSValue
js_audioparam_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  JsAudioParam* w;
  if(!(w = qjsx::self<JsAudioParam>(ctx, this_val, js_audioparam_class_id)))
    return JS_EXCEPTION;

  double a = 0, b = 0, c = 0;
  switch(magic) {
    case AP_METHOD_CANCEL_SCHEDULED: {
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "cancelScheduledValues requires(startTime)");
      if(qjsx::value(ctx, argv[0], a))
        return JS_EXCEPTION;
      w->param->cancelScheduledValues((float)a);
      break;
    }
    case AP_METHOD_SET_VALUE_AT_TIME:
    case AP_METHOD_LINEAR_RAMP:
    case AP_METHOD_EXPONENTIAL_RAMP: {
      if(argc < 2)
        return JS_ThrowTypeError(ctx, "method requires(value, time)");
      if(qjsx::value(ctx, argv[0], a))
        return JS_EXCEPTION;
      if(qjsx::value(ctx, argv[1], b))
        return JS_EXCEPTION;
      if(magic == AP_METHOD_SET_VALUE_AT_TIME)
        w->param->setValueAtTime((float)a, (float)b);
      else if(magic == AP_METHOD_LINEAR_RAMP)
        w->param->linearRampToValueAtTime((float)a, (float)b);
      else
        w->param->exponentialRampToValueAtTime((float)a, (float)b);
      break;
    }
    case AP_METHOD_SET_TARGET_AT_TIME: {
      if(argc < 3)
        return JS_ThrowTypeError(ctx, "setTargetAtTime requires(target, time, timeConstant)");
      if(qjsx::value(ctx, argv[0], a))
        return JS_EXCEPTION;
      if(qjsx::value(ctx, argv[1], b))
        return JS_EXCEPTION;
      if(qjsx::value(ctx, argv[2], c))
        return JS_EXCEPTION;
      w->param->setTargetAtTime((float)a, (float)b, (float)c);
      break;
    }
  }
  return JS_DupValue(ctx, this_val);
}

enum {
  AP_PROP_NAME,
  AP_PROP_MIN,
  AP_PROP_MAX,
  AP_PROP_DEFAULT,
};

static JSValue
js_audioparam_get_meta(JSContext* ctx, JSValueConst this_val, int magic) {
  JsAudioParam* w;
  if(!(w = qjsx::self<JsAudioParam>(ctx, this_val, js_audioparam_class_id)))
    return JS_EXCEPTION;
  switch(magic) {
    case AP_PROP_NAME: return JS_NewString(ctx, w->param->name().c_str());
    case AP_PROP_MIN: return JS_NewFloat64(ctx, w->param->minValue());
    case AP_PROP_MAX: return JS_NewFloat64(ctx, w->param->maxValue());
    case AP_PROP_DEFAULT: {
      JSValue d;
      if(JS_IsNumber(d = JS_GetPropertyStr(ctx, this_val, "__defaultValue")))
        return d;
      JS_FreeValue(ctx, d);
      return JS_NewFloat64(ctx, w->param->defaultValue());
    }
  }
  return JS_UNDEFINED;
}

JSClassDef js_audioparam_class = {
  .class_name = "AudioParam",
  .finalizer = qjsx::finalize<JsAudioParam, js_audioparam_class_id>,
};

static const JSCFunctionListEntry js_audioparam_funcs[] = {
  JS_CGETSET_DEF("value", js_audioparam_get_value, js_audioparam_set_value),
  JS_CGETSET_MAGIC_DEF("name", js_audioparam_get_meta, 0, AP_PROP_NAME),
  JS_CGETSET_MAGIC_DEF("minValue", js_audioparam_get_meta, 0, AP_PROP_MIN),
  JS_CGETSET_MAGIC_DEF("maxValue", js_audioparam_get_meta, 0, AP_PROP_MAX),
  JS_CGETSET_MAGIC_DEF("defaultValue", js_audioparam_get_meta, 0, AP_PROP_DEFAULT),
  JS_CFUNC_MAGIC_DEF("setValueAtTime", 2, js_audioparam_method, AP_METHOD_SET_VALUE_AT_TIME),
  JS_CFUNC_MAGIC_DEF("linearRampToValueAtTime", 2, js_audioparam_method, AP_METHOD_LINEAR_RAMP),
  JS_CFUNC_MAGIC_DEF("exponentialRampToValueAtTime", 2, js_audioparam_method, AP_METHOD_EXPONENTIAL_RAMP),
  JS_CFUNC_MAGIC_DEF("setTargetAtTime", 3, js_audioparam_method, AP_METHOD_SET_TARGET_AT_TIME),
  JS_CFUNC_MAGIC_DEF("cancelScheduledValues", 1, js_audioparam_method, AP_METHOD_CANCEL_SCHEDULED),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioParam", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_audioparam_members = class_members<js_audioparam_funcs>;

/* ---------- AudioSetting(delayTime shim) ---------- */

static JSValue
js_audiosetting_get_value(JSContext* ctx, JSValueConst this_val) {
  JsAudioSetting* w;
  if(!(w = qjsx::self<JsAudioSetting>(ctx, this_val, js_audiosetting_class_id)) || !w->setting)
    return JS_EXCEPTION;
  return JS_NewFloat64(ctx, w->setting->valueFloat());
}

static JSValue
js_audiosetting_set_value(JSContext* ctx, JSValueConst this_val, JSValueConst value) {
  JsAudioSetting* w;
  if(!(w = qjsx::self<JsAudioSetting>(ctx, this_val, js_audiosetting_class_id)) || !w->setting)
    return JS_EXCEPTION;
  double d = 0;
  if(qjsx::value(ctx, value, d))
    return JS_EXCEPTION;
  w->setting->setFloat(static_cast<float>(d));
  return JS_UNDEFINED;
}

// All AudioParam-like methods collapse to immediate setFloat. AudioSetting
// has no scheduler in lab, so the time arg is ignored. This keeps scripts
// that use setValueAtTime / linearRamp on DelayNode.delayTime running cleanly
// in qjs even though they only get the final value, not a smooth ramp.
static JSValue
js_audiosetting_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  JsAudioSetting* w;
  if(!(w = qjsx::self<JsAudioSetting>(ctx, this_val, js_audiosetting_class_id)) || !w->setting)
    return JS_EXCEPTION;
  if(argc < 1)
    return JS_DupValue(ctx, this_val);
  double d = 0;
  if(qjsx::value(ctx, argv[0], d))
    return JS_EXCEPTION;
  w->setting->setFloat(static_cast<float>(d));
  return JS_DupValue(ctx, this_val);
}

JSClassDef js_audiosetting_class = {
  .class_name = "AudioParam",
  .finalizer = qjsx::finalize<JsAudioSetting, js_audiosetting_class_id>,
};

static const JSCFunctionListEntry js_audiosetting_funcs[] = {
  JS_CGETSET_DEF("value", js_audiosetting_get_value, js_audiosetting_set_value),
  JS_CFUNC_DEF("setValueAtTime", 2, js_audiosetting_method),
  JS_CFUNC_DEF("linearRampToValueAtTime", 2, js_audiosetting_method),
  JS_CFUNC_DEF("exponentialRampToValueAtTime", 2, js_audiosetting_method),
  JS_CFUNC_DEF("setTargetAtTime", 3, js_audiosetting_method),
  JS_CFUNC_DEF("cancelScheduledValues", 1, js_audiosetting_method),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "AudioParam", JS_PROP_CONFIGURABLE),
};

class_members_fn* const js_audiosetting_members = class_members<js_audiosetting_funcs>;

} // namespace lsjs
