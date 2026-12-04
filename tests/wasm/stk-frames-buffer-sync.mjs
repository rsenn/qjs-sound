/* StkFrames.buffer in the wasm build: stays in sync with C and does not slow later calls.
 *
 * ```sh
 * node tests/wasm/stk-frames-buffer-sync.mjs build/wasm/em-sound.js
 * ```
 *
 *   1. C -> JS: BiQuad.tick(frames) output is visible in frames.buffer
 *   2. JS -> C: values written into frames.buffer are what tick(frames) reads (qjsMirrorIn on)
 *   3. five 44100-frame buffers do not slow ADSR.tick (was 534 us, now ~2 us)
 */
import { createRequire } from 'node:module';
import path from 'node:path';

const M = await createRequire(import.meta.url)(path.resolve(process.argv[2]))();
const { BiQuad, ADSR, StkFrames } = M.qjsLoad('stk');
let failed = 0;
const check = (ok, what) => { console.log(ok ? 'ok  ' : 'FAIL', what); failed += !ok; };

M.qjsMirrorIn(true);

const ref = new BiQuad(), got = new BiQuad(), input = [1, 0.5, -0.25, 0.75, 0, 1, -1, 0.5];
ref.setResonance?.(440, 0.9, true);
got.setResonance?.(440, 0.9, true);
const want = input.map(x => ref.tick(x));

const f = new StkFrames(input.length, 1), buf = new Float64Array(f.buffer);
buf.set(input);
got.tick(f);
const out = new Float64Array(f.buffer);
check(out.every((v, i) => Math.abs(v - want[i]) < 1e-9), `JS writes reach C, C output reaches JS: [${[...out].map(v => v.toFixed(3))}]`);

const adsr = new ADSR(), bench = () => {
  const n = 20000, t0 = performance.now();
  for(let i = 0; i < n; i++) adsr.tick();
  return (performance.now() - t0) * 1000 / n;
};
const clean = bench(), keep = [];
for(let k = 0; k < 5; k++) keep.push(new StkFrames(44100, 1).buffer);
const loaded = bench();
check(loaded < 30, `ADSR.tick with five 44100-frame buffers alive: ${loaded.toFixed(2)} us (clean ${clean.toFixed(2)} us)`);

process.exit(failed ? 1 : 0);
