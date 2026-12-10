# Audio worklets

The browser side of qjs-sound has three AudioWorklet pieces, all in `web/`:

| Worklet | Processor name | Role |
|---|---|---|
| `web/worklet.js` | `qjs-sound` | Runs a small standalone DSP wasm (`qjs-sound-web.wasm`) directly in the audio thread |
| `web/rtout-worklet.js` | `rtout` | Drains the SharedArrayBuffer ring that the wasm's `RtWvOut` shim fills (playback) |
| `web/rtin-worklet.js` | `rtin` | Fills the SharedArrayBuffer ring the wasm's `RtWvIn` shim reads (capture) |

The first one is a self-contained DSP node in a WebAudio graph; the latter two are
the device bridge that lets the full `em-sound.js` wasm build (QuickJS + stk + sndobj
running in a Worker, `web/qjs-worker.js`) do real-time audio.

## `qjs-sound` — DSP wasm in the worklet (`web/worklet.js`)

`web/build.sh` compiles `web/qjs-sound-web.cpp` with selected STK sources
(BiQuad, Plucked, Noise, delays, …) and SndObj sources (SndObj, Filter, Reson) into
a **standalone wasm** (`-sSTANDALONE_WASM --no-entry`): no JS loader, no device I/O,
plain `extern "C"` block-wise exports. There is no QuickJS in it — it is just the
C++ units behind a C ABI, one call per 128-frame block, never per sample.

Exports (in `qjs-sound-web.cpp`, every call takes its object as a handle so several
instances coexist):

- `stk_set_sample_rate(sr)` — sets `stk::Stk::sampleRate`
- `stk_block_new(n)` / `stk_block_free` — an `StkBlock` (an `StkFrames`, n frames, 1 ch)
- `stk_biquad_new(freq, radius)` / `_free` / `_set` / `stk_biquad_process(f, block, in, out, n)`
- `stk_plucked_new(lowest)` / `_free` / `stk_plucked_note_on(p, freq, amp)` / `stk_plucked_process(p, block, out, n)`
- `snd_reson_new(freq, bw, vecsize, sr)` / `_free` / `_set` / `snd_reson_process(r, in, out, n)`
- `qsw_alloc(bytes)` / `qsw_free` — heap in wasm linear memory

`worklet.js` wraps one such module in a single processor class with three kinds:

```js
new AudioWorkletNode(ctx, 'qjs-sound', {
  numberOfInputs: 1, outputChannelCount: [1],
  processorOptions: { wasm: <WebAssembly.Module>, kind: 'biquad'|'reson'|'plucked', freq, q }
});
node.port.postMessage({ set: { freq, q } });          // retune
node.port.postMessage({ noteOn: { freq, amp } });     // pluck, kind 'plucked'
```

Mechanics:

- The compiled `WebAssembly.Module` arrives in `processorOptions.wasm`; it is
  instantiated with `env`/`wasi_snapshot_preview1` bound to a proxy no-op
  (the standalone build imports a few unused WASI functions), then `_initialize()` is called.
- Input and output blocks of 128 float frames **live in wasm memory**, allocated once
  with `qsw_alloc`; `process()` builds fresh `Float32Array` views over `x.memory.buffer`
  each call because the memory may have grown.
- `biquad`/`reson` copy `inputs[0][0]` into the wasm input block, call one
  `_process` export, then copy the output block to every output channel (the node is
  mono-DSP, fanned out to all channels). `plucked` is a source: it ignores inputs and
  fills the output block from the Plucked unit.
- `web/index.html` wires it up: `OscillatorNode → AudioWorkletNode('qjs-sound') →
  GainNode → destination`, the module fetched with
  `WebAssembly.compileStreaming(fetch('qjs-sound-web.wasm'))` and added via
  `ctx.audioWorklet.addModule('worklet.js')`.
- `web/test.mjs` runs the same processor class under node (no browser): it fakes
  `AudioWorkletProcessor`/`registerProcessor`, drives `process()` by hand with a
  1000 Hz sine, checks biquad/reson pass their resonance and attenuate 4 kHz, checks
  a plucked string decays, and prints µs per 128-frame block against the real-time
  budget.

## The device ring: `rtout` / `rtin` (`web/rtout-worklet.js`, `web/rtin-worklet.js`)

The full `em-sound.js` wasm build cannot touch the microphone or speakers; device I/O
is bridged with a **SharedArrayBuffer ring** created by the page, shared with a Worker
and with one AudioWorklet:

