/* the Function classes */
#include "common.hpp"

namespace stkjs {

static JSClassID js_stkfunction_class_id;
static JSValue stkfunction_proto;
static JSValue stkfunction_ctor;

enum {
  INSTANCE_CUBIC = 0,
  INSTANCE_BOWTABLE,
  INSTANCE_JETTABLE,
  INSTANCE_REEDTABLE,
};

static const qjsx::ctor_def stkfunction_ctors[] = {
  { "Cubic", 0, INSTANCE_CUBIC },
  { "BowTable", 0, INSTANCE_BOWTABLE },
  { "JetTable", 0, INSTANCE_JETTABLE },
  { "ReedTable", 0, INSTANCE_REEDTABLE },
};

static JSValue
js_stkfunction_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  StkFunctionPtr g;

  try {
    switch(magic) {
      case INSTANCE_CUBIC: {
        g = std::make_shared<stk::Cubic>();
        break;
      }
      case INSTANCE_BOWTABLE: {
        g = std::make_shared<stk::BowTable>();
        break;
      }
      case INSTANCE_JETTABLE: {
        g = std::make_shared<stk::JetTable>();
        break;
      }
      case INSTANCE_REEDTABLE: {
        g = std::make_shared<stk::ReedTable>();
        break;
      }
    }
  } catch(stk::StkError& err) {
    return js_throw_stkerror(ctx, err);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkFunctionPtr>(ctx, new_target, js_stkfunction_class_id, std::move(g))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(stkfunction_ctors, magic));

  return obj;
}

enum {
  METHOD_FUNCTION_TICK = 0,
  METHOD_FUNCTION_SET_A1,
  METHOD_FUNCTION_SET_A2,
  METHOD_FUNCTION_SET_A3,
  METHOD_FUNCTION_SET_GAIN,
  METHOD_FUNCTION_SET_THRESHOLD,
  METHOD_FUNCTION_SET_OFFSET,
  METHOD_FUNCTION_SET_SLOPE,
  METHOD_FUNCTION_SET_MIN_OUTPUT,
  METHOD_FUNCTION_SET_MAX_OUTPUT,
};

