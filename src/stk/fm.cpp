/* the FM instruments */
#include "common.hpp"

namespace stkjs {

JSClassID js_stkfm_class_id;
static JSValue stkfm_proto;
static JSValue stkfm_ctor;

enum {
  INSTANCE_BEETHREE = 0,
  INSTANCE_FMVOICES,
  INSTANCE_HEVYMETL,
  INSTANCE_PERCFLUT,
  INSTANCE_RHODEY,
  INSTANCE_TUBEBELL,
  INSTANCE_WURLEY,
};

static const qjsx::ctor_def stkfm_ctors[] = {
  { "BeeThree", 0, INSTANCE_BEETHREE },
  { "FMVoices", 0, INSTANCE_FMVOICES },
  { "HevyMetl", 0, INSTANCE_HEVYMETL },
  { "PercFlut", 0, INSTANCE_PERCFLUT },
  { "Rhodey", 0, INSTANCE_RHODEY },
  { "TubeBell", 0, INSTANCE_TUBEBELL },
  { "Wurley", 0, INSTANCE_WURLEY },
};

/* FM instrument whose protected ADSRs and feedback gain are reachable.
 *
 *   setAdsr(i, a, d, s, r)  ADSR of operator i, times in seconds, s a level
 *   setFeedback(g)          gain of the twozero_ feedback filter
 */
struct FmTunable {
  virtual ~FmTunable() {}
  virtual void setAdsr(unsigned i, stk::StkFloat a, stk::StkFloat d, stk::StkFloat s, stk::StkFloat r) = 0;
  virtual void setFeedback(stk::StkFloat g) = 0;
};

template<class T> struct FmX : public T, public FmTunable {
  void
  setAdsr(unsigned i, stk::StkFloat a, stk::StkFloat d, stk::StkFloat s, stk::StkFloat r) {
    this->adsr_[i]->setAllTimes(a, d, s, r);
  }

  void
  setFeedback(stk::StkFloat g) {
    this->twozero_.setGain(g);
  }
};

static JSValue
js_stkfm_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkFMPtr fm;

  try {
    switch(magic) {
      case INSTANCE_BEETHREE: {
        fm = std::make_shared<FmX<stk::BeeThree>>();
        break;
      }
      case INSTANCE_FMVOICES: {
        fm = std::make_shared<FmX<stk::FMVoices>>();
        break;
      }
      case INSTANCE_HEVYMETL: {
        fm = std::make_shared<FmX<stk::HevyMetl>>();
        break;
      }
      case INSTANCE_PERCFLUT: {
        fm = std::make_shared<FmX<stk::PercFlut>>();
        break;
      }
      case INSTANCE_RHODEY: {
        fm = std::make_shared<FmX<stk::Rhodey>>();
        break;
      }
      case INSTANCE_TUBEBELL: {
        fm = std::make_shared<FmX<stk::TubeBell>>();
        break;
      }
      case INSTANCE_WURLEY: {
        fm = std::make_shared<FmX<stk::Wurley>>();
        break;
      }
    }
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkFMPtr>(ctx, new_target, js_stkfm_class_id, std::move(fm))))
    return obj;
  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkfm_ctors, magic));

  return obj;
}

enum {
  METHOD_FM_TICK = 0,
  METHOD_FM_NOTE_ON,
  METHOD_FM_NOTE_OFF,
  METHOD_FM_CONTROL_CHANGE,
  METHOD_FM_SET_FREQUENCY,
  METHOD_FM_KEY_ON,
  METHOD_FM_KEY_OFF,
  METHOD_FM_SET_RATIO,
  METHOD_FM_SET_GAIN,
  METHOD_FM_SET_MODULATION_SPEED,
  METHOD_FM_SET_MODULATION_DEPTH,
  METHOD_FM_SET_CONTROL1,
  METHOD_FM_SET_CONTROL2,
  METHOD_FM_CLEAR,
  METHOD_FM_SET_ADSR,
  METHOD_FM_SET_FEEDBACK,
};

