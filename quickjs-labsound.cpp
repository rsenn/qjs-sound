/* QuickJS module of LabSound: the class table and the module init;
 * the classes are in src/labsound/ */
#include "src/labsound/common.hpp"

using namespace lsjs;

extern int js_stk_init(JSContext* ctx, JSModuleDef* m);

/* ---------- module init ---------- */

/* constructor of the abstract interfaces, for instanceof only */
static JSValue
js_illegal_constructor(JSContext* ctx, JSValueConst new_target, int argc, JSValueConst argv[]) {
  return JS_ThrowTypeError(ctx, "Illegal constructor");
}
/* parent of a class's prototype: Object, AudioNode or the scheduled source */
enum class_base { BASE_NONE, BASE_NODE, BASE_SOURCE };

/* the classes with an id and constructor of their own, exported under the
 * name of their JSClassDef */
static const struct {
  JSClassID* id;
  const JSClassDef* def;
  void (*members)(qjsx::class_init&);
  JSCFunction* ctor;
  int length;
  class_base base;
  int slot; /**< CN_* a factory calls the constructor by, or -1 */
} labsound_classes[] = {
  { &js_audiodestinationnode_class_id, &js_audiodestinationnode_class, js_audiodestinationnode_members,
    js_audiodestinationnode_constructor, 0, BASE_NODE, -1 },
  { &js_audiolistener_class_id, &js_audiolistener_class, js_audiolistener_members, js_audiolistener_constructor, 0, BASE_NONE,
    -1 },
  { &js_audiodevice_class_id, &js_audiodevice_class, js_audiodevice_members, js_audiodevice_constructor, 0, BASE_NONE, -1 },
  { &js_oscillatornode_class_id, &js_oscillatornode_class, js_oscillatornode_members, js_oscillator_constructor, 2, BASE_SOURCE,
    CN_OSCILLATOR },
  { &js_gainnode_class_id, &js_gainnode_class, js_gainnode_members, js_gain_constructor, 2, BASE_NODE, CN_GAIN },
  { &js_biquadfilternode_class_id, &js_biquadfilternode_class, js_biquadfilternode_members, js_biquadfilter_constructor, 2,
    BASE_NODE, CN_BIQUADFILTER },
  { &js_audiobuffer_class_id, &js_audiobuffer_class, js_audiobuffer_members, js_audiobuffer_constructor, 1, BASE_NONE,
    CN_AUDIOBUFFER },
  { &js_audiobuffersourcenode_class_id, &js_audiobuffersourcenode_class, js_audiobuffersourcenode_members,
    js_absource_constructor, 2, BASE_SOURCE, CN_BUFFERSOURCE },
  { &js_noisenode_class_id, &js_noisenode_class, js_noisenode_members, js_noise_constructor, 2, BASE_SOURCE, -1 },
  { &js_iirfilternode_class_id, &js_iirfilternode_class, js_iirfilternode_members, js_iirfilter_constructor, 2, BASE_NODE,
    CN_IIRFILTER },
  { &js_delaynode_class_id, &js_delaynode_class, js_delaynode_members, js_delay_constructor, 2, BASE_NODE, CN_DELAY },
  { &js_waveshapernode_class_id, &js_waveshapernode_class, js_waveshapernode_members, js_waveshaper_constructor, 2, BASE_NODE,
    CN_WAVESHAPER },
  { &js_stereopannernode_class_id, &js_stereopannernode_class, js_stereopannernode_members, js_stereopanner_constructor, 2,
    BASE_NODE, CN_STEREOPANNER },
  { &js_channelmergernode_class_id, &js_channelmergernode_class, js_channelmergernode_members, js_channelmerger_constructor, 2,
    BASE_NODE, CN_CHANNELMERGER },
  { &js_channelsplitternode_class_id, &js_channelsplitternode_class, js_channelsplitternode_members,
    js_channelsplitter_constructor, 2, BASE_NODE, CN_CHANNELSPLITTER },
  { &js_convolvernode_class_id, &js_convolvernode_class, js_convolvernode_members, js_convolver_constructor, 2, BASE_NODE,
    CN_CONVOLVER },
  { &js_analysernode_class_id, &js_analysernode_class, js_analysernode_members, js_analyser_constructor, 1, BASE_NODE,
    CN_ANALYSER },
  { &js_dynamicscompressornode_class_id, &js_dynamicscompressornode_class, js_dynamicscompressornode_members,
    js_compressor_constructor, 1, BASE_NODE, CN_DYNAMICSCOMPRESSOR },
  { &js_constantsourcenode_class_id, &js_constantsourcenode_class, js_constantsourcenode_members, js_constantsource_constructor,
    1, BASE_SOURCE, CN_CONSTANTSOURCE },
};

