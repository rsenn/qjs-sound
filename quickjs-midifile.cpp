/* midifile: Standard MIDI Files through craigsapp/midifile. Skeleton: the
 * module loads and links, parse() and write() throw until they are written.
 *
 * Planned surface, the same Song as lib/smf.js (doc/plans/smf.md):
 *
 * ```js
 * import { parse, write } from 'midifile';
 * const { song, warnings } = parse(bytes, { strict: false });
 * const bytes2 = write(song);
 * ```
 *
 * The views (channelView, merged, timeline, ...) stay in lib/smf.js and run
 * on the Song from either backend.
 */
#include <quickjs-compat.h>
#ifndef QUICKJS_NG
#include <cutils.h>
#endif
#include <sstream>
#include <string>
#include "defines.h"
#include "MidiFile.h"

/* parse: bytes of a file to a Song; not written yet.
 *
 * ```js
 * parse(bytes, { strict: false }); // { song, warnings }
 * ```
 *
 *   ArrayBuffer|TypedArray  bytes         the file
 *   boolean                 opts.strict   throw on damage, default false
 *
 *   returns  { song, warnings: string[] }
 *   throws   Error "midifile.parse: not implemented"
 *
 * exported by name in js_midifile_funcs.
 */
static JSValue
js_midifile_parse(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  return JS_ThrowInternalError(ctx, "midifile.parse: not implemented");
}

/* write: a Song to the bytes of a file; not written yet.
 *
 * ```js
 * write(song); // Uint8Array
 * ```
 *
 *   object  song  a Song as lib/smf.js parse() returns it
 *
 *   returns  Uint8Array
 *   throws   Error "midifile.write: not implemented"
 *
 * exported by name in js_midifile_funcs.
 */
static JSValue
js_midifile_write(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  return JS_ThrowInternalError(ctx, "midifile.write: not implemented");
}

/* probe: the size in bytes of a one-note file written by midifile itself.
 *
 * ```js
 * probe(); // header 14, track header 8, note-on 4, end of track 4
 * ```
 *
 *   returns  number
 *
 * proves the library is linked; goes away with the skeleton. A track
 * without an event cannot be written: MidiFile::write() calls back() on
 * the empty list, the binding must add an end-of-track event first.
 */
static JSValue
js_midifile_probe(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  smf::MidiFile file;
  std::stringstream out;

  file.setTicksPerQuarterNote(480);
  file.addNoteOn(0, 0, 0, 60, 100);
  file.write(out);

  return JS_NewUint32(ctx, (uint32_t)out.str().size());
}

static const JSCFunctionListEntry js_midifile_funcs[] = {
    JS_CFUNC_DEF("parse", 1, js_midifile_parse),
    JS_CFUNC_DEF("write", 1, js_midifile_write),
    JS_CFUNC_DEF("probe", 0, js_midifile_probe),
};

static int
js_midifile_init(JSContext* ctx, JSModuleDef* m) {
  return JS_SetModuleExportList(ctx, m, js_midifile_funcs, countof(js_midifile_funcs));
}

#ifdef JS_SHARED_LIBRARY
#define JS_INIT_MODULE js_init_module
#else
#define JS_INIT_MODULE js_init_module_midifile
#endif

extern "C" VISIBLE JSModuleDef*
JS_INIT_MODULE(JSContext* ctx, const char* module_name) {
  JSModuleDef* m;

  if((m = JS_NewCModule(ctx, module_name, js_midifile_init)))
    JS_AddModuleExportList(ctx, m, js_midifile_funcs, countof(js_midifile_funcs));

  return m;
}
