/*
 * evolve.js - instruments as data: randomise, mutate, breed, select.
 *
 * an instrument is a spec, a tree { k, p, i } of kind, parameters and
 * input specs; buildSpec() turns it into graph nodes. A spec is plain
 * JSON, so it can be saved, mutated and crossed over.
 */
import { Node, render, rms, pitch, config } from './graph.js';
import * as B from './blocks.js';
import { registerStk } from './nodes-stk.js';
import { registerSndobj } from './nodes-sndobj.js';
import { registerLabsound } from './nodes-labsound.js';

/* ---------- random numbers ---------- */

/* seeded random source (mulberry32), so a run can be repeated.
 *
 *   number  seed  any integer, default the clock
 *
 *   returns  { next, chance(p), range(lo, hi), log(lo, hi), int(n),
 *              pick(list), gauss() } */
export function makeRng(seed = Date.now()) {
  let a = seed >>> 0;

  const next = () => {
    a = (a + 0x6d2b79f5) >>> 0;

    let t = a;

    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);

    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };

  return {
    next,
    chance: p => next() < p,
    range: (lo, hi) => lo + (hi - lo) * next(),
    log: (lo, hi) => lo * (hi / lo) ** next(),
    int: n => Math.floor(next() * n),
    pick: list => list[Math.floor(next() * list.length)],
    gauss: () => Math.sqrt(-2 * Math.log(1 - next())) * Math.cos(2 * Math.PI * next())
  };
}

/* ---------- the registry of node kinds ---------- */

/* kind name to { arity, params, make }; arity 0 source, 1 effect, 2 combiner */
export const kinds = new Map();

/* add a node kind to the pool the random generator draws from.
 *
 * ```js
 * register('crush', {
 *   arity: 1,
 *   params: { drive: { t: 'log', min: 1, max: 9 } },
 *   make: (p, ins) => shape(p).from(...ins)
 * });
 * ```
 *
 *   string    name    kind name used in specs
 *   number    arity   how many input specs: 0 source, 1 effect, 2 combiner
 *   object    params  name to { t: 'lin'|'log', min, max, snap? } or
 *                     { t: 'choice', values }
 *   function  make    (params, inputNodes) returns the node, inputs attached
 *   number    weight  how often random generation picks it, default 1
 *   function  offline  async (params, input, length, note) returns samples;
 *                      such a kind renders with renderSpec() only */
export function register(name, { arity, params = {}, make, weight = 1, offline }) {
  kinds.set(name, { arity, params, make, weight, offline });
}

const fx = f => (p, ins) => f(p).from(...ins);
const lin = (min, max) => ({ t: 'lin', min, max });
const log = (min, max, snap) => ({ t: 'log', min, max, snap });
const choice = (...values) => ({ t: 'choice', values });

register('osc', { arity: 0, weight: 3, params: { type: choice('sine', 'saw', 'square', 'triangle'), ratio: log(0.25, 8, [0.5, 1, 1, 2, 3, 4, 5, 6]), amp: lin(0.2, 1) }, make: p => B.osc(p) });
register('noise', { arity: 0, weight: 0.4, params: { amp: lin(0.05, 0.5) }, make: p => B.noise(p) });
register('fm', { arity: 1, weight: 1.5, params: { ratio: log(0.25, 8, [0.5, 1, 2, 3, 4]), fm: log(50, 3000), amp: lin(0.3, 1) }, make: (p, ins) => B.osc({ type: 'sine', ...p }).from(...ins) });
register('biquad', { arity: 1, weight: 2, params: { type: choice('lowpass', 'highpass', 'bandpass'), freq: log(150, 9000), q: log(0.5, 8) }, make: fx(B.biquad) });
register('gain', { arity: 1, weight: 0.5, params: { gain: lin(0.4, 1.2) }, make: fx(B.gain) });
register('shape', { arity: 1, weight: 0.7, params: { drive: log(1, 8) }, make: fx(B.shape) });
register('delay', { arity: 1, weight: 0.7, params: { time: log(0.01, 0.3), feedback: lin(0, 0.7), mix: lin(0.2, 0.7) }, make: fx(B.delay) });
register('adsr', { arity: 1, weight: 0.5, params: { a: log(0.002, 0.3), d: log(0.03, 0.8), s: lin(0, 1), r: log(0.05, 1.2) }, make: fx(B.adsr) });
register('mix', { arity: 2, weight: 1.5, params: {}, make: (p, ins) => B.gain({ gain: 0.5 }).from(...ins) });
register('mul', { arity: 2, weight: 1, params: {}, make: (p, ins) => B.mul(ins[0], ins[1]) });

