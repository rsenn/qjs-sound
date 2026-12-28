# lab shell: directives for the qjsm REPL

`lab/shell.js` adds `.name` directives to qjsm's `repl` module (a leading `\` works too,
as for qjsm's own directives). They build
a processing graph, sweep parameters, read and write sound files and breed
instruments, all from the prompt. Same functions from a script, no tty:
`createShell().run('.render env')`.

```sh
QUICKJS_MODULE_PATH="$PWD/build/<triplet>;/usr/local/lib/quickjs" qjsm -i lab/lab.js
qjsm> .help
```

`lab.js` makes the shell (`shell` is a global) and calls `attach(shell)`.
qjsm creates the `repl` global only after the start-up script ends, so
`attach()` polls for it and then fills `repl.directives`.

## Model

- **Graph** = a table of named nodes `{ kind, params, inputs }`, the spec
  format of `lab/evolve.js`. Any kind in `.kinds` works: `osc noise fm
  biquad gain shape delay adsr mix mul`, plus `stk.*`, `sndobj.*` and
  `labsound.*` where those modules load (see "Module kinds").
- A node's output is what its **inputs** feed it. The root of a render is
  the node nothing else uses (the envelope, usually `adsr`).
- **Buffers** = named mono `Float32Array`s at `graph.config.sr`. `.render`
  writes `out` (or `as=`), `.sweep` writes `sweep`, `.read` writes `in`.
- A render is one note: `noteOn(freq)` at 0, `noteOff` at `hold`
  (default 0.6 * `dur`). An `osc` follows the note, so sweep its `ratio`,
  not its `freq`.
- Arguments are words; `k=v` words are options (numbers and `true`/`false`
  are converted), the rest are positional. Quotes group words.

## Module kinds

A class of a module is the kind `module.classname` in lower case. `.node` also
takes it without the module and in any case (`oscili`, `Oscili`,
`sndobj.Oscili`). The kind name itself wins, then a spelling as written
(`gain` is the lab's own, `Gain` is SndObj's), then any case, in the order
stk, sndobj, labsound. A parameter
is a constructor argument or setter of the class; `.kinds` lists them. Breeding
does not draw these kinds, apart from the few with ranged parameters.

| Kinds | Notes |
|---|---|
| `stk.*` | instruments, generators, filters, delays, effects; `stk.fileloop`, `stk.filewvin`, `stk.granulate` need `file=`; stereo effects take one channel; `control=N,V` calls `controlChange` |
| `sndobj.*` | oscillators, envelopes, filters, delay lines, phase vocoder; `ring balance mixer pvmorph pvmix pvfilter pvmask specvoc` take two inputs, the first connected one and the sum of the others |
| `labsound.*` | the Web Audio nodes; `audiobuffersource` and `convolver` need `file=`; `analyser` passes its input on |

- `labsound` renders offline: the inputs of a node are rendered first and
  played into it. From JS use `await renderSpec(spec, o)`; `renderNote()`
  throws for such a tree.
- A note restarts SndObj envelopes and plucks; an envelope releases at its end.

## Directives

