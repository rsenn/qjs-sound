// midifile-garbage-offset: garbage is reported with the offset of the next chunk
import { assert, eq, tests, parity, same, file, chunk, EOT } from './midifile-common.js';

tests({
  'garbage is reported with the offset of the next chunk'() {
    same(['garbage before byte 17'], parity(file([[1, 2, 3], chunk(EOT)], 1)).warnings);
  }
});