/* add the stk and sndobj kinds that exist (call once, after loadModules).
 *
 * a kind is kept only if it builds and sounds after noteOn.
 *
 *   object  m  { lib, stk, sndobj } from loadModules(); lib.labsound adds
 *              the offline kinds */
export function registerModules({ lib, stk, sndobj }) {
  if(stk) {
    const src = (name, args = []) => register('stk.' + name.toLowerCase(), { arity: 0, weight: 0.3, params: { amp: lin(0.3, 1) }, make: p => B.gain({ gain: p.amp }).from(stk(name, { args })) });

    for(const [n, a] of [['Plucked', [100]], ['Clarinet', [100]], ['Rhodey'], ['Wurley'], ['TubeBell'], ['PercFlut'], ['BeeThree']]) src(n, a);

    register('stk.biquad', {
      arity: 1,
      weight: 1,
      params: { freq: log(150, 8000), radius: lin(0.5, 0.97) },
      make: (p, ins) => {
        const n = stk('BiQuad').from(...ins);

        n.unit.setResonance(p.freq, p.radius, true);

        return n;
      }
    });
  }

  if(sndobj)
    register('sndobj.reson', {
      arity: 1,
      weight: 1,
      params: { freq: log(200, 5000), bw: log(50, 1000) },
      make: (p, ins) => sndobj(src => new lib.sndobj.Reson(p.freq, p.bw, src, null, null, config.block, config.sr), { track: false }).from(...ins)
    });

  /* drop what does not build or stays silent after a note */
  for(const [name, k] of [...kinds])
    if(name.includes('.'))
      try {
        const src = gene('osc', { type: 'saw', ratio: 1, amp: 0.5 });
        const spec = gene('adsr', {}, gene(name, randomParams(name, makeRng(1)), ...(k.arity ? [src] : [])));
        if(broken(renderNote(spec, { dur: 0.15 })) !== null) throw new Error('silent');
      } catch(e) {
        kinds.delete(name);
      }

  /* the rest of the classes: by name only, the random generator skips them */
  if(stk) registerStk({ register, kinds, lib: lib.stk, stk, amp: (n, gain) => B.gain({ gain }).from(n) });
  if(sndobj) registerSndobj({ register, kinds, lib: lib.sndobj, sndobj });
  if(lib?.labsound) registerLabsound({ register, kinds, la: lib.labsound });

  /* `cls`: the class behind module.name, `stk.biquad` -> 'BiQuad' */
  for(const [name, k] of kinds) {
    const [module, base] = name.split('.');

    if(base) k.cls = Object.keys(lib[module]).find(c => c.toLowerCase() == base || c.toLowerCase() == base + 'node');
  }
}

/* ---------- specs ---------- */

/* a spec node: gene('biquad', { freq: 800 }, gene('osc', { type: 'saw' })) */
export const gene = (k, p = {}, ...i) => ({ k: kindName(k) ?? k, p, i });

/* the other spellings of a module kind:
 * `stk.biquad` -> ['biquad', 'BiQuad', 'stk.BiQuad'] */
export function aliases(name) {
  const { cls } = kinds.get(name);
  const [module, base] = name.split('.');

  return base ? [base, ...(cls ? [cls, `${module}.${cls}`] : [])] : [];
}

