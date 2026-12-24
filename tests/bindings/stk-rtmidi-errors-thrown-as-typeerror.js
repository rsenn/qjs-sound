// stk-rtmidi-errors-thrown-as-typeerror: RtMidiIn and RtMidiOut that cannot
// open the sequencer throw InternalError, not TypeError. Run with
// ALSA_CONFIG_PATH=/dev/null, which hides the sequencer.

import * as stk from 'stk';
import * as std from 'std';

let failed = 0;

for(const name of ['RtMidiIn', 'RtMidiOut']) {
  try {
    new stk[name]();
    console.log(`skip ${name}: a MIDI backend opened anyway`);
  } catch(e) {
    const ok = e.name === 'InternalError';
    console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}: ${e.name}: ${e.message}`);
    if(!ok) failed++;
  }
}

std.exit(failed ? 1 : 0);
