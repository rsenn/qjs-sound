# stk and sndobj as WASM

## Outcome
The stk and sndobj effects/generators run in the browser with the same JS API,
reusing quickjs-stk.cpp and quickjs-sndobj.cpp compiled to WASM against an
Emscripten adapter of the QuickJS C API, not a second binding.

## Acceptance checks
- libstk.a and libsndobj.a build for WASM with emcc from `wasm/` — custom: wasm-libs `#wasm-libs`
- the same build runs from the top level with `-DBUILD_WASM=ON` — custom: wasm-nested `#wasm-nested`
- the native qjs-sndobj module still builds with the shared source list — custom: native-sndobj `#native-sndobj`

## Known limits
- Memory grows (starts at 64 MB); StkFrames.buffer / sndobj view_array are mirrors of C memory, not
  live views: synced both ways around each call into C (StkFrames only for the frames a call touches).
- RtWvIn needs the page's Input set (microphone untested by hand); InetWvIn/Out need a WebSocket peer;
  the link has no undefined symbols any more (`WASM_ALLOW_UNDEFINED` is OFF).
- em-sound-worklet (non-blocking DSP inside an AudioWorklet) is verified in node and a simulated worklet scope only; the Worker build is verified in Chrome.

## Approach
- `wasm/CMakeLists.txt`: standalone emcmake project, DSP classes only (no
  RtAudio, RtMidi, Rt*Wv*, sockets, threads, Messager).
- `cmake/deps/SndObjSources.cmake`: one sndobj source list for native and WASM.
- The QuickJS-API adapter for Emscripten is delivered by the js-engines
  session (qjs-api-wrap); qjs-sound only consumes it.

## Decisions
- Reuse the existing glue through an adapter instead of embind (one source of
  truth for the API); the user asked for this on 2026-12-02.
- The adapter PoC lives in js-engines, qjs-sound does not edit it.
- The adapter PoC is built by the js-engines-2 session, subset first (point.c
  under node, then sndobj, then stk), no full surface until the subset runs.
  Files: qjs-api-wrap/emscripten.mk, emscripten-qjs-wrap.cpp,
  emscripten-qjs-lib.js (a --js-library). It compiles against qjs-sound's
  cmake/quickjs-compat.h; the wasm is instantiated from bytes in the worklet
  (no fetch).
- Typed arrays are copied by default (views die when WASM memory grows).
- The Rt* classes of stk get Web Audio/Web MIDI shims instead of `#ifdef`s in
  the binding. sndobj needs none: quickjs-sndobj.cpp binds no IO classes.
- sndfile and samplerate go to the browser too: they encode (decodeAudioData
  cannot), give exact reads and metadata, and lab/io.js uses both; sndobj file IO
  uses the sndfile route.
- stk and sndobj share one JS-side bridge (audio ring buffer, Web MIDI queue,
  WebSocket for Inet*), so each library's IO shims are thin C++ classes over it.
- The wasm and the example scripts run in a dedicated Worker, not in the
  AudioWorklet (reverses the earlier decision). The scripts (stk-live-instrument.js,
  morph-instrument.js) are blocking loops around RtWvOut::tick and os.sleep; only a
  Worker can block (Atomics.wait). RtWvOut::tick pushes frames into a
  SharedArrayBuffer ring and blocks while it is full, a small AudioWorklet drains
  the ring, and MIDI and stop requests also go through SharedArrayBuffer, because a
  Worker parked in a loop never sees postMessage. Needs cross-origin isolation
  (COOP same-origin, COEP require-corp); web/serve.mjs sends the headers. The
  adapter needs no change (em-sound.js already has ENVIRONMENT=web,worker,node);
  em-sound-worklet stays for non-blocking DSP in a worklet.
- The Chrome AudioContext is created at the sample rate the scripts assume
  (44100), so pitches stay right.
