// midifile-write-delta-uint32: a delta above 32 bits is written in full
import { tests, parity, sameWrite, file, chunk, EOT } from './midifile-common.js';

tests({
  'a delta above 32 bits is written in full'() {
    sameWrite({ format: 0, ppq: 96, tracks: [{ end: 2 ** 40, events: [] }] });
    sameWrite({ format: 0, ppq: 96, tracks: [{ end: 0, events: [{ tick: 2 ** 40, bytes: [0x90, 60, 64] }] }] });
  }
});