/* the kind a word names, or undefined: 'Oscili' -> 'sndobj.oscili'.
 *
 * the kind name itself wins, then an alias as written (`gain` is the lab's
 * own, `Gain` is SndObj's), then any case; stk before sndobj and labsound */
export function kindName(word) {
  if(kinds.has(word)) return word;

  const names = [...kinds.keys()],
    low = String(word).toLowerCase();

  return names.find(n => aliases(n).includes(word)) ?? names.find(n => [n, ...aliases(n)].some(a => a.toLowerCase() == low));
}

const clone = s => JSON.parse(JSON.stringify(s));

/* the middle of a parameter's range, used for a parameter a spec leaves out */
const middle = d => (d.t == 'choice' ? d.values[0] : d.t == 'log' ? d.snap?.[1] ?? Math.sqrt(d.min * d.max) : (d.min + d.max) / 2);

/* the parameters that have a range; a 'num' one is applied only when given */
const defaults = kind => Object.entries(kind.params).filter(([, d]) => d.t != 'num');

/* a node that plays samples once */
function player(pcm) {
  const n = new Node('pcm');
  let at = 0;

  n.process = (x, y) => {
    y.fill(0);
    y.set(pcm.subarray(Math.min(at, pcm.length), Math.min(at + y.length, pcm.length)));
    at += y.length;
  };

  return n;
}

/* whether a subtree has a node that only renderSpec() can render */
const isOffline = s => !s.pcm && (!!kinds.get(s.k)?.offline || s.i.some(isOffline));

/* turn a spec into graph nodes; unknown kinds throw, a missing parameter
 * takes the middle of its range */
export function buildSpec(spec) {
  /* samples renderSpec() made for an offline subtree */
  if(spec.pcm) return player(spec.pcm);

  const kind = kinds.get(spec.k);

  if(!kind) throw new Error(`unknown kind '${spec.k}'`);

  const p = Object.fromEntries(defaults(kind).map(([n, d]) => [n, middle(d)]));

  return kind.make({ ...p, ...spec.p }, spec.i.map(buildSpec));
}

/* a polyphonic instrument of a spec: instrumentOf(spec).noteOn(440) */
export const instrumentOf = (spec, o) => B.instrument(() => buildSpec(spec), o);

/* number of nodes in a spec */
export const countNodes = s => 1 + s.i.reduce((n, c) => n + countNodes(c), 0);

/* the spec as one line: adsr(biquad[lowpass 800 q2](osc[saw x1])) */
export function describe(s) {
  const f = v => (typeof v == 'number' ? +v.toPrecision(3) : v);
  const p = Object.values(s.p).map(f).join(' ');

  return s.k + (p ? `[${p}]` : '') + (s.i.length ? `(${s.i.map(describe).join(', ')})` : '');
}

/* every note has an envelope at its root, or it would never end */
function sanitize(spec) {
  return spec.k == 'adsr' ? spec : gene('adsr', { a: 0.01, d: 0.2, s: 0.7, r: 0.3 }, spec);
}

const sample = (d, rng) => (d.t == 'choice' ? rng.pick(d.values) : d.t == 'log' ? (d.snap && rng.chance(0.7) ? rng.pick(d.snap) : rng.log(d.min, d.max)) : rng.range(d.min, d.max));

const randomParams = (k, rng) => Object.fromEntries(defaults(kinds.get(k)).map(([n, d]) => [n, sample(d, rng)]));

/* a kind of the given arity, drawn by weight; `only` lists allowed names */
function pickKind(arity, rng, only) {
  const list = [...kinds].filter(([n, k]) => k.arity == arity && (!only || only.includes(n)));
  let r = rng.next() * list.reduce((s, [, k]) => s + k.weight, 0);

  for(const [n, k] of list) if((r -= k.weight) < 0) return n;

  return list[list.length - 1][0];
}

function grow(depth, rng, only) {
  const roll = rng.next();
  const arity = depth <= 0 || roll < 0.2 ? 0 : roll < 0.75 ? 1 : 2;
  const k = pickKind(arity, rng, only);

  return gene(k, randomParams(k, rng), ...Array.from({ length: arity }, () => grow(depth - 1, rng, only)));
}

