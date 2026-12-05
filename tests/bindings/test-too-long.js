import * as m from 'midifile';

const u32 = n => [(n >>> 24) & 255, (n >>> 16) & 255, (n >> 8) & 255, n & 255];
const header = (format, ntrk, division) => [0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, format, 0, ntrk, division >> 8, division & 255];
const track = body => [0x4d, 0x54, 0x72, 0x6b, ...u32(body.length), ...body];
const file = (format, division, ...tracks) => Uint8Array.from([...header(format, tracks.length, division), ...tracks.flat()]);

const t1 = track([0, 0x90, 60, 100, 0, 0xff, 0x2f, 0]);
const t2 = track([0, 0x90, 62, 100, 0, 0xff, 0x2f, 0]);

// t1 claims 6 more bytes than it has
t1.splice(4, 4, ...u32(t1.length - 8 + 6));

const too_long = Uint8Array.from([...header(1, 2, 96), ...t1, ...t2]);
console.log("too_long length:", too_long.length);
console.log("header:", too_long.slice(0, 14));
console.log("t1 start:", 14, "t1 claimed length:", (too_long[18]<<24)|(too_long[19]<<16)|(too_long[20]<<8)|too_long[21]);
console.log("t1 actual length:", t1.length);

const result = m.parse(too_long, { strict: false });
console.log("result tracks:", result.song.tracks.length);
console.log("warnings:", result.warnings);
