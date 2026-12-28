/* QuickJS module of SndObj: the module init;
 * the classes are in src/sndobj/ */
#include "src/sndobj/common.hpp"

using namespace sndobjjs;

/* one entry per file of src/sndobj/ that registers classes */
static const struct {
  void (*exports)(JSContext*, JSModuleDef*);
  void (*init)(JSContext*, JSModuleDef*);
} sndobj_groups[] = {
    {js_sndobj_table_exports, js_sndobj_table_init},
    {js_sndobj_generator_exports, js_sndobj_generator_init},
    {js_sndobj_effect_exports, js_sndobj_effect_init},
};

static int
js_sndobj_init(JSContext* ctx, JSModuleDef* m) {
  for(const auto& group : sndobj_groups)
    group.init(ctx, m);

  return 0;
}

extern "C" VISIBLE void
js_sndobj_add_exports(JSContext* ctx, JSModuleDef* m) {
  for(const auto& group : sndobj_groups)
    group.exports(ctx, m);
}

#ifdef JS_SHARED_LIBRARY
#define JS_INIT_MODULE js_init_module
#else
#define JS_INIT_MODULE js_init_module_sndobj
#endif

extern "C" VISIBLE JSModuleDef*
JS_INIT_MODULE(JSContext* ctx, const char* module_name) {
  JSModuleDef* m;

  if((m = JS_NewCModule(ctx, module_name, js_sndobj_init)))
    js_sndobj_add_exports(ctx, m);

  return m;
}
