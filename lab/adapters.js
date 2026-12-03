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
  const lib = given ? { stk: given.stk, sndobj: given.sndobj } : { stk: await tryImport('stk'), sndobj: await tryImport('sndobj') };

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
 *
 * `set('cutoff', v)` calls `setCutoff(v)` on the unit. STK works on mono
 * channel 0 here, through the frames form of tick(). */
function stkNode(S, name, { args = [], freq, ratio = 1, track } = {}) {
  const u = new S[name](...args);
  const frames = new S.StkFrames(config.block, 1);
  const n = new Node(name);

  n.unit = u;

  /* keyOn/keyOff throw on a generator that has no envelope */
  const key = m => {
    try {
      u[m]?.();
    } catch(e) {}
  };

  if(freq !== undefined) u.setFrequency(freq);

  n.on = (f, a) => {
    if(u.noteOn) u.noteOn(f * ratio, a);
    else {
      if((track ?? !n.inputs.length) && u.setFrequency) u.setFrequency(f * ratio);

      key('keyOn');
    }
  };

  n.off = () => (u.noteOff ? u.noteOff(0.5) : key('keyOff'));

  n.set = (k, v) => {
    const f = u['set' + cap(k)];

    if(!f) throw new TypeError(`${name} has no set${cap(k)}`);

    f.call(u, v);

    return n;
  };

  n.process = (x, y) => {
    if(x) frames.fromFloat32(x);

    try {
      u.tick(frames, 0);
    } catch(e) {
      /* a class without the frames form: one sample at a time */
      for(let i = 0; i < y.length; i++) y[i] = x ? u.tick(x[i]) : u.tick();

      return;
    }

    y.set(frames.toFloat32());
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
 * `set('freq', v)` calls `setFreq(v)` on the last object that has it. */
function sndobjNode(S, build, { track, ratio = 1 } = {}) {
  const { block, sr } = config;
  const feed = new S.SndObj(null, block, sr);
  const objs = [].concat(build(feed, block, sr));
  const n = new Node('sndobj');

  n.objs = objs;

  const find = (m, list = objs) => list.find(o => typeof o[m] == 'function');

  n.on = f => {
    if(track ?? !n.inputs.length) find('setFreq')?.setFreq(f * ratio);
  };

  n.set = (k, v) => {
    const o = find('set' + cap(k), [...objs].reverse());

    if(!o) throw new TypeError(`no set${cap(k)} on the objects of this node`);

    o['set' + cap(k)](v);

    return n;
  };

  n.process = (x, y) => {
    if(x) feed.pushIn(x);

    for(const o of objs) o.process();

    y.set(objs[objs.length - 1].block());
  };

  return n;
}
