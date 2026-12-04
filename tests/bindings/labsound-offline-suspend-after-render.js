// labsound-offline-suspend-after-render: suspend() and a second
// startRendering() on an offline context that has rendered must reject with
// InvalidStateError; suspend() used to return a promise that never settled.

import * as ls from 'labsound';
import * as os from 'os';
import * as std from 'std';

let failed = 0;

// settled(p): 'pending' when p has not settled after 200 ms, else the error name or 'resolved'
function settled(p) {
  return Promise.race([
    p.then(() => 'resolved', e => e.name),
    new Promise(res => os.setTimeout(() => res('pending'), 200))
  ]);
}

function check(name, got, want) {
  const ok = got === want;
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}: ${got}`);
  if(!ok) failed++;
}

const c = new ls.OfflineAudioContext(1, 44100, 44100);
await c.startRendering();

check('suspend after render', await settled(c.suspend(0.5)), 'InvalidStateError');
check('second startRendering', await settled(c.startRendering()), 'InvalidStateError');

// a suspended render that is resumed to the end is finished too
const d = new ls.OfflineAudioContext(1, 44100, 44100);
const done = d.startRendering();
d.suspend(0.25).then(() => d.resume());
await done;
check('suspend after resumed render', await settled(d.suspend(0.5)), 'InvalidStateError');

// a fresh context is unaffected
const e = new ls.OfflineAudioContext(1, 44100, 44100);
const rendered = e.startRendering();
check('fresh context renders', (await rendered).length, 44100);

std.exit(failed ? 1 : 0);
