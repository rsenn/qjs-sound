/*
 * adapters.js - stk and sndobj units as graph nodes.
 *
 * `loadModules()` imports whichever of the two modules exist (a browser has
 * neither) and returns `{ stk, sndobj }` node factories for those found.
 * Both modules are set to `config.sr` and `config.block`.
 */
import { Node, config } from './graph.js';

const cap = s => s[0].toUpperCase() + s.slice(1);

/* the module namespace `name` when it can be imported, else undefined */
async function tryImport(name) {
  try {
    return await import(name);
  } catch(e) {
    return undefined;
  }
}

/* make the node factories.
 *
 * ```js
 * const { lib, stk, sndobj } = await loadModules();
 * ```
 *
 *                  `rawwavePath` names the wavetable directory in the
 *                  module's own file system
 *
 *   returns  { lib: { stk, sndobj }, stk, sndobj }, each missing module's
 *            entries undefined */
export async function loadModules(given) {
  const lib = given ? { stk: given.stk, sndobj: given.sndobj } : { stk: await tryImport('stk'), sndobj: await tryImport('sndobj'), labsound: await tryImport('labsound') };

  lib.stk?.Stk.setSampleRate(config.sr);

  /* the FM instruments read wavetables when built: point STK at this tree's copy */
  try {
    lib.stk?.Stk.setRawwavePath(given?.rawwavePath ?? new URL('../third_party/stk/rawwaves/', import.meta.url).pathname);
  } catch(e) {}

  return {
    lib,
    stk: lib.stk && ((name, o) => stkNode(lib.stk, name, o)),
    sndobj: lib.sndobj && ((build, o) => sndobjNode(lib.sndobj, build, o))
  };
}

/* an STK generator, filter, effect or instrument as a node.
 *
 * ```js
 * stk('SineWave', { freq: 440 })     // generator, follows noteOn
 * stk('BiQuad').from(src)            // filter: process the input
 * stk('Clarinet', { args: [100] })   // instrument: gets noteOn/noteOff
 * ```
 *
 *   string  name   class exported by the stk module
 *   array   args   constructor arguments
 *   number  freq   setFrequency() right after construction
 *   number  ratio  multiplies the note frequency, default 1
 *   boolean track  follow noteOn's frequency; default: when no inputs
 *   number  channels  frames' width: the input goes to all, the first is
 *                  the output
 *   boolean scalar  the class has no frames form of tick()
 *
 * `set('cutoff', v)` calls `setCutoff(v)` on the unit. STK works on mono
 * channel 0 here, through the frames form of tick(). */
function stkNode(S, name, { args = [], freq, ratio = 1, track, channels = 1, scalar = false } = {}) {
  const u = new S[name](...args);
  const frames = new S.StkFrames(config.block, channels);
  const wide = channels > 1 ? new Float32Array(config.block * channels) : null;
  const n = new Node(name);

  n.unit = u;

  /* a generator without envelope or pitch throws: ignore that */
  const key = (m, ...a) => {
    try {
      u[m]?.(...a);
    } catch(e) {}
  };

  if(freq !== undefined) u.setFrequency(freq);

  n.on = (f, a) => {
    if(u.noteOn) u.noteOn(f * ratio, a);
    else {
      if(track ?? !n.inputs.length) key('setFrequency', f * ratio);

      key('keyOn');
    }
  };

  n.off = () => (u.noteOff ? u.noteOff(0.5) : key('keyOff'));

  n.set = (k, ...v) => {
    const f = u['set' + cap(k)];

    if(!f) throw new TypeError(`${name} has no set${cap(k)}`);

    f.call(u, ...v);

    return n;
  };

  const each = (x, y) => {
    for(let i = 0; i < y.length; i++) y[i] = x ? u.tick(x[i]) : u.tick();
  };

  n.process = (x, y) => {
    if(scalar) return each(x, y);

    if(x && wide)
      for(let i = 0; i < wide.length; i++) wide[i] = x[(i / channels) | 0];

    if(x) frames.fromFloat32(wide ?? x);

    try {
      u.tick(frames, 0);
    } catch(e) {
      /* a class without the frames form: one sample at a time */
      return each(x, y);
    }

    const out = frames.toFloat32();

    if(channels == 1) y.set(out);
    else for(let i = 0; i < y.length; i++) y[i] = out[i * channels];
  };

  return n;
}

/* a SndObj subgraph as a node.
 *
 * ```js
 * sndobj(src => new lib.sndobj.Reson(800, 100, src, null, null, block, sr))
 * ```
 *
 *   function  build  (input, block, sr) returns one SndObj, or an array of
 *                    them in processing order (modulators first); the
 *                    last one is the output. `input` is a SndObj fed from
 *                    the node's inputs; a generator ignores it.
 *   boolean   track  noteOn sets setFreq() on the first object that has
 *                    one, default: only without inputs (a filter keeps its
 *                    cutoff)
 *
 *   number    ports  2 gives build() a fourth argument: the first input of
 *                    the node feeds `input`, the sum of the others feeds it
 *
 * `set('freq', v)` calls `setFreq(v)` on the last object that has it. A note
 * restarts envelopes and plucks, its end releases them. */
function sndobjNode(S, build, { track, ratio = 1, ports = 1 } = {}) {
  const { block, sr } = config;
  const feeds = Array.from({ length: ports }, () => new S.SndObj(null, block, sr));
  const objs = [].concat(build(feeds[0], block, sr, feeds[1]));
  const n = new Node('sndobj');

  n.objs = objs;

  const find = (m, list = objs) => list.find(o => typeof o[m] == 'function');

  /* a method of another class on a shared prototype throws: ignore that */
  const each = m => {
    for(const o of objs)
      try {
        o[m]?.();
      } catch(e) {}
  };

  n.on = f => {
    if(track ?? !n.inputs.length) find('setFreq')?.setFreq(f * ratio);

    each('restart');
    each('rePluck');
  };

  n.off = () => each('release');

  n.set = (k, v) => {
    const o = find('set' + cap(k), [...objs].reverse());

    if(!o) throw new TypeError(`no set${cap(k)} on the objects of this node`);

    o['set' + cap(k)](v);

    return n;
  };

  /* two ports: keep the inputs apart instead of summing all of them */
  if(ports == 2)
    n.mixIn = k => {
      const [a, ...rest] = n.inputs.map(i => i.pull(k));
      const b = new Float32Array(block);

      for(const o of rest) for(let i = 0; i < block; i++) b[i] += o[i];

      return [a ?? new Float32Array(block), b];
    };

  n.process = (x, y) => {
    if(x) (ports == 2 ? x : [x]).forEach((v, i) => feeds[i].pushIn(v));

    for(const o of objs) o.process();

    y.set(objs[objs.length - 1].block());
  };

  return n;
}