| Directive | Does |
|---|---|
| `.node NAME KIND [k=v ...]` | define (or redefine, keeping its inputs) a node |
| `.kinds` | kinds with arity (source, effect, combiner) and parameters |
| `.connect A B [C ...]` | feed A into B, B into C |
| `.set NAME k=v ...` | change parameters |
| `.drop NAME` | remove a node and the connections to it |
| `.nodes` | print the graph as a tree, roots first |
| `.render NAME [freq dur hold] [as=BUF] [file=PATH] [play=true]` | one note; prints rms, peak, centroid, pitch, decay |
| `.sweep ROOT [NODE.]PARAM FROM TO [STEPS] [log=true] [freq dur hold] [file=PATH]` | one note per value, table of measurements |
| `.info FILE` | format, encoding, channels, rate and length of a sound file, without loading it |
| `.read FILE [as=BUF] [from=SEC] [to=SEC\|dur=SEC]` | load a sound file, or a part of it, as mono, resampled; `.raw` is STK's wavetable format, `.read ahh.raw` finds them by name |
| `.resample [BUF] ratio=N [as=resample] [file=PATH] [play=true]` | change speed like a tape: `ratio=2` is twice as long and an octave down (`.stretch` changes only one of the two) |
| `.cut [BUF] from=SEC to=SEC\|dur=SEC [as=cut]` | take a part of a buffer |
| `.concat BUF BUF ... [gap=SEC] [as=concat]` | join buffers end to end, with silence between |
| `.mix BUF ... [gain=1,0.5] [at=0,SEC] [as=mix]` | layer buffers; `gain=` and `at=` take one value for all or one per buffer; levels are not limited. These three also take `file=` and `play=` |
| `.filter [BUF] NODE [tail=SEC] [freq=220] [as=filter]` | run a buffer through a node: it feeds every effect that has no input; `tail=` adds time for echoes to ring out; takes `file=` and `play=` |
| `.stop` | silence `.play`, `.breed listen`, `.midi in` and `.midi out` |
| `.save FILE`, `.load FILE` | write the node graph as JSON; `.load` replaces the current one (buffers and songs are not saved) |
| `.write [BUF] FILE [bits=8\|16\|24\|32\|float]` | write a buffer (default the last one); format by extension, 16 bit unless `bits=` (flac: 8 to 24, ogg: none); integer files clip at full scale |
| `.buffers` | list buffers with their length |
| `.play BUF\|NODE [freq= dur= hold=] [device=N\|NAME]` | play a buffer, or one rendered note of a node; `device=` picks an output from `.devices` (portaudio) |
| `.devices` | list the audio devices with index, channels, rate and host API; `*in`/`*out` mark the defaults |
| `.record [seconds=5] [device=N\|NAME] [as=rec] [file=PATH] [play=true]` | record an input as mono (portaudio); `NAME` is a part of the device name |
| `.stretch [BUF] [ratio=1] [semitones=0] [engine=] [as=stretch] [file=PATH] [play=true]` | change length (`ratio=2` is twice as long) and pitch, independently; `engine=rubberband` (default) or `soundtouch` |
| `.pitch [BUF] [step=SECONDS] [method=yinfft]` | pitch over time in Hz and note names, at most 40 rows unless `step=` |
| `.onsets [BUF] [method=default] [threshold=] [split=true] [as=hit]` | times of the hits; `split=true` cuts them into buffers `hit0`, `hit1` ... |
| `.tempo [BUF]` | beats per minute and beat times; needs a few seconds of steady rhythm |
| `.notes [BUF] [as=notes] [silence=DB] [minioi=MS]` | transcribe a one-line melody (aubio) into a song for `.midi render`, `out` and `write` |
| `.midi write [SONG] FILE` | save a song as a MIDI file: channel messages at one tempo |
| `.midi load FILE [as=NAME]` | load a MIDI file, list its tracks |
| `.midi render NODE [SONG] [track=N] [seconds=N] [tail=0.5] [drums=true] [as=midi] [file=PATH] [play=true]` | play its notes on a node, mixed to one buffer |
| `.midi in [NODE\|stop] [device=N\|NAME] [voices=8] [gain=0.3] [lead=0.1]` | play a node live from a MIDI keyboard (portmidi); without `NODE` it lists the inputs |
| `.midi out [SONG\|stop] [device=N\|NAME] [track=N]` | send a loaded song to a MIDI port (synth, keyboard), all channels as in the file; without `SONG` it lists the outputs |
| `.breed SUB ...` | genetic search, below |

Examples:

```
.node o osc type=saw
.node f biquad type=lowpass freq=800
.node env adsr
.connect o f env
.render env freq=220 dur=0.5 as=a
.sweep env f.freq 200 8000 6 log=true file=sweep.wav
.write a a.flac
.read cello.wav as=t
.stretch t ratio=1.5 semitones=-2
.onsets t split=true
```

`.sweep` output (centroid rises with the cutoff):

```
      freq      rms     peak  centroid    pitch   decay
       200   0.2553   0.7089     253.6    219.4  0.4693
      2339   0.2041    1.072      1360    219.4    0.48
```

