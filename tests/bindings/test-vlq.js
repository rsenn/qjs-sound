import * as m from 'midifile';
// Test VLQ reading directly
const u32 = n => [(n >>> 24) & 255, (n >>> 16) & 255, (n >> 8) & 255, n & 255];
const header = (format, ntrk, division) => [0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, format, 0, ntrk, division >> 8, division & 255];
const track = body => [0x4d, 0x54, 0x72, 0x6b, ...u32(body.length), ...body];
const file = (format, division, ...tracks) => Uint8Array.from([...header(format, tracks.length, division), ...tracks.flat()]);

// Test various VLQ values
const tests = [
  { name: "0", vlq: [0x00], expected: 0 },
  { name: "127", vlq: [0x7F], expected: 127 },
  { name: "128", vlq: [0x81, 0x00], expected: 128 },
  { name: "16383", vlq: [0xFF, 0x7F], expected: 16383 },
  { name: "16384", vlq: [0x81, 0x80, 0x00], expected: 16384 },
  { name: "5000000", vlq: [0x82, 0x93, 0xAB, 0x40], expected: 5000000 },
];

for(const t of tests) {
  const bytes = file(0, 96, track([
    ...t.vlq,
    0x90, 0x01, 0x01,        // Note on
    0x00, 0xFF, 0x2F, 0x00   // End of track
  ]));
  const result = m.parse(bytes);
  const actual = result.song.tracks[0].end;
  console.log(t.name + ": expected " + t.expected + ", got " + actual + (actual === t.expected ? " OK" : " FAIL"));
}
