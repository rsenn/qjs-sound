/*
 * nodes-labsound.js - the labsound (Web Audio) nodes as node kinds.
 *
 * `.node o labsound.oscillator type=square`. A parameter is a constructor
 * option or an AudioParam of the node; without `frequency` an oscillator
 * plays the note. labsound renders offline and asynchronously, so a kind
 * has `offline()` instead of a block process: the node's inputs are
 * rendered first and played into it, see renderSpec() in evolve.js.
 */
import { Node, config } from './graph.js';
import { readSound } from './io.js';
import { list } from './nodes-stk.js';

/* a parameter without a default in the spec */
const num = { t: 'num' };

/* register every labsound kind.
 *
 *   function  register  from evolve.js
 *   Map       kinds     from evolve.js
 *   object    la        the labsound module */
export function registerLabsound({ register, kinds, la }) {
  /* a mono AudioBuffer of samples */
  const bufferOf = pcm => {
    const b = new la.AudioBuffer({ numberOfChannels: 1, length: pcm.length, sampleRate: config.sr });

    b.copyToChannel(pcm, 0);

    return b;
  };

  const fileBuffer = async (kind, file) => {
    if(!file) throw new TypeError(`${kind} needs file=PATH`);

    return bufferOf((await readSound(file)).data);
  };

  /* a node with `options`; the AudioParams among `names` are set from p */
  const make = (Class, ctx, p, options = [], names = []) => {
    const n = new Class(ctx, Object.fromEntries(options.filter(k => p[k] !== undefined).map(k => [k, p[k]])));

    for(const k of names) if(p[k] !== undefined) n[k].value = p[k];

    return n;
  };

  /* one kind: `build(ctx, params, note)` returns the node to render */
  const add = (name, arity, params, build) => {
    const id = 'labsound.' + name;

    register(id, {
      arity,
      weight: 0,
      params: Object.fromEntries(params.split(' ').filter(Boolean).map(k => [k, num])),
      /* stands in until renderSpec() has the samples */
      make: (p, ins) => new Node(id).from(...ins),
      async offline(p, input, length, note) {
        const ctx = new la.OfflineAudioContext(1, length, config.sr);
        const node = await build(ctx, p, note);

        if(input) {
          const src = new la.AudioBufferSourceNode(ctx, { buffer: bufferOf(input) });

          src.connect(node);
          src.start(0);
        }

        node.connect(ctx.destination);
        node.start?.(0);

        return new Float32Array((await ctx.startRendering()).getChannelData(0));
      }
    });
  };

  /* sources */
  add('oscillator', 0, 'type frequency detune', (ctx, p, note) => make(la.OscillatorNode, ctx, { frequency: note.freq, ...p }, ['type'], ['frequency', 'detune']));
  add('noise', 0, 'type', (ctx, p) => make(la.NoiseNode, ctx, p, ['type']));
  add('constantsource', 0, 'offset', (ctx, p) => make(la.ConstantSourceNode, ctx, p, [], ['offset']));
  add('audiobuffersource', 0, 'file loop playbackRate detune', async (ctx, p) => {
    const buffer = await fileBuffer('labsound.audiobuffersource', p.file);

    return make(la.AudioBufferSourceNode, ctx, { ...p, buffer }, ['buffer', 'loop'], ['playbackRate', 'detune']);
  });

  /* processing */
  add('gain', 1, 'gain', (ctx, p) => make(la.GainNode, ctx, p, [], ['gain']));
  add('biquadfilter', 1, 'type frequency Q detune gain', (ctx, p) => make(la.BiquadFilterNode, ctx, p, ['type'], ['frequency', 'Q', 'detune', 'gain']));
  add('iirfilter', 1, 'feedforward feedback', (ctx, p) => make(la.IIRFilterNode, ctx, { feedforward: list(p.feedforward ?? '0.5,0.5'), feedback: list(p.feedback ?? 1) }, ['feedforward', 'feedback']));
  add('delay', 1, 'delayTime maxDelayTime', (ctx, p) => {
    const d = make(la.DelayNode, ctx, p, ['maxDelayTime']);

    d.delayTime.value = p.delayTime ?? 0.25;

    return d;
  });
  add('dynamicscompressor', 1, 'threshold knee ratio attack release', (ctx, p) => make(la.DynamicsCompressorNode, ctx, p, [], ['threshold', 'knee', 'ratio', 'attack', 'release']));
  add('convolver', 1, 'file normalize', async (ctx, p) => {
    const node = make(la.ConvolverNode, ctx, p, ['normalize']);

    node.buffer = await fileBuffer('labsound.convolver', p.file);

    return node;
  });
  add('stereopanner', 1, 'pan', (ctx, p) => make(la.StereoPannerNode, ctx, p, [], ['pan']));
  add('waveshaper', 1, 'drive oversample', (ctx, p) => {
    const node = make(la.WaveShaperNode, ctx, p, ['oversample']),
      drive = p.drive ?? 4;

    node.curve = Float32Array.from({ length: 1024 }, (_, i) => Math.tanh(drive * (i / 511.5 - 1)) / Math.tanh(drive));

    return node;
  });
  /* passes its input on: the lab measures every render itself */
  add('analyser', 1, '', ctx => new la.GainNode(ctx));
}
