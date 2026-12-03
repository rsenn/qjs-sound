// JS side of the RtWvOut shim: pushes frames into the SharedArrayBuffer ring the page's AudioWorklet drains.
//
// The page puts { sab } in globalThis.__qjsAudio before the module starts (web/examples.html, web/qjs-worker.js).
// Ring: Int32 header (16 ints), then capacity*channels Float32, interleaved:
//   [0] write frames  [1] read frames  [2] channels  [3] capacity frames  [4] underruns  [5] consumed frames
//   [6] stop flag     [7] started      [8] AudioContext sample rate (set by the page)
// Counters grow without bound and wrap as int32 (13 h at 44.1 kHz); capacity is a power of two.
//
// qjs_audio_open(channels, rate)  0 ok, -1 no ring, -2 channel count differs, -3 rate differs from the context
// qjs_audio_push(ptr, frames)     0 ok, -1 stop requested; blocks (Atomics.wait) while the ring is full
//
// Input (RtWvIn): a second ring of the same layout in globalThis.__qjsAudioIn, written by web/rtin-worklet.js
// ([0] write frames, [1] read frames, [4] overruns, [5] captured frames), read here:
// qjs_audio_in_open(rate)               0 ok, -1 no input ring, -3 rate differs from the context
// qjs_audio_in_read(ptr, frames, nCh)   0 ok, -1 stop requested; blocks until `frames` frames are there; the ring's
//                                       channels map to nCh (extra ones dropped, missing ones repeat the last)
// qjs_audio_in_flush()                  drops what was captured before the call (a stream starts at "now")
mergeInto(LibraryManager.library, {
  qjs_audio_open__sig: 'iii',
  qjs_audio_push__sig: 'iii',
  qjs_audio_in_open__sig: 'ii',
  qjs_audio_in_read__sig: 'iiii',
  qjs_audio_in_flush__sig: 'v',

  qjs_audio_open: (channels, rate) => {
    const a = globalThis.__qjsAudio;
    if(!a || !a.sab) return -1;

    const h = new Int32Array(a.sab, 0, 16);
    if(h[8] && h[8] != rate) return -3;
    if(Atomics.load(h, 2) && Atomics.load(h, 2) != channels) return -2;

    Atomics.store(h, 2, channels);
    a.h = h;
    a.f = new Float32Array(a.sab, 64);
    return 0;
  },

  qjs_audio_push: (ptr, frames) => {
    const { h, f } = globalThis.__qjsAudio;
    const cap = h[3], ch = h[2];
    let done = 0;

    while(done < frames) {
      if(Atomics.load(h, 6)) return -1;

      const w = Atomics.load(h, 0), r = Atomics.load(h, 1);
      const free = cap - (w - r);

      if(free <= 0) {
        Atomics.wait(h, 1, r, 50);
        continue;
      }

      let n = Math.min(free, frames - done);
      let pos = w & (cap - 1);

      for(let left = n; left > 0;) {
        const chunk = Math.min(left, cap - pos);
        const src = (ptr >> 2) + (done + n - left) * ch;
        f.set(HEAPF32.subarray(src, src + chunk * ch), pos * ch);
        left -= chunk;
        pos = (pos + chunk) & (cap - 1);
      }

      Atomics.store(h, 0, w + n);
      done += n;
    }
    return 0;
  },

  qjs_audio_in_open: (rate) => {
    const a = globalThis.__qjsAudioIn;
    if(!a || !a.sab) return -1;

    const h = new Int32Array(a.sab, 0, 16);
    if(h[8] && h[8] != rate) return -3;

    a.h = h;
    a.f = new Float32Array(a.sab, 64);
    return 0;
  },

  qjs_audio_in_flush: () => {
    const { h } = globalThis.__qjsAudioIn;
    Atomics.store(h, 1, Atomics.load(h, 0));
  },

  qjs_audio_in_read: (ptr, frames, nCh) => {
    const { h, f } = globalThis.__qjsAudioIn;
    const cap = h[3], ch = h[2];
    let done = 0;

    while(done < frames) {
      if(globalThis.__qjsAudio && globalThis.__qjsAudio.h && Atomics.load(globalThis.__qjsAudio.h, 6)) return -1;
      if(Atomics.load(h, 6)) return -1;

      const w = Atomics.load(h, 0), r = Atomics.load(h, 1);
      const avail = w - r;

      if(avail <= 0) {
        Atomics.wait(h, 0, w, 50);
        continue;
      }

      const n = Math.min(avail, frames - done);
      for(let i = 0; i < n; i++) {
        const o = ((r + i) & (cap - 1)) * ch, d = (ptr >> 2) + (done + i) * nCh;
        for(let c = 0; c < nCh; c++) HEAPF32[d + c] = f[o + Math.min(c, ch - 1)];
      }

      Atomics.store(h, 1, r + n);
      done += n;
    }
    return 0;
  }
});
