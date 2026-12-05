# SndObj bindings

`quickjs-sndobj.cpp` wraps a subset of Victor Lazzarini's SndObj library
(`third_party/sndobj`) as classes exported from the `sndobj` module: a
wavetables, source generators (oscillators, granular, plucked string) and
signal-processing effects (envelopes, filters, delays, ring modulation, convolution,
phase vocoder), enough to build a synth with sound-sculpting (filtering), modulation
(LFO-style inputs), and an FX chain (delay/reverb primitives).

```js
import { HarmTable, Oscili, Buzz, Randi, ADSR, Reson, Comb, Allpass, VDelay, Gain, Mixer } from 'sndobj';
import { EnvTable, TrisegTable, PlnTable, UsrHarmTable, NoteTable } from 'sndobj'; // more tables
import { PhOscili, SyncGrain, Pluck } from 'sndobj';                              // more generators
import { IADSR, ButtLP, ButtHP, ButtBP, ButtBR, Lp, Tap, Tapi, SndLoop } from 'sndobj';
import { Ring, Balance, Hilb, Convol, SpecVoc } from 'sndobj';                    // more effects
```

File I/O is intentionally out of scope here - the `sndfile` module already
covers reading/writing WAV files. Every processing class below exposes its
raw output samples via `.output(pos)`/`.block()` for JS to hand off to
`sndfile`, or to any other consumer.

## The pull-model graph, and driving it

SndObj is a pull-based audio graph: an object is constructed with a pointer
to its upstream input (and, for many classes, extra modulator inputs for
frequency/amplitude/bandwidth/gain), and every audio block **the caller**
must call `.process()` on each node once, **in dependency order** - there is
no automatic recursion. This mirrors the C++ library's own examples
(`third_party/sndobj/src/examples/schroeder.cpp`) and its idiom exactly;
this binding adds no scheduler on top.

```js
const sine = new HarmTable(4096, 1, HarmTable.SINE);
const lfo = new Randi(6, 0.15);                       // smooth random LFO
const osc = new Oscili(sine, 220, 0.5, null, lfo);    // amp modulated by lfo
const env = new ADSR(0.01, 1, 0.1, 0.7, 0.3, 1.0, osc);
const filt = new Reson(800, 150, env);
const gain = new Gain(-6, filt);

for (let block = 0; block < 100; block++) {
  lfo.process();
  osc.process();
  env.process();
  filt.process();
  gain.process();
  const samples = gain.block(); // Float32Array, length === gain.vecsize
}
```

## Lifetime: connected objects are kept alive automatically

SndObj's own C++ objects hold raw, non-owning pointers to their
inputs/modulators. This binding compensates by retaining a strong (hidden,
non-enumerable) JS reference to every connected dependency on the object
that uses it, so a modulator or input can never be garbage-collected while
something native still points to it - drop your own references to the
whole graph and it is released correctly, cascading through the retained
chain via ordinary refcounting.

## Shared API (generators and effects)

Every generator and effect below shares this API:

- **`.process()`** - runs one block (`SndObj::DoProcess`); throws if the
  underlying object reports an error afterward.
- **`.output(pos)`** - reads one already-computed sample (`SndObj::Output`).
- **`.block()`** - convenience: returns the whole current output vector as
  a `Float32Array` of length `.vecsize`.
- **`.sr`** (get/set), **`.vecsize`** (get/set), **`.error`** (get) -
  `GetSr`/`SetSr`, `GetVectorSize`/`SetVectorSize`, `GetError`.
- **`.enable()`** / **`.disable()`**.

## `HarmTable` - harmonic wavetable (`HarmTable.h`)

```js
new HarmTable()
new HarmTable(length, harmonics, type, phase = 0)
```

`type` is one of `HarmTable.SINE`, `HarmTable.SAW`, `HarmTable.SQUARE`,
`HarmTable.BUZZ` (mirroring the C++ `HarmTable.h` enum).

- **`.len`** (get) - table length.
- **`.lookup(pos)`** - one sample, wrapped modulo length.
- **`.toArray()`** - a **copy** of the table as a `Float32Array` (not a live
  view - `MakeTable()` can reallocate the backing array).
- **`.setHarm(harmonics, type)`**, **`.setPhase(phase)`**, **`.makeTable()`**
  (rebuilds the table after changing harmonics/phase; returns `boolean`).


## More wavetables

All extend `Table`: `.len`, `.lookup(pos)` and `.toArray()` as for `HarmTable`. Each is
passed to an oscillator (`Oscili`, `PhOscili`), to `SyncGrain` (source or envelope), to
`Convol` (impulse) or to the phase vocoder (window). A length below 2 throws `RangeError`.