- `STEPS` is the fifth word or `steps=N`, default 9; `log=true` spaces the
  values geometrically.
- `PARAM` alone sweeps a parameter of `ROOT`; `NODE.PARAM` sweeps one deeper
  in the tree. The graph is rebuilt for every value, so an envelope's state
  never leaks into the next step, and the table is left unchanged.
- `file=` writes all notes one after another, 0.1 s apart.

`BUF` defaults to the last buffer made. `.stretch` needs the `rubberband` or
`soundtouch` module, the other three need `aubio`.

`.midi render` plays every note on a fresh copy of the node, so chords need
no voice setup; equal notes are rendered once. Velocity scales the level,
`tail` is how long a note rings after key up, and channel 10 (drums) is left
out unless `drums=true`. Program changes, pedals, pitch bend and
controllers are ignored. A mix that would clip is scaled down.

## Tab completion

With grey text after the cursor (the rest of an earlier line from the
history, or the one completion left) Tab takes it. Otherwise Tab completes each argument by its place: node names, kinds (the second
argument of `.node`), parameters and their choices, buffers, `.breed`
subcommands, `key=` options and file names. New names and numbers are not
completed. The directive name is completed by the `repl` module of
qjs-modules.

## Breeding

| `.breed` | Does |
|---|---|
| `new [size=16 seed=N depth=3 elite=2 ...]` | random population, options of `Population` |
| `goal centroid=2500 decay=0.4 [pitch rms gens=10 freq dur]` | evolve toward properties, prints the best per generation |
| `match BUF [gens=10 freq hold]` | evolve toward a recorded sound (log spectrum distance) |
| `table` | individuals with score and description |
| `rate I SCORE` | score one by ear, higher is better |
| `next` | breed the next generation from the scores |
| `listen [I\|all] [dur]` | play individuals, level capped at half scale |
| `keep I [as=NAME]` | copy individual I into the graph as `NAME` (default `bred`), children `NAME.0`, `NAME.0.1` ... |
| `save FILE` / `load FILE [seed]` | population as JSON specs |

By ear: `.breed new`, `.breed listen all`, `.breed rate 3 5`, `.breed next`.
Automatic: `.breed goal centroid=2000 gens=20`, then `.breed keep 0` and
`.sweep bred ...` to explore the winner.

## Library use

```js
import { createShell } from './lab/shell.js';
import { readSound, writeSound } from './lab/io.js';
import { range, sweep, table } from './lab/sweep.js';

const sh = createShell({ log: console.log, playBuffer });   // both optional
await sh.run('.node o osc');                                  // leading . or \ optional
sh.graph;  sh.buffers;  sh.pop;                             // Map, Map, Population
```

- `readSound(file, { rate, seconds })` -> `{ data, rate, channels, seconds }`
- `writeSound(file, data, rate)` -> `{ file, frames, seconds }`
- `range(from, to, steps, log)`, `sweep(make, values, { freq, dur, hold })`,
  `table(rows, name)`, `concat(rows, gap)`

## Colors

On a terminal the output of the directives is colored, and `.help` lists
them by section (`lab/color.js`, xterm-256 colors). `NO_COLOR=1` or a redirected output
switches both off.

## Limits

- The graph is a tree of specs: connecting one node into two consumers
  duplicates it (two separate instances).
- Playback goes through the `play` path of `lab.js` (labsound); `.play`
  and `.breed listen` need a sound device, everything else does not.
- `.record` blocks the prompt until it is done.
- `.midi in` keeps the node's parameters of the moment it started; run it again after `.set`. Latency is
  `lead` plus one 43 ms chunk, and a directive that blocks (`.record`, `.render`) interrupts the sound.
- labsound kinds cannot be played live.
- `.notes` expects one note at a time; chords and reverberant recordings give wrong notes.
- `.midi out` sends channel messages only (no SysEx). Quitting while it plays can leave notes sounding on the
  synth; `.midi out stop` first.
- Test: `tests/lab/shell-test.js`, offline.
