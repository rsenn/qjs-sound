/*
 * nodes-sndobj.js - the SndObj classes as node kinds.
 *
 * `.node o sndobj.oscili wave=saw`, `.node v sndobj.pvtransp pitch=1.5`. A
 * parameter is a constructor argument; without `freq` a source plays the
 * note. Kinds with two inputs take the first connected one as the first.
 */
import { config } from './graph.js';

/* a parameter without a default in the spec */
const num = { t: 'num' };

/* register every sndobj kind the module has.
 *
 *   function  register  from evolve.js
 *   Map       kinds     from evolve.js; a kind already there is kept
 *   object    lib       the sndobj module
 *   function  sndobj    node factory from loadModules() */
export function registerSndobj({ register, kinds, lib: S, sndobj }) {
  const { sr } = config;

  /* one kind: `defs` are its parameters with their defaults, `build`
   * gets (params, input, block, sr, secondInput) */
  const add = (name, arity, defs, build, opts = {}) => {
    const id = 'sndobj.' + name;

    if(kinds.has(id)) return;

    register(id, {
      arity,
      weight: 0,
      params: Object.fromEntries(Object.keys(defs).map(k => [k, num])),
      make: (given, ins) => {
        const p = { ...defs, ...given };
        const track = arity && !opts.track ? false : given.freq === undefined && (opts.track ?? true);

        return sndobj((src, block, rate, src2) => build(p, src, block, rate, src2), { track, ports: arity == 2 ? 2 : 1 }).from(...ins);
      }
    });
  };

  /* one harmonic is a sine, so the other waves default to 32 of them */
  const wave = p => {
    const types = S.HarmTable.prototype,
      type = types[String(p.wave).toUpperCase()] ?? types.SINE;

    return new S.HarmTable(4096, p.harmonics ?? (type == types.SINE ? 1 : 32), type);
  };
  const window = () => new S.HammingTable(1024, 0.5);
  const tone = { freq: 220, amp: 0.8 };
  const table = { ...tone, wave: 'sine', harmonics: undefined };

  /* sources */
  add('oscili', 0, table, (p, x, b) => new S.Oscili(wave(p), p.freq, p.amp, null, null, b, sr));
  add('phoscili', 1, table, (p, x, b) => new S.PhOscili(wave(p), p.freq, p.amp, null, null, x, b, sr), { track: true });
  add('buzz', 0, { ...tone, harmonics: 16 }, (p, x, b) => new S.Buzz(p.freq, p.amp, p.harmonics, null, null, b, sr));
  add('pluck', 0, { ...tone, decay: 20 }, (p, x, b) => new S.Pluck(p.freq, p.amp, p.decay, null, 1, b, sr));
  add('randi', 0, { freq: 1000, amp: 0.8 }, (p, x, b) => new S.Randi(p.freq, p.amp, null, null, b, sr), { track: false });
  add(
    'syncgrain',
    0,
    { freq: 30, amp: 0.3, pitch: 1, grainSize: 0.05, pointerRate: 1, wave: 'saw', harmonics: 8 },
    (p, x, b) => new S.SyncGrain(wave(p), window(), p.freq, p.amp, p.pitch, p.grainSize, p.pointerRate, null, null, null, null, 100, b, sr),
    { track: false }
  );

  /* envelopes */
  const env = { attack: 0.01, maxAmp: 1, decay: 0.1, sustain: 0.7, release: 0.3, duration: 60 };

  add('adsr', 1, env, (p, x, b) => new S.ADSR(p.attack, p.maxAmp, p.decay, p.sustain, p.release, p.duration, x, b, sr));
  add('iadsr', 1, { ...env, init: 0, end: 0 }, (p, x, b) => new S.IADSR(p.init, p.attack, p.maxAmp, p.decay, p.sustain, p.release, p.end, p.duration, x, b, sr));

  /* filters */
  add('reson', 1, { freq: 1000, bw: 100 }, (p, x, b) => new S.Reson(p.freq, p.bw, x, null, null, b, sr));
  add('lp', 1, { freq: 1000, bw: 100 }, (p, x, b) => new S.Lp(p.freq, p.bw, x, null, null, b, sr));
  add('buttlp', 1, { freq: 1000 }, (p, x, b) => new S.ButtLP(p.freq, x, null, b, sr));
  add('butthp', 1, { freq: 1000 }, (p, x, b) => new S.ButtHP(p.freq, x, null, b, sr));
  add('buttbp', 1, { freq: 1000, bw: 200 }, (p, x, b) => new S.ButtBP(p.freq, p.bw, x, null, null, b, sr));
  add('buttbr', 1, { freq: 1000, bw: 200 }, (p, x, b) => new S.ButtBR(p.freq, p.bw, x, null, null, b, sr));
  add('gain', 1, { gain: 0 }, (p, x, b) => new S.Gain(p.gain, x, b, sr));

  /* delay lines */
  add('comb', 1, { gain: 0.7, delayTime: 0.03 }, (p, x, b) => new S.Comb(p.gain, p.delayTime, x, b, sr));
  add('allpass', 1, { gain: 0.7, delayTime: 0.01 }, (p, x, b) => new S.Allpass(p.gain, p.delayTime, x, b, sr));
  add('vdelay', 1, { maxDelayTime: 1, delayTime: 0.25, fdbGain: 0.4, fwdGain: 0.5, dirGain: 1 }, (p, x, b) =>
    new S.VDelay(p.maxDelayTime, p.delayTime, p.fdbGain, p.fwdGain, p.dirGain, x, null, null, null, null, b, sr)
  );
  add('tap', 1, { gain: 0.7, lineTime: 0.5, delayTime: 0.25 }, (p, x, b) => {
    const line = new S.Comb(p.gain, p.lineTime, x, b, sr);

    return [line, new S.Tap(p.delayTime, line, b, sr)];
  });
  /* the delay time swings by `depth` seconds, `rate` times a second */
  add('tapi', 1, { gain: 0.3, lineTime: 0.05, delayTime: 0.005, depth: 0.002, rate: 0.5 }, (p, x, b) => {
    const line = new S.Comb(p.gain, p.lineTime, x, b, sr),
      time = new S.SndObj(null, b, sr),
      values = new Float32Array(b);
    let t = 0;
    const sweep = {
      process() {
        for(let i = 0; i < b; i++, t++) values[i] = p.delayTime + p.depth * Math.sin((2 * Math.PI * p.rate * t) / sr);

        time.pushIn(values);
      }
    };

    return [line, sweep, new S.Tapi(time, line, b, sr)];
  });
  add('sndloop', 1, { xfadeTime: 0.02, loopTime: 0.2, pitch: 1 }, (p, x, b) => new S.SndLoop(p.xfadeTime, p.loopTime, x, p.pitch, b, sr));

  /* other effects */
  add('convol', 1, { length: 256, alpha: 0.5, scale: 0.01 }, (p, x, b) => new S.Convol(new S.HammingTable(p.length, p.alpha), x, p.scale, b, sr));
  add('hilb', 1, { out: 'real' }, (p, x, b) => {
    const h = new S.Hilb(x, b, sr),
      side = p.out == 'imag' ? h.imag : h.real;

    return [h, { process() {}, block: () => side.block() }];
  });
  add('ring', 2, {}, (p, x, b, rate, y) => new S.Ring(x, y, b, sr));
  add('balance', 2, { lpFreq: 10 }, (p, x, b, rate, y) => new S.Balance(x, y, p.lpFreq, b, sr));
  add('mixer', 2, {}, (p, x, b, rate, y) => {
    const m = new S.Mixer(b, sr);

    m.addObj(x);
    m.addObj(y);

    return m;
  });

  /* phase vocoder: each kind is analysis, the effect and resynthesis */
  const spectral = (name, arity, defs, make) =>
    add(name, arity, defs, (p, x, hop, rate, y) => {
      const win = window(),
        analyse = src => new S.PVA(win, src, 1, 1024, hop, sr),
        ins = (arity == 2 ? [x, y] : [x]).map(analyse),
        fx = make(p, ...ins);

      return [...ins, fx, new S.PVS(win, fx, 1024, hop, sr)];
    });

  spectral('pvtransp', 1, { pitch: 1.5, mode: 0 }, (p, a) => new S.PVTransp(a, p.pitch, p.mode, null, 1024, sr));
  spectral('pvblur', 1, { blurTime: 0.1 }, (p, a) => new S.PVBlur(a, p.blurTime, config.block, 1024, sr));
  spectral('pvmorph', 2, { freqMorph: 0.5, ampMorph: 0.5 }, (p, a, b) => new S.PVMorph(p.freqMorph, p.ampMorph, a, b, null, null, 1024, sr));
  spectral('pvmix', 2, {}, (p, a, b) => new S.PVMix(a, b, 1024, sr));
  spectral('pvfilter', 2, { amount: 1 }, (p, a, b) => new S.PVFilter(a, b, p.amount, null, 1024, sr));
  spectral('pvmask', 2, { gain: 0.1 }, (p, a, b) => new S.PVMask(p.gain, a, b, null, 1024, sr));
  spectral('specvoc', 2, {}, (p, a, b) => new S.SpecVoc(a, b, 1024, sr));
}
