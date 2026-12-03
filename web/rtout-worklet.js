// AudioWorklet that drains the SharedArrayBuffer ring RtWvOut (wasm/shims) fills.
//
// Ring: see wasm/shims/qjs-audio-lib.js (16 int header, then capacity*channels Float32, interleaved).
// Playback starts when half the ring is full (the writer blocks when it is full), so the first
// blocks do not count as underruns.
class RtOut extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const sab = options.processorOptions.ring;
    this.h = new Int32Array(sab, 0, 16);
    this.f = new Float32Array(sab, 64);
  }

  process(inputs, outputs) {
    const h = this.h, out = outputs[0], n = out[0].length;
    const ch = Atomics.load(h, 2), cap = h[3];
    if(!ch) return true;

    const w = Atomics.load(h, 0), r = Atomics.load(h, 1);
    const avail = w - r;

    if(!h[7]) {
      if(avail < cap >> 1) return true;
      h[7] = 1;
    }

    if(avail < n) {
      Atomics.add(h, 4, 1);
      return true;
    }

    for(let i = 0; i < n; i++) {
      const o = ((r + i) & (cap - 1)) * ch;
      for(let c = 0; c < out.length; c++) out[c][i] = this.f[o + Math.min(c, ch - 1)];
    }

    Atomics.store(h, 1, r + n);
    Atomics.add(h, 5, n);
    Atomics.notify(h, 1);
    return true;
  }
}

registerProcessor('rtout', RtOut);
