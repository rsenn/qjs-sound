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
#include <exception>
#include <string>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <utility>
#include "defines.h"
#include "MidiFile.h"
#include "js-typedarray.h"

/* a value freed at the end of its scope */
struct Value {
  JSContext* ctx;
  JSValue v;

  Value(JSContext* c, JSValue val) : ctx(c), v(val) {}
  Value(const Value&) = delete;
  ~Value() { JS_FreeValue(ctx, v); }
};

/* throw a plain Error, as lib/smf.js does */
static JSValue
throw_error(JSContext* ctx, const char* msg) {
  JSValue error = JS_NewError(ctx);

  JS_DefinePropertyValueStr(ctx, error, "message", JS_NewString(ctx, msg), JS_PROP_WRITABLE | JS_PROP_CONFIGURABLE);
  return JS_Throw(ctx, error);
}

/* define an own property; a setter on the prototype is not run */
static void
define(JSContext* ctx, JSValueConst obj, const char* name, JSValue val) {
  JS_DefinePropertyValueStr(ctx, obj, name, val, JS_PROP_C_W_E);
}

/* get_bytes: extracts raw uint8_t pointer and length from a JS value that must be
 * an ArrayBuffer, TypedArray, or DataView. Throws TypeError otherwise.
 * Uses js_typedarray_get from js-typedarray.h which honours byteOffset and length.
 * Returns true on success, false on error (exception already thrown). */
static bool
get_bytes(JSContext* ctx, JSValueConst val, const uint8_t** out_ptr, size_t* out_len) {
  BufferView view;
  if(js_typedarray_get(ctx, val, &view) != 0) {
    JS_ThrowTypeError(ctx, "midifile.parse: bytes must be an ArrayBuffer or a TypedArray");
    return false;
  }
  if(out_ptr) *out_ptr = static_cast<const uint8_t*>(view.ptr);
  if(out_len) *out_len = view.len;
  return true;
}

/* Helper: warn() appends a warning message to the warnings array, or throws in strict mode.
 * Returns true if an exception was thrown (strict mode), false otherwise. */
static bool
warn(JSContext* ctx, JSValueConst warnings, const char* msg, bool strict) {
  if(strict) {
    throw_error(ctx, msg);
    return true;
  } else {
    JSValue str = JS_NewString(ctx, msg);
    int32_t len = 0;
    JSValue len_val = JS_GetPropertyStr(ctx, warnings, "length");
    JS_ToInt32(ctx, &len, len_val);
    JS_FreeValue(ctx, len_val);
    JS_DefinePropertyValueUint32(ctx, warnings, len, str, JS_PROP_C_W_E);
    return false;
  }
}

/* read a variable-length quantity of any length at *p, stopping before end.
 * false: end came first, *p is where it stopped */
static bool
read_vlq(const uint8_t* data, uint64_t end, uint64_t* p, double* out) {
  double val = 0;

  while(*p < end) {
    uint8_t b = data[(*p)++];

    val = val * 128 + (b & 0x7f);

    if(!(b & 0x80)) {
      *out = val;
      return true;
    }
  }

  return false;
}

/* a tick as a Number; integers stay int-tagged as far as they are exact */
static JSValue
new_tick(JSContext* ctx, double tick) {
  return tick <= 9007199254740991.0 ? JS_NewInt64(ctx, (int64_t)tick) : JS_NewFloat64(ctx, tick);
}

/* a tick as `${tick}` prints it: "1.5e+27", "Infinity" */
static std::string
tick_text(JSContext* ctx, double tick) {
  JSValue v = new_tick(ctx, tick);
  const char* str = JS_ToCString(ctx, v);
  std::string ret = str ? str : "";

  JS_FreeCString(ctx, str);
  JS_FreeValue(ctx, v);
  return ret;
}

/* parse the events of one track, the way parseTrack() of lib/smf.js does.
 *
 *   uint64_t*  pos     in: first byte of the track, out: where parsing stopped
 *   uint64_t   end     end of the chunk, never past len
 *   JSValue    events  array the events are appended to
 *   double*    last    tick of the last delta read
 *
 *   returns bool       false: an exception is pending (strict mode)
 */
