#!/usr/bin/env qjsm
/* Resamples a sound file: reads IN with sndfile, converts it with samplerate, writes OUT as a 16-bit WAV.
 *
 * Native:  QUICKJS_MODULE_PATH=<build-dir> qjsm examples/sndfile-resample.js IN.wav [RATE=22050] [OUT=out.wav]
 * Browser: web/examples.html: pick the file with "Files", put `IN.wav 22050` in "Arguments" and run; the result
 *          comes back as a download (the script sees the picked files in the wasm's in-memory file system).
 *
 * The whole file is held in memory: fine for the short sounds this is meant for. */
import * as std from 'std';
import { SndFile, SFM_READ, SFM_WRITE, SF_FORMAT_WAV, SF_FORMAT_PCM_16 } from 'sndfile';
import { SampleRateConverter, SRC_SINC_BEST_QUALITY } from 'samplerate';

const [, inPath, rateArg, outPath = 'out.wav'] = scriptArgs;

if(!inPath) {
  console.log('usage: sndfile-resample.js IN [RATE=22050] [OUT=out.wav]');
  std.exit(2);
}

const rate = +rateArg || 22050;
const src = new SndFile(inPath, SFM_READ);
const { channels, samplerate, frames } = src;

const input = new Float32Array(frames * channels);
const read = src.read(input, frames);
src.close();

const ratio = rate / samplerate;
const conv = new SampleRateConverter(SRC_SINC_BEST_QUALITY, channels);
const output = new Float32Array((Math.ceil(frames * ratio) + 256) * channels);
const made = conv.process(input.subarray(0, read * channels), ratio, true, output);
conv.close();

const dst = new SndFile(outPath, SFM_WRITE, { samplerate: rate, channels, format: SF_FORMAT_WAV | SF_FORMAT_PCM_16 });
dst.write(output, made);
dst.close();

let peak = 0;
for(let i = 0; i < made * channels; i++)
  peak = Math.max(peak, Math.abs(output[i]));

console.log(`${inPath}: ${samplerate} Hz, ${channels} ch, ${read} frames -> ${outPath}: ${rate} Hz, ${made} frames, peak ${peak.toFixed(3)}`);