```js
new EnvTable(length, start, points, lengths, type = 0)
new TrisegTable(length, init, seg1, p1, seg2, p2, seg3, fin, type = 0)
new PlnTable(length, coefs, range = 1)
new UsrHarmTable(length, amps)
new NoteTable(lowNote = 69, highNote = 81, lowFreq = 440, highFreq = 880)
```

- **`EnvTable`** - piecewise envelope: from `start` through each of `points`, a segment
  taking `lengths[i] / sum(lengths)` of the table. `type` 0 is linear, other values an
  exponential curve (values <= 0 are lifted to 1e-8 then). `points` and `lengths` must be
  arrays of the same non-zero length, `lengths` positive (`RangeError`). Segment sizes are
  truncated to whole samples; the tail left over holds the last value.
- **`TrisegTable`** - three segments, `seg1..seg3` relative durations, through `p1`, `p2`
  to `fin`; `type` as above.
- **`PlnTable`** - `coefs[i]` multiplies `x^i`, `x` running over `[-range, range]`
  (`coefs.length - 1` is the order).
- **`UsrHarmTable`** - sum of sines, `amps[n]` the amplitude of harmonic `n + 1`, peak
  normalised to 1.
- **`NoteTable`** - 127 entries, entry `n` is the frequency of MIDI note `n` when note
  `lowNote` sounds `lowFreq` and `highNote` sounds `highFreq` (an octave between them
  gives equal temperament). The two notes must differ (`RangeError`). A table of
  frequencies, not a waveform: look it up with `.lookup(note)` or `.toArray()[note]`.

## Generators (no audio input, only modulators)

### `Oscili` - interpolating table-lookup oscillator (`Oscili.h`)

```js
new Oscili(table, freq = 440, amp = 1, freqMod = null, ampMod = null, vecsize, sr)
```

- **`.setFreq(hz, mod = null)`**, **`.setAmp(amp, mod = null)`** - `mod` is
  any generator/effect instance whose output drives the parameter; omit or
  pass `null` to clear it.
- **`.setTable(table)`**, **`.setPhase(phase)`**.

### `Buzz` - band-limited pulse/buzz generator (`Buzz.h`)

```js
new Buzz(freq = 440, amp = 1, harmonics = 1, freqMod = null, ampMod = null, vecsize, sr)
```

- **`.setFreq(hz, mod = null)`**, **`.setAmp(amp, mod = null)`**,
  **`.setHarm(harmonics)`**.

### `Randi` - interpolated (ramped) random, a smooth LFO (`Randi.h`)

```js
new Randi(freq = 1, amp = 1, freqMod = null, ampMod = null, vecsize, sr)
```

- **`.setFreq(hz, mod = null)`**, **`.setAmp(amp, mod = null)`**.


### `PhOscili` - oscillator with a phase input (`PhOscili.h`)

```js
new PhOscili(table, freq = 440, amp = 1, freqMod = null, ampMod = null, phaseMod = null, vecsize, sr)
```

An `Oscili` whose lookup position is offset by `phaseMod`'s output (in table cycles), for
phase-modulation (FM-style) patches. Same methods as `Oscili`, plus
**`.setPhaseInput(obj | null)`**.

### `SyncGrain` - synchronous granular synthesis (`SyncGrain.h`)

```js
new SyncGrain(wave, envelope, freq = 10, amp = 1, pitch = 1, grainSize = 0.05, pointerRate = 1,
              freqMod = null, ampMod = null, pitchMod = null, grainSizeMod = null,
              overlaps = 100, vecsize, sr)
```

A stream of `grainSize`-second grains, one every `1 / freq` seconds, each reading `wave` at
`pitch` samples per sample under the `envelope` table. `pointerRate` moves each grain's
start through `wave` (0 repeats the same spot). At most `overlaps` grains sound at once
(`RangeError` below 1).

- **`.setFreq(hz, mod)`**, **`.setAmp(amp, mod)`**, **`.setPitch(ratio, mod)`**,
  **`.setGrainSize(seconds, mod)`**, **`.setPointerRate(rate)`**, **`.offset(seconds)`**
  (start of the first grain), **`.setTable(wave)`**, **`.setEnvTable(envelope)`**.
- Swap a table only for one of the same length: grains already running index the old
  length.

### `Pluck` - plucked string, Karplus-Strong (`Pluck.h`)

```js
new Pluck(freq = 440, amp = 1, decay = 20, freqMod = null, maxscale = 1, vecsize, sr)
```

