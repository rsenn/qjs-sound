/* the Effect classes */
#include "common.hpp"

namespace stkjs {

static JSClassID js_stkeffect_class_id;
static JSValue stkeffect_proto;
static JSValue stkeffect_ctor;

enum {
  INSTANCE_CHORUS = 0,
  INSTANCE_ECHO,
  INSTANCE_FREEVERB,
  INSTANCE_JCREV,
  INSTANCE_LENTPITSHIFT,
  INSTANCE_NREV,
  INSTANCE_PITSHIFT,
  INSTANCE_PRCREV,
};

static const qjsx::ctor_def stkeffect_ctors[] = {
  { "Chorus", 0, INSTANCE_CHORUS },
  { "Echo", 0, INSTANCE_ECHO },
  { "FreeVerb", 0, INSTANCE_FREEVERB },
  { "JCRev", 0, INSTANCE_JCREV },
  { "LentPitShift", 0, INSTANCE_LENTPITSHIFT },
  { "NRev", 0, INSTANCE_NREV },
  { "PitShift", 0, INSTANCE_PITSHIFT },
  { "PRCRev", 0, INSTANCE_PRCREV },
};

static JSValue
js_stkeffect_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkEffectPtr e;
  double arg = 0;
  int32_t tmax = stk::RT_BUFFER_SIZE;

  if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, arg))
    return JS_EXCEPTION;
  if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, tmax))
    return JS_EXCEPTION;

  try {
    switch(magic) {
      case INSTANCE_CHORUS: {
        if(argc > 0 && arg <= 0)
          return JS_ThrowRangeError(ctx, "Chorus delay cannot be zero");
        e = std::make_shared<stk::Chorus>(argc > 0 ? arg : 6000);
        break;
      }
      case INSTANCE_ECHO: {
        if(argc > 0 && arg <= 0)
          return JS_ThrowRangeError(ctx, "Echo delay cannot be zero");
        e = std::make_shared<stk::Echo>(argc > 0 ? arg : stk::Stk::sampleRate());
        break;
      }
      case INSTANCE_FREEVERB: {
        e = std::make_shared<stk::FreeVerb>();
        break;
      }
      case INSTANCE_JCREV: {
        e = std::make_shared<stk::JCRev>(argc > 0 ? arg : 1.0);
        break;
      }
      case INSTANCE_LENTPITSHIFT: {
        e = std::make_shared<stk::LentPitShift>(argc > 0 ? arg : 1.0, tmax);
        break;
      }
      case INSTANCE_NREV: {
        e = std::make_shared<stk::NRev>(argc > 0 ? arg : 1.0);
        break;
      }
      case INSTANCE_PITSHIFT: {
        e = std::make_shared<stk::PitShift>();
        break;
      }
      case INSTANCE_PRCREV: {
        e = std::make_shared<stk::PRCRev>(argc > 0 ? arg : 1.0);
        break;
      }
    }
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkEffectPtr>(ctx, new_target, js_stkeffect_class_id, std::move(e))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkeffect_ctors, magic));

  return obj;
}

enum {
  METHOD_EFFECT_TICK = 0,
  METHOD_EFFECT_SET_MIX,
  METHOD_EFFECT_CLEAR,
  METHOD_EFFECT_SET_DELAY,
  METHOD_EFFECT_SET_MAX_DELAY,
};

