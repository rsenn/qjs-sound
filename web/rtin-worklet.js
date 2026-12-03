// AudioWorklet that fills the SharedArrayBuffer ring RtWvIn (wasm/shims) reads.
//
// Ring: see wasm/shims/qjs-audio-lib.js. The page creates it with 2 channels; a mono input is written to both.
// A full ring drops the new block and counts it in header [4] (overruns): the reader is not keeping up.
class RtIn extends AudioWorkletProcessor {
  constructor(options) {
    super();
    const sab = options.processorOptions.ring;
    this.h = new Int32Array(sab, 0, 16);
    this.f = new Float32Array(sab, 64);
  }

  process(inputs) {
    const h = this.h, inp = inputs[0], n = 128;
    if(!inp || !inp.length) return true;

    const ch = h[2], cap = h[3];
    const w = Atomics.load(h, 0), r = Atomics.load(h, 1);

    if(cap - (w - r) < n) {
      Atomics.add(h, 4, 1);
      return true;
    }

    for(let i = 0; i < n; i++) {
      const o = ((w + i) & (cap - 1)) * ch;
      for(let c = 0; c < ch; c++) this.f[o + c] = inp[Math.min(c, inp.length - 1)][i];
    }

    Atomics.store(h, 0, w + n);
    Atomics.add(h, 5, n);
    Atomics.notify(h, 0);
    return true;
  }
}

registerProcessor('rtin', RtIn);