static bool
parse_track(JSContext* ctx, const uint8_t* data, uint64_t len, uint64_t* pos, uint64_t end, size_t index,
            JSValueConst events, JSValueConst warnings, bool strict, double* last) {
  uint64_t p = *pos;
  uint32_t event_count = 0;
  uint8_t running_status = 0;
  double tick = 0;
  bool ended = false, cut_off = false;
  std::string prefix = "track " + std::to_string(index) + ": ";

  while(p < end && !ended) {
    double delta, n;

    if((cut_off = !read_vlq(data, end, &p, &delta)))
      break;

    *last = tick += delta;

    /* a delta may end the chunk: the status then comes from what follows */
    uint8_t s;

    if((s = p < len ? data[p] : 0) == 0xff) {
      uint8_t type = p + 1 < len ? data[p + 1] : 0;

      p += 2;

      if((cut_off = !read_vlq(data, end, &p, &n) || p + n > end))
        break;

      if(type == 0x2f) {
        ended = true;
      } else {
        JSValue event = JS_NewObject(ctx);

        define(ctx, event, "tick", new_tick(ctx, tick));
        define(ctx, event, "meta", JS_NewInt32(ctx, type));
        define(ctx, event, "data", js_typedarray_copy(ctx, &data[p], (size_t)n, TYPEDARRAY_UINT8));
        JS_DefinePropertyValueUint32(ctx, events, event_count++, event, JS_PROP_C_W_E);
      }

      p += (uint64_t)n;
      continue;
    }

    if(s == 0xf0 || s == 0xf7) {
      p++;

      if((cut_off = !read_vlq(data, end, &p, &n) || p + n > end))
        break;

      JSValue event = JS_NewObject(ctx), bytes = JS_NewArray(ctx);

      JS_DefinePropertyValueUint32(ctx, bytes, 0, JS_NewInt32(ctx, s), JS_PROP_C_W_E);

      for(uint32_t i = 0; i < n; ++i)
        JS_DefinePropertyValueUint32(ctx, bytes, i + 1, JS_NewInt32(ctx, data[p + i]), JS_PROP_C_W_E);

      define(ctx, event, "tick", new_tick(ctx, tick));
      define(ctx, event, "bytes", bytes);
      JS_DefinePropertyValueUint32(ctx, events, event_count++, event, JS_PROP_C_W_E);
      p += (uint64_t)n;
      continue;
    }

    if(s >= 0xf1) {
      char hex[3];

      snprintf(hex, sizeof(hex), "%x", s);

      if(warn(ctx, warnings, (prefix + "stray system byte 0x" + hex + " at tick " + tick_text(ctx, tick)).c_str(), strict))
        return false;

      p++;
      continue;
    }

    /* running status survives meta, sysex and stray bytes */
    if(s & 0x80) {
      running_status = s;
      p++;
    } else if(!running_status) {
      if(warn(ctx, warnings, (prefix + "data byte without status at tick " + tick_text(ctx, tick)).c_str(), strict))
        return false;

      p++;
      continue;
    }

    int data_bytes = (running_status & 0xf0) == 0xc0 || (running_status & 0xf0) == 0xd0 ? 1 : 2;

    if((cut_off = p + data_bytes > end))
      break;

    JSValue event = JS_NewObject(ctx), bytes = JS_NewArray(ctx);

    JS_DefinePropertyValueUint32(ctx, bytes, 0, JS_NewInt32(ctx, running_status), JS_PROP_C_W_E);

    for(int i = 0; i < data_bytes; ++i)
      JS_DefinePropertyValueUint32(ctx, bytes, i + 1, JS_NewInt32(ctx, data[p + i]), JS_PROP_C_W_E);

    define(ctx, event, "tick", new_tick(ctx, tick));
    define(ctx, event, "bytes", bytes);
    JS_DefinePropertyValueUint32(ctx, events, event_count++, event, JS_PROP_C_W_E);
    p += data_bytes;
  }

  *pos = p;

  return !(cut_off && warn(ctx, warnings, (prefix + "event cut off at byte " + std::to_string(p)).c_str(), strict));
}

/* JS module function: parse - parse MIDI file bytes into a Song.
 * args: bytes (ArrayBuffer/TypedArray), { strict?: boolean }
 * returns: { song, warnings }
 * throws: TypeError for bad input, Error("not a MIDI file") for invalid files
 */
