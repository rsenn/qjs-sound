#include "js-runtime.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* the lock guards the class ids and the record list, the only state shared
   between threads. never call into JS while holding it: an allocation can
   run a finalizer that takes it */
#ifdef _WIN32
#include <windows.h>
static SRWLOCK lock = SRWLOCK_INIT;
#define LOCK() AcquireSRWLockExclusive(&lock)
#define UNLOCK() ReleaseSRWLockExclusive(&lock)
#else
#include <pthread.h>
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
#define LOCK() pthread_mutex_lock(&lock)
#define UNLOCK() pthread_mutex_unlock(&lock)
#endif

/* data of one store in one runtime */
typedef struct Record {
  struct Record* next;
  JSRuntime* rt;
  const JSRuntimeStore* store;
  uint32_t refs; /**< one per context, one per js_runtime_ref() */
  union {
    long double d;
    void* p;
    int64_t i;
  } data[]; /**< store->size bytes, aligned for any type */
} Record;

/* holder of the values of one context */
typedef struct {
  uint32_t count;
  JSValue values[];
} Values;

static Record* records;

/* needs the lock */
static Record**
record_link(const JSRuntime* rt, const JSRuntimeStore* store) {
  Record** p;

  for(p = &records; *p; p = &(*p)->next)
    if((*p)->rt == rt && (*p)->store == store)
      break;

  return p;
}

#ifdef QUICKJS_NG
static JSClassID highest_id; /* of all ids assigned here */

/* ng counts class ids per runtime and does not count the ones passed in:
   take ids of rt until ours are behind its counter. needs the lock */
static void
skip_ids(JSRuntime* rt) {
  JSClassID scratch = 0;

  while(scratch < highest_id) {
    scratch = 0;
    JS_NewClassID(rt, &scratch);
  }
}

/* -1 when another module registered a class at our id */
static int
check_name(JSContext* ctx, JSClassID id, const char* name) {
  JSAtom atom = JS_GetClassName(JS_GetRuntime(ctx), id);
  const char* s;
  int ret;

  s = JS_AtomToCString(ctx, atom);
  ret = s && !strcmp(s, name) ? 0 : -1;
  JS_FreeCString(ctx, s);
  JS_FreeAtom(ctx, atom);

  if(ret)
    JS_ThrowInternalError(ctx, "%s: class id %u is taken by another module", name, (unsigned)id);

  return ret;
}
#endif

/* assigns the missing ids of classes the runtime does not have yet */
static void
assign_ids(JSRuntime* rt, const JSRuntimeClass* classes, size_t n) {
  size_t i;

  LOCK();

#ifdef QUICKJS_NG
  for(i = 0; i < n; i++)
    if(!*classes[i].id || !JS_IsRegisteredClass(rt, *classes[i].id)) {
      skip_ids(rt);
      break;
    }
#endif

  for(i = 0; i < n; i++) {
    JS_NewClassID(rt, classes[i].id);
#ifdef QUICKJS_NG
    if(*classes[i].id > highest_id)
      highest_id = *classes[i].id;
#endif
  }

  UNLOCK();
}

/* 1 when the class is new in the runtime, 0 when it was there, -1 on error */
static int
register_class(JSContext* ctx, JSClassID id, const JSClassDef* def) {
  JSRuntime* rt = JS_GetRuntime(ctx);

  if(JS_IsRegisteredClass(rt, id)) {
#ifdef QUICKJS_NG
    return check_name(ctx, id, def->class_name);
#else
    return 0;
#endif
  }

  if(JS_NewClass(rt, id, def)) {
    JS_ThrowOutOfMemory(ctx);
    return -1;
  }

  return 1;
}

int
js_runtime_classes(JSContext* ctx, const JSRuntimeClass* classes, size_t n) {
  size_t i;

  assign_ids(JS_GetRuntime(ctx), classes, n);

  for(i = 0; i < n; i++)
    if(register_class(ctx, *classes[i].id, classes[i].def) < 0)
      return -1;

  return 0;
}

/* the holder is an object in the class prototype slot of a private class:
 * one per JSContext, out of reach of scripts, finalized with its context.
 *
 * returns the opaque of the holder of ctx, or NULL when it has none
 */
static void*
holder_get(JSContext* ctx, JSClassID id) {
  JSValue obj = JS_GetClassProto(ctx, id);
  void* opaque = JS_GetOpaque(obj, id);

  JS_FreeValue(ctx, obj);
  return opaque;
}

