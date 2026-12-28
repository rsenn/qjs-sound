/* Voicer */
#include "common.hpp"

namespace stkjs {

static JSClassID js_stkvoicer_class_id;
static JSValue stkvoicer_proto;

/* ============================================================ */
/* stk::Voicer -- polyphony over a set of instruments             */
/* ============================================================ */

/* stk::Voicer keeps raw pointers to its instruments and never deletes them,
 * so the object holds a reference to each one as well; `held` comes first
 * so it is destroyed after the voicer. */
struct StkVoicerState {
  std::vector<StkInstrmntPtr> held;
  stk::Voicer voicer;

  explicit StkVoicerState(double decayTime) : voicer(decayTime) {}
};

typedef std::shared_ptr<StkVoicerState> StkVoicerPtr;

/* js_stkvoicer_instrument: the instrument behind a JS value.
 *
 *   JSContext*    ctx  context, for the exception
 *   JSValueConst  v    a Clarinet, Moog, FM voice, ... (any stk::Instrmnt)
 *
 *   returns  the instrument, or null with a TypeError thrown
 */
static StkInstrmntPtr
js_stkvoicer_instrument(JSContext* ctx, JSValueConst v) {
  if(StkInstrmntPtr* i = static_cast<StkInstrmntPtr*>(JS_GetOpaque(v, js_stkinstrmnt_class_id)))
    return *i;

  if(StkFMPtr* f = static_cast<StkFMPtr*>(JS_GetOpaque(v, js_stkfm_class_id)))
    return *f;

  JS_ThrowTypeError(ctx, "argument is not an instrument");
  return nullptr;
}

static JSValue
js_stkvoicer_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  StkVoicerPtr v;
  double decayTime = 0.2;

  if(qjsx::args(ctx, argc, argv, decayTime))
    return JS_EXCEPTION;

  try {
    v = std::make_shared<StkVoicerState>(decayTime);
  } catch(const std::exception& e) {
    return js_stk_throw(ctx, e);
  }

  JSValue obj;

  if(JS_IsException(obj = qjsx::wrap<StkVoicerPtr>(ctx, new_target, js_stkvoicer_class_id, std::move(v))))
    return obj;

  js_set_tostringtag(ctx, obj, "Voicer");
  return obj;
}

enum {
  METHOD_VOICER_ADD_INSTRUMENT = 0,
  METHOD_VOICER_REMOVE_INSTRUMENT,
  METHOD_VOICER_NOTE_ON,
  METHOD_VOICER_NOTE_OFF,
  METHOD_VOICER_NOTE_OFF_TAG,
  METHOD_VOICER_SET_FREQUENCY,
  METHOD_VOICER_SET_FREQUENCY_TAG,
  METHOD_VOICER_PITCH_BEND,
  METHOD_VOICER_PITCH_BEND_TAG,
  METHOD_VOICER_CONTROL_CHANGE,
  METHOD_VOICER_CONTROL_CHANGE_TAG,
  METHOD_VOICER_SILENCE,
  METHOD_VOICER_TICK,
  METHOD_VOICER_LAST_OUT,
};

/* number of arguments each method needs, indexed by magic */
static const int stkvoicer_method_args[] = {
  1, 1, 2, 2, 2, 1, 2, 1, 2, 2, 3, 0, 0, 0,
};

