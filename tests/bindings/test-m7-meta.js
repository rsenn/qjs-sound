import * as m from 'midifile';
import * as smf from '../../lib/smf.js';

// Test 16384 byte meta event (3-byte vlq 81 80 00)
const u32 = n => [(n >>> 24) & 255, (n >>> 16) & 255, (n >> 8) & 255, n & 255];
const header = (format, ntrk, division) => [0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, format, 0, ntrk, division >> 8, division & 255];
const track = body => [0x4d, 0x54, 0x72, 0x6b, ...u32(body.length), ...body];
const file = (format, division, ...tracks) => Uint8Array.from([...header(format, tracks.length, division), ...tracks.flat()]);

// 16384 = 0x4000 = binary 100 0000 0000 0000
// 7-bit groups: 100 0000 (0x40) and 0000 0000 (0x00)
// With continuation: 0x81 0x80 0x00
const meta_data = new Uint8Array(16384).fill(65); // Fill with 'A'
const track_body = [
  0x00, 0xFF, 0x01,        // delta=0, meta type=1 (text)
  0x81, 0x80, 0x00,        // VLQ for 16384
  ...meta_data,             // 16384 bytes of data
  0x00, 0xFF, 0x2F, 0x00   // End of track
];

const bytes = file(0, 96, track(track_body));

const native_result = m.parse(bytes);
const ref_result = smf.parse(bytes);

const J = v => JSON.stringify(v, (k, x) => (x instanceof Uint8Array ? { u8: [...x] } : x));

console.log("Native track 0 end:", native_result.song.tracks[0].end);
console.log("Ref track 0 end:", ref_result.song.tracks[0].end);
console.log("Native events:", native_result.song.tracks[0].events.length);
console.log("Ref events:", ref_result.song.tracks[0].events.length);

const native_meta = native_result.song.tracks[0].events.find(e => e.meta !== undefined);
const ref_meta = ref_result.song.tracks[0].events.find(e => e.meta !== undefined);

console.log("Native meta data length:", native_meta ? native_meta.data.length : "none");
console.log("Ref meta data length:", ref_meta ? ref_meta.data.length : "none");
console.log("Match:", J(native_result.song) === J(ref_result.song));
