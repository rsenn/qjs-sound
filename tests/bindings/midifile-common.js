// shared by the midifile parser tests: build a file, check native parse
import * as midifile from 'midifile';
import * as smf from '../../lib/smf.js';
import * as tinytest from '../tinytest.js';

export const { assert, eq, tests } = tinytest;
export const parse = midifile.parse;

/* native write of song, checked to give the bytes lib/smf.js gives */
export function sameWrite(song) {
  const a = [...midifile.write(song)];
  const b = [...smf.write(song)];

  assert(a.join() === b.join(), `native ${a} js ${b}`);
}

const u32 = n => [n >>> 24, (n >>> 16) & 255, (n >>> 8) & 255, n & 255];

export const chunk = (events, length = events.length) => [0x4d, 0x54, 0x72, 0x6b, ...u32(length), ...events];
export const file = (chunks, ntrk = chunks.length, division = 96) =>
  Uint8Array.from([0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 1, 0, ntrk, division >> 8, division & 255, ...chunks.flat()]);

export const EOT = [0, 0xff, 0x2f, 0];

const json = v => JSON.stringify(v, (k, x) => (x instanceof Uint8Array ? [...x] : x));

/* native parse of bytes, checked to equal what lib/smf.js returns */
export function parity(bytes) {
  const a = parse(bytes);
  const b = smf.parse(bytes);

  assert(json(a) === json(b), `native ${json(a)} js ${json(b)}`);
  return a;
}

export const same = (expected, actual) => assert(json(expected) === json(actual), `expected ${json(expected)} got ${json(actual)}`);
