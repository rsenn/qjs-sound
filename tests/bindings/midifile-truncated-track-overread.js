// midifile-truncated-track-overread: a truncated track is not read past the end of the given view
import { assert, eq, tests, parity, same, file, chunk, EOT } from './midifile-common.js';

tests({
  'a truncated track is not read past the end of the given view'() {
    const whole = file([chunk([0, 0x90, 60, 64, 0, 0x80, 60, 0, ...EOT])]);
    const { song, warnings } = parity(whole.subarray(0, 26));

    eq(1, song.tracks[0].events.length);
    same(['track 0 is truncated'], warnings);
  }
});