A noise burst circulating in a tuned delay line with a lowpass. `decay` is the decay in
dB per second; `freq` below 20 Hz is raised to 20. `amp` and `maxscale` set the burst:
its amplitude is `amp` and its sample-and-hold rate `amp * 10000 / maxscale` Hz, so a
larger `amp / maxscale` is a brighter pluck. `maxscale` is full scale: 1 for normalised
samples (the C++ default of 32767 is for 16 bit integers).

- **`.setFreq(hz, mod)`**, **`.setDecay(dbPerSecond)`**, **`.setAmp(amp, maxscale = 1)`**
  (refills the string), **`.rePluck()`** (a new burst).
- It plays on its own; call `.rePluck()` for the next note. Fundamental period is
  `sr / freq` samples plus a couple of samples of filter delay.

## Effects (require an audio-signal input)

### `ADSR` - attack/decay/sustain/release envelope (`ADSR.h`)

```js
new ADSR(attack, maxAmp, decay, sustain, release, duration, input = null, vecsize, sr)
```

Applies the envelope to `input`'s output (not a modulator - the signal
being shaped).

- **`.setMaxAmp(amp)`**, **`.sustain()`**, **`.release()`**, **`.restart()`**,
  **`.setADSR(attack, decay, sustain, release)`**, **`.setDur(duration)`**.

### `Reson` - modulatable 2nd-order bandpass filter (`Reson.h`)

```js
new Reson(freq, bw, input, freqMod = null, bwMod = null, vecsize, sr)
```

- **`.setFreq(hz, mod = null)`**, **`.setBW(bw, mod = null)`**.

### `Comb` / `Allpass` - delay-line building blocks for reverb (`Comb.h`, `Allpass.h`)

```js
new Comb(gain, delayTime, input, vecsize, sr)
new Allpass(gain, delayTime, input, vecsize, sr)
```

- **`.setGain(gain)`**.

Combine several `Comb`s through a `Mixer`, then chain through a couple of
`Allpass`es, to build a Schroeder-style reverb (see
`third_party/sndobj/src/examples/schroeder.cpp` for the canonical topology):

```js
const mix = new Mixer();
for (const dt of [0.0297, 0.0371, 0.0411, 0.0437])
  mix.addObj(new Comb(0.7, dt, dry));
const ap1 = new Allpass(0.7, 0.01, mix);
const ap2 = new Allpass(0.7, 0.0017, ap1);
```

### `VDelay` - modulatable delay with feedback/feedforward/direct gain (`VDelay.h`)

Chorus/flanger/echo building block.

```js
new VDelay(maxDelayTime, delayTime, fdbGain, fwdGain, dirGain, input,
           timeMod = null, fdbMod = null, fwdMod = null, dirMod = null, vecsize, sr)
```

- **`.setMaxDelayTime(t)`**, **`.setDelayTime(t)`**,
  **`.setFdbgain(gain, mod = null)`**, **`.setFwdgain(gain, mod = null)`**,
  **`.setDirgain(gain, mod = null)`**.

### `Gain` - level control (`Gain.h`)

```js
new Gain(gainDb, input, vecsize, sr)
```

- **`.setGain(dB)`**, **`.setGainM(multiplier)`**, **`.dBToAmp(dB)`**.

### `Mixer` - N-input summer (`Mix.h`)

```js
new Mixer(vecsize, sr) // always starts empty; populate with addObj()
```

- **`.addObj(obj)`**, **`.deleteObj(obj)`**, **`.objNo`** (get) - number of
  currently mixed inputs.


### `IADSR` - envelope with initial and end levels (`IADSR.h`)

```js
new IADSR(init, attack, maxAmp, decay, sustain, release, end, duration, input = null, vecsize, sr)
```

`ADSR` that starts at `init` and ends at `end` instead of 0 (times in seconds, levels as
multiples of the input). Same methods as `ADSR`, plus **`.setInit(level)`**,
**`.setEnd(level)`**.

### `ButtLP` / `ButtHP` / `ButtBP` / `ButtBR` - Butterworth filters (`ButtLP.h`, ...)

```js
new ButtLP(freq, input, freqMod = null, vecsize, sr)         // also ButtHP
new ButtBP(freq, bw, input, freqMod = null, bwMod = null, vecsize, sr)   // also ButtBR
```

2nd order low-pass, high-pass, band-pass and band-reject. `freq` is the cutoff (LP, HP) or
centre frequency (BP, BR), `bw` the bandwidth in Hz. A modulator's output is added to the
parameter. **`.setFreq(hz, mod)`**, **`.setBW(hz, mod)`** (ignored by LP and HP).

