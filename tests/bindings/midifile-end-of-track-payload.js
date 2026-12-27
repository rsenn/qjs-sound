// midifile-end-of-track-payload: an end-of-track with a payload ends the track
import { assert, eq, tests, parity, same, file, chunk, EOT } from './midifile-common.js';

tests({
  'an end-of-track with a payload ends the track'() {
    const { song, warnings } = parity(file([chunk([0, 0xff, 0x2f, 2, 1, 2, 0, 0x90, 60, 64])]));

    same([], song.tracks[0].events);
    same([], warnings);
  }
});
