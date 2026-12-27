// midifile-smpte-unknown-rate: an unknown smpte frame rate is warned about
import { assert, eq, tests, parity, same, file, chunk, EOT } from './midifile-common.js';

tests({
  'an unknown smpte frame rate is warned about'() {
    const { song, warnings } = parity(file([chunk(EOT)], 1, 0xe6c8));

    same({ fps: 25, tpf: 200 }, song.smpte);
    same(['unknown SMPTE frame rate 26'], warnings);
  }
});
