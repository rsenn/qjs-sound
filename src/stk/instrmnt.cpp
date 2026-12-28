/* the Instrmnt classes */
#include "common.hpp"

namespace stkjs {

JSClassID js_stkinstrmnt_class_id;
JSValue stkinstrmnt_proto;
static JSValue stkinstrmnt_ctor;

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

void
js_stk_instrmnt_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, stkinstrmnt_ctors);
}

void
js_stk_instrmnt_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkinstrmnt_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkinstrmnt_class_id, &js_stkinstrmnt_class);

  stkinstrmnt_ctor = JS_NewObject(ctx); // JS_NewCFunction2(ctx, js_stkinstrmnt_constructor,
                                        // "Generator", 1, JS_CFUNC_constructor, 0);
  stkinstrmnt_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkinstrmnt_proto, js_stkinstrmnt_funcs, countof(js_stkinstrmnt_funcs));

  JS_SetClassProto(ctx, js_stkinstrmnt_class_id, stkinstrmnt_proto);

  if(m) {
    qjsx::bind_ctors(ctx, m, js_stkinstrmnt_constructor, stkinstrmnt_proto, stkinstrmnt_ctors);
  }
}

} // namespace stkjs