static JSValue
js_stkfunction_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkFunctionPtr* g;
  JSValue ret = JS_UNDEFINED;

  if(!(g = qjsx::self<StkFunctionPtr>(ctx, this_val, js_stkfunction_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_FUNCTION_TICK: {
      StkFramesPtr* a;

      if((a = frames_opaque(argv[0]))) {
        uint32_t channel = 0;
        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, (*a->get()).channels(), &channel))
          return JS_EXCEPTION;

        /* stk::Function doesn't declare a virtual StkFrames& tick(), so
         * dispatch to the overload of each bound subclass. */
        stk::StkFrames& frames = *a->get();

        /* BowTable::tick(StkFrames&) limits the output to 1 only, where
         * tick(StkFloat) keeps it within minOutput..maxOutput: use the latter. */
        if(stk::BowTable* bow = dynamic_cast<stk::BowTable*>(g->get())) {
          for(size_t i = 0; i < frames.frames(); i++)
            frames(i, channel) = bow->tick(frames(i, channel));

          ret = JS_DupValue(ctx, argv[0]);
          break;
        }

        if(!qjsx::dispatch<stk::Cubic, stk::JetTable, stk::ReedTable>(
               *g, [&](auto* p) { p->tick(frames, channel); }))
          return JS_ThrowTypeError(ctx, "tick(frames) is not supported by this function");

        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      double input = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, input))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, (*g)->tick(input));
      break;
    }
    /* Cubic-specific shaping controls(Cubic is presently the only bound
     * stk::Function subclass). */
    case METHOD_FUNCTION_SET_A1:
    case METHOD_FUNCTION_SET_A2:
    case METHOD_FUNCTION_SET_A3:
    case METHOD_FUNCTION_SET_GAIN:
    case METHOD_FUNCTION_SET_THRESHOLD: {
      double value = 0;
      if(qjsx::args_from(ctx, 0, argc, argv, value))
        return JS_EXCEPTION;

      stk::Cubic* cubic;
      if(!(cubic = qjsx::require<stk::Cubic>(ctx, g->get(), "setA1/setA2/setA3/setGain/setThreshold needs a Cubic")))
        return JS_EXCEPTION;

      switch(magic) {
        case METHOD_FUNCTION_SET_A1: cubic->setA1(value); break;
        case METHOD_FUNCTION_SET_A2: cubic->setA2(value); break;
        case METHOD_FUNCTION_SET_A3: cubic->setA3(value); break;
        case METHOD_FUNCTION_SET_GAIN: cubic->setGain(value); break;
        case METHOD_FUNCTION_SET_THRESHOLD: cubic->setThreshold(value); break;
      }

      break;
    }
    /* BowTable and ReedTable: setOffset/setSlope; BowTable only: setMinOutput/setMaxOutput */
    case METHOD_FUNCTION_SET_OFFSET:
    case METHOD_FUNCTION_SET_SLOPE:
    case METHOD_FUNCTION_SET_MIN_OUTPUT:
    case METHOD_FUNCTION_SET_MAX_OUTPUT: {
      double value = 0;
      if(argc < 1)
        return JS_ThrowTypeError(ctx, "argument required");
      if(qjsx::args_from(ctx, 0, argc, argv, value))
        return JS_EXCEPTION;

      if(magic == METHOD_FUNCTION_SET_OFFSET || magic == METHOD_FUNCTION_SET_SLOPE) {
        bool slope = magic == METHOD_FUNCTION_SET_SLOPE;

        if(!qjsx::dispatch<stk::BowTable, stk::ReedTable>(
               *g, [&](auto* p) { slope ? p->setSlope(value) : p->setOffset(value); }))
          return JS_ThrowTypeError(ctx, "setOffset/setSlope needs a BowTable or ReedTable");
        break;
      }

      stk::BowTable* bow;
      if(!(bow = qjsx::require<stk::BowTable>(ctx, g->get(), "setMinOutput/setMaxOutput needs a BowTable")))
        return JS_EXCEPTION;

      if(magic == METHOD_FUNCTION_SET_MIN_OUTPUT)
        bow->setMinOutput(value);
      else
        bow->setMaxOutput(value);
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkfunction_class = {
  .class_name = "Function",
  .finalizer = qjsx::finalize<StkFunctionPtr, js_stkfunction_class_id>,
};

static const JSCFunctionListEntry js_stkfunction_funcs[] = {
  JS_CFUNC_MAGIC_DEF("tick", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_TICK),
  JS_CFUNC_MAGIC_DEF("setA1", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_A1),
  JS_CFUNC_MAGIC_DEF("setA2", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_A2),
  JS_CFUNC_MAGIC_DEF("setA3", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_A3),
  JS_CFUNC_MAGIC_DEF("setGain", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_GAIN),
  JS_CFUNC_MAGIC_DEF("setThreshold", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_THRESHOLD),
  JS_CFUNC_MAGIC_DEF("setOffset", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_OFFSET),
  JS_CFUNC_MAGIC_DEF("setSlope", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_SLOPE),
  JS_CFUNC_MAGIC_DEF("setMinOutput", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_MIN_OUTPUT),
  JS_CFUNC_MAGIC_DEF("setMaxOutput", 1, guarded<js_stkfunction_method>, METHOD_FUNCTION_SET_MAX_OUTPUT),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Function", JS_PROP_CONFIGURABLE),
};

void
js_stk_function_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, stkfunction_ctors);
  JS_AddModuleExport(ctx, m, "Function");
}

void
js_stk_function_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkfunction_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkfunction_class_id, &js_stkfunction_class);

  stkfunction_ctor = JS_NewObject(ctx);
  stkfunction_proto = JS_NewObject(ctx);

  JS_SetPropertyFunctionList(ctx, stkfunction_proto, js_stkfunction_funcs, countof(js_stkfunction_funcs));

  JS_SetClassProto(ctx, js_stkfunction_class_id, stkfunction_proto);

  if(m) {
    qjsx::bind_ctors(ctx, m, js_stkfunction_constructor, stkfunction_proto, stkfunction_ctors);
    JS_SetModuleExport(ctx, m, "Function", stkfunction_ctor);
  }
}

} // namespace stkjs
