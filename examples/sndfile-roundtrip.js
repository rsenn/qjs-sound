#!/usr/bin/env qjsm
/* sndfile and samplerate without any input file: writes a one-second 440 Hz sine as a 16-bit WAV, reads it back, then
 * resamples it from 44100 to 22050 Hz and writes that too, checking values and lengths on the way.
 *
 * Native:  QUICKJS_MODULE_PATH=<build-dir> qjsm examples/sndfile-roundtrip.js   (files in the current directory)
 * Browser: web/examples.html, same script (the files live in the wasm's in-memory file system). */
import * as std from 'std';
import { SndFile, SFM_READ, SFM_WRITE, SF_FORMAT_WAV, SF_FORMAT_PCM_16 } from 'sndfile';
import { SampleRateConverter, SRC_SINC_BEST_QUALITY } from 'samplerate';

const RATE = 44100;
const FRAMES = RATE;
const CHUNK = 4096;

let failed = 0;
const check = (name, ok, detail = '') => {
  console.log((ok ? 'PASS ' : 'FAIL ') + name + (detail ? ' ' + detail : ''));
  if(!ok) failed++;
};

const sine = new Float32Array(FRAMES);
for(let i = 0; i < FRAMES; i++)
  sine[i] = 0.5 * Math.sin((2 * Math.PI * 440 * i) / RATE);

// write 44100 frames, mono
const out = new SndFile('roundtrip.wav', SFM_WRITE, { samplerate: RATE, channels: 1, format: SF_FORMAT_WAV | SF_FORMAT_PCM_16 });
for(let at = 0; at < FRAMES; at += CHUNK)
  out.write(sine.subarray(at, Math.min(at + CHUNK, FRAMES)), Math.min(CHUNK, FRAMES - at));
out.close();

// read it back
const input = new SndFile('roundtrip.wav', SFM_READ);
check('format', input.channels == 1 && input.samplerate == RATE && input.frames == FRAMES, `${input.channels} ch, ${input.samplerate} Hz, ${input.frames} frames`);

const back = new Float32Array(FRAMES);
const chunk = new Float32Array(CHUNK);
let got = 0;
for(let n; (n = input.read(chunk, CHUNK)) > 0; got += n)
  back.set(chunk.subarray(0, n), got);
input.close();

let maxError = 0;
for(let i = 0; i < FRAMES; i++)
  maxError = Math.max(maxError, Math.abs(back[i] - sine[i]));
check('read back', got == FRAMES && maxError < 1 / 16000, `${got} frames, max error ${maxError.toExponential(2)}`);

// resample to 22050 Hz
const ratio = 0.5;
const conv = new SampleRateConverter(SRC_SINC_BEST_QUALITY, 1);
const half = new Float32Array(Math.ceil(FRAMES * ratio) + 256);
const made = conv.process(back, ratio, true, half);
conv.close();
check('resampled length', Math.abs(made - FRAMES * ratio) <= 64, `${made} frames`);

// the resampled sine: compare against the ideal one away from the filter's edges
let resErr = 0;
for(let i = 1000; i < made - 1000; i++)
  resErr = Math.max(resErr, Math.abs(half[i] - 0.5 * Math.sin((2 * Math.PI * 440 * (i - 0)) / (RATE * ratio))));
check('resampled values', resErr < 0.02, `max error ${resErr.toExponential(2)}`);

std.exit(failed ? 1 : 0);
