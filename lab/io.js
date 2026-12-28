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
/* extension: container, then the sample depth without bits= */
const formats = {
  wav: ['WAV', 16],
  flac: ['FLAC', 16],
  ogg: ['OGG'],
  aiff: ['AIFF', 16],
  w64: ['W64', 16],
  caf: ['CAF', 16]
};

/* libsndfile's subtype of a depth; 8 bit is unsigned in WAV and W64 */
const subtype = (container, bits) => (bits == 'float' ? 'FLOAT' : bits == 8 ? (container == 'WAV' || container == 'W64' ? 'PCM_U8' : 'PCM_S8') : `PCM_${bits}`);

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

/* a bare .raw name that the current directory lacks is one of STK's */
async function rawPath(file) {
  const fs = await import('fs');

  return !file.includes('/') && !fs.existsSync(file) ? rawwaves + file : file;
}

/* the frames that from/to/dur select out of `frames` at `rate`, the end
 * clipped to the file.
 *
 *   returns  { start, count }
 *   throws   Error for a negative time, an empty range or both ends */
function range({ from = 0, to, dur }, frames, rate) {
  for(const [name, v] of Object.entries({ from, to, dur }))
    if(v !== undefined && !(typeof v == 'number' && v >= 0)) throw new Error(`${name} must be a time in seconds, got '${v}'`);

  if(to !== undefined && dur !== undefined) throw new Error('give to= or dur=, not both');
  if(to !== undefined && to <= from) throw new Error(`to=${to} is not after from=${from}`);
  if(dur === 0) throw new Error('dur must be more than 0');

  const start = Math.round(from * rate);

  if(from > 0 && start >= frames) throw new Error(`from=${from} is past the end, the file has ${(frames / rate).toFixed(2)} s`);

  const end = to !== undefined ? Math.round(to * rate) : dur !== undefined ? start + Math.round(dur * rate) : frames;

  return { start, count: Math.min(end, frames) - start };
}

/* a .raw file as readSound() reads it */
async function readRaw(file, rate, times) {
  const fs = await import('fs');
  const bytes = fs.readFileSync(await rawPath(file));
  const view = new DataView(bytes.buffer ?? bytes, bytes.byteOffset ?? 0, bytes.byteLength);
  const frames = bytes.byteLength >> 1;
  const { start, count } = range(times, frames, 22050);
  const mono = new Float32Array(count);

  for(let i = 0; i < count; i++) mono[i] = view.getInt16((start + i) * 2) / 32768;

  return { data: await resample(mono, 22050, rate), rate, channels: 1, seconds: frames / 22050 };
}

/* read a sound file, or a part of it, as mono at the graph's rate.
 *
 * ```js
 * const { data, rate } = await readSound('cello.wav', { from: 1, to: 3 });
 * ```
 *
 *   string  file  any format libsndfile reads, or an STK .raw file
 *   number  rate  resample to this, default graph.config.sr
 *   number  from  start here, seconds, default 0
 *   number  to    stop here, default the end of the file
 *   number  dur   or read this long, instead of `to`
 *
 *   returns  { data: Float32Array, rate, channels, seconds (of the file) }
 *   throws   Error for an unreadable file or an empty range */
export async function readSound(file, { rate = config.sr, ...times } = {}) {
  if(/\.raw$/i.test(file)) return readRaw(file, rate, times);

  const { snd } = await modules();
  const f = new snd.SndFile(file, snd.SFM_READ);
  const { channels, samplerate, frames } = f;
  let raw, got;

  try {
    const { start, count } = range(times, frames, samplerate);

    if(start) f.seek(start);

    raw = new Float32Array(count * channels);
    got = f.read(raw, count);
  } finally {
    f.close();
  }

  const mono = new Float32Array(got);

  for(let i = 0; i < got; i++) {
    let s = 0;

    for(let c = 0; c < channels; c++) s += raw[i * channels + c];

    mono[i] = s / channels;
  }

  return { data: await resample(mono, samplerate, rate), rate, channels, seconds: frames / samplerate };
}

