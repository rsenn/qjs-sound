/*
 * graph-test.js - the lab's shared graph renders the same pitch through
 * plain JS, stk and sndobj nodes, offline (no sound device needed).
 *
 *   QUICKJS_MODULE_PATH=build/<triplet> qjsm tests/lab/graph-test.js
 */
import process from 'process';
import { chain, render, rms, pitch, config, Node, tick } from '../../lab/graph.js';
import { osc, gain, adsr, biquad, instrument } from '../../lab/blocks.js';
import { loadModules } from '../../lab/adapters.js';

let failed = 0;

function check(name, ok, info = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`);
  if(!ok) failed++;
}

const near = (a, b, tol = 0.01) => Math.abs(a - b) <= b * tol;

/* plain JS: a saw at 440 Hz has the pitch and the rms of a saw */
{
  const a = render(osc({ type: 'saw', freq: 440 }), 1);

  check('js saw pitch', near(pitch(a), 440), pitch(a).toFixed(1));
  check('js saw rms', near(rms(a), 1 / Math.sqrt(3), 0.02), rms(a).toFixed(3));
}

/* fan-out: a node feeding two inputs renders once per pull */
{
  let runs = 0;
  const src = new Node('count');

  src.process = (x, y) => {
    runs++;
    y.fill(1);
  };

  const sum = new Node('sum').from(src, src);

  tick(sum);
  check('fan-out renders once per pull', runs == 1 && sum.out[0] == 2, `runs=${runs}`);
}

/* an instrument: sound while the key is down, silence after the release */
{
  const inst = instrument(() => chain(osc({ type: 'saw' }), biquad({ freq: 2000 }), adsr({ a: 0.01, r: 0.1 })), { voices: 2 });
  const a = render(inst, 1.5, [[0, 'noteOn', 220], [0.5, 'noteOff', 220]]);
  const part = (t0, t1) => a.subarray(Math.floor(t0 * config.sr), Math.floor(t1 * config.sr));

  check('instrument sounds while held', rms(part(0.1, 0.5)) > 0.1, rms(part(0.1, 0.5)).toFixed(3));
  check('instrument silent after release', rms(part(1, 1.5)) < 0.001, rms(part(1, 1.5)).toExponential(1));
  check('instrument pitch follows the note', near(pitch(part(0.1, 0.5)), 220, 0.02), pitch(part(0.1, 0.5)).toFixed(1));
}

const { lib, stk, sndobj } = await loadModules();

/* stk sine -> sndobj Reson -> js gain: the pitch survives all three modules */
if(stk && sndobj) {
  const { sr, block } = config;
  const n = chain(stk('SineWave', { freq: 440 }), sndobj(src => new lib.sndobj.Reson(440, 200, src, null, null, block, sr)), gain({ gain: 0.5 }));
  const a = render(n, 1);

  check('stk -> sndobj -> js: sound', rms(a) > 0.05, rms(a).toFixed(3));
  check('stk -> sndobj -> js: pitch', near(pitch(a), 440), pitch(a).toFixed(1));

  /* the other direction: sndobj Oscili -> stk BiQuad low pass */
  const table = new lib.sndobj.HarmTable(4096, 1, lib.sndobj.HarmTable.SINE);
  const m = chain(sndobj(() => new lib.sndobj.Oscili(table, 330, 0.8, null, null, block, sr)), stk('OnePole'));
  const b = render(m, 1);

  check('sndobj -> stk: sound', rms(b) > 0.05, rms(b).toFixed(3));
  check('sndobj -> stk: pitch', near(pitch(b), 330), pitch(b).toFixed(1));

  /* a note changes an stk generator and a sndobj oscillator alike */
  const s1 = stk('SineWave', { freq: 100 });
  const s2 = sndobj(() => new lib.sndobj.Oscili(table, 100, 1, null, null, block, sr));

  const [p1, p2] = [s1, s2].map(x => pitch(render(x, 0.5, [[0, 'noteOn', 500]])));

  check('noteOn retunes stk and sndobj', near(p1, 500, 0.02) && near(p2, 500, 0.02), `${p1.toFixed(0)} ${p2.toFixed(0)}`);

  /* a filter inside a voice keeps its cutoff, a generator follows the note */
  const filt = sndobj(src => new lib.sndobj.Reson(1200, 600, src, null, null, block, sr));
  const gen = sndobj(() => new lib.sndobj.Oscili(table, 100, 1, null, null, block, sr));
  const calls = { filt: 0, gen: 0 };

  filt.objs[0].setFreq = () => calls.filt++;
  gen.objs[0].setFreq = () => calls.gen++;
  chain(osc(), filt);
  filt.noteOn(220);
  gen.noteOn(220);
  check('noteOn skips a filter, retunes a generator', calls.filt == 0 && calls.gen == 1, JSON.stringify(calls));
} else console.log(`skip stk/sndobj tests: ${stk ? '' : 'stk '}${sndobj ? '' : 'sndobj '}missing`);

process.exit(failed ? 1 : 0);
