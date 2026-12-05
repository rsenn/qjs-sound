import * as m from 'midifile';
import * as smf from '../../lib/smf.js';

// Test the FIXTURE from smf-test.js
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

// Compare channel events only (filter out sysex 0xF0-0xF7)
const native_result = m.parse(FIXTURE);
const ref_result = smf.parse(FIXTURE);

const native_channel = native_result.song.tracks[1].events.filter(e => e.bytes && e.bytes[0] < 0xF0);
const ref_channel = ref_result.song.tracks[1].events.filter(e => e.bytes && e.bytes[0] < 0xF0);

console.log("Native channel events:", JSON.stringify(native_channel));
console.log("Ref channel events:   ", JSON.stringify(ref_channel));
console.log("Match:", JSON.stringify(native_channel) === JSON.stringify(ref_channel));
