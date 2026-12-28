# labsound

Source: `quickjs-labsound.cpp` and `src/labsound/`, module `labsound` (`import { AudioContext, OscillatorNode } from 'labsound'`).

Bindings for [LabSound](https://github.com/LabSound/LabSound), a C++ implementation of the Web Audio API. The
classes and members follow the Web Audio names, so browser code ports with few changes; the differences are listed at
the end. Every class is exported flat from the module and has a `Symbol.toStringTag` of its own name.

A node is made with `new OscillatorNode(context, options)` or with the browser factory (`context.createOscillator()`,
`createGain()`, ...). A node keeps its context alive, and a context keeps the nodes connected to it alive while they play.

```js
import { AudioContext, OscillatorNode, GainNode } from 'labsound';

const ctx = new AudioContext();
const osc = new OscillatorNode(ctx, { type: 'sawtooth', frequency: 110 });
const amp = new GainNode(ctx, { gain: 0.2 });

osc.connect(amp).connect(ctx.destination);
await ctx.resume();
osc.start();
osc.frequency.setValueAtTime(220, ctx.currentTime + 1);
```

| Group | Classes |
|---|---|
| Contexts | `AudioContext`, `OfflineAudioContext`, `AudioDevice`, `AudioListener` |
| Sources | `OscillatorNode`, `AudioBufferSourceNode`, `NoiseNode`, `ConstantSourceNode` |
| Processing | `GainNode`, `BiquadFilterNode`, `IIRFilterNode`, `DelayNode`, `ConvolverNode`, `WaveShaperNode`, `DynamicsCompressorNode`, `StereoPannerNode`, `ChannelMergerNode`, `AnalyserNode` |
| Other | `AudioNode`, `AudioDestinationNode`, `AudioBuffer` (and `AudioParam`, not exported: a node hands you one) |

## AudioContext

`new AudioContext({ sampleRate })` plays through the default output device. `sampleRate` is a request to the device;
`latencyHint` and `sinkId` are accepted and ignored. A new context is `suspended`.

| Member | Description |
|---|---|
| `sampleRate`, `currentTime`, `currentSampleFrame`, `predictedCurrentTime`, `state` | Read only. `state` is `'suspended'` or `'running'`. |
| `destination` | The `AudioDestinationNode` (`destinationNode` is the same). |
| `listener` | The `AudioListener` (it has no members yet: nothing spatialises). |
| `resume()`, `suspend()`, `close()` | Each returns a resolved promise. `resume()` starts the graph and the device. |
| `createOscillator()`, `createGain()`, `createBiquadFilter()`, `createDelay()`, `createConvolver()`, `createWaveShaper()`, `createDynamicsCompressor()`, `createStereoPanner()`, `createChannelMerger(numberOfInputs = 6)`, `createConstantSource()`, `createAnalyser()`, `createBufferSource()` | Same as `new X(context)`. |
| `createIIRFilter(feedforward, feedback)` | `new IIRFilterNode(context, { feedforward, feedback })`. |
| `createBuffer(numberOfChannels, length, sampleRate)` | An empty `AudioBuffer`. |
| `decodeAudioData(bytes)` | `bytes` an `ArrayBuffer` or view of an audio file (WAV, FLAC, OGG, MP3, ...); returns a promise of an `AudioBuffer`. `InternalError` when decoding fails; undecodable bytes can abort the process (see Known problems). |
| `createBufferFromFile(path, mixToMono = false)` | The same for a file, synchronously. `InternalError` when it cannot be loaded. |
| `connect(destination, source, destinationInput = 0, sourceOutput = 0)` | LabSound's argument order (destination first); a node or an `AudioParam` can be the destination. `node.connect(destination)` is the usual form. |

## OfflineAudioContext

```js
const ctx = new OfflineAudioContext(2, 44100, 44100); // numberOfChannels, length (frames), sampleRate
// or new OfflineAudioContext({ numberOfChannels: 2, length: 44100, sampleRate: 44100 })

osc.connect(ctx.destination);
osc.start();
const buffer = await ctx.startRendering(); // an AudioBuffer of `length` frames
buffer.writeToWav('out.wav');
```

Same members as `AudioContext`, and `length`. All three arguments must be positive (`TypeError`). `startRendering()` exists
only here: it renders faster than real time in 128-frame blocks and resolves with the result.
`suspend(t)` (call it before `startRendering()`) returns a promise that resolves when rendering reaches the first block
boundary at or after `t` seconds, so the graph can be changed or read (an `AnalyserNode`, say) in between; `resume()`
continues. It rejects with `RangeError` for a negative time and with `InvalidStateError` for a time the render has passed,
one already scheduled, or one at or after `length`. `close()` does nothing.

## AudioNode

The exported `AudioNode` constructor is for `instanceof` only: `new AudioNode()` throws `TypeError`.

Every node has:

| Member | Description |
|---|---|
| `connect(destination, output = 0, input = 0)` | `destination` a node (returned, so calls chain) or an `AudioParam` (modulation: returns `undefined`). `TypeError` for anything else. `RangeError` when an index is out of bounds. |
| `disconnect()`, `disconnect(output)`, `disconnect(node, output = -1, input = -1)`, `disconnect(param, output = -1)` | Cuts every edge, the edges of one output, the edges to one node (optionally one of its inputs), or the edges to one parameter (optionally one output). It takes effect at once, so `disconnect()` followed by `connect()` works. A bad index is a `RangeError`. |
| `numberOfInputs`, `numberOfOutputs` | Read only. |
| `channelCount` | An integer in 1..32 (`RangeError` outside). |
| `channelCountMode` | `'max'`, `'clamped-max'` or `'explicit'` (an unknown word is ignored). |
| `channelInterpretation` | `'speakers'` or `'discrete'` (an unknown word is ignored). |

## AudioScheduledSourceNode

The base of `OscillatorNode`, `AudioBufferSourceNode`, `NoiseNode` and `ConstantSourceNode`. The exported
constructor is for `instanceof` only.

| Member | Description |
|---|---|
| `start(when = 0)`, `stop(when = 0)` | `when` in context seconds (negative is 0). A source ends once; make a new node to play again. |
| `onended` | A function or `null`. Called once with `this` the node and `{ type: 'ended', target }` when a started source ends. |
| `playbackState` | Read only: `'unscheduled'`, `'scheduled'`, `'fade_in'`, `'playing'`, `'stopping'`, `'resetting'`, `'finishing'`, `'finished'`. An ended source is usually `'unscheduled'` again. |
| `hasFinished`, `isPlayingOrScheduled` | Read only booleans. |
| `startWhen` | Read only, in sample frames; `-1` when never scheduled. |

`onended` fires only for a connected source. A pending `onended` keeps the process alive until the source ends, an
offline render finishes or the context is closed. It needs the `os` module, and does not work on Windows if
`os.setReadHandler` rejects a pipe there.

## AudioParam

What `osc.frequency`, `gain.gain` ... return. A node's parameters are read-only properties (`osc.frequency = 440` throws
`TypeError` in module code): use `osc.frequency.value = 440`.

