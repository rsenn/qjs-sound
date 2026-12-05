import * as m from 'midifile';
// Test long delta round trip (4-byte vlq)
const u32 = n => [(n >>> 24) & 255, (n >>> 16) & 255, (n >> 8) & 255, n & 255];
const header = (format, ntrk, division) => [0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, format, 0, ntrk, division >> 8, division & 255];
const track = body => [0x4d, 0x54, 0x72, 0x6b, ...u32(body.length), ...body];
const file = (format, division, ...tracks) => Uint8Array.from([...header(format, tracks.length, division), ...tracks.flat()]);

// 5000000 tick delta = 0x4C 0x4B 0x40 0x00 in VLQ
const bytes = file(0, 96, track([
  0x4C, 0x4B, 0x40, 0x00,  // VLQ for 5000000
  0x90, 0x01, 0x01,        // Note on
  0x00, 0xFF, 0x2F, 0x00   // End of track
]));

const result = m.parse(bytes);
console.log("Track 0 end:", result.song.tracks[0].end);
console.log("Expected: 5000000");