static JSValue
js_stkvoicer_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  StkVoicerPtr* p;
  JSValue ret = JS_UNDEFINED;

  if(!(p = qjsx::self<StkVoicerPtr>(ctx, this_val, js_stkvoicer_class_id)))
    return JS_EXCEPTION;

  StkVoicerState& s = **p;
  stk::Voicer& v = s.voicer;

  if(argc < stkvoicer_method_args[magic])
    return JS_ThrowTypeError(ctx, "%d argument%s required", stkvoicer_method_args[magic], stkvoicer_method_args[magic] == 1 ? "" : "s");

  switch(magic) {
    case METHOD_VOICER_ADD_INSTRUMENT: {
      StkInstrmntPtr i;
      int32_t group = 0;

      if(!(i = js_stkvoicer_instrument(ctx, argv[0])))
        return JS_EXCEPTION;
      if(qjsx::args_from(ctx, 1, argc, argv, group))
        return JS_EXCEPTION;

      for(const StkInstrmntPtr& h : s.held)
        if(h == i)
          return JS_ThrowTypeError(ctx, "instrument already added");

      v.addInstrument(i.get(), group);
      s.held.push_back(std::move(i));
      break;
    }
    case METHOD_VOICER_REMOVE_INSTRUMENT: {
      StkInstrmntPtr i;

      if(!(i = js_stkvoicer_instrument(ctx, argv[0])))
        return JS_EXCEPTION;

      /* an instrument that is not held would only make stk print a warning */
      auto it = std::find(s.held.begin(), s.held.end(), i);

      if(it == s.held.end()) {
        ret = JS_FALSE;
        break;
      }

      v.removeInstrument(i.get());
      s.held.erase(it);
      ret = JS_TRUE;
      break;
    }
    case METHOD_VOICER_NOTE_ON:
    case METHOD_VOICER_NOTE_OFF: {
      double note = 0, amplitude = 0;
      int32_t group = 0;

      if(qjsx::args(ctx, argc, argv, note, amplitude, group))
        return JS_EXCEPTION;

      if(magic == METHOD_VOICER_NOTE_ON)
        ret = JS_NewInt64(ctx, v.noteOn(note, amplitude, group));
      else
        v.noteOff(note, amplitude, group);
      break;
    }
    case METHOD_VOICER_NOTE_OFF_TAG: {
      int64_t tag = 0;
      double amplitude = 0;

      if(qjsx::args(ctx, argc, argv, tag, amplitude))
        return JS_EXCEPTION;

      v.noteOff((long)tag, amplitude);
      break;
    }
    case METHOD_VOICER_SET_FREQUENCY:
    case METHOD_VOICER_PITCH_BEND: {
      double value = 0;
      int32_t group = 0;

      if(qjsx::args(ctx, argc, argv, value, group))
        return JS_EXCEPTION;

      if(magic == METHOD_VOICER_SET_FREQUENCY)
        v.setFrequency(value, group);
      else
        v.pitchBend(value, group);
      break;
    }
    case METHOD_VOICER_SET_FREQUENCY_TAG:
    case METHOD_VOICER_PITCH_BEND_TAG: {
      int64_t tag = 0;
      double value = 0;

      if(qjsx::args(ctx, argc, argv, tag, value))
        return JS_EXCEPTION;

      if(magic == METHOD_VOICER_SET_FREQUENCY_TAG)
        v.setFrequency((long)tag, value);
      else
        v.pitchBend((long)tag, value);
      break;
    }
    case METHOD_VOICER_CONTROL_CHANGE: {
      int32_t number = 0, group = 0;
      double value = 0;

      if(qjsx::args(ctx, argc, argv, number, value, group))
        return JS_EXCEPTION;

      v.controlChange(number, value, group);
      break;
    }
    case METHOD_VOICER_CONTROL_CHANGE_TAG: {
      int64_t tag = 0;
      int32_t number = 0;
      double value = 0;

      if(qjsx::args(ctx, argc, argv, tag, number, value))
        return JS_EXCEPTION;

      v.controlChange((long)tag, number, value);
      break;
    }
    case METHOD_VOICER_SILENCE: v.silence(); break;
    case METHOD_VOICER_TICK: {
      StkFramesPtr* a;
      uint32_t channel = 0;
      const uint32_t nch = v.channelsOut();

      if(argc > 0 && (a = frames_opaque(argv[0]))) {
        const uint32_t fch = (*a->get()).channels();

        if(js_stk_channel(ctx, argc > 1 ? argv[1] : JS_UNDEFINED, fch, &channel))
          return JS_EXCEPTION;

        /* tick(frames) writes nch values per frame, from channel on */
        if(channel + nch > fch)
          return JS_ThrowRangeError(ctx, "frames has %u channel%s, tick needs %u from channel %u", fch, fch == 1 ? "" : "s", nch, channel);

        v.tick(*a->get(), channel);
        ret = JS_DupValue(ctx, argv[0]);
        break;
      }

      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, nch, &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, v.tick(channel));
      break;
    }
    case METHOD_VOICER_LAST_OUT: {
      uint32_t channel = 0;

      if(js_stk_channel(ctx, argc > 0 ? argv[0] : JS_UNDEFINED, v.channelsOut(), &channel))
        return JS_EXCEPTION;

      ret = JS_NewFloat64(ctx, v.lastOut(channel));
      break;
    }
  }

  return ret;
}

enum {
  PROP_VOICER_CHANNELS_OUT = 0,
  PROP_VOICER_LAST_FRAME,
};

