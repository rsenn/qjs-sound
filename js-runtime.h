#ifndef JS_RUNTIME_H
#define JS_RUNTIME_H

/* state of a native module that is loaded once per process, while its init
 * runs once per JSContext, possibly on several threads.
 *
 *   scope    holds                 declare
 *   process  class id numbers      JSRuntimeClass[]
 *   context  JSValues used from C  JSContextStore
 *   runtime  C data, ref counted   JSRuntimeStore
 *
 * every module has its own copy of this code, so a store name has to be
 * unique across modules: prefix it with the module, "LabSoundValues".
 */

#include <quickjs-compat.h>

#ifdef __cplusplus
extern "C" {
#endif

/* one class of a module */
typedef struct {
  JSClassID* id;         /**< static of the module, 0 until registered */
  const JSClassDef* def; /**< name and callbacks */
} JSRuntimeClass;

/* the JSValues one context holds for C */
typedef struct {
  const char* name; /**< unique class name of the hidden holder object */
  uint32_t count;   /**< number of values */
  JSClassID id;     /**< leave 0 */
} JSContextStore;

/* C data of one runtime */
typedef struct {
  const char* name;                   /**< unique, like JSContextStore.name */
  size_t size;                        /**< bytes, zeroed on creation */
  void (*destroy)(JSRuntime*, void*); /**< NULL, or called before the free */
  JSClassID id;                       /**< leave 0 */
} JSRuntimeStore;

/* assigns the class ids and registers the classes in the runtime of ctx.
 * prototypes stay with `JS_SetClassProto`.
 *
 *   JSContext*             ctx      any context of the runtime
 *   const JSRuntimeClass*  classes  table of id and definition
 *   size_t                 n        entries in the table
 *
 *   returns  0, or -1 with an exception thrown
 */
int js_runtime_classes(JSContext* ctx, const JSRuntimeClass* classes, size_t n);

/* the values of ctx, all `JS_UNDEFINED` on first use. what is stored there
 * is marked for the GC and freed with the context.
 *
 *   returns  store->count values, or NULL with an exception thrown
 */
JSValue* js_context_values(JSContext* ctx, JSContextStore* store);

/* the data of the runtime of ctx, created on first use. every context that
 * asked for it holds one reference. it may only hold C data.
 *
 *   returns  store->size bytes, or NULL with an exception thrown
 */
void* js_runtime_data(JSContext* ctx, JSRuntimeStore* store);

/* one more reference, for a native object that keeps the data pointer */
void* js_runtime_ref(void* data);

/* drops a reference, the last one calls destroy and frees the data */
void js_runtime_unref(JSRuntime* rt, void* data);

#ifdef __cplusplus
}
#endif

#endif /* defined(JS_RUNTIME_H) */
