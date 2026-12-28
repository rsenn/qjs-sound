/*
 * nodes-stk.js - every stk class that fits the graph, as a node kind.
 *
 * `.node s stk.sitar`, `.node r stk.jcrev effectMix=0.4`. A parameter is
 * the setter's name without "set"; "a,b" passes two arguments, so
 * `resonance=800,0.9` calls setResonance(800, 0.9).
 */
import { rawwaves } from './io.js';

/* "800,0.9" -> [800, 0.9], "0.3,fold" -> [0.3, 'fold'], 5 -> [5] */
export const list = v => (typeof v == 'string' ? v.split(',').map(s => (s.trim() && !isNaN(s) ? +s : s)) : [v]);

const words = s => s.split(' ').filter(Boolean);

const fm = 'modulationSpeed modulationDepth control1 control2 feedback ratio gain adsr';
const flt = 'gain';
const blow = 'blowPressure vibratoGain vibratoFrequency noiseGain breathCutoff softness';

/* class name to its setters, by arity */
const sources = {
  /* instruments */
  BandedWG: 'preset strikePosition', BeeThree: fm, BlowBotl: '', BlowHole: 'tonehole vent', Bowed: 'vibrato', Brass: 'lip',
  Clarinet: '', Drummer: '', FMVoices: fm, Flute: 'jetReflection endReflection jetDelay', Guitar: 'pluckPosition loopGain',
  HevyMetl: fm, Mandolin: 'detune bodySize pluckPosition', Mesh2D: 'inputPosition decay', ModalBar: 'preset strikePosition stickHardness modulationDepth masterGain directGain modeGain ratioAndRadius',
  Moog: 'modulationDepth modulationSpeed', PercFlut: fm, Plucked: '', Recorder: blow, Resonate: 'resonance notch', Rhodey: fm,
  Saxofony: 'blowPosition', Shakers: '', Simple: '', Sitar: '', StifKarp: 'stretch pickupPosition baseLoopGain', TubeBell: fm,
  VoicForm: 'phoneme voiced unVoiced filterSweepRate pitchSweepRate', Whistle: '', Wurley: fm,
  /* drum synths */
  Tr909BassDrum: 'pitchEnvelope pitchSpike ampEnvelope punch drive waveform tone toneResonance click sub tune',
  Tr909Percussion: 'tone metallic noise noiseFilter crunch clap tune', TwinTDrum: 'decay drive pitchDrop secondary click',
  /* generators and envelopes */
  ADSR: 'target value attackTime decayTime releaseTime attackRate decayRate releaseRate attackTarget sustainLevel allTimes', Asymp: 'target value time tau t60', Blit: 'harmonics', BlitSaw: 'harmonics', BlitSquare: 'harmonics', Envelope: 'target value rate time', Modulate: '',
  Noise: '', SineWave: ''
};

/* classes that play a sound file: `file=` is a path or a rawwaves name */
const players = { FileLoop: 'rate', FileWvIn: 'rate', Granulate: '' };

const effects = {
  /* filters */
  BiQuad: `${flt} resonance notch lowPass highPass bandPass bandReject allPass`, Fir: flt,
  Iir: flt, OnePole: `${flt} pole`, OneZero: `${flt} zero`, PoleZero: `${flt} allpass blockZero`, TwoPole: `${flt} resonance`, TwoZero: `${flt} notch`,
  /* delay lines */
  Delay: `${flt} delay`, DelayA: `${flt} delay`, DelayL: `${flt} delay`, TapDelay: flt,
  /* effects */
  Chorus: 'effectMix', Echo: 'effectMix delay', FreeVerb: 'effectMix', JCRev: 'effectMix', NRev: 'effectMix',
  PRCRev: 'effectMix', PitShift: 'effectMix', LentPitShift: 'effectMix',
  /* wave shapers and the string that takes an input */
  BowTable: 'offset slope minOutput maxOutput', Cubic: 'a1 a2 a3 gain threshold', JetTable: '', ReedTable: 'offset slope',
  Twang: 'frequency lowestFrequency pluckPosition loopGain'
};

/* these write two channels, so they get two-channel frames */
const stereo = ['Chorus', 'FreeVerb', 'JCRev', 'NRev', 'PRCRev'];