| Member | Description |
|---|---|
| `value` (get/set) | Current value. |
| `defaultValue`, `minValue`, `maxValue` | Read only. |
| `setValueAtTime(value, time)` | Step. |
| `linearRampToValueAtTime(value, time)`, `exponentialRampToValueAtTime(value, time)` | Ramp from the previous event. |
| `setTargetAtTime(target, time, timeConstant)` | Exponential approach. |
| `cancelScheduledValues(time)` | Removes the events from `time` on. |

A node can drive a parameter: `lfo.connect(osc.frequency)`.

## Sources

```js
new OscillatorNode(context, { type = 'sine', frequency = 440, detune = 0 })
new NoiseNode(context, { type = 'white' })
new ConstantSourceNode(context, { offset = 1 })
new AudioBufferSourceNode(context, { buffer, loop = false, playbackRate = 1, detune = 0 })
```

- **`OscillatorNode`** - `type` (get/set) is `'sine'`, `'square'`, `'sawtooth'`, `'triangle'`, or LabSound's `'fast-sine'` and
  `'falling-sawtooth'`; any other word selects `'sine'`. `frequency` and `detune` are `AudioParam`s.
  There is no `setPeriodicWave` and no `'custom'` type.
- **`NoiseNode`** (not in the Web Audio API) - `type` (get/set) `'white'` (default), `'pink'` or `'brown'`.
- **`ConstantSourceNode`** - `offset` is an `AudioParam`; connect it to a parameter to drive it.
- **`AudioBufferSourceNode`** - `buffer` (get/set an `AudioBuffer`), `loop` (get/set), `playbackRate` and `detune`
  (`AudioParam`s). **`start(when = 0, offset = 0)`**: `offset` seconds into the buffer; `loop` is read at the call.
  `stop(when)` is the shared one.

## Processing nodes

```js
new GainNode(context, { gain = 1 })
new BiquadFilterNode(context, { type = 'lowpass', frequency = 350, Q = 1, detune = 0, gain = 0 })
new IIRFilterNode(context, { feedforward, feedback })
new DelayNode(context, { maxDelayTime = 1, delayTime = 0 })
new ConvolverNode(context, { buffer, normalize = true })
new WaveShaperNode(context, { oversample = 'none' })
new DynamicsCompressorNode(context)
new StereoPannerNode(context, { pan = 0 })
new ChannelMergerNode(context, { numberOfInputs = 6 })
new AnalyserNode(context, { fftSize = 2048, minDecibels, maxDecibels, smoothingTimeConstant })
```

