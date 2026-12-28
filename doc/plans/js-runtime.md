# js-runtime.[ch]: per-runtime state for the quickjs-*.c/.cpp modules

A `.so` is loaded once per process, its init runs once per JSContext. All 11
modules keep JSValues in statics. With `labsound` this segfaults when an
`os.Worker` imports the module (`BUGS`:
labsound-static-protos-worker-crash).

`js-runtime.h` and `js-runtime.c` are plain C, use the `quickjs.h` API only and
sit next to `js-utils.h`. The header has `extern "C"` guards for the C++
modules.

## API

```c
/* process scope: ids once, classes once per runtime */
typedef struct {
  JSClassID* id;          /* the module's existing static */
  const JSClassDef* def;  /* gives name and finalizer */
} JSRuntimeClass;

int js_runtime_classes(JSContext*, const JSRuntimeClass*, size_t n);

/* context scope: the JSValues one context holds for C */
typedef struct {
  const char* name;       /* anchor class name, unique per module */
  uint32_t count;         /* number of slots */
  JSClassID id;
} JSContextStore;

JSValue* js_context_values(JSContext*, JSContextStore*);

/* runtime scope: C data, reference counted */
typedef struct {
  const char* name;       /* anchor class name, unique per module */
  size_t size;            /* bytes, zeroed on creation */
  void (*destroy)(JSRuntime*, void*);
  JSClassID id;
} JSRuntimeStore;

void* js_runtime_data(JSContext*, JSRuntimeStore*);
void* js_runtime_ref(void* data);
void js_runtime_unref(JSRuntime*, void* data);
```

Errors: `int` returns 0 or -1, pointers may be NULL, both with an exception
thrown.

Use in a module:

```c
enum { GAIN_CTOR, OSC_CTOR, VALUE_COUNT };
static JSContextStore store = {"LabSoundValues", VALUE_COUNT};

if(!(v = js_context_values(ctx, &store)))
  return -1;

v[GAIN_CTOR] = JS_DupValue(ctx, ctor);
```

## Internals

- `js_runtime_classes`: assigns ids, then `JS_NewClass` guarded by
  `JS_IsRegisteredClass`. Prototypes stay with `JS_SetClassProto`.
- ids on bellard: `JS_NewClassID` locks itself (`CONFIG_ATOMICS`).
- ids on quickjs-ng: the counter is per runtime, so under our mutex move it
  past our highest id first, then check by class name that none is taken.
- context anchor: one object of a private class, kept in that class's
  prototype slot. Its `gc_mark` marks the slots, its finalizer frees them.
- runtime records: a linked list `{rt, store, refs, data}` under a mutex. The
  anchor (one per context and store) holds one reference, each native object that stores the pointer one
  more.
- a record found while the anchor class is not registered in `rt` belongs to a
  dead runtime at the same address: unlink it, do not free it.
- lock: `pthread_mutex_t`, `SRWLOCK` on `_WIN32`. No JS calls while held.
- each module has its own copy of the helper's statics (separate `.so`, hidden
  symbols in the `.a`), so the store names must differ per module.

## Steps

1. Done (2026-12-28). `tests/bindings/runtime-workers.js`: the crash repro, one process per case.
   Verify: it fails.
2. Done (2026-12-28). `js-runtime.[ch]` and `tests/runtime/js-runtime-test.c`, a C host with two
   runtimes and two contexts in one of them. Wire into `CMakeLists.txt` (with
   `add_test`) next to `js-typedarray.c`. Verify: passes, clean under valgrind,
   builds against bellard and quickjs-ng.
3. Done (2026-12-28). Pilot on `quickjs-sndfile.c`. Verify: its tests and a worker case pass.
4. `quickjs-labsound.cpp`: ids, prototypes, constructors, `audio_nodes`,
   `offline_state`, `ended_queues`. Verify: step 1 passes, BUGS entry removed.
   Ids, prototypes and constructors done (2026-12-28); `ended_queues` is
   thread_local already; open: locks for `offline_state` and `audio_nodes`.
5. The other 9 modules, one commit each.
   Done: aubio, portaudio, portmidi, rubberband, samplerate, soundtouch.
6. `doc/js-runtime.md`; move the pattern into the `quickjs-native-bindings`
   skill.

## Open

- runtime scope is implemented and tested but has no user yet. Candidate:
  `offline_state` in labsound (step 4 decides).
- whether the pair should later be shared with the other qjs-* projects.
