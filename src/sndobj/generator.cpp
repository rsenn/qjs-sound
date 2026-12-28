/* the signal generators */
#include "common.hpp"

namespace sndobjjs {

JSClassID js_sndobjgenerator_class_id;
JSValue sndobjgenerator_proto;

static JSValue
js_sndobjgenerator_get(JSContext* ctx, JSValueConst this_val, int magic) {
  SndObjPtr* g;

  if(!(g = static_cast<SndObjPtr*>(JS_GetOpaque2(ctx, this_val, js_sndobjgenerator_class_id))))
    return JS_EXCEPTION;

  return js_sndobj_common_get(ctx, g->get(), magic);
}

static JSValue
js_sndobjgenerator_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  SndObjPtr* g;

  if(!(g = static_cast<SndObjPtr*>(JS_GetOpaque2(ctx, this_val, js_sndobjgenerator_class_id))))
    return JS_EXCEPTION;

  js_sndobj_common_set(ctx, g->get(), value, magic);
  return JS_UNDEFINED;
}

static JSValue
js_sndobjgenerator_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  SndObjPtr* g;

  if(!(g = static_cast<SndObjPtr*>(JS_GetOpaque2(ctx, this_val, js_sndobjgenerator_class_id))))
    return JS_EXCEPTION;

  if(magic < METHOD_LEAF_BASE)
    return js_sndobj_common_method(ctx, g->get(), argc, argv, magic);

  SndObj* obj = g->get();

  switch(magic) {
    case GMETHOD_SET_FREQ: {
      float fr = 0;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, fr))
        return JS_EXCEPTION;

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      qjsx::dispatch<Oscil, Buzz, Randh, StringFlt, SyncGrain>(obj, [&](auto* p) { p->SetFreq(fr, mod); });

      js_sndobj_retain(ctx, this_val, "__freqMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case GMETHOD_SET_AMP: {
      float amp = 0;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, amp))
        return JS_EXCEPTION;

      /* Pluck::SetAmp takes the full-scale value, not a modulator */
      if(PluckFixed* pl = dynamic_cast<PluckFixed*>(obj)) {
        float maxscale = 1;

        if(qjsx::args_from(ctx, 1, argc, argv, maxscale))
          return JS_EXCEPTION;

        pl->SetAmp(amp, maxscale);
        return JS_UNDEFINED;
      }

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      qjsx::dispatch<Oscil, Buzz, Rand, SyncGrain>(obj, [&](auto* p) { p->SetAmp(amp, mod); });

      js_sndobj_retain(ctx, this_val, "__ampMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case GMETHOD_SET_TABLE: {
      Table* table;

      if(!(table = js_sndobjtable_arg(ctx, argv[0])))
        return JS_EXCEPTION;

      if(!qjsx::dispatch<Oscil, SyncGrain>(obj, [&](auto* p) {
           if constexpr(std::is_same_v<std::remove_pointer_t<decltype(p)>, Oscil>)
             p->SetTable(table);
           else
             p->SetWaveTable(table);
         }))
        return JS_ThrowTypeError(ctx, "setTable needs an Oscil or a SyncGrain");

      js_sndobj_retain(ctx, this_val, "__table", argv[0]);
      return JS_UNDEFINED;
    }

    case GMETHOD_SET_PHASE: {
      float phase = 0;

      if(qjsx::args(ctx, argc, argv, phase))
        return JS_EXCEPTION;

      Oscil* p;
      if(!(p = qjsx::require<Oscil>(ctx, obj, "setPhase needs an Oscil")))
        return JS_EXCEPTION;

      p->SetPhase(phase);

      return JS_UNDEFINED;
    }

    case GMETHOD_PUSH_IN: {
      std::vector<float> buf;

      if(qjsx::copy_array<float>(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, buf))
        return JS_EXCEPTION;

      return JS_NewInt32(ctx, obj->PushIn(buf.data(), (int)buf.size()));
    }

    case GMETHOD_SET_PITCH:
    case GMETHOD_SET_GRAIN_SIZE: {
      float v = 0;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      SyncGrain* p;
      if(!(p = qjsx::require<SyncGrain>(ctx, obj, "setPitch/setGrainSize need a SyncGrain")))
        return JS_EXCEPTION;

      if(magic == GMETHOD_SET_PITCH)
        p->SetPitch(v, mod);
      else
        p->SetGrainSize(v, mod);

      js_sndobj_retain(ctx, this_val, magic == GMETHOD_SET_PITCH ? "__pitchMod" : "__grsizeMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case GMETHOD_SET_POINTER_RATE:
    case GMETHOD_OFFSET: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      SyncGrain* p;
      if(!(p = qjsx::require<SyncGrain>(ctx, obj, "setPointerRate/offset need a SyncGrain")))
        return JS_EXCEPTION;

      if(magic == GMETHOD_SET_POINTER_RATE)
        p->SetPointerRate(v);
      else
        p->Offset(v);

      return JS_UNDEFINED;
    }

    case GMETHOD_SET_ENV_TABLE: {
      Table* table;

      if(!(table = js_sndobjtable_arg(ctx, argc > 0 ? argv[0] : JS_UNDEFINED)))
        return JS_EXCEPTION;

      SyncGrain* p;
      if(!(p = qjsx::require<SyncGrain>(ctx, obj, "setEnvTable needs a SyncGrain")))
        return JS_EXCEPTION;

      p->SetEnvelopeTable(table);

      js_sndobj_retain(ctx, this_val, "__envtable", argv[0]);
      return JS_UNDEFINED;
    }

    case GMETHOD_RE_PLUCK: {
      PluckFixed* p;
      if(!(p = qjsx::require<PluckFixed>(ctx, obj, "rePluck needs a Pluck")))
        return JS_EXCEPTION;

      p->RePluck();

      return JS_UNDEFINED;
    }

    case GMETHOD_SET_DECAY: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      StringFlt* p;
      if(!(p = qjsx::require<StringFlt>(ctx, obj, "setDecay needs a Pluck")))
        return JS_EXCEPTION;

      p->SetDecay(v);

      return JS_UNDEFINED;
    }

    case GMETHOD_SET_PHASE_INPUT: {
      SndObj* mod = nullptr;

      if(qjsx::present(argc, argv, 0) && !(mod = js_sndobj_arg(ctx, argv[0])))
        return JS_EXCEPTION;

      PhOscili* p;
      if(!(p = qjsx::require<PhOscili>(ctx, obj, "setPhaseInput needs a PhOscili")))
        return JS_EXCEPTION;

      p->Connect((char*)"phase", mod);

      js_sndobj_retain(ctx, this_val, "__phaseMod", mod ? argv[0] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case GMETHOD_SET_HARM: {
      int32_t harm = 1;

      if(qjsx::args(ctx, argc, argv, harm))
        return JS_EXCEPTION;

      Buzz* p;
      if(!(p = qjsx::require<Buzz>(ctx, obj, "setHarm needs a Buzz")))
        return JS_EXCEPTION;

      p->SetHarm(harm);

      return JS_UNDEFINED;
    }
  }

  return JS_UNDEFINED;
}

