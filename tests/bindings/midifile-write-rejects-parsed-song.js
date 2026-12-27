// midifile-write-rejects-parsed-song: write takes every song that lib/smf.js writes
import { tests, parity, sameWrite, file, chunk, EOT } from './midifile-common.js';

tests({
  'write takes every song that lib/smf.js writes'() {
    sameWrite(parity(file([chunk([0, 0x90, 200, 64, ...EOT])])).song);
    sameWrite({ format: 7, ppq: 0, tracks: [{ end: 0, events: [] }] });
    sameWrite({ format: 0, smpte: { fps: 26, tpf: 40 }, tracks: [{ events: [{ tick: 0, bytes: [0xf4] }] }] });
    sameWrite({ format: 0, ppq: 96, tracks: [{ end: 9, events: [{ tick: 5, meta: 200, data: [1, 300] }, { tick: 0, bytes: [0xf0, 1, 0xf7] }] }] });
  }
});
