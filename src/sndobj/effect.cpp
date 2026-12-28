/* the processors */
#include "common.hpp"

namespace sndobjjs {

static JSClassID js_sndobjeffect_class_id;
static JSValue sndobjeffect_proto;

static JSValue
js_sndobjeffect_get(JSContext* ctx, JSValueConst this_val, int magic) {
  SndObjPtr* e;

  if(!(e = static_cast<SndObjPtr*>(JS_GetOpaque2(ctx, this_val, js_sndobjeffect_class_id))))
    return JS_EXCEPTION;

  if(magic == EPROP_OBJ_NO) {
    Mixer* m = dynamic_cast<Mixer*>(e->get());
    return JS_NewInt32(ctx, m ? m->GetObjNo() : 0);
  }

  if(magic == EPROP_REAL || magic == EPROP_IMAG) {
    Hilb* h;

    if(!(h = dynamic_cast<Hilb*>(e->get())))
      return JS_ThrowTypeError(ctx, "real/imag need a Hilb");

    /* a non-owning wrapper; it keeps the Hilb alive through __owner */
    SndObjPtr tap(magic == EPROP_REAL ? h->real : h->imag, SndObjDeleter{false});
    JSValue obj;

    if(JS_IsException(obj = qjsx::wrap_proto<SndObjPtr>(ctx, sndobjgenerator_proto, js_sndobjgenerator_class_id, std::move(tap))))
      return obj;

    js_set_tostringtag(ctx, obj, "SndObj");
    js_sndobj_retain(ctx, obj, "__owner", this_val);
    return obj;
  }

  if(magic == EPROP_FFT_SIZE || magic == EPROP_HOP_SIZE) {
    int v = 0;

    if(!qjsx::dispatch<PVA, PVS>(e->get(), [&](auto* p) { v = magic == EPROP_FFT_SIZE ? p->GetFFTSize() : p->GetHopSize(); }))
      return JS_ThrowTypeError(ctx, "fftSize/hopSize need a PVA or PVS");

    return JS_NewInt32(ctx, v);
  }

  return js_sndobj_common_get(ctx, e->get(), magic);
}

static JSValue
js_sndobjeffect_set(JSContext* ctx, JSValueConst this_val, JSValueConst value, int magic) {
  SndObjPtr* e;

  if(!(e = static_cast<SndObjPtr*>(JS_GetOpaque2(ctx, this_val, js_sndobjeffect_class_id))))
    return JS_EXCEPTION;

  js_sndobj_common_set(ctx, e->get(), value, magic);
  return JS_UNDEFINED;
}

/* Mirrors the C++ side's AddObj/DeleteObj list in a plain, hidden JS array
 * property so every mixed-in input stays reachable(and thus alive) for as
 * long as the Mixer itself is. */
static void
js_sndobjmixer_inputs_push(JSContext* ctx, JSValueConst self, JSValueConst dep) {
  JSAtom atom = JS_NewAtom(ctx, "__inputs");
  JSValue arr;

  if(!JS_IsObject(arr = JS_GetProperty(ctx, self, atom))) {
    JS_FreeValue(ctx, arr);
    arr = JS_NewArray(ctx);
    JS_DefinePropertyValue(ctx, self, atom, JS_DupValue(ctx, arr), JS_PROP_CONFIGURABLE | JS_PROP_WRITABLE);
  }

  int64_t len = js_array_length(ctx, arr);
  JS_SetPropertyUint32(ctx, arr, len, JS_DupValue(ctx, dep));
  JS_FreeValue(ctx, arr);
  JS_FreeAtom(ctx, atom);
}

static void
js_sndobjmixer_inputs_remove(JSContext* ctx, JSValueConst self, SndObj* dep) {
  JSAtom atom = JS_NewAtom(ctx, "__inputs");
  JSValue arr;

  if(JS_IsObject(arr = JS_GetProperty(ctx, self, atom))) {
    int64_t len = js_array_length(ctx, arr);

    for(int64_t i = 0; i < len; i++) {
      JSValue item;

      if(js_sndobj_arg(ctx, (item = JS_GetPropertyUint32(ctx, arr, i))) == dep) {
        for(int64_t j = i; j + 1 < len; j++) {
          JSValue next = JS_GetPropertyUint32(ctx, arr, j + 1);
          JS_SetPropertyUint32(ctx, arr, j, next);
        }

        JS_SetPropertyStr(ctx, arr, "length", JS_NewUint32(ctx, len - 1));
        JS_FreeValue(ctx, item);
        break;
      }

      JS_FreeValue(ctx, item);
    }
  } else {
    JS_FreeValue(ctx, JS_GetException(ctx));
  }

  JS_FreeValue(ctx, arr);
  JS_FreeAtom(ctx, atom);
}

static JSValue
js_sndobjeffect_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  SndObjPtr* e;

  if(!(e = static_cast<SndObjPtr*>(JS_GetOpaque2(ctx, this_val, js_sndobjeffect_class_id))))
    return JS_EXCEPTION;

  if(magic < METHOD_LEAF_BASE)
    return js_sndobj_common_method(ctx, e->get(), argc, argv, magic);

  SndObj* obj = e->get();

  switch(magic) {
    case EMETHOD_SET_MAX_AMP: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      ADSR* p;
      if(!(p = qjsx::require<ADSR>(ctx, obj, "setMaxAmp needs an ADSR")))
        return JS_EXCEPTION;

      p->SetMaxAmp(v);

      return JS_UNDEFINED;
    }

    case EMETHOD_SUSTAIN: {
      ADSR* p;
      if(!(p = qjsx::require<ADSR>(ctx, obj, "sustain needs an ADSR")))
        return JS_EXCEPTION;

      p->Sustain();

      return JS_UNDEFINED;
    }

    case EMETHOD_RELEASE: {
      ADSR* p;
      if(!(p = qjsx::require<ADSR>(ctx, obj, "release needs an ADSR")))
        return JS_EXCEPTION;

      p->Release();

      return JS_UNDEFINED;
    }

