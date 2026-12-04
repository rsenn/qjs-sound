// stk-guitar-tick-nan: a 6 string Guitar played with noteOn and the
// scalar tick() produces finite, audible samples.
import * as stk from 'stk';
import * as tinytest from '../tinytest.js';

const { assert, tests } = tinytest;

tests({
  'Guitar(6) noteOn + tick() is finite and audible'() {
    const g = new stk.Guitar(6);
    let peak = 0;

    g.noteOn(220, 0.8);

    for(let i = 0; i < 20000; i++) {
      const v = g.tick();
      assert(Number.isFinite(v));
      peak = Math.max(peak, Math.abs(v));
    }

    assert(peak > 0.01);
  },
});
