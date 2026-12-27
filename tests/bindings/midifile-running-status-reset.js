// midifile-running-status-reset: running status survives meta, sysex and stray system bytes
import { assert, eq, tests, parity, same, file, chunk, EOT } from './midifile-common.js';

tests({
  'running status survives meta, sysex and stray system bytes'() {
    const { song, warnings } = parity(file([chunk([0, 0x90, 60, 64, 0, 0xff, 1, 0, 0, 61, 64, 0, 0xf0, 1, 0xf7, 0, 62, 64, 0, 0xf4, 0, 63, 64, ...EOT])]));

    same([60, 61, 62, 63], song.tracks[0].events.filter(e => e.bytes && e.bytes[0] === 0x90).map(e => e.bytes[1]));
    eq(1, warnings.length);
  }
});
