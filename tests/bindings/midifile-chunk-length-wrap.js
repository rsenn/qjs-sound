// midifile-chunk-length-wrap: a chunk length near 2^32 does not wrap the offsets
import { assert, eq, tests, parity, same, file, chunk, EOT } from './midifile-common.js';

tests({
  'a chunk length near 2^32 does not wrap the offsets'() {
    same(['track 0 is truncated'], parity(file([chunk(EOT, 0xfffffff8)])).warnings);
    same([], parity(file([chunk(EOT), [0x58, 0x58, 0x58, 0x58, 0xff, 0xff, 0xff, 0xf8]], 1)).song.tracks[0].events);
  }
});
