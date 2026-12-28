/*
 * lab.js - audio playground: Web Audio helpers for a REPL, script or page.
 *
 *   qjsm -i lab/lab.js       helpers are globals in the REPL (labsound)
 *   qjsm lab/lab.js script   run a script with them (its path is argv[2])
 *   lab/index.html           same helpers in the browser (its own Web Audio)
 *
 * Type help() in the REPL. In the browser nothing is built: AudioContext
 * and the node classes are the browser's, labsound is the same API.
 */
import { examples } from './examples.js';
import * as graph from './graph.js';
import * as blocks from './blocks.js';
import { loadModules } from './adapters.js';
import * as evolve from './evolve.js';
import { createShell, attach } from './shell.js';

const isBrowser = typeof globalThis.window !== 'undefined';
const AsyncFunction = Object.getPrototypeOf(async function() {}).constructor;

/* the Web Audio classes: the browser's own, or labsound's on qjsm */
const wa = isBrowser ? globalThis : await import('labsound');
const timer = isBrowser || globalThis.setTimeout ? globalThis.setTimeout : (await import('os')).setTimeout;

let context;
const live = new Set();

/* the shared AudioContext, made on first use (browsers need a user gesture) */
export function ctx() {
  context ??= new wa.AudioContext();
  if(context.state == 'suspended') context.resume();

  return context;
}

/* midi note number to Hz: mtof(69) == 440 */
export const mtof = n => 440 * 2 ** ((n - 69) / 12);

/* promise that resolves after ms milliseconds */
export const sleep = ms => new Promise(r => timer(r, ms));

/* an OscillatorNode that stop() can silence: webosc({ type: 'square' }) */
export function webosc(o = {}) {
  const n = new wa.OscillatorNode(ctx(), o);

  live.add(n);
  n.onended = () => live.delete(n);

  return n;
}

/* play one tone and resolve when it ends: tone(440, 0.5, { type, gain })
 * a short fade avoids clicks */
export async function tone(freq, dur = 0.5, { type = 'sine', gain = 0.3 } = {}) {
  const c = ctx();
  const o = webosc({ type, frequency: freq });
  const g = new wa.GainNode(c, { gain: 0 });
  const t = c.currentTime;

  o.connect(g).connect(c.destination);
  g.gain.setValueAtTime(0, t);
  g.gain.linearRampToValueAtTime(gain, t + 0.01);
  g.gain.setValueAtTime(gain, t + dur - 0.03);
  g.gain.linearRampToValueAtTime(0, t + dur);
  o.start(t);
  o.stop(t + dur);

  await sleep(dur * 1000 + 20);
}

/* play several frequencies at once, not awaited: chord([261.6, 329.6], 1) */
export function chord(freqs, dur = 1, o = {}) {
  return Promise.all(freqs.map(f => tone(f, dur, o)));
}

/* stop everything that webosc() or tone() started */
export function stop() {
  for(const n of live)
    try {
      n.stop();
    } catch(e) {}

  live.clear();
}

/* play a graph node through Web Audio, live.
 *
 * JS renders the node in chunks a little ahead of the clock and schedules
 * each as an AudioBufferSourceNode, so the node can be changed (noteOn,
 * set) while it sounds, with about `lead` seconds of latency.
 *
 * ```js
 * const h = play(inst);
 * inst.noteOn(mtof(60));
 * h.stop();
 * ```
 *
 *   Node         node   output node of the graph
 *   AudioNode    out    where the sound goes, default the destination;
 *                       a Web Audio effect chain goes here
 *   number       lead   seconds rendered ahead, default 0.25
 *
 *   returns  { stop() } */
export function play(node, { out, lead = 0.25 } = {}) {
  const c = ctx();
  const { sr, block } = graph.config;
  const chunk = block * 16;
  let t = c.currentTime + 0.05;
  let on = true;

  if(c.sampleRate != sr) throw new Error(`context runs at ${c.sampleRate} Hz, the graph at ${sr}`);

  (async () => {
    try {
      await loop();
    } catch(e) {
      on = false;
      console.error('play stopped:', e.message ?? e);
    }
  })();

  async function loop() {
    while(on) {
      /* after a stall (a blocking eval) restart the clock, no backlog */
      if(t < c.currentTime) t = c.currentTime + 0.05;

      while(on && t < c.currentTime + lead) {
        const buffer = c.createBuffer(1, chunk, sr);
        const d = buffer.getChannelData(0);

        for(let i = 0; i < chunk; i += block) d.set(graph.tick(node), i);

        const s = new wa.AudioBufferSourceNode(c, { buffer });

        s.connect(out ?? c.destination);
        s.start(t);
        t += chunk / sr;
      }

      await sleep(10);
    }
  }

  return { stop: () => (on = false) };
}

/* listen to an instrument spec (or a population individual): one note, level
 * set to half scale so a loud random instrument cannot hurt.
 *
 * ```js
 * await audition(randomSpec());
 * await audition(pop.individuals[3], { freq: 330, dur: 2 });
 * ```
 *
 *   object  x          a spec, or an individual with a `spec`
 *   number  o.freq     note in Hz, default 220
 *   number  o.dur      seconds, default 1.2
 *   number  o.hold     seconds the key is down, default 0.6 * dur
 *   number  o.level    peak after scaling, default 0.5
 *   any     o.out      Web Audio node to play into, default the destination */
