/* QuickJS module of PortMidi: the module init;
 * the classes and functions are in src/portmidi/ */
#include "src/portmidi/common.h"

/* one entry per file of src/portmidi/ */
static const struct {
  void (*exports)(JSContext*, JSModuleDef*);
  int (*init)(JSContext*, JSModuleDef*);
} portmidi_groups[] = {
    {js_portmidi_functions_exports, js_portmidi_functions_init},
    {js_portmidi_stream_exports, js_portmidi_stream_init},
    {js_portmidi_deviceinfo_exports, js_portmidi_deviceinfo_init},
    {js_portmidi_devices_exports, js_portmidi_devices_init},
};

static int
js_portmidi_init(JSContext* ctx, JSModuleDef* m) {
  for(size_t i = 0; i < countof(portmidi_groups); i++)
    if(portmidi_groups[i].init(ctx, m))
      return -1;

  return 0;
}

VISIBLE void
js_portmidi_add_exports(JSContext* ctx, JSModuleDef* m) {
  for(size_t i = 0; i < countof(portmidi_groups); i++)
    portmidi_groups[i].exports(ctx, m);
}

#ifdef JS_SHARED_LIBRARY
#define JS_INIT_MODULE js_init_module
#else
#define JS_INIT_MODULE js_init_module_portmidi
#endif

VISIBLE JSModuleDef*
JS_INIT_MODULE(JSContext* ctx, const char* module_name) {
  JSModuleDef* m;

  if((m = JS_NewCModule(ctx, module_name, js_portmidi_init))) {
    js_portmidi_add_exports(ctx, m);
  }

  return m;
}
