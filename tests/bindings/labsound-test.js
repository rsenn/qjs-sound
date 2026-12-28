// labsound-test: LabSound's Web Audio API shaped bindings - construction,
// AudioParam getters/setters, node connections, and offline rendering.
// The tests use OfflineAudioContext to avoid needing a real audio device.
import * as lab from 'labsound';
import * as std from 'std';
import * as os from 'os';
import * as tinytest from '../tinytest.js';

const { assert, assertStrictEquals, eq, fail, tests } = tinytest;

// AudioParam and AudioBuffer values are float32: compare with a tolerance
const close = (a, b) => assert(Math.abs(a - b) < 1e-6, a + ' != ' + b);

const fails = (fn, type) => {
  try {
    fn();
  } catch(e) {
    return assert(e instanceof type, e.message);
  }
  fail('no ' + type.name);
};

const throwsMessage = (fn, message) => {
  try {
    fn();
  } catch(e) {
    return eq(e.message, message);
  }
  fail('no error: ' + message);
};

// a promise that fails instead of letting the process exit quietly
const within = (ms, p) => new Promise((resolve, reject) => {
  const t = os.setTimeout(() => reject(new Error('timeout')), ms);
  p.then(v => (os.clearTimeout(t), resolve(v)), reject);
});

// sample 512 of a mono render fed by a constant 0.5
const render = async setup => {
  const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
  const src = new lab.ConstantSourceNode(ctx, { offset: 0.5 });
  setup(ctx, src);
  src.start(0);
  return (await ctx.startRendering()).getChannelData(0)[512];
};