/* make a random instrument.
 *
 *   object  o.rng    seeded source from makeRng(), default a fresh one
 *   number  o.depth  tree depth, default 3
 *   array   o.only   kind names to draw from, default all registered
 *
 *   returns  a spec with an envelope at its root */
export function randomSpec({ rng = makeRng(), depth = 3, only } = {}) {
  return sanitize(grow(depth, rng, only));
}

/* every node of a spec with the place it hangs from, to edit it in place */
function entries(spec, parent = null, idx = -1, out = []) {
  out.push({ node: spec, parent, idx });
  spec.i.forEach((c, j) => entries(c, spec, j, out));

  return out;
}

const put = (e, node, root) => (e.parent ? ((e.parent.i[e.idx] = node), root) : node);

function tweak(d, v, rng, strength) {
  if(d.t == 'num') return v;
  if(d.t == 'choice') return rng.chance(0.5) ? rng.pick(d.values) : v;

  const x = d.t == 'log' ? Math.log(v) + rng.gauss() * strength * 0.5 * Math.log(d.max / d.min) : v + rng.gauss() * strength * (d.max - d.min);
  const y = d.t == 'log' ? Math.exp(x) : x;

  return Math.min(d.max, Math.max(d.min, y));
}

/* change a copy of a spec: parameters drift, and sometimes the shape does.
 *
 * each node's parameters move with probability `rate`; with probability
 * `rate` one structural change follows: a kind swap, a new subtree, an
 * effect inserted above a node or a node removed.
 *
 *   object  spec          the instrument, left unchanged
 *   number  o.rate        default 0.25
 *   number  o.strength    size of a parameter step, 0..1, default 0.2
 *   number  o.maxNodes    stop growing past this, default 24
 *   object  o.rng         seeded source
 *
 *   returns  a new spec */
export function mutate(spec, { rate = 0.25, strength = 0.2, maxNodes = 24, rng = makeRng() } = {}) {
  let root = clone(spec);

  for(const { node } of entries(root)) {
    const defs = kinds.get(node.k)?.params ?? {};

    for(const n in defs) if(n in node.p && rng.chance(rate)) node.p[n] = tweak(defs[n], node.p[n], rng, strength);
  }

  if(!rng.chance(rate)) return sanitize(root);

  const all = entries(root);
  const e = rng.pick(all);
  const arity = e.node.i.length;
  const op = rng.next();

  if(op < 0.35) {
    const k = pickKind(arity, rng);

    e.node.k = k;
    e.node.p = randomParams(k, rng);
  } else if(op < 0.6) root = put(e, grow(2, rng), root);
  else if(op < 0.8) {
    if(all.length < maxNodes) {
      const k = pickKind(1, rng);

      root = put(e, gene(k, randomParams(k, rng), e.node), root);
    }
  } else if(arity == 1) root = put(e, e.node.i[0], root);

  return sanitize(root);
}

/* cross two specs: a random subtree of `a` is replaced by one of `b`.
 *
 *   object  a, b         parents, left unchanged
 *   number  o.maxNodes   a child larger than this is a copy of `a`
 *   object  o.rng        seeded source
 *
 *   returns  a new spec */
export function crossover(a, b, { maxNodes = 24, rng = makeRng() } = {}) {
  const root = clone(a);
  const child = clone(rng.pick(entries(clone(b))).node);
  const out = put(rng.pick(entries(root)), child, root);

  return sanitize(countNodes(out) > maxNodes ? clone(a) : out);
}

/* ---------- listening to a spec ---------- */

/* render one note of a spec offline, with a fresh copy of its nodes.
 *
 *   object  spec
 *   number  o.freq  note in Hz, default 220
 *   number  o.dur   seconds rendered, default 1
 *   number  o.hold  seconds the key stays down, default 0.6 * dur
 *
 *   returns  Float32Array of mono samples */