/* stk::FM extends stk::Instrmnt(FM.h), so tick/noteOn/noteOff/
 * controlChange are the same inherited Instrmnt API js_stkinstrmnt_method
 * dispatches - mirrored here rather than shared since the opaque payload
 * type(StkFMPtr vs StkInstrmntPtr) differs. */
static JSValue
js_stkfm_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkFMPtr* fm;
  JSValue ret = JS_UNDEFINED;

  if(!(fm = qjsx::self<StkFMPtr>(ctx, this_val, js_stkfm_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_FM_TICK: {
      StkFramesPtr* a;
      uint32_t channel = 0;

      if(argc > 0 && (a = frames_opaque(argv[0]))) {
        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*a->get()).channels(), &channel))
          return JS_EXCEPTION;

        (*fm)->tick(*a->get(), channel);

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, (*fm)->channelsOut(), &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*fm)->tick(channel));
      break;
    }
    case METHOD_FM_NOTE_ON: {
      double frequency = 0, amplitude = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, frequency))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, amplitude))
        return JS_EXCEPTION;

      (*fm)->noteOn(frequency, amplitude);
      break;
    }
    case METHOD_FM_NOTE_OFF: {
      double amplitude = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, amplitude))
        return JS_EXCEPTION;

      (*fm)->noteOff(amplitude);
      break;
    }
    case METHOD_FM_CONTROL_CHANGE: {
      int32_t number = 0;
      double value = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, number))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, value))
        return JS_EXCEPTION;

      (*fm)->controlChange(number, value);
      break;
    }
    case METHOD_FM_KEY_ON:
      (*fm)->keyOn();
      break;
    case METHOD_FM_KEY_OFF:
      (*fm)->keyOff();
      break;
    case METHOD_FM_CLEAR:
      (*fm)->clear();
      break;
    case METHOD_FM_SET_ADSR:
    case METHOD_FM_SET_FEEDBACK: {
      FmTunable* bt;
      uint32_t index = 0;
      double a = 0, d = 0, sl = 0, r = 0;

      if(!(bt = dynamic_cast<FmTunable*>(fm->get())))
        return JS_ThrowTypeError(ctx, "%s is not available on this instrument", magic == METHOD_FM_SET_ADSR ? "setAdsr" : "setFeedback");

      if(magic == METHOD_FM_SET_FEEDBACK) {
        if(argc < 1)
          return JS_ThrowTypeError(ctx, "setFeedback requires a gain");
        if(qjsx::args(ctx, argc, argv, a))
          return JS_EXCEPTION;
        bt->setFeedback(a);
        break;
      }

      if(argc < 5)
        return JS_ThrowTypeError(ctx, "setAdsr requires an operator index, attack, decay, sustain and release");
      if(qjsx::args(ctx, argc, argv, index, a, d, sl, r))
        return JS_EXCEPTION;
      if(index > 3)
        return JS_ThrowRangeError(ctx, "operator index must be 0 to 3");

      bt->setAdsr(index, a, d, sl, r);
      break;
    }
    case METHOD_FM_SET_RATIO:
    case METHOD_FM_SET_GAIN: {
      /* setRatio(waveIndex, ratio), setGain(waveIndex, gain): waveIndex 0 to 3 */
      uint32_t index = 0;
      double value = 0;
      if(argc < 2)
        return JS_ThrowTypeError(ctx, "%s requires an operator index and a value", magic == METHOD_FM_SET_RATIO ? "setRatio" : "setGain");
      if(qjsx::args(ctx, argc, argv, index, value))
        return JS_EXCEPTION;
      if(index > 3)
        return JS_ThrowRangeError(ctx, "operator index must be 0 to 3");

      if(magic == METHOD_FM_SET_RATIO)
        (*fm)->setRatio(index, value);
      else
        (*fm)->setGain(index, value);
      break;
    }
    default: {
      double v = 0;
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "argument required");
      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      switch(magic) {
        case METHOD_FM_SET_FREQUENCY: (*fm)->setFrequency(v); break;
        case METHOD_FM_SET_MODULATION_SPEED: (*fm)->setModulationSpeed(v); break;
        case METHOD_FM_SET_MODULATION_DEPTH: (*fm)->setModulationDepth(v); break;
        case METHOD_FM_SET_CONTROL1: (*fm)->setControl1(v); break;
        case METHOD_FM_SET_CONTROL2: (*fm)->setControl2(v); break;
      }
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkfm_class = {
  .class_name = "StkFM",
  .finalizer = qjsx::finalize<StkFMPtr, js_stkfm_class_id>,
};

