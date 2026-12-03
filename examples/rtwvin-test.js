#!/usr/bin/env qjsm
/* RtWvIn: records one second from the default input and reports its level and, for a tone, its frequency
 * (zero crossings). Prints a skip note and exits 0 when there is no input device.
 *
 * Native:  QUICKJS_MODULE_PATH=<build-dir> qjsm examples/rtwvin-test.js
 * Browser: web/examples.html with "Input" set to Test tone (440 Hz) or Microphone (asks for permission). */
import * as std from 'std';
import { StkFrames, RtWvIn } from 'stk';

const SR = 44100;
const BLOCK = 512;
const BLOCKS = 86; // ~1 s

let input;
try {
  input = new RtWvIn(1, SR, 0, BLOCK, 8);
} catch(e) {
  console.log('rtwvin-test: skipped, no audio input: ' + e.message);
  std.exit(0);
}

const frames = new StkFrames(BLOCK, 1);
let sum = 0, crossings = 0, n = 0, prev = 0, peak = 0;

for(let b = 0; b < BLOCKS; b++) {
  input.tick(frames);

  const block = frames.toFloat32();

  for(let i = 0; i < BLOCK; i++) {
    const v = block[i];
    sum += v * v;
    peak = Math.max(peak, Math.abs(v));
    if(prev < 0 && v >= 0) crossings++;
    prev = v;
    n++;
  }
}

const rms = Math.sqrt(sum / n);
const hz = (crossings * SR) / n;
console.log(`rtwvin-test: ${n} frames, rms ${rms.toFixed(3)}, peak ${peak.toFixed(3)}, ~${hz.toFixed(0)} Hz`);

// a single sample through the scalar path
console.log('single tick: ' + typeof input.tick());
std.exit(0);
