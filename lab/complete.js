/*
 * complete.js - tab completion for the arguments of the lab shell's
 * directives (see shell.js).
 */
import { kinds, kindName, aliases } from './evolve.js';
import { rawwaves } from './io.js';
import { engines, pitchMethods, onsetMethods } from './analyze.js';

const soundFile = /\.(wav|flac|ogg|aiff?|w64|caf|mp3)$/i;
/* what .read takes: .raw is read only */
const readable = /\.(wav|raw|flac|ogg|aiff?|w64|caf|mp3)$/i;
const jsonFile = /\.json$/i;
const midiFile = /\.midi?$/i;
const bools = ['true', 'false'];

/* keys of features(), the goals of `.breed goal` */
const goals = ['rms', 'peak', 'centroid', 'pitch', 'decay'];
const population = ['size', 'seed', 'depth', 'elite', 'immigrants', 'mutationRate', 'crossoverRate', 'maxNodes'];
const note = ['freq', 'dur', 'hold'];

/* the values of the node parameters that take a word, by kind; 'sound' is a
 * sound file or a wavetable */
const waves = { wave: ['sine', 'saw', 'square', 'buzz'] };
const nodeValues = {
  'sndobj.oscili': waves,
  'sndobj.phoscili': waves,
  'sndobj.syncgrain': waves,
  'sndobj.pvtransp': { mode: ['0', '1'] },
  'sndobj.hilb': { out: ['real', 'imag'] },
  'labsound.oscillator': { type: ['sine', 'square', 'sawtooth', 'triangle', 'fast-sine', 'falling-sawtooth'] },
  'labsound.noise': { type: ['white', 'pink', 'brown'] },
  'labsound.biquadfilter': { type: ['lowpass', 'highpass', 'bandpass', 'lowshelf', 'highshelf', 'peaking', 'notch', 'allpass'] },
  'labsound.waveshaper': { oversample: ['none', '2x', '4x'] },
  'labsound.audiobuffersource': { file: 'sound', loop: bools },
  'labsound.convolver': { file: 'sound', normalize: bools },
  'stk.fileloop': { file: 'sound' },
  'stk.filewvin': { file: 'sound' },
  'stk.granulate': { file: 'sound' }
};

/* `dir/na` -> the matching files and subdirectories of dir, subdirectories
 * with a trailing slash; dot files only after a typed dot */
function paths(os, word, filter) {
  if(!os) return [];

  const dir = word.slice(0, word.lastIndexOf('/') + 1);
  const base = word.slice(dir.length);
  const [names, err] = os.readdir(dir || '.');

  if(err) return [];

  const out = [];

  for(const name of names) {
    if(name == '.' || name == '..' || !name.startsWith(base) || (name[0] == '.' && base[0] != '.')) continue;

    const [st, e] = os.stat(dir + name);

    if(!e && (st.mode & os.S_IFMT) == os.S_IFDIR) out.push(dir + name + '/');
    else if(filter.test(name)) out.push(dir + name);
  }

  return out;
}

/* what .read and file= take: a path, or one of STK's wavetables by bare name */
const sounds = (os, word) => [...paths(os, word, readable), ...(word.includes('/') ? [] : paths(os, rawwaves + word, readable).map(p => p.slice(rawwaves.length)))];

/* candidates for the word being typed.
 *
 *   object    shell  from createShell()
 *   object    os     the 'os' module, for file names
 *   string    cmd    directive name without the dot
 *   string[]  pos    the positional arguments before the word
 *   string    word   what is typed of it
 *
 *   returns  string[]  whole words, not yet filtered by `word` */
