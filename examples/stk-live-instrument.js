/*
 * Advanced demo: RtMidi input driving multiple STK instruments,
 * one per MIDI channel. Each instrument exposes all its CC-controllable
 * parameters via standard MIDI Control Change messages.
 *
 * Instruments per channel:
 *   Ch 1 (0): Flute          - jet delay, end reflection, noise, vibrato, pressure
 *   Ch 2 (1): BlowBotl       - noise, vibrato, mod wheel (pressure), aftertouch
 *   Ch 3 (2): BlowHole       - reed stiffness, tonehole, vent, noise, vibrato, mod wheel, aftertouch
 *   Ch 4 (3): Whistle        - noise, fipple freq/gain mod, blow freq mod, tick size, can loss, mod wheel, sustain
 *   Ch 5 (4): Rhodey (FM)    - FM family CCs (via StkFM controlChange)
 *   Ch 6 (5): TubeBell (FM)  - FM family CCs (via StkFM controlChange)
 *   Ch 7 (6): Guitar         - coupling, pluck pos, loop gain/damping, mod wheel filter, aftertouch
 *   Ch 8 (7): Plucked        - generic plucked string (StkInstrmnt CCs)
 *   Ch 9 (8): Brass          - generic brass (StkInstrmnt CCs)
 *   Ch 10 (9): Clarinet      - generic clarinet (StkInstrmnt CCs)
 *   Ch 11 (10): Saxofony     - generic sax (StkInstrmnt CCs)
 *   Ch 12 (11): Bowed        - generic bowed string (StkInstrmnt CCs)
 *   Ch 13 (12): Recorder     - generic recorder (StkInstrmnt CCs)
 *   Ch 14 (13): Shakers      - generic shakers (StkInstrmnt CCs)
 *   Ch 15 (14): BandedWG     - generic banded waveguide (StkInstrmnt CCs)
 *   Ch 16 (15): Simple       - simple FM (StkInstrmnt CCs)
 *
 * Usage: qjsm examples/stk-live-instrument.js [--port N] [--debug]
 * Creates a virtual MIDI input port "STK Live" (ALSA/JACK); connect a
 * controller to it, or give --port N to open existing input port N instead.
 * Play notes on different channels.
 * Move CCs (mod wheel=CC1, CC2, CC4, CC11, CC64, CC128, etc.) to modulate.
 * Ctrl+C to stop.
 */

import * as std from 'std';
import {
  Flute, BlowBotl, BlowHole, Whistle,
  Rhodey, TubeBell,
  Guitar, Plucked, Brass, Clarinet, Saxofony, Bowed, Recorder,
  Shakers, BandedWG, Simple,
  RtWvOut, RtMidiIn, StkFrames, Stk
} from 'stk';

const mtof = (n) => 440 * Math.pow(2, (n - 69) / 12);

const POLYPHONY_PER_CHANNEL = 4;
const N_CHANNELS = 16;
const LOWEST_FREQUENCY = 50;
const SAMPLE_RATE = 44100;
const BUFFER_FRAMES = 512;
const N_BUFFERS = 8;
const TAIL_BLOCKS = Math.ceil(4 * SAMPLE_RATE / BUFFER_FRAMES); // a released voice rings out for 4 s

/**
 * Voice pool for a monophonic STK instrument.
 * Round-robin/steal-oldest allocation.
 */
class VoicePool {
  constructor(InstrumentCtor, size, ...ctorArgs) {
    this.voices = Array.from({ length: size }, () => new InstrumentCtor(...ctorArgs));
    this.owner = new Array(size).fill(-1); // MIDI note currently held
    this.order = []; // voice indices, oldest-assigned first
    this.ttl = new Array(size).fill(0); // blocks a voice is still rendered for
  }

  noteOn(note, amplitude) {
    let slot = this.owner.indexOf(-1);
    if(slot < 0) {
      slot = this.order.shift();
    } else {
      this.order = this.order.filter((i) => i !== slot);
    }
    this.owner[slot] = note;
    this.order.push(slot);
    this.voices[slot].noteOn(mtof(note), amplitude);
    this.ttl[slot] = Infinity;
  }

