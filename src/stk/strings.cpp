/* Guitar and Twang */
#include "common.hpp"

namespace stkjs {

static JSClassID js_stkguitar_class_id;
static JSClassID js_stktwang_class_id;
static JSValue stkguitar_proto;
static JSValue stkguitar_ctor;
static JSValue stktwang_proto;
static JSValue stktwang_ctor;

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

void
js_stk_strings_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "Guitar");
  JS_AddModuleExport(ctx, m, "Twang");
}

void
js_stk_strings_init(JSContext* ctx, JSModuleDef* m) {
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
}

} // namespace stkjs