static const JSCFunctionListEntry js_stkfm_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 0, guarded<js_stkfm_method>, METHOD_FM_TICK),
  JS_CFUNC_MAGIC_DEF("noteOn", 2, guarded<js_stkfm_method>, METHOD_FM_NOTE_ON),
  JS_CFUNC_MAGIC_DEF("noteOff", 1, guarded<js_stkfm_method>, METHOD_FM_NOTE_OFF),
  JS_CFUNC_MAGIC_DEF("controlChange", 2, guarded<js_stkfm_method>, METHOD_FM_CONTROL_CHANGE),
  JS_CFUNC_MAGIC_DEF("setFrequency", 1, guarded<js_stkfm_method>, METHOD_FM_SET_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("keyOn", 0, guarded<js_stkfm_method>, METHOD_FM_KEY_ON),
  JS_CFUNC_MAGIC_DEF("keyOff", 0, guarded<js_stkfm_method>, METHOD_FM_KEY_OFF),
  JS_CFUNC_MAGIC_DEF("setRatio", 2, guarded<js_stkfm_method>, METHOD_FM_SET_RATIO),
  JS_CFUNC_MAGIC_DEF("setGain", 2, guarded<js_stkfm_method>, METHOD_FM_SET_GAIN),
  JS_CFUNC_MAGIC_DEF("setModulationSpeed", 1, guarded<js_stkfm_method>, METHOD_FM_SET_MODULATION_SPEED),
  JS_CFUNC_MAGIC_DEF("setModulationDepth", 1, guarded<js_stkfm_method>, METHOD_FM_SET_MODULATION_DEPTH),
  JS_CFUNC_MAGIC_DEF("setControl1", 1, guarded<js_stkfm_method>, METHOD_FM_SET_CONTROL1),
  JS_CFUNC_MAGIC_DEF("setControl2", 1, guarded<js_stkfm_method>, METHOD_FM_SET_CONTROL2),
  JS_CFUNC_MAGIC_DEF("clear", 0, guarded<js_stkfm_method>, METHOD_FM_CLEAR),
  JS_CFUNC_MAGIC_DEF("setAdsr", 5, guarded<js_stkfm_method>, METHOD_FM_SET_ADSR),
  JS_CFUNC_MAGIC_DEF("setFeedback", 1, guarded<js_stkfm_method>, METHOD_FM_SET_FEEDBACK),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "StkFM", JS_PROP_CONFIGURABLE),
};

void
js_stk_fm_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, stkfm_ctors);
  JS_AddModuleExport(ctx, m, "FM");
}

void
js_stk_fm_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkfm_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkfm_class_id, &js_stkfm_class);

  stkfm_ctor = JS_NewObject(ctx);
  stkfm_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkfm_proto, js_stkfm_funcs, countof(js_stkfm_funcs));

  JS_SetClassProto(ctx, js_stkfm_class_id, stkfm_proto);

  if(m) {
    qjsx::bind_ctors(ctx, m, js_stkfm_constructor, stkfm_proto, stkfm_ctors);

    JS_SetModuleExport(ctx, m, "FM", stkfm_ctor);
  }
}

} // namespace stkjs