| Class | Members |
|---|---|
| `GainNode` | `gain` (`AudioParam`). |
| `BiquadFilterNode` | `type` (get/set) `'lowpass'`, `'highpass'`, `'bandpass'`, `'lowshelf'`, `'highshelf'`, `'peaking'`, `'notch'`, `'allpass'`; `frequency`, `Q`, `detune`, `gain` (`AudioParam`s); `numberOfInputs`, `numberOfOutputs`. |
| `IIRFilterNode` | `feedforward` and `feedback` are coefficient arrays (`TypeError` when missing, `RangeError` when invalid). `getFrequencyResponse(frequencyHz, magResponse, phaseResponse)` fills the two arrays for the frequencies in `frequencyHz`. |
| `DelayNode` | `delayTime`: an object with `value` and the automation methods, but events are applied at once (no real `AudioParam`). |
| `ConvolverNode` | `buffer` (get/set an `AudioBuffer`: the impulse response; a read returns a new wrapper), `normalize` (get/set). |
| `WaveShaperNode` | `curve` (set a `Float32Array`; an empty one is ignored; it reads back as `undefined`), `oversample` (get/set) `'none'`, `'2x'`, `'4x'`. |
| `DynamicsCompressorNode` | `threshold` (-24), `knee` (30), `ratio` (12), `attack` (0.003), `release` (0.25): `AudioParam`s; `reduction` (a number, read only). |
| `StereoPannerNode` | `pan` (`AudioParam`, -1 to 1). |
| `ChannelMergerNode` | Channel 0 of input `i` goes to output channel `i`; `numberOfInputs` 1 to 32 (else `RangeError`); `channelCount` 1 and `channelCountMode` `'explicit'` are fixed (`TypeError` on set). |
| `AnalyserNode` | `fftSize` (get/set; a power of two in [32, 32768], else `RangeError`; the engine caps it at 2048), `frequencyBinCount` (read only), `minDecibels`, `maxDecibels`, `smoothingTimeConstant` (get/set); `getFloatFrequencyData(array)`, `getByteFrequencyData(array)`, `getFloatTimeDomainData(array)`, `getByteTimeDomainData(array)` write into the `Float32Array` or `Uint8Array` you pass, as many values as fit (`TypeError` for another argument). It reads its input without being connected to the destination. |

## AudioBuffer

```js
new AudioBuffer({ numberOfChannels, length, sampleRate })
const buffer = await ctx.decodeAudioData(bytes);
```

| Member | Description |
|---|---|
| `length` (frames), `duration` (seconds), `sampleRate`, `numberOfChannels` | Read only. |
| `getChannelData(channel)` | A `Float32Array` over the channel's samples, not a copy: writing to it changes the buffer, and it keeps the buffer alive. `RangeError` for a channel that does not exist. |
| `copyToChannel(source, channel, startInChannel = 0)`, `copyFromChannel(destination, channel, startInChannel = 0)` | Copy between a `Float32Array` and the buffer, within bounds. |
| `writeToWav(path, mixToMono = false)` | Writes a 32 bit float WAV file. Works on any buffer, also the result of `startRendering()`. |

## AudioDestinationNode, AudioListener, AudioDevice

- **`AudioDestinationNode`** is what `context.destination` returns; it has `connect`/`disconnect` and nothing else.
- **`AudioListener`**: a placeholder; there is no `PannerNode` yet.
- **`AudioDevice`** (not in Web Audio): `new AudioDevice()` opens the default output; the write-only `destinationNode`
  attaches an `AudioDestinationNode`. `AudioContext` makes its own device, so you rarely need it.

## Differences from Web Audio

| | |
|---|---|
| Not bound | `PannerNode`, `ChannelSplitterNode`, `ChannelMergerNode`, `PeriodicWave`, `AudioWorklet*`, media element and media stream nodes. |
| Parameters | `DelayNode.delayTime` applies automation at once. `StereoPannerNode.pan.defaultValue` is 0.5 (its initial value is 0). |
| Buffers | `ConvolverNode.buffer` returns a new object on every read. |
| Contexts | `latencyHint` and `sinkId` are ignored. The promises of `resume`, `decodeAudioData`, ... are already resolved when returned. |
| Oscillator | Two extra types; an unknown type selects `'sine'` instead of throwing. |
| Sources | A finished source node stays in its context until the context goes. |
| `fftSize` | Not checked for a power of two. |

## Known problems

Tracked in `BUGS`:

- `decodeAudioData` aborts the process on bytes LabSound cannot decode (an uncaught C++ exception), instead of rejecting.
- `suspend(t)` on an offline context whose render has finished returns a promise that never settles.
- LabSound leaves a buffer source in `PLAYING` after it played to its end; the binding releases such a node
  once JS dropped it (`sweep_anchored_nodes`, which treats a `PLAYING` source with `getCursor() < 0` as played out).
  Under quickjs-ng the reference count is unreadable and ended sources stay until the context is released.