## Tasks
### Plan
- [x] Survey the QuickJS API surface the glue uses `#api-survey`
- [x] Ask js-engines for an Emscripten adapter PoC `#ask-js-engines`
### Build
- [x] wasm/ project: libstk.a, libsndobj.a `#wasm-project`
- [x] Shared sndobj source list `#sndobj-list`
- [x] `-DBUILD_WASM=ON` nested build `#build-wasm-option`
- [~] Web Audio/MIDI shims in `wasm/shims/` for RtWvOut, RtWvIn, RtMidiIn, RtMidiOut (same headers; RtAudio device enumeration only) `#rt-shims`
  - [x] RtWvOut done (verified in Chrome: 177128 frames written = consumed, no underruns while playing, analyser RMS 0.14); RtWvIn/RtWvOut: real headers, new method bodies in wasm/shims/; tick() pushes into a SharedArrayBuffer ring and blocks (Atomics.wait) while full; RtAudio.cpp/RtMidi.cpp compiled with their dummy backends `#shim-wv`
  - [x] RtWvIn: real header, new bodies (wasm/shims/RtWvIn.cpp); a second SharedArrayBuffer ring is written by a capture worklet (web/rtin-worklet.js) and read blocking by tick(); the page's "Input" select feeds it from the microphone or a 440 Hz test tone. Verified in Chrome with the test tone: examples/rtwvin-test.js measures 44032 frames, rms 0.707, ~440 Hz. The microphone path (getUserMedia permission) was not exercised: the automation cannot answer the prompt. Without a ring the constructor throws and the example skips (node, native without a device) `#shim-rtwvin`
  - [x] RtMidiIn/RtMidiOut over Web MIDI: MidiInWeb/MidiOutWeb (wasm/shims/RtMidiWeb.*) picked by a patched build-tree copy of RtMidi.cpp (rtmidi-web.patch); the page feeds a SharedArrayBuffer input ring, output goes by postMessage; input 0 = page keyboard, output 0 = page MIDI log; openVirtualPort = all ports. Verified in Chrome with the page keyboard: examples/rtmidi-test.js echoes 3 notes, stk-live-instrument.js plays (16 instruments, real-time, no underruns) `#shim-midi`
  - [x] Real Web MIDI: verified in Brave through web/midi-roundtrip.html with the ALSA "Midi Through" loopback (no hardware): aplaymidi sent note 60, the shim's RtMidiIn received it and RtMidiOut sent 72; aseqdump on 14:0 shows 72, 84 and 96 (the loopback feeds each echo back in, three echoes by the script's limit). The permission prompt is not shown to a page under the automation's debugger, so it must be answered in a normal tab; Brave's grant was temporary `#web-midi-device`
  - [x] InetWvIn/InetWvOut over WebSocket (wasm/shims/InetWv*.cpp, qjs-net-lib.js, web/net.js): the page owns the WebSocket, outgoing bytes go by postMessage, incoming ones through a SharedArrayBuffer ring; stk's wire format (big-endian samples, no header) is kept. listen() has no server end in a browser: it connects to ws://<page host>:<port> and blocks until open. One connection per direction. Verified in Chrome: examples/inet-test.js (UDP mode) sends 4096 SINT16 frames through web/wsrelay.mjs and reads them back, 8192 bytes each way, same error as native `#shim-inet`
  - [ ] Real stk peers: the plain WebSocket needs a raw-stream bridge to TCP/UDP (e.g. websockify, not tried); emsdk's tools/websocket_to_posix_proxy speaks an RPC for POSIX socket calls, not a raw stream, so it does not fit `#inet-bridge`
  - [ ] sndobj interfacing classes, once bound (today none is: doc/native/sndobj.md "Not bound"): SndRTIO/SndIO/SndIn over the same audio ring bridge, SndMidi/SndMidiIn/MidiIn/MidiMap over the same Web MIDI bridge as stk; SndRTThread/SndASIO/SndJackIO/SndCoreAudio stay out; SndRead/SndFIO file IO goes through the sndfile route or MEMFS, not Web Audio. Add the sources to cmake/deps/SndObjSources.cmake together with the binding `#shim-sndobj`
  - [x] Link the shims into libstk.a for wasm; quickjs-stk.cpp stays free of `#ifdef` beyond header choice (the link has no undefined symbols) `#shim-link`