int
js_labsound_init(JSContext* ctx, JSModuleDef* m) {
  JSValue* ctors;
  /* link objects of the prototype chain, without a class of their own */
  qjsx::class_init audionode(ctx, m, "AudioNode");
  qjsx::class_init scheduled(ctx, m, "AudioScheduledSourceNode");
  auto node = [&](qjsx::class_init& c) { c.extends(audionode).group(audio_nodes); };
  auto source = [&](qjsx::class_init& c) { c.extends(scheduled).group(audio_nodes); };

  if(!(ctors = js_context_values(ctx, &labsound_ctors)))
    return -1;

  if(!audionode.apply(js_audionode_members).ctor(js_illegal_constructor, 0))
    return -1;

  /* AudioScheduledSourceNode: the base of the sources, for instanceof.
   *
   * ```js
   * osc instanceof AudioScheduledSourceNode; // true
   * osc.onended = function(e) {};            // {type: 'ended', target: osc}
   * osc.start(when);
   * osc.stop(when);
   * ```
   *
   *   playbackState         'unscheduled', 'scheduled', 'playing', ...
   *   hasFinished           boolean
   *   isPlayingOrScheduled  boolean
   *   startWhen             sample frame, -1 when never scheduled
   *
   *   throws   TypeError on `new AudioScheduledSourceNode()`
   *
   * members come from js_audioscheduledsourcenode_funcs */
  if(!scheduled.extends(audionode).apply(js_audioscheduledsourcenode_members).ctor(js_illegal_constructor, 0))
    return -1;

  if(!qjsx::class_init(ctx, m, js_audiocontext_class_id, js_audiocontext_class)
          .apply(js_baseaudiocontext_members)
          .apply(js_audiocontext_members)
          .ctor(js_audiocontext_constructor, 0))
    return -1;

  /* OfflineAudioContext objects share AudioContext's class and finalizer,
   * with a prototype and constructor of their own, per spec */
  if(!qjsx::class_init(ctx, m, "OfflineAudioContext")
          .apply(js_baseaudiocontext_members)
          .apply(js_offlineaudiocontext_members)
          .ctor(js_offlineaudiocontext_constructor, 3))
    return -1;

  for(const auto& e : labsound_classes) {
    qjsx::class_init c(ctx, m, *e.id, *e.def);

    if(e.base == BASE_NODE)
      c.apply(node);
    else if(e.base == BASE_SOURCE)
      c.apply(source);

    e.members(c);

    if(!c.ctor(e.ctor, e.length))
      return -1;

    if(e.slot >= 0) {
      JS_FreeValue(ctx, ctors[e.slot]);
      ctors[e.slot] = JS_DupValue(ctx, c.constructor());
    }
  }

  if(!qjsx::class_init(ctx, m, js_audiosetting_class_id, js_audiosetting_class).apply(js_audiosetting_members))
    return -1;
  if(!qjsx::class_init(ctx, m, js_audioparam_class_id, js_audioparam_class).apply(js_audioparam_members))
    return -1;

  return 0;
}

extern "C" VISIBLE void
js_labsound_add_exports(JSContext* ctx, JSModuleDef* m) {
  JS_AddModuleExport(ctx, m, "AudioNode");
  JS_AddModuleExport(ctx, m, "AudioScheduledSourceNode");
  JS_AddModuleExport(ctx, m, "AudioContext");
  JS_AddModuleExport(ctx, m, "OfflineAudioContext");

  for(const auto& e : labsound_classes)
    JS_AddModuleExport(ctx, m, e.def->class_name);
}

#ifdef JS_SHARED_LIBRARY
#define JS_INIT_MODULE js_init_module
#else
#define JS_INIT_MODULE js_init_module_labsound
#endif

extern "C" VISIBLE JSModuleDef*
JS_INIT_MODULE(JSContext* ctx, const char* module_name) {
  JSModuleDef* m;

  if((m = JS_NewCModule(ctx, module_name, js_labsound_init))) {
    char *lf, *ll;

    if((lf = getenv("LABSOUND_LOGFILE"))) {
      FILE* f;

      if((f = fopen(lf, "a")))
        log_set_fp(f);
    }

    if((ll = getenv("LABSOUND_LOGLEVEL"))) {
      log_set_level(atoi(ll));
    }

    if(!lf && !ll)
      log_set_quiet(1);

    js_labsound_add_exports(ctx, m);
  }

  return m;
}