static JSValue
js_stkvoicer_get(JSContext* ctx, JSValueConst this_val, int magic) {
  StkVoicerPtr* p;
  JSValue ret = JS_UNDEFINED;

  if(!(p = qjsx::self<StkVoicerPtr>(ctx, this_val, js_stkvoicer_class_id)))
    return JS_EXCEPTION;

  stk::Voicer& v = (*p)->voicer;

  switch(magic) {
    case PROP_VOICER_CHANNELS_OUT: {
      ret = JS_NewUint32(ctx, v.channelsOut());
      break;
    }
    case PROP_VOICER_LAST_FRAME: {
      const stk::StkFrames& lf = v.lastFrame();
      ret = JS_NewArray(ctx);

      for(unsigned int c = 0; c < lf.channels(); c++)
        JS_SetPropertyUint32(ctx, ret, c, JS_NewFloat64(ctx, lf[c]));
      break;
    }
  }

  return ret;
}

static JSClassDef js_stkvoicer_class = {
  .class_name = "Voicer",
  .finalizer = qjsx::finalize<StkVoicerPtr, js_stkvoicer_class_id>,
};

static const JSCFunctionListEntry js_stkvoicer_funcs[] = {
  JS_CFUNC_MAGIC_DEF("addInstrument", 1, guarded<js_stkvoicer_method>, METHOD_VOICER_ADD_INSTRUMENT),
  JS_CFUNC_MAGIC_DEF("removeInstrument", 1, guarded<js_stkvoicer_method>, METHOD_VOICER_REMOVE_INSTRUMENT),
  JS_CFUNC_MAGIC_DEF("noteOn", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_NOTE_ON),
  JS_CFUNC_MAGIC_DEF("noteOff", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_NOTE_OFF),
  JS_CFUNC_MAGIC_DEF("noteOffTag", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_NOTE_OFF_TAG),
  JS_CFUNC_MAGIC_DEF("setFrequency", 1, guarded<js_stkvoicer_method>, METHOD_VOICER_SET_FREQUENCY),
  JS_CFUNC_MAGIC_DEF("setFrequencyTag", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_SET_FREQUENCY_TAG),
  JS_CFUNC_MAGIC_DEF("pitchBend", 1, guarded<js_stkvoicer_method>, METHOD_VOICER_PITCH_BEND),
  JS_CFUNC_MAGIC_DEF("pitchBendTag", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_PITCH_BEND_TAG),
  JS_CFUNC_MAGIC_DEF("controlChange", 2, guarded<js_stkvoicer_method>, METHOD_VOICER_CONTROL_CHANGE),
  JS_CFUNC_MAGIC_DEF("controlChangeTag", 3, guarded<js_stkvoicer_method>, METHOD_VOICER_CONTROL_CHANGE_TAG),
  JS_CFUNC_MAGIC_DEF("silence", 0, guarded<js_stkvoicer_method>, METHOD_VOICER_SILENCE),
  JS_CFUNC_MAGIC_DEF("tick", 0, guarded<js_stkvoicer_method>, METHOD_VOICER_TICK),
  JS_CFUNC_MAGIC_DEF("lastOut", 0, guarded<js_stkvoicer_method>, METHOD_VOICER_LAST_OUT),
  JS_CGETSET_MAGIC_DEF("channelsOut", js_stkvoicer_get, 0, PROP_VOICER_CHANNELS_OUT),
  JS_CGETSET_MAGIC_DEF("lastFrame", js_stkvoicer_get, 0, PROP_VOICER_LAST_FRAME),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "Voicer", JS_PROP_CONFIGURABLE),
};

void
js_stk_voicer_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "Voicer");
}

void
js_stk_voicer_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor;

  /* stk::Voicer */
  JS_NewClassID(JS_GetRuntime(ctx), &js_stkvoicer_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_stkvoicer_class_id, &js_stkvoicer_class);

  stkvoicer_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, stkvoicer_proto, js_stkvoicer_funcs, countof(js_stkvoicer_funcs));
  JS_SetClassProto(ctx, js_stkvoicer_class_id, stkvoicer_proto);

  if(m) {
    ctor = JS_NewCFunction2(ctx, js_stkvoicer_constructor, "Voicer", 0, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, stkvoicer_proto);
    JS_SetModuleExport(ctx, m, "Voicer", ctor);
  }
}

} // namespace stkjs