export async function audition(x, { freq = 220, dur = 1.2, hold, level = 0.5, out } = {}) {
  const spec = x.spec ?? x;
  const pcm = await evolve.renderSpec(spec, { freq, dur, hold });
  let peak = 0;

  for(let i = 0; i < pcm.length; i++) peak = Math.max(peak, Math.abs(pcm[i]));

  if(!(peak > 1e-4) || peak == Infinity) return console.log('silent or broken: ' + evolve.describe(spec));

  const g = level / peak;

  await playBuffer(pcm.map(v => v * g), { out });
}

/* audition every individual in turn, printing its index first */
export async function tour(pop, o) {
  for(const [i, x] of pop.individuals.entries()) {
    console.log(`${i}: ${evolve.describe(x.spec)}`);
    await audition(x, o);
    await sleep(150);
  }
}

/* play raw samples once: playBuffer(render(node, 2)); the promise resolves
 * after their length, its stop() silences them */
export function playBuffer(data, { out } = {}) {
  const c = ctx();
  const buffer = c.createBuffer(1, data.length, graph.config.sr);

  buffer.getChannelData(0).set(data);

  const s = new wa.AudioBufferSourceNode(c, { buffer });

  s.connect(out ?? c.destination);
  s.start();

  const done = sleep((data.length / graph.config.sr) * 1000 + 50);

  done.stop = () => s.stop();

  return done;
}

export const list = () => examples.map(e => e.name).join(', ');

/* run an example by name or index */
export function example(which = 0) {
  const e = typeof which == 'number' ? examples[which] : examples.find(e => e.name == which);

  if(!e) throw new Error(`no example '${which}': ${list()}`);

  return run(e.code);
}

/* run source text as an async function body; an expression gives its value:
 * run('1 + 1') == 2, run('await tone(440)') plays and resolves */
export async function run(code) {
  let fn;

  try {
    fn = new AsyncFunction(`return (${code}\n)`);
  } catch(e) {
    fn = new AsyncFunction(code);
  }

  return fn();
}

export function help() {
  /* split/join flattens the rope a template literal makes; inspect cannot print one */
  return `lab: audio playground (${isBrowser ? 'browser Web Audio' : 'labsound'})

  tone(freq, dur, { type, gain })   play one tone, await it
  chord([freqs], dur, opts)         play several at once
  webosc({ type, frequency })       an OscillatorNode that stop() can silence
  ctx()                             the shared AudioContext
  stop()  sleep(ms)  mtof(note)
  wa                                the Web Audio classes (AudioContext, GainNode, ...)
  list()  example(name)  run(code)  the bundled examples

  graph: nodes of stk, sndobj and plain JS in one block graph
  osc noise gain mul adsr biquad delay   pure-JS nodes (also in a browser)
  stk(name, { args, freq })              an STK unit; sndobj(src => new lib.sndobj.Reson(...))
  instrument(() => voiceNode, { voices }) polyphonic: .noteOn(freq) .noteOff(freq)
  chain(a, b, c)  a.to(b)  b.from(a)     connect; fan out by connecting twice
  n.set('freq', v)  n.noteOn(f)  n.noteOff()
  render(node, sec, [[t, 'noteOn', f]])  offline Float32Array;  rms(a)  pitch(a)
  play(node, { out })  playBuffer(data)  live through Web Audio, out = any AudioNode
  lib.stk  lib.sndobj  the raw modules (undefined where missing)

  instruments as data (specs), evolved: gene('biquad', { freq: 800 }, child)
  randomSpec({ rng, depth, only })  mutate(spec, { rate })  crossover(a, b)
  buildSpec(spec)  instrumentOf(spec, { voices })  describe(spec)  audition(spec)
  renderNote(spec, { freq, dur })  features(pcm)  makeRng(seed)  kinds  register(name, def)
  pop = new Population({ size, rng, seeds })
    await pop.run(fitnessGoal({ centroid: 2500, decay: 0.3 }), 10)   automatic
    fitnessMatch(targetPcm)  fitness is higher = better, 0 = a match
    by ear: await tour(pop); pop.rate(3, 5); pop.next(); pop.table()  pop.best().spec

  shell: .help lists the directives (.node .connect .sweep .read .write .breed ...)`
    .split('\n')
    .join('\n');
}

/* labsound's classes become globals as in a browser, unless taken */
for(const k in wa) if(!(k in globalThis)) globalThis[k] = wa[k];

graph.config.sr = ctx().sampleRate;

const modules = await loadModules();
const { lib } = modules;

/* a missing module still gives a global that says why it is missing */
const missing = name => () => {
  throw new Error(`${name} is not available here: it needs the ${name} module of qjsm`);
};
const stk = modules.stk ?? missing('stk');
const sndobj = modules.sndobj ?? missing('sndobj');

evolve.registerModules(modules);

/* GraphNode: a global Node would replace the DOM's Node in a browser */
const { Node: GraphNode, ...graphApi } = graph;

Object.assign(globalThis, graphApi, blocks, evolve, { GraphNode, lib, stk, sndobj, play, playBuffer, audition, tour });
Object.assign(globalThis, { wa, ctx, mtof, sleep, webosc, tone, chord, stop, list, example, run, help });

if(isBrowser) {
  /* the page takes it from here */
} else {
  const os = await import('os');
  const { default: process } = await import('process');
  const shell = createShell({ playBuffer, play, color: os.isatty(1) && !process.env.NO_COLOR });

  Object.assign(globalThis, { shell });
  attach(shell, timer, os);

  if(process.argv[2]) await import(new URL(process.argv[2], 'file://' + process.cwd() + '/').href);
  else console.log('lab ready, help() lists the helpers, .help the shell directives');
}
