/*
 * record.js - the lab's audio devices: list them, record from an input, play
 * to an output (portaudio, qjsm only).
 */
import { config } from './graph.js';
import { resample } from './io.js';

/* portaudio, imported on first use (a browser has none) */
let pa;

/* call fn(pa) with PortAudio initialised */
async function session(fn) {
  pa ??= await import('portaudio');
  pa.Pa_Initialize();

  try {
    return await fn(pa);
  } finally {
    pa.Pa_Terminate();
  }
}

/* the audio devices.
 *
 *   returns  [{ index, name, api, inputs, outputs, rate, defaultIn,
 *               defaultOut }] */
export function listDevices() {
  return session(({ devices, hostApis }) => {
    const out = [];

    for(let index = 0; index < devices.length; index++) {
      const d = devices[index];

      out.push({
        index,
        name: d.name,
        api: hostApis[d.hostApi].typeName,
        inputs: d.maxInputChannels,
        outputs: d.maxOutputChannels,
        rate: d.defaultSampleRate,
        defaultIn: index == devices.defaultInput,
        defaultOut: index == devices.defaultOutput
      });
    }

    return out;
  });
}

/* the input device picked by index or part of its name */
function inputDevice(devices, which = devices.defaultInput) {
  let index = which;

  if(typeof which == 'string') {
    index = -1;

    for(let i = 0; i < devices.length && index < 0; i++) if(devices[i].maxInputChannels > 0 && devices[i].name.includes(which)) index = i;

    if(index < 0) throw new Error(`no input device named '${which}', see .devices`);
  }

  if(index < 0 || index >= devices.length || !Number.isInteger(index)) throw new Error(which === devices.defaultInput ? 'no input device' : `no device ${which}, see .devices`);
  if(!(devices[index].maxInputChannels > 0)) throw new Error(`device ${index} has no input, see .devices`);

  return [index, devices[index]];
}

/* record from an input device as mono at the graph's rate; blocks until
 * done.
 *
 * ```js
 * const { data } = await record({ seconds: 2, device: 'pulse' });
 * ```
 *
 *   number         seconds  how long, default 5
 *   number|string  device   index or part of the name, default input
 *   function       started  (name) called once the stream records
 *
 *   returns  { data: Float32Array, device, channels, overflows }
 *   throws   Error when there is no such input or it cannot be opened */
export function record({ seconds = 5, device, started } = {}) {
  if(!(seconds > 0)) throw new Error(`seconds must be a positive number, got '${seconds}'`);

  return session(async ({ PaStream, devices, paFloat32 }) => {
    const [index, info] = inputDevice(devices, device);
    const channels = Math.min(2, info.maxInputChannels);
    const input = { device: index, channelCount: channels, sampleFormat: paFloat32, suggestedLatency: info.defaultHighInputLatency };
    let rate = config.sr;
    let stream;

    /* hardware devices may run at their own rate only */
    try {
      stream = new PaStream({ input, sampleRate: rate });
    } catch(e) {
      if(rate == info.defaultSampleRate) throw e;

      rate = info.defaultSampleRate;
      stream = new PaStream({ input, sampleRate: rate });
    }

    const frames = Math.round(seconds * rate);
    const mono = new Float32Array(frames);
    const chunk = new Float32Array(1024 * channels);
    let overflows = 0;

    try {
      stream.start();
      started?.(info.name);

      for(let done = 0; done < frames; ) {
        const n = Math.min(1024, frames - done);

        /* an overflow is thrown after the buffer has been filled */
        try {
          stream.read(chunk, n);
        } catch(e) {
          if(!/overflow/i.test(e.message)) throw e;

          overflows++;
        }

        for(let i = 0; i < n; i++) {
          let s = 0;

          for(let c = 0; c < channels; c++) s += chunk[i * channels + c];

          mono[done + i] = s / channels;
        }

        done += n;
      }

      stream.stop();
    } finally {
      stream.close();
    }

    return { data: await resample(mono, rate, config.sr), device: info.name, channels, overflows };
  });
}

/* the output device picked by index or part of its name */
function outputDevice(devices, which) {
  let index = which;

  if(typeof which == 'string') {
    index = -1;

    for(let i = 0; i < devices.length && index < 0; i++) if(devices[i].maxOutputChannels > 0 && devices[i].name.includes(which)) index = i;

    if(index < 0) throw new Error(`no output device named '${which}', see .devices`);
  }

  if(!Number.isInteger(index) || index < 0 || index >= devices.length) throw new Error(`no device ${which}, see .devices`);
  if(!(devices[index].maxOutputChannels > 0)) throw new Error(`device ${index} has no output, see .devices`);

  return [index, devices[index]];
}

/* play mono samples on a chosen output; they are written from timers, so
 * the caller goes on.
 *
 *   Float32Array   data    at the graph's rate
 *   number|string  device  index or part of the name
 *
 *   returns  { device, done, stop() }  done: resolves when it has played
 *   throws   Error when there is no such output or it cannot be opened */
export async function playOn(data, { device } = {}) {
  pa ??= await import('portaudio');

  const timer = globalThis.setTimeout ?? (await import('os')).setTimeout;
  const { PaStream, devices, paFloat32 } = pa;
  let stream, pcm, channels, name;
  let rate = config.sr;

  pa.Pa_Initialize();

  try {
    const [index, info] = outputDevice(devices, device);

    name = info.name;
    channels = Math.min(2, info.maxOutputChannels);

    const output = { device: index, channelCount: channels, sampleFormat: paFloat32, suggestedLatency: info.defaultHighOutputLatency };

    /* hardware devices may run at their own rate only */
    try {
      stream = new PaStream({ output, sampleRate: rate });
    } catch(e) {
      if(rate == info.defaultSampleRate) throw e;

      rate = info.defaultSampleRate;
      stream = new PaStream({ output, sampleRate: rate });
    }

    pcm = await resample(data, config.sr, rate);
    stream.start();
  } catch(e) {
    stream?.close();
    pa.Pa_Terminate();
    throw e;
  }

  let at = 0;
  let over = false;
  let finished;
  const done = new Promise(resolve => (finished = resolve));

  const end = drain => {
    if(over) return;

    over = true;

    try {
      /* stop() returns when the queued samples have been heard */
      drain ? stream.stop() : stream.abort();
    } finally {
      stream.close();
      pa.Pa_Terminate();
      finished();
    }
  };

  const feed = () => {
    if(over) return;

    const n = Math.min(stream.writeAvailable, pcm.length - at);

    if(n > 0) {
      const chunk = new Float32Array(n * channels);

      for(let i = 0; i < n; i++) for(let c = 0; c < channels; c++) chunk[i * channels + c] = pcm[at + i];

      /* an underflow is thrown after the samples have been taken */
      try {
        stream.write(chunk, n);
      } catch(e) {
        if(!/underflow/i.test(e.message)) return end(false);
      }

      at += n;
    }

    if(at < pcm.length) return timer(feed, 5);

    end(true);
  };

  timer(feed, 0);

  return { device: name, done, stop: () => end(false) };
}
