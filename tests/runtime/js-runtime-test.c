/* C host for js-runtime.[ch]: several contexts, runtimes and threads in one
   process. JS_FreeRuntime() asserts when a value was leaked */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <pthread.h>
#endif
#include "js-runtime.h"

#define CHECK(cond) \
  do { \
    if(!(cond)) { \
      fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
      exit(1); \
    } \
  } while(0)

enum { VALUE_OBJECT, VALUE_FUNCTION, VALUE_COUNT };

typedef struct {
  int counter;
} Data;

static int destroyed, finalized;

static void
data_destroy(JSRuntime* rt, void* data) {
  destroyed++;
}

static void
thing_finalizer(JSRuntime* rt, JSValue val) {
  finalized++;
}

static JSClassID thing_id;
static const JSClassDef thing_def = {.class_name = "Thing", .finalizer = thing_finalizer};
static const JSRuntimeClass classes[] = {{&thing_id, &thing_def}};
static JSContextStore store = {"TestValues", VALUE_COUNT};
static JSRuntimeStore data_store = {"TestData", sizeof(Data), data_destroy};
static JSRuntimeStore quiet_store = {"TestQuiet", sizeof(Data), NULL};

/* what a module init does: class, a value referring back to the context,
   data */
static Data*
init(JSContext* ctx) {
  static const char src[] = "(function() { return this; })";
  JSValue* v;
  Data* data;

  CHECK(!js_runtime_classes(ctx, classes, 1));
  CHECK((v = js_context_values(ctx, &store)));
  CHECK(JS_IsUndefined(v[VALUE_OBJECT]));

  v[VALUE_OBJECT] = JS_NewObjectClass(ctx, thing_id);
  v[VALUE_FUNCTION] = JS_Eval(ctx, src, strlen(src), "test", JS_EVAL_TYPE_GLOBAL);
  CHECK(JS_IsFunction(ctx, v[VALUE_FUNCTION]));
  CHECK((data = js_runtime_data(ctx, &data_store)));
  CHECK(js_runtime_data(ctx, &quiet_store));
  return data;
}

static void
two_contexts(void) {
  JSRuntime* rt = JS_NewRuntime();
  JSContext *a = JS_NewContext(rt), *b = JS_NewContext(rt);
  Data *x = init(a), *y;
  JSValue* va;

  destroyed = finalized = 0;
  va = js_context_values(a, &store);
  y = init(b);

  CHECK(x == y);
  CHECK(js_runtime_data(a, &data_store) == x);
  CHECK(js_runtime_data(a, &quiet_store) != (void*)x);
  CHECK(js_context_values(a, &store) == va);
  CHECK(js_context_values(b, &store) != va);
  CHECK(JS_VALUE_GET_PTR(va[VALUE_OBJECT]) != JS_VALUE_GET_PTR(js_context_values(b, &store)[VALUE_OBJECT]));

  JS_RunGC(rt);
  CHECK(finalized == 0);

  JS_FreeContext(a);
  JS_RunGC(rt);
  CHECK(finalized == 1);
  CHECK(destroyed == 0);

  JS_FreeContext(b);
  JS_FreeRuntime(rt);
  CHECK(finalized == 2);
  CHECK(destroyed == 1);
}

static void
two_runtimes(void) {
  JSRuntime *r1 = JS_NewRuntime(), *r2 = JS_NewRuntime();
  JSContext *a = JS_NewContext(r1), *b = JS_NewContext(r2);
  Data *x, *y;
  JSClassID id;

  destroyed = finalized = 0;
  x = init(a);
  id = thing_id;
  y = init(b);

  CHECK(x != y);
  CHECK(thing_id == id);
  CHECK(JS_IsRegisteredClass(r2, thing_id));

  JS_FreeContext(a);
  JS_FreeRuntime(r1);
  CHECK(destroyed == 1);
  CHECK(finalized == 1);

  JS_FreeContext(b);
  JS_FreeRuntime(r2);
  CHECK(destroyed == 2);
}

/* a reference keeps the data past its contexts, even past the runtime */
static void
references(void) {
  JSRuntime* rt = JS_NewRuntime();
  JSContext* ctx = JS_NewContext(rt);
  Data *held, *next;

  destroyed = 0;
  held = js_runtime_ref(init(ctx));
  held->counter = 42;

  JS_FreeContext(ctx);
  CHECK((ctx = JS_NewContext(rt)));
  CHECK(js_runtime_data(ctx, &data_store) == held);
  JS_FreeContext(ctx);
  JS_FreeRuntime(rt);
  CHECK(destroyed == 0);

  /* a new runtime, maybe at the same address, starts from zero */
  rt = JS_NewRuntime();
  ctx = JS_NewContext(rt);
  next = init(ctx);
  CHECK(next != held);
  CHECK(next->counter == 0);

  js_runtime_unref(rt, held);
  CHECK(destroyed == 1);

  JS_FreeContext(ctx);
  JS_FreeRuntime(rt);
  CHECK(destroyed == 2);
}

/* a module loaded later must not get our ids */
static void
ids_stay_ours(void) {
  JSRuntime* rt = JS_NewRuntime();
  JSContext* ctx = JS_NewContext(rt);
  JSClassID other = 0;

  init(ctx);
  JS_NewClassID(rt, &other);
  CHECK(other != thing_id && other != store.id && other != data_store.id && other != quiet_store.id);

  JS_FreeContext(ctx);
  JS_FreeRuntime(rt);
}

#ifdef QUICKJS_NG
/* a module loaded earlier may hold one of our ids: that throws */
static void
id_taken(void) {
  JSRuntime* rt = JS_NewRuntime();
  JSContext* ctx = JS_NewContext(rt);
  static const JSClassDef def = {.class_name = "Foreign"};
  JSClassID other = 0;
  JSValue error;

  do {
    other = 0;
    JS_NewClassID(rt, &other);
  } while(other < thing_id);

  CHECK(!JS_NewClass(rt, thing_id, &def));
  CHECK(js_runtime_classes(ctx, classes, 1) == -1);
  error = JS_GetException(ctx);
  CHECK(JS_IsError(ctx, error));
  JS_FreeValue(ctx, error);

  JS_FreeContext(ctx);
  JS_FreeRuntime(rt);
}
#endif

#ifndef _WIN32
static void*
thread_main(void* arg) {
  int i;

  for(i = 0; i < 20; i++) {
    JSRuntime* rt = JS_NewRuntime();
    JSContext* ctx = JS_NewContext(rt);
    Data* data = init(ctx);

    CHECK(data->counter == 0);
    data->counter = 1;
    JS_FreeContext(ctx);
    JS_FreeRuntime(rt);
  }

  return 0;
}

static void
threads(void) {
  pthread_t t[4];
  size_t i;

  for(i = 0; i < countof(t); i++)
    CHECK(!pthread_create(&t[i], 0, thread_main, 0));

  for(i = 0; i < countof(t); i++)
    CHECK(!pthread_join(t[i], 0));
}
#endif

int
main(void) {
  two_contexts();
  two_runtimes();
  references();
  ids_stay_ours();
#ifdef QUICKJS_NG
  id_taken();
#endif
#ifndef _WIN32
  threads(); /* last, the counters are not thread safe */
#endif

  puts("ok");
  return 0;
}