### `Lp` - resonant low-pass (`Lp.h`)

```js
new Lp(freq, bw, input, freqMod = null, bwMod = null, vecsize, sr)
```

A `Reson` with a low-pass response (`.setFreq`, `.setBW` as for `Reson`). Its response
does not follow `freq` and `bw` in Hz: with `freq = 1000, bw = 100` the gain is already
down to 0.11 at 200 Hz. Use it as a gentle low-pass and judge by ear; `ButtLP` has an
exact cutoff.

### `Tap` / `Tapi` - extra read points on a delay line (`Tap.h`, `Tapi.h`)

```js
new Tap(delayTime, line, vecsize, sr)
new Tapi(delayTimeInput, line, vecsize, sr)
```

Read another delay line's buffer: `line` is a `Comb`, `Allpass`, `VDelay`, `SndLoop` or `Pluck`
(`TypeError` otherwise). `Tap` reads at a fixed `delayTime` seconds, at most the line's
(`RangeError`); **`.setDelayTime(seconds)`**. `Tapi` reads at the delay in seconds that
`delayTimeInput` outputs, interpolating, so it can sweep (chorus, flanger). Process the
line first, then the taps; they keep the line alive.

### `SndLoop` - loop sampler (`Loop.h`)

```js
new SndLoop(xfadeTime, loopTime, input, pitch = 1, vecsize, sr)
```

Records `loopTime` seconds of `input` (`RangeError` if not positive), then repeats it,
crossfading `xfadeTime` seconds at the join, at `pitch` times the recorded speed.
**`.setPitch(ratio)`**, **`.setXFade(seconds)`**, **`.reSample()`** (records again).

### `Ring` - ring modulator (`Ring.h`)

```js
new Ring(input1, input2, vecsize, sr)
```

`output[i] = input1[i] * input2[i]`.

### `Balance` - level matching (`Balance.h`)

```js
new Balance(input, comparator, lpFreq = 10, vecsize, sr)
```

Scales `input` so its smoothed level (rectified, lowpassed at `lpFreq` Hz) follows the
level of `comparator`, e.g. a filtered signal brought back to the level of the dry one.
**`.setLPFreq(hz)`**.

### `Hilb` - Hilbert transformer (`Hilb.h`)

```js
const h = new Hilb(input, vecsize, sr);
h.process();
h.real.block(), h.imag.block()   // two copies of the input 90 degrees apart
```

`real` and `imag` are `SndObj` outputs that `h.process()` fills; use them as inputs of
other objects (the building block of a single-sideband frequency shifter). Do not call
`process()` on them. They keep the `Hilb` alive.

### `Convol` - convolution (`Convol.h`)

```js
new Convol(impulse, input, scale = 1, vecsize, sr)
```

Convolves `input` with the `impulse` table (a reverb or cabinet response loaded into a
table, a short window, ...) using FFT blocks of the table's length. Output sample `n` is
`sum(impulse[k] * input[n - L - k])` with `L = impulse.len`, so it lags by `L` samples;
`scale` multiplies it. A long impulse costs one FFT of twice its length per `L` samples.

## Spectral processing (phase vocoder)

The phase-vocoder classes need the in-tree `rfftw` (FFTW 2.1.3,
`third_party/sndobj/src/rfftw`), compiled into the module with hidden
symbols. A spectral frame is `fftsize` floats (`block()` of a `PVA` has that
length); `PVS` turns it back into `hopsize` samples.

```js
const win = new HammingTable(1024, 0.5);          // 0.5 = Hann, 0.54 = Hamming
const src = new SndObj(null, 256, 44100);         // a plain input, fed by pushIn
const a = new PVA(win, src, 1, 1024, 256, 44100); // window, input, scale, fftsize, hopsize, sr
const b = new PVA(win, other, 1, 1024, 256, 44100);
const m = new PVMorph(0.5, 0.5, a, b);            // freq morph, amp morph, in1, in2
const out = new PVS(win, m, 1024, 256, 44100);    // window, input, fftsize, hopsize, sr

src.pushIn(samples);                              // Float32Array or Array, one hop
for(const x of [a, b, m, out]) x.process();       // in signal order
const block = out.block();
```

Argument order follows the C++ headers: `PVA(window, input, scale, fftsize,
hopsize, sr)`, not `(.., vecsize, fftsize)`.

