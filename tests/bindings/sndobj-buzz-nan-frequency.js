// sndobj-buzz-nan-frequency: a Buzz made with a non-number frequency
// (a table in place of it) must throw, not segfault in process().

import * as sndobj from 'sndobj';
import * as std from 'std';

let failed = 0;

function check(name, ok) {
  console.log((ok ? 'ok   ' : 'FAIL ') + name);
  if(!ok) failed++;
}

const ht = new sndobj.HarmTable(4096, 1, sndobj.HarmTable.SINE);
let err = null;

try {
  new sndobj.Buzz(ht, 440);
} catch(e) {
  err = e;
}

check('Buzz(table, 440) throws TypeError', err instanceof TypeError);
check('Buzz(440, 1, 5) still processes', new sndobj.Buzz(440, 1, 5).process() === true);

std.exit(failed ? 1 : 0);
