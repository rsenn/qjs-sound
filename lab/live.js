/*
 * live.js - play a lab instrument from a MIDI input (portmidi, qjsm only).
 */
import { Node, config } from './graph.js';
import { adsr, instrument } from './blocks.js';

/* portmidi, imported on first use (a browser has none) */
let pm;
/* open inputs; PortMidi is terminated when there is none */
let opened = 0;

async function init() {
  pm ??= await import('portmidi');
  pm.initialize();
}

const done = () => opened || pm.terminate();

const allInputs = () => [...Array(pm.countDevices()).keys()].map(index => ({ index, device: pm.getDeviceInfo(index) })).filter(x => x.device.input);

/* the MIDI inputs.
 *
 *   returns  [{ index, name, api, isDefault }] */
export async function midiInputs() {
  await init();

  try {
    const def = pm.getDefaultInputDeviceID();

    return allInputs().map(({ index, device }) => ({ index, name: device.name, api: device.interf, isDefault: index == def }));
  } finally {
    done();
  }
}

/* open a MIDI input.
 *
 *   number|string  which  index or part of the name, default input
 *
 *   returns  { name, read(), close() }  read(): the pending events
 *   throws   Error when there is no such input */
export async function openInput(which) {
  await init();

  try {
    const inputs = allInputs();
    const def = pm.getDefaultInputDeviceID();
    const found = typeof which == 'string' ? inputs.find(x => x.device.name.includes(which)) : inputs.find(x => x.index == (which ?? def));

    if(!found) throw new Error(which === undefined ? 'no MIDI input' : `no MIDI input '${which}', see .midi in`);

    const stream = pm.PortMidiStream.openInput(found.index);
    let closed = false;

    opened++;

    return {
      name: found.device.name,
      read() {
        try {
          return stream.poll() ? stream.read() : [];
        } catch(e) {
          /* a full queue drops events, the stream stays usable */
          if(e.code == pm.pmBufferOverflow) return [];

          throw e;
        }
      },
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
