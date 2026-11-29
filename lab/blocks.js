/*
 * blocks.js - graph nodes written in plain JS, so a browser (without the
 * stk and sndobj modules) can build instruments too.
 *
 * Source nodes follow the note's pitch: noteOn(freq) sets their frequency
 * to `freq * ratio`; pass `track: false` to keep a fixed one.
 */
import { Node, config } from './graph.js';

const TAU = Math.PI * 2;

/* oscillator, naive (aliases at high pitch); an input is frequency
 * modulation in Hz times `fm`: osc({ freq: 200 }).from(modulator)
 *
 * osc({ type: 'sine'|'saw'|'square'|'triangle', freq, amp, fm, ratio }) */
export function osc(p = {}) {
  const n = new Node('osc', { type: 'sine', freq: 440, amp: 1, fm: 1, ratio: 1, track: true, ...p });
  let phase = 0;

  n.on = f => {
    if(n.p.track) n.p.freq = f * n.p.ratio;
  };

  n.process = (x, y) => {
    const { type, freq, amp, fm } = n.p;
    const dt = 1 / config.sr;

    for(let i = 0; i < y.length; i++) {
      const t = phase - Math.floor(phase);

      y[i] = amp * (type == 'saw' ? 2 * t - 1 : type == 'square' ? (t < 0.5 ? 1 : -1) : type == 'triangle' ? 4 * Math.abs(t - 0.5) - 1 : Math.sin(TAU * t));
      phase += (freq + (x ? x[i] * fm : 0)) * dt;
    }

    phase -= Math.floor(phase);
  };

  return n;
}

/* white noise: noise({ amp }) */
export function noise(p = {}) {
  const n = new Node('noise', { amp: 1, ...p });

  n.process = (x, y) => {
    for(let i = 0; i < y.length; i++) y[i] = (Math.random() * 2 - 1) * n.p.amp;
  };

  return n;
}

/* level control: gain({ gain }) multiplies the input by `gain` (linear) */
export function gain(p = {}) {
  const n = new Node('gain', { gain: 1, ...p });

  n.process = (x, y) => {
    for(let i = 0; i < y.length; i++) y[i] = x ? x[i] * n.p.gain : 0;
  };

  return n;
}

/* soft clipper: shape({ drive }) is tanh(drive * x), drive above 1 distorts */
export function shape(p = {}) {
  const n = new Node('shape', { drive: 2, ...p });

  n.process = (x, y) => {
    for(let i = 0; i < y.length; i++) y[i] = x ? Math.tanh(x[i] * n.p.drive) : 0;
  };

  return n;
}

/* ring modulator: multiplies the first input by the second,
 * which is how an envelope generator from stk acts as an amplifier */
export function mul(a, b) {
  const n = new Node('mul').from(a, b);

  n.process = (x, y) => {
    const s = n.inputs[0].out;
    const t = n.inputs[1].out;

    for(let i = 0; i < y.length; i++) y[i] = s[i] * t[i];
  };

  n.mixIn = k => {
    n.inputs[0].pull(k);
    n.inputs[1].pull(k);

    return null;
  };

  return n;
}

/* attack/decay/sustain/release envelope; it multiplies its input, and
 * is the envelope itself without one. Times in seconds, `sustain` a level.
 *
 * adsr({ a, d, s, r }) gates on noteOn and releases on noteOff */
export function adsr(p = {}) {
  const n = new Node('adsr', { a: 0.01, d: 0.1, s: 0.7, r: 0.3, ...p });
  let level = 0;
  let stage = 'idle';

  n.on = () => (stage = 'attack');
  n.off = () => {
    if(stage != 'idle') stage = 'release';
  };

  n.process = (x, y) => {
    const { a, d, s, r } = n.p;
    const dt = 1 / config.sr;

    for(let i = 0; i < y.length; i++) {
      if(stage == 'attack') {
        level += dt / a;
        if(level >= 1) [level, stage] = [1, 'decay'];
      } else if(stage == 'decay') {
        level -= (dt / d) * (1 - s);
        if(level <= s) [level, stage] = [s, 'sustain'];
      } else if(stage == 'release') {
        level -= (dt / r) * Math.max(level, 0.001);
        if(level <= 0.0001) [level, stage] = [0, 'idle'];
      }

      y[i] = x ? x[i] * level : level;
    }
  };

  n.active = () => stage != 'idle';

  return n;
}