    case EMETHOD_RESTART: {
      ADSR* p;
      if(!(p = qjsx::require<ADSR>(ctx, obj, "restart needs an ADSR")))
        return JS_EXCEPTION;

      p->Restart();

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_ADSR: {
      float a = 0, d = 0, s = 0, r = 0;

      if(qjsx::args(ctx, argc, argv, a, d, s, r))
        return JS_EXCEPTION;

      ADSR* p;
      if(!(p = qjsx::require<ADSR>(ctx, obj, "setADSR needs an ADSR")))
        return JS_EXCEPTION;

      p->SetADSR(a, d, s, r);

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_DUR: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      ADSR* p;
      if(!(p = qjsx::require<ADSR>(ctx, obj, "setDur needs an ADSR")))
        return JS_EXCEPTION;

      p->SetDur(v);

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_FREQ: {
      float v = 0;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(!qjsx::dispatch<Reson, ButtBP>(obj, [&](auto* p) { p->SetFreq(v, mod); }))
        return JS_ThrowTypeError(ctx, "setFreq needs a Reson, Lp or Butterworth filter");

      js_sndobj_retain(ctx, this_val, "__freqMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case EMETHOD_SET_BW: {
      float v = 0;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(!qjsx::dispatch<Reson, ButtBP>(obj, [&](auto* p) { p->SetBW(v, mod); }))
        return JS_ThrowTypeError(ctx, "setBW needs a Reson, Lp or Butterworth filter");

      js_sndobj_retain(ctx, this_val, "__bwMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case EMETHOD_SET_GAIN: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      qjsx::dispatch<Comb, Gain>(obj, [&](auto* p) { p->SetGain(v); });

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_GAIN_M: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      Gain* p;
      if(!(p = qjsx::require<Gain>(ctx, obj, "setGainM needs a Gain")))
        return JS_EXCEPTION;

      p->SetGainM(v);

      return JS_UNDEFINED;
    }

    case EMETHOD_DB_TO_AMP: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      Gain* p;
      if(!(p = qjsx::require<Gain>(ctx, obj, "dBToAmp needs a Gain")))
        return JS_EXCEPTION;

      return JS_NewFloat64(ctx, p->dBToAmp(v));
    }

    case EMETHOD_SET_MAX_DELAY_TIME: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      VDelay* p;
      if(!(p = qjsx::require<VDelay>(ctx, obj, "setMaxDelayTime needs a VDelay")))
        return JS_EXCEPTION;

      p->SetMaxDelayTime(v);

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_DELAY_TIME: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      if(!qjsx::dispatch<VDelay, Tap>(obj, [&](auto* p) { p->SetDelayTime(v); }))
        return JS_ThrowTypeError(ctx, "setDelayTime needs a VDelay or a Tap");

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_FDBGAIN: {
      float v = 0;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      VDelay* p;
      if(!(p = qjsx::require<VDelay>(ctx, obj, "setFdbgain needs a VDelay")))
        return JS_EXCEPTION;

      p->SetFdbgain(v, mod);

      js_sndobj_retain(ctx, this_val, "__fdbMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case EMETHOD_SET_FWDGAIN: {
      float v = 0;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      VDelay* p;
      if(!(p = qjsx::require<VDelay>(ctx, obj, "setFwdgain needs a VDelay")))
        return JS_EXCEPTION;

      p->SetFwdgain(v, mod);

      js_sndobj_retain(ctx, this_val, "__fwdMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case EMETHOD_SET_DIRGAIN: {
      float v = 0;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      VDelay* p;
      if(!(p = qjsx::require<VDelay>(ctx, obj, "setDirgain needs a VDelay")))
        return JS_EXCEPTION;

      p->SetDirgain(v, mod);

      js_sndobj_retain(ctx, this_val, "__dirMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case EMETHOD_ADD_OBJ: {
      SndObj* dep;
      if(!(dep = js_sndobj_arg(ctx, argv[0])))
        return JS_EXCEPTION;

      Mixer* m;
      if(!(m = dynamic_cast<Mixer*>(obj)))
        return JS_ThrowTypeError(ctx, "addObj is only valid on a Mixer");

      m->AddObj(dep);
      js_sndobjmixer_inputs_push(ctx, this_val, argv[0]);
      return JS_UNDEFINED;
    }

    case EMETHOD_DELETE_OBJ: {
      SndObj* dep;
      if(!(dep = js_sndobj_arg(ctx, argv[0])))
        return JS_EXCEPTION;

      Mixer* m;
      if(!(m = dynamic_cast<Mixer*>(obj)))
        return JS_ThrowTypeError(ctx, "deleteObj is only valid on a Mixer");

      m->DeleteObj(dep);
      js_sndobjmixer_inputs_remove(ctx, this_val, dep);
      return JS_UNDEFINED;
    }

    case EMETHOD_SET_FFT_SIZE:
    case EMETHOD_SET_HOP_SIZE: {
      int32_t v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      if(v <= 0)
        return JS_ThrowRangeError(ctx, "size must be positive");

      if(!qjsx::dispatch<PVA, PVS>(obj, [&](auto* p) {
           if(magic == EMETHOD_SET_FFT_SIZE)
             p->SetFFTSize(v);
           else
             p->SetHopSize(v);
         }))
        return JS_ThrowTypeError(ctx, "setFFTSize/setHopSize need a PVA or PVS");

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_WINDOW: {
      Table* table;

      if(!(table = js_sndobjtable_arg(ctx, argc > 0 ? argv[0] : JS_UNDEFINED)))
        return JS_EXCEPTION;

      if(!qjsx::dispatch<PVA, PVS>(obj, [&](auto* p) { p->SetWindow(table); }))
        return JS_ThrowTypeError(ctx, "setWindow needs a PVA or PVS");

      js_sndobj_retain(ctx, this_val, "__table", argv[0]);
      return JS_UNDEFINED;
    }

    case EMETHOD_SET_SCALE: {
      float v = 1;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      PVA* p;
      if(!(p = qjsx::require<PVA>(ctx, obj, "setScale needs a PVA")))
        return JS_EXCEPTION;

      p->SetScale(v);

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_FREQ_MORPH:
    case EMETHOD_SET_AMP_MORPH: {
      float v = 0;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      PVMorph* p;
      if(!(p = qjsx::require<PVMorph>(ctx, obj, "setFreqMorph/setAmpMorph need a PVMorph")))
        return JS_EXCEPTION;

      if(magic == EMETHOD_SET_FREQ_MORPH)
        p->SetFreqMorph(v, mod);
      else
        p->SetAmpMorph(v, mod);

      js_sndobj_retain(ctx, this_val, magic == EMETHOD_SET_FREQ_MORPH ? "__freqMorphMod" : "__ampMorphMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case EMETHOD_SET_BLUR_TIME: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      PVBlur* p;
      if(!(p = qjsx::require<PVBlur>(ctx, obj, "setBlurTime needs a PVBlur")))
        return JS_EXCEPTION;

      p->SetBlurTime(v);

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_PITCH: {
      float v = 1;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      /* SndLoop::SetPitch has no modulator */
      if(SndLoop* lp = dynamic_cast<SndLoop*>(obj)) {
        lp->SetPitch(v);
        return JS_UNDEFINED;
      }

      PVTransp* p;
      if(!(p = qjsx::require<PVTransp>(ctx, obj, "setPitch needs a PVTransp or a SndLoop")))
        return JS_EXCEPTION;

      p->SetPitch(v, mod);

      js_sndobj_retain(ctx, this_val, "__pitchMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case EMETHOD_SET_MODE: {
      int32_t v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      PVTransp* p;
      if(!(p = qjsx::require<PVTransp>(ctx, obj, "setMode needs a PVTransp")))
        return JS_EXCEPTION;

      p->SetMode(v);

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_AMOUNT:
    case EMETHOD_SET_MASK_GAIN: {
      float v = 0;
      SndObj* mod = nullptr;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      bool hasMod;

      if((hasMod = qjsx::present(argc, argv, 1)) && !(mod = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(magic == EMETHOD_SET_AMOUNT) {
        PVFilter* p;
        if(!(p = qjsx::require<PVFilter>(ctx, obj, "setAmount needs a PVFilter")))
          return JS_EXCEPTION;

        p->SetAmount(v, mod);
      } else {
        PVMask* p;
        if(!(p = qjsx::require<PVMask>(ctx, obj, "setMaskGain needs a PVMask")))
          return JS_EXCEPTION;

        p->SetMaskGain(v, mod);
      }

      js_sndobj_retain(ctx, this_val, "__amountMod", hasMod ? argv[1] : JS_UNDEFINED);
      return JS_UNDEFINED;
    }

    case EMETHOD_SET_INIT:
    case EMETHOD_SET_END: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      IADSR* p;
      if(!(p = qjsx::require<IADSR>(ctx, obj, "setInit/setEnd need an IADSR")))
        return JS_EXCEPTION;

      if(magic == EMETHOD_SET_INIT)
        p->SetInit(v);
      else
        p->SetEnd(v);

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_LP_FREQ: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      Balance* p;
      if(!(p = qjsx::require<Balance>(ctx, obj, "setLPFreq needs a Balance")))
        return JS_EXCEPTION;

      p->SetLPFreq(v);

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_XFADE: {
      float v = 0;

      if(qjsx::args(ctx, argc, argv, v))
        return JS_EXCEPTION;

      SndLoop* p;
      if(!(p = qjsx::require<SndLoop>(ctx, obj, "setXFade needs a SndLoop")))
        return JS_EXCEPTION;

      p->SetXFade(v);

      return JS_UNDEFINED;
    }

    case EMETHOD_RE_SAMPLE: {
      SndLoop* p;
      if(!(p = qjsx::require<SndLoop>(ctx, obj, "reSample needs a SndLoop")))
        return JS_EXCEPTION;

      p->ReSample();

      return JS_UNDEFINED;
    }

    case EMETHOD_SET_SPEC_INPUT: {
      SndObj* dep;

      if(!(dep = js_sndobj_arg(ctx, argc > 0 ? argv[0] : JS_UNDEFINED)))
        return JS_EXCEPTION;

      if(!qjsx::dispatch<PVFilter, PVMask>(obj, [&](auto* p) { p->SetInput2(dep); }))
        return JS_ThrowTypeError(ctx, "setFilterInput/setMaskInput need a PVFilter or PVMask");

      js_sndobj_retain(ctx, this_val, "__input2", argv[0]);
      return JS_UNDEFINED;
    }
  }

  return JS_UNDEFINED;
}

static JSClassDef js_sndobjeffect_class = {
  .class_name = "SndObjEffect",
  .finalizer = qjsx::finalize<SndObjPtr, js_sndobjeffect_class_id>,
};

static const JSCFunctionListEntry js_sndobjeffect_funcs[] = {
  JS_CFUNC_MAGIC_DEF("process", 0, js_sndobjeffect_method, METHOD_PROCESS),
  JS_CFUNC_MAGIC_DEF("output", 1, js_sndobjeffect_method, METHOD_OUTPUT),
  JS_CFUNC_MAGIC_DEF("block", 0, js_sndobjeffect_method, METHOD_BLOCK),
  JS_CFUNC_MAGIC_DEF("enable", 0, js_sndobjeffect_method, METHOD_ENABLE),
  JS_CFUNC_MAGIC_DEF("disable", 0, js_sndobjeffect_method, METHOD_DISABLE),
  JS_CGETSET_MAGIC_DEF("sr", js_sndobjeffect_get, js_sndobjeffect_set, PROP_SR),
  JS_CGETSET_MAGIC_DEF("vecsize", js_sndobjeffect_get, js_sndobjeffect_set, PROP_VECSIZE),
  JS_CGETSET_MAGIC_DEF("error", js_sndobjeffect_get, 0, PROP_ERROR),
  JS_CFUNC_MAGIC_DEF("setMaxAmp", 1, js_sndobjeffect_method, EMETHOD_SET_MAX_AMP),
  JS_CFUNC_MAGIC_DEF("sustain", 0, js_sndobjeffect_method, EMETHOD_SUSTAIN),
  JS_CFUNC_MAGIC_DEF("release", 0, js_sndobjeffect_method, EMETHOD_RELEASE),
  JS_CFUNC_MAGIC_DEF("restart", 0, js_sndobjeffect_method, EMETHOD_RESTART),
  JS_CFUNC_MAGIC_DEF("setADSR", 4, js_sndobjeffect_method, EMETHOD_SET_ADSR),
  JS_CFUNC_MAGIC_DEF("setDur", 1, js_sndobjeffect_method, EMETHOD_SET_DUR),
  JS_CFUNC_MAGIC_DEF("setFreq", 1, js_sndobjeffect_method, EMETHOD_SET_FREQ),
  JS_CFUNC_MAGIC_DEF("setBW", 1, js_sndobjeffect_method, EMETHOD_SET_BW),
  JS_CFUNC_MAGIC_DEF("setGain", 1, js_sndobjeffect_method, EMETHOD_SET_GAIN),
  JS_CFUNC_MAGIC_DEF("setGainM", 1, js_sndobjeffect_method, EMETHOD_SET_GAIN_M),
  JS_CFUNC_MAGIC_DEF("dBToAmp", 1, js_sndobjeffect_method, EMETHOD_DB_TO_AMP),
  JS_CFUNC_MAGIC_DEF("setMaxDelayTime", 1, js_sndobjeffect_method, EMETHOD_SET_MAX_DELAY_TIME),
  JS_CFUNC_MAGIC_DEF("setDelayTime", 1, js_sndobjeffect_method, EMETHOD_SET_DELAY_TIME),
  JS_CFUNC_MAGIC_DEF("setFdbgain", 1, js_sndobjeffect_method, EMETHOD_SET_FDBGAIN),
  JS_CFUNC_MAGIC_DEF("setFwdgain", 1, js_sndobjeffect_method, EMETHOD_SET_FWDGAIN),
  JS_CFUNC_MAGIC_DEF("setDirgain", 1, js_sndobjeffect_method, EMETHOD_SET_DIRGAIN),
  JS_CFUNC_MAGIC_DEF("addObj", 1, js_sndobjeffect_method, EMETHOD_ADD_OBJ),
  JS_CFUNC_MAGIC_DEF("deleteObj", 1, js_sndobjeffect_method, EMETHOD_DELETE_OBJ),
  JS_CGETSET_MAGIC_DEF("objNo", js_sndobjeffect_get, 0, EPROP_OBJ_NO),
  JS_CGETSET_MAGIC_DEF("fftSize", js_sndobjeffect_get, 0, EPROP_FFT_SIZE),
  JS_CGETSET_MAGIC_DEF("hopSize", js_sndobjeffect_get, 0, EPROP_HOP_SIZE),
  JS_CFUNC_MAGIC_DEF("setFFTSize", 1, js_sndobjeffect_method, EMETHOD_SET_FFT_SIZE),
  JS_CFUNC_MAGIC_DEF("setHopSize", 1, js_sndobjeffect_method, EMETHOD_SET_HOP_SIZE),
  JS_CFUNC_MAGIC_DEF("setWindow", 1, js_sndobjeffect_method, EMETHOD_SET_WINDOW),
  JS_CFUNC_MAGIC_DEF("setScale", 1, js_sndobjeffect_method, EMETHOD_SET_SCALE),
  JS_CFUNC_MAGIC_DEF("setFreqMorph", 1, js_sndobjeffect_method, EMETHOD_SET_FREQ_MORPH),
  JS_CFUNC_MAGIC_DEF("setAmpMorph", 1, js_sndobjeffect_method, EMETHOD_SET_AMP_MORPH),
  JS_CFUNC_MAGIC_DEF("setBlurTime", 1, js_sndobjeffect_method, EMETHOD_SET_BLUR_TIME),
  JS_CFUNC_MAGIC_DEF("setPitch", 1, js_sndobjeffect_method, EMETHOD_SET_PITCH),
  JS_CFUNC_MAGIC_DEF("setMode", 1, js_sndobjeffect_method, EMETHOD_SET_MODE),
  JS_CFUNC_MAGIC_DEF("setAmount", 1, js_sndobjeffect_method, EMETHOD_SET_AMOUNT),
  JS_CFUNC_MAGIC_DEF("setMaskGain", 1, js_sndobjeffect_method, EMETHOD_SET_MASK_GAIN),
  JS_CFUNC_MAGIC_DEF("setFilterInput", 1, js_sndobjeffect_method, EMETHOD_SET_SPEC_INPUT),
  JS_CFUNC_MAGIC_DEF("setMaskInput", 1, js_sndobjeffect_method, EMETHOD_SET_SPEC_INPUT),
  JS_CFUNC_MAGIC_DEF("setInit", 1, js_sndobjeffect_method, EMETHOD_SET_INIT),
  JS_CFUNC_MAGIC_DEF("setEnd", 1, js_sndobjeffect_method, EMETHOD_SET_END),
  JS_CFUNC_MAGIC_DEF("setLPFreq", 1, js_sndobjeffect_method, EMETHOD_SET_LP_FREQ),
  JS_CFUNC_MAGIC_DEF("setXFade", 1, js_sndobjeffect_method, EMETHOD_SET_XFADE),
  JS_CFUNC_MAGIC_DEF("reSample", 0, js_sndobjeffect_method, EMETHOD_RE_SAMPLE),
  JS_CGETSET_MAGIC_DEF("real", js_sndobjeffect_get, 0, EPROP_REAL),
  JS_CGETSET_MAGIC_DEF("imag", js_sndobjeffect_get, 0, EPROP_IMAG),
};

enum {
  INSTANCE_ADSR = 0,
  INSTANCE_RESON,
  INSTANCE_COMB,
  INSTANCE_ALLPASS,
  INSTANCE_VDELAY,
  INSTANCE_GAIN,
  INSTANCE_MIXER,
  INSTANCE_PVA,
  INSTANCE_PVS,
  INSTANCE_PVMORPH,
  INSTANCE_PVMIX,
  INSTANCE_PVBLUR,
  INSTANCE_PVTRANSP,
  INSTANCE_PVFILTER,
  INSTANCE_PVMASK,
  INSTANCE_IADSR,
  INSTANCE_LP,
  INSTANCE_BUTTLP,
  INSTANCE_BUTTHP,
  INSTANCE_BUTTBP,
  INSTANCE_BUTTBR,
  INSTANCE_TAP,
  INSTANCE_TAPI,
  INSTANCE_SNDLOOP,
  INSTANCE_RING,
  INSTANCE_BALANCE,
  INSTANCE_HILB,
  INSTANCE_CONVOL,
  INSTANCE_SPECVOC,
};

static const qjsx::ctor_def sndobjeffect_ctors[] = {
  { "ADSR", 9, INSTANCE_ADSR },
  { "Reson", 7, INSTANCE_RESON },
  { "Comb", 5, INSTANCE_COMB },
  { "Allpass", 5, INSTANCE_ALLPASS },
  { "VDelay", 12, INSTANCE_VDELAY },
  { "Gain", 4, INSTANCE_GAIN },
  { "Mixer", 2, INSTANCE_MIXER },
  { "PVA", 6, INSTANCE_PVA },
  { "PVS", 5, INSTANCE_PVS },
  { "PVMorph", 8, INSTANCE_PVMORPH },
  { "PVMix", 4, INSTANCE_PVMIX },
  { "PVBlur", 5, INSTANCE_PVBLUR },
  { "PVTransp", 7, INSTANCE_PVTRANSP },
  { "PVFilter", 6, INSTANCE_PVFILTER },
  { "PVMask", 6, INSTANCE_PVMASK },
  { "IADSR", 11, INSTANCE_IADSR },
  { "Lp", 7, INSTANCE_LP },
  { "ButtLP", 5, INSTANCE_BUTTLP },
  { "ButtHP", 5, INSTANCE_BUTTHP },
  { "ButtBP", 7, INSTANCE_BUTTBP },
  { "ButtBR", 7, INSTANCE_BUTTBR },
  { "Tap", 4, INSTANCE_TAP },
  { "Tapi", 4, INSTANCE_TAPI },
  { "SndLoop", 6, INSTANCE_SNDLOOP },
  { "Ring", 4, INSTANCE_RING },
  { "Balance", 5, INSTANCE_BALANCE },
  { "Hilb", 3, INSTANCE_HILB },
  { "Convol", 5, INSTANCE_CONVOL },
  { "SpecVoc", 4, INSTANCE_SPECVOC },
};

static JSValue
js_sndobjeffect_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[], int magic) {
  SndObjPtr e;

  switch(magic) {
    case INSTANCE_ADSR: {
      float att = 0, maxamp = 1, dec = 0, sus = 1, rel = 0, dur = 1, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj* input = nullptr;

      if(qjsx::args(ctx, argc, argv, att, maxamp, dec, sus, rel, dur))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 6) && !(input = js_sndobj_arg(ctx, argv[6])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 7, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new ADSR(att, maxamp, dec, sus, rel, dur, input, vecsize, sr));
      break;
    }

    case INSTANCE_RESON:
    case INSTANCE_LP: {
      float fr = 440, bw = 100, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj *input = nullptr, *freqMod = nullptr, *bwMod = nullptr;

      if(qjsx::args(ctx, argc, argv, fr, bw))
        return JS_EXCEPTION;

      if(argc < 3)
        return JS_ThrowTypeError(ctx, "%s requires an input SndObj", magic == INSTANCE_LP ? "Lp" : "Reson");

      if(!(input = js_sndobj_arg(ctx, argv[2])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 3) && !(freqMod = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 4) && !(bwMod = js_sndobj_arg(ctx, argv[4])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 5, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      if(magic == INSTANCE_LP)
        e.reset(new Lp(fr, bw, input, freqMod, bwMod, vecsize, sr));
      else
        e.reset(new Reson(fr, bw, input, freqMod, bwMod, vecsize, sr));
      break;
    }

    case INSTANCE_COMB:
    case INSTANCE_ALLPASS: {
      float gain = 0, dtime = 0.01f, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj* input = nullptr;

      if(qjsx::args(ctx, argc, argv, gain, dtime))
        return JS_EXCEPTION;

      if(argc < 3)
        return JS_ThrowTypeError(ctx, "%s requires an input SndObj", magic == INSTANCE_COMB ? "Comb" : "Allpass");

      if(!(input = js_sndobj_arg(ctx, argv[2])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 3, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      if(magic == INSTANCE_COMB)
        e.reset(new Comb(gain, dtime, input, vecsize, sr));
      else
        e.reset(new Allpass(gain, dtime, input, vecsize, sr));
      break;
    }

    case INSTANCE_VDELAY: {
      float maxdt = 1, dt = 0.1f, fdb = 0, fwd = 1, dir = 0, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj *input = nullptr, *timeMod = nullptr, *fdbMod = nullptr, *fwdMod = nullptr, *dirMod = nullptr;

      if(qjsx::args(ctx, argc, argv, maxdt, dt, fdb, fwd, dir))
        return JS_EXCEPTION;

      if(argc < 6)
        return JS_ThrowTypeError(ctx, "VDelay requires an input SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[5])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 6) && !(timeMod = js_sndobj_arg(ctx, argv[6])))
        return JS_EXCEPTION;
      if(qjsx::present(argc, argv, 7) && !(fdbMod = js_sndobj_arg(ctx, argv[7])))
        return JS_EXCEPTION;
      if(qjsx::present(argc, argv, 8) && !(fwdMod = js_sndobj_arg(ctx, argv[8])))
        return JS_EXCEPTION;
      if(qjsx::present(argc, argv, 9) && !(dirMod = js_sndobj_arg(ctx, argv[9])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 10, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new VDelay(maxdt, dt, fdb, fwd, dir, input, timeMod, fdbMod, fwdMod, dirMod, vecsize, sr));
      break;
    }

    case INSTANCE_GAIN: {
      float gain = 0, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj* input = nullptr;

      if(qjsx::args(ctx, argc, argv, gain))
        return JS_EXCEPTION;

      if(argc < 2)
        return JS_ThrowTypeError(ctx, "Gain requires an input SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 2, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new Gain(gain, input, vecsize, sr));
      break;
    }

    case INSTANCE_MIXER: {
      float sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;

      if(qjsx::args(ctx, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new Mixer(0, nullptr, vecsize, sr));
      break;
    }

    case INSTANCE_PVA: {
      Table* window = nullptr;
      SndObj* input = nullptr;
      float scale = 1, sr = DEF_SR;
      int32_t fftsize = DEF_FFTSIZE, hopsize = DEF_VECSIZE;

      if(!(window = js_sndobjtable_arg(ctx, argc > 0 ? argv[0] : JS_UNDEFINED)))
        return JS_EXCEPTION;

      if(argc < 2)
        return JS_ThrowTypeError(ctx, "PVA requires an input SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 2, argc, argv, scale, fftsize, hopsize, sr))
        return JS_EXCEPTION;

      e.reset(new PVA(window, input, scale, fftsize, hopsize, sr));
      break;
    }

    case INSTANCE_PVS: {
      Table* window = nullptr;
      SndObj* input = nullptr;
      float sr = DEF_SR;
      int32_t fftsize = DEF_FFTSIZE, hopsize = DEF_VECSIZE;

      if(!(window = js_sndobjtable_arg(ctx, argc > 0 ? argv[0] : JS_UNDEFINED)))
        return JS_EXCEPTION;

      if(argc < 2)
        return JS_ThrowTypeError(ctx, "PVS requires an input SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 2, argc, argv, fftsize, hopsize, sr))
        return JS_EXCEPTION;

      e.reset(new PVS(window, input, fftsize, hopsize, sr));
      break;
    }

    case INSTANCE_PVMORPH: {
      float freqMorph = 0, ampMorph = 0, sr = DEF_SR;
      int32_t vecsize = DEF_FFTSIZE;
      SndObj *in1 = nullptr, *in2 = nullptr, *freqMod = nullptr, *ampMod = nullptr;

      if(qjsx::args(ctx, argc, argv, freqMorph, ampMorph))
        return JS_EXCEPTION;

      if(argc < 4)
        return JS_ThrowTypeError(ctx, "PVMorph requires two input SndObj");

      if(!(in1 = js_sndobj_arg(ctx, argv[2])) || !(in2 = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 4) && !(freqMod = js_sndobj_arg(ctx, argv[4])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 5) && !(ampMod = js_sndobj_arg(ctx, argv[5])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 6, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new PVMorph(freqMorph, ampMorph, in1, in2, freqMod, ampMod, vecsize, sr));
      break;
    }

    case INSTANCE_PVMIX: {
      float sr = DEF_SR;
      int32_t vecsize = DEF_FFTSIZE;
      SndObj *in1 = nullptr, *in2 = nullptr;

      if(argc < 1)
        return JS_ThrowTypeError(ctx, "PVMix requires an input SndObj");

      if(!(in1 = js_sndobj_arg(ctx, argv[0])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 1) && !(in2 = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 2, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new PVMix(in1, in2, vecsize, sr));
      break;
    }

    case INSTANCE_PVBLUR: {
      float blurtime = 0, sr = DEF_SR;
      int32_t hopsize = DEF_VECSIZE, vecsize = DEF_FFTSIZE;
      SndObj* input = nullptr;

      if(argc < 1)
        return JS_ThrowTypeError(ctx, "PVBlur requires an input SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[0])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 1, argc, argv, blurtime, hopsize, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new PVBlur(input, blurtime, hopsize, vecsize, sr));
      break;
    }

    case INSTANCE_PVTRANSP: {
      float pitch = 1, sr = DEF_SR;
      int32_t mode = NORMAL_TRANSP, vecsize = DEF_FFTSIZE;
      SndObj *input = nullptr, *pitchMod = nullptr;

      if(argc < 1)
        return JS_ThrowTypeError(ctx, "PVTransp requires an input SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[0])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 1, argc, argv, pitch, mode))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 3) && !(pitchMod = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 4, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new PVTransp(input, pitch, mode, pitchMod, vecsize, sr));
      break;
    }

    case INSTANCE_PVFILTER: {
      float amnt = 1, sr = DEF_SR;
      int32_t vecsize = DEF_FFTSIZE;
      SndObj *input = nullptr, *filspec = nullptr, *amntMod = nullptr;

      if(argc < 2)
        return JS_ThrowTypeError(ctx, "PVFilter requires an input and a filter spectrum SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[0])) || !(filspec = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 2, argc, argv, amnt))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 3) && !(amntMod = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 4, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new PVFilter(input, filspec, amnt, amntMod, vecsize, sr));
      break;
    }

    case INSTANCE_PVMASK: {
      float maskgain = 1, sr = DEF_SR;
      int32_t vecsize = DEF_FFTSIZE;
      SndObj *input = nullptr, *mask = nullptr, *gainMod = nullptr;

      if(qjsx::args(ctx, argc, argv, maskgain))
        return JS_EXCEPTION;

      if(argc < 3)
        return JS_ThrowTypeError(ctx, "PVMask requires an input and a mask spectrum SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[1])) || !(mask = js_sndobj_arg(ctx, argv[2])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 3) && !(gainMod = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 4, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new PVMask(maskgain, input, mask, gainMod, vecsize, sr));
      break;
    }

    case INSTANCE_IADSR: {
      float init = 0, att = 0, maxamp = 1, dec = 0, sus = 1, rel = 0, end = 0, dur = 1, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj* input = nullptr;

      if(qjsx::args(ctx, argc, argv, init, att, maxamp, dec, sus, rel, end, dur))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 8) && !(input = js_sndobj_arg(ctx, argv[8])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 9, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new IADSR(init, att, maxamp, dec, sus, rel, end, dur, input, vecsize, sr));
      break;
    }

    case INSTANCE_BUTTLP:
    case INSTANCE_BUTTHP: {
      float fr = 1000, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj *input = nullptr, *freqMod = nullptr;

      if(qjsx::args(ctx, argc, argv, fr))
        return JS_EXCEPTION;

      if(argc < 2)
        return JS_ThrowTypeError(ctx, "%s requires an input SndObj", magic == INSTANCE_BUTTLP ? "ButtLP" : "ButtHP");

      if(!(input = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 2) && !(freqMod = js_sndobj_arg(ctx, argv[2])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 3, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      if(magic == INSTANCE_BUTTLP)
        e.reset(new ButtLP(fr, input, freqMod, vecsize, sr));
      else
        e.reset(new ButtHP(fr, input, freqMod, vecsize, sr));
      break;
    }

    case INSTANCE_BUTTBP:
    case INSTANCE_BUTTBR: {
      float fr = 1000, bw = 100, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj *input = nullptr, *freqMod = nullptr, *bwMod = nullptr;

      if(qjsx::args(ctx, argc, argv, fr, bw))
        return JS_EXCEPTION;

      if(argc < 3)
        return JS_ThrowTypeError(ctx, "%s requires an input SndObj", magic == INSTANCE_BUTTBP ? "ButtBP" : "ButtBR");

      if(!(input = js_sndobj_arg(ctx, argv[2])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 3) && !(freqMod = js_sndobj_arg(ctx, argv[3])))
        return JS_EXCEPTION;

      if(qjsx::present(argc, argv, 4) && !(bwMod = js_sndobj_arg(ctx, argv[4])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 5, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      if(magic == INSTANCE_BUTTBP)
        e.reset(new ButtBP(fr, bw, input, freqMod, bwMod, vecsize, sr));
      else
        e.reset(new ButtBR(fr, bw, input, freqMod, bwMod, vecsize, sr));
      break;
    }

    case INSTANCE_TAP: {
      float dtime = 0.01f, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      DelayLine* line = nullptr;

      if(qjsx::args(ctx, argc, argv, dtime))
        return JS_EXCEPTION;

      if(argc < 2)
        return JS_ThrowTypeError(ctx, "Tap requires a delay line");

      if(!(line = js_sndobj_delayline_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 2, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new Tap(dtime, line, vecsize, sr));

      if(e->GetError())
        return JS_ThrowRangeError(ctx, "Tap delay time exceeds the delay line's");

      break;
    }

    case INSTANCE_TAPI: {
      float sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj* delayInput = nullptr;
      DelayLine* line = nullptr;

      if(argc < 2)
        return JS_ThrowTypeError(ctx, "Tapi requires a delay time SndObj and a delay line");

      if(!(delayInput = js_sndobj_arg(ctx, argv[0])) || !(line = js_sndobj_delayline_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 2, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new Tapi(delayInput, line, vecsize, sr));

      if(e->GetError())
        return JS_ThrowRangeError(ctx, "delay line is shorter than 1 ms");

      break;
    }

    case INSTANCE_SNDLOOP: {
      float xfade = 0.01f, looptime = 1, pitch = 1, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj* input = nullptr;

      if(qjsx::args(ctx, argc, argv, xfade, looptime))
        return JS_EXCEPTION;

      if(argc < 3)
        return JS_ThrowTypeError(ctx, "SndLoop requires an input SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[2])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 3, argc, argv, pitch, vecsize, sr))
        return JS_EXCEPTION;

      if(!(looptime > 0))
        return JS_ThrowRangeError(ctx, "SndLoop looptime must be positive");

      e.reset(new SndLoop(xfade, looptime, input, pitch, vecsize, sr));
      break;
    }

    case INSTANCE_RING:
    case INSTANCE_BALANCE:
    case INSTANCE_SPECVOC: {
      float fr = 10, sr = DEF_SR;
      int32_t vecsize = magic == INSTANCE_SPECVOC ? DEF_FFTSIZE : DEF_VECSIZE;
      SndObj *in1 = nullptr, *in2 = nullptr;

      if(argc < 2)
        return JS_ThrowTypeError(ctx, "%s requires two input SndObj", qjsx::ctor_name(sndobjeffect_ctors, magic));

      if(!(in1 = js_sndobj_arg(ctx, argv[0])) || !(in2 = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(magic == INSTANCE_BALANCE ? qjsx::args_from(ctx, 2, argc, argv, fr, vecsize, sr) : qjsx::args_from(ctx, 2, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      if(magic == INSTANCE_RING)
        e.reset(new Ring(in1, in2, vecsize, sr));
      else if(magic == INSTANCE_BALANCE)
        e.reset(new Balance(in1, in2, fr, vecsize, sr));
      else
        e.reset(new SpecVoc(in1, in2, vecsize, sr));
      break;
    }

    case INSTANCE_HILB: {
      float sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj* input = nullptr;

      if(argc < 1)
        return JS_ThrowTypeError(ctx, "Hilb requires an input SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[0])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 1, argc, argv, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new Hilb(input, vecsize, sr));
      break;
    }

    case INSTANCE_CONVOL: {
      Table* impulse = nullptr;
      float scale = 1, sr = DEF_SR;
      int32_t vecsize = DEF_VECSIZE;
      SndObj* input = nullptr;

      if(!(impulse = js_sndobjtable_arg(ctx, argc > 0 ? argv[0] : JS_UNDEFINED)))
        return JS_EXCEPTION;

      if(argc < 2)
        return JS_ThrowTypeError(ctx, "Convol requires an input SndObj");

      if(!(input = js_sndobj_arg(ctx, argv[1])))
        return JS_EXCEPTION;

      if(qjsx::args_from(ctx, 2, argc, argv, scale, vecsize, sr))
        return JS_EXCEPTION;

      e.reset(new Convol(impulse, input, scale, vecsize, sr));
      break;
    }
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap(ctx, new_target, js_sndobjeffect_class_id, std::move(e))))
    return obj;

  js_set_tostringtag(ctx, obj, qjsx::ctor_name(sndobjeffect_ctors, magic));

  switch(magic) {
    case INSTANCE_ADSR:
      if(qjsx::present(argc, argv, 6))
        js_sndobj_retain(ctx, obj, "__input", argv[6]);
      break;
    case INSTANCE_RESON:
    case INSTANCE_LP:
      js_sndobj_retain(ctx, obj, "__input", argv[2]);
      if(qjsx::present(argc, argv, 3))
        js_sndobj_retain(ctx, obj, "__freqMod", argv[3]);
      if(qjsx::present(argc, argv, 4))
        js_sndobj_retain(ctx, obj, "__bwMod", argv[4]);
      break;
    case INSTANCE_COMB:
    case INSTANCE_ALLPASS:
      js_sndobj_retain(ctx, obj, "__input", argv[2]);
      break;
    case INSTANCE_VDELAY:
      js_sndobj_retain(ctx, obj, "__input", argv[5]);
      if(qjsx::present(argc, argv, 6))
        js_sndobj_retain(ctx, obj, "__timeMod", argv[6]);
      if(qjsx::present(argc, argv, 7))
        js_sndobj_retain(ctx, obj, "__fdbMod", argv[7]);
      if(qjsx::present(argc, argv, 8))
        js_sndobj_retain(ctx, obj, "__fwdMod", argv[8]);
      if(qjsx::present(argc, argv, 9))
        js_sndobj_retain(ctx, obj, "__dirMod", argv[9]);
      break;
    case INSTANCE_GAIN:
      js_sndobj_retain(ctx, obj, "__input", argv[1]);
      break;
    case INSTANCE_PVA:
    case INSTANCE_PVS:
      js_sndobj_retain(ctx, obj, "__table", argv[0]);
      js_sndobj_retain(ctx, obj, "__input", argv[1]);
      break;
    case INSTANCE_PVMORPH:
      js_sndobj_retain(ctx, obj, "__input", argv[2]);
      js_sndobj_retain(ctx, obj, "__input2", argv[3]);
      if(qjsx::present(argc, argv, 4))
        js_sndobj_retain(ctx, obj, "__freqMorphMod", argv[4]);
      if(qjsx::present(argc, argv, 5))
        js_sndobj_retain(ctx, obj, "__ampMorphMod", argv[5]);
      break;
    case INSTANCE_PVMIX:
      js_sndobj_retain(ctx, obj, "__input", argv[0]);
      if(qjsx::present(argc, argv, 1))
        js_sndobj_retain(ctx, obj, "__input2", argv[1]);
      break;
    case INSTANCE_PVBLUR:
      js_sndobj_retain(ctx, obj, "__input", argv[0]);
      break;
    case INSTANCE_PVTRANSP:
      js_sndobj_retain(ctx, obj, "__input", argv[0]);
      if(qjsx::present(argc, argv, 3))
        js_sndobj_retain(ctx, obj, "__pitchMod", argv[3]);
      break;
    case INSTANCE_PVFILTER:
      js_sndobj_retain(ctx, obj, "__input", argv[0]);
      js_sndobj_retain(ctx, obj, "__input2", argv[1]);
      if(qjsx::present(argc, argv, 3))
        js_sndobj_retain(ctx, obj, "__amountMod", argv[3]);
      break;
    case INSTANCE_PVMASK:
      js_sndobj_retain(ctx, obj, "__input", argv[1]);
      js_sndobj_retain(ctx, obj, "__input2", argv[2]);
      if(qjsx::present(argc, argv, 3))
        js_sndobj_retain(ctx, obj, "__amountMod", argv[3]);
      break;
    case INSTANCE_IADSR:
      if(qjsx::present(argc, argv, 8))
        js_sndobj_retain(ctx, obj, "__input", argv[8]);
      break;
    case INSTANCE_BUTTLP:
    case INSTANCE_BUTTHP:
      js_sndobj_retain(ctx, obj, "__input", argv[1]);
      if(qjsx::present(argc, argv, 2))
        js_sndobj_retain(ctx, obj, "__freqMod", argv[2]);
      break;
    case INSTANCE_BUTTBP:
    case INSTANCE_BUTTBR:
      js_sndobj_retain(ctx, obj, "__input", argv[2]);
      if(qjsx::present(argc, argv, 3))
        js_sndobj_retain(ctx, obj, "__freqMod", argv[3]);
      if(qjsx::present(argc, argv, 4))
        js_sndobj_retain(ctx, obj, "__bwMod", argv[4]);
      break;
    case INSTANCE_TAP:
      js_sndobj_retain(ctx, obj, "__delayline", argv[1]);
      break;
    case INSTANCE_TAPI:
      js_sndobj_retain(ctx, obj, "__input", argv[0]);
      js_sndobj_retain(ctx, obj, "__delayline", argv[1]);
      break;
    case INSTANCE_SNDLOOP:
      js_sndobj_retain(ctx, obj, "__input", argv[2]);
      break;
    case INSTANCE_RING:
    case INSTANCE_BALANCE:
    case INSTANCE_SPECVOC:
      js_sndobj_retain(ctx, obj, "__input", argv[0]);
      js_sndobj_retain(ctx, obj, "__input2", argv[1]);
      break;
    case INSTANCE_HILB:
      js_sndobj_retain(ctx, obj, "__input", argv[0]);
      break;
    case INSTANCE_CONVOL:
      js_sndobj_retain(ctx, obj, "__table", argv[0]);
      js_sndobj_retain(ctx, obj, "__input", argv[1]);
      break;
  }

  return obj;
}

void
js_sndobj_effect_exports(JSContext* ctx, JSModuleDef* m) {
  qjsx::declare_ctors(ctx, m, sndobjeffect_ctors);
}

void
js_sndobj_effect_init(JSContext* ctx, JSModuleDef* m) {
  JS_NewClassID(JS_GetRuntime(ctx), &js_sndobjeffect_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_sndobjeffect_class_id, &js_sndobjeffect_class);
  sndobjeffect_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, sndobjeffect_proto, js_sndobjeffect_funcs, countof(js_sndobjeffect_funcs));
  JS_SetClassProto(ctx, js_sndobjeffect_class_id, sndobjeffect_proto);
  sndobj_inputs.add(js_sndobjeffect_class_id);

  if(m)
    qjsx::bind_ctors(ctx, m, (JSCFunctionMagic*)js_sndobjeffect_constructor, sndobjeffect_proto, sndobjeffect_ctors);
}

} // namespace sndobjjs
