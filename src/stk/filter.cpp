/* the Filter classes */
#include "common.hpp"

namespace stkjs {

static JSClassID js_stkfilter_class_id;
static JSValue stkfilter_proto;
static JSValue stkfilter_ctor;

enum {
  INSTANCE_BIQUAD = 0,
  INSTANCE_DELAY,
  INSTANCE_DELAY_A,
  INSTANCE_DELAY_L,
  INSTANCE_FIR,
  INSTANCE_FORM_SWEP,
  INSTANCE_IIR,
  INSTANCE_ONE_POLE,
  INSTANCE_ONE_ZERO,
  INSTANCE_POLE_ZERO,
  INSTANCE_TAP_DELAY,
  INSTANCE_TWO_POLE,
  INSTANCE_TWO_ZERO,
};

static const qjsx::ctor_def stkfilter_ctors[] = {
  { "BiQuad", 0, INSTANCE_BIQUAD },
  { "DelayA", 0, INSTANCE_DELAY_A },
  { "DelayL", 0, INSTANCE_DELAY_L },
  { "Delay", 0, INSTANCE_DELAY },
  { "Fir", 1, INSTANCE_FIR },
  { "FormSwep", 0, INSTANCE_FORM_SWEP },
  { "Iir", 0, INSTANCE_IIR },
  { "OnePole", 0, INSTANCE_ONE_POLE },
  { "OneZero", 0, INSTANCE_ONE_ZERO },
  { "PoleZero", 0, INSTANCE_POLE_ZERO },
  { "TapDelay", 0, INSTANCE_TAP_DELAY },
  { "TwoPole", 0, INSTANCE_TWO_POLE },
  { "TwoZero", 0, INSTANCE_TWO_ZERO },
};

static JSValue
js_stkfilter_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkFilterPtr f;

  try {
    switch(magic) {
      case INSTANCE_DELAY:
      case INSTANCE_DELAY_A:
      case INSTANCE_DELAY_L: {
        double delay = 0, maxDelay = 4095;
        if(qjsx::args_from(ctx, 0, argc, argv, delay))
          return JS_EXCEPTION;
        if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, maxDelay))
          return JS_EXCEPTION;

        if(delay < 0 || maxDelay < 0)
          return JS_ThrowRangeError(ctx, "delay and maximum delay must not be negative");

        switch(magic) {
          case INSTANCE_DELAY: {
            f = std::make_shared<stk::Delay>(static_cast<unsigned long>(delay), static_cast<unsigned long>(maxDelay));
            break;
          }
          case INSTANCE_DELAY_A: {
            f = std::make_shared<stk::DelayA>(delay, maxDelay);
            break;
          }
          case INSTANCE_DELAY_L: {
            f = std::make_shared<stk::DelayL>(delay, maxDelay);
            break;
          }
        }

        break;
      }

      case INSTANCE_FIR: {
        if(argc > 0) {
          std::vector<double> coeff;
          if(qjsx::read_array(ctx, argv[0], coeff))
            return JS_EXCEPTION;
          f = std::make_shared<stk::Fir>(coeff);
        } else {
          f = std::make_shared<stk::Fir>();
        }

        break;
      }
      case INSTANCE_IIR: {
        std::vector<double> acoeff, bcoeff;

        if(argc > 0) {
          if(qjsx::read_array(ctx, argv[0], bcoeff) || (argc > 1 && qjsx::read_array(ctx, argv[1], acoeff)))
            return JS_EXCEPTION;

          f = std::make_shared<stk::Iir>(bcoeff, acoeff);
        } else {
          f = std::make_shared<stk::Iir>();
        }

        break;
      }
      case INSTANCE_TAP_DELAY: {
        std::vector<unsigned long> taps;

        if(argc > 0) {
          uint32_t maxDelay = 4095;
          std::vector<uint32_t> tapValues;

          if(qjsx::read_array(ctx, argv[0], tapValues))
            return JS_EXCEPTION;
          taps.assign(tapValues.begin(), tapValues.end());
          if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, maxDelay))
            return JS_EXCEPTION;

