/*
 * sweep.js - render one note per value of a parameter and measure it.
 *
 * Pure functions over specs (see evolve.js): the shell and scripts share
 * them, nothing is printed here except by `table()` returning text.
 */
import { renderNote, features } from './evolve.js';
import { config } from './graph.js';

/* the values of a sweep: range(100, 1000, 4) is [100, 400, 700, 1000],
 * range(100, 1000, 3, true) is [100, 316, 1000] (geometric) */
export function range(from, to, steps = 9, log = false) {
  if(steps < 2) return [from];

  return Array.from({ length: steps }, (_, i) => {
    const t = i / (steps - 1);

    return log ? from * (to / from) ** t : from + (to - from) * t;
  });
}

/* sweep a spec-producing function over values.
 *
 * ```js
 * sweep(v => gene('biquad', { freq: v }, gene('noise')), range(200, 4000, 5, true))
 * ```
 *
 *   function  make    value -> spec
 *   array     values  see range()
 *   number    o.freq  note in Hz, default 220
 *   number    o.dur   seconds, default 0.5
 *   number    o.hold  seconds the key is down, default 0.6 * dur
 *
 *   returns  [{ value, pcm, rms, peak, centroid, pitch, decay, finite }] */
export function sweep(make, values, { freq = 220, dur = 0.5, hold } = {}) {
  return values.map(value => {
    const pcm = renderNote(make(value), { freq, dur, hold });

    return { value, pcm, ...features(pcm) };
  });
}

/* the rows as aligned text, one line each */
export function table(rows, name = 'value') {
  const f = (v, w) => (Number.isFinite(v) ? +v.toPrecision(4) : String(v)).toString().padStart(w);
  const head = `${name.padStart(10)} ${'rms'.padStart(8)} ${'peak'.padStart(8)} ${'centroid'.padStart(9)} ${'pitch'.padStart(8)} ${'decay'.padStart(7)}`;

  return [head, ...rows.map(r => `${f(r.value, 10)} ${f(r.rms, 8)} ${f(r.peak, 8)} ${f(r.centroid, 9)} ${f(r.pitch, 8)} ${f(r.decay, 7)}`)].join('\n');
}

/* all rows' sounds one after another with `gap` seconds of silence, to
 * listen to or write as one file */
export function concat(rows, gap = 0.1) {
  const g = Math.round(gap * config.sr);
  const out = new Float32Array(rows.reduce((n, r) => n + r.pcm.length + g, 0));
  let at = 0;

  for(const r of rows) {
    out.set(r.pcm, at);
    at += r.pcm.length + g;
  }

  return out;
}
