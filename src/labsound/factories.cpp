/* the create*() methods of a context */
#include "common.hpp"

namespace lsjs {

/* the node constructors of each context, for the factories */
JSContextStore labsound_ctors = { "LabSoundConstructors", CN_COUNT, 0 };

JSValue
js_audiocontext_create_node(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[], int magic) {
  if(!qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id))
    return JS_EXCEPTION;

  JSValue* ctors;

  if(!(ctors = js_context_values(ctx, &labsound_ctors)))
    return JS_EXCEPTION;

  JSValue opts = JS_UNDEFINED;
  if((magic == CN_DELAY || magic == CN_CHANNELMERGER || magic == CN_CHANNELSPLITTER) && argc > 0 && JS_IsNumber(argv[0])) {
    opts = JS_NewObject(ctx);
    const char* key = magic == CN_CHANNELMERGER     ? "numberOfInputs"
                      : magic == CN_CHANNELSPLITTER ? "numberOfOutputs"
                                                    : "maxDelayTime";
    JS_SetPropertyStr(ctx, opts, key, JS_DupValue(ctx, argv[0]));
  } else if(argc > 0 && JS_IsObject(argv[0])) {
    /* createWaveShaper({ curve }): the options object goes to the ctor */
    opts = JS_DupValue(ctx, argv[0]);
  }
  JSValueConst args[2] = { this_val, opts };
  JSValue ret = JS_CallConstructor(ctx, ctors[magic], JS_IsObject(opts) ? 2 : 1, args);
  JS_FreeValue(ctx, opts);
  return ret;
}

JSValue
js_audiocontext_create_iirfilter(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  if(!qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id))
    return JS_EXCEPTION;
  if(argc < 2)
    return JS_ThrowTypeError(ctx, "createIIRFilter requires(feedforward, feedback)");

  JSValue* ctors;

  if(!(ctors = js_context_values(ctx, &labsound_ctors)))
    return JS_EXCEPTION;

  JSValue opts = JS_NewObject(ctx);
  JS_SetPropertyStr(ctx, opts, "feedforward", JS_DupValue(ctx, argv[0]));
  JS_SetPropertyStr(ctx, opts, "feedback", JS_DupValue(ctx, argv[1]));
  JSValueConst args[2] = { this_val, opts };
  JSValue ret = JS_CallConstructor(ctx, ctors[CN_IIRFILTER], 2, args);
  JS_FreeValue(ctx, opts);
  return ret;
}

JSValue
js_audiocontext_create_buffer(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  if(!qjsx::self<AudioContextPtr>(ctx, this_val, js_audiocontext_class_id))
    return JS_EXCEPTION;
  if(argc < 3)
    return JS_ThrowTypeError(ctx, "createBuffer requires(numberOfChannels, length, sampleRate)");

  JSValue* ctors;

  if(!(ctors = js_context_values(ctx, &labsound_ctors)))
    return JS_EXCEPTION;

  const char* keys[3] = { "numberOfChannels", "length", "sampleRate" };
  JSValue opts = JS_NewObject(ctx);
  for(int i = 0; i < 3; i++)
    JS_SetPropertyStr(ctx, opts, keys[i], JS_DupValue(ctx, argv[i]));
  JSValue ret = JS_CallConstructor(ctx, ctors[CN_AUDIOBUFFER], 1, &opts);
  JS_FreeValue(ctx, opts);
  return ret;
}

} // namespace lsjs
