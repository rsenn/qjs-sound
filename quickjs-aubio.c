/* QuickJS module of aubio: the module init;
 * the classes are in src/aubio/ */
#include "src/aubio/common.h"

/* one entry per file of src/aubio/ that registers a class */
static const struct {
  void (*exports)(JSContext*, JSModuleDef*);
  int (*init)(JSContext*, JSModuleDef*);
} aubio_groups[] = {
    {js_aubio_notes_exports, js_aubio_notes_init},
    {js_aubio_onset_exports, js_aubio_onset_init},
    {js_aubio_pitch_exports, js_aubio_pitch_init},
    {js_aubio_tempo_exports, js_aubio_tempo_init},
};

static int
js_aubio_init(JSContext* ctx, JSModuleDef* m) {
  for(size_t i = 0; i < countof(aubio_groups); i++)
    if(aubio_groups[i].init(ctx, m))
      return -1;

  return 0;
}

VISIBLE void
js_aubio_add_exports(JSContext* ctx, JSModuleDef* m) {
  for(size_t i = 0; i < countof(aubio_groups); i++)
    aubio_groups[i].exports(ctx, m);
}

#ifdef JS_SHARED_LIBRARY
#define JS_INIT_MODULE js_init_module
#else
#define JS_INIT_MODULE js_init_module_aubio
#endif

VISIBLE JSModuleDef*
JS_INIT_MODULE(JSContext* ctx, const char* module_name) {
  JSModuleDef* m;

  if((m = JS_NewCModule(ctx, module_name, js_aubio_init))) {
    js_aubio_add_exports(ctx, m);
  }

  return m;
}
