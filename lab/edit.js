/*
 * edit.js - cut, join and layer mono buffers (pure JS, any runtime).
 *
 * Every function returns a new Float32Array and leaves its inputs alone.
 */
import { config } from './graph.js';
import { range } from './io.js';

/* the part of a buffer that from/to/dur select, in seconds.
 *
 *   returns  Float32Array
 *   throws   Error for a negative time, an empty range or both ends */
export function cut(data, times) {
  const { start, count } = range(times, data.length, config.sr);

  return data.slice(start, start + count);
}

/* buffers end to end, `gap` seconds of silence between them */
export function concat(list, { gap = 0 } = {}) {
  if(!(typeof gap == 'number' && gap >= 0)) throw new Error(`gap must be a time in seconds, got '${gap}'`);

  const space = Math.round(gap * config.sr);
  const out = new Float32Array(list.reduce((n, d) => n + d.length, space * (list.length - 1)));
  let at = 0;

  for(const d of list) {
    out.set(d, at);
    at += d.length + space;
  }

  return out;
}

/* one value per input: 2, or "1,0.5" with as many values as inputs */
function each(value, count, name, fallback) {
  const list = String(value ?? fallback)
    .split(',')
    .map(v => (v.trim() === '' ? NaN : +v));

  if(!list.every(Number.isFinite)) throw new Error(`${name} must be a number or a list like 1,0.5, got '${value}'`);
  if(list.length != 1 && list.length != count) throw new Error(`${name} has ${list.length} values for ${count} buffers`);

  return i => list[list.length == 1 ? 0 : i];
}

/* the sum of buffers; levels are not limited.
 *
 *   Array          list  Float32Array buffers
 *   number|string  gain  factor per buffer, default 1
 *   number|string  at    start per buffer in seconds, default 0
 *
 *   returns  Float32Array, as long as the last one to end
 *   throws   Error for a bad value or a list of the wrong length */
export function mix(list, { gain, at } = {}) {
  const gainOf = each(gain, list.length, 'gain', 1);
  const startOf = each(at, list.length, 'at', 0);
  const starts = list.map((d, i) => {
    if(startOf(i) < 0) throw new Error(`at must not be negative, got '${at}'`);

    return Math.round(startOf(i) * config.sr);
  });
  const out = new Float32Array(list.reduce((n, d, i) => Math.max(n, starts[i] + d.length), 0));

  list.forEach((d, i) => {
    const g = gainOf(i);

    for(let k = 0; k < d.length; k++) out[starts[i] + k] += d[k] * g;
  });

  return out;
}