          f = std::make_shared<stk::TapDelay>(taps, maxDelay);
        } else {
          f = std::make_shared<stk::TapDelay>();
        }

        break;
      }

      default: {
        double arg = 0;
        if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, arg))
          return JS_EXCEPTION;

        switch(magic) {
          case INSTANCE_BIQUAD: {
            f = std::make_shared<stk::BiQuad>();
            break;
          }
          case INSTANCE_FORM_SWEP: {
            f = std::make_shared<stk::FormSwep>();
            break;
          }
          case INSTANCE_ONE_POLE: {
            f = std::make_shared<stk::OnePole>(arg);
            break;
          }
          case INSTANCE_ONE_ZERO: {
            f = std::make_shared<stk::OneZero>(arg);
            break;
          }
          case INSTANCE_POLE_ZERO: {
            f = std::make_shared<stk::PoleZero>();
            break;
          }
          case INSTANCE_TWO_POLE: {
            f = std::make_shared<stk::TwoPole>();
            break;
          }
          case INSTANCE_TWO_ZERO: {
            f = std::make_shared<stk::TwoZero>();
            break;
          }
        }

        break;
      }
    }
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkFilterPtr>(ctx, new_target, js_stkfilter_class_id, std::move(f))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkfilter_ctors, magic));

  return obj;
}

enum {
  METHOD_FILTER_TICK = 0,
  METHOD_FILTER_SET_GAIN,
  METHOD_FILTER_GET_GAIN,
  METHOD_FILTER_CLEAR,
  METHOD_FILTER_SET_COEFFICIENTS,
  METHOD_FILTER_SET_POLE,
  METHOD_FILTER_SET_ZERO,
  METHOD_FILTER_SET_ALLPASS,
  METHOD_FILTER_SET_BLOCK_ZERO,
  METHOD_FILTER_SET_RESONANCE,
  METHOD_FILTER_SET_NOTCH,
  METHOD_FILTER_SET_LOWPASS,
  METHOD_FILTER_SET_HIGHPASS,
  METHOD_FILTER_SET_BANDPASS,
  METHOD_FILTER_SET_BANDREJECT,
  METHOD_FILTER_SET_BIQUAD_ALLPASS,
  METHOD_FILTER_SET_EQUAL_GAIN_ZEROES,
  METHOD_FILTER_SET_DELAY,
  METHOD_FILTER_GET_DELAY,
  METHOD_FILTER_SET_MAX_DELAY,
  METHOD_FILTER_GET_MAX_DELAY,
  METHOD_FILTER_TAP_IN,
  METHOD_FILTER_TAP_OUT,
  METHOD_FILTER_ADD_TO,
  METHOD_FILTER_NEXT_OUT,
  METHOD_FILTER_ENERGY,
  METHOD_FILTER_SET_TAP_DELAYS,
  METHOD_FILTER_GET_TAP_DELAYS,
};

static const char* const stkfilter_method_names[] = {
  "tick", "setGain", "getGain", "clear", "setCoefficients", "setPole", "setZero", "setAllpass", "setBlockZero",
  "setResonance", "setNotch", "setLowPass", "setHighPass", "setBandPass", "setBandReject", "setAllPass",
  "setEqualGainZeroes", "setDelay", "getDelay", "setMaximumDelay", "getMaximumDelay", "tapIn", "tapOut", "addTo",
  "nextOut", "energy", "setTapDelays", "getTapDelays",
};

/* number of numeric arguments each setter takes before its optional ones; -1 for setCoefficients,
 * whose count depends on the filter */
static const int stkfilter_method_args[] = {
  1, 1, 0, 0, -1, 1, 1, 1, 0, 2, 2, 1, 1, 2, 2, 2, 0, 1, 0, 1, 0, 2, 1, 2, 0, 0, 0, 0,
};

