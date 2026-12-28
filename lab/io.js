/*
 * io.js - read and write sound files for the lab (sndfile, qjsm only).
 *
 * Every function returns data and prints nothing, so the shell and a
 * script share them. Samples are mono Float32Array at graph.config.sr.
 */
import { config } from './graph.js';

/* sndfile and samplerate, imported on first use (a browser has neither) */
let snd, src;

async function modules() {
  snd ??= await import('sndfile');

  try {
    src ??= await import('samplerate');
  } catch(e) {}

  return { snd, src };
}

/* libsndfile format word by file extension */
const formats = {
  wav: s => s.SF_FORMAT_WAV | s.SF_FORMAT_PCM_16,
  flac: s => s.SF_FORMAT_FLAC | s.SF_FORMAT_PCM_16,
  ogg: s => s.SF_FORMAT_OGG | s.SF_FORMAT_VORBIS,
  aiff: s => s.SF_FORMAT_AIFF | s.SF_FORMAT_PCM_16,
  w64: s => s.SF_FORMAT_W64 | s.SF_FORMAT_PCM_16,
  caf: s => s.SF_FORMAT_CAF | s.SF_FORMAT_PCM_16
};

/* linear resampling, used when the samplerate module is missing */
function lerp(data, ratio) {
  const out = new Float32Array(Math.floor(data.length * ratio));

  for(let i = 0; i < out.length; i++) {
    const x = i / ratio;
    const j = Math.floor(x);

    out[i] = data[j] + ((data[Math.min(j + 1, data.length - 1)] - data[j]) * (x - j));
  }

  return out;
}

/* resample mono data from one rate to another */
export async function resample(data, from, to) {
  if(from == to) return data;

  const { src } = await modules();

  return src ? src.SampleRateConverter.simple(data, to / from, src.SRC_SINC_BEST_QUALITY, 1) : lerp(data, to / from);
}

/* STK's wavetables: headerless 16 bit big endian mono at 22050 Hz */
export const rawwaves = new URL('../third_party/stk/rawwaves/', import.meta.url).pathname;

/* a .raw file as readSound() reads it; a bare name that the current
 * directory lacks is looked up in rawwaves */
async function readRaw(file, rate, seconds) {
  const fs = await import('fs');
  const path = !file.includes('/') && !fs.existsSync(file) ? rawwaves + file : file;
  const bytes = fs.readFileSync(path);
  const view = new DataView(bytes.buffer ?? bytes, bytes.byteOffset ?? 0, bytes.byteLength);
  const frames = bytes.byteLength >> 1;
  const count = seconds === undefined ? frames : Math.min(frames, Math.round(seconds * 22050));
  const mono = new Float32Array(count);

  for(let i = 0; i < count; i++) mono[i] = view.getInt16(i * 2) / 32768;

  return { data: await resample(mono, 22050, rate), rate, channels: 1, seconds: frames / 22050 };
}

/* read a sound file as mono at the graph's rate.
 *
 * ```js
 * const { data, rate } = await readSound('cello.wav');
 * ```
 *
 *   string  file     any format libsndfile reads, or an STK .raw file
 *   number  rate     resample to this, default graph.config.sr
 *   number  seconds  read only this much, default all
 *
 *   returns  { data: Float32Array, rate, channels, seconds (of the file) }
 *   throws   Error from sndfile when the file cannot be opened */
export async function readSound(file, { rate = config.sr, seconds } = {}) {
  if(/\.raw$/i.test(file)) return readRaw(file, rate, seconds);

  const { snd } = await modules();
  const f = new snd.SndFile(file, snd.SFM_READ);
  const { channels, samplerate, frames } = f;
  const count = seconds === undefined ? frames : Math.min(frames, Math.round(seconds * samplerate));
  const raw = new Float32Array(count * channels);
  const got = f.read(raw, count);
  let mono = new Float32Array(got);

  f.close();

  for(let i = 0; i < got; i++) {
    let s = 0;

    for(let c = 0; c < channels; c++) s += raw[i * channels + c];

    mono[i] = s / channels;
  }

  return { data: await resample(mono, samplerate, rate), rate, channels, seconds: frames / samplerate };
}

/* write mono samples; the format follows the extension (wav, flac, ogg,
 * aiff, w64, caf).
 *
 *   string        file
 *   Float32Array  data
 *   number        rate  default graph.config.sr
 *
 *   returns  { file, frames, seconds }
 *   throws   Error for an unknown extension */
export async function writeSound(file, data, rate = config.sr) {
  const { snd } = await modules();
  const ext = file.replace(/^.*\./, '').toLowerCase();

  if(!formats[ext]) throw new Error(`${file}: unknown extension, use ${Object.keys(formats).join(' ')}`);

  const w = new snd.SndFile(file, snd.SFM_WRITE, { samplerate: rate, channels: 1, format: formats[ext](snd) });

  w.write(data, data.length);
  w.close();

  return { file, frames: data.length, seconds: data.length / rate };
}