  noteOff(note, amplitude) {
    const slot = this.owner.indexOf(note);
    if(slot < 0)
      return;
    this.voices[slot].noteOff(amplitude);
    this.ttl[slot] = TAIL_BLOCKS;
    this.owner[slot] = -1;
    this.order = this.order.filter((i) => i !== slot);
  }

  controlChange(number, value) {
    for(const voice of this.voices)
      voice.controlChange(number, value);
  }

  // adds one block of every sounding voice to block (Float32Array)
  render(block, frames) {
    for(let i = 0; i < this.voices.length; i++) {
      if(this.ttl[i] <= 0)
        continue;

      this.ttl[i]--;
      this.voices[i].tick(frames);

      const v = frames.toFloat32();
      for(let j = 0; j < block.length; j++)
        block[j] += v[j];
    }
  }
}

/**
 * CC map for instruments that use stk::Instrmnt's controlChange
 * (Brass, Clarinet, Saxofony, Bowed, Recorder, Shakers, BandedWG, Simple, Plucked).
 * These inherit a common CC layout from STK's Instrmnt base:
 *   CC 2  = breath pressure / vibrato gain (varies)
 *   CC 4  = noise level / filter
 *   CC 11 = vibrato frequency / modulation
 *   CC 1  = mod wheel (pressure/filter)
 *   CC 128 = aftertouch
 */
const INSTRMNT_CC_MAP = {
  2: 'pressure',
  4: 'noise',
  11: 'vibratoFreq',
  1: 'modWheel',
  128: 'aftertouch'
};

/**
 * Instrument configuration: constructor, ctor args, and human-readable name.
 * For FM instruments (Rhodey, TubeBell), we use the StkFM class which has
 * its own controlChange implementation.
 */
const INSTRUMENT_CONFIGS = [
  // Ch 1: Flute (needs lowestFrequency arg)
  { ctor: Flute, args: [LOWEST_FREQUENCY], name: 'Flute' },
  // Ch 2: BlowBotl
  { ctor: BlowBotl, args: [], name: 'BlowBotl' },
  // Ch 3: BlowHole (needs lowestFrequency arg)
  { ctor: BlowHole, args: [LOWEST_FREQUENCY], name: 'BlowHole' },
  // Ch 4: Whistle
  { ctor: Whistle, args: [], name: 'Whistle' },
  // Ch 5: Rhodey (FM) - uses StkFM class, no lowestFrequency needed
  { ctor: Rhodey, args: [], name: 'Rhodey (FM)' },
  // Ch 6: TubeBell (FM) - uses StkFM class
  { ctor: TubeBell, args: [], name: 'TubeBell (FM)' },
  // Ch 7: Guitar (default 6 strings)
  { ctor: Guitar, args: [6], name: 'Guitar' },
  // Ch 8: Plucked
  { ctor: Plucked, args: [10.0], name: 'Plucked' },
  // Ch 9: Brass
  { ctor: Brass, args: [8.0], name: 'Brass' },
  // Ch 10: Clarinet
  { ctor: Clarinet, args: [8.0], name: 'Clarinet' },
  // Ch 11: Saxofony
  { ctor: Saxofony, args: [8.0], name: 'Saxofony' },
  // Ch 12: Bowed
  { ctor: Bowed, args: [8.0], name: 'Bowed' },
  // Ch 13: Recorder
  { ctor: Recorder, args: [], name: 'Recorder' },
  // Ch 14: Shakers
  { ctor: Shakers, args: [0], name: 'Shakers' },
  // Ch 15: BandedWG
  { ctor: BandedWG, args: [], name: 'BandedWG' },
  // Ch 16: Simple
  { ctor: Simple, args: [], name: 'Simple' },
];

