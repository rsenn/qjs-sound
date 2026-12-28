// sndobj-test: SndObj classes (tables, generators, effects), their
// process()/output()/block() cycle, sr/vecsize/error getters, toStringTag,
// and the signal each class produces.
import * as so from 'sndobj';
import * as std from 'std';
import * as tinytest from '../tinytest.js';

const { assert, assertStrictEquals, eq, fail, tests } = tinytest;

const rms = a => Math.sqrt(a.reduce((s, x) => s + x * x, 0) / a.length);
const near = (a, b, tol, what = '') => assert(Math.abs(a - b) <= tol, `${what} ${a} is not within ${tol} of ${b}`);
const finite = a => a.every(Number.isFinite);
const throwsOf = (fn) => { try { fn(); } catch(e) { return e.name; } return ''; };
const sine = () => new so.HarmTable(4096, 1, so.HarmTable.SINE);
const osc = (f = 441, amp = 0.5) => new so.Oscili(sine(), f, amp);

/* processes the chain in order for n blocks and returns the samples of its
 * last object, without the first `skip` blocks(filter warm-up) */
function run(chain, n = 8, skip = 0) {
  const out = [];

  for(let i = 0; i < n; i++) {
    for(const c of chain) c.process();
    if(i >= skip) out.push(...chain[chain.length - 1].block());
  }

  return out;
}

/* gain of a filter at frequency f: rms out / rms in for a unit sine */
function gain(make, f) {
  const o = osc(f, 1);

  return rms(run([o, make(o)], 40, 20)) / Math.SQRT1_2;
}

