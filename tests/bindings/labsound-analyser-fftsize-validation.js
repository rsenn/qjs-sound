// labsound-analyser-fftsize-validation: AnalyserNode.fftSize takes a power of
// two in [32, 32768] only, from the setter and from the constructor.

import * as ls from 'labsound';
import * as std from 'std';

let failed = 0;

function check(name, got, want) {
  const ok = got === want;
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}: ${got}`);
  if(!ok) failed++;
}

function thrown(fn) {
  try {
    fn();
    return 'nothing';
  } catch(e) {
    return e.name;
  }
}

const c = new ls.OfflineAudioContext(1, 128, 44100);
const a = new ls.AnalyserNode(c, { fftSize: 256 });

for(const bad of [0, -256, 16, 33, 1000, 65536, 2 ** 32 + 256, 256.5, NaN]) {
  check(`set ${bad}`, thrown(() => (a.fftSize = bad)), 'RangeError');
  check(`new ${bad}`, thrown(() => new ls.AnalyserNode(c, { fftSize: bad })), 'RangeError');
}

check('rejected sets keep the size', a.fftSize, 256);

for(const good of [32, 512, 2048]) {
  a.fftSize = good;
  check(`set ${good}`, a.fftSize, good);
}

check('set 32768', thrown(() => (a.fftSize = 32768)), 'nothing');

std.exit(failed ? 1 : 0);
