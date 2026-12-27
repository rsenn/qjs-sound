// midifile-write-fixture: writes the files midifile-reads-native-output reads back
import * as os from 'os';
import * as std from 'std';
import { write } from 'midifile';

const dir = scriptArgs[1];

/* one note: key and velocity tell the files apart */
const note = (tick, key, vel) => [{ tick, bytes: [0x90, key, vel] }, { tick: tick + 96, bytes: [0x80, key, 0] }];

const songs = {
  'format0.mid': { format: 0, ppq: 96, tracks: [{ end: 96, events: note(0, 60, 100) }] },
  'format1.mid': {
    format: 1,
    ppq: 96,
    tracks: [
      { end: 0, events: [{ tick: 0, meta: 0x51, data: Uint8Array.of(7, 161, 32) }] },
      { end: 144, events: [{ tick: 0, bytes: [0xf0, 0x7e, 0x7f, 0xf7] }, ...note(48, 64, 90)] }
    ]
  },
  'ppq480.mid': { format: 0, ppq: 480, tracks: [{ end: 576, events: note(480, 67, 80) }] }
};

os.mkdir(dir);

for(const [name, song] of Object.entries(songs)) {
  os.remove(`${dir}/${name}`);

  const bytes = write(song);
  const f = std.open(`${dir}/${name}`, 'wb');

  f.write(bytes.buffer, bytes.byteOffset, bytes.length);
  f.close();
}
