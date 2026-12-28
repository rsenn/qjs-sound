/*
 * shell.js - directives for the qjsm REPL: build a node graph, sweep a
 * parameter, read and write sound files, breed instruments.
 *
 *   qjsm -i lab/lab.js          then  .help
 *   .node osc saw type=saw      .node amp adsr    .connect saw amp
 *   .sweep amp a 0.001 0.5 6 log file=out.wav
 *   .breed new size=12   .breed goal centroid=2500   .breed listen all
 *
 * The graph is a table of named spec nodes ({ k, p, i }, see evolve.js),
 * so every registered kind (osc, biquad, stk.*, sndobj.*, labsound.*) works,
 * and a bred instrument can be kept into the table with `.breed keep`.
 * `createShell()` returns { run(line), commands }; `attach()` wires the
 * commands into the `repl` module as `.name` directives.
 */
import { kinds, kindName, buildSpec, renderNote, renderSpec, prerender, describe, features, fitnessGoal, fitnessMatch, makeRng, Population, gene } from './evolve.js';
import { config } from './graph.js';
import { range, sweep, table, concat } from './sweep.js';
import { readSound, writeSound, soundInfo, resample } from './io.js';
import { cut, concat as join, mix } from './edit.js';
import { complete } from './complete.js';
import { paint, helpText } from './color.js';
import { stretch, pitchTrack, onsets, tempo, transcribe } from './analyze.js';
import { loadSong, renderSong, songOfNotes, saveSong } from './midi.js';
import { listDevices, record, playOn } from './record.js';
import { midiInputs, openInput, midiOutputs, openOutput, sendEvents, keyboard } from './live.js';

/* "12" -> 12, "true" -> true, "a,b" stays text */
const value = s => (/^-?(\d+\.?\d*|\.\d+)(e[+-]?\d+)?$/i.test(s) ? +s : s == 'true' ? true : s == 'false' ? false : s);

/* split words into positional ones and key=value options */
function parse(words) {
  const pos = [];
  const opt = {};

  for(const w of words) {
    const m = /^([A-Za-z_]\w*)=(.*)$/.exec(w);

    if(m) opt[m[1]] = value(m[2]);
    else pos.push(w);
  }

  return { pos, opt };
}

/* words of a line; quotes group, as the repl module does */
function words(line) {
  const out = [];

  for(const m of line.matchAll(/'([^']*)'|"([^"]*)"|(\S+)/g)) out.push(m[1] ?? m[2] ?? m[3]);

  return out;
}

const num = (v, what) => {
  if(typeof v != 'number') throw new Error(`${what} must be a number, got '${v}'`);

  return v;
};

/* the shell state and its commands.
 *
 *   function  deps.playBuffer  (Float32Array) plays samples, optional
 *   function  deps.play        (node, { lead }) streams a graph node and
 *                              returns { stop() }, optional
 *   function  deps.log         output, default console.log (async output
 *                              redraws the repl prompt, see attach())
 *   boolean   deps.color       color the output with ANSI escapes
 *
 *   returns  { run(line), commands, graph, buffers } */