static JSValue
js_midifile_parse(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  if(argc < 1) {
    return JS_ThrowTypeError(ctx, "midifile.parse: missing bytes argument");
  }

  // Parse options: second argument { strict: boolean }
  bool strict = false;
  if(argc >= 2 && !JS_IsUndefined(argv[1]) && !JS_IsNull(argv[1])) {
    if(!JS_IsObject(argv[1])) {
      return JS_ThrowTypeError(ctx, "midifile.parse: options must be an object");
    }
    Value strict_val(ctx, JS_GetPropertyStr(ctx, argv[1], "strict"));

    if(JS_IsException(strict_val.v))
      return JS_EXCEPTION;

    strict = JS_ToBool(ctx, strict_val.v);
  }

  const uint8_t* data;
  size_t len;
  if(!get_bytes(ctx, argv[0], &data, &len)) {
    return JS_EXCEPTION;
  }

  // Check for minimum MIDI file size (MThd header = 14 bytes)
  if(len < 14) {
    return throw_error(ctx, "not a MIDI file");
  }

  // Check for MThd signature
  if(data[0] != 'M' || data[1] != 'T' || data[2] != 'h' || data[3] != 'd') {
    return throw_error(ctx, "not a MIDI file");
  }

  // Read header fields
  uint64_t header_len = (uint32_t)data[4] << 24 | (uint32_t)data[5] << 16 | (uint32_t)data[6] << 8 | data[7];
  uint16_t format = (uint16_t)data[8] << 8 | data[9];
  uint16_t ntrk = (uint16_t)data[10] << 8 | data[11];
  uint16_t division_raw = (uint16_t)data[12] << 8 | data[13];

  // Build Song object
  Value song_val(ctx, JS_NewObject(ctx)), warnings_val(ctx, JS_NewArray(ctx)), tracks_val(ctx, JS_NewArray(ctx));
  JSValueConst song = song_val.v, warnings = warnings_val.v, tracks = tracks_val.v;
  uint64_t pos = 8 + header_len;
  size_t found_tracks = 0;

  define(ctx, song, "format", JS_NewUint32(ctx, format));

  if(!(division_raw & 0x8000)) {
    define(ctx, song, "ppq", JS_NewInt32(ctx, division_raw));
  } else {
    int code = 256 - (division_raw >> 8);
    double fps;

    if(!(fps = code == 24 || code == 25 || code == 30 ? code : code == 29 ? 29.97 : 0)) {
      if(warn(ctx, warnings, ("unknown SMPTE frame rate " + std::to_string(code)).c_str(), strict))
        return JS_EXCEPTION;

      fps = 25;
    }

    JSValue smpte = JS_NewObject(ctx);

    define(ctx, smpte, "fps", JS_NewFloat64(ctx, fps));
    define(ctx, smpte, "tpf", JS_NewInt32(ctx, division_raw & 0xff));
    define(ctx, song, "smpte", smpte);
  }

  define(ctx, song, "tracks", JS_DupValue(ctx, tracks));

  // Chunk walker; offsets are 64-bit, a chunk length is any 32-bit value
  while(pos + 8 <= len) {
    uint32_t chunk_len = (uint32_t)data[pos + 4] << 24 | (uint32_t)data[pos + 5] << 16 | (uint32_t)data[pos + 6] << 8 | data[pos + 7];

    if(!memcmp(&data[pos], "MTrk", 4)) {
      uint64_t p = pos + 8, next = p + chunk_len, end = std::min<uint64_t>(next, len);
      double last = 0;

      if(next > len && warn(ctx, warnings, ("track " + std::to_string(found_tracks) + " is truncated").c_str(), strict))
        return JS_EXCEPTION;

      Value events(ctx, JS_NewArray(ctx));

      if(!parse_track(ctx, data, len, &p, end, found_tracks, events.v, warnings, strict, &last))
        return JS_EXCEPTION;

      JSValue track = JS_NewObject(ctx);

      define(ctx, track, "end", new_tick(ctx, last));
      define(ctx, track, "events", JS_DupValue(ctx, events.v));
      JS_DefinePropertyValueUint32(ctx, tracks, found_tracks++, track, JS_PROP_C_W_E);
      pos = next;

      /* a chunk length longer than the track: the next track starts right after its end-of-track event */
      if(p < end && p + 4 <= len && !memcmp(&data[p], "MTrk", 4)) {
        if(warn(ctx, warnings, ("track " + std::to_string(found_tracks - 1) + ": chunk length " + std::to_string(chunk_len) + " is longer than the track").c_str(), strict))
          return JS_EXCEPTION;

        pos = p;
      }
    } else {
      bool printable = true;

      for(int i = 0; i < 4; ++i)
        if(data[pos + i] < 32 || data[pos + i] > 126)
          printable = false;

      if(printable && pos + 8 + chunk_len <= len) {
        pos += 8 + chunk_len;
      } else {
        uint64_t n = pos + 1;

        while(n + 4 <= len && memcmp(&data[n], "MTrk", 4))
          n++;

        if(warn(ctx, warnings, ("garbage before byte " + std::to_string(n)).c_str(), strict))
          return JS_EXCEPTION;

        pos = n;
      }
    }
  }

  if(found_tracks != ntrk && warn(ctx, warnings, ("header says " + std::to_string(ntrk) + " tracks, file has " + std::to_string(found_tracks)).c_str(), strict))
    return JS_EXCEPTION;

  JSValue result = JS_NewObject(ctx);

  define(ctx, result, "song", JS_DupValue(ctx, song));
  define(ctx, result, "warnings", JS_DupValue(ctx, warnings));
  return result;
}