/* RBJ biquad: biquad({ type: 'lowpass'|'highpass'|'bandpass', freq, q }) */
export function biquad(p = {}) {
  const n = new Node('biquad', { type: 'lowpass', freq: 1000, q: 0.707, ...p });
  let x1 = 0;
  let x2 = 0;
  let y1 = 0;
  let y2 = 0;

  n.process = (x, y) => {
    const { type, freq, q } = n.p;
    const w = (TAU * freq) / config.sr;
    const al = Math.sin(w) / (2 * q);
    const c = Math.cos(w);
    const hp = type == 'highpass';
    const bp = type == 'bandpass';
    const b0 = hp ? (1 + c) / 2 : bp ? al : (1 - c) / 2;
    const b1 = hp ? -(1 + c) : bp ? 0 : 1 - c;
    const b2 = hp ? b0 : bp ? -al : b0;
    const a0 = 1 + al;

    for(let i = 0; i < y.length; i++) {
      const v = x ? x[i] : 0;
      const o = (b0 * v + b1 * x1 + b2 * x2 - -2 * c * y1 - (1 - al) * y2) / a0;

      x2 = x1;
      x1 = v;
      y2 = y1;
      y1 = o;
      y[i] = o;
    }
  };

  return n;
}

/* feedback delay: delay({ time, feedback, mix }) with `time` in seconds */
export function delay(p = {}) {
  const n = new Node('delay', { time: 0.25, feedback: 0.4, mix: 0.5, ...p });
  const line = new Float32Array(Math.ceil(config.sr * 4));
  let w = 0;

  n.process = (x, y) => {
    const { time, feedback, mix } = n.p;
    const d = Math.min(line.length - 1, Math.max(1, Math.round(time * config.sr)));

    for(let i = 0; i < y.length; i++) {
      const v = x ? x[i] : 0;
      const wet = line[(w - d + line.length) % line.length];

      line[w] = v + wet * feedback;
      w = (w + 1) % line.length;
      y[i] = v * (1 - mix) + wet * mix;
    }
  };

  return n;
}

/* polyphonic instrument: `voices` copies of a graph, round robin.
 *
 * ```js
 * const voice = () => chain(osc({ type: 'saw' }), adsr());
 * const inst = instrument(voice, { voices: 4 });
 * inst.noteOn(440);   // a free voice starts, its osc follows 440 Hz
 * inst.noteOff(440);  // releases the voice playing 440 Hz, or all
 * ```
 *
 *   function  build   returns the output node of one voice
 *   number    voices  how many voices, default 8 */
export function instrument(build, { voices = 8 } = {}) {
  const n = new Node('instrument');
  const v = Array.from({ length: voices }, () => ({ node: build(), key: null }));
  let next = 0;

  n.voices = v;
  n.inputs = v.map(x => x.node);

  n.noteOn = (f, a = 1) => {
    const x = v[next++ % v.length];

    x.key = f;
    x.node.noteOn(f, a);
  };

  n.noteOff = f => {
    for(const x of v)
      if(f === undefined || x.key === f) {
        x.node.noteOff();
        x.key = null;
      }
  };

  /* a note sent through an outer chain allocates one voice, not all of them */
  n.on = n.noteOn;
  n.off = () => n.noteOff();
  n.walk = (fn, seen = new Set()) => {
    if(!seen.has(n)) {
      seen.add(n);
      fn(n);
    }
  };

  return n;
}
