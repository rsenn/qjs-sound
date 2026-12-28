// stk-test: STK classes (generators, effects, filters, instruments) and
// namespaces (Generator, Filter, Effect, Stk, FM, Guitar, Twang, etc.),
// StkFrames, the toStringTag each instance carries, the function tables
// (BowTable, JetTable, ReedTable), Voicer, FileWvIn and FileLoop, and the
// regression checks of the stk binding.
import * as stk from 'stk';
import * as std from 'std';
import * as fs from 'fs';
import * as tinytest from '../tinytest.js';

const { assert, assertStrictEquals, eq, fail, tests } = tinytest;

// instruments load their waveforms relative to this (tests run from the repo root)
const RAWWAVES = 'third_party/stk/rawwaves/';
stk.Stk.setRawwavePath(RAWWAVES);

// same(a, b): deep equality through JSON, eq() compares with !=
const same = (a, b) => eq(JSON.stringify(a), JSON.stringify(b));

// samples of channel 0 of an StkFrames, as plain numbers
// loud(x, n): sum of |tick()| over n samples of an instrument
const loud = (x, n) => { let sum = 0; for(let i = 0; i < n; i++) sum += Math.abs(x.tick()); return sum; };
const channel0 = f => Array.from(f.toFloat32());
const close = (a, b) => assert(Math.abs(a - b) < 1e-6, a + ' != ' + b);

// near(a, b, eps): closeness for values computed in double precision
const near = (a, b, eps = 1e-9) => assert(Math.abs(a - b) < eps, a + ' != ' + b);
const tag = x => Object.prototype.toString.call(x);

// throwsAs(Type, fn, what): fn must throw an instance of Type
const throwsAs = (Type, fn, what) => {
  try {
    fn();
  } catch(e) {
    assert(e instanceof Type, `${what} threw ${e && e.name}: ${e && e.message}, expected ${Type.name}`);
    return e;
  }
  throw new Error(what + ' did not throw');
};

// the formulas of BowTable.h, JetTable.h and ReedTable.h
const bowTable = (x, offset = 0, slope = 0.1, min = 0.01, max = 0.98) =>
  Math.min(max, Math.max(min, Math.pow(Math.abs((x + offset) * slope) + 0.75, -4)));
const jetTable = x => Math.min(1, Math.max(-1, x * (x * x - 1)));
const reedTable = (x, offset = 0.6, slope = -0.8) => Math.min(1, Math.max(-1, offset + slope * x));
const TABLE_INPUTS = [-3, -1, -0.5, 0, 0.25, 0.5, 1, 2, 10];

// wav(samples, channels, rate): a 16-bit PCM WAV file from interleaved int16 values
function wav(samples, channels = 1, rate = 44100) {
  const bytes = samples.length * 2, b = new DataView(new ArrayBuffer(44 + bytes));
  const str = (o, s) => [...s].forEach((c, i) => b.setUint8(o + i, c.charCodeAt(0)));

  str(0, 'RIFF');
  b.setUint32(4, 36 + bytes, true);
  str(8, 'WAVEfmt ');
  b.setUint32(16, 16, true);
  b.setUint16(20, 1, true);
  b.setUint16(22, channels, true);
  b.setUint32(24, rate, true);
  b.setUint32(28, rate * channels * 2, true);
  b.setUint16(32, channels * 2, true);
  b.setUint16(34, 16, true);
  str(36, 'data');
  b.setUint32(40, bytes, true);
  samples.forEach((s, i) => b.setInt16(44 + i * 2, s, true));
  return new Uint8Array(b.buffer);
}

// withFile(bytes, fn): fn(path) with the bytes in a temporary file, removed afterwards
let tmpCount = 0;
function withFile(bytes, fn) {
  const path = `${process.env.TMPDIR || '/tmp'}/stk-test-${process.pid}-${tmpCount++}.dat`;

  fs.writeFileSync(path, bytes);
  try {
    return fn(path);
  } finally {
    fs.unlinkSync(path);
  }
}

// an 8 frame mono ramp; int16 / 32768 gives the values RAMP_F
const RAMP = [0, 8192, 16384, 24576, 16384, 8192, 0, -8192];
const RAMP_F = RAMP.map(v => v / 32768);
const ticks = (x, n) => Array.from({ length: n }, () => x.tick());

// stereo: frame i is (i + 1) * 1000 left, -(i + 1) * 1000 right
// (FileRead computes the frames of a 16 bit WAV as bytes / 16 / channels * 8,
// rounded down, so the test files hold a multiple of 8 frames)
const STEREO = Array.from({ length: 8 }, (v, i) => [(i + 1) * 1000, -(i + 1) * 1000]).flat();
const int16 = frames => channel0(frames).map(x => Math.round(x * 32768));

