/* the Table classes */
#include "common.hpp"

namespace sndobjjs {

JSClassID js_sndobjtable_class_id;
static JSValue sndobjtable_proto;

/* ==================== Family A: Table(HarmTable) ==================== */

enum {
  TMETHOD_LOOKUP = 0,
  TMETHOD_TO_ARRAY,
  TMETHOD_SET_HARM,
  TMETHOD_SET_PHASE,
  TMETHOD_MAKE_TABLE,
  TMETHOD_SET_PARAM,
};

enum {
  TPROP_LEN = 0,
};

static JSValue
js_sndobjtable_get(JSContext* ctx, JSValueConst this_val, int magic) {
  SndObjTablePtr* t;

  if(!(t = static_cast<SndObjTablePtr*>(JS_GetOpaque2(ctx, this_val, js_sndobjtable_class_id))))
    return JS_EXCEPTION;

  switch(magic) {
    case TPROP_LEN: return JS_NewInt64(ctx, (*t)->GetLen());
  }

  return JS_UNDEFINED;
}

static JSValue
js_sndobjtable_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  SndObjTablePtr* t;

  if(!(t = static_cast<SndObjTablePtr*>(JS_GetOpaque2(ctx, this_val, js_sndobjtable_class_id))))
    return JS_EXCEPTION;

  Table* table = t->get();

  switch(magic) {
    case TMETHOD_LOOKUP: {
      int32_t pos = 0;

      if(qjsx::args(ctx, argc, argv, pos))
        return JS_EXCEPTION;

      return JS_NewFloat64(ctx, table->Lookup(pos));
    }

    case TMETHOD_TO_ARRAY: {
      return qjsx::new_array<float>(ctx, table->GetTable(), (size_t)table->GetLen());
    }

    case TMETHOD_SET_HARM: {
      int32_t harm = 0, type = SINE;

      if(qjsx::args(ctx, argc, argv, harm, type))
        return JS_EXCEPTION;

      HarmTable* p;
      if(!(p = qjsx::require<HarmTable>(ctx, table, "setHarm needs a HarmTable")))
        return JS_EXCEPTION;

      p->SetHarm(harm, type);

      return JS_UNDEFINED;
    }

    case TMETHOD_SET_PHASE: {
      float phase = 0;

      if(qjsx::args(ctx, argc, argv, phase))
        return JS_EXCEPTION;

      HarmTable* p;
      if(!(p = qjsx::require<HarmTable>(ctx, table, "setPhase needs a HarmTable")))
        return JS_EXCEPTION;

      p->SetPhase(phase);

      return JS_UNDEFINED;
    }

    case TMETHOD_MAKE_TABLE: {
      return JS_NewBool(ctx, table->MakeTable() != 0);
    }

    case TMETHOD_SET_PARAM: {
      int64_t len = 1024;
      float alpha = .54f;

      if(qjsx::args(ctx, argc, argv, len, alpha))
        return JS_EXCEPTION;

      HammingTable* p;
      if(!(p = qjsx::require<HammingTable>(ctx, table, "setParam needs a HammingTable")))
        return JS_EXCEPTION;

      p->SetParam((long)len, alpha);

      return JS_UNDEFINED;
    }
  }

  return JS_UNDEFINED;
}

static JSClassDef js_sndobjtable_class = {
  .class_name = "Table",
  .finalizer = qjsx::finalize<SndObjTablePtr, js_sndobjtable_class_id>,
};

static const JSCFunctionListEntry js_sndobjtable_funcs[] = {
  JS_CGETSET_MAGIC_DEF("len", js_sndobjtable_get, 0, TPROP_LEN),
  JS_CFUNC_MAGIC_DEF("lookup", 1, js_sndobjtable_method, TMETHOD_LOOKUP),
  JS_CFUNC_MAGIC_DEF("toArray", 0, js_sndobjtable_method, TMETHOD_TO_ARRAY),
  JS_CFUNC_MAGIC_DEF("setHarm", 2, js_sndobjtable_method, TMETHOD_SET_HARM),
  JS_CFUNC_MAGIC_DEF("setPhase", 1, js_sndobjtable_method, TMETHOD_SET_PHASE),
  JS_CFUNC_MAGIC_DEF("makeTable", 0, js_sndobjtable_method, TMETHOD_MAKE_TABLE),
  JS_CFUNC_MAGIC_DEF("setParam", 2, js_sndobjtable_method, TMETHOD_SET_PARAM),
  JS_PROP_INT32_DEF("SINE", SINE, JS_PROP_CONFIGURABLE),
  JS_PROP_INT32_DEF("SAW", SAW, JS_PROP_CONFIGURABLE),
  JS_PROP_INT32_DEF("SQUARE", SQUARE, JS_PROP_CONFIGURABLE),
  JS_PROP_INT32_DEF("BUZZ", BUZZ, JS_PROP_CONFIGURABLE),
};

enum {
  INSTANCE_HARM_TABLE = 0,
  INSTANCE_HAMMING_TABLE,
  INSTANCE_ENV_TABLE,
  INSTANCE_TRISEG_TABLE,
  INSTANCE_PLN_TABLE,
  INSTANCE_USRHARM_TABLE,
  INSTANCE_NOTE_TABLE,
};

