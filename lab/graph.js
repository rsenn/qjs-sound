/*
 * graph.js - one pull graph for blocks from stk, sndobj and plain JS.
 *
 * every node renders `config.block` mono samples per pull and sums its
 * inputs; pure JS, so it runs on qjsm and in a browser.
 */

/* the rate and block size every node of every module is built for */
export const config = { sr: 48000, block: 256 };

/* pull counter: a node renders once per pull, whatever its fan-out */
let clock = 0;

/* a graph node: `process(x, y)` fills y from the summed input x (or null)
 *
 * subclass it, or assign `node.process` for a one-off block; feedback is
 * safe, a node reached again in one pull returns its previous output */
export class Node {
  constructor(kind, p = {}) {
    this.kind = kind;
    this.inputs = [];
    this.p = { ...p };
    this.out = new Float32Array(config.block);
    this.sum = null;
    this.stamp = -1;
  }

  /* connect to dst: osc().to(gain()) returns the gain */
  to(dst) {
    dst.inputs.push(this);

    return dst;
  }

  /* add sources to this node's inputs and return the node */
  from(...srcs) {
    this.inputs.push(...srcs);

    return this;
  }

  /* output of pull number n, rendered once */
  pull(n) {
    if(this.stamp != n) {
      this.stamp = n;
      this.process(this.mixIn(n), this.out);
    }

    return this.out;
  }

  /* the sum of the inputs for pull n, or null without inputs */
  mixIn(n) {
    const { inputs } = this;

    if(!inputs.length) return null;
    if(inputs.length == 1) return inputs[0].pull(n);

    const s = (this.sum ??= new Float32Array(config.block));

    s.fill(0);

    for(const i of inputs) {
      const o = i.pull(n);

      for(let j = 0; j < s.length; j++) s[j] += o[j];
    }

    return s;
  }

  /* default block: pass the input on, silence without one */
  process(x, y) {
    if(x) y.set(x);
    else y.fill(0);
  }

  /* change a parameter while it runs: n.set('freq', 440) */
  set(k, v) {
    this.p[k] = v;

    return this;
  }

  /* start / stop a note on this node and everything feeding it */
  noteOn(freq, amp = 1) {
    this.walk(n => n.on?.(freq, amp));
  }

  noteOff() {
    this.walk(n => n.off?.());
  }

  /* visit this node and its upstream nodes once each */
  walk(fn, seen = new Set()) {
    if(seen.has(this)) return;

    seen.add(this);
    fn(this);

    for(const i of this.inputs) i.walk(fn, seen);
  }
}

/* connect nodes in a row, first to last, and return the last */
export function chain(...nodes) {
  return nodes.reduce((a, b) => a.to(b));
}

/* run the next block of node and return it (a view, copy it to keep it) */
export const tick = node => node.pull(clock++);

/* render a node offline.
 *
 * ```js
 * render(inst, 2, [[0, 'noteOn', 261.6], [1, 'noteOff']]);
 * ```
 *
 *   Node     node     the output node
 *   number   seconds  length, rounded up to whole blocks
 *   array    events   [time, 'method', ...args] calls node[method](...args)
 *                     at the first block starting at or after `time`;
 *                     [time, fn] calls fn(node)
 *
 *   returns  Float32Array of mono samples */
export function render(node, seconds, events = []) {
  const { sr, block } = config;
  const blocks = Math.ceil((seconds * sr) / block - 1e-6);
  const ev = [...events].sort((a, b) => a[0] - b[0]);
  const out = new Float32Array(blocks * block);
  let e = 0;

  for(let b = 0; b < blocks; b++) {
    while(e < ev.length && ev[e][0] <= (b * block) / sr) {
      const [, m, ...args] = ev[e++];

      if(typeof m == 'function') m(node);
      else node[m](...args);
    }

    out.set(tick(node), b * block);
  }

  return out;
}

/* root mean square of samples */
export function rms(a) {
  let s = 0;

  for(const v of a) s += v * v;

  return Math.sqrt(s / a.length);
}

/* pitch in Hz from rising zero crossings */
export function pitch(a, sr = config.sr) {
  let n = 0;

  for(let i = 1; i < a.length; i++) if(a[i - 1] <= 0 && a[i] > 0) n++;

  return n / (a.length / sr);
}