/* constructor arguments of the classes that need some, from the params */
const ctor = {
  BlowHole: () => [20],
  Flute: () => [20],
  Mandolin: () => [20],
  Saxofony: () => [20],
  Twang: () => [20],
  Mesh2D: p => [p.nx ?? 5, p.ny ?? 4],
  Echo: p => [p.maxDelay ?? 48000],
  Chorus: p => [p.baseDelay ?? 6000],
  JCRev: p => [p.t60 ?? 1],
  NRev: p => [p.t60 ?? 1],
  PRCRev: p => [p.t60 ?? 1],
  LentPitShift: p => [p.ratio ?? 1],
  Delay: p => [0, p.maxDelay ?? 48000],
  DelayA: p => [0.5, p.maxDelay ?? 48000],
  DelayL: p => [0, p.maxDelay ?? 48000],
  Fir: p => [list(p.coefficients ?? '0.5,0.5')],
  Iir: p => [list(p.b ?? '0.1'), list(p.a ?? '1,-0.9')],
  TapDelay: p => [list(p.taps ?? 4800), p.maxDelay ?? 48000],
  OnePole: () => [0.9],
  OneZero: () => [-1]
};

/* constructor parameters, listed with the setters */
const ctorParams = { Chorus: 'baseDelay', JCRev: 't60', NRev: 't60', PRCRev: 't60', LentPitShift: 'ratio', Mesh2D: 'nx ny', Echo: 'maxDelay', Delay: 'maxDelay', DelayA: 'maxDelay', DelayL: 'maxDelay', Fir: 'coefficients', Iir: 'b a', TapDelay: 'taps maxDelay' };

/* instruments also take MIDI-style controls: control=2,64 */
const controllable = /^(BandedWG|BeeThree|BlowBotl|BlowHole|Bowed|Brass|Clarinet|Drummer|FMVoices|Flute|Guitar|HevyMetl|Mandolin|Mesh2D|ModalBar|Moog|PercFlut|Plucked|Recorder|Resonate|Rhodey|Saxofony|Shakers|Simple|Sitar|StifKarp|TubeBell|VoicForm|Whistle|Wurley)$/;

/* a parameter without a default: applied only when a spec gives it */
const num = { t: 'num' };
const params = names => Object.fromEntries(names.map(n => [n, num]));

/* call the setters that `p` names on the unit of node `n` */
function apply(n, names, p) {
  for(const k in p) {
    if(k == 'control') n.unit.controlChange(...list(p[k]));
    else if(names.includes(k)) n.set(k, ...list(p[k]));
  }
}

/* register every stk kind the module has, keeping those already there.
 *
 *   function  register  from evolve.js
 *   Map       kinds     from evolve.js; a kind already there gains the setters
 *   object    lib       the stk module
 *   function  stk       node factory from loadModules()
 *   function  amp       (node, amp) puts a gain behind a source */
export function registerStk({ register, kinds, lib, stk, amp }) {
  const add = (cls, arity, setters, make) => {
    const name = 'stk.' + cls.toLowerCase();
    const old = kinds.get(name);
    const extra = [...words(setters), ...words(ctorParams[cls] ?? ''), ...(controllable.test(cls) ? ['control'] : [])];
    const all = { ...params(extra), ...old?.params };

    if(!old) return register(name, { arity, weight: 0, params: { ...(arity ? {} : { amp: num }), ...all }, make });

    /* a kind of evolve.js: keep what it builds and add the setters */
    const base = old.make;

    old.params = all;
    old.make = (p, ins) => {
      const n = base(p, ins);

      apply(n.unit ? n : n.inputs[0], words(setters), p);

      return n;
    };
  };

  for(const [cls, setters] of Object.entries(sources))
    if(lib[cls])
      add(cls, 0, setters, p => {
        const n = stk(cls, { args: ctor[cls]?.(p) ?? [], scalar: cls == 'Guitar' });

        apply(n, words(setters), p);

        return amp(n, p.amp ?? 0.8);
      });

  for(const [cls, setters] of Object.entries(players))
    if(lib[cls]) {
      add(cls, 0, setters + ' file' + (cls == 'Granulate' ? ' voices' : ''), p => {
        const file = String(p.file ?? 'sinewave.raw');
        const open = path => {
          const raw = /\.raw$/i.test(path);

          return stk(cls, { args: cls == 'Granulate' ? [p.voices ?? 4, path, raw] : [path, raw] });
        };
        let n;

        /* a bare name is a wavetable, else a file of the current directory */
        try {
          n = open(file.includes('/') ? file : rawwaves + file);
        } catch(e) {
          if(file.includes('/')) throw e;

          n = open(file);
        }

        apply(n, words(setters), p);

        return amp(n, p.amp ?? 0.8);
      });
    }

  for(const [cls, setters] of Object.entries(effects))
    if(lib[cls])
      add(cls, 1, setters, (p, ins) => {
        const taps = cls == 'TapDelay' ? list(p.taps ?? 4800).length : 0;
        const n = stk(cls, { args: ctor[cls]?.(p) ?? [], channels: stereo.includes(cls) ? 2 : taps || 1, scalar: cls == 'Twang' }).from(...ins);


        apply(n, words(setters), p);

        return n;
      });
}