export function createShell({ playBuffer, play, log: print = console.log, color = false } = {}) {
  const write = color ? s => print(String(s).split('\n').map(paint).join('\n')) : print;

  /* ui.repl: set by attach(); ui.sync: true while a directive's synchronous part runs */
  const ui = { repl: null, sync: false };

  /* print a line; output that arrives after the repl drew its prompt
   * removes the prompt first and draws it again after */
  const log = s => {
    const { repl } = ui;

    if(ui.sync || !repl || repl.piped) return write(s);

    repl.readlineRemovePrompt();
    write(s);
    repl.readlinePrintPrompt();
  };

  const graph = new Map(); /* name -> { k, p, i: [names] } */
  const buffers = new Map(); /* name -> Float32Array */
  const songs = new Map(); /* name -> loadSong() result */
  let song = null; /* name of the song loaded last */
  let pop = null;
  let last = null; /* name of the buffer the last render made */

  const need = (map, name, what) => {
    if(!map.has(name)) throw new Error(`no ${what} '${name}'`);

    return map.get(name);
  };

  /* the table's tree below `name` as a spec; `over` replaces one param */
  const toSpec = (name, over, seen = new Set()) => {
    const d = need(graph, name, 'node');

    if(seen.has(name)) throw new Error(`cycle through '${name}'`);

    seen.add(name);

    const spec = gene(d.k, over?.name == name ? { ...d.p, [over.param]: over.value } : d.p, ...d.i.map(c => toSpec(c, over, new Set(seen))));

    return spec;
  };

  /* copy a spec into the table: root is `name`, children `name.0`, `name.1` */
  const keepSpec = (spec, name) => {
    graph.set(name, { k: spec.k, p: { ...spec.p }, i: spec.i.map((c, j) => keepSpec(c, `${name}.${j}`)) });

    return name;
  };

  const store = (name, pcm) => {
    buffers.set(name, pcm);
    last = name;
  };

  const noteOpts = opt => ({ freq: opt.freq ?? 220, dur: opt.dur ?? 1, hold: opt.hold });

  const show = (name, indent = '') => {
    const d = graph.get(name);

    log(`${indent}${name}: ${d.k} ${JSON.stringify(d.p)}`);
    for(const c of d.i) show(c, indent + '  ');
  };

  const report = (name, pcm) => {
    const f = features(pcm);

    log(`${name}: ${(pcm.length / config.sr).toFixed(2)} s, rms ${f.rms.toFixed(3)}, peak ${f.peak.toFixed(3)}, centroid ${Math.round(f.centroid)} Hz, pitch ${Math.round(f.pitch)} Hz, decay ${f.decay.toFixed(2)} s`);
  };

  /* the buffer a directive works on, default the last one made */
  const source = (name = last) => {
    if(name === null) throw new Error('no buffer: .read or .render first');

    return [name, need(buffers, name, 'buffer')];
  };

  const popOf = () => {
    if(!pop) throw new Error('no population: .breed new first');

    return pop;
  };

  /* at a listening level: the peak at most 0.5 */
  const limited = pcm => {
    let peak = 0;

    for(const v of pcm) peak = Math.max(peak, Math.abs(v));

    return peak > 0.5 ? pcm.map(v => (v * 0.5) / peak) : pcm;
  };

  const playing = new Set(); /* { stop() } of the sounds still running */
  let stops = 0; /* counts .stop, so a loop of sounds ends */

  /* remember a sound until `done` resolves */
  const track = (handle, done) => {
    if(!handle?.stop) return;

    playing.add(handle);
    done?.then(() => playing.delete(handle));
  };

  const listen = pcm => {
    if(!playBuffer) throw new Error('no audio output in this shell');

    const done = playBuffer(limited(pcm));

    track(done, done);

    return done;
  };

  /* breed subcommands: \breed SUB ... */
  const breed = {
    new(pos, opt) {
      const { seed, ...rest } = opt;

      pop = new Population({ ...rest, rng: makeRng(seed ?? Date.now()) });
      log(`population of ${pop.size}, generation 0`);
      log(pop.table());
    },
    table() {
      log(`generation ${popOf().generation}`);
      log(pop.table());
    },
    rate([i, score]) {
      popOf().rate(num(+i, 'index'), num(+score, 'score'));
    },
    next() {
      popOf().next();
      log(`generation ${pop.generation}`);
      log(pop.table());
    },
    goal(pos, opt) {
      const { gens = 10, freq, dur, hold, ...goal } = opt;

      if(!Object.keys(goal).length) throw new Error('give a goal, e.g. centroid=2500 decay=0.4');

      popOf();
      return pop.run(fitnessGoal(goal, noteOpts({ freq, dur: dur ?? 1, hold })), gens, (p, g) => log(`gen ${g}  best ${p.best().fitness.toFixed(3)}  ${describe(p.best().spec)}`));
    },
    match([name], opt) {
      const { gens = 10, freq, hold } = opt;
      const target = need(buffers, name, 'buffer');

      popOf();
      return pop.run(fitnessMatch(target, { freq: freq ?? 220, hold }), gens, (p, g) => log(`gen ${g}  best ${p.best().fitness.toFixed(3)}  ${describe(p.best().spec)}`));
    },
    listen([which = 'all'], opt) {
      const list = which == 'all' ? [...popOf().individuals.keys()] : [num(+which, 'index')];

      popOf();

      const run = stops;

      (async () => {
        for(const i of list) {
          if(run != stops) break;

          const pcm = renderNote(pop.individuals[i].spec, noteOpts({ ...opt, dur: opt.dur ?? 1.2 }));

          log(`${i}: ${describe(pop.individuals[i].spec)}`);
          await listen(pcm);
        }
      })().catch(e => log(`error: ${e.message}`));
    },
    keep([i], opt) {
      const name = opt.as ?? 'bred';

      keepSpec(popOf().individuals[num(+i, 'index')].spec, name);
      log(`kept as '${name}', see .nodes`);
    },
    save([file]) {
      return import('fs').then(({ default: fs }) => fs.writeFileSync(file, JSON.stringify(popOf().individuals.map(x => x.spec), null, 1)));
    },
    load([file], opt) {
      return import('fs').then(({ default: fs }) => {
        const seeds = JSON.parse(fs.readFileSync(file, 'utf8'));

        pop = new Population({ size: seeds.length, seeds, rng: makeRng(opt.seed ?? Date.now()) });
        log(`loaded ${seeds.length} individuals`);
      });
    }
  };

  let live = null; /* { input, player } of the running `.midi in` */

  const unplug = () => {
    live?.player.stop();
    live?.input.close();
    live = null;
  };

  let sending = null; /* the player of the running `.midi out` */

  const silence = () => {
    sending?.stop();
    sending = null;
  };

  const ports = async list => {
    for(const d of await list()) log(`${String(d.index).padStart(2)}  ${d.api}  ${d.name}${d.isDefault ? ' *' : ''}`);
  };

  /* a graph spec with `pcm` fed into every effect that has no input; `fed`
   * counts them */
  const fed = (spec, pcm, count) => {
    if(!spec.i.length && kinds.get(spec.k).arity) {
      count.fed++;

      return { ...spec, i: [{ k: 'pcm', p: {}, i: [], pcm }] };
    }

    return { ...spec, i: spec.i.map(c => fed(c, pcm, count)) };
  };

  /* the node table as parsed from a .save file; every node is checked before
   * the table is replaced */
  const restore = nodes => {
    if(!nodes || typeof nodes != 'object') throw new Error('not a graph file, no "nodes" object');

    const table = new Map(Object.entries(nodes).map(([n, d]) => [n, { k: kindName(d?.k), p: { ...d?.p }, i: [...(d?.i ?? [])] }]));
    const done = new Set();

    const check = (name, seen) => {
      const d = table.get(name);

      if(!d) throw new Error(`no node '${name}' in the file`);
      if(!d.k) throw new Error(`node '${name}': unknown kind '${nodes[name]?.k}'`);
      if(seen.has(name)) throw new Error(`cycle through '${name}'`);
      if(done.has(name)) return;

      for(const c of d.i) check(c, new Set(seen).add(name));
      done.add(name);
    };

    for(const name of table.keys()) check(name, new Set());

    graph.clear();
    for(const [n, d] of table) graph.set(n, d);
  };

  /* midi subcommands: .midi SUB ... */
  const midi = {
    async in([node], opt) {
      if(!node) return ports(midiInputs);

      if(node == 'stop' && !graph.has(node)) return unplug();

      if(!play) throw new Error('no audio output in this shell');

      const spec = toSpec(node);

      /* a kind without a live form fails here, before the input is opened */
      buildSpec(spec);
      unplug();

      const { device, voices, gain, lead = 0.1 } = opt;
      const input = await openInput(device);

      try {
        live = { input, player: play(keyboard(() => buildSpec(spec), input, { voices, gain }), { lead }) };
      } catch(e) {
        input.close();
        throw e;
      }

      log(`${node} plays from ${input.name}, .midi in stop ends it`);
    },
    async out([name], opt) {
      if(!name) return ports(midiOutputs);
      if(name == 'stop' && !songs.has(name)) return silence();

      const s = need(songs, name, 'song');
      const { device, track } = opt;

      if(track !== undefined && !s.tracks[track]) throw new Error(`no track ${track}, the file has 0 .. ${s.tracks.length - 1}`);

      const events = (track === undefined ? s.tracks : [s.tracks[track]]).flatMap(t => t.events);

      if(!events.length) throw new Error('nothing to send');

      silence();

      const output = await openOutput(device);

      log(`${name} plays on ${output.name}, .midi out stop ends it`);
      sending = await sendEvents(events, output);
    },
    async write(pos) {
      const [name, file] = pos.length > 1 ? pos : [song, pos[0]];

      if(!file) throw new Error('usage: .midi write [SONG] FILE');
      if(name === null) throw new Error('no song: .midi load or .notes first');

      const r = await saveSong(file, need(songs, name, 'song'));

      log(`${r.file}: ${r.tracks} track${r.tracks > 1 ? 's' : ''}, ${r.bytes} bytes`);
    },
    async load([file], opt) {
      if(!file) throw new Error('usage: .midi load FILE [as=NAME]');

      const s = await loadSong(file);
      const name = opt.as ?? 'song';

      songs.set(name, s);
      song = name;
      log(`${name}: ${file}, ${s.length.toFixed(2)} s, ${Math.round(s.bpm)} BPM`);

      s.tracks.forEach((t, i) => {
        if(!t.notes.length) return;

        const channels = [...new Set(t.notes.map(n => n.ch + 1))].join(',');

        log(`  track ${i}: ${t.notes.length} notes, channel ${channels}  ${t.name}`.trimEnd());
      });

      for(const w of s.warnings) log(`  warning: ${w}`);
    },
    async render([node, name = song], opt) {
      if(!node) throw new Error('usage: .midi render NODE [SONG]');
      if(name === null) throw new Error('no song: .midi load first');

      const spec = toSpec(node);
      const { track, seconds, tail, drums, as = 'midi' } = opt;
      const r = await renderSong(need(songs, name, 'song'), o => renderSpec(spec, o), { track, seconds, tail, drums });

      store(as, r.pcm);
      log(`${r.notes} notes${r.scaled < 1 ? `, level scaled by ${r.scaled.toFixed(2)} to avoid clipping` : ''}`);
      report(as, r.pcm);

      if(opt.file) log((await writeSound(opt.file, r.pcm)).file);
      if(opt.play) listen(r.pcm);
    }
  };

  /* a new buffer from an edit: store it, then what file= and play= ask */
  const keep = async (name, pcm, opt) => {
    store(name, pcm);
    report(name, pcm);

    if(opt.file) log((await writeSound(opt.file, pcm)).file);
    if(opt.play) listen(pcm);
  };

  const commands = {
    node: {
      help: 'NAME KIND [k=v ...]  define a graph node, .kinds lists kinds',
      run([name, kind], opt) {
        if(!name || !kind) throw new Error('usage: .node NAME KIND [k=v ...]');
        const k = kindName(kind);

        if(!k) throw new Error(`unknown kind '${kind}', see .kinds`);

        const old = graph.get(name);

        graph.set(name, { k, p: opt, i: old?.i ?? [] });
        buildSpec(toSpec(name));
      }
    },
    kinds: {
      help: 'list node kinds with their parameters',
      run() {
        const width = Math.max(...[...kinds.keys()].map(n => n.length));
        const classes = Math.max(...[...kinds.values()].map(k => (k.cls ?? '').length));

        for(const [n, k] of kinds) log(`${n.padEnd(width)}  ${(k.cls ?? '').padEnd(classes)}  ${['source', 'effect', 'combiner'][k.arity].padEnd(8)}  ${Object.keys(k.params).join(' ')}`.trimEnd());
      }
    },
    connect: {
      help: 'A B [C ...]  feed A into B, B into C',
      run(names) {
        if(names.length < 2) throw new Error('usage: .connect A B [C ...]');

        for(const n of names) need(graph, n, 'node');

        for(let j = 0; j + 1 < names.length; j++) {
          const to = graph.get(names[j + 1]);

          if(!to.i.includes(names[j])) to.i.push(names[j]);
        }

        toSpec(names[names.length - 1]);
      }
    },
    set: {
      help: 'NAME k=v ...  change parameters of a node',
      run([name], opt) {
        Object.assign(need(graph, name, 'node').p, opt);
      }
    },
    drop: {
      help: 'NAME  remove a node (and its connections)',
      run([name]) {
        need(graph, name, 'node');
        graph.delete(name);

        for(const d of graph.values()) d.i = d.i.filter(c => c != name);
      }
    },
    nodes: {
      help: 'print the graph, roots first',
      run() {
        const child = new Set([...graph.values()].flatMap(d => d.i));

        for(const n of graph.keys()) if(!child.has(n)) show(n);
      }
    },
    render: {
      help: 'NAME [freq=220 dur=1 hold=] [as=BUF] [file=PATH] [play=true]  one note, measured',
      async run([name], opt) {
        const pcm = await renderSpec(toSpec(name), noteOpts(opt));

        store(opt.as ?? 'out', pcm);
        report(opt.as ?? 'out', pcm);

        if(opt.file) log((await writeSound(opt.file, pcm)).file);
        if(opt.play) listen(pcm);
      }
    },
    sweep: {
      help: 'ROOT [NODE.]PARAM FROM TO [STEPS|steps=9] [log=true] [freq dur hold] [file=PATH]  one note per value',
      async run([name, target, from, to, count], opt) {
        const { steps = count === undefined ? 9 : +count, log: geo = false, file, ...note } = opt;
        /* NODE may hold dots itself: bred.0.freq */
        const dot = target?.lastIndexOf('.') ?? -1;
        const [node, param] = dot < 0 ? [name, target] : [target.slice(0, dot), target.slice(dot + 1)];

        need(graph, name, 'node');

        if(!param || to === undefined) throw new Error('usage: .sweep ROOT [NODE.]PARAM FROM TO [STEPS]');

        need(graph, node, 'node');

        const values = range(num(value(from), 'FROM'), num(value(to), 'TO'), steps, geo);
        const options = { dur: 0.5, ...note };
        const specs = [];

        for(const v of values) specs.push(await prerender(toSpec(name, { name: node, param, value: v }), options));

        const rows = sweep(v => specs[values.indexOf(v)], values, options);

        log(table(rows, param));
        store('sweep', concat(rows));

        if(file) log((await writeSound(file, buffers.get('sweep'))).file);
      }
    },
    info: {
      help: 'FILE  format, channels, rate and length of a sound file',
      async run([file]) {
        if(!file) throw new Error('usage: .info FILE');

        const i = await soundInfo(file);

        log(`${i.file}: ${i.format} ${i.encoding}, ${i.channels} ch, ${i.rate} Hz, ${i.frames} frames, ${i.seconds.toFixed(2)} s`);
      }
    },
    read: {
      help: 'FILE [as=BUF] [from=SEC] [to=SEC|dur=SEC]  load a sound file, or a part of it, as mono',
      async run([file], opt) {
        const { from, to, dur = opt.seconds } = opt;
        const { data, channels, seconds } = await readSound(file, { from, to, dur });
        const name = opt.as ?? 'in';
        const part = from === undefined && to === undefined && dur === undefined ? '' : ` ${(data.length / config.sr).toFixed(2)} s from ${from ?? 0} s of`;

        store(name, data);
        log(`${name}: ${file},${part} ${channels} ch, ${seconds.toFixed(2)} s, resampled to ${config.sr} Hz`);
      }
    },
    resample: {
      help: '[BUF] ratio=N [as=resample] [file=PATH] [play=true]  change speed like a tape: ratio=2 is twice as long, an octave down',
      async run([name], opt) {
        const [, data] = source(name);
        const { ratio, as = 'resample' } = opt;

        /* libsamplerate's limits */
        if(!(ratio >= 1 / 256 && ratio <= 256)) throw new Error(`give ratio=N from 1/256 to 256, got '${ratio}'`);

        const pcm = await resample(data, 1, ratio);

        store(as, pcm);
        report(as, pcm);

        if(opt.file) log((await writeSound(opt.file, pcm)).file);
        if(opt.play) listen(pcm);
      }
    },
    devices: {
      help: 'list the audio devices, * marks the default',
      async run() {
        for(const d of await listDevices()) {
          const mark = `${d.defaultIn ? ' *in' : ''}${d.defaultOut ? ' *out' : ''}`;

          log(`${String(d.index).padStart(2)}  in ${String(d.inputs).padStart(3)}  out ${String(d.outputs).padStart(3)}  ${String(d.rate).padStart(6)} Hz  ${d.api}  ${d.name}${mark}`);
        }
      }
    },
    record: {
      help: '[seconds=5] [device=N|NAME] [as=rec] [file=PATH] [play=true]  record an input as mono',
      async run(pos, opt) {
        if(pos.length) throw new Error('usage: .record [seconds=N] [device=N|NAME] [as=BUF]');

        const { seconds = 5, device, as = 'rec' } = opt;
        const r = await record({ seconds, device, started: name => log(`recording ${seconds} s from ${name} ...`) });

        store(as, r.data);
        report(as, r.data);
        if(r.overflows) log(`${r.overflows} input overflows, samples were lost`);

        if(opt.file) log((await writeSound(opt.file, r.data)).file);
        if(opt.play) listen(r.data);
      }
    },
    cut: {
      help: '[BUF] [from=SEC] [to=SEC|dur=SEC] [as=cut] [file=PATH] [play=true]  take a part of a buffer',
      async run([name], opt) {
        const [, pcm] = source(name);
        const { from, to, dur, as = 'cut' } = opt;

        if(from === undefined && to === undefined && dur === undefined) throw new Error('usage: .cut [BUF] from=SEC to=SEC|dur=SEC');

        await keep(as, cut(pcm, { from, to, dur }), opt);
      }
    },
    concat: {
      help: 'BUF BUF ... [gap=SEC] [as=concat] [file=PATH] [play=true]  join buffers end to end',
      async run(names, opt) {
        if(names.length < 2) throw new Error('usage: .concat BUF BUF ... [gap=SEC]');

        const list = names.map(n => need(buffers, n, 'buffer'));

        await keep(opt.as ?? 'concat', join(list, { gap: opt.gap }), opt);
      }
    },
    mix: {
      help: 'BUF ... [gain=1,0.5] [at=0,SEC] [as=mix] [file=PATH] [play=true]  layer buffers',
      async run(names, opt) {
        if(!names.length) throw new Error('usage: .mix BUF ... [gain=N,N] [at=SEC,SEC]');

        const list = names.map(n => need(buffers, n, 'buffer'));

        await keep(opt.as ?? 'mix', mix(list, { gain: opt.gain, at: opt.at }), opt);
      }
    },
    filter: {
      help: '[BUF] NODE [tail=SEC] [freq=220] [as=filter] [file=PATH] [play=true]  run a buffer through an effect',
      async run(a, opt) {
        if(!a.length || a.length > 2) throw new Error('usage: .filter [BUF] NODE [tail=SEC]');

        const node = a[a.length - 1];
        const [, pcm] = source(a.length > 1 ? a[0] : undefined);
        const { freq = 220, tail = 0, as = 'filter' } = opt;

        if(!(num(tail, 'tail') >= 0)) throw new Error(`tail must not be negative, got ${tail}`);

        const count = { fed: 0 };
        const spec = fed(toSpec(node), pcm, count);

        if(!count.fed) throw new Error(`'${node}' has no effect with a free input for the buffer`);

        const hold = pcm.length / config.sr;
        const out = await renderSpec(spec, { freq, dur: hold + tail, hold });

        await keep(as, out.slice(0, pcm.length + Math.round(tail * config.sr)), opt);
      }
    },
    stop: {
      help: 'silence .play, .midi in and .midi out',
      run() {
        const n = playing.size + (live ? 1 : 0) + (sending ? 1 : 0);

        stops++;
        for(const p of playing) p.stop();
        playing.clear();
        unplug();
        silence();

        log(n ? `stopped ${n}` : 'nothing is playing');
      }
    },
    save: {
      help: 'FILE  write the node graph as JSON',
      async run([file]) {
        if(!file) throw new Error('usage: .save FILE');

        const { default: fs } = await import('fs');

        fs.writeFileSync(file, JSON.stringify({ nodes: Object.fromEntries(graph) }, null, 1) + '\n');
        log(`${file}: ${graph.size} nodes`);
      }
    },
    load: {
      help: 'FILE  replace the node graph with a saved one',
      async run([file]) {
        if(!file) throw new Error('usage: .load FILE');

        const { default: fs } = await import('fs');

        restore(JSON.parse(fs.readFileSync(file, 'utf8')).nodes);
        log(`${file}: ${graph.size} nodes`);
      }
    },
    write: {
      help: '[BUF] FILE [bits=8|16|24|32|float]  write a buffer (default the last one) as wav, flac, ogg, ...',
      async run(a, opt) {
        const [name, file] = a.length > 1 ? a : [last, a[0]];

        if(!file) throw new Error('usage: .write [BUF] FILE [bits=N]');

        const r = await writeSound(file, need(buffers, name, 'buffer'), { bits: opt.bits });

        log(`${r.file}: ${r.seconds.toFixed(2)} s${r.clipped ? `, ${r.clipped} samples clipped at full scale` : ''}`);
      }
    },
    buffers: {
      help: 'list the sound buffers',
      run() {
        for(const [n, b] of buffers) log(`${n.padEnd(10)} ${(b.length / config.sr).toFixed(2)} s`);
      }
    },
    play: {
      help: 'BUF|NODE [freq dur hold] [device=N|NAME]  play a buffer, or one rendered note of a node',
      async run([name], opt) {
        const pcm = buffers.get(name) ?? (await renderSpec(toSpec(name), noteOpts(opt)));

        /* neither path is waited for: the prompt does not wait for the sound */
        if(opt.device === undefined) return void listen(pcm);

        const player = await playOn(limited(pcm), { device: opt.device });
        const { device } = player;

        track(player, player.done);

        log(`${name} plays on ${device}`);
      }
    },
    stretch: {
      help: '[BUF] [ratio=1] [semitones=0] [engine=] [as=stretch] [file=PATH] [play=true]  change length and pitch',
      async run([name], opt) {
        const [, pcm] = source(name);
        const { ratio, semitones, engine, as = 'stretch' } = opt;
        const out = await stretch(pcm, { ratio, semitones, engine });

        store(as, out);
        report(as, out);

        if(opt.file) log((await writeSound(opt.file, out)).file);
        if(opt.play) listen(out);
      }
    },
    pitch: {
      help: '[BUF] [step=SECONDS] [method=yinfft]  pitch over time',
      async run([name], opt) {
        const [buf, pcm] = source(name);
        const r = await pitchTrack(pcm, opt);
        const names = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
        /* 440 -> 'A4 +0' */
        const note = hz => {
          if(!hz) return '-';

          const midi = 69 + 12 * Math.log2(hz / 440);
          const n = Math.round(midi);
          const cents = Math.round((midi - n) * 100);

          return `${names[((n % 12) + 12) % 12]}${Math.floor(n / 12) - 1} ${cents < 0 ? '' : '+'}${cents}`;
        };

        for(const { time, hz } of r.rows) log(`${time.toFixed(2).padStart(8)} s  ${(hz ? hz.toFixed(1) : '').padStart(8)}  ${note(hz)}`);
        log(r.hz ? `${buf}: median ${r.hz.toFixed(1)} Hz, ${note(r.hz)}` : `${buf}: no pitch found`);
      }
    },
    onsets: {
      help: '[BUF] [method=default] [threshold=] [split=true] [as=hit]  find hits, split=true cuts them out',
      async run([name], opt) {
        const [buf, pcm] = source(name);
        const times = await onsets(pcm, opt);
        const prefix = opt.as ?? 'hit';

        log(`${buf}: ${times.length} onsets${times.length ? ' at ' + times.map(t => t.toFixed(3)).join(' ') + ' s' : ''}`);

        if(!opt.split || !times.length) return;

        times.forEach((t, i) => store(prefix + i, pcm.slice(Math.round(t * config.sr), i + 1 < times.length ? Math.round(times[i + 1] * config.sr) : pcm.length)));
        log(`buffers ${prefix}0 .. ${prefix}${times.length - 1}`);
      }
    },
    tempo: {
      help: '[BUF]  beats per minute and beat times',
      async run([name]) {
        const [buf, pcm] = source(name);
        const r = await tempo(pcm);

        if(!r.bpm) return log(`${buf}: no steady tempo found`);

        log(`${buf}: ${r.bpm.toFixed(1)} BPM, ${r.beats.length} beats${r.beats.length ? ' at ' + r.beats.map(t => t.toFixed(2)).join(' ') + ' s' : ''}`);
      }
    },
    notes: {
      help: '[BUF] [as=notes] [silence=DB] [minioi=MS]  transcribe a one-line melody into a song for .midi',
      async run([name], opt) {
        const [buf, pcm] = source(name);
        const { silence, minioi, as = 'notes' } = opt;
        const found = await transcribe(pcm, { silence, minioi });

        if(!found.length) return log(`${buf}: no notes found`);

        const names = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];

        songs.set(as, songOfNotes(buf, found));
        song = as;

        for(const n of found) log(`  ${n.start.toFixed(2)} s  ${names[n.note % 12]}${Math.floor(n.note / 12) - 1}  ${n.dur.toFixed(2)} s  vel ${n.vel}`);

        log(`${as}: ${found.length} notes from ${buf}`);
      }
    },
    midi: {
      help: [
        'load FILE [as=NAME]  read a MIDI file as a song',
        'render NODE [SONG] [track=N] [seconds=SEC] [tail=SEC] [drums=true] [as=BUF] [file=PATH] [play=true]  play a song on a node into a buffer',
        'in [NODE|stop] [device=N] [voices=N] [gain=N] [lead=SEC]  play a node from a keyboard, no NODE lists the inputs',
        'out [SONG|stop] [device=N] [track=N]  send a song to a MIDI port, no SONG lists the outputs',
        'write [SONG] FILE  save a song'
      ],
      run([sub, ...pos], opt) {
        if(!midi[sub]) throw new Error(`usage: .midi ${Object.keys(midi).join('|')}`);

        return midi[sub](pos, opt);
      }
    },
    breed: {
      help: [
        'new [size=N] [seed=N] [depth=N]  start a population of random instruments',
        'goal k=v ... [gens=10]  evolve towards measures, e.g. centroid=2500 decay=0.4',
        'match BUF [gens=10] [freq=HZ]  evolve towards the sound of a buffer',
        'table|next  show the population, or breed the next generation',
        'rate INDEX SCORE  score an instrument',
        'listen [all|INDEX] [freq=HZ] [dur=SEC]  play them',
        'keep INDEX [as=bred]  copy one into the node graph',
        'save|load FILE  the population as JSON'
      ],
      run([sub, ...pos], opt) {
        if(!breed[sub]) throw new Error(`usage: .breed ${Object.keys(breed).join('|')}`);

        return breed[sub](pos, opt);
      }
    }
  };

  /* run one line "name args..." (a leading . or backslash is optional) */
  async function run(line) {
    const [cmd, ...rest] = words(line.replace(/^\s*[\\.]/, ''));

    if(!cmd || cmd.startsWith('#')) return;

    if(!commands[cmd]) throw new Error(`unknown directive '${cmd}'`);

    const { pos, opt } = parse(rest);

    await commands[cmd].run(pos, opt);
  }

  return { run, commands, graph, buffers, songs, ui, log, color, get pop() { return pop; } };
}

