/*
 * live.js - MIDI ports (portmidi, qjsm only): play a lab instrument from an
 * input, send a song to an output.
 */
import { Node, config } from './graph.js';
import { adsr, instrument } from './blocks.js';

/* portmidi, imported on first use (a browser has none) */
let pm;
/* open ports; PortMidi is terminated when there is none */
let opened = 0;

async function init() {
  pm ??= await import('portmidi');
  pm.initialize();
}

const done = () => opened || pm.terminate();

/* the devices of one direction, 'input' or 'output' */
const allDevices = way => [...Array(pm.countDevices()).keys()].map(index => ({ index, device: pm.getDeviceInfo(index) })).filter(x => x.device[way]);

const defaultOf = way => (way == 'input' ? pm.getDefaultInputDeviceID() : pm.getDefaultOutputDeviceID());

async function list(way) {
  await init();

  try {
    const def = defaultOf(way);

    return allDevices(way).map(({ index, device }) => ({ index, name: device.name, api: device.interf, isDefault: index == def }));
  } finally {
    done();
  }
}

/* the MIDI inputs, and the outputs.
 *
 *   returns  [{ index, name, api, isDefault }] */
export const midiInputs = () => list('input');
export const midiOutputs = () => list('output');

/* open a port by index or part of its name, default the system's.
 *
 *   returns  { name, stream, close() } */
async function open(way, which) {
  await init();

  try {
    const devices = allDevices(way);
    const found = typeof which == 'string' ? devices.find(x => x.device.name.includes(which)) : devices.find(x => x.index == (which ?? defaultOf(way)));

    if(!found) throw new Error(which === undefined ? `no MIDI ${way}` : `no MIDI ${way} '${which}', see .midi ${way == 'input' ? 'in' : 'out'}`);

    const stream = way == 'input' ? pm.PortMidiStream.openInput(found.index) : pm.PortMidiStream.openOutput(found.index);
    let closed = false;

    opened++;

    return {
      name: found.device.name,
      stream,
      close() {
        if(closed) return;

        closed = true;
        stream.close();
        opened--;
        done();
      }
    };
  } catch(e) {
    done();
    throw e;
  }
}

/* open a MIDI input.
 *
 *   number|string  which  index or part of the name, default input
 *
 *   returns  { name, read(), close() }  read(): the pending events
 *   throws   Error when there is no such input */
export async function openInput(which) {
  const { name, stream, close } = await open('input', which);

  return {
    name,
    close,
    read() {
      try {
        return stream.poll() ? stream.read() : [];
      } catch(e) {
        /* a full queue drops events, the stream stays usable */
        if(e.code == pm.pmBufferOverflow) return [];

        throw e;
      }
    }
  };
}

/* open a MIDI output.
 *
 *   number|string  which  index or part of the name, default output
 *
 *   returns  { name, send(bytes), close() }  send(): one channel message
 *   throws   Error when there is no such output */
export async function openOutput(which) {
  const { name, stream, close } = await open('output', which);

  return { name, close, send: ([status, data1 = 0, data2 = 0]) => stream.writeShort(status, data1, data2) };
}

/* send messages to an output at their times, from timers, so the caller
 * goes on. at the end and on stop(), keys and pedals still down are let go
 * and the output is closed.
 *
 *   Array     events    [{ time (s), bytes }], in any order
 *   object    output    from openOutput()
 *   function  finished  called when the last event is out, optional
 *
 *   returns  { stop() } */
export async function sendEvents(events, output, { finished } = {}) {
  const timer = globalThis.setTimeout ?? (await import('os')).setTimeout;
  /* a stable sort keeps the file's order of simultaneous events */
  const queue = [...events].sort((a, b) => a.time - b.time);
  const keys = new Set(),
    pedals = new Set();
  const start = Date.now();
  let next = 0;
  let over = false;

  const stop = () => {
    if(over) return;

    over = true;

    for(const k of keys) output.send([0x80 | (k >> 7), k & 127, 0]);
    for(const ch of pedals) output.send([0xb0 | ch, 64, 0]);

    output.close();
  };

  const tick = () => {
    if(over) return;

    const now = (Date.now() - start) / 1000;

    for(; next < queue.length && queue[next].time <= now; next++) {
      const { bytes } = queue[next];
      const type = bytes[0] & 0xf0,
        ch = bytes[0] & 0x0f;

      if(type == 0x90 && bytes[2]) keys.add((ch << 7) | bytes[1]);
      else if(type == 0x90 || type == 0x80) keys.delete((ch << 7) | bytes[1]);
      else if(type == 0xb0 && bytes[1] == 64) bytes[2] >= 64 ? pedals.add(ch) : pedals.delete(ch);

      output.send(bytes);
    }

    if(next < queue.length) return timer(tick, 2);

    stop();
    finished?.();
  };

  tick();

  return { stop };
}

/* one voice; a graph that no note-off reaches gets a gate, or it would
 * sound forever */
function gated(build) {
  const node = build();
  let releases = false;

  node.walk(n => (releases ||= !!n.off));

  return releases ? node : node.to(adsr({ a: 0.005, d: 0.001, s: 1, r: 0.05 }));
}

/* a graph node that sounds what is played on a MIDI input. each block
 * first handles the pending note events.
 *
 *   function  build     returns the output node of one voice
 *   object    input     from openInput()
 *   number    voices    polyphony, default 8
 *   number    gain      output level, default 0.3
 *   function  received  (event) called for every note event, optional
 *
 *   returns  Node */
export function keyboard(build, input, { voices = 8, gain = 0.3, received } = {}) {
  const inst = instrument(() => gated(build), { voices });
  const out = new Node('keyboard').from(inst);

  out.process = (x, y) => {
    for(const e of input.read()) {
      const type = e.status & 0xf0;

      if(type != 0x90 && type != 0x80) continue;

      const freq = 440 * 2 ** ((e.data1 - 69) / 12);

      if(type == 0x90 && e.data2) inst.noteOn(freq, e.data2 / 127);
      else inst.noteOff(freq);

      received?.(e);
    }

    for(let i = 0; i < config.block; i++) y[i] = x[i] * gain;
  };

  return out;
}
