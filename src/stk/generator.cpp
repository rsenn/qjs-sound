/* the Generator classes */
#include "common.hpp"

namespace stkjs {

static JSClassID js_stkgenerator_class_id;
static JSValue stkgenerator_proto;
static JSValue stkgenerator_ctor;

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

void
js_stk_generator_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, stkgenerator_ctors);
  JS_AddModuleExport(ctx, m, "Generator");
}

void
js_stk_generator_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkgenerator_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkgenerator_class_id, &js_stkgenerator_class);

  stkgenerator_ctor = JS_NewObject(ctx); // JS_NewCFunction2(ctx, js_stkgenerator_constructor,
                                         // "Filter", 1, JS_CFUNC_constructor, 0);
  stkgenerator_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkgenerator_proto, js_stkgenerator_funcs, countof(js_stkgenerator_funcs));

  JS_SetClassProto(ctx, js_stkgenerator_class_id, stkgenerator_proto);

  if(m)
    qjsx::bind_ctors(ctx, m, js_stkgenerator_constructor, stkgenerator_proto, stkgenerator_ctors);

  if(m)
    JS_SetModuleExport(ctx, m, "Generator", stkgenerator_ctor);
}

} // namespace stkjs
