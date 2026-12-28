/* MidiFileIn */
#include "common.hpp"

namespace stkjs {

static JSClassID js_midifilein_class_id;
static JSValue midifilein_proto;

/* ============================================================ */
/* stk::MidiFileIn -- MidiFileIn                              */
/* ============================================================ */

static JSValue
js_midifilein_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  const char* fileName;
  if(!(fileName = JS_ToCString(ctx, argv[0])))
    return JS_EXCEPTION;

  stk::MidiFileIn* mf = nullptr;
  try {
    mf = new stk::MidiFileIn(fileName);
  } catch(const std::exception& e) {
    JS_FreeCString(ctx, fileName);
    return js_stk_throw(ctx, e);
  }
  JS_FreeCString(ctx, fileName);

  JSValue proto = JS_DupValue(ctx, midifilein_proto);
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, js_midifilein_class_id);
  JS_FreeValue(ctx, proto);

  if(JS_IsException(obj)) {
    delete mf;
    return obj;
  }

  JS_SetOpaque(obj, mf);
  js_set_tostringtag(ctx, obj, "MidiFileIn");
  return obj;
}

enum {
  METHOD_MIDIFILE_REWIND_TRACK = 0,
  METHOD_MIDIFILE_GET_TICK_SECONDS,
  METHOD_MIDIFILE_GET_NEXT_EVENT,
  METHOD_MIDIFILE_GET_NEXT_MIDI_EVENT,
};

static JSValue
js_midifilein_method(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  stk::MidiFileIn* mf;
  JSValue ret = JS_UNDEFINED;

  if(!(mf = qjsx::self<stk::MidiFileIn>(ctx, this_val, js_midifilein_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case METHOD_MIDIFILE_REWIND_TRACK: {
      uint32_t track = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, track))
        return JS_EXCEPTION;
      try {
        mf->rewindTrack(track);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      break;
    }
    case METHOD_MIDIFILE_GET_TICK_SECONDS: {
      uint32_t track = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, track))
        return JS_EXCEPTION;
      try {
        ret = JS_NewFloat64(ctx, mf->getTickSeconds(track));
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }
      break;
    }
    case METHOD_MIDIFILE_GET_NEXT_EVENT:
    case METHOD_MIDIFILE_GET_NEXT_MIDI_EVENT: {
      uint32_t track = 0;
      if(argc > 0 && qjsx::args_from(ctx, 0, argc, argv, track))
        return JS_EXCEPTION;

      std::vector<unsigned char> event;
      unsigned long deltaTime;
      try {
        deltaTime = magic == METHOD_MIDIFILE_GET_NEXT_EVENT ? mf->getNextEvent(&event, track)
                                                            : mf->getNextMidiEvent(&event, track);
      } catch(const std::exception& e) {
        return js_stk_throw(ctx, e);
      }

      JSValue data = JS_NewArray(ctx);
      for(size_t i = 0; i < event.size(); i++)
        JS_SetPropertyUint32(ctx, data, i, JS_NewUint32(ctx, event[i]));

      JSValue obj = JS_NewObject(ctx);
      JS_SetPropertyStr(ctx, obj, "deltaTime", JS_NewInt64(ctx, deltaTime));
      JS_SetPropertyStr(ctx, obj, "data", data);
      ret = obj;
      break;
    }
  }

  return ret;
}

enum {
  PROP_MIDIFILE_FORMAT = 0,
  PROP_MIDIFILE_NUM_TRACKS,
  PROP_MIDIFILE_DIVISION,
};

static JSValue
js_midifilein_get(JSContext* ctx, JSValueConst this_val, int magic) {
  stk::MidiFileIn* mf;
  JSValue ret = JS_UNDEFINED;

  if(!(mf = qjsx::self<stk::MidiFileIn>(ctx, this_val, js_midifilein_class_id)))
    return JS_EXCEPTION;

  switch(magic) {
    case PROP_MIDIFILE_FORMAT: ret = JS_NewInt32(ctx, mf->getFileFormat()); break;
    case PROP_MIDIFILE_NUM_TRACKS: ret = JS_NewUint32(ctx, mf->getNumberOfTracks()); break;
    case PROP_MIDIFILE_DIVISION: ret = JS_NewInt32(ctx, mf->getDivision()); break;
  }

  return ret;
}

static JSClassDef js_midifilein_class = {
  .class_name = "MidiFileIn",
  .finalizer = qjsx::finalize_delete<stk::MidiFileIn, js_midifilein_class_id>,
};

static const JSCFunctionListEntry js_midifilein_funcs[] = {
  JS_CFUNC_MAGIC_DEF("rewindTrack", 0, guarded<js_midifilein_method>, METHOD_MIDIFILE_REWIND_TRACK),
  JS_CFUNC_MAGIC_DEF("getTickSeconds", 0, guarded<js_midifilein_method>, METHOD_MIDIFILE_GET_TICK_SECONDS),
  JS_CFUNC_MAGIC_DEF("getNextEvent", 0, guarded<js_midifilein_method>, METHOD_MIDIFILE_GET_NEXT_EVENT),
  JS_CFUNC_MAGIC_DEF("getNextMidiEvent", 0, guarded<js_midifilein_method>, METHOD_MIDIFILE_GET_NEXT_MIDI_EVENT),
  JS_CGETSET_MAGIC_DEF("format", js_midifilein_get, 0, PROP_MIDIFILE_FORMAT),
  JS_CGETSET_MAGIC_DEF("numberOfTracks", js_midifilein_get, 0, PROP_MIDIFILE_NUM_TRACKS),
  JS_CGETSET_MAGIC_DEF("division", js_midifilein_get, 0, PROP_MIDIFILE_DIVISION),
  JS_PROP_STRING_DEF("[Symbol.toStringTag]", "MidiFileIn", JS_PROP_CONFIGURABLE),
};

void
js_stk_midifile_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "MidiFileIn");
}

void
js_stk_midifile_init(JSContext* ctx, JSModuleDef* m) {
  JSValue ctor;

  /* stk::MidiFileIn */
  JS_NewClassID(JS_GetRuntime(ctx), &js_midifilein_class_id);
  JS_NewClass(JS_GetRuntime(ctx), js_midifilein_class_id, &js_midifilein_class);

  midifilein_proto = JS_NewObject(ctx);
  JS_SetPropertyFunctionList(ctx, midifilein_proto, js_midifilein_funcs, countof(js_midifilein_funcs));
  JS_SetClassProto(ctx, js_midifilein_class_id, midifilein_proto);

  if(m) {
    ctor = JS_NewCFunction2(ctx, js_midifilein_constructor, "MidiFileIn", 1, JS_CFUNC_constructor, 0);
    JS_SetConstructor(ctx, ctor, midifilein_proto);
    JS_SetModuleExport(ctx, m, "MidiFileIn", ctor);
  }
}

} // namespace stkjs
