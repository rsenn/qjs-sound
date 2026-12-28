/* QuickJS module of PortAudio: the module init;
 * the classes and functions are in src/portaudio/ */
#include "src/portaudio/common.h"

/* one entry per file of src/portaudio/ */
static const struct {
  void (*exports)(JSContext*, JSModuleDef*);
  int (*init)(JSContext*, JSModuleDef*);
} portaudio_groups[] = {
    {js_portaudio_functions_exports, js_portaudio_functions_init},
    {js_portaudio_stream_exports, js_portaudio_stream_init},
    {js_portaudio_deviceinfo_exports, js_portaudio_deviceinfo_init},
    {js_portaudio_hostapiinfo_exports, js_portaudio_hostapiinfo_init},
    {js_portaudio_collections_exports, js_portaudio_collections_init},
};

static int
js_portaudio_init(JSContext* ctx, JSModuleDef* m) {
  for(size_t i = 0; i < countof(portaudio_groups); i++)
    if(portaudio_groups[i].init(ctx, m))
      return -1;

  return 0;
}

VISIBLE void
js_portaudio_add_exports(JSContext* ctx, JSModuleDef* m) {
  for(size_t i = 0; i < countof(portaudio_groups); i++)
    portaudio_groups[i].exports(ctx, m);
}

#ifdef JS_SHARED_LIBRARY
#define JS_INIT_MODULE js_init_module
#else
#define JS_INIT_MODULE js_init_module_portaudio
#endif

VISIBLE JSModuleDef*
JS_INIT_MODULE(JSContext* ctx, const char* module_name) {
  JSModuleDef* m;

  if((m = JS_NewCModule(ctx, module_name, js_portaudio_init))) {
    js_portaudio_add_exports(ctx, m);
  }

  return m;
}