/* wire the commands into the repl module once qjsm has made `repl`, which
 * it does after the start-up script ends */
export function attach(shell, timer = globalThis.setTimeout, os) {
  const install = repl => {
    shell.ui.repl = repl;
    repl.ps1 = 'lab> ';

    for(const [name, c] of Object.entries(shell.commands)) {
      repl.directives[name] = [
        (...args) => {
          const fail = e => shell.log(`error: ${e.message ?? e}`);
          let result;

          /* the synchronous part prints before the repl draws its prompt; a throw must
           * not escape into the repl, and a rejection is shown after it */
          shell.ui.sync = true;

          try {
            result = shell.commands[name].run(...argsFor(args));
          } catch(e) {
            return fail(e);
          } finally {
            shell.ui.sync = false;
          }

          Promise.resolve(result).catch(fail);
        },
        [c.help].flat().join('; '),
        (line, pos) => complete(shell, os, line, pos),
        '.'
      ];
    }

    styleHelp(repl);
    ghostOnTab(repl);
  };

  /* Tab takes the grey text after the cursor, else it completes; the repl's
   * key table follows a later override of the method */
  const ghostOnTab = repl => {
    const { completion } = repl;

    if(!completion) return;

    repl.completion = function() {
      if(!this.acceptGhost()) completion.call(this);
    };
  };

  /* replace repl.help() (.h .help .?): grouped, the repl's own directives
   * taken from the text it prints itself */
  const styleHelp = repl => {
    const { help, printStatus } = repl;

    if(!shell.color || !help) return;

    repl.help = function() {
      let plain = '';

      this.printStatus = s => (plain = String(s));
      help.call(this);
      this.printStatus = printStatus;

      const builtins = [...plain.matchAll(/^(\.\S+(?: \S+)?) {2,}(\*?.*)$/gm)].map(m => [m[1], m[2]]).filter(([n]) => !shell.commands[n.slice(1).split(' ')[0]]);

      this.printStatus(helpText(shell.commands, builtins, this.columns || 80));
    };
  };

  /* the repl hands the words over; split them as run() does */
  const argsFor = args => {
    const { pos, opt } = parse(args);

    return [pos, opt];
  };

  /* fallback for a repl module without isDirectiveLine(): directives start with
   * '.' as well as '\': ".node o osc" works like "\node o osc".
   * a '.' line is a directive when a letter follows and no multi-line input is open */
  const dot = (s, repl) => s[0] == '.' && /^[A-Za-z]/.test(s[1] ?? '') && !repl.mexpr;

  const dotted = repl => {
    const { extractDirective, getCompletions } = repl;

    repl.extractDirective = function(a) {
      return extractDirective.call(this, dot(a, this) ? '\\' + a.slice(1) : a);
    };

    repl.getCompletions = function(line, pos) {
      return getCompletions.call(this, dot(line, this) ? '\\' + line.slice(1) : line, pos);
    };
  };

  const poll = () => (globalThis.repl?.directives ? (globalThis.repl.isDirectiveLine || dotted(globalThis.repl), install(globalThis.repl)) : timer(poll, 50));

  poll();
}