| Class | Constructor | Methods |
|---|---|---|
| `HammingTable` | `(len = 1024, alpha = 0.54)` | `setParam(len, alpha)`, `len`, `lookup`, `toArray` |
| `SndObj` | `(input = null, vecsize = 256, sr = 44100)` | `pushIn(floats)` returns the write position; copies `input` when set |
| `PVA` | `(window, input, scale = 1, fftsize = 1024, hopsize = 256, sr)` | `fftSize`, `hopSize` (get), `setFFTSize`, `setHopSize`, `setWindow`, `setScale` |
| `PVS` | `(window, input, fftsize = 1024, hopsize = 256, sr)` | `fftSize`, `hopSize`, `setFFTSize`, `setHopSize`, `setWindow` |
| `PVMorph` | `(freqMorph, ampMorph, in1, in2, freqMod?, ampMod?, vecsize = 1024, sr)` | `setFreqMorph(v, mod?)`, `setAmpMorph(v, mod?)`; 0 is `in1`, 1 is `in2` |
| `PVMix` | `(in1, in2?, vecsize = 1024, sr)` | |
| `PVBlur` | `(input, blurTime, hopsize = 256, vecsize = 1024, sr)` | `setBlurTime(s)` |
| `PVTransp` | `(input, pitch = 1, mode = 0, pitchMod?, vecsize = 1024, sr)` | `setPitch(ratio, mod?)`, `setMode(0 normal, 1 keep formants)` |
| `PVFilter` | `(input, filterSpec, amount = 1, amountMod?, vecsize, sr)` | `setAmount(v, mod?)`, `setFilterInput(obj)` |
| `PVMask` | `(gain, input, maskSpec, gainMod?, vecsize, sr)` | `setMaskGain(v, mod?)`, `setMaskInput(obj)` |

Setters on the wrong class throw `TypeError`. A window table, input or modulator
given to a constructor or setter is kept alive by the object that uses it.
`SndObj` is the base class: with no `input`, `process()` returns `false` and the
output holds what `pushIn` wrote. `examples/morph-instrument.js` uses it to feed
two STK instruments into `PVA`.

### `SpecVoc` - cross-synthesis (`SpecVoc.h`)

```js
new SpecVoc(input, input2, vecsize = 1024, sr)
```

Both inputs are `PVA` outputs. The result has the magnitudes of `input` and the phases
of `input2`; feed it to a `PVS`.

## Upstream defects the binding works around

> In progress: `patches/sndobj-*.patch` (balance, buttbp, envtable/notetable, lp, pv-output, pvmask,
> syncgrain) fix most of the defects below in the library itself; until they are built, tested and the
> subclasses removed, the table is still what the binding does. State and steps: `doc/plans/sndobj-patches.md`.

The classes below are subclassed in `sndobj-fixes.hpp` (constructor magic dispatch is
unchanged) because the library's own code is wrong; see `BUGS` for each. `Hilb` and `Convol`
are fixed by `patches/sndobj-*.patch`, applied to a build-tree copy of the sources.

| Class | Library defect | Binding |
|---|---|---|
| `Pluck` | noise source `Randh` never produces output, the string starts silent | fills the delay line itself |
| `Balance` | uninitialised delays, `0 * HUGE_VAL` = NaN at the start | zeroed, gain 0 at zero power |
| `ButtLP/HP/BP/BR` | difference equation is not the Butterworth filter | direct form II with the computed coefficients |
| `EnvTable`, `NoteTable` | guard/tail entries never written | filled after construction |

## Not bound (possible future work)

- **`Pan`** - constant-power stereo pan. Its constructor manufactures two
  extra live `SndObj` taps (`left`/`right`), a different lifetime shape
  than every class above (which only ever take caller-supplied
  dependencies); left out of this first pass. Run two independent mono
  chains for stereo placement in the meantime.
- File/realtime-device/MIDI I/O (`SndWave`, `SndRTIO`, `SndMidi*`, ...) -
  use the `sndfile` module for file I/O instead.
- The rest of the FFT family (`SinAnal`, `SinSyn`, `IFGram`, `PVRead`, `PVTable`, `SpecMult`, `SpecThresh`, ...).
- `StringFlt` on its own (a string resonator driven by an input; `Pluck` is bound), `Ap`, `TpTz`,
  `HiPass`/`LowPass`, `Lookup`/`Lookupi`, `Phase`, `Interp`, `Unit`, `FastOsc`/`Osc`/`Osci`/`Oscilt`.
- `Pitch`/`Ptrack` (use the `aubio` module) and `Bend`/`MidiIn`/`MidiMap` (use `portmidi`).
- `PVFilter`/`PVMask` with a `Table` instead of a spectrum `SndObj`.
- `SndRTIO`, `SndMidiIn`: see "Not bound" above; the OSS-only MIDI backend has nothing to read on this kernel.
