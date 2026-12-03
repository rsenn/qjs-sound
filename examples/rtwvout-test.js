#!/usr/bin/env qjsm
/* RtWvOut: four plucked notes through the blocking realtime output, then a few single samples.
 *
 * Native:  QUICKJS_MODULE_PATH=<build-dir> qjsm examples/rtwvout-test.js
 * Browser: web/examples.html (Worker + AudioWorklet), same script. */
import * as std from 'std';
import { Plucked, StkFrames, RtWvOut } from 'stk';

const SR = 44100;
const BLOCK = 512;
const BLOCKS_PER_NOTE = 86; // ~1 s
const mtof = (n) => 440 * Math.pow(2, (n - 69) / 12);

const out = new RtWvOut(1, SR, 0, BLOCK, 8);
const pluck = new Plucked(50);
const frames = new StkFrames(BLOCK, 1);

for(const note of [60, 64, 67, 72]) {
  pluck.noteOn(mtof(note), 0.8);

  for(let b = 0; b < BLOCKS_PER_NOTE; b++) {
    pluck.tick(frames);
    out.tick(frames);
  }
}

// the single-sample path
for(let i = 0; i < 1000; i++)
  out.tick(0.2 * Math.sin(2 * Math.PI * 440 * i / SR));

out.stop();
console.log('rtwvout-test done');
std.exit(0);
