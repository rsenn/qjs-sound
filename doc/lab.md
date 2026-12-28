# lab: audio playground and shared processing graph

`lab/` runs three ways with the same helpers:

```sh
QUICKJS_MODULE_PATH=build/<triplet> qjsm -i lab/lab.js    # REPL, labsound + stk + sndobj
qjsm lab/lab.js script.js                                 # a script with the helpers as globals
python3 -m http.server   # then open /lab/index.html      # browser, its own Web Audio
```

`help()` lists everything. Snippets in `lab/examples.js` run in the REPL
(`example('beep')`, `list()`) and in the page's picker.

## The graph

Nodes of **plain JS, stk and sndobj** connect into one pull graph. Every node
renders `config.block` (256) mono samples at `config.sr` (the context's rate)
per pull and sums its inputs.

```js
const n = chain(
  stk('SineWave', { freq: 440 }),                       // stk generator
  sndobj(src => new lib.sndobj.Reson(800, 100, src, null, null, config.block, config.sr)),
  gain({ gain: 0.5 })                                   // plain JS
);
const pcm = render(n, 1);                               // Float32Array, offline
play(n);                                                // or live through Web Audio
```

| Node | From | Notes |
|---|---|---|
| `osc noise gain mul adsr biquad delay` | `blocks.js` | work in a browser; `osc` is naive (aliases), an input is FM |
| `stk(name, { args, freq, ratio, track })` | `adapters.js` | any stk class; `set('x', v)` calls `setX(v)`; mono channel 0 |
| `sndobj(build, { track })` | `adapters.js` | `build(input, block, sr)` returns a SndObj or an array in processing order |
| `instrument(build, { voices })` | `blocks.js` | polyphonic, `noteOn(freq, amp)`, `noteOff(freq)` |

- `n.noteOn(f)` / `n.noteOff()` walk the upstream nodes: oscillators retune,
  `adsr` gates, stk instruments get `noteOn`. `track: false` keeps a fixed pitch.
- `render(node, seconds, [[t, 'noteOn', 440], [t2, 'noteOff']])` runs offline;
  `rms(a)` and `pitch(a)` measure the result.
- `mul(a, b)` multiplies two nodes, so an stk `ADSR` can act as an amplifier.
- A node reached twice in one pull renders once; feedback reads the previous block.

## Live playback and where LabSound fits

JS cannot run on LabSound's audio thread, so `play(node, { out })` renders
chunks in JS about 0.15 s ahead and schedules each as an `AudioBufferSourceNode`
into `out` (default the destination). Consequences:

- LabSound / Web Audio nodes can sit **after** the graph (`out` = any AudioNode,
  see the "stk + sndobj + web audio" example), not in the middle.
- Chunks are one-shot source nodes; the binding releases them once they have played
  out (checked with 600 chunks: flat memory), so `play()` can run for long sessions.
  Not so in a quickjs-ng build, where nothing is released (BUGS,
  labsound-sweep-disabled-on-quickjs-ng). A native bridge node avoids the nodes altogether.
- Latency is the lead time; notes and `set()` take effect at the next chunk.
- STK and SndObj on qjsm are the native modules; a browser gets the same bindings from
  `build/wasm/em-sound.js` (`lab/web-modules.js`, see "Breeding by ear" below).
- A LabSound node that calls an stk/sndobj object natively would lift the
  limits (TODO.md, "Lab").

Both modules are set to one rate: `Stk.setSampleRate(config.sr)` and
`SndObj(…, block, sr)`. A mismatch changes the pitch without an error, which
is why `tests/lab/graph-test.js` measures pitch (440 Hz in gives 439.8 Hz out
through stk, sndobj and JS).

## Evolving instruments

An instrument is **data**: a tree `{ k, p, i }` of kind, parameters and input
specs. `buildSpec(spec)` makes the graph nodes (a missing parameter takes the
middle of its range), so specs can be saved as JSON, mutated and crossed.

```js
const spec = gene('adsr', { s: 0.6 },
  gene('biquad', { type: 'lowpass', freq: 1200 },
    gene('mix', {}, gene('osc', { type: 'saw' }), gene('osc', { type: 'square', ratio: 2 }))));

instrumentOf(spec, { voices: 4 }).noteOn(220);   // plays like any instrument
describe(spec);   // adsr[0.01 0.1 0.6 0.3](biquad[lowpass 1200 0.707](mix(osc[saw..], osc[square..])))
```

| Helper | Does |
|---|---|
| `randomSpec({ rng, depth, only })` | a random tree; the root is always an envelope |
| `mutate(spec, { rate, strength })` | parameters drift; sometimes a kind swap, a new subtree, an inserted or removed effect |
| `crossover(a, b)` | a random subtree of `a` replaced by one of `b` |
| `makeRng(seed)` | seeded source: the same seed repeats a run |
| `kinds`, `register(name, { arity, params, make })` | the pool: osc noise fm biquad gain shape delay adsr mix mul, plus `stk.*`, `sndobj.*` and `labsound.*` where the modules load ([shell.md](shell.md), "Module kinds") |
| `renderNote(spec, { freq, dur, hold })` | one note offline |
| `audition(spec \| individual, opts)`, `tour(pop)` | listen, scaled to half level |
| `features(pcm)` | rms, peak, centroid, pitch, decay |
| `fitnessGoal({ centroid, decay, pitch, rms })` | score by numbers: minus the log distance, 0 is a match |
| `fitnessMatch(targetPcm)` | score by log-spectrum distance to a recording (a `renderNote()`, or a sample from sndfile) |
| `new Population({ size, elite, immigrants, mutationRate, crossoverRate, seeds, rng })` | `evaluate(fn)`, `rate(i, score)`, `next()`, `run(fn, generations, onGen)`, `best()`, `table()` |

Higher fitness is better. A broken or silent instrument scores -1e6 or -1e5.
`next()` keeps the `elite` best, adds `immigrants` random newcomers and breeds the
rest by tournament selection, crossover and mutation. Any `fn(spec)` works as
fitness, sync or async, so a rating can also come from a person:

```js
const pop = new Population({ size: 8, rng: makeRng(1) });
await tour(pop);                 // listen: prints an index, plays each
pop.rate(3, 5); pop.rate(6, 4);  // unrated count as worst
pop.next();                      // breed; tour again, repeat
```

Notes:

- Rendering runs in plain JS and is slow on this qjsm (a 0.3 s note costs about
  40 ms, its spectrum 90 ms), so keep `dur` short in a fitness function and
  expect tens of seconds for a run of a few hundred individuals.
- The population converges quickly (clones after 3-4 generations); raise
  `immigrants` or `mutationRate` to keep it varied.
- The `stk.*` kinds breeding draws are kept only if they build and sound at
  start-up; the FM
  instruments need STK's rawwaves, which `loadModules()` points at
  `third_party/stk/rawwaves/`.
- `tests/lab/evolve-test.js` (ctest `lab-evolve`, about 35 s) covers building,
  repeatability, bounded size, selection never losing its best and improving.

## Shell directives

`qjsm -i lab/lab.js` also adds `.name` directives (`.node`, `.connect`,
`.sweep`, `.read`, `.write`, `.breed`, ...) to the repl module; see
[shell.md](shell.md).

The installed `qjs-sound-lab` command starts the same shell, or runs a script
given as its argument; `qjs-sound-lab --help` prints the usage.

## Breeding by ear in the browser

`lab/breed.html` is a front end for the evolve.js engine: a grid of instruments to play,
rate with 1 to 5 stars and breed.

```sh
node web/serve.mjs 8765          # serves the repo root; then open http://localhost:8765/lab/breed.html
```

- Each individual is rendered once as a note (pitch and length from the header) and played as
  an `AudioBuffer`; loudness is levelled so a quiet instrument is not rated down for it.
- **Breed next generation** (Enter): the two best stay, the rest are bred from your favourites;
  unrated count as worst. **Back** returns to the previous generation with its ratings.
  Digit keys play individuals 1 to 10, Escape stops.
- The instruments use the plain-JS blocks and, when `build/wasm/em-sound.js` exists
  (`cmake -DBUILD_WASM=ON -DWASM_MODULES=ON`), the real STK and SndObj units; the header
  line says which. Without the build the page still works on the JS blocks.
- **Save** / **Load** write the whole population as JSON; the page also keeps it in
  `localStorage`. `json` on a card copies one instrument's spec, `wav` downloads its note.
- `lab/breeder.js` is the model (no DOM), tested by `tests/lab/breeder-test.js` on qjsm
  (`lab-breeder`) and on the wasm build in node (`wasm-lab-breeder`).

### Decisions and findings (breeder, 2026-12-03)

- **Render, then play.** Each instrument is rendered offline on the main thread and played as an
  `AudioBuffer`, not run live in an AudioWorklet: it works with every block (JS, STK, SndObj) and needs no
  worklet build. 12 one-second notes take about 0.3 s in Chrome (the first render after loading about 2.7 s,
  warm-up), 0.12 s in node.
- **One binding, two hosts.** The browser uses the same `quickjs-stk.cpp` / `quickjs-sndobj.cpp` as qjsm, through
  `em-sound.js`; `lab/web-modules.js` leaves `qjsMirrorIn` on (JS writes into a `StkFrames.buffer` reach C) and gives
  the wavetable directory explicitly (`/third_party/stk/rawwaves/`, embedded in the wasm), so the page does not
  depend on where the server's root is.
- **`Population` rules the model.** A spec given to `Population` (seeds, `replace()`, `Load`) goes through
  `sanitize()`, which wraps it in an `adsr`: a loaded `osc` shows up as `adsr[...](osc[...])`. `next()` throws
  without a rating, so `Breeder.next()` checks first and leaves history alone.
- **Loudness is levelled** (peak to 0.6, at most 20x) for playback and for the waveform; the rendered notes are
  not changed, so `wav` exports and `pcm(i)` stay as rendered.
- **Checked:** `tests/lab/breeder-test.js` (qjsm 21 checks, wasm in node 22); in Chrome the page loads the wasm,
  draws 12 cards, rating, breeding, Back, reload from `localStorage` and a play click work. **Not checked:**
  listening to it, a second browser, a phone, the page without the wasm build, `ctest` with the new
  `lab-breeder` and `wasm-lab-breeder` entries (added to the CMake files, never configured).