tests({
  'HarmTable construction and toStringTag'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    eq(Object.prototype.toString.call(ht), '[object HarmTable]');
  },

  'HarmTable.len getter'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    eq(ht.len, 4096);
  },

  'Oscili construction and toStringTag'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    eq(Object.prototype.toString.call(o), '[object Oscili]');
  },

  'Oscili sr/vecsize/error getters'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    eq(o.sr, 44100);
    eq(o.vecsize, 256);
    eq(o.error, 0);
  },

  'Oscili setFreq/setAmp'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    o.setFreq(440);
    o.setAmp(0.8);
    o.process();
    const block = o.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'Oscili.process + output + block cycle'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    o.process();
    assert(typeof o.output(0) === 'number');
    const block = o.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'Buzz construction and toStringTag'() {
    const b = new so.Buzz(440, 0.5);
    eq(Object.prototype.toString.call(b), '[object Buzz]');
  },

  'Buzz sr getter'() {
    const b = new so.Buzz(440, 0.5);
    eq(b.sr, 44100);
  },

  'Buzz.process + block cycle'() {
    const b = new so.Buzz(440, 0.5);
    b.process();
    const block = b.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'Randi construction and toStringTag'() {
    const r = new so.Randi(6, 0.15);
    eq(Object.prototype.toString.call(r), '[object Randi]');
  },

  'Randi sr getter'() {
    const r = new so.Randi(6, 0.15);
    eq(r.sr, 44100);
  },

  'Randi.process + block cycle'() {
    const r = new so.Randi(6, 0.15);
    r.process();
    const block = r.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'Randi construction and toStringTag'() {
    const r = new so.Randi(6, 0.15);
    eq(Object.prototype.toString.call(r), '[object Randi]');
  },

  'ADSR construction and toStringTag'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const ad = new so.ADSR(0.01, 1, 0.1, 0.7, 0.3, 1.0, o);
    eq(Object.prototype.toString.call(ad), '[object ADSR]');
  },

  'ADSR sr getter'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const ad = new so.ADSR(0.01, 1, 0.1, 0.7, 0.3, 1.0, o);
    eq(ad.sr, 44100);
  },

  'ADSR.process + block cycle'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const ad = new so.ADSR(0.01, 1, 0.1, 0.7, 0.3, 1.0, o);
    ad.process();
    const block = ad.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'Gain construction and toStringTag'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const g = new so.Gain(-6, o);
    eq(Object.prototype.toString.call(g), '[object Gain]');
  },

  'Gain sr getter and setGain/setGainM'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const g = new so.Gain(-6, o);
    eq(g.sr, 44100);
    g.setGain(-12);
    g.setGainM(0.5);
  },

  'Gain.process + block cycle'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const g = new so.Gain(-6, o);
    o.process();
    g.process();
    const block = g.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'Mixer construction and toStringTag'() {
    const mix = new so.Mixer(256, 44100);
    eq(Object.prototype.toString.call(mix), '[object Mixer]');
  },

  'Mixer objNo, addObj, deleteObj'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const mix = new so.Mixer(256, 44100);
    eq(mix.objNo, 0);
    mix.addObj(o);
    eq(mix.objNo, 1);
    mix.deleteObj(o);
    eq(mix.objNo, 0);
  },

  'Mixer.process + block cycle'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const mix = new so.Mixer(256, 44100);
    mix.addObj(o);
    o.process();
    mix.process();
    const block = mix.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'Allpass construction and toStringTag'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const all = new so.Allpass(44100, 0.1, o);
    eq(Object.prototype.toString.call(all), '[object Allpass]');
  },

  'Allpass.process + block cycle'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const all = new so.Allpass(44100, 0.1, o);
    o.process();
    all.process();
    const block = all.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'Comb construction and toStringTag'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const comb = new so.Comb(44100, 0.1, o);
    eq(Object.prototype.toString.call(comb), '[object Comb]');
  },

  'Comb.process + block cycle'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const comb = new so.Comb(44100, 0.1, o);
    o.process();
    comb.process();
    const block = comb.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'Reson construction and toStringTag'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const res = new so.Reson(800, 150, o);
    eq(Object.prototype.toString.call(res), '[object Reson]');
  },

  'Reson.process + block cycle'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const res = new so.Reson(800, 150, o);
    o.process();
    res.process();
    const block = res.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'VDelay construction and toStringTag'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const vd = new so.VDelay(1.0, 0.1, 0.1, 1.0, 0.0, o);
    eq(Object.prototype.toString.call(vd), '[object VDelay]');
  },

  'VDelay.process + block cycle'() {
    const ht = new so.HarmTable(4096, 1, so.HarmTable.SINE);
    const o = new so.Oscili(ht, 220, 0.5);
    const vd = new so.VDelay(1.0, 0.1, 0.1, 1.0, 0.0, o);
    o.process();
    vd.process();
    const block = vd.block();
    assertStrictEquals(Object.prototype.toString.call(block), '[object Float32Array]');
    eq(block.length, 256);
  },

  'HammingTable len, setParam and toStringTag'() {
    const w = new so.HammingTable(1024, 0.5);
    eq(Object.prototype.toString.call(w), '[object HammingTable]');
    eq(w.len, 1024);
    w.setParam(512, 0.54);
    eq(w.len, 512);
  },

  'SndObj pushIn fills the output block'() {
    const s = new so.SndObj(null, 8, 44100);
    eq(s.pushIn(new Float32Array(8).fill(0.25)), 8);
    eq(s.output(3), 0.25);
  },

  'PVA -> PVMorph -> PVS chain produces audio'() {
    const win = new so.HammingTable(1024, 0.5);
    const a = new so.Oscili(new so.HarmTable(4096, 1, so.HarmTable.SINE), 440, 0.5);
    const b = new so.Oscili(new so.HarmTable(4096, 12, so.HarmTable.SAW), 440, 0.5);
    const pa = new so.PVA(win, a, 1, 1024, 256), pb = new so.PVA(win, b, 1, 1024, 256);
    const m = new so.PVMorph(0.5, 0.5, pa, pb);
    const s = new so.PVS(win, m, 1024, 256);
    eq(pa.fftSize, 1024);
    eq(pa.hopSize, 256);
    let e = 0;
    for(let i = 0; i < 20; i++) {
      for(const x of [a, b, pa, pb, m, s]) x.process();
      for(const v of s.block()) e += v * v;
    }
    assert(e > 1, 'no energy through the spectral chain: ' + e);
    eq(s.error, 0);
    m.setFreqMorph(1);
    m.setAmpMorph(0);
  },

  'PVTransp, PVBlur, PVMix, PVFilter, PVMask construct and process'() {
    const win = new so.HammingTable(1024, 0.5);
    const a = new so.Oscili(new so.HarmTable(4096, 1, so.HarmTable.SINE), 440, 0.5);
    const pa = new so.PVA(win, a, 1, 1024, 256), pb = new so.PVA(win, a, 1, 1024, 256);
    const tr = new so.PVTransp(pa, 2), bl = new so.PVBlur(pb, 0.05), mx = new so.PVMix(tr, bl);
    const fl = new so.PVFilter(mx, pb), mk = new so.PVMask(1, fl, pb);
    tr.setPitch(1.5);
    tr.setMode(1);
    bl.setBlurTime(0.02);
    fl.setAmount(0.5);
    mk.setMaskGain(0.5);
    for(const x of [a, pa, pb, tr, bl, mx, fl, mk]) x.process();
    eq(mk.block().length, 1024);
  },

  'spectral setters on the wrong class throw TypeError'() {
    const win = new so.HammingTable(1024, 0.5);
    const g = new so.Gain(1, new so.SndObj(null, 256, 44100));
    let threw = '';
    try { g.setFreqMorph(0.5); } catch(e) { threw = e.name; }
    eq(threw, 'TypeError');
    try { g.setFFTSize(512); } catch(e) { threw = e.name; }
    eq(threw, 'TypeError');
    eq(!!win, true);
  },

  /* ---------------- tables ---------------- */

  'EnvTable segments follow points and relative lengths'() {
    const t = new so.EnvTable(1000, 0, [1, 0.5, 0], [1, 1, 2]);
    const a = t.toArray();

    eq(Object.prototype.toString.call(t), '[object EnvTable]');
    eq(t.len, 1000);
    eq(a[0], 0);
    near(a[250], 1, 1e-6, 'segment 1 end');
    near(a[500], 0.5, 1e-6, 'segment 2 end');
    assert(a[999] < 0.01, 'last point ' + a[999]);
  },

  'EnvTable ends on its last point when segment lengths do not fill the table'() {
    const a = new so.EnvTable(1001, 0, [1, 0], [1, 1]).toArray();

    eq(a.length, 1001);
    assert(finite(a) && a.every(v => Math.abs(v) <= 1), 'tail is not initialised');
    eq(a[1000], 0);
  },

  'EnvTable rejects bad segment arrays'() {
    eq(throwsOf(() => new so.EnvTable(512, 0, [1, 0], [1])), 'RangeError');
    eq(throwsOf(() => new so.EnvTable(512, 0, [], [])), 'RangeError');
    eq(throwsOf(() => new so.EnvTable(512, 0, [1, 0], [1, 0])), 'RangeError');
    eq(throwsOf(() => new so.EnvTable(1, 0, [1], [1])), 'RangeError');
  },

  'TrisegTable rises, holds and falls over its three segments'() {
    const t = new so.TrisegTable(512, 0, 0.25, 1, 0.5, 1, 0.25, 0);
    const a = t.toArray();

    eq(Object.prototype.toString.call(t), '[object TrisegTable]');
    eq(t.len, 512);
    eq(a[0], 0);
    near(a[64], 0.5, 1e-6, 'half way up');
    near(a[128], 1, 1e-6, 'first point');
    near(a[255], 1, 1e-6, 'held');
    near(a[400], 0.875, 1e-6, 'falling');
    assert(a[511] < 0.01, 'end ' + a[511]);
  },

  'PlnTable evaluates the polynomial over [-range, range]'() {
    const t = new so.PlnTable(1024, [0, 1, 0, -0.5], 1);
    const a = t.toArray();

    eq(Object.prototype.toString.call(t), '[object PlnTable]');
    eq(t.len, 1024);
    near(a[0], -0.5, 1e-6, 'x = -1');
    near(a[512], 0, 1e-6, 'x = 0');
    near(a[768], 0.4375, 1e-6, 'x = 0.5');
    eq(throwsOf(() => new so.PlnTable(1024, [])), 'RangeError');
  },

  'UsrHarmTable sums the given harmonics and normalises the peak to 1'() {
    const amps = [1, 0.5], L = 1024;
    const raw = Array.from({ length: L }, (_, i) => amps.reduce((s, a, n) => s + a * Math.sin((n + 1) * i * 2 * Math.PI / L), 0));
    const peak = Math.max(...raw);
    const t = new so.UsrHarmTable(L, amps);
    const a = t.toArray();

    eq(Object.prototype.toString.call(t), '[object UsrHarmTable]');
    eq(t.len, L);
    for(let i = 0; i < L; i += 37) near(a[i], raw[i] / peak, 1e-5, 'index ' + i);
    near(Math.max(...a), 1, 1e-5, 'peak');
    eq(throwsOf(() => new so.UsrHarmTable(L, [])), 'RangeError');
  },

  'NoteTable maps note numbers to frequencies'() {
    const t = new so.NoteTable(69, 81, 440, 880);
    const a = t.toArray();

    eq(Object.prototype.toString.call(t), '[object NoteTable]');
    eq(t.len, 127);
    near(a[69], 440, 1e-3, 'lower note');
    near(a[81], 880, 1e-3, 'upper note');
    near(a[75], 440 * Math.SQRT2, 0.01, 'tritone');
    near(a[57], 220, 1e-3, 'octave below');
    eq(throwsOf(() => new so.NoteTable(60, 60, 261, 261)), 'RangeError');
  },

  /* ---------------- generators ---------------- */

  'PhOscili without phase input is a plain oscillator'() {
    const ph = new so.PhOscili(sine(), 441, 0.5);

    eq(Object.prototype.toString.call(ph), '[object PhOscili]');
    near(rms(run([ph], 8)), 0.5 * Math.SQRT1_2, 0.01, 'rms');
  },

  'PhOscili phase input modulates the waveform'() {
    const mod = osc(5, 0.5);
    const ph = new so.PhOscili(sine(), 440, 0.5, null, null, mod);
    const ref = osc(440, 0.5);

    mod.process(); ph.process(); ref.process();
    const a = ph.block(), b = ref.block();
    let d = 0;

    for(let i = 0; i < a.length; i++) d = Math.max(d, Math.abs(a[i] - b[i]));
    assert(d > 0.05, 'phase-modulated output equals the unmodulated one: ' + d);

    ph.setPhaseInput(null);
    ph.process();
    assert(finite(ph.block()), 'output after removing the phase input');
    eq(throwsOf(() => ph.setPhaseInput({})), 'TypeError');
    eq(throwsOf(() => osc().setPhaseInput(null)), 'TypeError');
  },

  'Pluck rings at its pitch, within its amplitude'() {
    const p = new so.Pluck(220, 0.5, 60);
    const a = run([p], 20);

    eq(Object.prototype.toString.call(p), '[object Pluck]');
    eq(p.error, 0);
    assert(finite(a), 'non-finite output');
    assert(rms(a) > 0.05, 'silent string: ' + rms(a));
    assert(Math.max(...a.map(Math.abs)) <= 0.5 * 1.05, 'louder than amp');

    // autocorrelation peak = string period, 44100 / 220 = 200.5 samples (plus the filter delay)
    let best = 0, lag = 0;

    for(let l = 100; l < 400; l++) {
      let s = 0;

      for(let n = 1024; n < a.length - l; n++) s += a[n] * a[n + l];
      if(s > best) { best = s; lag = l; }
    }

    near(lag, 201, 4, 'string period');
  },

  'Pluck decays, rePluck restarts it, setAmp rescales it'() {
    const p = new so.Pluck(220, 0.5, 60), blocks = [];

    for(let i = 0; i < 300; i++) { p.process(); blocks.push(rms(p.block())); }
    assert(blocks[100] < blocks[0] / 10, `no decay: ${blocks[0]} -> ${blocks[100]}`);

    p.rePluck();
    p.process();
    assert(rms(p.block()) > 0.1, 'rePluck did not refill the string');

    p.setAmp(0.1, 1);
    p.process();
    assert(rms(p.block()) < 0.1, 'setAmp(0.1) is not quieter');
    p.setFreq(440);
    p.setDecay(10);
    p.process();
    assert(finite(p.block()), 'output after setFreq/setDecay');
    eq(throwsOf(() => osc().rePluck()), 'TypeError');
    eq(throwsOf(() => new so.Pluck(220, 0.5, 20, null, 0)), 'RangeError');
  },

  'SyncGrain makes sound from a source table and an envelope table'() {
    const g = new so.SyncGrain(sine(), new so.HammingTable(1024), 20, 0.5, 1, 0.05);

    eq(Object.prototype.toString.call(g), '[object SyncGrain]');
    const a = run([g], 16);

    assert(finite(a) && rms(a) > 0.05, 'silent: ' + rms(a));
    g.setFreq(40);
    g.setAmp(0);
    g.setPitch(2);
    g.setGrainSize(0.02);
    g.setPointerRate(0.5);
    g.offset(0.1);
    g.setTable(new so.HarmTable(4096, 12, so.HarmTable.SAW));
    g.setEnvTable(new so.HammingTable(1024, 0.5));
    const b = run([g], 16, 8);

    eq(rms(b), 0);
    eq(throwsOf(() => new so.SyncGrain(sine(), null)), 'TypeError');
    eq(throwsOf(() => new so.SyncGrain(sine(), new so.HammingTable(1024), 20, 1, 1, 0.05, 1, null, null, null, null, 0)), 'RangeError');
    eq(throwsOf(() => osc().setGrainSize(0.1)), 'TypeError');
  },

  /* ---------------- effects ---------------- */

  'Ring multiplies its two inputs sample by sample'() {
    const a = osc(441, 0.5), b = osc(100, 1), r = new so.Ring(a, b);

    eq(Object.prototype.toString.call(r), '[object Ring]');
    for(const x of [a, b, r]) x.process();
    const x = a.block(), y = b.block(), z = r.block();

    for(let i = 0; i < z.length; i++) near(z[i], x[i] * y[i], 1e-6, 'sample ' + i);
    eq(throwsOf(() => new so.Ring(a)), 'TypeError');
  },

  'Balance scales the first input to the level of the second'() {
    const quiet = osc(441, 0.1), loud = osc(441, 0.8), bal = new so.Balance(quiet, loud);
    const a = run([quiet, loud, bal], 40, 20);

    eq(Object.prototype.toString.call(bal), '[object Balance]');
    assert(finite(a), 'NaN at the start of the signal');
    near(rms(a), 0.8 * Math.SQRT1_2, 0.03, 'balanced rms');
    bal.setLPFreq(5);
    eq(throwsOf(() => osc().setLPFreq(5)), 'TypeError');
  },

  'Balance output stays finite through a recursive filter'() {
    const quiet = osc(441, 0.1), loud = osc(441, 0.8), bal = new so.Balance(quiet, loud), res = new so.Reson(441, 100, bal);

    assert(finite(run([quiet, loud, bal, res], 20)), 'NaN reached the filter');
  },

  'IADSR runs init -> peak -> sustain -> end on a constant input'() {
    const one = new so.SndObj(null, 256, 44100), env = new so.IADSR(0.2, 0.1, 1, 0.1, 0.5, 0.1, 0, 1, one), a = [];

    eq(Object.prototype.toString.call(env), '[object IADSR]');
    for(let i = 0; i < 180; i++) {
      one.pushIn(new Float32Array(256).fill(1));
      env.process();
      a.push(...env.block());
    }

    const at = t => a[Math.round(t * 44100)];

    near(at(0), 0.2, 0.02, 'init');
    near(at(0.05), 0.6, 0.03, 'half way up');
    near(at(0.1), 1, 0.03, 'peak');
    near(at(0.5), 0.5, 0.02, 'sustain');
    near(at(0.95), 0.25, 0.03, 'half way down');
    env.setInit(0.4);
    env.setEnd(0.1);
    eq(throwsOf(() => osc().setInit(1)), 'TypeError');
  },

  'ButtLP is a 2nd order Butterworth low-pass'() {
    const lp = o => new so.ButtLP(500, o);

    eq(Object.prototype.toString.call(lp(osc())), '[object ButtLP]');
    near(gain(lp, 441), 1 / Math.sqrt(1 + (441 / 500) ** 4), 0.02, 'gain at 441 Hz');
    near(gain(lp, 500), Math.SQRT1_2, 0.02, 'gain at the cutoff');
    assert(gain(lp, 5000) < 0.02, 'stop band ' + gain(lp, 5000));
  },

  'ButtHP is a 2nd order Butterworth high-pass'() {
    const hp = o => new so.ButtHP(5000, o);

    eq(Object.prototype.toString.call(hp(osc())), '[object ButtHP]');
    assert(gain(hp, 441) < 0.01, 'stop band ' + gain(hp, 441));
    near(gain(hp, 5000), Math.SQRT1_2, 0.02, 'gain at the cutoff');
    near(gain(hp, 20000), 1, 0.05, 'pass band');
  },

  'ButtBP passes the centre frequency and rejects the rest'() {
    const bp = o => new so.ButtBP(1000, 100, o);

    eq(Object.prototype.toString.call(bp(osc())), '[object ButtBP]');
    near(gain(bp, 1000), 1, 0.05, 'centre');
    assert(gain(bp, 200) < 0.1, 'below ' + gain(bp, 200));
    assert(gain(bp, 5000) < 0.1, 'above ' + gain(bp, 5000));
  },

  'ButtBR rejects the centre frequency and passes the rest'() {
    const br = o => new so.ButtBR(1000, 100, o);

    eq(Object.prototype.toString.call(br(osc())), '[object ButtBR]');
    assert(gain(br, 1000) < 0.05, 'centre ' + gain(br, 1000));
    near(gain(br, 200), 1, 0.05, 'below');
    near(gain(br, 5000), 1, 0.05, 'above');
  },

  'Butterworth filters follow setFreq/setBW and a frequency modulator'() {
    const o = osc(441, 1), lp = new so.ButtLP(500, o);

    lp.setFreq(5000);
    near(rms(run([o, lp], 40, 20)) / Math.SQRT1_2, 1, 0.05, 'cutoff moved above the signal');

    const bp = new so.ButtBP(1000, 100, o);

    bp.setFreq(441);
    bp.setBW(1000);
    assert(rms(run([o, bp], 40, 20)) > 0.5, 'bandwidth widened');

    const mod = new so.Oscili(sine(), 3, 100), lpm = new so.ButtLP(1000, o, mod);

    assert(finite(run([o, mod, lpm], 20)), 'modulated cutoff');
    eq(throwsOf(() => new so.ButtLP(500)), 'TypeError');
    eq(throwsOf(() => new so.Gain(1, o).setFreq(100)), 'TypeError');
  },

  'Lp is a low-pass: it passes low frequencies and stops high ones'() {
    const lp = o => new so.Lp(1000, 100, o);

    eq(Object.prototype.toString.call(lp(osc())), '[object Lp]');
    assert(gain(lp, 50) > 5 * gain(lp, 8000), `${gain(lp, 50)} vs ${gain(lp, 8000)}`);

    const o = osc(), l = lp(o);

    l.setFreq(2000);
    l.setBW(200);
    assert(finite(run([o, l], 10)), 'output after setFreq/setBW');
  },

  'Tap reads another delay line at a shorter delay'() {
    const input = new so.SndObj(null, 256, 44100), line = new so.Comb(0, 0.01, input), tap = new so.Tap(0.005, line);
    const peak = (n, at) => {
      const out = [];

      for(let i = 0; i < n; i++) {
        const b = new Float32Array(256);

        if(i == at) b[0] = 1;
        input.pushIn(b);
        line.process();
        tap.process();
        out.push(...tap.block());
      }

      return out.indexOf(Math.max(...out));
    };

    eq(Object.prototype.toString.call(tap), '[object Tap]');
    near(peak(4, 0), 220, 1, '5 ms');
    tap.setDelayTime(0.002);
    near(peak(8, 4) - 4 * 256, 88, 1, '2 ms');
    eq(throwsOf(() => new so.Tap(0.5, line)), 'RangeError');
    eq(throwsOf(() => new so.Tap(0.005, new so.Gain(1, input))), 'TypeError');
    eq(throwsOf(() => new so.Tap(0.005)), 'TypeError');
  },

  'Tapi reads another delay line at a delay given by a signal'() {
    const input = new so.SndObj(null, 256, 44100), time = new so.SndObj(null, 256, 44100);
    const line = new so.Comb(0, 0.01, input), tap = new so.Tapi(time, line), out = [];

    eq(Object.prototype.toString.call(tap), '[object Tapi]');
    for(let i = 0; i < 4; i++) {
      const b = new Float32Array(256);

      if(i == 0) b[0] = 1;
      input.pushIn(b);
      time.pushIn(new Float32Array(256).fill(0.005));
      line.process();
      tap.process();
      out.push(...tap.block());
    }

    const peak = out.indexOf(Math.max(...out));

    near(peak, 220, 1, 'delay of 5 ms');
    assert(Math.max(...out) > 0.4, 'peak ' + Math.max(...out));
    eq(throwsOf(() => new so.Tapi(time)), 'TypeError');
  },

  'SndLoop records a segment and repeats it'() {
    const input = new so.SndObj(null, 256, 44100), loop = new so.SndLoop(0.001, 0.05, input), out = [];
    let seed = 1;

    eq(Object.prototype.toString.call(loop), '[object SndLoop]');
    for(let i = 0; i < 60; i++) {
      const b = new Float32Array(256);

      if(i < 9)
        for(let k = 0; k < 256; k++) {
          seed = (seed * 1103515245 + 12345) & 0x7fffffff;
          b[k] = seed / 0x40000000 - 1;
        }

      input.pushIn(b);
      loop.process();
      out.push(...loop.block());
    }

    const N = 2205;
    let c = 0, e1 = 0, e2 = 0;

    for(let n = 4000; n < 9000; n++) {
      c += out[n] * out[n + N];
      e1 += out[n] * out[n];
      e2 += out[n + N] * out[n + N];
    }

    assert(e1 > 1, 'no loop audible');
    near(c / Math.sqrt(e1 * e2), 1, 0.01, 'correlation with the signal one loop later');
    loop.setPitch(0.5);
    loop.setXFade(0.002);
    loop.reSample();
    eq(throwsOf(() => osc().reSample()), 'TypeError');
    eq(throwsOf(() => new so.SndLoop(0.01, 0, input)), 'RangeError');
  },

  'Hilb gives real and imag outputs in quadrature'() {
    const o = osc(441, 0.5), h = new so.Hilb(o), re = [], im = [];

    eq(Object.prototype.toString.call(h), '[object Hilb]');
    eq(Object.prototype.toString.call(h.real), '[object SndObj]');
    for(let i = 0; i < 24; i++) {
      o.process();
      h.process();
      if(i >= 8) {
        re.push(...h.real.block());
        im.push(...h.imag.block());
      }
    }

    const dot = re.reduce((s, v, i) => s + v * im[i], 0) / re.length;

    near(rms(re), 0.5 * Math.SQRT1_2, 0.02, 'real rms');
    near(rms(im), rms(re), 0.02, 'imag rms');
    assert(Math.abs(dot / (rms(re) * rms(im))) < 0.05, 'real and imag are correlated: ' + dot);
    eq(throwsOf(() => new so.Gain(1, o).real), 'TypeError');
  },

  'Hilb real/imag stay valid after the Hilb is dropped'() {
    let im;

    {
      const o = osc(), h = new so.Hilb(o);

      o.process();
      h.process();
      im = h.imag;
    }

    std.gc();
    assert(finite(im.block()), 'imag block');
    eq(im.block().length, 256);
  },

  'Convol convolves the input with the impulse table, delayed by its length'() {
    const h = new so.HammingTable(8), H = Array.from(h.toArray()), o = osc(441, 0.5), cv = new so.Convol(h, o, 2);
    const x = [], y = [];

    eq(Object.prototype.toString.call(cv), '[object Convol]');
    for(let i = 0; i < 8; i++) {
      o.process();
      cv.process();
      x.push(...o.block());
      y.push(...cv.block());
    }

    let err = 0;

    for(let n = 16; n < x.length; n++) {
      let d = 0;

      for(let k = 0; k < H.length; k++) d += 2 * H[k] * x[n - H.length - k];
      err = Math.max(err, Math.abs(d - y[n]));
    }

    assert(rms(y) > 0.1, 'silent');
    assert(err < 1e-4, 'differs from the direct convolution by ' + err);
    eq(throwsOf(() => new so.Convol(h)), 'TypeError');
    eq(throwsOf(() => new so.Convol(null, o)), 'TypeError');
  },

  'SpecVoc combines two spectra into audio'() {
    const win = new so.HammingTable(1024, 0.5);
    const a = osc(440, 0.5), b = new so.Oscili(new so.HarmTable(4096, 12, so.HarmTable.SAW), 220, 0.5);
    const pa = new so.PVA(win, a, 1, 1024, 256), pb = new so.PVA(win, b, 1, 1024, 256);
    const voc = new so.SpecVoc(pa, pb), s = new so.PVS(win, voc, 1024, 256);
    let e = 0;

    eq(Object.prototype.toString.call(voc), '[object SpecVoc]');
    for(let i = 0; i < 20; i++) {
      for(const x of [a, b, pa, pb, voc, s]) x.process();
      for(const v of s.block()) e += v * v;
    }

    assert(e > 1, 'no energy through the vocoder: ' + e);
    eq(voc.block().length, 1024);
    eq(voc.error, 0);
    eq(throwsOf(() => new so.SpecVoc(pa)), 'TypeError');
  },

  'inputs are kept alive by the objects that use them'() {
    const lp = new so.ButtLP(500, osc(441, 1));
    const ring = new so.Ring(osc(441, 0.5), osc(100, 1));
    const cv = new so.Convol(new so.HammingTable(8), osc());
    const tap = new so.Tap(0.005, new so.Comb(0, 0.01, osc()));
    const loop = new so.SndLoop(0.001, 0.05, osc());
    const grain = new so.SyncGrain(sine(), new so.HammingTable(1024), 20, 0.5, 1, 0.05);

    std.gc();
    for(const x of [lp, ring, cv, grain]) {
      x.process();
      assert(finite(x.block()), 'block after gc');
    }

    tap.process();
    loop.process();
    assert(finite(tap.block()) && finite(loop.block()), 'tap/loop after gc');
  },

  'exports: the names the module has'() {
    eq(Object.keys(so).sort().join(' '), 'ADSR Allpass Balance ButtBP ButtBR ButtHP ButtLP Buzz Comb Convol EnvTable Gain HammingTable HarmTable Hilb IADSR Lp Mixer NoteTable Oscili PVA PVBlur PVFilter PVMask PVMix PVMorph PVS PVTransp PhOscili PlnTable Pluck Randi Reson Ring SndLoop SndObj SpecVoc SyncGrain Tap Tapi TrisegTable UsrHarmTable VDelay');
  },
});
