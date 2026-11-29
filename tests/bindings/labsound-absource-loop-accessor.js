// labsound-absource-loop-accessor: the loop accessor of AudioBufferSourceNode
// read its own name, so a write was lost, every read or start() left a
// pending exception and the script ended with "expecting a boolean".
// Checks the value round-trips and a looping source plays past its buffer.

import * as ls from 'labsound';
import process from 'process';

let failed = 0;
const check = (name, ok, info = '') => {
  console.log(`${ok ? 'PASS' : 'FAIL'}: ${name} ${info}`);
  if(!ok) failed++;
};

const ctx = new ls.OfflineAudioContext(1, 4096, 44100);
const buffer = ctx.createBuffer(1, 256, 44100);
buffer.getChannelData(0).fill(1);

const s = new ls.AudioBufferSourceNode(ctx, { buffer });
check('default is false', s.loop === false);
s.loop = true;
check('write is kept', s.loop === true);
check('constructor option', new ls.AudioBufferSourceNode(ctx, { buffer, loop: true }).loop === true);

s.connect(ctx.destination);
s.start();

const r = await ctx.startRendering();
const tail = r.getChannelData(0).subarray(3000);

check('looping source plays past its buffer', Math.max(...tail) > 0.5, `peak=${Math.max(...tail)}`);
process.exit(failed ? 1 : 0);
