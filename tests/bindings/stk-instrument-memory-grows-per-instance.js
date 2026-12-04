// stk-instrument-memory-grows-per-instance: an unreferenced instrument is
// finalized by std.gc(), so creating thousands of them keeps the resident
// memory flat (the leak was about 33 KiB per Clarinet or Plucked).
import * as std from 'std';
import * as stk from 'stk';
import * as tinytest from '../tinytest.js';

const { assert, tests } = tinytest;

function rssKiB() {
  const f = std.open('/proc/self/statm', 'r');
  const line = f.getline();
  f.close();
  return +line.split(' ')[1] * 4;
}

function growthPerObject(make, n = 2000) {
  for(let i = 0; i < 100; i++) make();
  std.gc();
  const before = rssKiB();
  for(let i = 0; i < n; i++) make();
  std.gc();
  return (rssKiB() - before) / n;
}

tests({
  'Clarinet is released after std.gc()'() {
    const kib = growthPerObject(() => new stk.Clarinet());
    assert(kib < 4, `grows ${kib.toFixed(2)} KiB per Clarinet`);
  },
  'Plucked is released after std.gc()'() {
    const kib = growthPerObject(() => new stk.Plucked());
    assert(kib < 4, `grows ${kib.toFixed(2)} KiB per Plucked`);
  },
  'BlowHole is released after std.gc()'() {
    const kib = growthPerObject(() => new stk.BlowHole(100));
    assert(kib < 8, `grows ${kib.toFixed(2)} KiB per BlowHole`);
  },
});