static JSClassDef js_sndobjgenerator_class = {
  .class_name = "SndObjGenerator",
  .finalizer = qjsx::finalize<SndObjPtr, js_sndobjgenerator_class_id>,
};

static const JSCFunctionListEntry js_sndobjgenerator_funcs[] = {
  JS_CFUNC_MAGIC_DEF("process", 0, js_sndobjgenerator_method, METHOD_PROCESS),
  JS_CFUNC_MAGIC_DEF("output", 1, js_sndobjgenerator_method, METHOD_OUTPUT),
  JS_CFUNC_MAGIC_DEF("block", 0, js_sndobjgenerator_method, METHOD_BLOCK),
  JS_CFUNC_MAGIC_DEF("enable", 0, js_sndobjgenerator_method, METHOD_ENABLE),
  JS_CFUNC_MAGIC_DEF("disable", 0, js_sndobjgenerator_method, METHOD_DISABLE),
  JS_CGETSET_MAGIC_DEF("sr", js_sndobjgenerator_get, js_sndobjgenerator_set, PROP_SR),
  JS_CGETSET_MAGIC_DEF("vecsize", js_sndobjgenerator_get, js_sndobjgenerator_set, PROP_VECSIZE),
  JS_CGETSET_MAGIC_DEF("error", js_sndobjgenerator_get, 0, PROP_ERROR),
  JS_CFUNC_MAGIC_DEF("setFreq", 1, js_sndobjgenerator_method, GMETHOD_SET_FREQ),
  JS_CFUNC_MAGIC_DEF("setAmp", 1, js_sndobjgenerator_method, GMETHOD_SET_AMP),
  JS_CFUNC_MAGIC_DEF("setTable", 1, js_sndobjgenerator_method, GMETHOD_SET_TABLE),
  JS_CFUNC_MAGIC_DEF("setPhase", 1, js_sndobjgenerator_method, GMETHOD_SET_PHASE),
  JS_CFUNC_MAGIC_DEF("setHarm", 1, js_sndobjgenerator_method, GMETHOD_SET_HARM),
  JS_CFUNC_MAGIC_DEF("pushIn", 1, js_sndobjgenerator_method, GMETHOD_PUSH_IN),
  JS_CFUNC_MAGIC_DEF("setPitch", 1, js_sndobjgenerator_method, GMETHOD_SET_PITCH),
  JS_CFUNC_MAGIC_DEF("setGrainSize", 1, js_sndobjgenerator_method, GMETHOD_SET_GRAIN_SIZE),
  JS_CFUNC_MAGIC_DEF("setPointerRate", 1, js_sndobjgenerator_method, GMETHOD_SET_POINTER_RATE),
  JS_CFUNC_MAGIC_DEF("setEnvTable", 1, js_sndobjgenerator_method, GMETHOD_SET_ENV_TABLE),
  JS_CFUNC_MAGIC_DEF("offset", 1, js_sndobjgenerator_method, GMETHOD_OFFSET),
  JS_CFUNC_MAGIC_DEF("rePluck", 0, js_sndobjgenerator_method, GMETHOD_RE_PLUCK),
  JS_CFUNC_MAGIC_DEF("setDecay", 1, js_sndobjgenerator_method, GMETHOD_SET_DECAY),
  JS_CFUNC_MAGIC_DEF("setPhaseInput", 1, js_sndobjgenerator_method, GMETHOD_SET_PHASE_INPUT),
};