static JSValue
js_stkfilter_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkFilterPtr* f;
  JSValue ret = JS_UNDEFINED;

  if(!(f = qjsx::self<StkFilterPtr>(ctx, this_val, js_stkfilter_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_FILTER_TICK: {
      StkFramesPtr* a;

      if((a = frames_opaque(argv[0]))) {
        uint32_t channel = 0;
        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*a->get()).channels(), &channel))
          return JS_EXCEPTION;

        (*f)->tick(*a->get(), channel);

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      double input = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, input))
        return JS_EXCEPTION;

      /* Filter subclasses only expose a polymorphic StkFrames& tick(); route a
       * single sample through a one-frame buffer so any filter type works here. */
      stk::StkFrames frame(1, 1);
      frame[0] = input;
      (*f)->tick(frame, 0);

      ret = JS_NewFloat64(ctx, frame[0]);
      break;
    }
    case METHOD_FILTER_GET_GAIN: {
      ret = JS_NewFloat64(ctx, (*f)->getGain());
      break;
    }
    case METHOD_FILTER_CLEAR: {
      (*f)->clear();
      break;
    }
    case METHOD_FILTER_SET_TAP_DELAYS: {
      std::vector<uint32_t> taps;

      if(argc < 1 || qjsx::read_array(ctx, argv[0], taps))
        return argc < 1 ? JS_ThrowTypeError(ctx, "setTapDelays requires an array") : JS_EXCEPTION;

      if(!qjsx::dispatch<stk::TapDelay>(f->get(), [&](auto* p) { p->setTapDelays(std::vector<unsigned long>(taps.begin(), taps.end())); }))
        return JS_ThrowTypeError(ctx, "setTapDelays is not supported by this filter");
      break;
    }
    case METHOD_FILTER_GET_TAP_DELAYS: {
      std::vector<unsigned long> taps;

      if(!qjsx::dispatch<stk::TapDelay>(f->get(), [&](auto* p) { taps = p->getTapDelays(); }))
        return JS_ThrowTypeError(ctx, "getTapDelays is not supported by this filter");

      ret = JS_NewArray(ctx);
      for(size_t i = 0; i < taps.size(); i++)
        JS_SetPropertyUint32(ctx, ret, i, JS_NewFloat64(ctx, static_cast<double>(taps[i])));
      break;
    }
    default: {
      /* the other setters exist on some filter types only: each is dispatched by type and any
       * other filter throws a TypeError; trailing arguments are the optional ones of the C++ call */
      stk::Filter* flt = f->get();
      const char* name = stkfilter_method_names[magic];
      double v[5] = {0, 0, 0, 0, 0};
      int need = stkfilter_method_args[magic];
      bool matched = false, flag = false;

      if(magic == METHOD_FILTER_SET_COEFFICIENTS) {
        if(!(need = dynamic_cast<stk::BiQuad*>(flt) ? 5
                    : dynamic_cast<stk::TwoPole*>(flt) || dynamic_cast<stk::TwoZero*>(flt) || dynamic_cast<stk::PoleZero*>(flt) ? 3
                    : dynamic_cast<stk::OnePole*>(flt) || dynamic_cast<stk::OneZero*>(flt) ? 2
                                                                                           : 0))
          return JS_ThrowTypeError(ctx, "%s is not supported by this filter", name);
      }

      if(argc < need)
        return JS_ThrowTypeError(ctx, "%s requires %d arguments", name, need);

      for(int i = 0; i < need; i++)
        if(JS_ToFloat64(ctx, &v[i], argv[i]))
          return JS_EXCEPTION;

      /* optional last argument: radius normalisation, clearState, or a default pole/Q */
      double opt = 0;
      bool has_opt;
      if((has_opt = argc > need && !JS_IsUndefined(argv[need]))) {
        flag = JS_ToBool(ctx, argv[need]) > 0;
        if(magic == METHOD_FILTER_SET_BLOCK_ZERO || magic == METHOD_FILTER_SET_LOWPASS || magic == METHOD_FILTER_SET_HIGHPASS) {
          if(JS_ToFloat64(ctx, &opt, argv[need]))
            return JS_EXCEPTION;
        }
      }

      switch(magic) {
        case METHOD_FILTER_SET_GAIN:
          (*f)->setGain(v[0]);
          matched = true;
          break;
        case METHOD_FILTER_SET_COEFFICIENTS:
          if(need == 5)
            matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], v[2], v[3], v[4], flag); });
          else if(need == 3)
            matched = qjsx::dispatch<stk::TwoPole>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], v[2], flag); }) ||
                      qjsx::dispatch<stk::TwoZero>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], v[2], flag); }) ||
                      qjsx::dispatch<stk::PoleZero>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], v[2], flag); });
          else
            matched = qjsx::dispatch<stk::OnePole>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], flag); }) ||
                      qjsx::dispatch<stk::OneZero>(flt, [&](auto* p) { p->setCoefficients(v[0], v[1], flag); });
          break;
        case METHOD_FILTER_SET_POLE:
          matched = qjsx::dispatch<stk::OnePole>(flt, [&](auto* p) { p->setPole(v[0]); });
          break;
        case METHOD_FILTER_SET_ZERO:
          matched = qjsx::dispatch<stk::OneZero>(flt, [&](auto* p) { p->setZero(v[0]); });
          break;
        case METHOD_FILTER_SET_ALLPASS:
          matched = qjsx::dispatch<stk::PoleZero>(flt, [&](auto* p) { p->setAllpass(v[0]); });
          break;
        case METHOD_FILTER_SET_BLOCK_ZERO:
          matched = qjsx::dispatch<stk::PoleZero>(flt, [&](auto* p) { p->setBlockZero(has_opt ? opt : 0.99); });
          break;
        case METHOD_FILTER_SET_RESONANCE:
          matched = qjsx::dispatch<stk::TwoPole, stk::BiQuad>(flt, [&](auto* p) { p->setResonance(v[0], v[1], flag); });
          break;
        case METHOD_FILTER_SET_NOTCH:
          matched = qjsx::dispatch<stk::TwoZero, stk::BiQuad>(flt, [&](auto* p) { p->setNotch(v[0], v[1]); });
          break;
        case METHOD_FILTER_SET_LOWPASS:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { has_opt ? p->setLowPass(v[0], opt) : p->setLowPass(v[0]); });
          break;
        case METHOD_FILTER_SET_HIGHPASS:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { has_opt ? p->setHighPass(v[0], opt) : p->setHighPass(v[0]); });
          break;
        case METHOD_FILTER_SET_BANDPASS:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { p->setBandPass(v[0], v[1]); });
          break;
        case METHOD_FILTER_SET_BANDREJECT:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { p->setBandReject(v[0], v[1]); });
          break;
        case METHOD_FILTER_SET_BIQUAD_ALLPASS:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { p->setAllPass(v[0], v[1]); });
          break;
        case METHOD_FILTER_SET_EQUAL_GAIN_ZEROES:
          matched = qjsx::dispatch<stk::BiQuad>(flt, [&](auto* p) { p->setEqualGainZeroes(); });
          break;
        case METHOD_FILTER_SET_DELAY:
          if(v[0] < 0)
            return JS_ThrowRangeError(ctx, "delay must not be negative");
          matched = qjsx::dispatch<stk::Delay>(flt, [&](auto* p) { p->setDelay(static_cast<unsigned long>(v[0])); }) ||
                    qjsx::dispatch<stk::DelayA, stk::DelayL>(flt, [&](auto* p) { p->setDelay(v[0]); });
          break;
        case METHOD_FILTER_GET_DELAY:
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, static_cast<double>(p->getDelay())); });
          break;
        case METHOD_FILTER_SET_MAX_DELAY:
          if(v[0] < 0)
            return JS_ThrowRangeError(ctx, "maximum delay must not be negative");
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL, stk::TapDelay>(flt, [&](auto* p) { p->setMaximumDelay(static_cast<unsigned long>(v[0])); });
          break;
        case METHOD_FILTER_GET_MAX_DELAY:
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, static_cast<double>(p->getMaximumDelay())); });
          break;
        case METHOD_FILTER_TAP_IN:
          if(v[1] < 0)
            return JS_ThrowRangeError(ctx, "tap delay must not be negative");
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL>(flt, [&](auto* p) { p->tapIn(v[0], static_cast<unsigned long>(v[1])); });
          break;
        case METHOD_FILTER_TAP_OUT:
          if(v[0] < 0)
            return JS_ThrowRangeError(ctx, "tap delay must not be negative");
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, p->tapOut(static_cast<unsigned long>(v[0]))); });
          break;
        case METHOD_FILTER_ADD_TO:
          if(v[1] < 0)
            return JS_ThrowRangeError(ctx, "tap delay must not be negative");
          matched = qjsx::dispatch<stk::Delay>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, p->addTo(v[0], static_cast<unsigned long>(v[1]))); });
          break;
        case METHOD_FILTER_NEXT_OUT:
          matched = qjsx::dispatch<stk::Delay, stk::DelayA, stk::DelayL>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, p->nextOut()); });
          break;
        case METHOD_FILTER_ENERGY:
          matched = qjsx::dispatch<stk::Delay>(flt, [&](auto* p) { ret = JS_NewFloat64(ctx, p->energy()); });
          break;
      }

      if(!matched)
        return JS_ThrowTypeError(ctx, "%s is not supported by this filter", name);
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkfilter_class = {
  .class_name = "Filter",
  .finalizer = qjsx::finalize<StkFilterPtr, js_stkfilter_class_id>,
};