/* append a variable-length quantity; val is finite and not negative */
static void
write_vlq(std::vector<uint8_t>& out, double val) {
  double n = std::floor(val);
  std::vector<uint8_t> bytes(1, (uint8_t)std::fmod(n, 128));

  while((n = std::floor(n / 128)) > 0)
    bytes.push_back((uint8_t)std::fmod(n, 128) | 0x80);

  out.insert(out.end(), bytes.rbegin(), bytes.rend());
}

/* append the low size bytes of val, big-endian */
static void
write_be(std::vector<uint8_t>& out, uint32_t val, int size) {
  while(size-- > 0)
    out.push_back(val >> (size * 8));
}

/* the length of an array or typed array; false: an exception is pending */
static bool
get_length(JSContext* ctx, JSValueConst list, uint32_t* len) {
  if(!JS_IsObject(list)) {
    JS_ThrowTypeError(ctx, "midifile.write: bytes, data and events must be arrays");
    return false;
  }

  Value val(ctx, JS_GetPropertyStr(ctx, list, "length"));

  return !JS_IsException(val.v) && !JS_ToUint32(ctx, len, val.v);
}

/* append list[first..] as bytes, converted as Uint8Array.from() does */
static bool
push_bytes(JSContext* ctx, std::vector<uint8_t>& out, JSValueConst list, uint32_t first) {
  uint32_t len;

  if(!get_length(ctx, list, &len))
    return false;

  for(uint32_t i = first; i < len; ++i) {
    Value item(ctx, JS_GetPropertyUint32(ctx, list, i));
    int32_t byte;

    if(JS_IsException(item.v) || JS_ToInt32(ctx, &byte, item.v))
      return false;

    out.push_back((uint8_t)byte);
  }

  return true;
}

/* the bytes of one event, without its delta time */
static bool
write_event(JSContext* ctx, std::vector<uint8_t>& out, JSValueConst event) {
  Value meta(ctx, JS_GetPropertyStr(ctx, event, "meta"));

  if(!JS_IsUndefined(meta.v)) {
    Value data(ctx, JS_GetPropertyStr(ctx, event, "data"));
    int32_t type;
    uint32_t len;

    if(JS_ToInt32(ctx, &type, meta.v) || !get_length(ctx, data.v, &len))
      return false;

    out.push_back(0xff);
    out.push_back((uint8_t)type);
    write_vlq(out, len);
    return push_bytes(ctx, out, data.v, 0);
  }

  Value bytes(ctx, JS_GetPropertyStr(ctx, event, "bytes"));
  uint32_t len;

  if(!get_length(ctx, bytes.v, &len))
    return false;

  Value status(ctx, JS_GetPropertyUint32(ctx, bytes.v, 0));
  double s = 0;

  if(JS_IsNumber(status.v))
    JS_ToFloat64(ctx, &s, status.v);

  /* sysex: the file form has a length after the status byte */
  if(s == 0xf0 || s == 0xf7) {
    out.push_back((uint8_t)s);
    write_vlq(out, len - 1);
    return push_bytes(ctx, out, bytes.v, 1);
  }

  return push_bytes(ctx, out, bytes.v, 0);
}

/* append the MTrk chunk of a track: its events stable-sorted by tick, then
 * the end-of-track event at `end`, or at the last event when that is later */