static int
holder_set(JSContext* ctx, JSClassID id, void* opaque) {
  JSValue obj = JS_NewObjectProtoClass(ctx, JS_NULL, id);

  if(JS_IsException(obj))
    return -1;

  JS_SetOpaque(obj, opaque);
  JS_SetClassProto(ctx, id, obj);
  return 0;
}

static void
values_finalizer(JSRuntime* rt, JSValue val) {
  JSClassID id;
  Values* v;
  uint32_t i;

  if(!(v = JS_GetAnyOpaque(val, &id)))
    return;

  for(i = 0; i < v->count; i++)
    JS_FreeValueRT(rt, v->values[i]);

  js_free_rt(rt, v);
}

static void
values_mark(JSRuntime* rt, JSValueConst val, JS_MarkFunc* mark_func) {
  JSClassID id;
  Values* v;
  uint32_t i;

  if((v = JS_GetAnyOpaque(val, &id)))
    for(i = 0; i < v->count; i++)
      JS_MarkValue(rt, v->values[i], mark_func);
}

JSValue*
js_context_values(JSContext* ctx, JSContextStore* store) {
  const JSClassDef def = {.class_name = store->name, .finalizer = values_finalizer, .gc_mark = values_mark};
  const JSRuntimeClass cls = {&store->id, &def};
  Values* v;
  uint32_t i;

  if(js_runtime_classes(ctx, &cls, 1))
    return NULL;

  if((v = holder_get(ctx, store->id)))
    return v->values;

  if(!(v = js_malloc(ctx, sizeof(Values) + store->count * sizeof(JSValue))))
    return NULL;

  v->count = store->count;

  for(i = 0; i < v->count; i++)
    v->values[i] = JS_UNDEFINED;

  if(holder_set(ctx, store->id, v)) {
    js_free(ctx, v);
    return NULL;
  }

  return v->values;
}

static Record*
record_of(void* data) {
  return (Record*)((char*)data - offsetof(Record, data));
}

void*
js_runtime_ref(void* data) {
  LOCK();
  record_of(data)->refs++;
  UNLOCK();
  return data;
}

void
js_runtime_unref(JSRuntime* rt, void* data) {
  Record *r = record_of(data), **p;
  uint32_t refs;

  LOCK();

  if(!(refs = --r->refs))
    for(p = &records; *p; p = &(*p)->next)
      if(*p == r) {
        *p = r->next;
        break;
      }

  UNLOCK();

  if(refs)
    return;

  if(r->store->destroy)
    r->store->destroy(rt, data);

  free(r);
}

static void
data_finalizer(JSRuntime* rt, JSValue val) {
  JSClassID id;
  void* data;

  if((data = JS_GetAnyOpaque(val, &id)))
    js_runtime_unref(rt, data);
}

/* a record filed under a runtime that has no holder class yet belonged to an
   earlier one at that address. it is left allocated, whatever that runtime
   leaked still points to it */
static void
record_forget(const JSRuntime* rt, const JSRuntimeStore* store) {
  Record** p;

  LOCK();

  if(*(p = record_link(rt, store)))
    *p = (*p)->next;

  UNLOCK();
}

/* the record of rt with one more reference, NULL when out of memory */
static Record*
record_acquire(JSRuntime* rt, const JSRuntimeStore* store) {
  Record* r;

  LOCK();

  if(!(r = *record_link(rt, store)) && (r = calloc(1, sizeof(Record) + store->size))) {
    r->rt = rt;
    r->store = store;
    r->next = records;
    records = r;
  }

  if(r)
    r->refs++;

  UNLOCK();
  return r;
}

void*
js_runtime_data(JSContext* ctx, JSRuntimeStore* store) {
  const JSClassDef def = {.class_name = store->name, .finalizer = data_finalizer};
  JSRuntime* rt = JS_GetRuntime(ctx);
  void* data;
  Record* r;
  int fresh;

  assign_ids(rt, &(JSRuntimeClass){&store->id, &def}, 1);

  if((fresh = register_class(ctx, store->id, &def)) < 0)
    return NULL;

  if(fresh)
    record_forget(rt, store);

  if((data = holder_get(ctx, store->id)))
    return data;

  if(!(r = record_acquire(rt, store))) {
    JS_ThrowOutOfMemory(ctx);
    return NULL;
  }

  if(holder_set(ctx, store->id, r->data)) {
    js_runtime_unref(rt, r->data);
    return NULL;
  }

  return r->data;
}