/* libsndfile's names for the parts of a format word */
const containers = { 1: 'WAV', 2: 'AIFF', 3: 'AU', 4: 'RAW', 5: 'PAF', 6: 'SVX', 7: 'NIST', 8: 'VOC', 10: 'IRCAM', 11: 'W64', 12: 'MAT4', 13: 'MAT5', 14: 'PVF', 15: 'XI', 16: 'HTK', 17: 'SDS', 18: 'AVR', 19: 'WAVEX', 22: 'SD2', 23: 'FLAC', 24: 'CAF', 25: 'WVE', 32: 'OGG', 33: 'MPC2K', 34: 'RF64', 35: 'MPEG' };
const encodings = { 1: 'PCM_S8', 2: 'PCM_16', 3: 'PCM_24', 4: 'PCM_32', 5: 'PCM_U8', 6: 'FLOAT', 7: 'DOUBLE', 16: 'ULAW', 17: 'ALAW', 18: 'IMA_ADPCM', 19: 'MS_ADPCM', 32: 'GSM610', 33: 'VOX_ADPCM', 64: 'G721_32', 65: 'G723_24', 66: 'G723_40', 80: 'DWVW_12', 81: 'DWVW_16', 82: 'DWVW_24', 83: 'DWVW_N', 84: 'DPCM_8', 85: 'DPCM_16', 96: 'VORBIS', 100: 'OPUS', 112: 'ALAC_16', 113: 'ALAC_20', 114: 'ALAC_24', 115: 'ALAC_32', 128: 'MPEG_LAYER_I', 129: 'MPEG_LAYER_II', 130: 'MPEG_LAYER_III' };

/* what a sound file holds, without loading it.
 *
 *   returns  { file, format, encoding, channels, rate, frames, seconds } */
export async function soundInfo(file) {
  if(/\.raw$/i.test(file)) {
    const fs = await import('fs');
    const path = await rawPath(file);
    const frames = fs.statSync(path).size >> 1;

    return { file: path, format: 'RAW', encoding: 'PCM_16 big endian', channels: 1, rate: 22050, frames, seconds: frames / 22050 };
  }

  const { snd } = await modules();
  const { format, channels, samplerate, frames } = snd.SndFile.info(file);
  const major = (format >> 16) & 0xfff;
  const sub = format & 0xffff;

  return { file, format: containers[major] ?? `format ${major}`, encoding: encodings[sub] ?? `encoding ${sub}`, channels, rate: samplerate, frames, seconds: frames / samplerate };
}

/* write mono samples; the format follows the extension (wav, flac, ogg,
 * aiff, w64, caf). integer formats are clipped to full scale, where
 * libsndfile would wrap around.
 *
 *   string         file
 *   Float32Array   data
 *   number         rate  default graph.config.sr
 *   number|string  bits  8, 16, 24, 32 or 'float', default 16. flac: 8 to
 *                        24; ogg: none
 *
 *   returns  { file, frames, seconds, clipped }  clipped: samples cut
 *   throws   Error for an unknown extension or a depth it cannot hold */
export async function writeSound(file, data, { rate = config.sr, bits } = {}) {
  const { snd } = await modules();
  const ext = file.replace(/^.*\./, '').toLowerCase();

  if(!formats[ext]) throw new Error(`${file}: unknown extension, use ${Object.keys(formats).join(' ')}`);

  const [container, standard] = formats[ext];
  const depths = container == 'OGG' ? [] : container == 'FLAC' ? [8, 16, 24] : [8, 16, 24, 32, 'float'];

  if(bits !== undefined && !depths.includes(bits)) throw new Error(`${file}: ${depths.length ? `bits must be one of ${depths.join(' ')}` : 'ogg has no bits'}, got '${bits}'`);

  const depth = bits ?? standard;
  const sub = depth === undefined ? 'VORBIS' : subtype(container, depth);
  let out = data,
    clipped = 0;

  if(typeof depth == 'number') {
    /* the largest positive step; a float holds 24 bits of it */
    const top = 1 - 2 ** (1 - Math.min(depth, 24));

    out = data.map(v => (v > 1 || v < -1 ? (clipped++, v > 0 ? top : -1) : v > top ? top : v));
  }

  const w = new snd.SndFile(file, snd.SFM_WRITE, { samplerate: rate, channels: 1, format: snd[`SF_FORMAT_${container}`] | snd[`SF_FORMAT_${sub}`] });

  w.write(out, out.length);
  w.close();

  return { file, frames: data.length, seconds: data.length / rate, clipped };
}