static bool
write_track(JSContext* ctx, std::vector<uint8_t>& out, JSValueConst track) {
  Value events(ctx, JS_GetPropertyStr(ctx, track, "events"));
  std::vector<std::pair<double, uint32_t>> order;
  std::vector<uint8_t> body;
  uint32_t len;
  double last = 0, end = 0;

  if(!get_length(ctx, events.v, &len))
    return false;

  for(uint32_t i = 0; i < len; ++i) {
    Value event(ctx, JS_GetPropertyUint32(ctx, events.v, i));
    Value tick(ctx, JS_GetPropertyStr(ctx, event.v, "tick"));
    double t = -1;

    if(JS_IsException(tick.v))
      return false;

    if(JS_IsNumber(tick.v))
      JS_ToFloat64(ctx, &t, tick.v);

    if(!std::isfinite(t) || t < 0 || std::floor(t) != t) {
      const char* str = JS_ToCString(ctx, tick.v);

      JS_ThrowRangeError(ctx, "bad tick %s", str ? str : "?");
      JS_FreeCString(ctx, str);
      return false;
    }

    order.push_back(std::make_pair(t, i));
  }

  /* the index breaks ties, so equal ticks keep their order */
  std::sort(order.begin(), order.end());

  for(const auto& item : order) {
    Value event(ctx, JS_GetPropertyUint32(ctx, events.v, item.second));

    write_vlq(body, item.first - last);
    last = item.first;

    if(!write_event(ctx, body, event.v))
      return false;
  }

  Value end_val(ctx, JS_GetPropertyStr(ctx, track, "end"));

  if(JS_ToBool(ctx, end_val.v) && JS_ToFloat64(ctx, &end, end_val.v))
    return false;

  if(std::isinf(end) && end > 0) {
    JS_ThrowRangeError(ctx, "midifile.write: track end is not finite");
    return false;
  }

  write_vlq(body, end > last ? end - last : 0);
  body.insert(body.end(), {0xff, 0x2f, 0});

  out.insert(out.end(), {'M', 'T', 'r', 'k'});
  write_be(out, body.size(), 4);
  out.insert(out.end(), body.begin(), body.end());
  return true;
}

/* the header's division word: song.smpte when set, else song.ppq */
static bool
get_division(JSContext* ctx, JSValueConst song, int32_t* division) {
  Value smpte(ctx, JS_GetPropertyStr(ctx, song, "smpte"));

  if(!JS_ToBool(ctx, smpte.v)) {
    Value ppq(ctx, JS_GetPropertyStr(ctx, song, "ppq"));

    return !JS_ToInt32(ctx, division, ppq.v);
  }

  Value fps(ctx, JS_GetPropertyStr(ctx, smpte.v, "fps"));
  Value tpf(ctx, JS_GetPropertyStr(ctx, smpte.v, "tpf"));
  double rate = 0;
  int32_t ticks;

  if((JS_IsNumber(fps.v) && JS_ToFloat64(ctx, &rate, fps.v)) || JS_ToInt32(ctx, &ticks, tpf.v))
    return false;

  /* an unknown rate is written as 25 */
  int code = rate == 24 ? 24 : rate == 29.97 ? 29 : rate == 30 ? 30 : 25;

  *division = ((256 - code) << 8) | ticks;
  return true;
}

/* write: a Song to the bytes of a file, byte for byte as write() of
 * lib/smf.js does.
 *
 * ```js
 * const bytes = write({ format: 0, ppq: 480, tracks: [{ end: 0, events }] });
 * ```
 *
 *   object  song  a Song; only its ticks are checked
 *
 *   returns  Uint8Array, the file
 *   throws   RangeError for a tick that is not a non-negative integer
 */
static JSValue
js_midifile_write(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  if(argc < 1 || !JS_IsObject(argv[0]))
    return JS_ThrowTypeError(ctx, "midifile.write: song must be an object");

  Value format_val(ctx, JS_GetPropertyStr(ctx, argv[0], "format"));
  Value tracks(ctx, JS_GetPropertyStr(ctx, argv[0], "tracks"));
  int32_t format, division;
  uint32_t ntrk;

  if(!JS_IsArray(ctx, tracks.v))
    return JS_ThrowTypeError(ctx, "midifile.write: song.tracks must be an array");

  if(JS_ToInt32(ctx, &format, format_val.v) || !get_length(ctx, tracks.v, &ntrk) || !get_division(ctx, argv[0], &division))
    return JS_EXCEPTION;

  std::vector<uint8_t> out = {'M', 'T', 'h', 'd', 0, 0, 0, 6};

  write_be(out, format, 2);
  write_be(out, ntrk, 2);
  write_be(out, division, 2);

  for(uint32_t i = 0; i < ntrk; ++i) {
    Value track(ctx, JS_GetPropertyUint32(ctx, tracks.v, i));

    if(JS_IsException(track.v) || !write_track(ctx, out, track.v))
      return JS_EXCEPTION;
  }

  return js_typedarray_copy(ctx, out.data(), out.size(), TYPEDARRAY_UINT8);
}

/* run a JSCFunction and turn a C++ exception into a JS one */
template<JSCFunction* func>
static JSValue
guard(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  try {
    return func(ctx, this_val, argc, argv);
  } catch(const std::exception& e) {
    return JS_ThrowInternalError(ctx, "midifile: %s", e.what());
  }
}

/* probe: the size in bytes of a one-note file written by midifile itself. */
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
  JS_CFUNC_DEF("parse", 1, guard<js_midifile_parse>),
  JS_CFUNC_DEF("write", 1, guard<js_midifile_write>),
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