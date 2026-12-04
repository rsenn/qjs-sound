/* a loop that creates and drops Echo and JCRev must not abort with OOM in the wasm build.
 *
 * the host engine frees the dropped objects only when its GC runs, and
 * it cannot see wasm heap use; a fixed 64 MB heap ran out at ~200 loops.
 * run: node wasm/tests/run-example.mjs build/wasm/em-sound.js tests/wasm/stk-effects-loop-oom.js
 */
import { Echo, JCRev } from 'stk';

for(let i = 0; i < 1500; i++) {
  const e = new Echo(44100), r = new JCRev();

  e.tick(0.1);
  r.tick(0.1);
}

console.log('ok: 1500 Echo + JCRev created and dropped');