tests({
  'StkFrames construction and toStringTag'() {
    const f = new stk.StkFrames(10);
    eq(Object.prototype.toString.call(f), '[object StkFrames]');
  },

  'StkFrames size/channels/frames/sampleType getters'() {
    const f = new stk.StkFrames(10, 2);
    eq(f.size, 20);
    eq(f.channels, 2);
    eq(f.frames, 10);
    eq(f.sampleType, 'f64');
  },

  'StkFrames.resize'() {
    const f = new stk.StkFrames(10);
    f.resize(20, 2);
    eq(f.size, 40);
    eq(f.channels, 2);
    eq(f.frames, 20);
  },

  'StkFrames.getChannel returns Float32Array'() {
    const f = new stk.StkFrames(4, 2);
    const dst = new stk.StkFrames(4, 1);
    f.getChannel(0, dst, 0);
    assertStrictEquals(Object.prototype.toString.call(dst), '[object StkFrames]');
    eq(dst.size, 4);
  },

  'StkFrames.setChannel copies a channel of another StkFrames'() {
    const src = new stk.StkFrames(4, 1);
    src.fromFloat32(new Float32Array([0.25, 0.5, 0.75, 1]));
    const dst = new stk.StkFrames(4, 2);
    dst.setChannel(1, src, 0);
    const out = channel0(dst);
    same(out.filter((v, i) => i % 2 == 1), [0.25, 0.5, 0.75, 1]);
    same(out.filter((v, i) => i % 2 == 0), [0, 0, 0, 0]);
  },

  'StkFrames.setChannel rejects a non-StkFrames source'() {
    const f = new stk.StkFrames(4, 1);
    let err;
    try { f.setChannel(0, [0.1, 0.2, 0.3, 0.4], 0); } catch(e) { err = e; }
    assert(err instanceof TypeError);
  },

  'StkFrames.interpolate returns a number between frames'() {
    const f = new stk.StkFrames(4, 1);
    f.fromFloat32(new Float32Array([0, 1, 2, 3]));
    close(f.interpolate(1.5), 1.5);
  },

  'StkFrames.toFloat32/fromFloat32 round-trip'() {
    const f = new stk.StkFrames(4, 1);
    f.fromFloat32(new Float32Array([0.5, 0.25, 0.125, 1]));
    const f32 = f.toFloat32();
    assertStrictEquals(Object.prototype.toString.call(f32), '[object Float32Array]');
    same(Array.from(f32), [0.5, 0.25, 0.125, 1]);
  },

  'SineWave construction and toStringTag'() {
    const s = new stk.SineWave(44100, 1);
    eq(Object.prototype.toString.call(s), '[object SineWave]');
  },

  'SineWave.tick produces a non-zero signal after the first sample'() {
    const s = new stk.SineWave();
    s.tick(0);
    let sum = 0;
    for(let i = 0; i < 64; i++) sum += Math.abs(s.tick(0));
    assert(sum > 0);
  },

  'SineWave.tick returns a number'() {
    const s = new stk.SineWave(44100, 1);
    const val = s.tick(0.0);
    assert(typeof val === 'number');
  },

  'Echo construction and toStringTag'() {
    const e = new stk.Echo(0.3);
    eq(Object.prototype.toString.call(e), '[object Echo]');
  },

  'Echo.tick returns a number'() {
    const e = new stk.Echo(0.3);
    const val = e.tick(0.1);
    assert(typeof val === 'number');
  },

  'BiQuad construction and toStringTag'() {
    const b = new stk.BiQuad();
    eq(Object.prototype.toString.call(b), '[object BiQuad]');
  },

  'SineWave.setFrequency changes the period and reset restarts the phase'() {
    const s = new stk.SineWave();
    s.setFrequency(stk.Stk.sampleRate() / 4); // one cycle every 4 samples: 0, 1, 0, -1
    s.reset();
    const run = [s.tick(), s.tick(), s.tick(), s.tick()];
    close(run[0], 0); close(run[1], 1); close(run[2], 0); close(run[3], -1);
    s.reset();
    s.addPhaseOffset(0.25); // a quarter cycle ahead: starts at the peak
    close(s.tick(), 1);
  },

  'Blit.setFrequency/setHarmonics/reset are accepted'() {
    const b = new stk.Blit();
    b.setFrequency(220);
    b.setHarmonics(8);
    b.reset();
    assert(typeof b.tick() === 'number');
  },

  'generator setters throw TypeError on a generator that lacks them'() {
    let err;
    try { new stk.Noise().setFrequency(100); } catch(e) { err = e; }
    assert(err instanceof TypeError);
  },

  'Stk.sampleRate/setSampleRate round-trip'() {
    const old = stk.Stk.sampleRate();
    stk.Stk.setSampleRate(22050);
    eq(stk.Stk.sampleRate(), 22050);
    stk.Stk.setSampleRate(old);
    eq(stk.Stk.sampleRate(), old);
  },

  'Stk.setSampleRate rejects a non-positive rate'() {
    let err;
    try { stk.Stk.setSampleRate(0); } catch(e) { err = e; }
    assert(err instanceof RangeError);
  },

  'BiQuad.tick passes a sample through'() {
    const b = new stk.BiQuad();
    assert(typeof b.tick(0.1) === 'number');
  },

  'PitShift construction and toStringTag'() {
    const p = new stk.PitShift();
    eq(Object.prototype.toString.call(p), '[object PitShift]');
  },

  'NRev construction and toStringTag'() {
    const n = new stk.NRev(1.0);
    eq(Object.prototype.toString.call(n), '[object NRev]');
  },

  'Chorus construction and toStringTag'() {
    const c = new stk.Chorus(6000);
    eq(Object.prototype.toString.call(c), '[object Chorus]');
  },

  'FreeVerb construction and toStringTag'() {
    const f = new stk.FreeVerb();
    eq(Object.prototype.toString.call(f), '[object FreeVerb]');
  },

  'JCRev construction and toStringTag'() {
    const j = new stk.JCRev(1.0);
    eq(Object.prototype.toString.call(j), '[object JCRev]');
  },

  'Delay construction and toStringTag'() {
    const d = new stk.Delay(1000);
    eq(Object.prototype.toString.call(d), '[object Delay]');
  },

  'DelayA construction and toStringTag'() {
    const d = new stk.DelayA(1000);
    eq(Object.prototype.toString.call(d), '[object DelayA]');
  },

  'DelayL construction and toStringTag'() {
    const d = new stk.DelayL(1000);
    eq(Object.prototype.toString.call(d), '[object DelayL]');
  },

  'OnePole construction and toStringTag'() {
    const o = new stk.OnePole();
    eq(Object.prototype.toString.call(o), '[object OnePole]');
  },

  'OneZero construction and toStringTag'() {
    const o = new stk.OneZero();
    eq(Object.prototype.toString.call(o), '[object OneZero]');
  },

  'TwoPole construction and toStringTag'() {
    const t = new stk.TwoPole();
    eq(Object.prototype.toString.call(t), '[object TwoPole]');
  },

  'TwoZero construction and toStringTag'() {
    const t = new stk.TwoZero();
    eq(Object.prototype.toString.call(t), '[object TwoZero]');
  },

  'PoleZero construction and toStringTag'() {
    const p = new stk.PoleZero();
    eq(Object.prototype.toString.call(p), '[object PoleZero]');
  },

  'TapDelay construction and toStringTag'() {
    const t = new stk.TapDelay();
    eq(Object.prototype.toString.call(t), '[object TapDelay]');
  },

  'FormSwep construction and toStringTag'() {
    const f = new stk.FormSwep();
    eq(Object.prototype.toString.call(f), '[object FormSwep]');
  },

  'Iir construction and toStringTag'() {
    const i = new stk.Iir();
    eq(Object.prototype.toString.call(i), '[object Iir]');
  },

  'Fir construction and toStringTag'() {
    const f = new stk.Fir();
    eq(Object.prototype.toString.call(f), '[object Fir]');
  },

  'Noise construction and toStringTag'() {
    const n = new stk.Noise();
    eq(Object.prototype.toString.call(n), '[object Noise]');
  },

  'Envelope construction and toStringTag'() {
    const e = new stk.Envelope();
    eq(Object.prototype.toString.call(e), '[object Envelope]');
  },

  'Asymp construction and toStringTag'() {
    const a = new stk.Asymp();
    eq(Object.prototype.toString.call(a), '[object Asymp]');
  },

  'Generator namespace is an object, SineWave is exported flat'() {
    assert(typeof stk.Generator === 'object');
    assert(typeof stk.SineWave === 'function');
  },

  'Filter namespace is an object, BiQuad is exported flat'() {
    assert(typeof stk.Filter === 'object');
    assert(typeof stk.BiQuad === 'function');
  },

  'Effect namespace is an object, Echo is exported flat'() {
    assert(typeof stk.Effect === 'object');
    assert(typeof stk.Echo === 'function');
  },

  'Stk.setRawwavePath/rawwavePath round-trip'() {
    stk.Stk.setRawwavePath('/tmp/rawwaves/');
    eq(stk.Stk.rawwavePath(), '/tmp/rawwaves/');
    stk.Stk.setRawwavePath(RAWWAVES);
    eq(stk.Stk.rawwavePath(), RAWWAVES);
  },

  'FM namespace exists'() {
    assert(typeof stk.FM === 'object');
  },

  'Guitar construction and toStringTag'() {
    const g = new stk.Guitar(6);
    eq(Object.prototype.toString.call(g), '[object Guitar]');
  },

  'Twang construction and toStringTag'() {
    const t = new stk.Twang(44100);
    eq(Object.prototype.toString.call(t), '[object Twang]');
  },

  'ADSR construction and toStringTag'() {
    const a = new stk.ADSR();
    eq(Object.prototype.toString.call(a), '[object ADSR]');
  },

  'Blit construction and toStringTag'() {
    const b = new stk.Blit();
    eq(Object.prototype.toString.call(b), '[object Blit]');
  },

  'BlitSaw construction and toStringTag'() {
    const b = new stk.BlitSaw();
    eq(Object.prototype.toString.call(b), '[object BlitSaw]');
  },

  'BlitSquare construction and toStringTag'() {
    const b = new stk.BlitSquare();
    eq(Object.prototype.toString.call(b), '[object BlitSquare]');
  },

  'Clarinet construction and toStringTag'() {
    const c = new stk.Clarinet(44100);
    eq(Object.prototype.toString.call(c), '[object Clarinet]');
  },

  'Flute construction and toStringTag'() {
    const f = new stk.Flute(44100);
    eq(Object.prototype.toString.call(f), '[object Flute]');
  },

  'ModalBar construction and toStringTag'() {
    const m = new stk.ModalBar(44100);
    eq(Object.prototype.toString.call(m), '[object ModalBar]');
  },

  'Moog construction and toStringTag'() {
    const m = new stk.Moog(44100);
    eq(Object.prototype.toString.call(m), '[object Moog]');
  },

  'Rhodey construction and toStringTag'() {
    const r = new stk.Rhodey(44100);
    eq(Object.prototype.toString.call(r), '[object Rhodey]');
  },

  'Sitar construction and toStringTag'() {
    const s = new stk.Sitar(44100);
    eq(Object.prototype.toString.call(s), '[object Sitar]');
  },

  'StifKarp construction and toStringTag'() {
    const s = new stk.StifKarp(44100);
    eq(Object.prototype.toString.call(s), '[object StifKarp]');
  },

  'Wurley construction and toStringTag'() {
    const w = new stk.Wurley(44100);
    eq(Object.prototype.toString.call(w), '[object Wurley]');
  },

  'Recorder construction and toStringTag'() {
    const r = new stk.Recorder();
    eq(Object.prototype.toString.call(r), '[object Recorder]');
  },

  'SingWave construction and toStringTag'() {
    const s = new stk.SingWave(RAWWAVES + 'impuls10.raw', true);
    eq(Object.prototype.toString.call(s), '[object SingWave]');
  },

  'VoicForm construction and toStringTag'() {
    const v = new stk.VoicForm(44100);
    eq(Object.prototype.toString.call(v), '[object VoicForm]');
  },

  'Whistle construction and toStringTag'() {
    const w = new stk.Whistle(44100);
    eq(Object.prototype.toString.call(w), '[object Whistle]');
  },

  'TubeBell construction and toStringTag'() {
    const t = new stk.TubeBell(44100);
    eq(Object.prototype.toString.call(t), '[object TubeBell]');
  },

  'Tr909BassDrum construction and toStringTag'() {
    const t = new stk.Tr909BassDrum();
    eq(Object.prototype.toString.call(t), '[object Tr909BassDrum]');
  },

  'Tr909Percussion construction and toStringTag'() {
    const t = new stk.Tr909Percussion();
    eq(Object.prototype.toString.call(t), '[object Tr909Percussion]');
  },

  'TwinTDrum construction and toStringTag'() {
    const t = new stk.TwinTDrum();
    eq(Object.prototype.toString.call(t), '[object TwinTDrum]');
  },

  'PercFlut construction and toStringTag'() {
    const p = new stk.PercFlut(44100);
    eq(Object.prototype.toString.call(p), '[object PercFlut]');
  },

  'HevyMetl construction and toStringTag'() {
    const h = new stk.HevyMetl(44100);
    eq(Object.prototype.toString.call(h), '[object HevyMetl]');
  },

  'BeeThree construction and toStringTag'() {
    const b = new stk.BeeThree(44100);
    eq(Object.prototype.toString.call(b), '[object BeeThree]');
  },

  'FM setAdsr and setFeedback'() {
    // energy of the 0.3 s after noteOff: a long release keeps sounding
    const tail = (setup) => {
      const b = new stk.BeeThree(44100);
      setup?.(b);
      b.noteOn(220, 0.8);
      for(let i = 0; i < 4410; i++) b.tick();
      b.noteOff(0.5);
      let e = 0;
      for(let i = 0; i < 13230; i++) e += Math.abs(b.tick());
      return e;
    };
    const normal = tail();
    const long = tail((b) => { for(let i = 0; i < 4; i++) b.setAdsr(i, 0.005, 0.003, 1.0, 2.0); });
    assert(long > normal * 5, `long release ${long} vs default ${normal}`);

    const plain = new stk.BeeThree(44100), fed = new stk.BeeThree(44100);
    fed.setFeedback(0.9);
    for(const b of [plain, fed]) b.noteOn(220, 0.8);
    let diff = 0;
    for(let i = 0; i < 2000; i++) diff += Math.abs(plain.tick() - fed.tick());
    assert(diff > 0.01, 'setFeedback changes the sound');

    let err;
    try { plain.setAdsr(4, 0.1, 0.1, 0.5, 0.1); } catch(e) { err = e; }
    assert(err instanceof RangeError, 'operator index above 3');
    for(const C of [stk.Rhodey, stk.Wurley, stk.TubeBell, stk.HevyMetl, stk.PercFlut, stk.FMVoices]) {
      const f = new C(44100);
      f.setAdsr(0, 0.1, 0.1, 0.5, 0.1);
      f.setFeedback(0.2);
    }
  },

  'BlowBotl construction and toStringTag'() {
    const b = new stk.BlowBotl(44100);
    eq(Object.prototype.toString.call(b), '[object BlowBotl]');
  },

  'BlowHole construction and toStringTag'() {
    const b = new stk.BlowHole(44100);
    eq(Object.prototype.toString.call(b), '[object BlowHole]');
  },

  'Bowed construction and toStringTag'() {
    const b = new stk.Bowed(44100);
    eq(Object.prototype.toString.call(b), '[object Bowed]');
  },

  'Brass construction and toStringTag'() {
    const b = new stk.Brass(44100);
    eq(Object.prototype.toString.call(b), '[object Brass]');
  },

  'Cubic construction and toStringTag'() {
    const c = new stk.Cubic();
    eq(Object.prototype.toString.call(c), '[object Cubic]');
  },

  'FMVoices construction and toStringTag'() {
    const f = new stk.FMVoices(44100);
    eq(Object.prototype.toString.call(f), '[object FMVoices]');
  },

  'Mandolin construction and toStringTag'() {
    const m = new stk.Mandolin(44100);
    eq(Object.prototype.toString.call(m), '[object Mandolin]');
  },

  'Mesh2D construction and toStringTag'() {
    const m = new stk.Mesh2D(4, 4);
    eq(Object.prototype.toString.call(m), '[object Mesh2D]');
  },

  'Shakers construction and toStringTag'() {
    const s = new stk.Shakers();
    eq(Object.prototype.toString.call(s), '[object Shakers]');
  },

  'Simple construction and toStringTag'() {
    const s = new stk.Simple(44100);
    eq(Object.prototype.toString.call(s), '[object Simple]');
  },

  'LentPitShift construction and toStringTag'() {
    const l = new stk.LentPitShift();
    eq(Object.prototype.toString.call(l), '[object LentPitShift]');
  },

  'NRev construction and toStringTag (duplicate check)'() {
    const n = new stk.NRev(1.0);
    eq(Object.prototype.toString.call(n), '[object NRev]');
  },

  'PRCRev construction and toStringTag'() {
    const p = new stk.PRCRev();
    eq(Object.prototype.toString.call(p), '[object PRCRev]');
  },

  'RtAudio construction and toStringTag'() {
    const r = new stk.RtAudio();
    eq(Object.prototype.toString.call(r), '[object RtAudio]');
  },

  'RtMidiIn construction and toStringTag'() {
    let r;
    try {
      r = new stk.RtMidiIn();
    } catch(e) {
      // no ALSA sequencer (a phone, a container): nothing to construct
      if(!/ALSA sequencer/.test(e.message)) throw e;
      console.log('skip: ' + e.message);
      return;
    }
    eq(Object.prototype.toString.call(r), '[object RtMidiIn]');
  },

  'RtMidiOut construction and toStringTag'() {
    let r;
    try {
      r = new stk.RtMidiOut();
    } catch(e) {
      // no ALSA sequencer (a phone, a container): nothing to construct
      if(!/ALSA sequencer/.test(e.message)) throw e;
      console.log('skip: ' + e.message);
      return;
    }
    eq(Object.prototype.toString.call(r), '[object RtMidiOut]');
  },

  'Saxofony construction and toStringTag'() {
    const s = new stk.Saxofony(44100);
    eq(Object.prototype.toString.call(s), '[object Saxofony]');
  },

  'ADSR keyOn/keyOff drive attack, sustain and release; getState follows'() {
    const a = new stk.ADSR();
    a.setAllTimes(0.01, 0.01, 0.5, 0.01);
    eq(a.getState(), 4); // idle
    a.keyOn();
    eq(a.getState(), 0); // attack
    let v = 0;
    for(let i = 0; i < 1500; i++) v = a.tick();
    close(v, 0.5);
    eq(a.getState(), 2); // sustain
    a.keyOff();
    for(let i = 0; i < 1500; i++) v = a.tick();
    close(v, 0);
    eq(a.getState(), 4);
  },

  'ADSR setters are accepted and the other generators reject them'() {
    const a = new stk.ADSR();
    a.setAttackTime(0.1); a.setDecayTime(0.1); a.setReleaseTime(0.1); a.setSustainLevel(0.7);
    a.setAttackRate(0.01); a.setDecayRate(0.01); a.setReleaseRate(0.01); a.setAttackTarget(1);
    a.setTarget(0.5); a.setValue(0.25);
    close(a.tick(), 0.25);
    let err;
    try { new stk.SineWave().keyOn(); } catch(e) { err = e; }
    assert(err instanceof TypeError);
    err = undefined;
    try { a.setAllTimes(1, 2); } catch(e) { err = e; }
    assert(err instanceof TypeError);
  },

  'Envelope ramps to its target in setTime seconds (setTime is relative to the current target)'() {
    const e = new stk.Envelope();
    e.setTarget(1);       // before setTime: the rate is |target - value| / (time * sampleRate)
    e.setTime(0.01);
    let v = 0;
    for(let i = 0; i < 600; i++) v = e.tick();
    close(v, 1);
    eq(e.getState(), 0);
    e.keyOff(0.25);
    e.setTime(0.01);
    for(let i = 0; i < 600; i++) v = e.tick();
    close(v, 0.25);
    e.setValue(0.5);
    close(e.tick(), 0.5);
  },

  'Envelope keyOn with the default target and setRate'() {
    const e = new stk.Envelope();
    e.setRate(0.01);
    e.keyOn();
    let v = 0;
    for(let i = 0; i < 50; i++) v = e.tick();
    close(v, 0.5);
  },

  'Asymp keyOn approaches its target; setTau/setT60/setTime are accepted'() {
    const a = new stk.Asymp();
    a.setTau(0.001); a.setTime(0.01); a.setT60(0.01);
    a.setTarget(1);
    a.keyOn();
    let v = 0;
    for(let i = 0; i < 2000; i++) v = a.tick();
    close(v, 1);
    a.keyOff();
    for(let i = 0; i < 2000; i++) v = a.tick();
    close(v, 0);
    assert(typeof a.getState() === 'number');
  },

  'Delay delays by its length; setDelay/getDelay/getMaximumDelay'() {
    const d = new stk.Delay(3, 10);
    eq(d.getDelay(), 3);
    eq(d.getMaximumDelay(), 10);
    same([1, 0, 0, 0, 0, 0].map(x => d.tick(x)), [0, 0, 0, 1, 0, 0]);
    d.setDelay(5);
    eq(d.getDelay(), 5);
    d.setMaximumDelay(20);
    eq(d.getMaximumDelay(), 20);
  },

  'Delay tapIn/tapOut/addTo/nextOut/energy'() {
    const d = new stk.Delay(8, 10); // energy() sums the squares over the current delay length
    d.tapIn(2, 4);
    close(d.tapOut(4), 2);
    close(d.addTo(1, 4), 3);
    close(d.energy(), 9);
    close(d.nextOut(), 0);
  },

  'DelayA and DelayL take fractional delays'() {
    for(const C of [stk.DelayA, stk.DelayL]) {
      const d = new C(2.5, 10);
      close(d.getDelay(), 2.5);
      d.setDelay(4.5);
      close(d.getDelay(), 4.5);
      eq(d.getMaximumDelay(), 10);
      d.tapIn(1, 3);
      close(d.tapOut(3), 1);
      assert(typeof d.nextOut() === 'number');
    }
  },

  'TapDelay.setTapDelays/getTapDelays/setMaximumDelay'() {
    const t = new stk.TapDelay([1, 2], 10);
    same(t.getTapDelays(), [1, 2]);
    t.setTapDelays([3, 4, 5]);
    same(t.getTapDelays(), [3, 4, 5]);
    t.setMaximumDelay(20);
  },

  'Echo.setDelay and setMaximumDelay'() {
    const e = new stk.Echo(100);
    e.setMaximumDelay(200);
    e.setDelay(50);
    assert(typeof e.tick(1) === 'number');
    let err;
    try { new stk.Chorus().setDelay(1); } catch(x) { err = x; }
    assert(err instanceof TypeError);
  },

  'delay setters reject negative values and filters without them throw TypeError'() {
    for(const f of [() => new stk.Delay(-1), () => new stk.Delay(1, 10).setDelay(-1), () => new stk.Delay(1, 10).tapIn(1, -1)]) {
      let err;
      try { f(); } catch(e) { err = e; }
      assert(err instanceof RangeError);
    }
    let err;
    try { new stk.OnePole().tapOut(1); } catch(e) { err = e; }
    assert(err instanceof TypeError);
  },

  'wind instruments: setFrequency, startBlowing/stopBlowing, clear produce sound'() {
    for(const C of [stk.Clarinet, stk.Brass, stk.Whistle]) {
      const w = new C(C === stk.Brass || C === stk.Clarinet ? 20 : undefined);
      w.setFrequency(440);
      w.startBlowing(0.8, 0.05);
      assert(loud(w, 4000) > 0, 'no sound from ' + Object.prototype.toString.call(w));
      w.stopBlowing(0.05);
      w.clear();
    }
    // BlowBotl and Flute only sound after noteOn, which starts the breath with the right pressure
    const bottle = new stk.BlowBotl(); bottle.setFrequency(440); bottle.noteOn(440, 0.8);
    assert(loud(bottle, 4000) > 0);
    bottle.stopBlowing(0.05); bottle.startBlowing(0.5, 0.01); bottle.clear();
    const rec = new stk.Recorder(); rec.setFrequency(440); rec.setBlowPressure(0.5); rec.setVibratoGain(0.1); rec.setVibratoFrequency(5);
    rec.setNoiseGain(0.1); rec.setBreathCutoff(5000); rec.setSoftness(0.5); rec.noteOn(440, 0.8);
    assert(loud(rec, 4000) > 0);
    rec.stopBlowing(0.05); rec.startBlowing(0.5, 0.01);
  },

  'Flute, BlowHole and Saxofony take their own controls'() {
    const f = new stk.Flute(100); f.setJetReflection(0.5); f.setEndReflection(0.5); f.setJetDelay(0.5); f.setFrequency(440);
    f.noteOn(440, 0.8); assert(loud(f, 4000) > 0); f.stopBlowing(0.05); f.startBlowing(0.8, 0.05);
    const h = new stk.BlowHole(100); h.setTonehole(0.5); h.setVent(0.5); h.setFrequency(440); h.startBlowing(0.8, 0.05);
    const s = new stk.Saxofony(100); s.setBlowPosition(0.3); s.setFrequency(440); s.startBlowing(0.8, 0.05);
    const b = new stk.Brass(100); b.setLip(440);
  },

  'plucked strings: pluck produces sound'() {
    for(const C of [stk.Plucked, stk.StifKarp]) {
      const p = new C(100);
      p.setFrequency(220);
      p.pluck(0.8);
      assert(loud(p, 2000) > 0, 'no sound from ' + Object.prototype.toString.call(p));
    }
    const sitar = new stk.Sitar(100); // its output gain is set by noteOn, pluck alone is silent
    sitar.setFrequency(220); sitar.noteOn(220, 0.8); sitar.pluck(0.8);
    assert(loud(sitar, 2000) > 0);
    const m = new stk.Mandolin(100);
    m.setFrequency(220); m.setDetune(0.99); m.setBodySize(1); m.setPluckPosition(0.4);
    m.pluck(0.8); m.pluck(0.8, 0.3);
    assert(loud(m, 2000) > 0);
    const k = new stk.StifKarp(100); k.setStretch(0.5); k.setPickupPosition(0.2); k.setBaseLoopGain(0.995);
  },

  'bowed instruments: startBowing/stopBowing, setVibrato, setPreset'() {
    const b = new stk.Bowed(100);
    b.setFrequency(220); b.setVibrato(0.1); b.startBowing(0.8, 0.05);
    assert(loud(b, 4000) > 0);
    b.stopBowing(0.05);
    const w = new stk.BandedWG();
    w.setPreset(1); w.setStrikePosition(0.5); w.setFrequency(220); w.startBowing(0.8, 0.05); w.pluck(0.5); w.stopBowing(0.05);
  },

  'ModalBar strike/damp and the Modal controls'() {
    const m = new stk.ModalBar();
    m.setPreset(2); m.setStickHardness(0.5); m.setStrikePosition(0.5); m.setModulationDepth(0.1);
    m.setMasterGain(1); m.setDirectGain(0.5); m.setModeGain(0, 0.5); m.setRatioAndRadius(0, 1, 0.99);
    m.setFrequency(440);
    m.strike(0.8);
    assert(loud(m, 2000) > 0);
    m.damp(0.5);
    m.clear();
  },

  'Resonate and Simple keyOn/keyOff'() {
    const r = new stk.Resonate();
    r.setResonance(440, 0.9); r.setNotch(1000, 0.9); r.setEqualGainZeroes();
    r.keyOn();
    assert(loud(r, 2000) > 0);
    r.keyOff();
    const s = new stk.Simple(); s.setFrequency(440); s.keyOn(); s.keyOff();
  },

  'Moog modulation controls'() {
    const m = new stk.Moog();
    m.setFrequency(220); m.setModulationSpeed(5); m.setModulationDepth(0.1);
    m.noteOn(220, 0.8);
    assert(loud(m, 2000) > 0);
  },

  'Mesh2D setters, inputTick and energy'() {
    const m = new stk.Mesh2D(4, 4);
    m.setNX(5); m.setNY(5); m.setInputPosition(0.3, 0.3); m.setDecay(0.99);
    assert(typeof m.inputTick(1) === 'number');
    assert(m.energy() >= 0);
    m.clear();
  },

  'VoicForm setPhoneme returns whether the phoneme exists'() {
    const v = new stk.VoicForm();
    eq(v.setPhoneme('eee'), true);
    eq(v.setPhoneme('no such phoneme'), false);
    v.setVoiced(1); v.setUnVoiced(0.1); v.setFilterSweepRate(0, 0.01); v.setPitchSweepRate(0.01); v.setFrequency(220);
    v.quiet();
  },

  'instrument controls throw TypeError on instruments that lack them'() {
    for(const f of [() => new stk.Drummer().setFrequency(440), () => new stk.Shakers().pluck(1), () => new stk.Clarinet(20).setPhoneme('eee'),
                    () => new stk.Moog().strike(1)]) {
      let err;
      try { f(); } catch(e) { err = e; }
      assert(err instanceof TypeError);
    }
    let err;
    try { new stk.Clarinet(20).startBlowing(1); } catch(e) { err = e; }
    assert(err instanceof TypeError); // needs amplitude and rate
  },

  'FM instruments: keyOn/keyOff, setFrequency, setRatio, setGain, controls, clear'() {
    for(const C of [stk.Rhodey, stk.Wurley, stk.BeeThree, stk.TubeBell, stk.HevyMetl, stk.PercFlut, stk.FMVoices]) {
      const f = new C();
      f.setFrequency(220); f.setRatio(1, 2); f.setGain(0, 0.5); f.setModulationSpeed(5); f.setModulationDepth(0.1);
      f.setControl1(0.5); f.setControl2(0.5);
      f.keyOn();
      assert(loud(f, 2000) > 0, 'no sound from ' + Object.prototype.toString.call(f));
      f.keyOff();
      f.clear();
    }
    let err;
    try { new stk.Rhodey().setRatio(4, 1); } catch(e) { err = e; }
    assert(err instanceof RangeError);
  },

  'Guitar controls and the string argument'() {
    const g = new stk.Guitar(6);
    g.setPluckPosition(0.5); g.setPluckPosition(0.5, 1); g.setLoopGain(0.995); g.setLoopGain(0.995, 2);
    g.setFrequency(110, 0); g.setFrequency(147, 1);
    g.noteOn(110, 0.8, 0);
    assert(loud(g, 2000) > 0);
    g.noteOff(0.5, 0);
    g.controlChange(2, 64, 1);
    g.clear();
  },

  'Twang setLowestFrequency, setLoopFilter and clear'() {
    const t = new stk.Twang(100);
    t.setLowestFrequency(50); t.setLoopFilter([0.5, 0.5]); t.setFrequency(220);
    t.clear();
    let err;
    try { t.setLoopFilter(5); } catch(e) { err = e; }
    assert(err instanceof TypeError);
  },

  'OnePole.setPole and setGain change the output'() {
    const o = new stk.OnePole();
    o.setPole(0.5);
    o.setGain(2);
    close(o.getGain(), 2);
    const a = o.tick(1);
    o.clear();
    o.setGain(1);
    assert(Math.abs(o.tick(1) - a) > 1e-9);
  },

  'OneZero.setZero, TwoPole.setResonance, TwoZero.setNotch, PoleZero.setAllpass/setBlockZero tick'() {
    const o = new stk.OneZero(); o.setZero(-0.5); assert(typeof o.tick(0.1) === 'number');
    const t = new stk.TwoPole(); t.setResonance(440, 0.9, true); assert(typeof t.tick(0.1) === 'number');
    const z = new stk.TwoZero(); z.setNotch(440, 0.9); assert(typeof z.tick(0.1) === 'number');
    const p = new stk.PoleZero(); p.setAllpass(0.5); p.setBlockZero(); p.setBlockZero(0.9);
    assert(typeof p.tick(0.1) === 'number');
  },

  'setCoefficients takes the coefficient count of its filter'() {
    const o = new stk.OnePole(); o.setCoefficients(1, -0.5); o.setCoefficients(1, -0.5, true);
    const z = new stk.OneZero(); z.setCoefficients(0.5, 0.5);
    const tp = new stk.TwoPole(); tp.setCoefficients(1, -0.2, 0.1);
    const tz = new stk.TwoZero(); tz.setCoefficients(1, 0.5, 0.25);
    const pz = new stk.PoleZero(); pz.setCoefficients(1, 0.5, -0.2);
    const b = new stk.BiQuad(); b.setCoefficients(1, 0, 0, 0, 0);
    close(b.tick(0.5), 0.5);
    let err;
    try { o.setCoefficients(1); } catch(e) { err = e; }
    assert(err instanceof TypeError);
  },

  'BiQuad filter designs and setEqualGainZeroes'() {
    const b = new stk.BiQuad();
    b.setLowPass(1000); b.setLowPass(1000, 0.5); b.setHighPass(1000); b.setBandPass(1000, 1);
    b.setBandReject(1000, 1); b.setAllPass(1000, 1); b.setResonance(440, 0.9); b.setNotch(440, 0.9);
    b.setEqualGainZeroes();
    assert(typeof b.tick(0.1) === 'number');
  },

  'filter setters throw TypeError on a filter that lacks them'() {
    let err;
    try { new stk.Delay().setPole(0.5); } catch(e) { err = e; }
    assert(err instanceof TypeError);
  },

  'OnePole tick returns a number'() {
    const o = new stk.OnePole();
    const val = o.tick(0.1);
    assert(typeof val === 'number');
  },

  'OneZero tick returns a number'() {
    const o = new stk.OneZero();
    const val = o.tick(0.1);
    assert(typeof val === 'number');
  },

  'TwoPole tick returns a number'() {
    const t = new stk.TwoPole();
    const val = t.tick(0.1);
    assert(typeof val === 'number');
  },

  'TwoZero tick returns a number'() {
    const t = new stk.TwoZero();
    const val = t.tick(0.1);
    assert(typeof val === 'number');
  },

  'PoleZero tick returns a number'() {
    const p = new stk.PoleZero();
    const val = p.tick(0.1);
    assert(typeof val === 'number');
  },

  // ---- regression checks ------------------------------------------------

  // BUGS stk-tostringtag-array-out-of-enum-order: new stk.BlitSaw() reported
  // "[object Blit]" because the ctor_def table did not follow the INSTANCE enum
  'every generator and effect reports its own toStringTag'() {
    for(const name of ['BlitSaw', 'BlitSquare', 'Blit', 'PitShift', 'PRCRev']) eq(tag(new stk[name]()), `[object ${name}]`);
  },

  'RtWvIn, InetWvIn, RtWvOut and InetWvOut are exported with their own prototype'() {
    // needs no audio device: the classes are inspected, not constructed
    for(const [name, method] of [['RtWvIn', 'start'], ['InetWvIn', 'listen'], ['RtWvOut', 'start'], ['InetWvOut', 'connect']]) {
      const C = stk[name];

      eq(typeof C, 'function');
      eq(typeof C.prototype[method], 'function');
      eq(typeof Object.getPrototypeOf(C.prototype).tick, 'function');
    }
  },

  // new MidiFileIn() failing, then new Flute() failing, used to give the
  // second message the text of the first: oStream_ was never cleared
  'an stk error message does not carry the text of earlier errors'() {
    const message = fn => throwsAs(Error, fn, 'constructor').message;

    message(() => new stk.MidiFileIn()); // TypeError path (js_stk_throw)
    assert(!message(() => new stk.Flute()).includes('MidiFileIn'), 'stale MidiFileIn text'); // RangeError path (js_throw_stkerror)

    message(() => new stk.Flute());
    assert(!message(() => new stk.MidiFileIn()).includes('Flute'), 'stale Flute text');
  },

  // ---- BowTable, JetTable, ReedTable (stk::Function) ----------------------

  'tables are constructible and carry their toStringTag'() {
    eq(tag(new stk.BowTable()), '[object BowTable]');
    eq(tag(new stk.JetTable()), '[object JetTable]');
    eq(tag(new stk.ReedTable()), '[object ReedTable]');
  },

  'tables can be subclassed'() {
    class MyBow extends stk.BowTable {}
    const t = new MyBow();

    assert(t instanceof stk.BowTable, 'instanceof BowTable');
    near(t.tick(0), bowTable(0));
  },

  'JetTable.tick is the clamped cubic x * (x * x - 1)'() {
    const t = new stk.JetTable();

    for(const x of TABLE_INPUTS) near(t.tick(x), jetTable(x));
    eq(t.tick(2), 1);
    eq(t.tick(-2), -1);
  },

  'BowTable.tick follows the friction curve with the default settings'() {
    const t = new stk.BowTable();

    for(const x of TABLE_INPUTS) near(t.tick(x), bowTable(x));
    eq(t.tick(0), 0.98); // 0.75 ** -4 is above the maximum output
    eq(t.tick(1e6), 0.01); // and a huge difference falls to the minimum
  },

  'ReedTable.tick is offset + slope * x, clamped to -1..1'() {
    const t = new stk.ReedTable();

    for(const x of TABLE_INPUTS) near(t.tick(x), reedTable(x));
    near(t.tick(0), 0.6);
    eq(t.tick(-5), 1);
    eq(t.tick(5), -1);
  },

  'table.tick(StkFrames) applies the table to every sample and returns the same frames'() {
    for(const [Table, f] of [[stk.BowTable, bowTable], [stk.JetTable, jetTable], [stk.ReedTable, reedTable]]) {
      const frames = new stk.StkFrames(TABLE_INPUTS.length, 1);
      frames.fromFloat32(new Float32Array(TABLE_INPUTS));

      assert(new Table().tick(frames) === frames, Table.name + ' returns its argument');

      const got = channel0(frames);
      TABLE_INPUTS.forEach((x, i) => close(got[i], f(Math.fround(x))));
    }
  },

  // stk's own BowTable::tick(StkFrames&) limits the output to 1 only; the binding loops tick(x)
  'BowTable.tick(StkFrames) honours minOutput and maxOutput like tick(x)'() {
    const t = new stk.BowTable();
    t.setMinOutput(0.3);
    t.setMaxOutput(0.5);

    const frames = new stk.StkFrames(3, 1);
    frames.fromFloat32(new Float32Array([0, 1e6, 3]));
    t.tick(frames);

    const got = channel0(frames);
    close(got[0], 0.5);
    close(got[1], 0.3);
    close(got[2], bowTable(3, 0, 0.1, 0.3, 0.5));
  },

  'table.tick(StkFrames, channel) touches only that channel'() {
    const frames = new stk.StkFrames(3, 2);
    frames.fromFloat32(new Float32Array([5, 0.5, 5, 0.5, 5, 0.5]));
    new stk.JetTable().tick(frames, 1);

    const got = channel0(frames);
    eq(got.filter((v, i) => i % 2 == 0).join(), '5,5,5');
    got.filter((v, i) => i % 2 == 1).forEach(v => close(v, jetTable(0.5)));
  },

  'table.tick(StkFrames, channel) rejects a channel the frames do not have'() {
    throwsAs(RangeError, () => new stk.JetTable().tick(new stk.StkFrames(4, 1), 1), 'tick(frames, 1) on mono frames');
  },

  'BowTable setters change the curve'() {
    const t = new stk.BowTable();

    t.setOffset(0.3);
    for(const x of TABLE_INPUTS) near(t.tick(x), bowTable(x, 0.3));

    t.setSlope(0.5);
    for(const x of TABLE_INPUTS) near(t.tick(x), bowTable(x, 0.3, 0.5));

    t.setMinOutput(0.2);
    t.setMaxOutput(0.4);
    for(const x of TABLE_INPUTS) near(t.tick(x), bowTable(x, 0.3, 0.5, 0.2, 0.4));
    eq(t.tick(100), 0.2);
    eq(t.tick(0), 0.4);
  },

  'ReedTable setters change the curve'() {
    const t = new stk.ReedTable();

    t.setOffset(0.1);
    t.setSlope(-0.5);
    for(const x of TABLE_INPUTS) near(t.tick(x), reedTable(x, 0.1, -0.5));
  },

  'table setters reject a table that does not have them'() {
    const jt = new stk.JetTable();

    throwsAs(TypeError, () => jt.setOffset(1), 'JetTable.setOffset');
    throwsAs(TypeError, () => jt.setSlope(1), 'JetTable.setSlope');
    throwsAs(TypeError, () => jt.setMinOutput(1), 'JetTable.setMinOutput');
    throwsAs(TypeError, () => new stk.ReedTable().setMinOutput(1), 'ReedTable.setMinOutput');
    throwsAs(TypeError, () => new stk.ReedTable().setMaxOutput(1), 'ReedTable.setMaxOutput');
    throwsAs(TypeError, () => new stk.BowTable().setA1(1), 'BowTable.setA1');
  },

  'table setters without an argument throw a TypeError'() {
    const t = new stk.BowTable();

    for(const m of ['setOffset', 'setSlope', 'setMinOutput', 'setMaxOutput']) throwsAs(TypeError, () => t[m](), m);
  },

  'a table method called on another object throws'() {
    throwsAs(TypeError, () => stk.BowTable.prototype.setOffset.call({}, 1), 'setOffset on {}');
  },

  'Cubic still works next to the new tables'() {
    const c = new stk.Cubic();
    eq(tag(c), '[object Cubic]');

    c.setGain(2);
    c.setA1(0.5);
    assert(Number.isFinite(c.tick(0.5)), 'Cubic.tick is finite');
  },

  // ---- Voicer -------------------------------------------------------------

  'Voicer construction, toStringTag and defaults'() {
    const v = new stk.Voicer();

    eq(tag(v), '[object Voicer]');
    eq(v.channelsOut, 1);
    same(v.lastFrame, [0]);
    eq(v.tick(), 0);
    eq(v.lastOut(), 0);
  },

  'Voicer can be subclassed'() {
    class MyVoicer extends stk.Voicer {}
    const v = new MyVoicer(0.5);

    assert(v instanceof stk.Voicer, 'instanceof Voicer');
    eq(v.noteOn(60, 100), -1);
  },

  'Voicer rejects a negative decay time'() {
    throwsAs(Error, () => new stk.Voicer(-1), 'new Voicer(-1)');
  },

  'Voicer without instruments gives no tag and no sound'() {
    const v = new stk.Voicer();

    eq(v.noteOn(60, 100), -1);
    eq(loud(v, 100), 0);
  },

  'Voicer.addInstrument takes any stk instrument'() {
    const v = new stk.Voicer();

    eq(v.addInstrument(new stk.Clarinet()), undefined);
    eq(v.addInstrument(new stk.Rhodey()), undefined); // an FM instrument
    eq(v.addInstrument(new stk.Plucked(), 3), undefined); // with a group
    assert(v.noteOn(60, 100) >= 0, 'a voice was found');
  },

  'Voicer.addInstrument rejects what is not an instrument or already added'() {
    const v = new stk.Voicer();
    const c = new stk.Clarinet();

    v.addInstrument(c);
    throwsAs(TypeError, () => v.addInstrument(c), 'adding an instrument twice');
    throwsAs(TypeError, () => v.addInstrument({}), 'adding {}');
    throwsAs(TypeError, () => v.addInstrument(new stk.Guitar()), 'adding a Guitar (not an Instrmnt)');
    throwsAs(TypeError, () => v.addInstrument(), 'adding nothing');
    throwsAs(TypeError, () => v.addInstrument(42), 'adding a number');
  },

  'Voicer.noteOn hands out unique tags and takes over the oldest voice when all are busy'() {
    const v = new stk.Voicer();

    v.addInstrument(new stk.Clarinet());
    v.addInstrument(new stk.Plucked());

    const tags = [v.noteOn(60, 100), v.noteOn(64, 100), v.noteOn(67, 100)];

    assert(tags.every(t => t >= 0), 'every note got a voice: ' + tags);
    eq(new Set(tags).size, 3);
    assert(tags[0] < tags[1] && tags[1] < tags[2], 'tags increase: ' + tags);
  },

  'Voicer sounds after noteOn and is silent after noteOff plus the decay time'() {
    const v = new stk.Voicer(0.001);

    v.addInstrument(new stk.Clarinet());
    eq(loud(v, 50), 0);

    v.noteOn(60, 100);
    assert(loud(v, 2000) > 0, 'sounds after noteOn');

    v.noteOff(60, 64);
    loud(v, 200);
    eq(v.tick(), 0);
    eq(v.lastOut(), 0);
  },

  'Voicer.noteOffTag silences the voice of that tag only'() {
    const v = new stk.Voicer(0.001);

    v.addInstrument(new stk.Clarinet());
    v.addInstrument(new stk.Clarinet());

    const a = v.noteOn(60, 100), b = v.noteOn(64, 100);

    v.noteOffTag(a, 64);
    loud(v, 200);
    assert(loud(v, 2000) > 0, 'the voice of the other tag still sounds');

    v.noteOffTag(b, 64);
    loud(v, 200);
    eq(v.tick(), 0);
  },

  'Voicer groups: a note goes only to an instrument of its group'() {
    const v = new stk.Voicer(0.001);

    v.addInstrument(new stk.Clarinet(), 0);
    v.addInstrument(new stk.Clarinet(), 1);

    eq(v.noteOn(60, 100, 2), -1); // no instrument in group 2
    assert(v.noteOn(60, 100, 1) >= 0, 'group 1 has a voice');

    v.noteOff(60, 100, 0); // wrong group: group 1 keeps sounding
    assert(loud(v, 2000) > 0, 'still sounding');

    v.noteOff(60, 100, 1);
    loud(v, 200);
    eq(v.tick(), 0);
  },

  'Voicer.silence stops every voice'() {
    const v = new stk.Voicer(0.001);

    v.addInstrument(new stk.Clarinet());
    v.addInstrument(new stk.Clarinet());
    v.noteOn(60, 100);
    v.noteOn(64, 100);
    assert(loud(v, 2000) > 0, 'sounds');

    // silence() sends a noteOff to every voice: they decay, they are not cut
    const before = loud(v, 500);

    v.silence();
    loud(v, 40000);
    assert(loud(v, 500) < before / 100, 'decayed to almost nothing');
  },

  'Voicer.removeInstrument removes it from the ensemble'() {
    const v = new stk.Voicer();
    const c = new stk.Clarinet();

    v.addInstrument(c);
    eq(v.removeInstrument(c), true);
    eq(v.removeInstrument(c), false); // already gone
    eq(v.removeInstrument(new stk.Clarinet()), false); // never added
    eq(v.noteOn(60, 100), -1);
    throwsAs(TypeError, () => v.removeInstrument({}), 'removing {}');

    v.addInstrument(c); // can be added again
    assert(v.noteOn(60, 100) >= 0, 'voice after re-adding');
  },

  'Voicer.tick(StkFrames) fills the frames and returns them'() {
    const v = new stk.Voicer();
    const frames = new stk.StkFrames(256, 1);

    v.addInstrument(new stk.Clarinet());
    v.noteOn(60, 100);

    assert(v.tick(frames) === frames, 'returns its argument');
    assert(channel0(frames).some(x => x != 0), 'frames have sound');
    assert(channel0(frames).every(Number.isFinite), 'frames are finite');
  },

  'Voicer.tick(StkFrames, channel) writes only that channel'() {
    const v = new stk.Voicer();
    const frames = new stk.StkFrames(256, 2);

    v.addInstrument(new stk.Clarinet());
    v.noteOn(60, 100);
    v.tick(frames, 1);

    const out = channel0(frames);
    assert(out.filter((x, i) => i % 2 == 0).every(x => x == 0), 'channel 0 untouched');
    assert(out.filter((x, i) => i % 2 == 1).some(x => x != 0), 'channel 1 has sound');
  },

  'Voicer.tick and lastOut reject a channel it does not have'() {
    const v = new stk.Voicer();

    throwsAs(RangeError, () => v.tick(1), 'tick(1)');
    throwsAs(RangeError, () => v.tick(-1), 'tick(-1)');
    throwsAs(RangeError, () => v.lastOut(1), 'lastOut(1)');
    throwsAs(RangeError, () => v.tick(new stk.StkFrames(4, 1), 1), 'tick(frames, 1) on mono frames');
  },

  'Voicer controls by group and by tag keep it running'() {
    const v = new stk.Voicer();

    v.addInstrument(new stk.Clarinet());

    const t = v.noteOn(60, 100);

    eq(v.pitchBend(8192), undefined);
    eq(v.pitchBend(10000, 0), undefined);
    eq(v.pitchBendTag(t, 9000), undefined);
    eq(v.setFrequency(62), undefined);
    eq(v.setFrequency(62, 0), undefined);
    eq(v.setFrequencyTag(t, 64), undefined);
    eq(v.controlChange(2, 64), undefined);
    eq(v.controlChange(2, 64, 0), undefined);
    eq(v.controlChangeTag(t, 2, 64), undefined);

    const sum = loud(v, 500);
    assert(Number.isFinite(sum) && sum > 0, 'still sounds: ' + sum);
  },

  'Voicer methods check their argument count and their this'() {
    const v = new stk.Voicer();

    throwsAs(TypeError, () => v.noteOn(60), 'noteOn(60)');
    throwsAs(TypeError, () => v.noteOff(60), 'noteOff(60)');
    throwsAs(TypeError, () => v.noteOffTag(1), 'noteOffTag(1)');
    throwsAs(TypeError, () => v.controlChangeTag(1, 2), 'controlChangeTag(1, 2)');
    throwsAs(TypeError, () => stk.Voicer.prototype.silence.call({}), 'silence on {}');
  },

  'Voicer keeps its instruments alive after the JS references are gone'() {
    const v = new stk.Voicer();

    (() => {
      v.addInstrument(new stk.Clarinet());
      v.addInstrument(new stk.Rhodey());
    })();
    std.gc();

    assert(v.noteOn(60, 100) >= 0, 'voice');
    assert(loud(v, 2000) > 0, 'sounds');
  },

  // ---- FileWvIn -------------------------------------------------------------

  'FileWvIn without a file is empty and silent'() {
    const w = new stk.FileWvIn();

    eq(tag(w), '[object FileWvIn]');
    eq(w.isOpen(), false);
    eq(w.isFinished(), true);
    eq(w.channelsOut, 0);
    eq(w.getSize(), 0);
    eq(w.tick(), 0);
    eq(w.lastOut(), 0);
    same(w.lastFrame, []);

    const frames = new stk.StkFrames(4, 1);
    frames.fromFloat32(new Float32Array([1, 2, 3, 4]));
    assert(w.tick(frames) === frames, 'returns its argument');
    same(channel0(frames), [1, 2, 3, 4]);
  },

  'FileWvIn can be subclassed and inherits tick from WvIn'() {
    class MyFile extends stk.FileWvIn {}

    assert(new MyFile() instanceof stk.FileWvIn, 'instanceof FileWvIn');
    eq(typeof Object.getPrototypeOf(stk.FileWvIn.prototype).tick, 'function');
  },

  'FileWvIn reads size, rate, channels and the samples of a WAV'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const w = new stk.FileWvIn(path, false, false); // no normalizing

      eq(w.getSize(), 8);
      eq(w.getFileRate(), 44100);
      eq(w.channelsOut, 1);
      eq(w.isFinished(), false);
      eq(w.isOpen(), false); // a file that fits in memory is closed after loading
      same(ticks(w, 8), RAMP_F);
      eq(w.lastOut(), RAMP_F[7]);
      same(w.lastFrame, [RAMP_F[7]]);

      eq(w.tick(), 0); // past the end
      eq(w.isFinished(), true);
      eq(w.tick(), 0);
    });
  },

  'FileWvIn normalizes to a peak of 1 by default'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const w = new stk.FileWvIn(path);

      ticks(w, 8).forEach((v, i) => near(v, RAMP_F[i] / 0.75));
    });
  },

  'FileWvIn.normalize(peak) rescales the data'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const w = new stk.FileWvIn(path, false, false);

      w.normalize(0.5);
      ticks(w, 8).forEach((v, i) => near(v, RAMP_F[i] / 0.75 * 0.5));

      w.reset();
      w.normalize();
      ticks(w, 8).forEach((v, i) => near(v, RAMP_F[i] / 0.75));
    });
  },

  'FileWvIn.reset rewinds to the first frame'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const w = new stk.FileWvIn(path, false, false);

      ticks(w, 5);
      w.reset();
      eq(w.isFinished(), false);
      same(ticks(w, 3), RAMP_F.slice(0, 3));
    });
  },

  'FileWvIn.setRate reads faster or slower, with interpolation'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const w = new stk.FileWvIn(path, false, false);

      w.setRate(2);
      w.reset();
      same(ticks(w, 4), [RAMP_F[0], RAMP_F[2], RAMP_F[4], RAMP_F[6]]);

      w.setRate(0.5);
      w.reset();
      ticks(w, 4).forEach((v, i) => near(v, [0, 0.125, 0.25, 0.375][i]));

      w.setInterpolate(false); // the time index is truncated
      w.reset();
      same(ticks(w, 4), [RAMP_F[0], RAMP_F[0], RAMP_F[1], RAMP_F[1]]);
    });
  },

  'FileWvIn.setRate with a negative rate reads backwards'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const w = new stk.FileWvIn(path, false, false);

      w.setRate(-1);
      w.reset();
      w.addTime(7); // start at the last frame
      same(ticks(w, 3), [RAMP_F[7], RAMP_F[6], RAMP_F[5]]);
    });
  },

  'FileWvIn.addTime moves the read position'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const w = new stk.FileWvIn(path, false, false);

      w.addTime(3);
      same(ticks(w, 2), [RAMP_F[3], RAMP_F[4]]);

      w.addTime(100); // beyond the end
      w.tick();
      eq(w.isFinished(), true);
    });
  },

  'FileWvIn.closeFile empties it again'() {
    withFile(wav(RAMP), path => {
      const w = new stk.FileWvIn(path);

      w.closeFile();
      eq(w.channelsOut, 0);
      eq(w.getSize(), 0);
      eq(w.isFinished(), true);
      eq(w.tick(), 0);
    });
  },

  'FileWvIn.openFile loads another file into the same object'() {
    stk.Stk.setSampleRate(44100);
    const LONG = Array.from({ length: 16 }, (v, i) => (i + 1) * 100);

    withFile(wav(RAMP), a => withFile(wav(LONG), b => {
      const w = new stk.FileWvIn(a, false, false);

      w.openFile(b, false, false);
      eq(w.getSize(), 16);
      same(ticks(w, 16), LONG.map(v => v / 32768));

      w.openFile(a, false, false);
      eq(w.getSize(), 8);
    }));
  },

  'FileWvIn.openFile needs a file name'() {
    throwsAs(TypeError, () => new stk.FileWvIn().openFile(), 'openFile()');
  },

  'FileWvIn throws for a file that does not exist, in the constructor and in openFile'() {
    const path = '/nonexistent/stk-test.wav';

    assert(throwsAs(Error, () => new stk.FileWvIn(path), 'new FileWvIn(missing)').message.includes(path), 'message names the file');

    const w = new stk.FileWvIn();
    throwsAs(Error, () => w.openFile(path), 'openFile(missing)');
    eq(w.channelsOut, 0); // the failed open left it empty
  },

  'FileWvIn reads a file in chunks when it is longer than the threshold'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const w = new stk.FileWvIn(path, false, false, 4, 4); // chunkThreshold 4, chunkSize 4

      eq(w.getSize(), 8);
      eq(w.isOpen(), true); // the file stays open while chunking
      same(ticks(w, 8), RAMP_F);

      w.closeFile();
      eq(w.isOpen(), false);
    });
  },

  'FileWvIn reads an stk RAW file (16 bit, big endian, 22050 Hz)'() {
    const bytes = new Uint8Array(RAMP.length * 2), dv = new DataView(bytes.buffer);

    RAMP.forEach((v, i) => dv.setInt16(i * 2, v, false));
    withFile(bytes, path => {
      const w = new stk.FileWvIn(path, true, false); // raw = true

      eq(w.getFileRate(), 22050);
      eq(w.getSize(), 8);
      stk.Stk.setSampleRate(22050);
      w.reset();
      same(ticks(w, 8), RAMP_F);
      stk.Stk.setSampleRate(44100);
    });
  },

  'FileWvIn reads a stereo file: channels, tick(channel), lastFrame, lastOut'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(STEREO, 2), path => {
      const w = new stk.FileWvIn(path, false, false);

      eq(w.channelsOut, 2);
      eq(w.getSize(), 8);
      close(w.tick(0), 1000 / 32768); // tick(channel) returns that channel of the frame
      close(w.lastOut(1), -1000 / 32768);
      same(w.lastFrame.map(x => Math.round(x * 32768)), [1000, -1000]);
      close(w.tick(1), -2000 / 32768);
      throwsAs(RangeError, () => w.tick(2), 'tick(2) on a stereo file');
      throwsAs(RangeError, () => w.lastOut(2), 'lastOut(2) on a stereo file');
    });
  },

  'FileWvIn.tick(StkFrames) fits the channels of the frames'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(STEREO, 2), path => {
      const w = new stk.FileWvIn(path, false, false);
      const f2 = new stk.StkFrames(2, 2), f3 = new stk.StkFrames(2, 3);

      assert(w.tick(f2) === f2, 'returns its argument');
      same(int16(f2), [1000, -1000, 2000, -2000]);

      w.tick(f3, 1); // into channels 1 and 2 of three
      same(int16(f3), [0, 3000, -3000, 0, 4000, -4000]);

      // two channels from channel 2 of three would run past the end of the frames
      throwsAs(RangeError, () => w.tick(f3, 2), 'tick(3 channel frames, 2) for a stereo file');
      throwsAs(RangeError, () => w.tick(new stk.StkFrames(4, 1)), 'a stereo file into mono frames');
    });
  },

  'FileWvIn methods throw on an object that is not a FileWvIn'() {
    throwsAs(TypeError, () => stk.FileWvIn.prototype.getSize.call({}), 'getSize on {}');
    throwsAs(TypeError, () => stk.FileWvIn.prototype.setRate.call({}, 1), 'setRate on {}');
  },

  'FileWvIn.setRate and addTime need an argument'() {
    const w = new stk.FileWvIn();

    throwsAs(TypeError, () => w.setRate(), 'setRate()');
    throwsAs(TypeError, () => w.addTime(), 'addTime()');
  },

  // ---- FileLoop ---------------------------------------------------------------

  'FileLoop without a file is empty and silent'() {
    const l = new stk.FileLoop();

    eq(tag(l), '[object FileLoop]');
    eq(l.channelsOut, 0);
    eq(l.getSize(), 0);
    eq(l.tick(), 0);
    eq(l.lastOut(), 0);

    // these divide by the file size: without a file they do nothing
    for(const m of ['setRate', 'setFrequency', 'addTime', 'addPhase', 'addPhaseOffset']) eq(l[m](1), undefined);
    eq(l.tick(), 0);
  },

  'FileLoop can be subclassed'() {
    class MyLoop extends stk.FileLoop {}

    assert(new MyLoop() instanceof stk.FileLoop, 'instanceof FileLoop');
  },

  'FileLoop plays the file over and over'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const l = new stk.FileLoop(path, false, false);

      eq(l.getSize(), 8);
      eq(l.getFileRate(), 44100);
      eq(l.channelsOut, 1);
      same(ticks(l, 24), [...RAMP_F, ...RAMP_F, ...RAMP_F]);
    });
  },

  'FileLoop.setFrequency is in file cycles per second'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const l = new stk.FileLoop(path, false, false);

      l.setFrequency(44100 / 8); // one cycle of 8 frames takes 8 samples
      l.reset();
      same(ticks(l, 8), RAMP_F);

      l.setFrequency(44100 / 4); // twice as fast
      l.reset();
      same(ticks(l, 8), [0, 2, 4, 6, 0, 2, 4, 6].map(i => RAMP_F[i]));

      l.setFrequency(-44100 / 8); // backwards
      l.reset();
      ticks(l, 8).forEach(v => assert(Number.isFinite(v), 'finite'));
    });
  },

  'FileLoop.setRate reads at a fraction of the frames per sample'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const l = new stk.FileLoop(path, false, false);

      l.setRate(0.5);
      l.reset();
      ticks(l, 4).forEach((v, i) => near(v, [0, 0.125, 0.25, 0.375][i]));
    });
  },

  'FileLoop.addPhaseOffset and addPhase shift by a fraction of the file'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const l = new stk.FileLoop(path, false, false);

      l.addPhaseOffset(0.5); // half the file: starts at frame 4
      same(ticks(l, 2), [RAMP_F[4], RAMP_F[5]]);

      // the offset stays after reset(); addPhase moves the position on top of it
      l.reset();
      l.addPhase(0.25); // a quarter, 2 frames: 4 + 2
      same(ticks(l, 2), [RAMP_F[6], RAMP_F[7]]);

      const m = new stk.FileLoop(path, false, false);
      m.addPhase(0.25); // without an offset: frame 2
      same(ticks(m, 2), [RAMP_F[2], RAMP_F[3]]);
    });
  },

  'FileLoop.addTime moves the read position in frames'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const l = new stk.FileLoop(path, false, false);

      l.addTime(3);
      same(ticks(l, 2), [RAMP_F[3], RAMP_F[4]]);
    });
  },

  'FileLoop normalizes by default, normalize(peak) rescales, closeFile empties'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const l = new stk.FileLoop(path);

      ticks(l, 8).forEach((v, i) => near(v, RAMP_F[i] / 0.75));

      l.normalize(0.5);
      l.reset();
      ticks(l, 8).forEach((v, i) => near(v, RAMP_F[i] / 0.75 * 0.5));

      l.closeFile();
      eq(l.channelsOut, 0);
      eq(l.getSize(), 0);
      eq(l.tick(), 0);
    });
  },

  'FileLoop.openFile loads a file into an empty loop'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(RAMP), path => {
      const l = new stk.FileLoop();

      l.openFile(path, false, false);
      eq(l.getSize(), 8);
      same(ticks(l, 8), RAMP_F);
      throwsAs(TypeError, () => l.openFile(), 'openFile()');
    });
  },

  'FileLoop throws for a file that does not exist'() {
    throwsAs(Error, () => new stk.FileLoop('/nonexistent/stk-test.wav'), 'new FileLoop(missing)');
  },

  'FileLoop with a stereo file: tick(StkFrames) fits the channels, tick(channel) checks the channel'() {
    stk.Stk.setSampleRate(44100);
    withFile(wav(STEREO, 2), path => {
      const l = new stk.FileLoop(path, false, false);
      const frames = new stk.StkFrames(10, 2);

      eq(l.channelsOut, 2);
      assert(l.tick(frames) === frames, 'returns its argument');
      same(int16(frames), [...STEREO, 1000, -1000, 2000, -2000]); // 8 frames, then the loop wraps

      throwsAs(RangeError, () => l.tick(new stk.StkFrames(4, 1)), 'a stereo loop into mono frames');
      throwsAs(RangeError, () => l.tick(2), 'tick(2) on a stereo loop');
      throwsAs(RangeError, () => l.lastOut(2), 'lastOut(2) on a stereo loop');
    });
  },

  'FileLoop methods throw on an object that is not a FileLoop'() {
    throwsAs(TypeError, () => stk.FileLoop.prototype.tick.call({}), 'tick on {}');
    throwsAs(TypeError, () => stk.FileLoop.prototype.tick.call(new stk.FileWvIn()), 'tick on a FileWvIn');
  },

  'exports: every class, its constructor length and its parent prototype'() {
    same(Object.keys(stk).sort().join(' '), 'ADSR Asymp BandedWG BeeThree BiQuad Blit BlitSaw BlitSquare BlowBotl BlowHole BowTable Bowed Brass Chorus Clarinet Cubic Delay DelayA DelayL Drummer Echo Effect Envelope FM FMVoices FileLoop FileWvIn Filter Fir Flute FormSwep FreeVerb Function Generator Granulate Guitar HevyMetl Iir InetWvIn InetWvOut JCRev JetTable LentPitShift Mandolin Mesh2D MidiFileIn ModalBar Modulate Moog NRev Noise OnePole OneZero PRCRev PercFlut PitShift Plucked PoleZero Recorder ReedTable Resonate Rhodey RtAudio RtMidiIn RtMidiOut RtWvIn RtWvOut Saxofony Shakers Simple SineWave SingWave Sitar StifKarp Stk StkFrames TapDelay Tr909BassDrum Tr909Percussion TubeBell Twang TwinTDrum TwoPole TwoZero VoicForm Voicer Whistle Wurley');
    same(
      Object.keys(stk).filter(k => stk[k].length).map(k => `${k}:${stk[k].length}`).sort(),
      ['Fir:1', 'MidiFileIn:1', 'StkFrames:1', 'TwinTDrum:1'],
    );
    for(const k of ['TwinTDrum', 'Tr909BassDrum', 'Tr909Percussion'])
      same(Object.getPrototypeOf(stk[k].prototype)[Symbol.toStringTag], 'StkInstrmnt');
  },
});
