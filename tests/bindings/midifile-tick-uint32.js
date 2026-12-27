// midifile-tick-uint32: ticks do not wrap at 32 bits and a delta may have any length
import { assert, eq, tests, parity, same, file, chunk, EOT } from './midifile-common.js';

tests({
  'ticks do not wrap at 32 bits and a delta may have any length'() {
    const big = [0xff, 0xff, 0xff, 0xff, 0x7f];
    const { song } = parity(file([chunk([...big, 0x90, 60, 64, ...EOT])]));

    eq(34359738367, song.tracks[0].events[0].tick);
    eq(34359738367, song.tracks[0].end);

    const huge = [...Array(12).fill(0xff), 0x7f];

    same(['track 0: stray system byte 0xfc at tick 2.4758800785707605e+27'], parity(file([chunk([...huge, 0xfc, ...EOT])])).warnings);
  }
});
