// midifile-cut-off-silent: every cut off event is warned about, with the byte where it stopped
import { assert, eq, tests, parity, same, parse, file, chunk, EOT } from './midifile-common.js';

tests({
  'every cut off event is warned about, with the byte where it stopped'() {
    const cut = events => parity(file([chunk(events)])).warnings;

    same(['track 0: event cut off at byte 24'], cut([0, 0x90]));
    same(['track 0: event cut off at byte 25'], cut([0, 0xff, 1]));
    same(['track 0: event cut off at byte 24'], cut([0, 0xf0]));
    same(['track 0: event cut off at byte 24'], cut([0, 0x90, 60]));
  },
  'strict mode throws the warning'() {
    let msg = '';

    try {
      parse(file([chunk([0, 0x90])]), { strict: true });
    } catch(e) {
      msg = e.message;
    }

    eq('track 0: event cut off at byte 24', msg);
  }
});
