import * as m from 'midifile';

// Test strict mode for damaged input
const u32 = n => [(n >>> 24) & 255, (n >>> 16) & 255, (n >> 8) & 255, n & 255];
const header = (format, ntrk, division) => [0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, format, 0, ntrk, division >> 8, division & 255];
const track = body => [0x4d, 0x54, 0x72, 0x6b, ...u32(body.length), ...body];
const file = (format, division, ...tracks) => Uint8Array.from([...header(format, tracks.length, division), ...tracks.flat()]);

const FIXTURE = file(
  1,
  96,
  track([0, 0xff, 0x03, 5, ...[...'tempo'].map(c => c.charCodeAt(0)), 0, 0xff, 0x51, 3, 0x07, 0xa1, 0x20, 96, 0xff, 0x51, 3, 0x03, 0xd0, 0x90, 0, 0xff, 0x2f, 0]),
  track([
    0, 0xff, 0x03, 3, 0x41, 0x63, 0x69, //
    0, 0xc2, 5, //
    0, 0x92, 60, 100, 48, 62, 90, 0, 60, 0, // running status; vel 0 ends 60
    10, 0xf0, 3, 0x7e, 0x7f, 0xf7, //
    38, 0x82, 62, 0, //
    0, 0xb2, 7, 99, //
    0, 0xe2, 0x00, 0x40, //
    0, 0xff, 0x2f, 0
  ])
);

// Test 1: damaged input strict throws
const cut = FIXTURE.slice(0, FIXTURE.length - 6);
let threw = false;
try {
  m.parse(cut, { strict: true });
} catch(e) {
  threw = true;
  console.log("damaged strict threw:", e.message);
}
console.log("Test 1 - damaged strict throws:", threw ? "PASS" : "FAIL");

// Test 2: chunk too long strict throws
const t1 = track([0, 0x90, 60, 100, 0, 0xff, 0x2f, 0]);
const t2 = track([0, 0x90, 62, 100, 0, 0xff, 0x2f, 0]);
t1.splice(4, 4, ...u32(t1.length - 8 + 6));
const too_long = Uint8Array.from([...header(1, 2, 96), ...t1, ...t2]);
let threw2 = false;
try {
  m.parse(too_long, { strict: true });
} catch(e) {
  threw2 = true;
  console.log("too_long strict threw:", e.message);
}
console.log("Test 2 - too_long strict throws:", threw2 ? "PASS" : "FAIL");

// Test 3: stray byte strict throws
const stray = Uint8Array.from([...header(1, 2, 96), ...t1, 0x2f, ...t2]);
let threw3 = false;
try {
  m.parse(stray, { strict: true });
} catch(e) {
  threw3 = true;
  console.log("stray strict threw:", e.message);
}
console.log("Test 3 - stray strict throws:", threw3 ? "PASS" : "FAIL");