function main() {
  // Point STK at the rawwaves directory before constructing instruments
  // that load wavetables (FM family, Whistle, etc.)
  try {
    Stk.setRawwavePath(new URL('../third_party/stk/rawwaves', import.meta.url).pathname);
  } catch(e) {
    console.warn('Could not set rawwave path:', e.message);
  }

  const portArg = scriptArgs.indexOf('--port');
  const input = new RtMidiIn(0, 'STK Live');

  // sysex, timing and active-sensing messages are not used
  input.ignoreTypes(true, true, true);

  if(portArg >= 0) {
    const n = +scriptArgs[portArg + 1];
    if(!(n >= 0 && n < input.getPortCount()))
      throw new Error(`No MIDI input port ${scriptArgs[portArg + 1]} (have ${input.getPortCount()})`);
    input.openPort(n, 'STK Live');
    console.log(`Using input port ${n}: ${input.getPortName(n)}`);
  } else {
    input.openVirtualPort('STK Live');
    console.log('Created virtual MIDI input port "STK Live"');
  }

  console.log(`Sample rate: ${SAMPLE_RATE} Hz, buffer: ${BUFFER_FRAMES} frames × ${N_BUFFERS}`);

  // Create voice pools for all 16 channels
  const pools = [];
  for(let ch = 0; ch < N_CHANNELS; ch++) {
    const cfg = INSTRUMENT_CONFIGS[ch];
    try {
      pools[ch] = new VoicePool(cfg.ctor, POLYPHONY_PER_CHANNEL, ...cfg.args);
      console.log(`Ch ${ch+1}: ${cfg.name} (${POLYPHONY_PER_CHANNEL} voices)`);
    } catch(e) {
      console.error(`Ch ${ch+1}: failed to create ${cfg.name}:`, e.message);
      pools[ch] = null;
    }
  }

  const out = new RtWvOut(1, SAMPLE_RATE, 0, BUFFER_FRAMES, N_BUFFERS);
  console.log('Audio output started. Playing... Ctrl+C to stop.');

  const frames = new StkFrames(BUFFER_FRAMES, 1);
  const scratch = new StkFrames(BUFFER_FRAMES, 1);
  const active = pools.filter(Boolean);
  const block = new Float32Array(BUFFER_FRAMES);
  let frameCount = 0;
  const startTime = Date.now();

  try {
    for(;;) {
      // Process MIDI input
      for(let m = input.getMessage(); m.data.length; m = input.getMessage()) {
        const [st, data1, data2] = m.data;

        if(scriptArgs.includes('--debug'))
          console.log('midi', Array.from(m.data).join(' '));
        const status = st & 0xf0;
        const channel = st & 0x0f; // 0-15
        const pool = pools[channel];

        if(!pool)
          continue;

        if(status === 0x90 && data2 > 0) {
          // Note On
          pool.noteOn(data1, data2 / 127);
        } else if(status === 0x80 || (status === 0x90 && data2 === 0)) {
          // Note Off
          pool.noteOff(data1, data2 / 127);
        } else if(status === 0xB0) {
          // Control Change
          pool.controlChange(data1, data2);
        }
        // Pitch Bend (0xE0): STK instruments have no standard pitchBend method.
      }

      // One block: the mix of all sounding voices, scaled by the channel count
      block.fill(0);
      for(const pool of active)
        pool.render(block, scratch);
      for(let i = 0; i < BUFFER_FRAMES; i++)
        block[i] /= active.length || 1;

      frames.fromFloat32(block);
      out.tick(frames);
      frameCount += BUFFER_FRAMES;

      // Periodic status (every ~5 seconds)
      if(frameCount % (SAMPLE_RATE * 5) < BUFFER_FRAMES) {
        const elapsed = (Date.now() - startTime) / 1000;
        const clip = out.clipStatus() ? ' CLIP!' : '';
        console.log(`  ${elapsed.toFixed(1)}s frames=${frameCount}${clip}`);
      }
    }
  } catch(e) {
    if(e.name !== 'Error' || e.message !== 'Interrupted') {
      console.error('Error:', e.message);
    }
  } finally {
    out.stop();
    input.closePort();
    const elapsed = (Date.now() - startTime) / 1000;
    console.log(`\nStopped after ${elapsed.toFixed(1)}s, ${frameCount} frames.`);
  }
}

try {
  main();
} catch(e) {
  console.error(e.message);
  std.exit(1);
}