function candidates(shell, os, cmd, pos, word) {
  const { graph, buffers } = shell;
  const n = pos.length;
  const nodes = () => [...graph.keys()];
  const bufs = () => [...buffers.keys()];
  const params = name => Object.keys(kinds.get(graph.get(name)?.k)?.params ?? {});

  /* the node and everything feeding it */
  const tree = (name, seen = new Set()) => {
    if(graph.has(name) && !seen.has(name)) {
      seen.add(name);
      for(const c of graph.get(name).i) tree(c, seen);
    }

    return [...seen];
  };

  /* options of this directive: name to its values, null for free text */
  const options = () => {
    const free = keys => Object.fromEntries(keys.map(k => [k, null]));
    /* the parameters of kind `k`, each with its values */
    const choices = k => {
      const id = kindName(k);
      const values = p => (nodeValues[id]?.[p] == 'sound' ? w => sounds(os, w) : nodeValues[id]?.[p]);

      return Object.fromEntries(Object.entries(kinds.get(id)?.params ?? {}).map(([p, d]) => [p, values(p) ?? d.values ?? null]));
    };

    switch (cmd) {
      case 'node':
        return n >= 2 ? choices(pos[1]) : {};
      case 'set':
        return n >= 1 ? choices(graph.get(pos[0])?.k) : {};
      case 'render':
        return { ...free(note), as: bufs, file: soundFile, play: bools };
      case 'sweep':
        return { ...free(note), steps: null, log: bools, file: soundFile };
      case 'read':
        return free(['as', 'from', 'to', 'dur']);
      case 'resample':
        return { ratio: null, as: bufs, file: soundFile, play: bools };
      case 'play':
        return free([...note, 'device']);
      case 'cut':
        return { ...free(['from', 'to', 'dur']), as: bufs, file: soundFile, play: bools };
      case 'concat':
        return { gap: null, as: bufs, file: soundFile, play: bools };
      case 'mix':
        return { ...free(['gain', 'at']), as: bufs, file: soundFile, play: bools };
      case 'filter':
        return { ...free(['tail', 'freq']), as: bufs, file: soundFile, play: bools };
      case 'write':
        return { bits: ['8', '16', '24', '32', 'float'] };
      case 'notes':
        return { as: null, silence: null, minioi: null };
      case 'record':
        return { ...free(['seconds', 'device']), as: bufs, file: soundFile, play: bools };
      case 'stretch':
        return { ...free(['ratio', 'semitones']), engine: engines, as: bufs, file: soundFile, play: bools };
      case 'pitch':
        return { step: null, method: pitchMethods };
      case 'onsets':
        return { threshold: null, method: onsetMethods, split: bools, as: null };
    }

    if(cmd == 'midi')
      return {
        load: { as: null },
        in: pos[1] && pos[1] != 'stop' ? free(['device', 'voices', 'gain', 'lead']) : {},
        out: pos[1] && pos[1] != 'stop' ? free(['device', 'track']) : {},
        render: { ...free(['track', 'seconds', 'tail']), drums: bools, as: bufs, file: soundFile, play: bools }
      }[pos[0]] ?? {};

    if(cmd != 'breed') return {};

    return {
      new: free(population),
      goal: free([...goals, 'gens', ...note]),
      match: free(['gens', 'freq', 'hold']),
      listen: free(note),
      keep: { as: nodes },
      load: free(['seed'])
    }[pos[0]] ?? {};
  };

  const opts = options();
  const eq = word.indexOf('=');

  if(eq >= 0) {
    const key = word.slice(0, eq);
    const values = opts[key];
    const list = values instanceof RegExp ? paths(os, word.slice(eq + 1), values) : typeof values == 'function' ? values(word.slice(eq + 1)) : values ?? [];

    return list.map(v => `${key}=${v}`);
  }

  const keys = Object.keys(opts).map(k => k + '=');

  /* other spellings only when no kind name starts with the word */
  const kindWords = () => {
    const names = [...kinds.keys()];

    return names.some(k => k.startsWith(word)) ? names : [...new Set(names.flatMap(aliases))];
  };

  switch (cmd) {
    case 'node':
      return n == 0 ? nodes() : n == 1 ? kindWords() : keys;
    case 'connect':
      return nodes().filter(x => !pos.includes(x));
    case 'set':
      return n == 0 ? nodes() : keys;
    case 'drop':
      return n == 0 ? nodes() : [];
    case 'render':
      return n == 0 ? nodes() : keys;
    case 'sweep':
      if(n == 0) return nodes();
      if(n == 1) return [...params(pos[0]), ...tree(pos[0]).flatMap(x => params(x).map(p => `${x}.${p}`))];
      return n >= 4 ? keys : [];
    case 'read':
      return n ? keys : sounds(os, word);
    case 'info':
      /* the same files as .read */
      return n ? [] : candidates(shell, os, 'read', pos, word);
    case 'write':
      if(n == 0) return [...bufs(), ...paths(os, word, soundFile)];
      return n == 1 && buffers.has(pos[0]) ? paths(os, word, soundFile) : [];
    case 'play':
      return n == 0 ? [...new Set([...bufs(), ...nodes()])] : keys;
    case 'record':
      return keys;
    case 'filter':
      if(n == 0) return [...new Set([...bufs(), ...nodes()])];
      return n == 1 && buffers.has(pos[0]) ? [...nodes(), ...keys] : keys;
    case 'save':
    case 'load':
      return n == 0 ? paths(os, word, jsonFile) : [];
    case 'stretch':
    case 'pitch':
    case 'onsets':
    case 'tempo':
    case 'resample':
    case 'notes':
    case 'cut':
      return n == 0 ? bufs() : keys;
    case 'concat':
    case 'mix':
      return n == 0 ? bufs() : [...bufs(), ...keys];
    case 'midi':
      if(n == 0) return ['load', 'render', 'in', 'out', 'write'];
      if(pos[0] == 'write') return n == 1 ? [...shell.songs.keys(), ...paths(os, word, midiFile)] : n == 2 ? paths(os, word, midiFile) : [];
      if(pos[0] == 'out') return n == 1 ? [...shell.songs.keys(), 'stop'] : keys;
      if(pos[0] == 'in') return n == 1 ? [...nodes(), 'stop'] : keys;
      if(pos[0] == 'load') return n == 1 ? paths(os, word, midiFile) : keys;
      if(pos[0] != 'render') return [];

      return n == 1 ? nodes() : n == 2 ? [...shell.songs.keys(), ...keys] : keys;
    case 'breed':
      if(n == 0) return ['new', 'goal', 'match', 'table', 'rate', 'next', 'listen', 'keep', 'save', 'load'];
      if(n == 1 && pos[0] == 'match') return bufs();
      if(n == 1 && (pos[0] == 'save' || pos[0] == 'load')) return paths(os, word, jsonFile);

      if(n == 1 && ['listen', 'rate', 'keep'].includes(pos[0])) {
        const index = [...(shell.pop?.individuals.keys() ?? [])].map(String);

        return pos[0] == 'listen' ? ['all', ...index, ...keys] : [...index, ...keys];
      }

      return keys;
  }

  return [];
}

/* the repl's completer result for `line` with the cursor at `at`; a unique
 * match that ends a word gets a space appended */
export function complete(shell, os, line, at) {
  const words = line.slice(0, at).split(/\s+/);
  const word = words.pop();
  const ctx = Object.create(null);

  /* still typing the directive name */
  if(!words.length) return { tab: [], pos: 0, ctx };

  const cmd = words.shift().replace(/^[\\.]/, '');
  const pos = words.filter(w => w && !/^[A-Za-z_]\w*=/.test(w));
  const tab = candidates(shell, os, cmd, pos, word).filter(c => c.startsWith(word)).sort();

  if(tab.length == 1 && !/[=/]$/.test(tab[0])) tab[0] += ' ';

  return { tab, pos: word.length, ctx };
}
