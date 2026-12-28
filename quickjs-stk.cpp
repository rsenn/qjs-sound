/* QuickJS module of STK, RtAudio and RtMidi: the module init;
 * the classes are in src/stk/ */
#include "src/stk/common.hpp"

using namespace stkjs;

/* one entry per file of src/stk/, in the order they are set up: the drums
 * chain their prototypes onto the one the instruments made */
static const struct {
  void (*exports)(JSContext*, JSModuleDef*);
  void (*init)(JSContext*, JSModuleDef*);
} stk_groups[] = {
    {js_stk_core_exports, js_stk_core_init},
    {js_stk_frames_exports, js_stk_frames_init},
    {js_stk_filter_exports, js_stk_filter_init},
    {js_stk_generator_exports, js_stk_generator_init},
    {js_stk_effect_exports, js_stk_effect_init},
    {js_stk_fm_exports, js_stk_fm_init},
    {js_stk_strings_exports, js_stk_strings_init},
    {js_stk_instrmnt_exports, js_stk_instrmnt_init},
    {js_stk_drums_exports, js_stk_drums_init},
    {js_stk_function_exports, js_stk_function_init},
    {js_stk_wvin_exports, js_stk_wvin_init},
    {js_stk_fileloop_exports, js_stk_fileloop_init},
    {js_stk_voicer_exports, js_stk_voicer_init},
#ifndef SOUND_NO_REALTIME
    {js_stk_wvout_exports, js_stk_wvout_init},
#endif
    {js_stk_midifile_exports, js_stk_midifile_init},
#ifndef SOUND_NO_REALTIME
    {js_stk_rtmidi_exports, js_stk_rtmidi_init},
    {js_stk_rtaudio_exports, js_stk_rtaudio_init},
#endif
};

int
js_stk_init(JSContext* ctx, JSModuleDef* m) {
  for(const auto& group : stk_groups)
    group.init(ctx, m);

  return 0;
}

extern "C" VISIBLE void
js_stk_add_exports(JSContext* ctx, JSModuleDef* m) {
  for(const auto& group : stk_groups)
    group.exports(ctx, m);
}

#ifdef JS_SHARED_LIBRARY
#define JS_INIT_MODULE js_init_module
#else
#define JS_INIT_MODULE js_init_module_stk
#endif

extern "C" VISIBLE JSModuleDef*
JS_INIT_MODULE(JSContext* ctx, const char* module_name) {
  JSModuleDef* m;

  if((m = JS_NewCModule(ctx, module_name, js_stk_init))) {
#ifdef USE_STK
    js_stk_add_exports(ctx, m);
#endif
  }

  return m;
}