static const qjsx::ctor_def sndobjtable_ctors[] = {
  { "HarmTable", 4, INSTANCE_HARM_TABLE },
  { "HammingTable", 2, INSTANCE_HAMMING_TABLE },
  { "EnvTable", 5, INSTANCE_ENV_TABLE },
  { "TrisegTable", 9, INSTANCE_TRISEG_TABLE },
  { "PlnTable", 3, INSTANCE_PLN_TABLE },
  { "UsrHarmTable", 2, INSTANCE_USRHARM_TABLE },
  { "NoteTable", 4, INSTANCE_NOTE_TABLE },
};

static JSValue
js_sndobjtable_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  SndObjTablePtr t;

  switch(magic) {
    case INSTANCE_HARM_TABLE: {
      if(argc == 0) {
        t.reset(new HarmTable());
      } else {
        int64_t len = 4096;
        int32_t harm = 1, type = SINE;
        float phase = 0;

        if(qjsx::args(ctx, argc, argv, len, harm, type, phase))
          return JS_EXCEPTION;

        t.reset(new HarmTable((long)len, harm, type, phase));
      }

      break;
    }

    case INSTANCE_HAMMING_TABLE: {
      int64_t len = 1024;
      float alpha = .54f;

      if(qjsx::args(ctx, argc, argv, len, alpha))
        return JS_EXCEPTION;

      t.reset(new HammingTable((long)len, alpha));
      break;
    }

    case INSTANCE_ENV_TABLE: {
      int64_t len = 512;
      float start = 0, type = 0;
      std::vector<float> points, lengths;

      if(qjsx::args(ctx, argc, argv, len, start))
        return JS_EXCEPTION;

      if(qjsx::copy_array<float>(ctx, argc > 2 ? argv[2] : JS_UNDEFINED, points) ||
         qjsx::copy_array<float>(ctx, argc > 3 ? argv[3] : JS_UNDEFINED, lengths))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 4, argc, argv, type))
        return JS_EXCEPTION;

      if(len < 2)
        return JS_ThrowRangeError(ctx, "EnvTable length must be at least 2");

      if(points.empty() || points.size() != lengths.size())
        return JS_ThrowRangeError(ctx, "EnvTable needs equally long, non-empty points and lengths arrays");

      for(float l : lengths)
        if(!(l > 0))
          return JS_ThrowRangeError(ctx, "EnvTable segment lengths must be positive");

      t.reset(new EnvTable((long)len, (int)points.size(), start, points.data(), lengths.data(), type));

      break;
    }

    case INSTANCE_TRISEG_TABLE: {
      int64_t len = 512;
      float init = 0, seg1 = .25f, p1 = 1, seg2 = .5f, p2 = 1, seg3 = .25f, fin = 0, type = 0;

      if(qjsx::args(ctx, argc, argv, len, init, seg1, p1, seg2, p2, seg3, fin, type))
        return JS_EXCEPTION;

      if(len < 2)
        return JS_ThrowRangeError(ctx, "TrisegTable length must be at least 2");

      t.reset(new TrisegTable((long)len, init, seg1, p1, seg2, p2, seg3, fin, type));
      break;
    }

    case INSTANCE_PLN_TABLE: {
      int64_t len = 1024;
      float range = 1;
      std::vector<double> coefs;

      if(qjsx::args(ctx, argc, argv, len))
        return JS_EXCEPTION;

      if(qjsx::copy_array<double>(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, coefs))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 2, argc, argv, range))
        return JS_EXCEPTION;

      if(len < 2)
        return JS_ThrowRangeError(ctx, "PlnTable length must be at least 2");

      if(coefs.empty())
        return JS_ThrowRangeError(ctx, "PlnTable needs at least one coefficient");

      /* coefs[i] multiplies x^i, so the order is coefs.length - 1 */
      t.reset(new PlnTable((long)len, (int)coefs.size() - 1, coefs.data(), range));
      break;
    }

    case INSTANCE_USRHARM_TABLE: {
      int64_t len = 1024;
      std::vector<float> amps;

      if(qjsx::args(ctx, argc, argv, len))
        return JS_EXCEPTION;

      if(qjsx::copy_array<float>(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, amps))
        return JS_EXCEPTION;

      if(len < 2)
        return JS_ThrowRangeError(ctx, "UsrHarmTable length must be at least 2");

      if(amps.empty())
        return JS_ThrowRangeError(ctx, "UsrHarmTable needs at least one harmonic amplitude");

      t.reset(new UsrHarmTable((long)len, (int)amps.size(), amps.data()));
      break;
    }

    case INSTANCE_NOTE_TABLE: {
      int32_t lower = 69, upper = 81;
      float lowerfreq = 440, upperfreq = 880;

      if(qjsx::args(ctx, argc, argv, lower, upper, lowerfreq, upperfreq))
        return JS_EXCEPTION;

      if(lower == upper)
        return JS_ThrowRangeError(ctx, "NoteTable needs two different notes");

      t.reset(new NoteTable((short)lower, (short)upper, lowerfreq, upperfreq));
      break;
    }
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap(ctx, new_target, js_sndobjtable_class_id, std::move(t))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(sndobjtable_ctors, magic));
  return obj;
}

void
js_sndobj_table_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, sndobjtable_ctors);
}

void
js_sndobj_table_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_sndobjtable_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_sndobjtable_class_id, &js_sndobjtable_class);
  sndobjtable_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, sndobjtable_proto, js_sndobjtable_funcs, countof(js_sndobjtable_funcs));
  JS_SetClassProto(ctx, js_sndobjtable_class_id, sndobjtable_proto);

  if(m)
    qjsx::bind_ctors(ctx, m, (JSCFunctionMagic*)js_sndobjtable_constructor, sndobjtable_proto, sndobjtable_ctors);
}

} // namespace sndobjjs