export function renderNote(spec, { freq = 220, dur = 1, hold = dur * 0.6 } = {}) {
  if(isOffline(spec)) throw new TypeError(`${spec.k}: a tree with labsound nodes renders with renderSpec()`);

  const node = buildSpec(spec);

  return render(node, dur, [[0, 'noteOn', freq, 1], [hold, 'noteOff']]);
}

/* the spec with every offline subtree replaced by its samples, ready for
 * renderNote() with the same note options */
export async function prerender(spec, o = {}) {
  if(!isOffline(spec)) return spec;

  const { freq = 220, dur = 1, hold = dur * 0.6 } = o;
  const inputs = await Promise.all(spec.i.map(c => prerender(c, o)));
  const kind = kinds.get(spec.k);

  if(!kind.offline) return { ...spec, i: inputs };

  const length = Math.ceil((dur * config.sr) / config.block - 1e-6) * config.block;
  const sum = inputs.length ? new Float32Array(length) : null;

  for(const c of inputs) renderNote(c, { freq, dur, hold }).forEach((v, i) => (sum[i] += v));

  return { ...spec, i: [], pcm: await kind.offline(spec.p, sum, length, { freq, dur, hold }) };
}

/* renderNote() for any tree, the labsound kinds included */
export const renderSpec = async (spec, o) => renderNote(await prerender(spec, o), o);

/* ---------- measuring a sound ---------- */

const N = 512;

/* tables for the 512-point FFT: bit reversal, twiddles, Hann window */
const rev = new Uint16Array(N);
const cosT = new Float64Array(N / 2);
const sinT = new Float64Array(N / 2);
const hann = new Float64Array(N);

for(let i = 0; i < N; i++) {
  rev[i] = (rev[i >> 1] >> 1) | (i & 1 ? N >> 1 : 0);
  hann[i] = 0.5 - 0.5 * Math.cos((2 * Math.PI * i) / N);
}

for(let k = 0; k < N / 2; k++) {
  cosT[k] = Math.cos((-2 * Math.PI * k) / N);
  sinT[k] = Math.sin((-2 * Math.PI * k) / N);
}

/* in place radix-2 FFT of re/im, length N */
function fft(re, im) {
  for(let i = 0; i < N; i++) {
    const j = rev[i];

    if(i < j) {
      let t = re[i];

      re[i] = re[j];
      re[j] = t;
      t = im[i];
      im[i] = im[j];
      im[j] = t;
    }
  }

  for(let len = 2; len <= N; len <<= 1) {
    const half = len >> 1;
    const step = N / len;

    for(let i = 0; i < N; i += len)
      for(let k = 0, t = 0; k < half; k++, t += step) {
        const a = i + k;
        const b = a + half;
        const tr = re[b] * cosT[t] - im[b] * sinT[t];
        const ti = re[b] * sinT[t] + im[b] * cosT[t];

        re[b] = re[a] - tr;
        im[b] = im[a] - ti;
        re[a] += tr;
        im[a] += ti;
      }
  }
}

/* magnitude spectra of 512-sample Hann frames, no overlap: an array of
 * Float32Array(257) */
export function spectra(pcm) {
  const out = [];

  for(let at = 0; at + N <= Math.max(pcm.length, N); at += N) {
    const re = new Float64Array(N);
    const im = new Float64Array(N);

    for(let i = 0; i < N; i++) re[i] = (pcm[at + i] ?? 0) * hann[i];

    fft(re, im);

    const mag = new Float32Array(N / 2 + 1);

    for(let k = 0; k <= N / 2; k++) mag[k] = Math.sqrt(re[k] * re[k] + im[k] * im[k]);

    out.push(mag);
  }

  return out;
}

/* summary numbers of a sound.
 *
 *   returns  { rms, peak, centroid (Hz), pitch (Hz, zero crossings),
 *              decay (s until the level is under 10% of its peak),
 *              finite (false on NaN or Infinity) } */
