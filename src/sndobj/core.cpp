/* SndObj ownership, argument helpers and the members every SndObj class shares */
#include "common.hpp"

namespace sndobjjs {

qjsx::class_group<SndObjPtr> sndobj_inputs;

/* SndObj stores raw, non-owning pointers to its inputs/modulators(see
 * SndObj.h). Retaining a strong(hidden, non-enumerable) JS reference on the
 * owner object for every connected dependency keeps QuickJS's GC from
 * collecting a modulator/input that a native SndObj still points to. */
void
js_sndobj_retain(JSContext* ctx, JSValueConst self, const char* slot, JSValueConst dep) {
  JSAtom atom = JS_NewAtom(ctx, slot);

  if(JS_IsUndefined(dep) || JS_IsNull(dep))
    JS_DeleteProperty(ctx, self, atom, 0);
  else
    JS_DefinePropertyValue(ctx, self, atom, JS_DupValue(ctx, dep), JS_PROP_CONFIGURABLE | JS_PROP_WRITABLE);

  JS_FreeAtom(ctx, atom);
}

SndObj*
js_sndobj_arg(JSContext* ctx, JSValueConst v) {
  SndObjPtr* p = sndobj_inputs.get2(ctx, v, "an sndobj generator or effect instance");

  return p ? p->get() : nullptr;
}

Table*
js_sndobjtable_arg(JSContext* ctx, JSValueConst v) {
  SndObjTablePtr* p;

  if(!(p = qjsx::opaque<SndObjTablePtr>(v, js_sndobjtable_class_id))) {
    JS_ThrowTypeError(ctx, "expected a Table instance");
    return nullptr;
  }

  return p->get();
}

/* a Tap or Tapi reads the buffer of another delay line: Comb, Allpass, VDelay,
 * SndLoop or Pluck */
DelayLine*
js_sndobj_delayline_arg(JSContext* ctx, JSValueConst v) {
  SndObj* obj;

  if(!(obj = js_sndobj_arg(ctx, v)))
    return nullptr;

  return qjsx::require<DelayLine>(ctx, obj, "expected a delay line (Comb, Allpass, VDelay, SndLoop or Pluck)");
}

JSValue
js_sndobj_common_method(JSContext* ctx, SndObj* obj, int argc, JSValueConst argv[], int magic) {
  switch(magic) {
    case METHOD_PROCESS: {
      short ok = obj->DoProcess();

      if(obj->GetError())
        return JS_ThrowInternalError(ctx, "SndObj::DoProcess failed(error %d)", obj->GetError());

      return JS_NewBool(ctx, ok != 0);
    }

    case METHOD_OUTPUT: {
      int32_t pos = 0;

      if(qjsx::args(ctx, argc, argv, pos))
        return JS_EXCEPTION;

      return JS_NewFloat64(ctx, obj->Output(pos));
    }

    case METHOD_BLOCK: {
      int n = obj->GetVectorSize();
      std::vector<float> buf(n);

      for(int i = 0; i < n; i++)
        buf[i] = obj->Output(i);

      return qjsx::new_array<float>(ctx, buf);
    }

    case METHOD_ENABLE: {
      obj->Enable();
      return JS_UNDEFINED;
    }

    case METHOD_DISABLE: {
      obj->Disable();
      return JS_UNDEFINED;
    }
  }

  return JS_UNDEFINED;
}

JSValue
js_sndobj_common_get(JSContext* ctx, SndObj* obj, int magic) {
  switch(magic) {
    case PROP_SR: return JS_NewFloat64(ctx, obj->GetSr());
    case PROP_VECSIZE: return JS_NewInt32(ctx, obj->GetVectorSize());
    case PROP_ERROR: return JS_NewInt32(ctx, obj->GetError());
  }

  return JS_UNDEFINED;
}

void
js_sndobj_common_set(JSContext* ctx, SndObj* obj, JSValueConst value, int magic) {
  switch(magic) {
    case PROP_SR: {
      float sr = 0;

      if(qjsx::element<float>::from_js(ctx, &sr, value))
        return;

      obj->SetSr(sr);
      break;
    }

    case PROP_VECSIZE: {
      int32_t vs = 0;

      if(qjsx::element<int32_t>::from_js(ctx, &vs, value))
        return;

      obj->SetVectorSize(vs);
      break;
    }
  }
}

} // namespace sndobjjs