```
Worker (qjs-worker.js, runs em-sound.js: QuickJS + stk + sndobj)
   RtWvOut.tick() → qjs_audio_push → [SAB ring] → AudioWorkletNode('rtout') → speakers
   RtWvIn.tick()  ← qjs_audio_in_read ← [SAB ring] ← AudioWorkletNode('rtin') ← mic
```

### Ring layout (`wasm/shims/qjs-audio-lib.js`)

One `SharedArrayBuffer`, laid out as:

- bytes 0–63: **Int32 header, 16 slots**:
  `[0]` write frames, `[1]` read frames, `[2]` channels, `[3]` capacity (frames, power of two),
  `[4]` underruns (rtout) / overruns (rtin), `[5]` consumed/captured frames,
  `[6]` stop flag, `[7]` started, `[8]` AudioContext sample rate (set by the page)
- byte 64 on: `capacity * channels` Float32, **interleaved**.

Counters grow without bound and wrap as int32 (at 44.1 kHz the write pointer wraps
after ~13 h); all accesses go through `Atomics` so the ring is lock-free between the
worker and the audio thread.

### The wasm side (`qjs-audio-lib.js` + `RtWvOut.cpp` / `RtWvIn.cpp`)

The page puts `{ sab }` in `globalThis.__qjsAudio` (input ring in
`globalThis.__qjsAudioIn`) **before** the module starts; `web/qjs-worker.js` does
this after receiving the SABs from the page.

- `qjs_audio_open(channels, rate)` → 0 ok, -1 no ring, -2 channel count differs,
  -3 rate differs from the context.
- `qjs_audio_push(ptr, frames)` → writes into the ring; **blocks with
  `Atomics.wait` while the ring is full** (same backpressure the native RtWvOut
  gives RtAudio). Returns -1 when the stop flag is set.
- `qjs_audio_in_open(rate)`, `qjs_audio_in_read(ptr, frames, nCh)` (blocks until the
  frames are there; the ring's channels map to `nCh`: extras dropped, missing ones
  repeat the last), `qjs_audio_in_flush()`.

`RtWvOut.cpp` / `RtWvIn.cpp` replace the native method bodies (same class, same
layout as the real `RtWvOut.h`/`RtWvIn.h`, so `sizeof` and members match what
`quickjs-stk.cpp` was compiled against): `RtWvOut::tick()` clips and pushes frames
into the ring; `RtWvIn::tick()` reads a block, waits while the ring is empty, and
delivers frames like the native version.

### The worklet side

- **`rtout`** drains the output ring into `outputs[0]`. Playback **starts when half
  the ring is full** (header slot 7; the writer blocks when it is full), so the first
  blocks never count as underruns. Shortfalls increment the underrun counter `[4]`.
- **`rtin`** captures `inputs[0]` into the input ring; a mono input is written to
  both channels. When the ring is full the new block is dropped and counted in the
  overrun counter `[4]` — the reader is not keeping up.

Both are constructed with `processorOptions.ring` (the SAB), one node per ring:

```js
const ring = new SharedArrayBuffer(64 + RING_FRAMES * 2 * 4); // examples.html: RING_FRAMES = 32768
new AudioWorkletNode(ctx, 'rtout', { outputChannelCount: [2], processorOptions: { ring } });
new AudioWorkletNode(ctx, 'rtin',  { numberOfOutputs: 0,     processorOptions: { ring: ringIn } });
```

### `web/examples.html`

Runs the unmodified `examples/` scripts (e.g. `rtwvout-test.js`, `rtwvin-test.js`) in
the `qjs-worker.js` Worker:

- creates the output ring (2 channels, 44100 Hz header) and the `rtout` node, plus
  an input ring + `rtin` node when "microphone" is selected (otherwise a 440 Hz
  `OscillatorNode` feeds the input ring directly);
- posts the script source, picked files and the SABs to the worker, which runs the
  script through QuickJS-wasm;
- the Worker's blocking loops (`RtWvOut.tick()` waiting on a full ring, `os.sleep`)
  work unchanged because `Atomics.wait` in the Worker is what paces the run;
- watches the underrun counter and decodes/output any wav files the script wrote.

## Related but not a worklet

- `em-sound-worklet.js` (the `-worklet` variant in `wasm/CMakeLists.txt`,
  `ENVIRONMENT=web,worker,shell`): a build of the **same** em-sound module shaped for
  a worklet global scope — the host is expected to hand it the bytes as
  `Module.wasmBinary` (no fetch in a worklet). The tree's own live-audio path uses
  the Worker + SAB-ring design above instead.
- `lab/` (`lab/web-modules.js` over `build/wasm/em-sound.js`) runs stk/sndobj as
  graph nodes in the **main thread** for offline/breeding work; it is not a worklet.