export function features(pcm, sr = config.sr) {
  let peak = 0;
  let finite = true;

  for(const v of pcm) {
    if(!Number.isFinite(v)) finite = false;
    else peak = Math.max(peak, Math.abs(v));
  }

  if(!finite) return { rms: 0, peak: Infinity, centroid: 0, pitch: 0, decay: 0, finite };

  let [num, den] = [0, 0];

  for(const m of spectra(pcm))
    for(let k = 0; k <= N / 2; k++) {
      num += ((k * sr) / N) * m[k];
      den += m[k];
    }

  const hop = 512;
  const env = [];

  for(let i = 0; i + hop <= pcm.length; i += hop) env.push(rms(pcm.subarray(i, i + hop)));

  const top = Math.max(...env, 1e-12);
  const at = env.indexOf(top);
  let end = env.length;

  for(let i = at; i < env.length; i++)
    if(env[i] < top * 0.1) {
      end = i;
      break;
    }

  return { rms: rms(pcm), peak, centroid: den ? num / den : 0, pitch: pitch(pcm, sr), decay: ((end - at) * hop) / sr, finite };
}

/* log magnitude spectra of a sound, ready for logDistance() */
export function logSpectra(pcm) {
  return spectra(pcm).map(m => m.map(v => Math.log(1e-4 + v)));
}

/* mean distance between two logSpectra() results, 0 when equal */
export function logDistance(sa, sb) {
  const frames = Math.min(sa.length, sb.length);
  let d = 0;

  for(let f = 0; f < frames; f++) for(let k = 0; k <= N / 2; k++) d += Math.abs(sa[f][k] - sb[f][k]);

  return d / (frames * (N / 2 + 1));
}

/* mean distance between the log spectra of two sounds, 0 when equal */
export const spectralDistance = (a, b) => logDistance(logSpectra(a), logSpectra(b));

/* worst score for a sound that is broken or silent, else null; one cheap pass */
function broken(pcm) {
  let peak = 0;
  let sum = 0;

  for(let i = 0; i < pcm.length; i++) {
    const v = pcm[i];

    if(!(v - v === 0)) return -1e6;

    if(v > peak) peak = v;
    else if(-v > peak) peak = -v;

    sum += v * v;
  }

  return peak > 20 ? -1e6 : Math.sqrt(sum / pcm.length) < 1e-4 ? -1e5 : null;
}

/* fitness for "sound like this recording": higher is better, 0 is a match.
 *
 *   Float32Array  target  the sound to imitate (a renderNote() or a sample)
 *   object        o       passed to renderNote(); give the `freq` and `hold`
 *                         the target was made with, `dur` is its length
 *
 *   returns  function (spec) -> score */
export function fitnessMatch(target, o = {}) {
  const dur = target.length / config.sr;
  const want = logSpectra(target);

  return spec => {
    const pcm = renderNote(spec, { ...o, dur });

    return broken(pcm) ?? -logDistance(logSpectra(pcm), want);
  };
}

/* fitness for "have these properties": higher is better, 0 is a match.
 *
 * ```js
 * fitnessGoal({ centroid: 2500, decay: 0.4, pitch: 220 })
 * ```
 *
 *   object  goal  any of centroid (Hz), decay (s), pitch (Hz), rms
 *   object  o     passed to renderNote()
 *
 *   returns  function (spec) -> score: minus the log distance to the goal */
export function fitnessGoal(goal, o = {}) {
  return spec => {
    const pcm = renderNote(spec, o);
    const bad = broken(pcm);

    if(bad !== null) return bad;

    const f = features(pcm);
    let d = 0;

    for(const k in goal) d += Math.abs(Math.log((f[k] + 1e-3) / (goal[k] + 1e-3)));

    return -d;
  };
}

/* ---------- selection ---------- */