static JSValue
js_stkeffect_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkEffectPtr* e;
  JSValue ret = JS_UNDEFINED;

  if(!(e = qjsx::self<StkEffectPtr>(ctx, this_val, js_stkeffect_class_id)))
    return JS_EXCEPTION;

  stk::Effect* eff = e->get();

  switch(magic) {
    case METHOD_EFFECT_TICK: {
      StkFramesPtr* a;

      if((a = frames_opaque(argv[0]))) {
        uint32_t channel = 0;
        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*a->get()).channels(), &channel))
          return JS_EXCEPTION;

        /* Effect subclasses don't share a common virtual tick() either, so
         * dispatch by type same as the scalar path below. */
        qjsx::dispatch<stk::FreeVerb, stk::JCRev, stk::PRCRev, stk::NRev, stk::Chorus, stk::Echo, stk::PitShift, stk::LentPitShift>(eff,
          [&](auto* p) { p->tick(*a->get(), channel); });

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      double in1 = 0, in2 = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, in1))
        return JS_EXCEPTION;
      if(argc > 1 && qjsx::args_from(ctx, 1, argc, argv, in2))
        return JS_EXCEPTION;

      /* Effect subclasses don't share a common tick() signature(some are
       * mono, some stereo, FreeVerb takes two inputs), so dispatch by type
       * and then read back through the(shared) lastFrame() accessor. */
      qjsx::dispatch<stk::FreeVerb, stk::JCRev, stk::PRCRev, stk::NRev, stk::Chorus, stk::Echo, stk::PitShift, stk::LentPitShift>(eff,
        [&](auto* p) {
          if constexpr(std::is_same_v<decltype(p), stk::FreeVerb*>)
            p->tick(in1, in2);
          else
            p->tick(in1);
        });

      const stk::StkFrames& last = eff->lastFrame();
      unsigned int nch;

      if((nch = eff->channelsOut()) > 1) {
        JSValue arr = JS_NewArray(ctx);
        for(unsigned int c = 0; c < nch; c++)
          JS_SetPropertyUint32(ctx, arr, c, JS_NewFloat64(ctx, last[c]));
        ret = arr;
      } else {
        ret = JS_NewFloat64(ctx, last[0]);
      }

      break;
    }
    case METHOD_EFFECT_SET_MIX: {
      double mix = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, mix))
        return JS_EXCEPTION;
      eff->setEffectMix(mix);
      break;
    }
    case METHOD_EFFECT_CLEAR: {
      eff->clear();
      break;
    }
    case METHOD_EFFECT_SET_DELAY:
    case METHOD_EFFECT_SET_MAX_DELAY: {
      double n = 0;
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "%s requires an argument", magic == METHOD_EFFECT_SET_DELAY ? "setDelay" : "setMaximumDelay");
      if(qjsx::args(ctx, argc, argv, n))
        return JS_EXCEPTION;
      if(n < 0)
        return JS_ThrowRangeError(ctx, "delay must not be negative");

      if(!qjsx::dispatch<stk::Echo>(eff, [&](auto* p) {
           if(magic == METHOD_EFFECT_SET_DELAY)
             p->setDelay(static_cast<unsigned long>(n));
           else
             p->setMaximumDelay(static_cast<unsigned long>(n));
         }))
        return JS_ThrowTypeError(ctx, "%s is not supported by this effect", magic == METHOD_EFFECT_SET_DELAY ? "setDelay" : "setMaximumDelay");
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkeffect_class = {
  .class_name = "Effect",
  .finalizer = qjsx::finalize<StkEffectPtr, js_stkeffect_class_id>,
};

static const JSCFunctionListEntry js_stkeffect_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 1, guarded<js_stkeffect_method>, METHOD_EFFECT_TICK),
  JS_CFUNC_MAGIC_DEF("setEffectMix", 1, guarded<js_stkeffect_method>, METHOD_EFFECT_SET_MIX),
  JS_CFUNC_MAGIC_DEF("clear", 0, guarded<js_stkeffect_method>, METHOD_EFFECT_CLEAR),
  JS_CFUNC_MAGIC_DEF("setDelay", 1, guarded<js_stkeffect_method>, METHOD_EFFECT_SET_DELAY),
  JS_CFUNC_MAGIC_DEF("setMaximumDelay", 1, guarded<js_stkeffect_method>, METHOD_EFFECT_SET_MAX_DELAY),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Effect", JS_PROP_CONFIGURABLE),
};

void
js_stk_effect_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, stkeffect_ctors);
  JS_AddModuleExport(ctx, m, "Effect");
}

void
js_stk_effect_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkeffect_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkeffect_class_id, &js_stkeffect_class);

  stkeffect_ctor = JS_NewObject(ctx); // JS_NewCFunction2(ctx, js_stkeffect_constructor,
                                      // "Generator", 1, JS_CFUNC_constructor, 0);
  stkeffect_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkeffect_proto, js_stkeffect_funcs, countof(js_stkeffect_funcs));

  JS_SetClassProto(ctx, js_stkeffect_class_id, stkeffect_proto);

  if(m) {
    qjsx::bind_ctors(ctx, m, js_stkeffect_constructor, stkeffect_proto, stkeffect_ctors);

    JS_SetModuleExport(ctx, m, "Effect", stkeffect_ctor);
  }
}

} // namespace stkjs