- [x] Adapter from js-engines-2 (qjs-api-wrap/emscripten-*) `#await-adapter`
- [x] Build quickjs-sndobj.cpp against the adapter and link libsndobj.a (`-DWASM_MODULES=ON`, em-sound.js) `#sndobj-wasm`
- [x] Build quickjs-stk.cpp against the adapter and link libstk.a `#stk-wasm`
- [x] libsndfile and libsamplerate for WASM `#sndfile-wasm`
  - [x] libsndfile in `wasm/` from its own CMake project, built-in formats only (WAV, AIFF, CAF, ...): FLAC, Ogg, Vorbis, Opus and MPEG need external libraries that are not built for wasm, so `decodeAudioData` stays the way to read lossy files in the browser `#sndfile-lib`
  - [x] libsamplerate in `wasm/` `#samplerate-lib`
  - [x] quickjs-sndfile.c and quickjs-samplerate.c on the adapter, in `QJS_MODULE_LIST`; files live in the wasm's in-memory file system (the binding only calls `sf_open(path)`, no change) `#sndfile-modules`
  - [x] examples/sndfile-roundtrip.js: writes a WAV, reads it back, resamples 44100 to 22050; same numbers native, under node (ctest wasm-example-*) and in Chrome. Size: em-sound.wasm 1.66 MB to 3.77 MB (gzip 2.12 MB), libsamplerate's sinc tables are most of it `#sndfile-test`
  - [x] Getting a user's file into the wasm file system: em-sound exports FS; the page's "Files" picker and "Arguments" field go to the Worker, which writes the files to / before the script runs and posts back every file the script created or changed. examples/sndfile-resample.js IN [RATE] [OUT]. Verified under node (ctest wasm-example-sndfile-resample) and in Chrome through the Worker message (stereo 44.1 kHz in, 22.05 kHz out, 22050 frames); the file input itself could not be driven by the automation (files set on it are unreadable there), so the picker click path is untested by hand `#sndfile-input`
### Test
- [x] Run one sndobj generator and one stk filter under node (ctest wasm-both/stk/sndobj/worklet) `#node-run`
- [x] Chrome page web/examples.html: the render examples in a Worker; verified in Chrome: WAV byte counts equal the native ones, decodeAudioData gives the right durations `#chrome-render`
- [x] Run them in web/ `#web-run`
  - [x] examples/morph-instrument.js: the offline check (`--test`) runs unmodified under node and the live instrument starts in Chrome (Bowed <-> BlowBotl, RtMidiIn + RtWvOut, notes from the page keyboard give rms 0.13). The script's `await import(path)` for glassloom now rejects (Worker `__dynImport`) and the script runs as an async function body, not a blob module (the blob import failed with "Failed to fetch dynamically imported module" for this file; cause not found) `#web-morph`
  - [x] Real time: reached after two adapter changes by js-engines-2 (same address returns the same mirror; no mirror for a block handed over with a NULL-opaque free callback, which is what toFloat32 uses). Before: 88% of the time in the adapter's enter/leave sync, 1000 live mirrors, Chrome 0.19x real time (0.41x with `--hop 512 --fft 1024`). After: 0 mirrors, node renders 2.3 s of audio in 0.5 s (was 13.5 s), Chrome live with the default settings: ratio 1.00, 0 underruns over 6.9 s with three notes, peak rms 0.38. Caveat: a borrowing buffer with a callback and NULL opaque would no longer see C's writes; the bindings have none (quickjs-stk.cpp:573 passes opaque) `#adapter-mirrors`
  - [x] Release is the default build type of `wasm/` (-O2 everywhere; wasm 3.77 MB to 2.86 MB); it did not change the speed `#wasm-release`
- [x] Acceptance after the shims, all verified in Chrome: examples/stk-live-instrument.js (16 stk instruments, no underruns), examples/morph-instrument.js (real time, no underruns), the six render examples (WAV sizes equal the native ones) `#examples-web`
