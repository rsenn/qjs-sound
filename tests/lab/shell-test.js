/*
 * shell-test.js - the lab shell's directives: build a graph, sweep a
 * parameter, write and read a sound file, breed (offline, no device).
 *
 *   QUICKJS_MODULE_PATH=build/<triplet> qjsm tests/lab/shell-test.js
 */
import process from 'process';
import * as os from 'os';
import { rmSync } from 'fs';
import { loadModules } from '../../lab/adapters.js';
import { registerModules } from '../../lab/evolve.js';
import { createShell, attach } from '../../lab/shell.js';
import { config } from '../../lab/graph.js';
import { complete } from '../../lab/complete.js';

let failed = 0;

function check(name, ok, info = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`);
  if(!ok) failed++;
}

registerModules(await loadModules());

const out = [];
const sh = createShell({ log: s => out.push(s) });
const wav = `/tmp/lab-shell-test-${process.pid}.wav`;

await sh.run('.node o osc type=saw');
await sh.run('.node f biquad type=lowpass freq=800');
await sh.run('.node env adsr');
await sh.run('.connect o f env');
check('graph has three nodes', sh.graph.size == 3 && sh.graph.get('env').i[0] == 'f');

await sh.run('.render env freq=220 dur=0.5 as=a');
check('render stores a buffer', sh.buffers.get('a')?.length >= config.sr * 0.5 - config.block);
check('render pitch is 220', /pitch 2(1\d|2\d) Hz/.test(out.at(-1)), out.at(-1));

/* a lowpass moves the centroid: the higher the cutoff, the brighter */
out.length = 0;
await sh.run('.sweep env f.freq 200 8000 4 log=true');
const rows = out.at(-1).split('\n').slice(1).map(l => l.trim().split(/\s+/).map(Number));
check('sweep prints 4 rows', rows.length == 4, out.at(-1));
check('centroid rises with the cutoff', rows[3][3] > rows[0][3], `${rows[0][3]} -> ${rows[3][3]}`);
check('sweep left the node alone', sh.graph.get('f').p.freq == 800);

/* a file round trip */
try {
  await sh.run(`.write a ${wav}`);
  await sh.run(`.read ${wav} as=b`);
  check('file round trip keeps the length', Math.abs(sh.buffers.get('b').length - sh.buffers.get('a').length) <= 2);
} catch(e) {
  check('file round trip', false, e.message);
} finally {
  rmSync(wav, { force: true });
}

/* STK's headerless wavetables, by bare name and by path */
await sh.run('.read sinewave.raw as=w');
const sine = sh.buffers.get('w');
check('bare .raw name loads from rawwaves', sine?.length > 0 && Math.max(...sine) > 0.9, sine?.length);
await sh.run(`.read ${new URL('../../third_party/stk/rawwaves/ahh.raw', import.meta.url).pathname} as=h seconds=0.001`);
check('.raw by path, cut to seconds', sh.buffers.get('h')?.length > 0 && sh.buffers.get('h').length <= config.sr * 0.0011, sh.buffers.get('h')?.length);
check('tab completes a wavetable name', complete(sh, os, '.read sinew', 11).tab.join('|') == 'sinewave.raw ', complete(sh, os, '.read sinew', 11).tab.join('|'));

/* breeding */
out.length = 0;
await sh.run('.breed new size=8 seed=3');
await sh.run('.breed goal centroid=1500 gens=2 dur=0.3');
check('goal run logs 3 generations', out.filter(l => /^gen \d/.test(l)).length == 3);

await sh.run('.breed keep 0 as=bred');
check('kept individual becomes nodes', sh.graph.has('bred') && sh.graph.get('bred').k == 'adsr');
await sh.run('.render bred dur=0.3');

let err = '';

try {
  await sh.run('.render nope');
} catch(e) {
  err = e.message;
}

check('unknown node is an error', /no node 'nope'/.test(err), err);

/* tab completion: each argument offers what belongs in its place */
{
  const tab = line => complete(sh, os, line, line.length).tab;
  const is = (line, ...want) => check(`tab '${line}'`, tab(line).join('|') == want.join('|'), tab(line).join('|'));

  is('.node');
  is('.node ', ...[...sh.graph.keys()].sort());
  is('.node x os', 'osc ');
  is('.node x osc ty', 'type=');
  is('.node x osc type=sa', 'type=saw ');
  is('.node x osc type=saw a', 'amp=');
  is('.set f ty', 'type=');
  is('.set f type=low', 'type=lowpass ');
  is('.connect o f ', ...[...sh.graph.keys()].filter(n => n != 'o' && n != 'f').sort());
  is('.drop e', 'env ');
  is('.drop env ');
  is('.kinds ');
  is('.render env pl', 'play=');
  is('.render env play=t', 'play=true ');
  is('.render env as=', 'as=a', 'as=b', 'as=h', 'as=out', 'as=sweep', 'as=w');
  is('.sweep env f.f', 'f.freq ');
  is('.sweep env f.freq 200 ');
  is('.play sw', 'sweep ');
  is('.breed g', 'goal ');
  is('.breed goal cen', 'centroid=');
  is('.breed listen al', 'all ');
  is('.breed keep 0 a', 'as=');
  is('.breed table ');
  is('.read lab/shel');
  is('.read la', 'lab/');
  is('.breed load tests/lab/nothing');
  check('file= completes paths', tab('.render env file=la').join() == 'file=lab/', tab('.render env file=la').join());

  await sh.run('.sweep bred bred.0.0.amp 0.2 0.8 2 dur=0.1');
  check('a node name with dots can be swept', sh.buffers.get('sweep')?.length > 0);
}

/* a directive that throws at once must not escape into the repl, and late
 * output removes the drawn prompt and draws it again */
{
  const lines = [];
  const calls = [];

  globalThis.repl = {
    directives: {},
    isDirectiveLine: () => true,
    piped: false,
    readlineRemovePrompt: () => calls.push('remove'),
    readlinePrintPrompt: () => calls.push('print')
  };

  const shell = createShell({ log: s => (lines.push(s), calls.push('write')) });

  attach(shell);

  let threw = false;

  try {
    globalThis.repl.directives.connect[0]();
  } catch(e) {
    threw = true;
  }

  check('a throwing directive is reported, not thrown', !threw && lines.some(l => /^error: usage: \.connect/.test(l)), lines.join('|'));
  check('a sync error does not touch the prompt', calls.join() == 'write', calls.join());

  calls.length = 0;
  shell.log('later');
  check('late output redraws the prompt', calls.join() == 'remove,write,print', calls.join());
  check('the prompt is named lab', globalThis.repl.ps1 == 'lab> ');
}

process.exit(failed ? 1 : 0);