tests({
  'OfflineAudioContext construction and toStringTag'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    eq(Object.prototype.toString.call(ctx), '[object OfflineAudioContext]');
  },

  'OfflineAudioContext basic properties'() {
    const ctx = new lab.OfflineAudioContext(2, 512, 48000);
    eq(ctx.length, 512);
    eq(ctx.sampleRate, 48000);
    eq(ctx.state, 'suspended');
    assert(typeof ctx.currentTime === 'number');
    eq(Object.prototype.toString.call(ctx.destination), '[object AudioDestinationNode]');
    eq(Object.prototype.toString.call(ctx.listener), '[object AudioListener]');
  },

  'OscillatorNode construction and toStringTag'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const osc = new lab.OscillatorNode(ctx);
    eq(Object.prototype.toString.call(osc), '[object OscillatorNode]');
  },

  'OscillatorNode frequency/detune/type getters and setters'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const osc = new lab.OscillatorNode(ctx);
    eq(osc.frequency.value, 440);
    eq(osc.detune.value, 0);
    eq(osc.type, 'sine');
    osc.frequency.value = 880;
    osc.detune.value = 100;
    osc.type = 'square';
    eq(osc.frequency.value, 880);
    eq(osc.detune.value, 100);
    eq(osc.type, 'square');
  },

  'OscillatorNode start/stop'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const osc = new lab.OscillatorNode(ctx);
    osc.start(0);
    osc.stop(0.02);
  },

  'GainNode construction and gain AudioParam'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const g = new lab.GainNode(ctx);
    eq(Object.prototype.toString.call(g), '[object GainNode]');
    eq(typeof g.gain, 'object');
    eq(g.gain.value, 1);
    g.gain.value = 0.5;
    eq(g.gain.value, 0.5);
  },

  'AudioNode.connect disconnects and chains'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const osc = new lab.OscillatorNode(ctx);
    const g = new lab.GainNode(ctx);
    osc.connect(g);
    g.connect(ctx.destination);
    osc.disconnect();
    g.disconnect();
  },

  'OfflineAudioContext.startRendering returns a Promise resolving to AudioBuffer'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const osc = new lab.OscillatorNode(ctx);
    osc.type = 'sine';
    osc.frequency.value = 440;
    osc.start(0);
    osc.stop(0.02);
    const g = new lab.GainNode(ctx);
    g.gain.value = 0.5;
    osc.connect(g);
    g.connect(ctx.destination);
    return ctx.startRendering().then(rb => {
      assertStrictEquals(Object.prototype.toString.call(rb), '[object AudioBuffer]');
      eq(rb.numberOfChannels, 1);
      eq(rb.length, 1024);
      eq(rb.sampleRate, 44100);
      const data = rb.getChannelData(0);
      eq(data.length, 1024);
      let mx = 0;
      for (let i = 0; i < data.length; i++) {
        if (Math.abs(data[i]) > mx) mx = Math.abs(data[i]);
      }
      assert(mx > 0, 'rendered buffer has signal');
      assert(mx <= 0.5 + 1e-4, 'gain limited to 0.5');
    });
  },

  'AudioBuffer construction with options object'() {
    const ab = new lab.AudioBuffer({ numberOfChannels: 2, length: 1024, sampleRate: 44100 });
    eq(Object.prototype.toString.call(ab), '[object AudioBuffer]');
    eq(ab.numberOfChannels, 2);
    eq(ab.length, 1024);
    eq(ab.sampleRate, 44100);
  },

  'AudioBuffer.getChannelData returns Float32Array'() {
    const ab = new lab.AudioBuffer({ numberOfChannels: 2, length: 1024, sampleRate: 44100 });
    const ch = ab.getChannelData(0);
    assertStrictEquals(Object.prototype.toString.call(ch), '[object Float32Array]');
    eq(ch.length, 1024);
  },

  'AudioBuffer.getChannelData throws on bad index'() {
    const ab = new lab.AudioBuffer({ numberOfChannels: 1, length: 1024, sampleRate: 44100 });
    let threw = false;
    try {
      ab.getChannelData(5);
    } catch (e) {
      threw = true;
      assert(e instanceof RangeError, 'expected RangeError, got ' + e);
    }
    assert(threw, 'getChannelData(5) on 1-ch buffer should throw');
  },

  'AudioBuffer.copyToChannel works'() {
    const ab = new lab.AudioBuffer({ numberOfChannels: 2, length: 1024, sampleRate: 44100 });
    ab.copyToChannel(new Float32Array([0.1, 0.2, 0.3]), 0, 0);
    close(ab.getChannelData(0)[0], 0.1);
    close(ab.getChannelData(0)[1], 0.2);
    close(ab.getChannelData(0)[2], 0.3);
  },

  'BiquadFilterNode construction and AudioParam getters'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const bq = new lab.BiquadFilterNode(ctx);
    eq(Object.prototype.toString.call(bq), '[object BiquadFilterNode]');
    eq(bq.type, 'lowpass');
    eq(bq.frequency.value, 350);
    eq(bq.Q.value, 1);
    eq(bq.gain.value, 0);
    bq.type = 'highpass';
    eq(bq.type, 'highpass');
  },

  'DelayNode delayTime AudioParam'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const d = new lab.DelayNode(ctx);
    eq(Object.prototype.toString.call(d), '[object DelayNode]');
    eq(typeof d.delayTime, 'object');
    eq(d.delayTime.value, 0);
    d.delayTime.value = 0.05;
    close(d.delayTime.value, 0.05);
  },

  'StereoPannerNode pan AudioParam'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const p = new lab.StereoPannerNode(ctx);
    eq(Object.prototype.toString.call(p), '[object StereoPannerNode]');
    eq(typeof p.pan, 'object');
    eq(p.pan.value, 0);
    p.pan.value = -0.5;
    eq(p.pan.value, -0.5);
  },

  'DynamicsCompressorNode AudioParams'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const c = new lab.DynamicsCompressorNode(ctx);
    eq(Object.prototype.toString.call(c), '[object DynamicsCompressorNode]');
    eq(typeof c.threshold, 'object');
    eq(typeof c.knee, 'object');
    eq(typeof c.ratio, 'object');
    eq(typeof c.attack, 'object');
    eq(typeof c.release, 'object');
    eq(c.threshold.value, -24);
    eq(c.knee.value, 30);
    eq(c.ratio.value, 12);
  },

  'AnalyserNode properties'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const a = new lab.AnalyserNode(ctx);
    eq(Object.prototype.toString.call(a), '[object AnalyserNode]');
    eq(a.fftSize, 1024);
    eq(a.smoothingTimeConstant, 0.8);
    eq(a.minDecibels, -100);
    eq(a.maxDecibels, -30);
  },

  'ConstantSourceNode offset AudioParam'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const c = new lab.ConstantSourceNode(ctx);
    eq(Object.prototype.toString.call(c), '[object ConstantSourceNode]');
    eq(typeof c.offset, 'object');
    eq(c.offset.value, 1);
  },

  'ConvolverNode buffer getter/setter'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const c = new lab.ConvolverNode(ctx);
    eq(Object.prototype.toString.call(c), '[object ConvolverNode]');
    eq(c.buffer, null);
    const ab = new lab.AudioBuffer({ numberOfChannels: 1, length: 1024, sampleRate: 44100 });
    c.buffer = ab;
    // the getter hands back a wrapper of the same buffer, not the same object
    eq(c.buffer.length, ab.length);
    eq(c.buffer.sampleRate, ab.sampleRate);
  },

  'IIRFilterNode construction with coefficient arrays'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const iir = new lab.IIRFilterNode(ctx, { feedforward: [1, 0, 0, 0, 0, 0], feedback: [1, 0, 0, 0, 0, 0] });
    eq(Object.prototype.toString.call(iir), '[object IIRFilterNode]');
  },

  'NoiseNode type getter'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const n = new lab.NoiseNode(ctx);
    eq(Object.prototype.toString.call(n), '[object NoiseNode]');
    eq(n.type, 'white');
  },

  'WaveShaperNode curve and oversample'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const w = new lab.WaveShaperNode(ctx);
    eq(Object.prototype.toString.call(w), '[object WaveShaperNode]');
    eq(w.curve, undefined);
    eq(w.oversample, 'none');
  },

  'AudioDestinationNode'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    eq(Object.prototype.toString.call(ctx.destination), '[object AudioDestinationNode]');
  },

  'AudioListener'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    eq(Object.prototype.toString.call(ctx.listener), '[object AudioListener]');
  },

  'AudioDevice'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    let dev;
    try {
      dev = new lab.AudioDevice(ctx);
    } catch(e) {
      // no sound card (a phone, a container): the constructor throws, it must not abort
      if(!/no rtaudio devices/.test(e.message)) throw e;
      console.log('skip: ' + e.message);
      return;
    }
    eq(Object.prototype.toString.call(dev), '[object AudioDevice]');
  },

  'AudioBufferSourceNode'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const src = new lab.AudioBufferSourceNode(ctx);
    eq(Object.prototype.toString.call(src), '[object AudioBufferSourceNode]');
    eq(src.loop, false);
    eq(src.detune.value, 0);
    eq(src.playbackRate.value, 1);
  },

  'ChannelMergerNode'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const merger = new lab.ChannelMergerNode(ctx);
    eq(Object.prototype.toString.call(merger), '[object ChannelMergerNode]');
    eq(merger.numberOfInputs, 6);
    eq(ctx.createChannelMerger(2).numberOfInputs, 2);
    eq(merger.channelCount, 1);
    eq(merger.channelCountMode, 'explicit');
    fails(() => (merger.channelCount = 2), TypeError);
    fails(() => (merger.channelCountMode = 'max'), TypeError);
    fails(() => ctx.createChannelMerger(0), RangeError);
    fails(() => ctx.createChannelMerger(33), RangeError);
  },

  'ChannelSplitterNode'() {
    const ctx = new lab.OfflineAudioContext(1, 128, 44100);
    const split = new lab.ChannelSplitterNode(ctx);
    eq(Object.prototype.toString.call(split), '[object ChannelSplitterNode]');
    assert(split instanceof lab.AudioNode);
    eq(split.numberOfOutputs, 6);
    eq(split.channelCount, 6);
    eq(split.channelCountMode, 'explicit');
    eq(split.channelInterpretation, 'discrete');
    eq(ctx.createChannelSplitter(2).numberOfOutputs, 2);
    fails(() => (split.channelCount = 2), TypeError);
    fails(() => ctx.createChannelSplitter(0), RangeError);
    fails(() => ctx.createChannelSplitter(33), RangeError);
    fails(() => split.connect(ctx.destination, 6), RangeError);
  },

  async 'ChannelSplitterNode separates channels'() {
    const render = async output => {
      const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
      const buffer = new lab.AudioBuffer({ numberOfChannels: 2, length: 1024, sampleRate: 44100 });
      buffer.getChannelData(0).fill(0.25);
      buffer.getChannelData(1).fill(0.5);
      (() => {
        const src = new lab.AudioBufferSourceNode(ctx);
        const split = new lab.ChannelSplitterNode(ctx, { numberOfOutputs: 2 });
        src.buffer = buffer;
        src.connect(split);
        split.connect(ctx.destination, output);
        src.start(0);
      })();
      std.gc(); // no JS reference is left
      return (await ctx.startRendering()).getChannelData(0)[512];
    };
    close(await render(0), 0.25);
    close(await render(1), 0.5);
  },

  async 'ChannelMergerNode joins channels'() {
    const ctx = new lab.OfflineAudioContext(2, 1024, 44100);
    const merger = new lab.ChannelMergerNode(ctx, { numberOfInputs: 2 });
    for(const [input, offset] of [[0, 0.25], [1, 0.5]]) {
      const src = new lab.ConstantSourceNode(ctx, { offset });
      src.connect(merger, 0, input);
      src.start(0);
    }
    merger.connect(ctx.destination);
    const out = await ctx.startRendering();
    close(out.getChannelData(0)[512], 0.25);
    close(out.getChannelData(1)[512], 0.5);
    fails(() => new lab.GainNode(ctx).connect(merger, 0, 2), RangeError);
  },

  'AudioNode connect() index checks'() {
    const ctx = new lab.OfflineAudioContext(1, 128, 44100);
    const g = new lab.GainNode(ctx);
    for(const args of [[2], [1], [0, 1], [-1]]) {
      fails(() => g.connect(ctx.destination, ...args), RangeError);
    }
    fails(() => ctx.connect(ctx.destination, g, 0, 1), RangeError);
    fails(() => g.disconnect(1), RangeError);
  },

  'AudioNode channel properties'() {
    const ctx = new lab.OfflineAudioContext(1, 128, 44100);
    const g = new lab.GainNode(ctx);
    eq(g.channelCount, 2);
    eq(g.channelCountMode, 'max');
    eq(g.channelInterpretation, 'speakers');
    g.channelCountMode = 'explicit';
    g.channelCount = 1;
    g.channelInterpretation = 'discrete';
    g.channelInterpretation = 'nonsense';
    eq(g.channelCount, 1);
    eq(g.channelCountMode, 'explicit');
    eq(g.channelInterpretation, 'discrete');
    fails(() => (g.channelCount = 0), RangeError);
    fails(() => (g.channelCount = 33), RangeError);
  },

  'AudioNode constructor'() {
    const ctx = new lab.OfflineAudioContext(1, 128, 44100);
    for(const n of [new lab.GainNode(ctx), new lab.OscillatorNode(ctx), ctx.destination]) {
      assert(n instanceof lab.AudioNode, String(n));
    }
    fails(() => new lab.AudioNode(), TypeError);
    fails(() => lab.AudioNode.prototype.numberOfInputs, TypeError);
  },

  async 'ConstantSourceNode offset.value applies at once'() {
    const ctx = new lab.OfflineAudioContext(1, 128, 44100);
    const src = new lab.ConstantSourceNode(ctx);
    src.offset.value = 0.25;
    src.connect(ctx.destination);
    src.start(0);
    close((await ctx.startRendering()).getChannelData(0)[0], 0.25);
  },

  async 'AudioNode disconnect() overloads'() {
    const wire = cut => render((ctx, src) => {
      const a = new lab.GainNode(ctx), b = new lab.GainNode(ctx);
      src.connect(a);
      a.connect(ctx.destination);
      src.connect(b);
      b.connect(ctx.destination);
      cut(src, a, b);
    });
    close(await wire(() => {}), 1);
    close(await wire((src, a) => src.disconnect(a)), 0.5);
    close(await wire((src, a) => src.disconnect(a, 0, 0)), 0.5);
    close(await wire(src => src.disconnect(0)), 0);
    close(await wire(src => src.disconnect()), 0);
  },

  'AudioScheduledSourceNode constructor'() {
    const ctx = new lab.OfflineAudioContext(1, 128, 44100);
    for(const C of [lab.OscillatorNode, lab.AudioBufferSourceNode, lab.ConstantSourceNode, lab.NoiseNode])
      assert(new C(ctx) instanceof lab.AudioScheduledSourceNode, C.name);
    assert(!(new lab.GainNode(ctx) instanceof lab.AudioScheduledSourceNode));
    fails(() => new lab.AudioScheduledSourceNode(), TypeError);
  },

  async 'AudioScheduledSourceNode state and onended'() {
    const ctx = new lab.OfflineAudioContext(1, 1024, 44100);
    const osc = new lab.OscillatorNode(ctx);
    const calls = [];
    eq(osc.playbackState, 'unscheduled');
    eq(osc.hasFinished, false);
    eq(osc.isPlayingOrScheduled, false);
    eq(osc.startWhen, -1);
    eq(osc.onended, null);
    const ended = new Promise(resolve => {
      osc.onended = function(e) {
        calls.push([this, e.type, e.target]);
        resolve();
      };
    });
    osc.connect(ctx.destination);
    osc.start(0);
    eq(osc.playbackState, 'scheduled');
    osc.stop(0.01);
    std.gc();
    await ctx.startRendering();
    await within(1000, ended);
    eq(calls.length, 1);
    assert(calls[0][0] === osc && calls[0][2] === osc);
    eq(calls[0][1], 'ended');
  },

  // a node left pending here would keep the process from exiting
  'onended without a pending event does not keep the process alive'() {
    const ctx = new lab.OfflineAudioContext(1, 128, 44100);
    const osc = new lab.OscillatorNode(ctx);
    osc.onended = () => {};
    osc.onended = null;
    eq(osc.onended, null);
    new lab.OscillatorNode(ctx).onended = () => {};
    const empty = new lab.AudioBufferSourceNode(ctx);
    empty.onended = () => {};
    empty.start(0);
  },

  'node properties: params, enum strings and scalars'() {
    const ctx = new lab.OfflineAudioContext(1, 128, 44100);
    const params = {
      Oscillator: ['frequency', 'detune'],
      Gain: ['gain'],
      BiquadFilter: ['frequency', 'Q', 'detune', 'gain'],
      BufferSource: ['playbackRate', 'detune'],
      Delay: ['delayTime'],
      DynamicsCompressor: ['threshold', 'knee', 'ratio', 'attack', 'release'],
      ConstantSource: ['offset'],
    };

    for(const [name, props] of Object.entries(params)) {
      const node = ctx['create' + name]();

      for(const prop of props) eq(typeof node[prop].value, 'number', name + '.' + prop);
    }

    eq(typeof ctx.createDynamicsCompressor().reduction, 'number');

    const enums = [
      ['Oscillator', 'type', ['sine', 'fast-sine', 'square', 'sawtooth', 'falling-sawtooth', 'triangle']],
      ['BiquadFilter', 'type', ['lowpass', 'highpass', 'bandpass', 'lowshelf', 'highshelf', 'peaking', 'notch', 'allpass']],
      ['WaveShaper', 'oversample', ['none', '2x', '4x']],
    ];
    const noise = [new lab.NoiseNode(ctx), 'type', ['white', 'pink', 'brown']];

    for(const [node, prop, names] of [...enums.map(([n, p, v]) => [ctx['create' + n](), p, v]), noise]) {
      eq(node[prop], names[0]);

      for(const v of names) {
        node[prop] = v;
        eq(node[prop], v);
      }

      // an unknown name selects the first one
      node[prop] = 'nonsense';
      eq(node[prop], names[0]);

      // the error of the conversion reaches the caller
      fails(() => (node[prop] = Symbol('x')), TypeError);
      eq(node[prop], names[0]);
    }

    const osc = ctx.createOscillator();
    osc.type = 'custom';
    eq(osc.type, 'sine');
    osc.type = { toString: () => 'square' };
    eq(osc.type, 'square');
    fails(() => (noise[0].type = 5), TypeError);
    fails(() => (ctx.createWaveShaper().oversample = 2), TypeError);
    eq(new lab.OscillatorNode(ctx, { type: 'triangle' }).type, 'triangle');
    eq(new lab.BiquadFilterNode(ctx, { type: 'notch' }).type, 'notch');
    eq(new lab.NoiseNode(ctx, { type: 'brown' }).type, 'brown');
    eq(new lab.WaveShaperNode(ctx, { oversample: '4x' }).oversample, '4x');

    const conv = ctx.createConvolver();
    conv.normalize = false;
    eq(conv.normalize, false);
    fails(() => (conv.normalize = 1), TypeError);

    const an = ctx.createAnalyser();
    an.fftSize = 512;
    eq(an.fftSize, 512);
    eq(an.frequencyBinCount, 256);

    for(const [prop, v] of [['minDecibels', -90], ['maxDecibels', -20], ['smoothingTimeConstant', 0.5]]) {
      an[prop] = v;
      eq(an[prop], v);
    }

    // a getter rejects a node of another class
    const get = Object.getOwnPropertyDescriptor(lab.GainNode.prototype, 'gain').get;
    fails(() => get.call(osc), Error);
  },

  'node constructors: context check and options'() {
    const ctx = new lab.OfflineAudioContext(2, 128, 44100);
    const classes = ['OscillatorNode', 'GainNode', 'BiquadFilterNode', 'AudioBufferSourceNode', 'NoiseNode', 'DelayNode',
      'WaveShaperNode', 'StereoPannerNode', 'ChannelMergerNode', 'ChannelSplitterNode', 'ConvolverNode', 'AnalyserNode',
      'DynamicsCompressorNode', 'ConstantSourceNode'];

    for(const name of classes) {
      const C = lab[name];
      const node = new C(ctx);
      assert(node.constructor === C && node.context === ctx, name);
      assert(new C(ctx, 1).context === ctx, name);
      throwsMessage(() => new C(), name + ' requires an AudioContext');
      fails(() => new C({}), Error);

      class Sub extends C {}
      assert(new Sub(ctx) instanceof Sub, name);
    }

    eq(new lab.GainNode(ctx, { gain: 0.25 }).gain.value, 0.25);
    eq(new lab.BiquadFilterNode(ctx, { Q: 2 }).Q.value, 2);
    eq(new lab.OscillatorNode(ctx, { frequency: 220 }).frequency.value, 220);
    eq(new lab.StereoPannerNode(ctx).pan.value, 0);
    eq(new lab.ConstantSourceNode(ctx, { offset: 0.5 }).offset.value, 0.5);
    eq(new lab.DynamicsCompressorNode(ctx, { ratio: 4 }).ratio.value, 4);
    eq(new lab.ConvolverNode(ctx, { normalize: false }).normalize, false);
    eq(new lab.AnalyserNode(ctx, { fftSize: 64, maxDecibels: -10 }).maxDecibels, -10);
    eq(new lab.ChannelMergerNode(ctx, { numberOfInputs: 3 }).numberOfInputs, 3);
    eq(new lab.ChannelSplitterNode(ctx, { numberOfOutputs: 3 }).numberOfOutputs, 3);
    fails(() => new lab.ChannelMergerNode(ctx, { numberOfInputs: 1.5 }), RangeError);
    fails(() => new lab.ChannelSplitterNode(ctx, { numberOfOutputs: 33 }), RangeError);
    fails(() => new lab.GainNode(ctx, { gain: Symbol('x') }), TypeError);

    const buffer = ctx.createBuffer(1, 8, 44100);
    const src = new lab.AudioBufferSourceNode(ctx, { buffer, loop: true });
    assert(src.buffer !== null && src.loop === true);
    fails(() => new lab.AudioBufferSourceNode(ctx, { buffer: 1 }), TypeError);
    // a failing option or buffer must free the buffer value exactly once
    for(let i = 0; i < 100; i++) {
      fails(() => new lab.AudioBufferSourceNode(ctx, { buffer: {}, loop: true }), TypeError);
      fails(() => new lab.AudioBufferSourceNode(ctx, { buffer: {}, detune: Symbol('x') }), TypeError);
    }

    throwsMessage(() => new lab.IIRFilterNode(ctx), 'IIRFilterNode requires(context, {feedforward, feedback})');
    assert(new lab.IIRFilterNode(ctx, { feedforward: [1], feedback: [1] }).context === ctx);
    fails(() => new lab.IIRFilterNode(ctx, { feedforward: [], feedback: [1] }), RangeError);
  },

  'node constructors: every option is applied and converted'() {
    const ctx = new lab.OfflineAudioContext(2, 128, 44100);
    const params = {
      OscillatorNode: ['frequency', 'detune'],
      GainNode: ['gain'],
      BiquadFilterNode: ['frequency', 'Q', 'detune', 'gain'],
      AudioBufferSourceNode: ['playbackRate', 'detune'],
      StereoPannerNode: ['pan'],
      DynamicsCompressorNode: ['threshold', 'knee', 'ratio', 'attack', 'release'],
      ConstantSourceNode: ['offset'],
    };

    for(const [name, names] of Object.entries(params))
      for(const prop of names) {
        eq(new lab[name](ctx, { [prop]: 0.5 })[prop].value, 0.5);
        fails(() => new lab[name](ctx, { [prop]: Symbol('x') }), TypeError);
        assert(new lab[name](ctx, { [prop]: undefined }), name);
      }

    eq(new lab.DelayNode(ctx, { maxDelayTime: 1, delayTime: 0.5 }).delayTime.value, 0.5);
    fails(() => new lab.DelayNode(ctx, { delayTime: Symbol('x') }), TypeError);
    fails(() => new lab.DelayNode(ctx, { maxDelayTime: Symbol('x') }), TypeError);

    for(const prop of ['minDecibels', 'maxDecibels', 'smoothingTimeConstant']) {
      eq(new lab.AnalyserNode(ctx, { [prop]: -0.5 })[prop], -0.5);
      fails(() => new lab.AnalyserNode(ctx, { [prop]: Symbol('x') }), TypeError);
    }
    fails(() => new lab.ConvolverNode(ctx, { normalize: 1 }), TypeError);

    // enum options take strings only
    for(const [name, prop] of [['OscillatorNode', 'type'], ['BiquadFilterNode', 'type'], ['NoiseNode', 'type'],
      ['WaveShaperNode', 'oversample']])
      fails(() => new lab[name](ctx, { [prop]: 5 }), TypeError);
  },

  'registered classes: exports, constructor lengths and parents'() {
    // name: [constructor length, parent]
    const classes = {
      AudioNode: [0],
      AudioScheduledSourceNode: [0, 'AudioNode'],
      AudioContext: [0],
      OfflineAudioContext: [3],
      AudioDestinationNode: [0, 'AudioNode'],
      AudioListener: [0],
      AudioDevice: [0],
      AudioBuffer: [1],
      OscillatorNode: [2, 'AudioScheduledSourceNode'],
      AudioBufferSourceNode: [2, 'AudioScheduledSourceNode'],
      NoiseNode: [2, 'AudioScheduledSourceNode'],
      ConstantSourceNode: [1, 'AudioScheduledSourceNode'],
      GainNode: [2, 'AudioNode'],
      BiquadFilterNode: [2, 'AudioNode'],
      IIRFilterNode: [2, 'AudioNode'],
      DelayNode: [2, 'AudioNode'],
      WaveShaperNode: [2, 'AudioNode'],
      StereoPannerNode: [2, 'AudioNode'],
      ChannelMergerNode: [2, 'AudioNode'],
      ChannelSplitterNode: [2, 'AudioNode'],
      ConvolverNode: [2, 'AudioNode'],
      AnalyserNode: [1, 'AudioNode'],
      DynamicsCompressorNode: [1, 'AudioNode'],
    };
    const exported = Object.keys(lab).filter(k => k != 'default');
    eq(exported.sort().join(), Object.keys(classes).sort().join());

    for(const [name, [length, parent]] of Object.entries(classes)) {
      const C = lab[name];
      assert(C.name === name && C.length === length && C.prototype.constructor === C, name);
      assert(Object.getPrototypeOf(C.prototype) === (parent ? lab[parent].prototype : Object.prototype), name);
    }
  },

  'factories and wrappers return objects of the exported classes'() {
    const ctx = new lab.OfflineAudioContext(1, 128, 44100);
    const made = {
      Oscillator: 'OscillatorNode',
      Gain: 'GainNode',
      BiquadFilter: 'BiquadFilterNode',
      Delay: 'DelayNode',
      Convolver: 'ConvolverNode',
      WaveShaper: 'WaveShaperNode',
      DynamicsCompressor: 'DynamicsCompressorNode',
      StereoPanner: 'StereoPannerNode',
      ChannelMerger: 'ChannelMergerNode',
      ChannelSplitter: 'ChannelSplitterNode',
      ConstantSource: 'ConstantSourceNode',
      Analyser: 'AnalyserNode',
      BufferSource: 'AudioBufferSourceNode',
    };

    for(const [name, cls] of Object.entries(made)) {
      const node = ctx['create' + name]();
      assert(node.constructor === lab[cls], name);
      assert(node instanceof lab.AudioNode, name);
    }

    assert(ctx.createIIRFilter([1], [1]).constructor === lab.IIRFilterNode);
    assert(ctx.createBuffer(1, 8, 44100).constructor === lab.AudioBuffer);
    assert(ctx.destination.constructor === lab.AudioDestinationNode);
    assert(ctx.listener.constructor === lab.AudioListener);
    assert(ctx.createOscillator() instanceof lab.AudioScheduledSourceNode);
    eq(typeof ctx.createGain().gain.value, 'number');
  },
});
