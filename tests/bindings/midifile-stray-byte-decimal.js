// midifile-stray-byte-decimal: the stray system byte is named in hex
import { assert, eq, tests, parity, same, file, chunk, EOT } from './midifile-common.js';

tests({
  'the stray system byte is named in hex'() {
    same(['track 0: stray system byte 0xfc at tick 0'], parity(file([chunk([0, 0xfc, ...EOT])])).warnings);
  }
});
