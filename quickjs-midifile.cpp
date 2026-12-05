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
#include <vector>
#include <cstdint>
#include "defines.h"
#include "MidiFile.h"
#include "js-typedarray.h"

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
  *out_ptr = static_cast<const uint8_t*>(view.ptr);
  *out_len = view.len;
  return true;
}

/* Helper: warn() appends a warning message to the warnings array, or throws in strict mode.
 * Returns true if an exception was thrown (strict mode), false otherwise. */
static bool
warn(JSContext* ctx, JSValueConst warnings, const char* msg, bool strict) {
  if(strict) {
    JS_ThrowInternalError(ctx, msg);
    return true;
  } else {
    JSValue str = JS_NewString(ctx, msg);
    int32_t len = 0;
    JSValue len_val = JS_GetPropertyStr(ctx, warnings, "length");
    JS_ToInt32(ctx, &len, len_val);
    JS_FreeValue(ctx, len_val);
    JS_SetPropertyUint32(ctx, warnings, len, str);
    return false;
  }
}

/* Helper: read_vlq reads a variable-length quantity from data stream.
 * Returns true on success and advances *p. Returns false if truncated. */
static bool
read_vlq(const uint8_t* data, size_t len, size_t* p, uint32_t* out_val) {
  uint32_t val = 0;
  for(int i = 0; i < 4; ++i) {
    if(*p >= len) return false;
    uint8_t b = data[(*p)++];
    val = (val << 7) | (b & 0x7f);
    if(!(b & 0x80)) {
      *out_val = val;
      return true;
    }
  }
  if(*p >= len) return false;
  uint8_t b = data[(*p)++];
  val = (val << 7) | (b & 0x7f);
  if(!(b & 0x80)) {
    *out_val = val;
    return true;
  }
  return false;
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
    JSValue strict_val = JS_GetPropertyStr(ctx, argv[1], "strict");
    if(JS_ToBool(ctx, strict_val)) {
      strict = true;
    }
    JS_FreeValue(ctx, strict_val);
  }

  const uint8_t* data;
  size_t len;
  if(!get_bytes(ctx, argv[0], &data, &len)) {
    return JS_EXCEPTION;
  }

  // Check for minimum MIDI file size (MThd header = 14 bytes)
  if(len < 14) {
    return JS_ThrowInternalError(ctx, "not a MIDI file");
  }

  // Check for MThd signature
  if(data[0] != 'M' || data[1] != 'T' || data[2] != 'h' || data[3] != 'd') {
    return JS_ThrowInternalError(ctx, "not a MIDI file");
  }

  // Read header fields
  uint32_t header_len = (uint32_t)data[4] << 24 | (uint32_t)data[5] << 16 | (uint32_t)data[6] << 8 | data[7];
  uint16_t format = (uint16_t)data[8] << 8 | data[9];
  uint16_t ntrk = (uint16_t)data[10] << 8 | data[11];
  uint16_t division_raw = (uint16_t)data[12] << 8 | data[13];

  bool is_smpte = (division_raw & 0x8000) != 0;

  // Build Song object
  JSValue song = JS_NewObject(ctx);
  JS_SetPropertyStr(ctx, song, "format", JS_NewUint32(ctx, format));

  if(!is_smpte) {
    JS_SetPropertyStr(ctx, song, "ppq", JS_NewInt32(ctx, division_raw));
  } else {
    int8_t fps_code = (int8_t)(division_raw >> 8);
    int8_t tpf = division_raw & 0xff;
    double fps;
    if(fps_code == -24) fps = 24;
    else if(fps_code == -25) fps = 25;
    else if(fps_code == -29) fps = 29.97;
    else if(fps_code == -30) fps = 30;
    else fps = 25;

    JSValue smpte = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, smpte, "fps", JS_NewFloat64(ctx, fps));
    JS_SetPropertyStr(ctx, smpte, "tpf", JS_NewInt32(ctx, tpf));
    JS_SetPropertyStr(ctx, song, "smpte", smpte);
  }

  JSValue tracks = JS_NewArray(ctx);
  JS_SetPropertyStr(ctx, song, "tracks", tracks);

  // Chunk walker + per-track loop
  uint32_t pos = 8 + header_len;
  uint16_t found_tracks = 0;
  JSValue warnings = JS_NewArray(ctx);

  while(pos + 8 <= len) {
    uint32_t chunk_len = (uint32_t)data[pos + 4] << 24 | (uint32_t)data[pos + 5] << 16 | (uint32_t)data[pos + 6] << 8 | data[pos + 7];

    if(data[pos] == 'M' && data[pos+1] == 'T' && data[pos+2] == 'r' && data[pos+3] == 'k') {
      if(pos + 8 + chunk_len > len) {
        if(warn(ctx, warnings, ("track " + std::to_string(found_tracks) + " is truncated").c_str(), strict)) return JS_EXCEPTION;
      }

      uint32_t track_start = pos + 8;
      uint32_t track_end = pos + 8 + chunk_len;
      size_t p = track_start;
      uint32_t running_tick = 0;
      uint32_t last_tick = 0;
      bool end_of_track = false;
      uint8_t running_status = 0;

      JSValue track_events = JS_NewArray(ctx);
      uint32_t event_count = 0;

      while(p < track_end && !end_of_track) {
        uint32_t delta;
        if(!read_vlq(data, track_end, &p, &delta)) {
          if(warn(ctx, warnings, ("track " + std::to_string(found_tracks) + ": event cut off at byte " + std::to_string(p)).c_str(), strict)) return JS_EXCEPTION;
          break;
        }
        running_tick += delta;
        last_tick = running_tick;

        if(p >= track_end) {
          if(warn(ctx, warnings, ("track " + std::to_string(found_tracks) + ": event cut off at byte " + std::to_string(p)).c_str(), strict)) return JS_EXCEPTION;
          break;
        }

        uint8_t b = data[p];

        if(b & 0x80) {
          if(b == 0xFF) {
            if(p + 1 >= track_end) break;
            uint8_t meta_type = data[p + 1];
            p += 2;
            uint32_t meta_len;
            if(!read_vlq(data, track_end, &p, &meta_len)) break;

            if(meta_type == 0x2F && meta_len == 0) {
              end_of_track = true;
              break;
            }

            if(p + meta_len > track_end) {
              if(warn(ctx, warnings, ("track " + std::to_string(found_tracks) + ": event cut off at byte " + std::to_string(p)).c_str(), strict)) return JS_EXCEPTION;
              p = track_end;
              break;
            }

            JSValue event = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, event, "tick", JS_NewUint32(ctx, running_tick));
            JS_SetPropertyStr(ctx, event, "meta", JS_NewInt32(ctx, meta_type));
            JSValue data_arr = js_typedarray_copy(ctx, &data[p], meta_len, TYPEDARRAY_UINT8);
            JS_SetPropertyStr(ctx, event, "data", data_arr);

            JS_DefinePropertyValueUint32(ctx, track_events, event_count++, event, JS_PROP_C_W_E);
            p += meta_len;
            running_status = 0;
          } else if(b == 0xF0 || b == 0xF7) {
            running_status = 0;
            p++;
            uint32_t sysex_len;
            if(!read_vlq(data, track_end, &p, &sysex_len)) break;

            if(p + sysex_len > track_end) {
              if(warn(ctx, warnings, ("track " + std::to_string(found_tracks) + ": event cut off at byte " + std::to_string(p)).c_str(), strict)) return JS_EXCEPTION;
              p = track_end;
              break;
            }

            JSValue event = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, event, "tick", JS_NewUint32(ctx, running_tick));
            JSValue bytes_arr = JS_NewArray(ctx);
            JS_SetPropertyUint32(ctx, bytes_arr, 0, JS_NewInt32(ctx, b));
            for(uint32_t i = 0; i < sysex_len; ++i) {
              JS_SetPropertyUint32(ctx, bytes_arr, i + 1, JS_NewInt32(ctx, data[p + i]));
            }
            JS_SetPropertyStr(ctx, event, "bytes", bytes_arr);

            JS_DefinePropertyValueUint32(ctx, track_events, event_count++, event, JS_PROP_C_W_E);
            p += sysex_len;
          } else if(b < 0xF0) {
            running_status = b;
            p++;
            int data_bytes = ((b & 0xF0) == 0xC0 || (b & 0xF0) == 0xD0) ? 1 : 2;
            if(p + data_bytes > track_end) break;

            JSValue event = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, event, "tick", JS_NewUint32(ctx, running_tick));
            JSValue bytes_arr = JS_NewArray(ctx);
            JS_SetPropertyUint32(ctx, bytes_arr, 0, JS_NewInt32(ctx, b));
            JS_SetPropertyUint32(ctx, bytes_arr, 1, JS_NewInt32(ctx, data[p]));
            if(data_bytes == 2) JS_SetPropertyUint32(ctx, bytes_arr, 2, JS_NewInt32(ctx, data[p + 1]));
            JS_SetPropertyStr(ctx, event, "bytes", bytes_arr);

            JS_DefinePropertyValueUint32(ctx, track_events, event_count++, event, JS_PROP_C_W_E);
            p += data_bytes;
          } else {
            if(warn(ctx, warnings, ("track " + std::to_string(found_tracks) + ": stray system byte 0x" + (b < 16 ? "0" : "") + std::to_string(b) + " at tick " + std::to_string(running_tick)).c_str(), strict)) return JS_EXCEPTION;
            p++;
            running_status = 0;
          }
        } else {
          if(running_status == 0) {
            if(warn(ctx, warnings, ("track " + std::to_string(found_tracks) + ": data byte without status at tick " + std::to_string(running_tick)).c_str(), strict)) return JS_EXCEPTION;
            p++;
            continue;
          }
          int data_bytes = ((running_status & 0xF0) == 0xC0 || (running_status & 0xF0) == 0xD0) ? 1 : 2;
          if(p + data_bytes > track_end) break;

          JSValue event = JS_NewObject(ctx);
          JS_SetPropertyStr(ctx, event, "tick", JS_NewUint32(ctx, running_tick));
          JSValue bytes_arr = JS_NewArray(ctx);
          JS_SetPropertyUint32(ctx, bytes_arr, 0, JS_NewInt32(ctx, running_status));
          JS_SetPropertyUint32(ctx, bytes_arr, 1, JS_NewInt32(ctx, data[p]));
          if(data_bytes == 2) JS_SetPropertyUint32(ctx, bytes_arr, 2, JS_NewInt32(ctx, data[p + 1]));
          JS_SetPropertyStr(ctx, event, "bytes", bytes_arr);

          JS_DefinePropertyValueUint32(ctx, track_events, event_count++, event, JS_PROP_C_W_E);
          p += data_bytes;
        }
      }

      JSValue track = JS_NewObject(ctx);
      JS_SetPropertyStr(ctx, track, "end", JS_NewUint32(ctx, last_tick));
      JS_SetPropertyStr(ctx, track, "events", track_events);
      JS_DefinePropertyValueUint32(ctx, tracks, found_tracks++, track, JS_PROP_C_W_E);
      pos += 8 + chunk_len;
    } else {
      bool printable = true;
      for(int i = 0; i < 4; ++i) if(data[pos+i] < 32 || data[pos+i] > 126) printable = false;

      if(printable && pos + 8 + chunk_len <= len) {
        pos += 8 + chunk_len;
      } else {
        if(warn(ctx, warnings, ("garbage before byte " + std::to_string(pos)).c_str(), strict)) return JS_EXCEPTION;
        bool found = false;
        for(uint32_t i = pos + 1; i + 4 <= len; ++i) {
          if(data[i] == 'M' && data[i+1] == 'T' && data[i+2] == 'r' && data[i+3] == 'k') {
            pos = i;
            found = true;
            break;
          }
        }
        if(!found) break;
      }
    }
  }

  if(found_tracks != ntrk) {
    if(warn(ctx, warnings, ("header says " + std::to_string(ntrk) + " tracks, file has " + std::to_string(found_tracks)).c_str(), strict)) return JS_EXCEPTION;
  }

  JSValue result = JS_NewObject(ctx);
  JS_SetPropertyStr(ctx, result, "song", song);
  JS_SetPropertyStr(ctx, result, "warnings", warnings);
  return result;
}

/* write: a Song to the bytes of a file - currently not fully implemented */
static JSValue
js_midifile_write(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  return JS_ThrowInternalError(ctx, "midifile.write: not implemented");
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