enum {
  INSTANCE_OSCILI = 0,
  INSTANCE_BUZZ,
  INSTANCE_RANDI,
  INSTANCE_SNDOBJ,
  INSTANCE_PHOSCILI,
  INSTANCE_SYNCGRAIN,
  INSTANCE_PLUCK,
};

static const qjsx::ctor_def sndobjgenerator_ctors[] = {
  { "Oscili", 7, INSTANCE_OSCILI },
  { "Buzz", 7, INSTANCE_BUZZ },
  { "Randi", 6, INSTANCE_RANDI },
  { "SndObj", 3, INSTANCE_SNDOBJ },
  { "PhOscili", 8, INSTANCE_PHOSCILI },
  { "SyncGrain", 14, INSTANCE_SYNCGRAIN },
  { "Pluck", 7, INSTANCE_PLUCK },
};

static JSValue
js_sndobjgenerator_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  SndObjPtr g;

  switch(magic) {
    case INSTANCE_OSCILI: {
      Table* table = nullptr;
      float fr = 440, amp = 1, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj *freqMod = nullptr, *ampMod = nullptr;

      if(!(table = js_sndobjtable_arg(ctx, argc > 0 ? argv[0] : JS_UNDEFINED)))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 1, argc, argv, fr, amp))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 3) && !(freqMod = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 4) && !(ampMod = js_sndobj_arg(ctx, argv[4])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 5, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      g.reset(new Oscili(table, fr, amp, freqMod, ampMod, vecsize, sr));
      break;
    }

    case INSTANCE_BUZZ: {
      float fr = 440, amp = 1, sr = DEF_SR;
      int32_t harms = 1, vecsize = DEF_VECSIZE;
      SndObj *freqMod = nullptr, *ampMod = nullptr;

      if(qjsx::args(ctx, argc, argv, fr, amp, harms))
        return JS_EXCEPTION;

      /* Buzz(ht, 440) puts a table where the frequency goes: NaN crashes process() */
      if(!std::isfinite(fr) || !std::isfinite(amp))
        return JS_ThrowTypeError(ctx, "Buzz: frequency and amplitude must be numbers");

      if(qjsx::present(argc, argv, 3) && !(freqMod = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 4) && !(ampMod = js_sndobj_arg(ctx, argv[4])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 5, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      g.reset(new Buzz(fr, amp, (short)harms, freqMod, ampMod, vecsize, sr));
      break;
    }

    case INSTANCE_RANDI: {
      float fr = 1, amp = 1, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj *freqMod = nullptr, *ampMod = nullptr;

      if(qjsx::args(ctx, argc, argv, fr, amp))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 2) && !(freqMod = js_sndobj_arg(ctx, argv[2])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 3) && !(ampMod = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 4, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      g.reset(new Randi(fr, amp, freqMod, ampMod, vecsize, sr));
      break;
    }

    case INSTANCE_SNDOBJ: {
      float sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj* input = nullptr;

      if(qjsx::present(argc, argv, 0) && !(input = js_sndobj_arg(ctx, argv[0])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 1, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      g.reset(new SndObj(input, vecsize, sr));
      break;
    }

    case INSTANCE_PHOSCILI: {
      Table* table = nullptr;
      float fr = 440, amp = 1, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj *freqMod = nullptr, *ampMod = nullptr, *phaseMod = nullptr;

      if(!(table = js_sndobjtable_arg(ctx, argc > 0 ? argv[0] : JS_UNDEFINED)))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 1, argc, argv, fr, amp))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 3) && !(freqMod = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 4) && !(ampMod = js_sndobj_arg(ctx, argv[4])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 5) && !(phaseMod = js_sndobj_arg(ctx, argv[5])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 6, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      g.reset(new PhOscili(table, fr, amp, freqMod, ampMod, phaseMod, vecsize, sr));
      break;
    }

    case INSTANCE_SYNCGRAIN: {
      Table *wave = nullptr, *env = nullptr;
      float fr = 10, amp = 1, pitch = 1, grsize = 0.05f, prate = 1, sr = DEF_SR;
      int32_t olaps = 100, vecsize = DEF_VECSIZE;
      SndObj *freqMod = nullptr, *ampMod = nullptr, *pitchMod = nullptr, *grsizeMod = nullptr;

      if(!(wave = js_sndobjtable_arg(ctx, argc > 0 ? argv[0] : JS_UNDEFINED)) || !(env = js_sndobjtable_arg(ctx, argc > 1 ? argv[1] : JS_UNDEFINED)))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 2, argc, argv, fr, amp, pitch, grsize, prate))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 7) && !(freqMod = js_sndobj_arg(ctx, argv[7])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 8) && !(ampMod = js_sndobj_arg(ctx, argv[8])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 9) && !(pitchMod = js_sndobj_arg(ctx, argv[9])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 10) && !(grsizeMod = js_sndobj_arg(ctx, argv[10])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 11, argc, argv, olaps, vecsize, sr))
        return JS_EXCEPTION;

      if(olaps < 1)
        return JS_ThrowRangeError(ctx, "SyncGrain overlaps must be at least 1");

      g.reset(new SyncGrain(wave, env, fr, amp, pitch, grsize, prate, freqMod, ampMod, pitchMod, grsizeMod, olaps, vecsize, sr));
      break;
    }

    case INSTANCE_PLUCK: {
      /* full scale 1.0 instead of the C++ default 32767: amplitudes are
       * normalised floats here, and amp / maxscale sets the noise bandwidth */
      float fr = 440, amp = 1, decay = 20, maxscale = 1, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj* freqMod = nullptr;

      if(qjsx::args(ctx, argc, argv, fr, amp, decay))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 3) && !(freqMod = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 4, argc, argv, maxscale, vecsize, sr))
        return JS_EXCEPTION;

      if(!(maxscale > 0))
        return JS_ThrowRangeError(ctx, "Pluck maxscale must be positive");

      g.reset(new PluckFixed(fr, amp, freqMod, decay, maxscale, vecsize, sr));
      break;
    }
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap(ctx, new_target, js_sndobjgenerator_class_id, std::move(g))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(sndobjgenerator_ctors, magic));

  switch(magic) {
    case INSTANCE_OSCILI:
      if(argc > 0)
        js_sndobj_retain(ctx, obj, "__table", argv[0]);
      if(qjsx::present(argc, argv, 3))
        js_sndobj_retain(ctx, obj, "__freqMod", argv[3]);
      if(qjsx::present(argc, argv, 4))
        js_sndobj_retain(ctx, obj, "__ampMod", argv[4]);
      break;
    case INSTANCE_BUZZ:
      if(qjsx::present(argc, argv, 3))
        js_sndobj_retain(ctx, obj, "__freqMod", argv[3]);
      if(qjsx::present(argc, argv, 4))
        js_sndobj_retain(ctx, obj, "__ampMod", argv[4]);
      break;
    case INSTANCE_RANDI:
      if(qjsx::present(argc, argv, 2))
        js_sndobj_retain(ctx, obj, "__freqMod", argv[2]);
      if(qjsx::present(argc, argv, 3))
        js_sndobj_retain(ctx, obj, "__ampMod", argv[3]);
      break;
    case INSTANCE_SNDOBJ:
      if(qjsx::present(argc, argv, 0))
        js_sndobj_retain(ctx, obj, "__input", argv[0]);
      break;
    case INSTANCE_PHOSCILI:
      js_sndobj_retain(ctx, obj, "__table", argv[0]);
      if(qjsx::present(argc, argv, 3))
        js_sndobj_retain(ctx, obj, "__freqMod", argv[3]);
      if(qjsx::present(argc, argv, 4))
        js_sndobj_retain(ctx, obj, "__ampMod", argv[4]);
      if(qjsx::present(argc, argv, 5))
        js_sndobj_retain(ctx, obj, "__phaseMod", argv[5]);
      break;
    case INSTANCE_SYNCGRAIN:
      js_sndobj_retain(ctx, obj, "__table", argv[0]);
      js_sndobj_retain(ctx, obj, "__envtable", argv[1]);
      if(qjsx::present(argc, argv, 7))
        js_sndobj_retain(ctx, obj, "__freqMod", argv[7]);
      if(qjsx::present(argc, argv, 8))
        js_sndobj_retain(ctx, obj, "__ampMod", argv[8]);
      if(qjsx::present(argc, argv, 9))
        js_sndobj_retain(ctx, obj, "__pitchMod", argv[9]);
      if(qjsx::present(argc, argv, 10))
        js_sndobj_retain(ctx, obj, "__grsizeMod", argv[10]);
      break;
    case INSTANCE_PLUCK:
      if(qjsx::present(argc, argv, 3))
        js_sndobj_retain(ctx, obj, "__freqMod", argv[3]);
      break;
  }

  return obj;
}

void
js_sndobj_generator_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, sndobjgenerator_ctors);
}

void
js_sndobj_generator_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_sndobjgenerator_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_sndobjgenerator_class_id, &js_sndobjgenerator_class);
  sndobjgenerator_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, sndobjgenerator_proto, js_sndobjgenerator_funcs, countof(js_sndobjgenerator_funcs));
  JS_SetClassProto(ctx, js_sndobjgenerator_class_id, sndobjgenerator_proto);
  sndobj_inputs.add(js_sndobjgenerator_class_id);

  if(m)
    qjsx::bind_ctors(ctx, m, (JSCFunctionMagic*)js_sndobjgenerator_constructor, sndobjgenerator_proto, sndobjgenerator_ctors);
}

} // namespace sndobjjs
