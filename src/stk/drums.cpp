/* TwinTDrum, Tr909BassDrum and Tr909Percussion */
#include "common.hpp"
#include "analog-drums.hpp"

namespace stkjs {

static JSValue twintdrum_proto;
static JSValue tr909bassdrum_proto;
static JSValue tr909percussion_proto;

/* TwinTDrum, Tr909BassDrum, the DRIVE_* enum and analog_drive() live in
 * analog-drums.hpp -- see that file for the DSP model notes. */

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

void
js_stk_drums_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "TwinTDrum");
  JS_AddModuleExport(ctx, m, "Tr909BassDrum");
  JS_AddModuleExport(ctx, m, "Tr909Percussion");
}

void
js_stk_drums_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor;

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
}

} // namespace stkjs
