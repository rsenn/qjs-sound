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
#include <algorithm>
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
  if(out_ptr) *out_ptr = static_cast<const uint8_t*>(view.ptr);
  if(out_len) *out_len = view.len;
  return true;
}

/* is_bytes: checks if a value is an ArrayBuffer, TypedArray, or DataView without extracting data. */
static bool
is_bytes(JSContext* ctx, JSValueConst val) {
  BufferView view;
  return js_typedarray_get(ctx, val, &view) == 0;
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
      pos = track_start + chunk_len;

      /* a chunk length longer than the track: the next track starts right after its end-of-track event */
      if(p < track_end && p + 4 <= len && data[p] == 'M' && data[p+1] == 'T' && data[p+2] == 'r' && data[p+3] == 'k') {
        if(warn(ctx, warnings, ("track " + std::to_string(found_tracks - 1) + ": chunk length " + std::to_string(chunk_len) + " is longer than the track").c_str(), strict)) return JS_EXCEPTION;
        pos = p;
      }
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

/* Helper: write_vlq appends a variable-length quantity to the output vector. */
static void
write_vlq(std::vector<uint8_t>& out, uint32_t val) {
  std::vector<uint8_t> bytes;
  bytes.push_back(val & 0x7f);
  while((val >>= 7) != 0) {
    bytes.push_back((val & 0x7f) | 0x80);
  }
  for(auto it = bytes.rbegin(); it != bytes.rend(); ++it) {
    out.push_back(*it);
  }
}

/* Helper: write_u32 appends a 32-bit big-endian value. */
static void
write_u32(std::vector<uint8_t>& out, uint32_t val) {
  out.push_back((val >> 24) & 0xff);
  out.push_back((val >> 16) & 0xff);
  out.push_back((val >> 8) & 0xff);
  out.push_back(val & 0xff);
}

/* Helper: write_u16 appends a 16-bit big-endian value. */
static void
write_u16(std::vector<uint8_t>& out, uint16_t val) {
  out.push_back((val >> 8) & 0xff);
  out.push_back(val & 0xff);
}

/* write: a Song to the bytes of a file.
 * M9: header and chunk frame - writes MThd and one MTrk per track with
 * only end-of-track event.
 */
static JSValue
js_midifile_write(JSContext* ctx, JSValueConst this_val, int argc, JSValueConst argv[]) {
  if(argc < 1) {
    return JS_ThrowTypeError(ctx, "midifile.write: missing song argument");
  }

  JSValueConst song = argv[0];

  if(!JS_IsObject(song)) {
    return JS_ThrowTypeError(ctx, "midifile.write: song must be an object");
  }

  // Read format
  JSValue format_val = JS_GetPropertyStr(ctx, song, "format");
  if(JS_IsUndefined(format_val)) {
    JS_FreeValue(ctx, format_val);
    return JS_ThrowTypeError(ctx, "midifile.write: song.format is required");
  }
  int32_t format;
  if(JS_ToInt32(ctx, &format, format_val)) {
    JS_FreeValue(ctx, format_val);
    return JS_EXCEPTION;
  }
  JS_FreeValue(ctx, format_val);
  if(format < 0 || format > 2) {
    return JS_ThrowTypeError(ctx, "midifile.write: song.format must be 0, 1 or 2");
  }

  // Read tracks array
  JSValue tracks_val = JS_GetPropertyStr(ctx, song, "tracks");
  if(!JS_IsArray(ctx, tracks_val)) {
    JS_FreeValue(ctx, tracks_val);
    return JS_ThrowTypeError(ctx, "midifile.write: song.tracks must be an array");
  }

  uint32_t ntrk = 0;
  JSValue len_val = JS_GetPropertyStr(ctx, tracks_val, "length");
  JS_ToUint32(ctx, &ntrk, len_val);
  JS_FreeValue(ctx, len_val);

  // Determine division: ppq or smpte
  bool has_smpte = false;
  uint16_t division = 0;
  JSValue ppq_val = JS_GetPropertyStr(ctx, song, "ppq");
  JSValue smpte_val = JS_GetPropertyStr(ctx, song, "smpte");

  if(!JS_IsUndefined(ppq_val)) {
    int32_t ppq;
    if(JS_ToInt32(ctx, &ppq, ppq_val)) {
      JS_FreeValue(ctx, ppq_val);
      JS_FreeValue(ctx, smpte_val);
      JS_FreeValue(ctx, tracks_val);
      return JS_EXCEPTION;
    }
    if(ppq <= 0) {
      JS_FreeValue(ctx, ppq_val);
      JS_FreeValue(ctx, smpte_val);
      JS_FreeValue(ctx, tracks_val);
      return JS_ThrowRangeError(ctx, "midifile.write: song.ppq must be positive");
    }
    division = static_cast<uint16_t>(ppq);
  } else if(!JS_IsUndefined(smpte_val)) {
    if(!JS_IsObject(smpte_val)) {
      JS_FreeValue(ctx, ppq_val);
      JS_FreeValue(ctx, smpte_val);
      JS_FreeValue(ctx, tracks_val);
      return JS_ThrowTypeError(ctx, "midifile.write: song.smpte must be an object");
    }
    JSValue fps_val = JS_GetPropertyStr(ctx, smpte_val, "fps");
    JSValue tpf_val = JS_GetPropertyStr(ctx, smpte_val, "tpf");
    double fps;
    int32_t tpf;
    if(JS_ToFloat64(ctx, &fps, fps_val) || JS_ToInt32(ctx, &tpf, tpf_val)) {
      JS_FreeValue(ctx, fps_val);
      JS_FreeValue(ctx, tpf_val);
      JS_FreeValue(ctx, ppq_val);
      JS_FreeValue(ctx, smpte_val);
      JS_FreeValue(ctx, tracks_val);
      return JS_EXCEPTION;
    }
    JS_FreeValue(ctx, fps_val);
    JS_FreeValue(ctx, tpf_val);

    int8_t code;
    if(fps == 24) code = -24;
    else if(fps == 25) code = -25;
    else if(fps == 29.97) code = -29;
    else if(fps == 30) code = -30;
    else {
      JS_FreeValue(ctx, ppq_val);
      JS_FreeValue(ctx, smpte_val);
      JS_FreeValue(ctx, tracks_val);
      return JS_ThrowRangeError(ctx, "midifile.write: unknown SMPTE frame rate");
    }

    if(tpf < 1 || tpf > 255) {
      JS_FreeValue(ctx, ppq_val);
      JS_FreeValue(ctx, smpte_val);
      JS_FreeValue(ctx, tracks_val);
      return JS_ThrowRangeError(ctx, "midifile.write: song.smpte.tpf out of range");
    }

    division = (static_cast<uint16_t>(code & 0xff) << 8) | static_cast<uint16_t>(tpf & 0xff);
    has_smpte = true;
  } else {
    JS_FreeValue(ctx, ppq_val);
    JS_FreeValue(ctx, smpte_val);
    JS_FreeValue(ctx, tracks_val);
    return JS_ThrowTypeError(ctx, "midifile.write: song must have ppq or smpte");
  }

  JS_FreeValue(ctx, ppq_val);
  JS_FreeValue(ctx, smpte_val);

  // Build the output
  std::vector<uint8_t> out;

  // MThd header
  out.insert(out.end(), {'M', 'T', 'h', 'd'});
  write_u32(out, 6);                    // header length = 6
  write_u16(out, static_cast<uint16_t>(format));
  write_u16(out, ntrk);
  write_u16(out, division);

  // One MTrk per track
  for(uint32_t i = 0; i < ntrk; ++i) {
    JSValue track = JS_GetPropertyUint32(ctx, tracks_val, i);
    if(JS_IsException(track)) {
      JS_FreeValue(ctx, tracks_val);
      return JS_EXCEPTION;
    }

    // Start MTrk chunk - we'll write the length later
    size_t track_start = out.size();
    out.insert(out.end(), {'M', 'T', 'r', 'k'});
    size_t length_pos = out.size();  // position where we'll write the length
    write_u32(out, 0);  // placeholder for length

    // Read track object
    JSValue events_val = JS_GetPropertyStr(ctx, track, "events");
    JSValue end_val = JS_GetPropertyStr(ctx, track, "end");
    uint32_t track_end = 0;
    if(!JS_IsUndefined(end_val)) {
      JS_ToUint32(ctx, &track_end, end_val);
    }
    JS_FreeValue(ctx, end_val);

    // Collect events into a vector for stable sorting
    struct Event {
      uint32_t tick;
      std::vector<uint8_t> bytes;  // for channel and sysex
      int meta_type = -1;
      std::vector<uint8_t> meta_data;
      bool is_meta = false;
      bool is_sysex = false;
      size_t original_index;
    };
    std::vector<Event> events;

    if(JS_IsArray(ctx, events_val)) {
      uint32_t events_len = 0;
      JSValue events_len_val = JS_GetPropertyStr(ctx, events_val, "length");
      JS_ToUint32(ctx, &events_len, events_len_val);
      JS_FreeValue(ctx, events_len_val);

      for(uint32_t j = 0; j < events_len; ++j) {
        JSValue event = JS_GetPropertyUint32(ctx, events_val, j);
        if(JS_IsException(event)) {
          JS_FreeValue(ctx, events_val);
          JS_FreeValue(ctx, track);
          JS_FreeValue(ctx, tracks_val);
          return JS_EXCEPTION;
        }

        Event ev;
        ev.original_index = j;

        // Read tick
        JSValue tick_val = JS_GetPropertyStr(ctx, event, "tick");
        if(JS_IsUndefined(tick_val)) {
          JS_FreeValue(ctx, tick_val);
          JS_FreeValue(ctx, event);
          JS_FreeValue(ctx, events_val);
          JS_FreeValue(ctx, track);
          JS_FreeValue(ctx, tracks_val);
          return JS_ThrowRangeError(ctx, "midifile.write: event missing tick");
        }
        int64_t tick;
        if(JS_ToInt64(ctx, &tick, tick_val)) {
          JS_FreeValue(ctx, tick_val);
          JS_FreeValue(ctx, event);
          JS_FreeValue(ctx, events_val);
          JS_FreeValue(ctx, track);
          JS_FreeValue(ctx, tracks_val);
          return JS_EXCEPTION;
        }
        JS_FreeValue(ctx, tick_val);
        if(tick < 0 || tick > 0x0fffffff) {
          JS_FreeValue(ctx, event);
          JS_FreeValue(ctx, events_val);
          JS_FreeValue(ctx, track);
          JS_FreeValue(ctx, tracks_val);
          char buf[64];
          snprintf(buf, sizeof(buf), "midifile.write: bad tick %lld", (long long)tick);
          return JS_ThrowRangeError(ctx, buf);
        }
        ev.tick = static_cast<uint32_t>(tick);

        // Check if meta event
        JSValue meta_val = JS_GetPropertyStr(ctx, event, "meta");
        if(!JS_IsUndefined(meta_val)) {
          int32_t meta_type;
          if(JS_ToInt32(ctx, &meta_type, meta_val)) {
            JS_FreeValue(ctx, meta_val);
            JS_FreeValue(ctx, event);
            JS_FreeValue(ctx, events_val);
            JS_FreeValue(ctx, track);
            JS_FreeValue(ctx, tracks_val);
            return JS_EXCEPTION;
          }
          if(meta_type < 0 || meta_type > 127) {
            JS_FreeValue(ctx, meta_val);
            JS_FreeValue(ctx, event);
            JS_FreeValue(ctx, events_val);
            JS_FreeValue(ctx, track);
            JS_FreeValue(ctx, tracks_val);
            return JS_ThrowRangeError(ctx, "midifile.write: meta type out of range");
          }
          ev.meta_type = meta_type;
          ev.is_meta = true;

          // Read meta data
          JSValue data_val = JS_GetPropertyStr(ctx, event, "data");
          if(!is_bytes(ctx, data_val)) {
            JS_FreeValue(ctx, data_val);
            JS_FreeValue(ctx, meta_val);
            JS_FreeValue(ctx, event);
            JS_FreeValue(ctx, events_val);
            JS_FreeValue(ctx, track);
            JS_FreeValue(ctx, tracks_val);
            return JS_ThrowTypeError(ctx, "midifile.write: meta data must be ArrayBuffer or TypedArray");
          }
          // Get the actual bytes
          BufferView view;
          if(js_typedarray_get(ctx, data_val, &view) != 0) {
            JS_FreeValue(ctx, data_val);
            JS_FreeValue(ctx, meta_val);
            JS_FreeValue(ctx, event);
            JS_FreeValue(ctx, events_val);
            JS_FreeValue(ctx, track);
            JS_FreeValue(ctx, tracks_val);
            return JS_EXCEPTION;
          }
          ev.meta_data.assign(static_cast<const uint8_t*>(view.ptr), static_cast<const uint8_t*>(view.ptr) + view.len);
          JS_FreeValue(ctx, data_val);
        }
        JS_FreeValue(ctx, meta_val);

        // Check if sysex or channel event (bytes)
        if(!ev.is_meta) {
          JSValue bytes_val = JS_GetPropertyStr(ctx, event, "bytes");
          if(!JS_IsArray(ctx, bytes_val)) {
            JS_FreeValue(ctx, bytes_val);
            JS_FreeValue(ctx, event);
            JS_FreeValue(ctx, events_val);
            JS_FreeValue(ctx, track);
            JS_FreeValue(ctx, tracks_val);
            return JS_ThrowTypeError(ctx, "midifile.write: event must have bytes array");
          }
          uint32_t bytes_len = 0;
          JSValue bytes_len_val = JS_GetPropertyStr(ctx, bytes_val, "length");
          JS_ToUint32(ctx, &bytes_len, bytes_len_val);
          JS_FreeValue(ctx, bytes_len_val);

          if(bytes_len < 1) {
            JS_FreeValue(ctx, bytes_val);
            JS_FreeValue(ctx, event);
            JS_FreeValue(ctx, events_val);
            JS_FreeValue(ctx, track);
            JS_FreeValue(ctx, tracks_val);
            return JS_ThrowRangeError(ctx, "midifile.write: bytes array too short");
          }

          ev.bytes.reserve(bytes_len);
          for(uint32_t k = 0; k < bytes_len; ++k) {
            JSValue byte_val = JS_GetPropertyUint32(ctx, bytes_val, k);
            int32_t byte;
            if(JS_ToInt32(ctx, &byte, byte_val) || byte < 0 || byte > 255) {
              JS_FreeValue(ctx, byte_val);
              JS_FreeValue(ctx, bytes_val);
              JS_FreeValue(ctx, event);
              JS_FreeValue(ctx, events_val);
              JS_FreeValue(ctx, track);
              JS_FreeValue(ctx, tracks_val);
              return JS_ThrowRangeError(ctx, "midifile.write: byte out of range 0..255");
            }
            JS_FreeValue(ctx, byte_val);
            ev.bytes.push_back(static_cast<uint8_t>(byte));
          }
          JS_FreeValue(ctx, bytes_val);

          // Validate status byte
          uint8_t status = ev.bytes[0];
          // Allow channel messages (0x80-0xef) and sysex (0xf0, 0xf7)
          if((status < 0x80 || status > 0xef) && status != 0xf0 && status != 0xf7) {
            JS_FreeValue(ctx, event);
            JS_FreeValue(ctx, events_val);
            JS_FreeValue(ctx, track);
            JS_FreeValue(ctx, tracks_val);
            return JS_ThrowRangeError(ctx, "midifile.write: invalid channel status");
          }

          // Check if sysex (0xf0 or 0xf7)
          if(status == 0xf0 || status == 0xf7) {
            ev.is_sysex = true;
          }

          // Validate data bytes (0..127 for channel messages, 0..255 for sysex)
          for(size_t k = 1; k < ev.bytes.size(); ++k) {
            if(ev.is_sysex) {
              // Sysex data bytes can be 0..255
              if(ev.bytes[k] > 255) {
                JS_FreeValue(ctx, event);
                JS_FreeValue(ctx, events_val);
                JS_FreeValue(ctx, track);
                JS_FreeValue(ctx, tracks_val);
                return JS_ThrowRangeError(ctx, "midifile.write: data byte > 255");
              }
            } else {
              // Channel message data bytes must be 0..127
              if(ev.bytes[k] > 127) {
                JS_FreeValue(ctx, event);
                JS_FreeValue(ctx, events_val);
                JS_FreeValue(ctx, track);
                JS_FreeValue(ctx, tracks_val);
                return JS_ThrowRangeError(ctx, "midifile.write: data byte > 127");
              }
            }
          }

          // Validate byte count matches status
          int expected_bytes = 0;
          if(status == 0xc0 || status == 0xc1 || status == 0xc2 || status == 0xc3 ||
             status == 0xc4 || status == 0xc5 || status == 0xc6 || status == 0xc7 ||
             status == 0xc8 || status == 0xc9 || status == 0xca || status == 0xcb ||
             status == 0xcc || status == 0xcd || status == 0xce || status == 0xcf ||
             status == 0xd0 || status == 0xd1 || status == 0xd2 || status == 0xd3 ||
             status == 0xd4 || status == 0xd5 || status == 0xd6 || status == 0xd7 ||
             status == 0xd8 || status == 0xd9 || status == 0xda || status == 0xdb ||
             status == 0xdc || status == 0xdd || status == 0xde || status == 0xdf) {
            expected_bytes = 1;
          } else if((status & 0xf0) == 0xf0) {
            // sysex - variable length, handled separately
            expected_bytes = -1;
          } else {
            expected_bytes = 2;
          }

          if(expected_bytes >= 0 && static_cast<int>(ev.bytes.size()) != expected_bytes + 1) {
            JS_FreeValue(ctx, event);
            JS_FreeValue(ctx, events_val);
            JS_FreeValue(ctx, track);
            JS_FreeValue(ctx, tracks_val);
            return JS_ThrowRangeError(ctx, "midifile.write: byte count does not match status");
          }
        }

        events.push_back(std::move(ev));
        JS_FreeValue(ctx, event);
      }
    }
    JS_FreeValue(ctx, events_val);

    // Stable sort by tick (using original_index for stability)
    std::stable_sort(events.begin(), events.end(),
      [](const Event& a, const Event& b) {
        if(a.tick != b.tick) return a.tick < b.tick;
        return a.original_index < b.original_index;
      });

    // Write events
    uint32_t last_tick = 0;
    for(const auto& ev : events) {
      // Write delta-time
      write_vlq(out, ev.tick - last_tick);
      last_tick = ev.tick;

      if(ev.is_meta) {
        // Meta event: 0xff type vlq(len) data
        out.push_back(0xff);
        out.push_back(static_cast<uint8_t>(ev.meta_type));
        write_vlq(out, static_cast<uint32_t>(ev.meta_data.size()));
        out.insert(out.end(), ev.meta_data.begin(), ev.meta_data.end());
      } else if(ev.is_sysex) {
        // Sysex: status vlq(len-1) data[1..]
        out.push_back(ev.bytes[0]);
        write_vlq(out, static_cast<uint32_t>(ev.bytes.size() - 1));
        out.insert(out.end(), ev.bytes.begin() + 1, ev.bytes.end());
      } else {
        // Channel event: status + data bytes
        out.insert(out.end(), ev.bytes.begin(), ev.bytes.end());
      }
    }

    // End-of-track event: delta = max(0, end - last_tick), then 0xff 0x2f 0x00
    uint32_t final_delta = (track_end > last_tick) ? (track_end - last_tick) : 0;
    write_vlq(out, final_delta);
    out.push_back(0xff);
    out.push_back(0x2f);
    out.push_back(0x00);

    // Write the track length (bytes after MTrk tag and length field)
    uint32_t track_len = static_cast<uint32_t>(out.size() - track_start - 8);
    out[length_pos] = (track_len >> 24) & 0xff;
    out[length_pos + 1] = (track_len >> 16) & 0xff;
    out[length_pos + 2] = (track_len >> 8) & 0xff;
    out[length_pos + 3] = track_len & 0xff;

    JS_FreeValue(ctx, track);
  }

  JS_FreeValue(ctx, tracks_val);

  // Return as Uint8Array
  return js_typedarray_copy(ctx, out.data(), out.size(), TYPEDARRAY_UINT8);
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