/* population of specs: breed by score or by your own ratings.
 *
 * ```js
 * const pop = new Population({ size: 16, rng: makeRng(1) });
 * await pop.run(fitnessGoal({ centroid: 2000 }), 20);   // automatic
 * pop.rate(3, 5); pop.next();                  // by ear, see audition()
 * pop.best().spec
 * ```
 *
 *   number  size           individuals, default 16
 *   number  depth          size of the random starting specs, default 3
 *   number  elite          best kept unchanged each generation, default 2
 *   number  immigrants     random newcomers each generation, default 1
 *   number  mutationRate   see mutate(), default 0.3
 *   number  crossoverRate  chance a child has two parents, default 0.7
 *   array   seeds          specs placed in the first generation
 *   object  rng            seeded source
 *
 * individuals are { spec, fitness } (fitness null until scored);
 * `generation` counts calls to next(). */
export class Population {
  constructor({ size = 16, depth = 3, elite = 2, immigrants = 1, mutationRate = 0.3, crossoverRate = 0.7, maxNodes = 24, seeds = [], rng = makeRng() } = {}) {
    Object.assign(this, { size, depth, elite, immigrants, mutationRate, crossoverRate, maxNodes, rng, generation: 0 });

    this.individuals = [...seeds.map(s => sanitize(clone(s))), ...Array.from({ length: Math.max(0, size - seeds.length) }, () => randomSpec({ rng, depth }))].map(spec => ({ spec, fitness: null }));
  }

  /* score every unscored individual with fn(spec, index), which may be async */
  async evaluate(fn) {
    for(const [i, x] of this.individuals.entries()) if(x.fitness === null) x.fitness = await fn(x.spec, i);

    return this;
  }

  /* give individual i a score yourself (by ear) */
  rate(i, score) {
    this.individuals[i].fitness = score;

    return this;
  }

  /* one line per individual: index, score and the instrument as text */
  table() {
    return this.individuals.map((x, i) => `${String(i).padStart(2)}  ${x.fitness === null ? '   -  ' : x.fitness.toFixed(2).padStart(6)}  ${describe(x.spec)}`).join('\n');
  }

  /* the highest scored individual */
  best() {
    return this.individuals.reduce((a, b) => ((b.fitness ?? -Infinity) > (a.fitness ?? -Infinity) ? b : a));
  }

  tournament(k = 3) {
    let w = this.rng.pick(this.individuals);

    for(let i = 1; i < k; i++) {
      const c = this.rng.pick(this.individuals);

      if((c.fitness ?? -Infinity) > (w.fitness ?? -Infinity)) w = c;
    }

    return w.spec;
  }

  /* breed the next generation from the scores; unscored count as worst */
  next() {
    if(this.individuals.every(x => x.fitness === null)) throw new Error('score some individuals first: evaluate(fn) or rate(i, score)');

    const { rng } = this;
    const sorted = [...this.individuals].sort((a, b) => (b.fitness ?? -Infinity) - (a.fitness ?? -Infinity));
    const keep = sorted.slice(0, this.elite).map(x => ({ spec: clone(x.spec), fitness: x.fitness }));
    const o = { rng, maxNodes: this.maxNodes };
    const kids = [];

    for(let i = 0; i < this.immigrants && keep.length + kids.length < this.size; i++) kids.push({ spec: randomSpec({ rng, depth: this.depth }), fitness: null });

    while(keep.length + kids.length < this.size) {
      const a = this.tournament();
      const child = rng.chance(this.crossoverRate) ? crossover(a, this.tournament(), o) : clone(a);

      kids.push({ spec: mutate(child, { ...o, rate: this.mutationRate }), fitness: null });
    }

    this.individuals = [...keep, ...kids];
    this.generation++;

    return this;
  }

  /* evolve automatically.
   *
   *   function  fn           fitness, (spec, index) -> score
   *   number    generations  how many times to breed, default 10
   *   function  onGen        (population, generation) after each scoring;
   *                          return false to stop
   *
   *   returns  the population, scored */
  async run(fn, generations = 10, onGen) {
    for(let g = 0; ; g++) {
      await this.evaluate(fn);

      if(onGen?.(this, g) === false || g >= generations) return this;

      this.next();
    }
  }
}
