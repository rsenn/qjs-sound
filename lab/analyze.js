/*
 * analyze.js - time-stretch, pitch, onset and tempo of a mono buffer
 * (rubberband, soundtouch and aubio, imported on first use; qjsm only).
 *
 * Every function returns data and prints nothing, like io.js.
 */
import { config } from './graph.js';

export const engines = ['rubberband', 'soundtouch'];
export const pitchMethods = ['yinfft', 'yin', 'yinfast', 'mcomb', 'fcomb', 'schmitt', 'specacf'];
export const onsetMethods = ['default', 'energy', 'hfc', 'complex', 'phase', 'specdiff', 'kl', 'mkl', 'specflux'];

const HOP = 256;
const CHUNK = 4096;

const inRange = (v, lo, hi, what) => {
  if(!(v >= lo && v <= hi)) throw new Error(`${what} must be ${lo} .. ${hi}, got ${v}`);
};

async function rubberbandStretch(data, ratio, scale) {
  const rb = await import('rubberband');
  const options = rb.RubberBandOptionProcessOffline | rb.RubberBandOptionEngineFiner;
  const s = new rb.RubberBandStretcher(config.sr, 1, options, ratio, scale);
  const parts = [];

  try {
    s.setExpectedInputDuration(data.length);
    s.setMaxProcessSize(CHUNK);

    for(let p = 0; p < data.length; p += CHUNK) s.study([data.subarray(p, p + CHUNK)], p + CHUNK >= data.length);

    for(let p = 0; p < data.length; p += CHUNK) {
      s.process([data.subarray(p, p + CHUNK)], p + CHUNK >= data.length);

      /* asking for more than available() makes the library warn */
      for(let n = s.available(); n > 0; n = s.available()) {
        const out = new Float32Array(n);

        parts.push(out.subarray(0, s.retrieve([out])));
      }
    }
  } finally {
    s.close();
  }

  return parts;
}

async function soundtouchStretch(data, ratio, semitones) {
  const { SoundTouch } = await import('soundtouch');
  const s = new SoundTouch(config.sr, 1);
  const parts = [];

  try {
    s.tempo = 1 / ratio;
    s.pitchSemitones = semitones;
    s.putSamples(data);
    s.flush();

    for(let n = s.numSamples(); n > 0; n = s.numSamples()) {
      const out = new Float32Array(n);

      parts.push(out.subarray(0, s.receiveSamples(out)));
    }
  } finally {
    s.close();
  }

  return parts;
}

/* change duration and pitch independently.
 *
 *   Float32Array  data
 *   number        ratio      new duration / old, 0.1 .. 10, default 1
 *   number        semitones  -48 .. 48, default 0
 *   string        engine     'rubberband' (default) or 'soundtouch'
 *
 *   returns  Float32Array */
export async function stretch(data, { ratio = 1, semitones = 0, engine = 'rubberband' } = {}) {
  inRange(ratio, 0.1, 10, 'ratio');
  inRange(semitones, -48, 48, 'semitones');

  if(!engines.includes(engine)) throw new Error(`engine must be ${engines.join(' or ')}`);
  if(!data.length) throw new Error('the buffer is empty');

  const parts = await (engine == 'soundtouch' ? soundtouchStretch(data, ratio, semitones) : rubberbandStretch(data, ratio, 2 ** (semitones / 12)));
  const out = new Float32Array(parts.reduce((n, p) => n + p.length, 0));
  let at = 0;

  for(const p of parts) {
    out.set(p, at);
    at += p.length;
  }

  return out;
}

/* run an aubio object over the whole buffer, one hop at a time */
function hops(data, object, each) {
  const block = new Float32Array(HOP);

  for(let p = 0; p < data.length; p += HOP) {
    block.fill(0);
    block.set(data.subarray(p, p + HOP));
    each(object.process(block)[0], p);
  }
}

const median = a => [...a].sort((x, y) => x - y)[a.length >> 1];

/* the pitch over time.
 *
 *   Float32Array  data
 *   string        method  one of pitchMethods
 *   number        step    seconds per row, default at most 40 rows
 *
 *   returns  { rows: [{ time, hz }], hz }  hz is 0 where nothing is voiced */
export async function pitchTrack(data, { method = 'yinfft', step } = {}) {
  const { AubioPitch } = await import('aubio');
  const size = 2048;
  const span = step ?? Math.max(0.1, data.length / config.sr / 40);

  inRange(span, HOP / config.sr, 3600, 'step');

  const pitch = new AubioPitch(method, size, HOP, config.sr);
  const bins = [];
  const all = [];

  hops(data, pitch, (hz, p) => {
    /* a result describes the middle of the window ending at this hop */
    const time = Math.max(0, (p + HOP - size / 2) / config.sr);
    const bin = (bins[Math.floor(time / span)] ??= []);

    if(hz > 0 && pitch.confidence >= 0.5) {
      bin.push(hz);
      all.push(hz);
    }
  });

  const rows = Array.from(bins, (v, i) => ({ time: i * span, hz: v?.length ? median(v) : 0 }));

  return { rows, hz: all.length ? median(all) : 0 };
}

/* the start times of the hits, in seconds.
 *
 *   Float32Array  data
 *   string        method     one of onsetMethods
 *   number        threshold  peak picking, aubio's default when absent
 *
 *   returns  number[] */
export async function onsets(data, { method = 'default', threshold } = {}) {
  const { AubioOnset } = await import('aubio');
  const onset = new AubioOnset(method, 1024, HOP, config.sr);
  const times = [];

  if(threshold !== undefined) onset.threshold = threshold;

  hops(data, onset, hit => {
    if(hit) times.push(onset.last / config.sr);
  });

  return times;
}

/* the tempo and the beat times; a few beats pass before it locks.
 *
 *   returns  { bpm, confidence, beats: number[] }  bpm 0: none found */
export async function tempo(data) {
  const { AubioTempo } = await import('aubio');
  const t = new AubioTempo('default', 1024, HOP, config.sr);
  const beats = [];

  hops(data, t, hit => {
    if(hit) beats.push(t.last / config.sr);
  });

  return { bpm: t.bpm, confidence: t.confidence, beats };
}
