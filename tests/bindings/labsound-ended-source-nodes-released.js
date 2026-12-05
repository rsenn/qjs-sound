// labsound-ended-source-nodes-released: an AudioBufferSourceNode that played
// to its end stays PLAYING in the engine (it only enqueues onended), so the
// context kept every one-shot source and its buffer for its whole life.
// Streams 600 one-shot sources; the anchored nodes must stay bounded, and a
// looping source that JS dropped must still be anchored (not released early).
// Needs a live AudioContext: no audio device skips the test.

import * as ls from 'labsound';
import process from 'process';

let c;
try {
  c = new ls.AudioContext();
} catch(e) {
  console.log(`SKIP: no audio device (${e.message})`);
  process.exit(0);
}

const sleep = ms => new Promise(r => setTimeout(r, ms));
const loopBuf = c.createBuffer(1, 4096, 48000);
{
  const s = new ls.AudioBufferSourceNode(c, { buffer: loopBuf, loop: true });
  s.connect(c.destination);
  s.start(c.currentTime);
}

for(let i = 0; i < 600; i += 5) {
  for(let k = 0; k < 5; k++) {
    const s = new ls.AudioBufferSourceNode(c, { buffer: c.createBuffer(1, 4096, 48000) });
    s.connect(c.destination);
    s.start(c.currentTime);
  }
  await sleep(20);
}

const nodes = c.__nodes, count = nodes.length, looping = nodes.some(n => n.loop === true);
let failed = 0;
const check = (name, ok, info = '') => {
  console.log(`${ok ? 'PASS' : 'FAIL'}: ${name} ${info}`);
  if(!ok) failed++;
};

check('anchored nodes stay bounded', count < 200, `(${count} of 601 created)`);
check('a dropped looping source is still anchored', looping);
process.exit(failed ? 1 : 0);
