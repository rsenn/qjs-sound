# WebAudio binding TODO

# Pending (collected 2026-12-04)

Open work from the stk binding and wasm sessions; details sit in the sections named.

1. [ ] stk: bind more instruments and effects (list: "stk binding gaps" below). Next batch, in this order:
       setters of the effects (setT60, setShift, Chorus, FreeVerb), Noise.setSeed, Modulate setters,
       then the classes not bound at all (FileWvOut, Sampler, Skini, Modal ...). Each batch: tests in
       tests/bindings/stk-test.js, doc/native/stk.md, ChangeLog, wasm check.
4. [ ] Browser: confirm real MIDI into examples/stk-live-instrument.js in a normal tab (web/midi-roundtrip.html
       already proved the shim; the live instrument with a keyboard was never confirmed by hand).
5. [ ] wasm: real stk peers for InetWvIn/InetWvOut need a raw-stream bridge to TCP/UDP (#inet-bridge,
       websockify not tried); sndobj interfacing classes once bound (#shim-sndobj); microphone path of
       RtWvIn untested by hand (doc/plans/wasm-stk-sndobj.md).
6. [ ] Environment: PulseAudio has only the manual module-alsa-sink workaround (lost on a sound server
       restart); a permanent fix (default.pa / pulse config) waits for the user's yes.

8. [~] sndobj: fix all open sndobj-* BUGS by patches (in progress, interrupted 2026-12-04; full state, decisions and
       the ordered steps are in doc/plans/sndobj-patches.md). Written, not yet built or run: 7 patches in
       patches/sndobj-*.patch (balance, buttbp, envtable+notetable, lp, pv-output, pvmask, syncgrain), 7 tests in
       tests/vendor/ and their foreach(_t ...) wiring in CMakeLists.txt. Left: build and ctest -R sndobj, valgrind on
       two tests, remove BalanceFixed/ButtFixed/SetMaskInput/EnvTable tail/NoteTable guard workarounds from
       quickjs-sndobj.cpp and sndobj-fixes.hpp, update doc/native/sndobj.md (Lp section), delete the BUGS entries,
       final ChangeLog entry. Decision for the user: Lp has no upstream reference, the patch defines a resonant
       low-pass at fr/bw (doc/plans/sndobj-patches.md, "Decisions").
9. [ ] Uncommitted work of other sessions in the tree, not part of item 8: wasm (quickjs-stk.cpp mirror hints,
       wasm/*, web/qjs-worker.js, lab/web-modules.js, tests/wasm/), quickjs-labsound.cpp + tests/bindings/
       labsound-ended-source-nodes-released.js (CMakeLists.txt test wiring), doc/lab.md, doc/plans/wasm-stk-sndobj.md,
       tests/lab/breeder-test.js. third_party/stk and third_party/LabSound show as modified because the build applies
       patches/ to the real source trees.
10. [ ] Logged in BUGS, not fixed: js-object-pointer2-leaks-reference (js-utils.h:45, no caller here, shared helper
       file, check the other qjs-* projects), rtmidi-errors-thrown-as-typeerror (quickjs-stk.cpp:4960).
7. [ ] Uncommitted work to sort out before the next commit: quickjs-labsound.cpp, CMakeLists.txt, BUGS,
       ChangeLog, TODO.md, doc/ and tests/bindings/labsound-ended-source-nodes-released.js (the labsound
       sweep fix, 2026-12-04); seven patches/sndobj-*.patch and tests/vendor/sndobj-*.cpp from another
       session (check that CMakeLists.txt wires them); third_party/LabSound and third_party/stk show as
       modified submodules (pointer bump or local changes, not decided).
8. [ ] labsound: ended sources are still never released under quickjs-ng (reachable_from_js is always true
       there; BUGS, labsound-sweep-disabled-on-quickjs-ng). Needs a reference-count source for ng, or a
       sweep that does not depend on it (an onended hook that marks the node).
9. [ ] labsound: confirm the sweep fix in a real lab session (`play()` of minutes, rss flat) and check the edge
       cases of the played-out test (getCursor() < 0 while PLAYING): playbackRate 0, a source with no
       buffer, a grain with offset. Then raise the play() chunk rate if lower latency is wanted (item 6 of Lab).
10. [ ] wasm: sndobj array mirrors (view_array) are not hinted: every call into C still compares them in full
       (cost not measured). Hint them the way StkFrames.buffer is (qjs_mirror_hint/qjs_mirror_touch in
       js-engines/qjs-api-wrap/emscripten-qjs-lib.js, frames_self/frames_opaque in quickjs-stk.cpp).
11. [ ] wasm: objects dropped in JS are freed only when the host GC runs, and the host cannot see wasm heap
       use; the heap now grows (ALLOW_MEMORY_GROWTH=1) and the loop test passes, but a page that renders
       for a very long time still holds garbage until V8 collects. Consider a periodic collection or an
       explicit release (a free() on instruments) for the lab and the inverse synth page (qjs-ort).
12. [ ] wasm: run the three fixes in a real browser tab once (qjs-ort ran 400 renders in headless Chrome 158;
       Firefox and Safari never; growth of the heap in a worklet is untested).

# Lab (lab/)

First version done 2026-11-29 (REPL + browser page, Web Audio helpers). Open:

1. [x] Shared processing graph done 2026-11-29 (doc/lab.md, tests/lab/graph-test.js).
       Open on it: more stk units behind `stk()` need no code, but a mono
       channel is assumed; stereo instruments (FreeVerb, JCRev) are not handled.
2. [ ] Run lab/index.html in a real browser (serve the repo root, e.g.
       `python3 -m http.server`): Run, Stop, examples, console, `play()`.
       The server start was denied by the auto-mode classifier.
3. [ ] Native bridge: a LabSound node whose process calls an STK/SndObj
       object on the audio thread (no JS), so LabSound can sit in the middle
       of a graph in real time (see "Cross-cutting design" below).
4. [x] Browser: STK/SndObj as graph nodes done 2026-12-03: the real bindings from build/wasm/em-sound.js
       (lab/web-modules.js -> loadModules(given)), rendered offline on the main thread.
       Open: live in an AudioWorklet (em-sound-worklet.js) instead of render-then-play.
5. [x] Timers fire in `qjsm -i` at the prompt (checked 2026-11-29 through a pipe).
6. [x] labsound-ended-source-nodes-not-released fixed 2026-12-04 (play() no longer leaks).
       Open on it: raise the chunk rate again if lower latency is wanted.
7. [x] Browser UI for breeding by ear done 2026-12-03: lab/breed.html (doc/lab.md, tests/lab/breeder-test.js).
       Open: listen to it (only checked headless and in Chrome, never heard); play a chord or phrase,
       not one note; a keyboard/MIDI to play an instrument live; lock an individual against change;
       show parents; per-kind switches (leave stk or sndobj out); render in a Worker for big populations.
8. [ ] Evolution: speed (JS rendering is about 10x slower than real time here, a native
       bridge or a lower rate would help), diversity (niching, novelty), spec
       import of a hand-built node graph, stereo kinds.
9. [~] Shell directives (lab/shell.js, `.help` in `qjsm -i lab/lab.js`): graph
       (.node .connect .set), .sweep, .read/\write (sndfile), .breed done
       2026-11-29, tested offline (tests/lab/shell-test.js). Open on it:
       - portaudio in/out and portmidi in/out directives (.midi, .record)
       - aubio analysis directive (onset, pitch) next to .render's features
       - LabSound nodes in the directive graph (only after it, via play out)
       - the graph is a spec tree: fan-out of one node duplicates it
       - tab completion knows node/kind/buffer names only, not files
       - ctest wiring of shell-test.js (like lab-graph)

10. [ ] Breeder (lab/breed.html) follow-ups: listen to it and fix what sounds wrong; run
       `ctest -R 'lab-breeder|wasm-lab-breeder'` once the build tree is configured (never run); check the page
       without `build/wasm` (JS blocks only), in Firefox and on a phone; the `wasm-lab-breeder` test needs
       `-DBUILD_WASM=ON -DWASM_MODULES=ON`. Decisions and findings: doc/lab.md, "Decisions and findings (breeder)".

## Browser build (web/)

Playground plan: compile a **subset of stk and sndobj to WASM with
emscripten** for the web playground (lab/index.html), as graph nodes beside
the plain-JS blocks. Start with the units the evolve registry uses
(stk: Plucked Clarinet Rhodey Wurley TubeBell PercFlut BeeThree BiQuad;
sndobj: Reson), export through one table-driven wrapper (item 2) and run
them in an AudioWorklet (item 1). Not started.

Proof of concept done (see ChangeLog 2026-11-18); open:

1. [ ] Run web/index.html in a real browser (AudioWorklet needs a secure
       context: localhost or https) and listen to all three units.
2. [ ] More STK units behind the same block API (80 of 90 sources compile);
       a table-driven export instead of one hand-written function set.
3. [ ] SndObj's FFT family needs a vendored rfftw (not in the tree).
4. [ ] Float32 end to end: STK works on double frames, so every block is
       converted (see doc/api-interoperability.md, StkFloat).
5. [ ] The labsound module in the browser is the browser's own Web Audio;
       nothing to build, but examples/webaudio-test.js should be checked
       there.

Same API in the browser (reuse quickjs-stk.cpp / quickjs-sndobj.cpp, no second binding):

- [x] `wasm/` standalone project + `-DBUILD_WASM=ON`: libstk.a, libsndobj.a (emcc 6.0.10).
- [x] Adapter: js-engines-2 built qjs-api-wrap/emscripten-*; `-DWASM_MODULES=ON` builds
      build/wasm/em-sound{,-worklet}.js; ctest wasm-* run the node tests (not yet Chrome).
- [x] RtWvOut shim (SharedArrayBuffer ring + AudioWorklet, scripts run in a Worker): web/examples.html.
- [x] RtMidiIn/RtMidiOut (Web MIDI shim, page keyboard): stk-live-instrument.js runs in Chrome.
- [x] InetWvIn/InetWvOut over WebSocket (examples/inet-test.js, web/wsrelay.mjs); the link is clean
      (WASM_ALLOW_UNDEFINED off).
- [x] libsndfile and libsamplerate in wasm (examples/sndfile-roundtrip.js; no FLAC/Ogg/Vorbis/Opus/MPEG).
- [x] Open a file the user picked in the page from a script (Files picker + FS export; picker not hand-tested).
- [x] RtWvIn over a capture-worklet ring (test tone verified; real microphone not hand-tested).
- [x] morph-instrument.js live in the browser (real time after the adapter's mirror fixes).
- [x] Real Web MIDI input and output verified (Midi Through loopback, web/midi-roundtrip.html).
- [ ] A raw-stream bridge to real stk
      peers; see doc/plans/wasm-stk-sndobj.md.
- [ ] Run em-sound-worklet in a real AudioWorklet in Chrome (web/).

Ordered by leverage: cheapest/most-unlocking first. Each item lists the LabSound
type to wrap and the specific WebAudio-spec quirks/deviations to handle given
how `quickjs-labsound.cpp` is currently built.

## Boilerplate checklist (applies to every node added below)

Adding a node currently means touching **five** spots - easy to half-do:

1. `static JSClassID js_xxxnode_class_id;` near the top.
2. `static JSValue xxxnode_proto, xxxnode_ctor;` near the top.
3. Constructor function following the existing pattern: read `argv[0]` as
   `AudioContext` via `JS_GetOpaque2(ctx, argv[0], js_audiocontext_class_id)`,
   build the `lab::` node, call `make_audio_node_js(...)`, then
   `anchor_node_in_context(ctx, argv[0], obj)` - skipping the anchor call is
   a use-after-free waiting to happen since lab's graph keeps raw back-pointers.
4. `JSClassDef` + finalizer (`js_audionode_finalize_with`) + funcs table.
   `connect`/`disconnect` are now inherited via the prototype chain (see
   below) - don't re-list them in the new node's funcs table, just add
   whatever properties/methods are unique to it plus `[Symbol.toStringTag]`.
   If the node is an `AudioScheduledSourceNode` (has `start`/`stop`), chain
   its proto to `audioscheduledsourcenode_proto` instead of `audionode_proto`
   and likewise skip `start`/`stop` unless its signature needs to differ from
   the plain `(when)` form (`AudioBufferSourceNode` overrides `start` for its
   offset/loop args but still inherits `stop`).
5. Wire into `js_labsound_init` (class + proto + `JS_SetPrototype(ctx,
   xxx_proto, audionode_proto)` or `audioscheduledsourcenode_proto` + ctor +
   `JS_SetModuleExport`) **and** `js_init_module_labsound`
   (`JS_AddModuleExport`) - both are required, both are easy to forget one of.

Note: step 4 "add to `any_audio_node()`" is now automatic - the `class_group`
probe (`audio_nodes` at line ~86) handles registration of every node class id
once its prototype is wired.

---

## 1. ✅ DONE - Node → AudioParam connections (`connect()` fix, not a new class)

**Leverage: highest - unlocks LFO/modulation patterns for every node already
bound, no new class needed.**

`js_audionode_connect`/`js_audionode_disconnect` and
`js_audiocontext_connect` now fall back to `any_audio_param(argv[0])`
(`JS_GetOpaque` on `js_audioparam_class_id`) when the destination isn't a
node, and route to `lab::AudioContext::connectParam`/`disconnectParam`.
`node.connect(param, output)` returns `undefined` per spec (no chaining off
an `AudioParam`), while node-to-node `connect` still returns the destination.
Verified with `constantSource.connect(gain.gain)`.

---

## 2. ✅ DONE - `ConvolverNode`

Constructor takes `(ctx, {buffer, normalize})`; `buffer`/`normalize` are plain
get/set properties (no `AudioParam`s, matches spec). Chained to
`audionode_proto` (not `audioscheduledsourcenode_proto`) since ConvolverNode
has no `start`/`stop` in the spec, even though `lab::ConvolverNode` happens to
derive from `AudioScheduledSourceNode` internally. Added to `any_audio_node()`.

---

## 3. ✅ DONE - `AnalyserNode`

`getFloatFrequencyData`/`getByteFrequencyData`/`getFloatTimeDomainData`/
`getByteTimeDomainData` write into a caller-supplied `Float32Array`/
`Uint8Array`, sized to `min(callerLength, frequencyBinCount-or-fftSize)` per
spec (LabSound's vectors don't auto-resize - they silently no-op on a
zero-length vector, so the binding pre-sizes a scratch `std::vector` itself).
The node self-registers via `ac->addAutomaticPullNode()` in its constructor
(required per `AnalyserNode.h`'s own doc comment when not connected to
`destination`) and unregisters in its finalizer - skipping the unregister
would leak a live LabSound node forever.

**Not done:** `fftSize` setter doesn't validate power-of-two-in-[32,32768]
per spec (passes straight to `lab::AnalyserNode::setFftSize`) - low-risk gap,
but a caller passing a bad value gets whatever LabSound does internally
rather than a spec-shaped `RangeError`.

---

## 4. ✅ DONE - `DynamicsCompressorNode`

`threshold`/`knee`/`ratio`/`attack`/`release` are real `AudioParam`s (bound
via `make_audio_param_js`, so full automation works); `reduction` is a
read-only float getter, not an `AudioParam`.

---

## 5. ✅ DONE - `ConstantSourceNode`

`offset` is a real `AudioParam`; `start`/`stop` are fully inherited from
`audioscheduledsourcenode_proto` (no node-specific override needed - its
constructor just chains to that proto like `OscillatorNode`/`NoiseNode`).
Verified as an `AudioParam` modulation driver: `constantSource.connect(gain.gain)`.

---

## 6. `PannerNode` (3D spatialization)

**Leverage: medium** - `AudioListener` is already bound (`js_audiolistener_*`)
but nothing produces spatialized output, so the listener binding is currently
inert.

Quirks to address:
- Spec has two spatialization models with very different property sets:
  `panningModel` (`"equalpower"`/`"HRTF"`), `distanceModel`
  (`"linear"`/`"inverse"`/`"exponential"`), plus `positionX/Y/Z` and
  `orientationX/Y/Z` as `AudioParam`s (newer spec) vs. the older
  `setPosition()`/`setOrientation()` methods LabSound's `PannerNode.h` likely
  still exposes. Check which shape `lab::PannerNode` uses and decide whether
  to bind the modern per-axis `AudioParam` properties, the legacy setter
  methods, or both (both is what real browsers do today).
- `coneInnerAngle`/`coneOuterAngle`/`coneOuterGain`,
  `maxDistance`/`refDistance`/`rolloffFactor` are plain numeric properties,
  not `AudioParam`s.

---

## 7. `ChannelSplitterNode` / `ChannelMergerNode`

**Leverage: medium** - needed for any multichannel routing (e.g. mixing mono
synth voices into specific stereo/surround channels); currently no way to
address individual channels at all.

Quirks to address:
- These nodes are defined almost entirely by output/input *count*, fixed at
  construction (`new ChannelSplitterNode(ctx, {numberOfOutputs: N})`) - no
  runtime-mutable properties, so binding is mostly just getting the
  constructor's `numberOfOutputs`/`numberOfInputs` option threaded to
  LabSound's node and otherwise reusing the connect/disconnect boilerplate
  with explicit channel indices (which `js_audionode_connect` already
  supports via `srcIdx`/`dstIdx` params - good, no fix needed there).

---

## 8. ✅ DONE - Real `AudioBuffer` construction

`new AudioBuffer({numberOfChannels, length, sampleRate})` builds a
`lab::AudioBus` directly. `getChannelData(channel)` returns a **copy**
(`Float32Array`, built via a small `make_float32_array` helper since this
quickjs.h has no `JS_NewFloat32Array`-style constructor helper - it wraps a
copied `ArrayBuffer` with the global `Float32Array` ctor), not a live view -
a deliberate spec deviation: the underlying `AudioBus` can be read by the
audio render thread mid-playback (e.g. an actively-playing
`AudioBufferSourceNode`), so a zero-copy alias would be a real data race.
`copyToChannel`/`copyFromChannel` implemented as plain offset-bounded memcpys.

Also added `AudioBuffer.prototype.writeToWav(path, mixToMono)` (not originally
scoped here, but natural to land alongside): reuses the exact recipe from
`RecorderNode::writeRecordingToWav` (build an `nqr::AudioData`, call
`nqr::encode_wav_to_disk`), generalized to write any `AudioBus` - works on a
buffer from `decodeAudioData`, `createBufferFromFile`, `new AudioBuffer(...)`,
or `OfflineAudioContext.startRendering()` (item 12) alike. Needed adding
`third_party/LabSound/third_party/libnyquist/include` to `qjs-labsound`'s
`INCLUDE_DIRECTORIES` in `CMakeLists.txt` - libnyquist headers weren't on the
module's include path before (only linked, not include-visible).

---

## 9. `PeriodicWave` + `OscillatorNode.setPeriodicWave()`

**Leverage: low-medium** - blocks custom (non-builtin) oscillator waveforms.
`OscillatorNode` binding currently only supports the fixed `type` enum
(sine/square/sawtooth/triangle/fast-sine/falling-sawtooth - note the last two
are LabSound extensions, not in the WebAudio spec, so `type` already deviates
from spec by accepting extra values; document this rather than "fixing" it).

Quirks to address:
- `new PeriodicWave(ctx, {real, imag, disableNormalization})` takes Fourier
  coefficient arrays - reuse `read_float_array` for `real`/`imag`.
- `setPeriodicWave()` on `OscillatorNode` needs adding to
  `js_oscillatornode_funcs`, and `type` should report `"custom"` afterward
  per spec (currently `js_oscillator_get`'s `OSC_PROP_TYPE` just stringifies
  whatever `lab::OscillatorType` is set - confirm LabSound has a `CUSTOM`
  enum value or this needs a side-channel flag on `JsAudioNode`).

---

## 10. `RecorderNode`

**Leverage: low-medium, project-specific** - useful for capturing the
already-bound synths/effects (`synth.js`, `drumsampler.js`) to a file/buffer
for offline use, but not part of the WebAudio spec at all (LabSound
extension) - no spec deviation to reconcile, just a straightforward wrap of
`lab::RecorderNode`'s start/stop/write-to-wav API.

---

## 11. Live input (`AudioHardwareInputNode.h`) / mic capture

**Leverage: low** - no equivalent to `navigator.mediaDevices.getUserMedia()`
+ `MediaStreamAudioSourceNode` exists, and there's no `MediaStream` concept in
this codebase at all. `AudioDevice`/`AudioDevice_RtAudio` binding already
handles *output* device selection (`js_audiodevice_*`); input needs the
mirror image plumbed through `get_default_device_config()`'s already-computed
`inputConfig` (line 253), which is computed but currently unused for
anything JS-visible.

Quirks to address:
- No spec-compliant way to fake `MediaStream` - likely need a
  qjs-sound-specific `AudioContext.createHardwareInputNode()` or similar
  rather than `getUserMedia`, and document that this is a deliberate
  non-spec escape hatch.

---

## 12. ✅ DONE - `OfflineAudioContext` completion

Kept the boolean-flag shape (`new AudioContext(true, autoDispatchEvents,
{numberOfChannels, length, sampleRate})`) rather than splitting out a real
`OfflineAudioContext` class - still a documented deviation from the spec's
distinct-constructor shape, but avoids doubling the class/proto/export
boilerplate for what's otherwise identical machinery.

When `isOffline`, the constructor now builds the destination with
`lab::AudioDevice_Null` (previously: no destination at all was created for
offline contexts - `ctx.destination` was `null` and nothing could ever be
connected to it). `length` is stashed as a hidden `__offlineLength` JS
property on the context object (mirrors the existing `__nodes` bookkeeping
pattern in `anchor_node_in_context` - there's no room for it in the
`AudioContextPtr*` opaque pointer without changing every call site that casts
it).

`AudioContext.prototype.startRendering()` pulls the graph synchronously via
`lab::AudioDestinationNode::offlineRender(&scratchBus, quantum)` in
`AudioNode::ProcessingSizeInFrames` (128-frame) chunks - no thread, no
realtime pacing, since `offlineRender` already renders faster than realtime
on the calling thread - accumulating into a pre-sized result `AudioBus`,
trimming the final partial quantum. Returns a resolved Promise (same trick as
`decodeAudioData`) wrapping the result as a real `AudioBuffer`, which composes
directly with item 8's `writeToWav()`:
```js
const buf = await offlineCtx.startRendering();
buf.writeToWav('out.wav');
```
Verified end-to-end: rendered buffer length/duration match the requested
`length`, contains actual non-silent audio, and the written WAV round-trips
through `ffprobe` as `pcm_f32le`/44100Hz/2ch/1.000000s.

---

## Complete WebAudio API class inventory

Every interface in the spec, its LabSound backing (if any), and current
binding status. "Needs custom C++" means LabSound has no equivalent type at
all - the feature would have to be implemented from scratch in
`quickjs-labsound.cpp`, not just wrapped.

| WebAudio interface | LabSound equivalent | Status | Notes |
|---|---|---|---|
| `BaseAudioContext` | `lab::AudioContext` | Bound | LabSound doesn't split base/online/offline into separate types the way the spec does; single class + `isOffline` bool. |
| `AudioContext` | `lab::AudioContext` | Bound | |
| `OfflineAudioContext` | `lab::AudioContext(isOffline=true)` | Bound | Own class: `AudioDevice_Null` destination, `startRendering()`, `suspend(t)`/`resume()`. See item 12. |
| `AudioNode` | `lab::AudioNode` | Bound | Abstract base - `connect`/`disconnect` live once on a shared `audionode_proto` and are inherited by every node's prototype via `JS_SetPrototype`, rather than duplicated per funcs table. |
| `AudioParam` | `lab::AudioParam` | Bound | Full automation methods present (`setValueAtTime`, ramps, `setTargetAtTime`, `cancelScheduledValues`). |
| `AudioParamMap` | - | N/A | Only used by `AudioWorkletNode.parameters`; moot until AudioWorklet exists. |
| `AudioScheduledSourceNode` | `lab::AudioScheduledSourceNode` | Bound | Abstract base for Oscillator/AudioBufferSource/Noise/ConstantSource - generic `start(when)`/`stop(when)` live once on `audioscheduledsourcenode_proto` (chained under `audionode_proto`) via `dynamic_pointer_cast<lab::AudioScheduledSourceNode>`. `AudioBufferSourceNode` overrides `start` on its own proto for its extra offset/loop args but still inherits the shared `stop`. |
| `AnalyserNode` | `lab::AnalyserNode` | Bound | Item 3. `fftSize` setter doesn't validate power-of-two range per spec. |
| `AudioBuffer` | `lab::AudioBus` | Bound | Item 8. `new AudioBuffer(...)` plus `getChannelData`/`copyToChannel`/`copyFromChannel`/`writeToWav`. `getChannelData` returns a live view over the channel (as the spec). |
| `AudioBufferSourceNode` | `lab::SampledAudioNode` | Bound | |
| `AudioDestinationNode` | `lab::AudioDestinationNode` | Bound | |
| `AudioListener` | `lab::AudioListener` | Bound | Currently inert - nothing produces spatialized output until `PannerNode` is bound (item 6). |
| `BiquadFilterNode` | `lab::BiquadFilterNode` | Bound | Most complete node binding in the file - good template for others. |
| `ChannelMergerNode` | `lab::ChannelMergerNode` | **Not bound** | Item 7. |
| `ChannelSplitterNode` | `lab::ChannelSplitterNode` | **Not bound** | Item 7. |
| `ConstantSourceNode` | `lab::ConstantSourceNode` | Bound | Item 5. |
| `ConvolverNode` | `lab::ConvolverNode` | Bound | Item 2. |
| `DelayNode` | `lab::DelayNode` | Bound | `delayTime` uses the `AudioSetting` shim (immediate-only), not a real `AudioParam` - see the comment at line ~77; automation calls on it silently collapse to `setFloat`, a real spec deviation worth flagging to callers. |
| `DynamicsCompressorNode` | `lab::DynamicsCompressorNode` | Bound | Item 4. |
| `GainNode` | `lab::GainNode` | Bound | |
| `IIRFilterNode` | custom | Bound | `new IIRFilterNode(ctx, {feedforward, feedback})`, `createIIRFilter`, `getFrequencyResponse`; see `doc/native/labsound.md`. |
| `MediaElementAudioSourceNode` | - | **N/A / needs custom C++** | No `HTMLMediaElement` concept exists in a QuickJS environment; would need an entirely invented "media element" shim first. Low value outside a DOM. |
| `MediaStreamAudioDestinationNode` | - | **Needs custom C++** | No `MediaStream` type anywhere in LabSound; would need a from-scratch shim. |
| `MediaStreamAudioSourceNode` | `lab::AudioHardwareInputNode` (partial) | **Needs custom C++** | LabSound has live hardware-input capture (item 11) but no `MediaStream`/`MediaStreamTrack` wrapper around it - binding hardware input directly (non-spec API) is far cheaper than building real `MediaStream` semantics. |
| `MediaStreamTrackAudioSourceNode` | - | **Needs custom C++** | Same gap as above. |
| `OscillatorNode` | `lab::OscillatorNode` | Bound | `type` accepts LabSound-extension values (`"fast-sine"`, `"falling-sawtooth"`) beyond the spec's four - a deviation to document, not necessarily fix. No `setPeriodicWave()`. |
| `PannerNode` | `lab::PannerNode` | **Not bound** | Item 6. |
| `PeriodicWave` | `lab::PeriodicWave` | **Not bound** | Item 9. |
| `ScriptProcessorNode` | - | **Deprecated in spec - skip** | LabSound's `FunctionNode` (extended) is the closest spirit-match (native callback per block) but bridging that callback into JS per audio quantum has real perf/threading cost for a deprecated API; not worth it. |
| `StereoPannerNode` | `lab::StereoPannerNode` | Bound | |
| `WaveShaperNode` | `lab::WaveShaperNode` | Bound | |
| `AudioWorklet` | - | **Needs custom C++ (large)** | No equivalent concept in LabSound at all. Plan: "AudioWorklet on WAMR" at the end of this file. |
| `AudioWorkletNode` | - | **Needs custom C++ (large)** | Same. |
| `AudioWorkletProcessor` | - | **Needs custom C++ (large)** | Same - would require running QuickJS callbacks on the audio render thread per quantum, with all the GC/threading hazards that implies. This is the single biggest lift on this list; everything else is wrapping existing LabSound DSP, this is inventing a JS-on-audio-thread execution model from nothing. |
| `AudioWorkletGlobalScope` | - | **Needs custom C++ (large)** | Part of the same effort as above. |
| `OfflineAudioCompletionEvent` | - | Covered by item 12 | Spec models this as an event; a resolved Promise (as already used for `decodeAudioData`) covers the same use case without inventing an Event system. |

---

## LabSound classes with no WebAudio equivalent (bindable anyway)

These are LabSound's own additions - no spec interface to match, so no
"deviation" to reconcile, just a straightforward wrap if/when useful. Ordered
by rough relevance to what this project already does (`synth.js`,
`drumsampler.js`, `effects.js` are all live-performance synth/effects code).

| LabSound class | What it does | Why it'd be worth binding here |
|---|---|---|
| `ADSRNode` (extended) | Native envelope generator | `synth.js`'s `ADSR` class (line 23) currently hand-schedules envelopes via chained `AudioParam` automation calls in JS - a native `ADSRNode` could replace that with less per-note JS overhead and one call instead of 3-4 scheduling calls per envelope stage. Highest-value item in this list given current code. |
| `SupersawNode` (extended) | Detuned multi-oscillator unison voice | Direct fit for pad/lead synth voices; `synth.js`'s `vco` is currently a single `OscillatorNode` - this would be a drop-in richer voice option. |
| `BPMDelay` (extended, `BPMDelayNode.h`) | `DelayNode` subclass with tempo-synced delay time | Cheap to bind (it *is* a `DelayNode` - same shape as item 2's `ConvolverNode` work) and useful for any rhythmic delay effect alongside `effects.js`. |
| `PingPongDelayNode` (extended) | Composite stereo ping-pong delay | Built as a `Subgraph` (multiple internal nodes wired together), not a plain `AudioNode` - binding pattern differs from everything else in the file; would need its own wrapper shape rather than reusing `make_audio_node_js`. |
| `PolyBLEPNode` (extended) | Band-limited (anti-aliased) oscillator | Higher audio quality alternative to `OscillatorNode` for square/saw waves at high frequencies; same constructor shape as `OscillatorNode`, cheap port. |
| `PWMNode` (extended) | Pulse-width-modulation oscillator | Common analog-synth voice type not otherwise available. |
| `SfxrNode` (extended) | Procedural 8-bit/retro SFX generator (sfxr/bfxr-style) | Good fit for `drumsampler.js`-style one-shot hits without needing sample files. |
| `GranulationNode` (extended) | Granular-synthesis buffer playback | Different playback model than `AudioBufferSourceNode`; useful for texture/pad effects, no spec equivalent exists. |
| `ClipNode` (extended) | Hard clipper/distortion | Simpler/cheaper alternative to `WaveShaperNode` curves for basic distortion. |
| `DiodeNode` (extended) | Diode-clipper distortion (subclasses `WaveShaperNode`) | Analog-modeling distortion; since it's a `WaveShaperNode` subclass, binding is nearly free once `WaveShaperNode`'s pattern is reused. |
| `PeakCompNode` (extended) | Simple peak compressor/limiter | Lighter-weight alternative to full `DynamicsCompressorNode` (item 4) for basic limiting. |
| `PowerMonitorNode` (extended) | RMS/power-level metering | Cheaper alternative to `AnalyserNode` (item 3) when only a level meter is needed, not full FFT data. |
| `SpectralMonitorNode` (extended) | FFT-based spectral analysis | Overlaps with `AnalyserNode`'s frequency-domain data; only worth binding if its API offers something `AnalyserNode` doesn't. |
| `RecorderNode` (extended) | Capture graph output to WAV | Already noted as item 10 - listed here too since it's the clearest "no spec equivalent" case. |
| `FunctionNode` (extended) | Native per-block callback node | Could expose a small set of *built-in* canned processing functions from C++, but can't safely bridge to arbitrary JS callbacks per audio quantum (same perf/threading issue as `ScriptProcessorNode`/`AudioWorklet` above) - bind only the native-callback use case, not a JS-scriptable one. |
| `PdNode` (extended) | Embeds a Pure Data (libpd) patch | Requires linking libpd as an additional dependency - only worth it if Pure Data patches are actually part of the workflow; skip otherwise. |

**Not listed above (internal infrastructure, not meant to be user-facing node
classes):** `AudioBasicInspectorNode`/`AudioBasicProcessorNode` (base classes
other nodes derive from), `AudioProcessor`, `AudioNodeDescriptor`,
`AudioParamDescriptor`, `AudioSettingDescriptor`, `RealtimeAnalyser` (wrapped
*by* `AnalyserNode`, not exposed directly), `SpatializationNode` (internal to
`PannerNode`), `AudioSourceProvider`, `AudioSummingJunction`,
`AudioNodeInput`/`AudioNodeOutput`, `ConcurrentQueue`, `VectorMath`,
`WindowFunctions`, `Mixing`, `Util`, `Logging`, `Profiler`, `Registry`,
`AudioFileReader` (already used internally by `decodeAudioData`/
`createBufferFromFile`).

---

## sndobj module bindings

`quickjs-sndobj.cpp` exports 43 classes of the 114 headers under `third_party/sndobj/include/SndObj/`
(`doc/native/sndobj.md`): a `Table` family, a generator family and an effect family, each one
magic-dispatched constructor per class. Four classes are bound through subclasses that fix the
library (`sndobj-fixes.hpp`, `BUGS`: `sndobj-*`).

### ✅ Bound

- Tables: `HarmTable`, `HammingTable`, `EnvTable`, `TrisegTable`, `PlnTable`, `UsrHarmTable`, `NoteTable`.
- Generators: `Oscili`, `PhOscili`, `Buzz`, `Randi`, `SyncGrain`, `Pluck`, `SndObj` (pushIn source).
- Effects: `ADSR`, `IADSR`, `Reson`, `Lp`, `ButtLP`, `ButtHP`, `ButtBP`, `ButtBR`, `Comb`, `Allpass`,
  `VDelay`, `Tap`, `Tapi`, `SndLoop`, `Gain`, `Mixer`, `Ring`, `Balance`, `Hilb`, `Convol`.
- Phase vocoder: `PVA`, `PVS`, `PVMorph`, `PVMix`, `PVBlur`, `PVTransp`, `PVFilter`, `PVMask`, `SpecVoc`.
- Internal bases (not exported): `DelayLine`, `Filter`, `Oscil`, `Rand`, `Randh`, `StringFlt`, `TpTz`, `Table`,
  `FFT`, `IFFT`, `SpecMult`, `SpecInterp`, `SpecPolar`.

### Not yet bound

| Group | Classes | Notes |
|---|---|---|
| Oscillator ancestors | `Osc`, `Osci`, `Oscilt`, `FastOsc` | Truncating/alternate lookup variants of `Oscili`; low priority. |
| Wavetables | `ImpulseTable`, `LoPassTable`, `PVEnvTable`, `PVTable`, `SndTable`, `SpecEnvTable`, `UsrDefTable` | `UsrDefTable` (a table from JS samples) is the useful one: it would let a `Convol` take a recorded impulse response. `SndTable` needs file loading (`sndfile` covers that in JS). |
| Filters | `Ap`, `Fir`, `HiPass`, `LowPass`, `TpTz` | Same shape as `Reson`/`ButtLP`. `TpTz` and `Fir` take coefficients, so they need `UsrDefTable`-style array arguments. |
| Physical modeling | `StringFlt` | A string resonator driven by an input; `Pluck` extends it. Same constructor shape as `Comb`. |
| Utility | `Lookup`, `Lookupi`, `Phase`, `Interp`, `Unit` | Small standalone `SndObj`s. |
| Stereo pan | `Pan` | Its constructor manufactures two live `SndObj` taps (`left`/`right`); the `Hilb` `real`/`imag` taps now show the pattern (non-owning `SndObjPtr` plus an `__owner` reference), so it is possible. |
| Spectral | `AdSyn`, `FFT_alt`, `IFAdd`, `IFFT_alt`, `IFGram`, `PVRead`, `ReSyn`, `SinAnal`, `SinSyn`, `SpecCart`, `SpecCombine`, `SpecIn`, `SpecSplit`, `SpecThresh` | The rfftw build works (`PVA` etc. are bound), so nothing blocks these now. `SinAnal`/`SinSyn`/`ReSyn`/`AdSyn` (additive resynthesis) and `SpecThresh` (and `SpecMult`/`SpecInterp`, compiled as bases already) are the musically useful ones. |
| Analysis | `Pitch`, `Ptrack` | Left to the `aubio` module. |
| MIDI | `Bend`, `MidiIn`, `MidiMap` | Left to the `portmidi` module. |
| File/realtime/MIDI I/O | `SndASIO`, `SndAiff`, `SndBuffer`, `SndCoreAudio`, `SndFIO`, `SndIO`, `SndIn`, `SndJackIO`, `SndMidi`, `SndMidiIn`, `SndPVOCEX`, `SndRTIO`, `SndRTThread`, `SndRead`, `SndSinIO`, `SndThread`, `SndWave`, `SndWaveX` | Out of scope by design: `sndfile`, `portaudio` and `portmidi` cover them. |

### Open items

- Patching the library instead of subclassing: `sndobj-fixes.hpp` carries four workarounds; if the
  sndobj sources were built from a patched copy in the build tree (like aubio's), they could be
  one-line patches and the subclasses could go.
- `Lp` does not follow `freq`/`bw` in Hz (`BUGS: sndobj-lp-response-ignores-frequency`).
- The `PV*` classes write one element past their output block (`BUGS: sndobj-pv-output-written-past-block`).

## STK mixed-precision build (probable, not started)

**Goal:** `StkFrames` and every `tick()` interface become Float32, so
`frames.buffer` is a `Float32Array` that goes straight to `PaStream`,
`SampleRateConverter`, `SoundTouch`, `RubberBand` (per channel) and `Aubio*`
with no copy (`doc/api-interoperability.md` section 4.4). Internal state that
needs the precision stays Float64. Done so far: `StkFrames.toFloat32` /
`fromFloat32` / `sampleType` as the no-patch bridge.

**Do this only if** the per-block `toFloat32` copy shows up in a profile, or
the Float64 view in `tests/*` keeps causing mistakes. Measure first: render a
high-Q low-frequency `BiQuad`/`TwoPole` and a long `Asymp` decay with
`StkFloat` as double and as float, and compare.

**Design**
- Add a second typedef in `third_party/stk/include/Stk.h`:
  `StkFloat` (I/O, float) and `StkAccum` (double). Deliver as a guarded patch
  in `cmake/patches/` (option `QJS_STK_FLOAT32`), applied at configure time
  like `aubio-static-lib.patch`, so `third_party/stk` stays a plain checkout.
- Required Float64 (`StkAccum`): filter coefficients and history. `Filter.h`
  holds `b_`, `a_` and `inputs_`/`outputs_`, and the last two are `StkFrames`,
  which would silently become float. Same members in `BiQuad`, `OnePole`,
  `OneZero`, `TwoPole`, `TwoZero`, `PoleZero`, `Fir`, `Iir`, `FormSwep` and the
  `Delay*`/`TapDelay` classes (14 headers). Also the allpass/interpolation
  state of `DelayA`/`DelayL` and the feedback state of the reverbs
  (`JCRev`, `NRev`, `PRCRev`, `FreeVerb`); listen for float error in long tails.
- Optional: phase accumulators (`SineWave`, `Blit*`, `Modulate`), only if a
  very slow LFO drifts. Envelope `value_` does not need it; at most keep
  `rate_` and the `Asymp` factor in double.
- Vector-taking constructors (`Fir(std::vector<StkFloat>&)`, `Iir(...)`)
  change signature; `quickjs-stk.cpp` does not call them.
- `analog-drums.hpp` follows `StkFloat`; move its filter/phase state to
  `StkAccum` by hand.
- Binding: `StkFrames.sampleType` already reports `'f32'`; `.buffer` already
  sizes from `sizeof(stk::StkFloat)`. Update the callers that hard-code
  `new Float64Array(frames.buffer)` (`tests/twintdrum-test.js`,
  `tests/tr909*-test.js`, `doc/native/stk-io.md`) to check `sampleType`.

**Risk:** a member left as `StkFloat` that should be `StkAccum` shows up only
as an audible difference in long IIR tails; the comparison render above is the
regression test.


---

## FFT bindings

Seven FFT APIs live in `third_party/` (list: `find-sources.sh third_party/
-iname "*fft*.h"`, minus `ext*`, `internal*`, nested vendored copies). Only
`LabSound`'s `AnalyserNode` is reachable from JS today (windowed Blackman,
smoothed, power-of-2 only), which is not enough for `tests/fft-test.js`,
whose moodbar pipeline is a hand-written O(N²) DFT.

**Shared JS shape** (one class per backend, same surface, so scripts can
swap backends):

```js
const fft = new FFT(254);          // size; throws RangeError if unsupported
fft.size;                          // 254
fft.forward(input, re, im);        // real input -> bins 0..size/2
fft.power(input, out);             // |X[k]|^2, out.length = size/2 + 1
fft.inverse(re, im, output);       // where the backend has it
```

Buffers are `Float32Array`/`Float64Array` (backend picks its native type,
converts when it differs), no per-call allocation. Scaling is the library's
own; `fft.scale` reports it (`1` for unnormalised, `1/size` for inverse).

### Ranking, easiest first

| # | API | Header | Sizes | Types | Effort | Why |
|---|---|---|---|---|---|---|
| 1 | signalsmith-dsp | `dsp/fft.h`, `dsp/include/signalsmith-dsp/fft.h` | any (generic step for primes) | float, double | tiny | header-only template, no link, no globals; `FFT<V>`, `ModifiedRealFFT<V>` in `fft.h`, `WindowedFFT` in `spectral.h` |
| 2 | aubio `fft` | `aubio/src/spectral/fft.h` | pow2 (ooura); any only with FFTW3 | float (smpl_t) | small | C API, `quickjs-aubio.c` already has the `fvec`/`cvec` plumbing (see "Not yet bound" in `doc/native/aubio.md`); `new_aubio_fft`, `aubio_fft_do`/`rdo`, `get_norm`/`get_phas` |
| 3 | LabSound ooura | `LabSound/third_party/ooura/fftsg.h` | pow2 | float, double | small | free templates `rdft`, `cdft`, `ddct`, `dfct` with `ip`/`w` work arrays; wrap `ip`/`w` in the object; no real-FFT unpacking helpers, so `forward()` has to unpack the packed rdft layout |
| 4 | rubberband `FFT` | `rubberband/src/common/FFT.h` | pow2, throws `InvalidSize` | float, double | medium | clean class (`forward`, `forwardMagnitude`, `forwardPolar`, `inverse*`) but it is a `src/common` internal: needs its include dir and `FFT.cpp` plus the chosen backend (`HAVE_FFTW3`/`HAVE_KISSFFT`/builtin) linked into `quickjs-rubberband`; `forwardMagnitude` is exactly the moodbar power step |
| 5 | marsyas `fft` | `marsyas/src/marsyas/fft.h` | pow2 | `mrs_real` | medium | class `fft::rfft(x, N, forward)` / `cfft` on a plain array is easy; the cost is building marsyas for `mrs_real` and the `AutoCorrelationFFT`, `PeakSynthFFT`, `SimulMaskingFft` MarSystems, which need the whole `MarSystem` graph: bind only the raw `fft` class |
| 6 | opus `kiss_fft` | `libnyquist/third_party/opus/celt/kiss_fft.h` | factors 2,3,4,5 only | float | medium | `opus_fft_alloc`/`opus_fft` in an Opus-internal copy, symbols shared with a vendored Opus, complex only, no real-FFT wrapper; bind only if a project needs it (no moodbar: 127 is prime) |
| 7 | sndobj FFT family | `sndobj/include/SndObj/FFT.h` etc. | by `rfftw` | float | large, blocked | `FFT`, `IFFT`, `FFT_alt`, `IFFT_alt` are `SndObj` graph nodes, blocked on the missing `rfftw/rfftw.h` (see the sndobj section). Unblock by a shim mapping the `rfftw` calls to system FFTW3, or port to backend #1, then do `FFT`/`IFFT` first and the `PV*`/`Spec*` family after |

Skipped on purpose: `aubio/src/pitch/pitchyinfft.h` (internal of
`AubioPitch('yinfft')`), the `rfftw` and `fftw-int` headers under
`sndobj/include` (headers of the missing library, not an API).

Outside the list, but the exact reference: system FFTW3 (`pkg-config fftw3`
is installed). It is what `gstfastspectrum` itself uses
(`fftw_plan_dft_r2c_1d(254, ..., FFTW_ESTIMATE)`), handles any size, and
is the only way to compare bit-for-bit. Optional `USE_FFTW=ON` backend of
the same `FFT` class; not a `third_party/` item.

### Which one for moodbar

`gstfastspectrum` takes `bands=128`, hence `nfft = 2*128 - 2 = 254` real
samples, unwindowed, and sums `|X[k]|^2 / nfft^2` for bins 0..127. 254 is
2 * 127, and 127 is prime. That decides:

- Power-of-2 only: ooura (#3), rubberband (#4), marsyas (#5), aubio built
  with its own ooura fallback (#2). Padding to 256 changes bin centres and the Bark band
  assignment, so the colours drift from real `.mood` files. Not acceptable
  for a moodbar port.
- kiss (#6) rejects 127.
- **signalsmith (#1) is the pick**: size 254 works directly (two radix-2
  halves around one generic 127-point step, one pass instead of the 254x127
  direct sums), header-only, double precision like `fftw_plan_dft_r2c_1d`,
  float variant for the rest. Check its scaling (unnormalised forward, same
  as FFTW) against `fft-test.js`'s `/ (NFFT * NFFT)`.
- **aubio (#2) is the second pick**, and needs no new module. The system
  `libaubio` links `libfftw3f`, so its FFTW code path (no power-of-2 check)
  should accept 254; untested. It is float, so expect a few low-bit
  differences from the double-precision reference. The vendored
  `third_party/aubio` (`BUILD_AUBIO=ON`) falls back to ooura and rejects 254
  unless configured with FFTW3 (`HAVE_FFTW3F`).
- rubberband links FFTW too, but its `FFT` class is an internal and
  power-of-2 only, so that does not help.
- FFTW3 stays the oracle: render a track with both and diff the `.mood`
  bytes against `~/Sources/moodbar`'s output.

### Tasks (in this order)

1. [ ] `quickjs-fft.cpp` new module `fft` with backend #1 (`FFT` class,
       `size`, `forward`, `power`, `inverse`, `Float32Array`/`Float64Array`
       in, no allocation per call); `doc/native/fft.md`; `tests/fft-bind-test.js`
       (impulse -> flat spectrum, sine -> single bin, forward/inverse
       round trip, sizes 8, 254, 255, 1024).
2. [ ] Switch `tests/fft-test.js` `makeSpectrum()` to `new FFT(NFFT).power()`;
       keep the DFT as a `--dft` check that both give the same colours.
3. [ ] Compare against FFTW3 on `Stereo MCs - Black Gold.mood` (repo root,
       untracked) and the reference `moodbar` output; record the max byte
       difference in the test header.
4. [ ] `USE_FFTW` backend (system FFTW3) behind the same class.
5. [ ] aubio `fft` (second moodbar backend): `AubioFFT` (`do`, `rdo`,
       `norm`, `phas`) in `quickjs-aubio.c`; `RangeError` for a size the
       backend rejects. Build side is done: `cmake/deps/SoundLibs.cmake` accepts
       a system aubio only if `new_aubio_fft(254)` succeeds, else
       `BuildAubio.cmake` builds `third_party/aubio` with float FFTW3
       (`cmake/{Find,Build}FFTW3.cmake`: system `fftw3f`, or download
       FFTW 3.3.10 into `third_party/fftw3`, static -fPIC).
6. [ ] ooura backend (pow2, small, no dependency beyond LabSound's copy).
7. [ ] rubberband `FFT` backend: `forwardMagnitude`/`forwardPolar` exposed
       as `fft.magnitude()` / `fft.polar()`.
8. [ ] marsyas `fft` and opus `kiss_fft` backends (only if a user asks).
9. [ ] sndobj: unblock `rfftw` (shim over FFTW3 or backend #1), then
       `FFT`/`IFFT`, then the `PV*`/`Spec*` family (updates the
       "FFT/phase-vocoder family" row above).
10. [ ] Update `doc/api-interoperability.md` with a section comparing the
        FFT surfaces (sizes, types, scaling, layout of packed vs split).

### Plan: `AubioFFT` (aubio `spectral/fft.h`) in `quickjs-aubio.c`

Wraps `aubio_fft_t` (`new_aubio_fft`, `del_aubio_fft`, `aubio_fft_do`,
`_rdo`, `_do_complex`, `_rdo_complex`, `_get_norm`, `_get_phas`,
`_get_realimag`, `_get_spectrum`). Facts the API is built on (read from
`third_party/aubio/src/spectral/fft.c`, not yet run from JS):

- Real input of `size` samples; `float` (`smpl_t`), `Float32Array` only.
- Two spectrum forms. `cvec`: `norm[]` and `phas[]`, `size/2 + 1` bins each.
  Half-complex `fvec` of `size` floats: `[r0, r1, .. rN, iN-1, .. i1]`
  (FFTW `R2HC`, which is the path `-DHAVE_FFTW3F` without `HAVE_COMPLEX_H`
  picks).
- `new_aubio_fft` returns NULL (and prints to stderr) for `size < 2`, and
  for non-power-of-2 on the ooura fallback; the FFTW build takes any size.
- Forward is unnormalised; check what `rdo` does with scale, and document it.

**JS shape.** aubio's Python binding (`fft(win_s)`, call it with a `fvec` to
get a `cvec` with `.norm` / `.phas`, `rdo()` back) is the survey reference;
the spectrum is a plain `{ norm, phas }` object of two `Float32Array`
(duck-typed, no `cvec` class, per the skill's struct-by-value rule):

````js
import { AubioFFT } from 'aubio';

const fft = new AubioFFT(254);    // RangeError if the backend rejects it
fft.size;                         // 254
fft.bins;                         // 128 (size / 2 + 1)

const spec = fft.forward(input);  // { norm, phas }, fresh Float32Arrays
fft.forward(input, spec);         // reuses spec.norm / spec.phas, no allocation
const out = fft.inverse(spec);    // Float32Array(size); inverse(spec, out) reuses
const hc = fft.forwardComplex(input);   // half-complex Float32Array(size)
fft.inverseComplex(hc, out);

AubioFFT.norm(hc, spec);          // aubio_fft_get_norm / _phas / _spectrum
AubioFFT.phas(hc, spec);
AubioFFT.realimag(spec, hc);      // aubio_fft_get_realimag
````

No views onto the native scratch memory are returned: aubio overwrites its
`compspec` on every call, so results are copied out (or written into the
caller's arrays). `power` is not wrapped: the moodbar step is
`norm[k] * norm[k] / (size * size)` in JS.

**Steps**

1. [ ] `JSAubioFFT { aubio_fft_t* obj; uint_t size; }`, class id, finalizer
       (`del_aubio_fft`), constructor with the `new_target.prototype`
       pattern copied from `js_aubionotes_constructor`; `RangeError`
       `"aubio: fft size %u not supported by this build"` when NULL.
2. [ ] Getters `size`, `bins`; `Symbol.toStringTag` `"AubioFFT"`.
3. [ ] `js_aubio_get_fvec_ptr` already resolves a `Float32Array`; add
       `js_aubio_get_cvec(ctx, val, bins, &cvec_t)` reading `norm` and
       `phas` properties, each a `Float32Array` of exactly `bins`
       (`TypeError` for the wrong type, `RangeError` for the wrong length),
       and a `js_aubio_new_cvec` that builds a fresh pair for the no-`out`
       call.
4. [ ] Methods by magic (one function, `JS_CFUNC_MAGIC_DEF`): `forward`,
       `inverse`, `forwardComplex`, `inverseComplex`; static `norm`,
       `phas`, `realimag` (wrap the `get_*` helpers, which take no fft
       object, so they live on the constructor).
5. [ ] Every length check against `size` / `bins` before the call: aubio
       reads `size` floats from the input with no bounds check.
6. [ ] `tests/aubio-fft-test.js`: impulse gives `norm == 1` everywhere;
       sine on bin k gives one peak of `size / 2`; `inverse(forward(x))`
       equals `x` (note scale); `forwardComplex` equals a naive DFT to
       1e-3; sizes 8, 254, 255, 1024; size 1 and wrong-length arrays throw.
       The 254/255 cases are skipped when the constructor throws
       (ooura build), with a message saying so.
7. [ ] `doc/native/aubio.md`: new `AubioFFT` section with the block above,
       the size rule, the scaling and the cvec / half-complex layouts;
       drop `fft` from "Not yet bound"; build note that FFTW3 is always
       on (`cmake/deps/SoundLibs.cmake`).
8. [ ] Moodbar: in `tests/fft-test.js` use `AubioFFT(NFFT)` for
       `makeSpectrum()` when available; compare its colours with the DFT
       path (`--dft`) and record the largest byte difference (float vs the
       double-precision reference).
9. [ ] Fill in the common `FFT` surface of task 1 (`power(input, out)`,
       `scale`) as a thin JS wrapper over `AubioFFT` if the signalsmith
       module lands later.

**Not in scope here**: aubio's `pvoc` (windowed phase vocoder),
`filterbank`, `mfcc`, `dct` — they sit on top of the same `fft` and get
their own entries when needed.

---

## More libraries to bind (live-coding synth / sequencer stack) (postponed)

Goal: one JS process, LabSound as the mixing graph, the other libs as
sources, effects and analysers. See the live-coding plan: a look-ahead
sequencer on `ctx.currentTime` with a hot-swappable pattern registry,
run from `qjsm repl.js`.

### Already vendored, not yet bound

| Dir | What | Plan |
|---|---|---|
| `third_party/dsp/` | Signalsmith DSP v1.7.1: header-only C++ (`filters.h` biquads, `delay.h`, `envelopes.h`, `fft.h`, `spectral.h` STFT, `windows.h`, `mix.h`, `rates.h`, `curves.h`) | `quickjs-signalsmith.cpp`: `Biquad`, `Delay`, `FFT`/`RealFFT`, `STFT`, envelopes. Also fills FFT task 9. Per-sample classes need block-wise `process(in, out)` over `Float32Array`, not per-sample calls from JS |
| `third_party/marsyas/` | MARSYAS audio-analysis framework (GPL-2) | Heavy and unmaintained. Bind only the MIR pieces aubio lacks (beat/tempo, chroma, spectral flux) or skip; check that it still builds before spending time |

### Candidates (licences from memory, verify before vendoring)

Ranked by value for live coding vs. effort. Header-only / plain-C first.

| Lib | Licence | Why | Effort |
|---|---|---|---|
| DaisySP (electro-smith) | MIT | oscillators, ladder/SVF filters, reverb, delay, drums (kick/snare/hihat), ADSR, compressor; no allocation, block-friendly | low, as `Daisy*` classes |
| Soundpipe (PaulBatchelor) | MIT | ~100 plain-C modules (Csound-derived): reverbs, physical models, filters; C, so easiest binding shape | low, one class per ugen |
| Maximilian (micknoise) | MIT | live-coding oriented, already has a JS (emscripten) API to mirror; oscillators, sample players, envelopes, granular | low-medium |
| chowdsp_wdf | BSD-3 | wave-digital-filter analog circuit models (diode clippers, tone stacks) | low, header-only |
| Q (cycfi) | MIT | modern C++ DSP: pitch detection, envelope followers, biquads | medium (templates) |
| Airwindows via airwin2rack | MIT | ~400 effects behind one uniform process interface; "can be used as a static library" | medium, one `AirwinEffect(name)` class |
| Mutable Instruments (`eurorack/plaits`, `rings`, `clouds`, `stmlib`) | MIT (stmlib/modules, check each) | Plaits: 16+ synth engines in one class; Rings, Clouds as effects. Strong sound for little API | medium, fixed-point/block API |
| TinySoundFont + TinyMidiLoader | MIT | SF2 sampler in two headers; GM playback without FluidSynth | low |
| FluidSynth | LGPL-2.1 | full SF2 synth, good for `portmidi` input -> sound | medium |
| sfizz | BSD-2 | SFZ sampler library with a C API | medium |
| Geonkick | GPL-3 | drum synth engine, has a standalone lib split | medium; GPL |
| libpd | BSD-3 | run Pure Data patches as nodes | medium |
| Faust (generated C++) | output free to license | compile `.dsp` to a C++ class, wrap generically; `faust2*` has no QuickJS target so write a small architecture file | medium; pays off for many effects at once |
| CLAP / LV2 host (`clap` headers, `lilv`) | MIT / ISC | host existing plugins as nodes (Surge XT, Vital, LSP, Calf) | high, but unlocks all of those |
| libsoundio / RtAudio / RtMidi | MIT | only if PortAudio/PortMidi prove lacking | skip |
| KFR | GPL / commercial | very fast FFT/filters | skip, licence |
| DSPFilters (vinniefalco) | MIT | classic IIR designs (Butterworth, Chebyshev, Elliptic) | low |
| CHOC (Tracktion) | ISC | header-only helpers (MIDI file parse, audio file IO, FIFO, value types) | low, as a source of parts |
| concurrentqueue / readerwriterqueue / SPSCQueue | BSD / MIT | needed if MIDI callbacks must hop onto the JS thread | low, internal use |

### DPF and JUCE

Neither is a library to bind; both are frameworks to build plugins
*with* (they own the plugin entry points and the host-facing lifecycle).

- DPF (ISC) is the better fit if we ever want to ship a binding-based
  synth as an LV2/VST3/CLAP plugin: the plugin's `run()` would call into
  an embedded QuickJS. Worth a prototype only after the live-coding path
  works.
- JUCE is AGPL-3 / commercial, large, and brings its own message loop,
  which fights QuickJS's event loop. `juce_dsp` is not usable alone
  without most of the module system. Not recommended.
- To use the plugins built on them, host them (CLAP / LV2 row above).

### Suggested order

1. `signalsmith` (already vendored; completes FFT work).
2. `daisysp` (drums + filters + reverb, fits the sequencer).
3. `soundpipe` or `maximilian`: pick one for breadth.
4. `tinysoundfont` for GM playback from `portmidi`.
5. A CLAP host node, the single binding that opens up third-party synths.
6. Plaits engines, then Faust glue.

### Cross-cutting design

- Every DSP lib exposes block processing on `Float32Array`; a generic
  `ScriptProcessor`-style bridge (a LabSound node whose `process` calls a
  native object, never JS) lets any of them sit in the graph, so the
  audio thread never enters the JS engine.
- Parameters set from JS are written to atomics / smoothed on the
  audio side; no locks in `process`.

---

## Live-coding environment (postponed)

Synths and sequencers driven from a `qjsm repl.js` session. Not started;
the library work above is postponed too.

### Threading facts the design rests on

- LabSound runs an audio render thread (device callback pulls the graph)
  and a graph update thread (spawned by `AudioContext::lazyInitialize`).
- The JS thread shares state with them through `ContextRenderLock`,
  `ContextGraphLock` and mutexes in `AudioParamTimeline` /
  `AudioSummingJunction`. The binding already takes these in `sweepNodes`
  and `AudioNode.disconnect`.
- Audio keeps playing while the REPL waits for input or evaluates a line.

### Design

```js
seq.set('kick', [1,0,0,0,1,0,0,0]);   // redefine at any time
synth.lead = (t, note) => { /* nodes scheduled at time t */ };
seq.bpm = 120;
```

- Look-ahead scheduler: a `setInterval` tick of ~25 ms schedules events
  ~100 ms ahead against `ctx.currentTime` (`osc.start(t)`,
  `param.setValueAtTime(v, t)`); timing lives in the audio clock, so a
  slow REPL evaluation does not make it jitter.
- Hot-swap: patterns and instruments are plain objects in a global
  registry that every tick re-reads; redefining takes effect on the next
  step, no restart.
- Existing parts to reuse: `tests/synth.js` (ADSR), `drumsampler.js`,
  `effects.js`.

### Tasks (in this order)

1. [ ] Check that `repl.js` keeps the event loop running (timers fire
       while it waits for input); fix or wrap if not.
2. [ ] `tests/seq.js`: look-ahead scheduler + pattern registry, steps and
       bpm, `start()` / `stop()`; test with a click track.
3. [ ] Instrument interface `(t, note, vel) => void` and a registry;
       port `synth.js` and `drumsampler.js` onto it.
4. [ ] Stress test: redefine an instrument every few hundred ms for
       minutes; watch node count, GC and `sweepNodes` for leaks or
       use-after-free.
5. [ ] MIDI in: `portmidi` callback must reach the JS thread through a
       queue, never call JS from the portmidi thread.
6. [ ] `ADSRNode` (see the extended-node table) to cut per-note JS cost.
7. [ ] Later: DSP libraries from "More libraries to bind" as instruments
       and effects; CLAP host node for third-party synths.

### Risks

- Node churn from redefining synths on every edit (GC timing vs
  `sweepNodes`) is the fragile part; task 4 comes before anything else
  is built on it.
- A long synchronous JS call (big FFT) delays the scheduler tick; the
  100 ms look-ahead covers short stalls only.

---

## AudioWorklet on WAMR (postponed)

`AudioWorkletNode` whose processor is a WebAssembly module run by WAMR on
LabSound's render thread. No QuickJS on the audio thread, so no GC pauses;
the `process(inputs, outputs, parameters)` contract is kept, the body is
compiled code. Uses the C interface in `qjs-modules/include/wasm-backend.h`
(`WB_*`), not the JS `WebAssembly` object.

```js
const mod = await WebAssembly.compile(fs.readFileSync('gain.wasm'));
await ctx.audioWorklet.addModule(mod);            // or addModule('gain.wasm')
const node = new AudioWorkletNode(ctx, 'gain', {
  numberOfInputs: 1, numberOfOutputs: 1, outputChannelCount: [2],
  processorOptions: { /* copied into the module at init */ }
});
node.parameters.get('gain').value = 0.5;          // AudioParam, automatable
node.port.postMessage({ type: 'reset' });
node.onprocessorerror = e => console.log(e);
osc.connect(node).connect(ctx.destination);
```

### Findings in the current WAMR build (`qjs-modules/cmake/wamr/`)

- It is the **classic interpreter**: `FAST_INTERP=0`, `AOT=0`, `JIT=0`,
  so likely slower than the default wasm3. Fine for a gain stage, too
  slow for reverbs or polyphony. Audio needs `WAMR_BUILD_FAST_INTERP=1`
  at least, ideally AOT (`wamrc` ahead of time, near native).
- `wasm_runtime_full_init` runs once per process; `wamr-backend.c` never
  calls `wasm_runtime_init_thread_env()`. WAMR requires that for any
  thread other than the one that initialised it, so the render thread
  must call it (and `destroy_thread_env` on teardown) before the first
  `WB_CallFunc`. Verify whether `WB_NewRuntime` per thread covers this.
- `WB_GetMemoryData` is valid only until the next `WB_CallFunc`; re-read
  the pointer and size after each call (the module may grow memory).
- WASI is off and `LIBC_BUILTIN` is on: processors must be freestanding
  (no file or clock imports); `malloc` comes from the module itself.

### Module ABI (what a processor `.wasm` exports)

```c
// all exports optional except process; sizes in frames, 128 per quantum
int  wk_init(int sampleRate, int nIn, int nOut, int nParam);   // once
int  wk_alloc(int bytes);              // returns offset into memory
int  wk_process(int inPtr, int outPtr, int paramPtr, int frames); // 0 = stop
void wk_message(int ptr, int len);     // main thread -> processor
```

- `inPtr` / `outPtr`: planar `float` buffers, `frames * channels` each,
  inputs then outputs, laid out by the host at `wk_init` time.
- `paramPtr`: per parameter, 128 floats if a-rate, 1 float if k-rate.
- Host copies LabSound `AudioBus` channels into the memory, calls
  `wk_process`, copies the outputs back. Return 0 ends the node, as
  `process()` returning `false` does in the spec.
- A tiny `worklet.h` plus a C and an AssemblyScript example define the
  convention; WAM 2.0 plugins need an adapter exporting the same names.

### C++ node (`WasmWorkletNode : lab::AudioNode`)

- `process(ContextRenderLock&, int)`: pull inputs, write params, drain the
  inbound queue into `wk_message`, call `wk_process`, copy outputs.
- Also `tailTime` / `latencyTime` / `propagatesSilence` (silent input and
  no tail: skip the call and output silence).
- Owns `WBRuntime` / `WBContext` / `WBInstance`; created and instantiated
  on the JS thread (compile cost), called only from the render thread.
  Instance is never touched from two threads.
- One `lab::AudioParam` per descriptor; a-rate via `AudioParam::calculateSampleAccurateValues`,
  k-rate via `value()`.
- **No allocation, no locks, no syscalls in `process`.** A trap makes the
  node output silence, set `failed`, and queue an error event.

### JS side

- `ctx.audioWorklet.addModule(bytes | module | path)`: compiles with
  `WB_NewModule`, lists `parameterDescriptors` from a custom section
  `"worklet"` (JSON: `name`, `defaultValue`, `minValue`, `maxValue`,
  `automationRate`) so no JS has to run to learn them; registers the name.
- `new AudioWorkletNode(ctx, name, options)`: read `argv[0]` as
  `AudioContext`, build the node, `make_audio_node_js`, then
  `anchor_node_in_context` (see boilerplate checklist), and add the class
  id to `any_audio_node()`.
- `node.parameters`: `AudioParamMap` (read-only Map-like) over the
  node's `AudioParam` wrappers.
- `node.port`: `MessagePort`-like with `postMessage(bytes|string|object)`
  and `onmessage`; objects go through JSON. Two lock-free SPSC queues
  (main -> audio, audio -> main); the audio -> main side is drained by
  the JS event loop (timer or `uv`-style wakeup), never calling JS from
  the render thread.
- `onprocessorerror` fired from that same drain.

### Tasks (in this order)

1. [ ] qjs-modules: add a `WAMR_BUILD_FAST_INTERP` option (and AOT with
       `wamrc`) to `cmake/wamr/CMakeLists.txt`; measure a 128-frame biquad
       under wasm3, WAMR classic, fast-interp, AOT; record numbers here.
2. [ ] Render thread: call `wasm_runtime_init_thread_env()` (backend or
       node), test `WB_CallFunc` from a non-init thread.
3. [ ] `worklet.h` ABI + `tests/worklet/gain.c` built with
       `clang --target=wasm32 -nostdlib -Wl,--no-entry -Wl,--export-all`
       (gain with one a-rate param, one message); `.wasm` committed.
4. [ ] `WasmWorkletNode` in `quickjs-labsound.cpp` (or
       `quickjs-labsound-worklet.cpp`): `process` with copy in/out,
       silence on trap; test with `tests/worklet-test.js` (render an
       `OfflineAudioContext`, compare to a JS-computed gain).
5. [ ] Parameters: descriptor section, a-rate vs k-rate, automation
       (`linearRampToValueAtTime` through the node), `AudioParamMap`.
6. [ ] `port`: SPSC queues, `postMessage`/`onmessage`, error event.
7. [ ] Lifetime: finalizer disconnects under render + graph locks
       (as `sweepNodes`), instance freed after the render thread can no
       longer reach it; stress test creating and dropping nodes while
       playing.
8. [ ] `doc/native/labsound.md` section (header-block style as in the
       skill), update the AudioWorklet rows above, `BUGS` for anything
       found.
9. [ ] Later: JS processors on a second QuickJS runtime (true
       `AudioWorkletGlobalScope`, GC risk); WAM 2.0 plugin adapter;
       Faust `.dsp` -> wasm32 -> `wk_*` wrapper.

### Open questions

- AOT `.aot` files are per-target and need `wamrc`; ship `.wasm` and
  compile on load (`wamrc` as a library, if available), or accept
  interpreter speed for portability?
- Should `wk_process` see planar or interleaved audio? Planar chosen
  (matches `AudioBus`, WAM, Faust); revisit if a target lib wants otherwise.

---

## BUGS sweep follow-up (2026-11-17)

Residue from fixing every bug in `BUGS`. The fixed bugs are closed there; the
items below are what the sweep left open.

- [ ] LabSound engine bugs still open in BUGS, each worked around in
      `quickjs-labsound.cpp` (disconnect_now, engine_when, the node-release
      sweep) but not fixed in the engine; out of scope for a binding sweep.
      Add a C++ regression test in `tests/vendor/` per bug if/when an engine
      fix is attempted (patches go in `patches/`, never edit the submodule):
  - labsound-disconnect-deferred-wipes-later-connect (AudioContext.cpp:343,
    disconnect only enqueues a Disconnect applied a tick later, so a
    disconnect-then-connect loses the new edge; 2-arg disconnect cuts inputs
    not outputs).
  - labsound-scheduler-epoch-inconsistent-start-stop (AudioNode.cpp:236,262,
    _epoch starts 0 so start/stop mean absolute time on a fresh node and
    seconds-from-now on a playing one).
  - labsound-stopped-source-stuck-stopping (AudioNode.cpp:190, some sources
    reach STOPPING and are never pulled again, freezing their epoch).
  - labsound-functionnode-offline-silent (FunctionNode.cpp:31, offline
    context renders zeros).
  - labsound-compressor-channel-assert (DynamicsCompressorNode.cpp:89,
    outputBus channel assert, seen once not root-caused).
  - labsound-waveshapernode-offline-silent (WaveShaperNode.cpp:31, offline
    context renders silence; same symptom as functionnode-offline-silent).
- [ ] `pastream-reopen-after-close-segfault`: not a binding bug (reproduces
      with unmodified quickjs-portaudio.c; ALSA/sandbox issue). Consider
      re-testing on a machine with real audio hardware; if it reproduces
      there, file upstream with PortAudio.
- [ ] `console-error-warn-undefined-qjsm`: qjsm environment issue (timers
      module fails to load, so console.error/warn are undefined). Fix belongs
      in qjsm, not here; note it if qjsm is ever touched.
- [ ] `check-cflag-result-cached-under-fixed-name`: informational copy of a
      bug already documented in qjs-modules/BUGS; fix in the shared cmake
      layer (Checks.cmake), not this project.

- [ ] portaudio: PaStream has no `info` getter (only active, stopped,
      sampleRate, inputLatency, outputLatency, time, cpuLoad, read/writeAvailable,
      hostApiType); add one if a device-info object is wanted.
- [ ] stk binding gaps (investigated 2026-11-20 by diffing third_party/stk/include with the exported
      classes and their prototypes; the two bugs found there are fixed). Missing, most useful first:
  - Noise.setSeed; Modulate set{Vibrato,Random}{Rate,Gain}; Blit/BlitSquare get/setPhase; SingWave and
    Granulate setters. (ADSR, Envelope and Asymp controls are bound.)
  - Effects: setT60 (JCRev, NRev, PRCRev), setShift (PitShift, LentPitShift), Chorus
    setModDepth/setModFrequency, FreeVerb setRoomSize/setDamping/setWidth/setMode and getters.
  - Filters: low-level setB0/setB1/setB2/setA1/setA2, phaseDelay, Iir setNumerator/setDenominator,
    FormSwep setTargets/setSweepRate, Resonate setResonance/setNotch/setEqualGainZeroes.
  - Classes not bound at all: FileWvOut, FileRead, FileWrite (file output and raw reads; the sndfile
    module covers WAV/AIFF), Sampler, Messager, Skini (SKINI messages), Phonemes, Vector3D, Sphere, Modal.
    Not worth binding: Mutex, Thread, Socket, TcpClient, TcpServer, UdpSocket, Vector (JS has them).
    Bound 2026-12-03: Voicer, BowTable, JetTable, ReedTable, FileWvIn, FileLoop.
  - tests: stk-test.js checks behaviour (sound, values, errors) for Voicer, the three tables, FileWvIn
    and FileLoop; most other instruments and effects are only checked for construction and toStringTag.
  - stk 5 library bugs found with the file readers, not fixed (see BUGS): stk-fileread-wav-frames-rounded-down
    (a patch in patches/ would fix FileRead.cpp:285, bytes * 8 / bits / channels), and
    stk-instrument-memory-grows-per-instance (Clarinet and Plucked, about 33 KiB per object, cause not found).
  - wasm: Voicer, the tables and FileLoop/FileWvIn run in the wasm build; ctest wasm-example-stk-voicer-test
    (examples/stk-voicer-test.js, the same script runs native under qjsm).

## Morph instrument and music model

Docs: doc/morph-instrument.md (the instrument), doc/music-model.md (the
architecture and plans). Files: examples/morph-instrument.js,
examples/audio-report.js, examples/snn-player.js. [~] marks work in progress.

Architecture agreed with the user: no model makes sound. An LLM conductor
sets parameters, GRU and SNN players output MIDI only, the instruments
(STK, SndObj, glassloom) make all sound, and analysis (aubio, FFT) feeds the
LLM as text (doc/music-model.md, section 10). Rules the user stated: SNN
spikes are quantized to a rhythm grid and restricted to note keys; paired
audio (a person who plays ragtime versions of known songs) would be
transcribed for style transfer, after asking her; the user's GPU is an RTX
2070 SUPER (8 GB).

Instrument:

1. [~] Restart the instrument with the current code: program change (channel 1 = voice A,
       channel 2 = voice B), wheel default space, MAKEUP gain, smoothed wheel. A restart makes
       glassloom create a new Morph object and the drawn lanes are lost: do it when the user says.
       (Running now: the build before program change.)
2. [ ] The top of the space wheel is about 13 dB louder (rms 0.2 to 0.29, peak 1.0): a gain
       that falls as the wheel rises (about -6 dB at the top).
3. [ ] Drift: a slow free-running wobble on the wheel and the morph with its own period and a
       depth CC (glassloom lane lengths are powers of 2, so lanes never drift apart).
4. [ ] Frozen smear (hold the last spectrum while a CC is up), for drones.
5. [ ] A single startup underrun (RtWvOut) remains in every run.
6. [ ] Bowed-side pitch below the fold (MIDI 55) is unconfirmed; B is louder than A with some
       pairs (CC 79 and 80 trim).
7. [ ] No regression test: examples are not in ctest; the two live bugs (silent struck voices,
       wheel clicks) are covered only by --replay of a log.

glassloom (the other session built the Morph device, in /dev, not yet verified in a browser
by that session; the user ran it with lanes on CC 1, 3, 14 and 16):

8. [ ] A program selector for voice A and B on the Morph object.
9. [ ] Keep the object and its lanes when the port disappears and returns (today a restart of
       the instrument creates a new Morph object and the lanes are gone).
10. [ ] "Copy as text" and "paste from text" for tracks and lanes (format idea in
        doc/music-model.md, section 8; the glassloom `.mid` import and export exist).
11. [ ] Sustain, pitch bend and channel pressure are not rings or lanes.

Tools:

12. [ ] Text to .mid and .mid to text command line converter (Ardour imports .mid; pasting
        patterns into a chat as text). DAWs do not take MIDI from the clipboard.
13. [ ] audio-report.js: add a brightness (spectral centroid) column, key, form; AubioTempo is
        documented in doc/native/aubio.md as planned but quickjs-aubio.c does not export it,
        so the tempo is a guess from onset gaps.
14. [ ] Conductor tool loop (play a MIDI pattern, record, report) that Claude can use now and a
        local model later: the first step of the architecture.

Music model (doc/music-model.md, order of work in section 8):

15. [~] SNN player (examples/snn-player.js, section 11): built, dry runs only. Tune so weak
        steps fire (off-beat hats, odd 16ths), run live on the vibes/marimba instrument, then a
        melodic version with the Tonnetz chord set, notes in from MIDI, parameters as CCs.
16. [ ] Tonnetz skeleton script (no model): a harmonic path (P, L, R moves) with chords and a
        pentatonic melody on the Morph port, adventurousness as a CC. Uses tonnetz/lib.
17. [ ] Choose the conductor model (doc section 12): ollama has devstral-small-2:24b,
        gpt-oss:20b, gemma4:e4b, qwen3.5:9b, qwen3:4b-instruct, qwen3-coder:30b; test the
        three that fit 8 GB on ten phrases and ten control tasks, then gpt-oss:20b with offload.
18. [ ] Permission and data: ask the ragtime player for audio files; transcribe a first batch
        of 5 songs with a piano transcription model (not Gemini for the notes); check them with
        aubio; skeletons of the originals; align by bars.
19. [ ] GRU (sections 2 to 7): venv with PyTorch (CUDA build for driver 595.99), pretty_midi,
        mido; tokenizer; pretrain on a small clean set (Nottingham, JSB), then a large piano
        set, then fine-tune on ragtime and own data; JSON weights; JavaScript inference.
    [ ] Language-model branch (section 9): QLoRA of qwen3:4b on text-encoded music, after the
        converter and the paired data exist.
    [ ] Style transfer blues to ragtime (section 6): rules first (straight timing, stride left
        hand from the chords), then the style token, then fill-in.
20. [ ] SndMidiIn ALSA backend and SndRTIO binding (offered, not requested).
21. [ ] js-engines: SpiderMonkey shim is not to be started until the user says; the 53 quickjs
        API imports of stk and sndobj are listed in the session scratchpad.
22. [ ] labsound Web Audio compat leftovers (found comparing with Chrome, not needed by the organ):
        ConstantSourceNode (offset) and BiquadFilterNode (frequency, Q, gain, detune) read smoothed
        params when not automated, so a .value set glides from the default; use value() as
        OscillatorNode does (patches/labsound-oscillator-frequency-dezippered.patch).
23. [~] SMF library (decided 2026-12-04; plan and contract in doc/plans/smf.md). `lib/smf.js` is written and
        tested, qjs-ort uses a copy, `quickjs-midifile.cpp` is a skeleton. What is left:
    [ ] 23a migrate glassloom to a copy of `lib/smf.js` (its `app/music/midifile.js` readMidi/readEvents/writeMidi,
        `smf-time.js`; keeps the `glm` meta, generators and quantizers); its `tests/midifile.test.mjs` and
        `smf-time.test.mjs` become the conformance suite; consumers `shell/midi-io.js`, `mt32-io.js`, `smf-io.js`,
        `music/mt32-import.js`, `song-midi.js`, `midi/smf-player.js`
    [ ] The native `midifile` module, tasks 23b..23m below: (quickjs-midifile.cpp over third_party/midifile = craigsapp/midifile
        98917df; today a skeleton: `parse`/`write` throw "not implemented", `probe()` only proves the link). Same Song
        as lib/smf.js (contract in doc/plans/smf.md); only `parse` and `write` are native, the views stay JS. Gate:
        measure first (23l); if lib/smf.js is fast enough on the biggest files nobody has, stop after 23l and
        record why. Order below is the order of work. Read doc/plans/smf.md "Native backend" (the facts about
        midifile read from its source) and doc/native/midifile.md first.
    [ ] 23b parse, the tolerance decision: midifile `read()` has no lenient mode (aborts on the first bad byte via
        `m_rwstatus`, prints on `std::cerr`, no warnings list), lib/smf.js recovers (clamps chunk lengths, resyncs on
        garbage, carries running status over meta/sysex, ends a track at its end-of-track event, reads MTrk beyond the
        header count). Choose and write down in doc/plans/smf.md: (a) the binding pre-scans the file (header, chunk
        walk, repairs into a normalized buffer, collects `warnings`) and midifile decodes the normalized bytes, or
        (b) the binding walks chunks and events itself (about 150 lines) and midifile is used by `write` only. The result
        must equal lib/smf.js `parse` on every file of the corpus (23h), warnings text included where a test pins it.
    [ ] 23c parse, the Song: `{ format, ppq | smpte, tracks: [{ end, events }] }`; channel/sysex events as plain Arrays
        of wire bytes (sysex keeps 0xf0..0xf7, 0xf7 continuations kept), meta events `{ tick, meta, data: Uint8Array }`,
        the end-of-track event is `end` and not an event, running status expanded, events in file order. Input
        ArrayBuffer or any TypedArray/Buffer (use JS_GetArrayBuffer on the view's buffer, honour byteOffset/length).
        `strict: true` throws the first warning as an Error. Throws `not a MIDI file` (no MThd) always.
    [ ] 23d parse, SMPTE: midifile reduces the division to `fps * subframes` (MidiFile.cpp:407) and reads -29 as 29, so
        the binding reads header bytes 12-13 itself: `smpte: { fps: 24|25|29.97|30, tpf }`, `ppq` undefined then.
    [ ] 23e write(song): Song -> smf::MidiFile (`addTrack`, events with raw bytes through MidiEvent/MidiMessage,
        meta via the 0xff form) or write the chunks directly if midifile gets in the way; output byte-identical to
        lib/smf.js `write` for every Song (stable sort by tick only, end-of-track at max(end, last tick), no running
        status, vlq as lib/smf.js, `RangeError` for a tick that is not a non-negative integer). midifile cannot write an
        SMPTE division (only `setTicksPerQuarterNote`): patch the 2 header bytes after writing, or write the header
        yourself. An empty track must get its end-of-track event before `write()` (BUGS
        midifile-write-empty-track-back-on-empty-list: `back()` on an empty list aborts under libstdc++ assertions).
    [ ] 23f midifile bugs and noise: patch for BUGS midifile-meta-length-second-vlq-byte-0x80 (MidiFile.cpp:2917
        `byte2 > 0x80`) in patches/ with a header comment (bug, repro) and wire it as `PATCH` for the vendored build
        (cmake/deps/BuildMidifile.cmake compiles the five sources itself: copy the submodule to the build tree, apply,
        compile from the copy, as `vendored_build_static_subdirectory` does) plus tests/vendor/midifile-meta-length-
        second-vlq-byte-0x80.cpp (a C++ test linked to the library, no QuickJS); or, if 23b chose (b), the bug never
        matters for `read` and only the BUGS entry stays. Redirect `std::cerr` while midifile reads/writes (a
        `std::streambuf` swap, restored on every exit path) so nothing is printed on the user's terminal.
    [ ] 23g module hygiene (quickjs-native-bindings skill): remove `probe()` and the "not implemented" stubs; every
        JS-facing function gets its header block (comment-style `C | quickjs | js-facing`); no class is needed (two
        functions), so no Symbol.toStringTag; arguments checked (`argc` guards, TypeError for a wrong type, RangeError
        for out-of-range ticks/bytes: every channel/meta byte 0..255, data bytes of a channel message 0..127);
        ownership: nothing is kept after the call, free the C++ objects on every path (placement/try-catch around
        midifile, C++ exceptions never cross into QuickJS: convert to JS_ThrowInternalError); `-DBUILD_STATIC=ON`
        archive exports only `js_init_module_midifile` (nm check in CLAUDE.md); builds with QUICKJS_NG too.
    [ ] 23h tests (wired into ctest, tests/bindings/): run the same cases as tests/lib/smf-test.js against the native
        module (make that test import its backend from one place, or generate tests/bindings/midifile-smf.js from it:
        one set of cases, two backends); a corpus diff test (env var `SMF_CORPUS=<file with .mid paths>`, skipped
        without it, like the audio-device tests): `parse` native vs lib/smf.js must be deepEqual on every file, and
        `write(parse(f))` bytes equal; truncation/fuzz test (every prefix of a few files, random byte flips): never a
        crash, only warnings or `not a MIDI file`; run it once under ASAN/valgrind. The corpus used so far:
        every 20th `.mid`/`.midi` under ~/Sources plus the *Invalid* and *MIDIBad* ones (181 files); the scratch
        scripts that compared lib/smf.js with glassloom are not in the repo, rewrite what is needed.
    [ ] 23i third oracle: the npm `midi-file` package (parse/write) against lib/smf.js and the native module on the
        valid files (not the damaged ones); differences are either a bug in one of them or a rule to document in
        doc/plans/smf.md ("Rules the views apply" / "Lenient reading").
    [ ] 23j wiring for clients: lib/smf.js must stay import-free and portable, so the native backend is a second file,
        `lib/smf-native.js`: re-exports every view and helper of lib/smf.js and replaces `parse`/`write` by the
        native ones (`import { parse, write } from 'midifile'`); a client picks one of the two. Decide whether the
        qjs-ort/glassloom copies need it (glassloom runs in a browser: it will not). doc/plans/smf.md "Layers" table.
    [ ] 23k build and install: `BUILD_MIDIFILE`/`MODULE_MIDIFILE` already exist; make an installed copy findable
        (upstream installs headers to `include/midifile/`: add the path suffix or keep the documented limit), check
        `cmake --install` (module + static archive + `quickjs-midifile.module.cmake`), the qjsm-embedded static build
        (cmake/qjsm.cmake in the skill), and a cross build (aarch64 on the phone/Pi: tests/bindings/midifile-*.js
        run there like the labsound tests did).
    [ ] 23l benchmark before deciding to keep it: parse+write of the largest corpus files and of a synthetic 20 MB
        file, lib/smf.js on qjsm vs native; record the numbers in doc/native/midifile.md. The native module is
        justified only if it is clearly faster or smaller in a client's process (qjs-ort, glassloom server side).
    [ ] 23m docs and bookkeeping: rewrite doc/native/midifile.md (API, errors, build options, numbers from 23l),
        drop "(skeleton)" in CLAUDE.md, update doc/plans/smf.md ("Native backend (planned, not written)" -> what was
        done), ChangeLog entry, remove the BUGS entries that are fixed (the vlq one by the patch of 23f, the empty-
        track one by the guard of 23e), tick this list off by deleting it.
24. [ ] qjs-miditool: the command line tools of third_party/midifile as ONE binary with subcommands
    (`qjs-miditool <name> [options] <arguments...>`). Nothing is written yet; only a compile spike was run.
    Read first: CLAUDE.md (project rules: tests wired into cmake/ctest, ChangeLog entry per task, BUGS for
    bugs found, comment format, no attribution trailers in commits, commit only when asked), doc/plans/smf.md
    (the SMF work this sits beside), cmake/deps/BuildMidifile.cmake (how the library is built today).

    Context. third_party/midifile is craigsapp/midifile, a git submodule (never edit it; a needed fix is a
    patch in patches/ applied to a copy in the build tree). tools/ holds 63 files: 57 usable tools (about 16700
    lines, each a stand-alone `main`), a README.md that describes them, and 5 to leave out: midi2beep
    (x86 port I/O, needs <sys/io.h>), henonfile, mid2hum, midiexcerpt, peep2midi (need humdrum.h from the
    humextra repository). Every tool includes "MidiFile.h" and (54 of them) "Options.h" (the library's
    command line parser, src/Options.cpp, which BuildMidifile.cmake deliberately does NOT compile into the
    `midifile` library). Output of the tools is text on stdout; they print usage with --help/--options/
    --example.

    Why not just compile them together: every tool defines its own global functions with the same names
    (usage, example, checkOptions, processFile, ... 5 to 7 copies each) and its own `main`, so they cannot be
    linked into one executable as they are.

    Approach (spike done: all 57 compile with `g++ -std=c++11 -fsyntax-only`; the link of all of them was NOT
    tried, do it first): per tool, GENERATE a wrapper .cpp in the build tree (cmake configure time, file(STRINGS
    ... REGEX "^#include") to copy the tool's own #include lines):

    ```cpp
    #include <...the tool's own includes, at global scope, so the guarded ones are no-ops inside the namespace...>
    #define main tool_<id>_main            // <id> = name with '-' -> '_' (mts-type2 -> mts_type2)
    namespace tool_<id> {
    #include "<abs path>/third_party/midifile/tools/<name>.cpp"
    }
    #undef main
    int tool_<id>_entry(int argc, char** argv) { return tool_<id>::tool_<id>_main(argc, argv); }
    ```

    plus ONE generated dispatcher (main of qjs-miditool): a table { "<name>", tool_<id>_entry }.
    Dispatch: `argv[1]` is the subcommand; call the tool with `argc-1, argv+1` (so its own usage text says
    `<name>`; consider building argv[0] as "qjs-miditool <name>"). No argument, `list` or `--list`: print
    the names, ideally with the one-line description harvested from tools/README.md (or a table kept in the
    dispatcher). Unknown name: message on stderr, exit 2. Optional busybox mode: if basename(argv[0]) is a
    tool name, run it directly (symlinks `midicat -> qjs-miditool`).
    Rejected: objcopy/symbol prefixing (fragile), one process per tool exec'ing a sibling (not one binary),
    editing the tools in the submodule (not ours).

    Build wiring (top-level CMakeLists.txt, next to the `SOUND_MIDIFILE` block that makes the module):
    - option `MIDIFILE_TOOLS` (ON by default, only meaningful when SOUND_MIDIFILE and the library is the
      vendored one; an installed libmidifile has no tools sources, then skip with a STATUS message)
    - target `qjs-miditool`: the generated wrappers + dispatcher + third_party/midifile/src/Options.cpp,
      linked to the `midifile` target (BuildMidifile.cmake); C++11, `-w` like the library target; build it
      as a normal executable (not a module, no QuickJS involved), `install(TARGETS qjs-miditool)` into bin
    - keep the list of tools in one cmake list (file(GLOB tools/*.cpp) minus the 5 excluded names), so a
      newer submodule picks up new tools; a tool that fails to build is excluded by name with a comment why
    - the generated files go in ${CMAKE_CURRENT_BINARY_DIR}/miditool/, regenerated when the tool list changes

    Verification (all must pass before it is "done"):
    1. build upstream's own tools separately in a scratch dir (`cmake -S third_party/midifile -B <scratch>`
       with BUILD_MIDILIBRARY_ONLY=OFF; never in the submodule dir) and run each tool and the matching
       `qjs-miditool <name>` over a few .mid files: stdout and exit status must be identical. Files: any
       .mid under ~/Sources (e.g. ~/Sources/midi/midifile/sounds/MIDIOkFormat1.mid,
       ~/Sources/smf-midi-file/midi-tools/tests/*.mid); skip tools that need other input (see README.md)
    2. a ctest test (`add_test`, in tests/, runnable without a sound device): `qjs-miditool` with no
       arguments lists >= 50 names; `qjs-miditool vlv`, `... smfdur <file>` and `... midi2notes <file>` on a
       small .mid written by the test itself (tests/lib/smf-test.js style hand-built bytes, or generated with
       `qjs-miditool createmidifile`) give the expected text; unknown subcommand exits 2
    3. `-DBUILD_STATIC=ON` and the default build still configure and build; `nm` hygiene of the module
       archive (CLAUDE.md, "Static modules") is unaffected because the tools are a separate target
    4. record the binary size (`size qjs-miditool`) in the ChangeLog entry

    Known unknowns to check in the spike: (a) duplicate global symbols at link time despite the namespaces
    (extern "C" functions, file-scope `static` data are fine, plain globals are namespaced); (b) a tool that
    calls exit()/reads stdin works fine one process per call, but a tool that keeps argv pointers after the
    shift must see argv[0] valid; (c) tools with `int main(void)` or other signatures (all 62 `main`s seen
    are `(int argc, char** argv)` or `(int, char* argv[])`, both fine); (d) output of the tools that print
    their own name (usage) shows `<name>` not `qjs-miditool <name>` unless argv[0] is rebuilt.

    Follow-up value (not part of this item): the numeric tools (smfdur, maxtick, timeinfo, deltatimes,
    midi2notes, miditime) are an independent oracle for lib/smf.js (tempoMap, ticksToMs, notes, end ticks):
    diff their numbers against lib/smf.js on the corpus; this also feeds item 23b (native backend corpus diff).
    Also possible later: expose them as a QuickJS function (`midifile.tool(name, args)`); not wanted now.

    Steps: 1 link spike with all 57 wrappers (scratch dir, not the repo) -> 2 cmake generation + target +
    option -> 3 verification 1-4 above -> 4 doc/native/midifile.md section "qjs-miditool" (usage, list of
    tools, how it is built, the 5 excluded and why) -> 5 ChangeLog entry, delete this item.