static const JSCFunctionListEntry js_stkfilter_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 1, guarded<js_stkfilter_method>, METHOD_FILTER_TICK),
  JS_CFUNC_MAGIC_DEF("setGain", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_GAIN),
  JS_CFUNC_MAGIC_DEF("getGain", 0, guarded<js_stkfilter_method>, METHOD_FILTER_GET_GAIN),
  JS_CFUNC_MAGIC_DEF("clear", 0, guarded<js_stkfilter_method>, METHOD_FILTER_CLEAR),
  JS_CFUNC_MAGIC_DEF("setCoefficients", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_COEFFICIENTS),
  JS_CFUNC_MAGIC_DEF("setPole", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_POLE),
  JS_CFUNC_MAGIC_DEF("setZero", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_ZERO),
  JS_CFUNC_MAGIC_DEF("setAllpass", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_ALLPASS),
  JS_CFUNC_MAGIC_DEF("setBlockZero", 0, guarded<js_stkfilter_method>, METHOD_FILTER_SET_BLOCK_ZERO),
  JS_CFUNC_MAGIC_DEF("setResonance", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_RESONANCE),
  JS_CFUNC_MAGIC_DEF("setNotch", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_NOTCH),
  JS_CFUNC_MAGIC_DEF("setLowPass", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_LOWPASS),
  JS_CFUNC_MAGIC_DEF("setHighPass", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_HIGHPASS),
  JS_CFUNC_MAGIC_DEF("setBandPass", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_BANDPASS),
  JS_CFUNC_MAGIC_DEF("setBandReject", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_BANDREJECT),
  JS_CFUNC_MAGIC_DEF("setAllPass", 2, guarded<js_stkfilter_method>, METHOD_FILTER_SET_BIQUAD_ALLPASS),
  JS_CFUNC_MAGIC_DEF("setEqualGainZeroes", 0, guarded<js_stkfilter_method>, METHOD_FILTER_SET_EQUAL_GAIN_ZEROES),
  JS_CFUNC_MAGIC_DEF("setDelay", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_DELAY),
  JS_CFUNC_MAGIC_DEF("getDelay", 0, guarded<js_stkfilter_method>, METHOD_FILTER_GET_DELAY),
  JS_CFUNC_MAGIC_DEF("setMaximumDelay", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_MAX_DELAY),
  JS_CFUNC_MAGIC_DEF("getMaximumDelay", 0, guarded<js_stkfilter_method>, METHOD_FILTER_GET_MAX_DELAY),
  JS_CFUNC_MAGIC_DEF("tapIn", 2, guarded<js_stkfilter_method>, METHOD_FILTER_TAP_IN),
  JS_CFUNC_MAGIC_DEF("tapOut", 1, guarded<js_stkfilter_method>, METHOD_FILTER_TAP_OUT),
  JS_CFUNC_MAGIC_DEF("addTo", 2, guarded<js_stkfilter_method>, METHOD_FILTER_ADD_TO),
  JS_CFUNC_MAGIC_DEF("nextOut", 0, guarded<js_stkfilter_method>, METHOD_FILTER_NEXT_OUT),
  JS_CFUNC_MAGIC_DEF("energy", 0, guarded<js_stkfilter_method>, METHOD_FILTER_ENERGY),
  JS_CFUNC_MAGIC_DEF("setTapDelays", 1, guarded<js_stkfilter_method>, METHOD_FILTER_SET_TAP_DELAYS),
  JS_CFUNC_MAGIC_DEF("getTapDelays", 0, guarded<js_stkfilter_method>, METHOD_FILTER_GET_TAP_DELAYS),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Filter", JS_PROP_CONFIGURABLE),
};

void
js_stk_filter_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, stkfilter_ctors);
  JS_AddModuleExport(ctx, m, "Filter");
}

void
js_stk_filter_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkfilter_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkfilter_class_id, &js_stkfilter_class);

  stkfilter_ctor = JS_NewObject(ctx); // JS_NewCFunction2(ctx, js_stkfilter_constructor,
                                      // "Generator", 1, JS_CFUNC_constructor, 0);
  stkfilter_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkfilter_proto, js_stkfilter_funcs, countof(js_stkfilter_funcs));

  JS_SetClassProto(ctx, js_stkfilter_class_id, stkfilter_proto);

  if(m)
    qjsx::bind_ctors(ctx, m, js_stkfilter_constructor, stkfilter_proto, stkfilter_ctors);

  if(m)
    JS_SetModuleExport(ctx, m, "Filter", stkfilter_ctor);
}

} // namespace stkjs
