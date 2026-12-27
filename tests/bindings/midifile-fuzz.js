// midifile-fuzz: cut and altered files never crash parse, and what it returns writes and reads back
import * as std from 'std';
import * as midifile from 'midifile';
import * as tinytest from '../tinytest.js';
import { file, chunk, EOT } from './midifile-common.js';

const { assert, eq, tests } = tinytest;

const bases = [
  file([chunk([0, 0x90, 60, 64, 96, 0x80, 60, 0, ...EOT])]),
  file([chunk([0, 0xff, 0x51, 3, 7, 161, 32, ...EOT]), chunk([0, 0xf0, 2, 1, 0xf7, 0, 0xc0, 5, 0x81, 0, 0x90, 60, 64, 10, 61, 64, ...EOT])]),
  file([chunk([0, 0xff, 1, 2, 65, 66, 0, 0xe0, 0, 64, ...EOT])], 1, 0xe728)
];

const json = v => JSON.stringify(v, (k, x) => (x instanceof Uint8Array ? [...x] : x));

function check(bytes) {
  let song;

  try {
    ({ song } = midifile.parse(bytes));
  } catch(e) {
    eq('not a MIDI file', e.message);
    return;
  }

  assert(json(midifile.parse(midifile.write(song)).song) === json(song), `round trip of ${[...bytes]}`);

  try {
    midifile.parse(bytes, { strict: true });
  } catch(e) {}
}

tests({
  'every prefix of the base files'() {
    for(const base of bases) for(let n = 0; n <= base.length; n++) check(base.slice(0, n));
  },

  '2000 single byte changes of each base file'() {
    let seed = 1;
    const random = n => (seed = (seed * 48271) % 2147483647) % n;

    for(const base of bases)
      for(let i = 0; i < 2000; i++) {
        const bytes = base.slice();

        bytes[random(bytes.length)] = random(256);
        check(bytes);
      }
  },

  /* the loop count is $MIDIFILE_LOOPS; `qjsm -d` shows what stays */
  'repeated parse, write and failing calls'() {
    const throws = f => {
      try {
        f();
      } catch(e) {
        return;
      }

      assert(false, 'no error');
    };

    for(let i = 0, n = Number(std.getenv('MIDIFILE_LOOPS') ?? 1000); i < n; i++) {
      midifile.write(midifile.parse(bases[1]).song);
      throws(() => midifile.parse(bases[0].slice(0, -2), { strict: true }));
      throws(() => midifile.write({ format: 0, ppq: 96, tracks: [{ end: 0, events: [{ tick: -1, bytes: [0x90, 1, 1] }] }] }));
      throws(() =>
        midifile.parse(bases[0], {
          get strict() {
            throw new Error();
          }
        })
      );
    }
  }
});
