// labsound-decodeaudiodata-undecodable: decodeAudioData of bytes that are
// no audio format must fail with an error, not abort the process.

import * as ls from 'labsound';
import * as std from 'std';

let failed = 0;
let err = null;

try {
  await new ls.OfflineAudioContext(1, 128, 44100).decodeAudioData(new Uint8Array(16).buffer);
} catch(e) {
  err = e;
}

if(!err) {
  console.log('FAIL decodeAudioData of garbage did not throw');
  failed++;
} else console.log('ok   decodeAudioData of garbage throws: ' + err.message);

std.exit(failed ? 1 : 0);
