/*
 * shell-test.js - the lab shell's directives: build a graph, sweep a
 * parameter, write and read a sound file, breed (offline, no device).
 *
 *   QUICKJS_MODULE_PATH=build/<triplet> qjsm tests/lab/shell-test.js
 */
import process from 'process';
import * as os from 'os';
import { rmSync, writeFileSync } from 'fs';
import { loadModules } from '../../lab/adapters.js';
import { registerModules, kinds } from '../../lab/evolve.js';
import { createShell, attach } from '../../lab/shell.js';
import { paint, helpText, groups } from '../../lab/color.js';
import { config, render } from '../../lab/graph.js';
import { writeSound } from '../../lab/io.js';
import { sendEvents } from '../../lab/live.js';
import { playOn } from '../../lab/record.js';
import { osc } from '../../lab/blocks.js';
import { keyboard } from '../../lab/live.js';
import { complete } from '../../lab/complete.js';
import { fromTracks, write } from '../../lib/smf.js';

let failed = 0;

function check(name, ok, info = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`);
  if(!ok) failed++;
}

registerModules(await loadModules());

const out = [];
const sh = createShell({ log: s => out.push(s) });
const wav = `/tmp/lab-shell-test-${process.pid}.wav`;

await sh.run('.node o osc type=saw');
await sh.run('.node f biquad type=lowpass freq=800');
await sh.run('.node env adsr');
await sh.run('.connect o f env');
check('graph has three nodes', sh.graph.size == 3 && sh.graph.get('env').i[0] == 'f');

await sh.run('.render env freq=220 dur=0.5 as=a');
check('render stores a buffer', sh.buffers.get('a')?.length >= config.sr * 0.5 - config.block);
check('render pitch is 220', /pitch 2(1\d|2\d) Hz/.test(out.at(-1)), out.at(-1));

/* a lowpass moves the centroid: the higher the cutoff, the brighter */
out.length = 0;
await sh.run('.sweep env f.freq 200 8000 4 log=true');
const rows = out.at(-1).split('\n').slice(1).map(l => l.trim().split(/\s+/).map(Number));
check('sweep prints 4 rows', rows.length == 4, out.at(-1));
check('centroid rises with the cutoff', rows[3][3] > rows[0][3], `${rows[0][3]} -> ${rows[3][3]}`);
check('sweep left the node alone', sh.graph.get('f').p.freq == 800);

/* a file round trip */
try {
  await sh.run(`.write a ${wav}`);
  await sh.run(`.read ${wav} as=b`);
  check('file round trip keeps the length', Math.abs(sh.buffers.get('b').length - sh.buffers.get('a').length) <= 2);
} catch(e) {
  check('file round trip', false, e.message);
} finally {
  rmSync(wav, { force: true });
}

/* STK's headerless wavetables, by bare name and by path */
await sh.run('.read sinewave.raw as=w');
const sine = sh.buffers.get('w');
check('bare .raw name loads from rawwaves', sine?.length > 0 && Math.max(...sine) > 0.9, sine?.length);
await sh.run(`.read ${new URL('../../third_party/stk/rawwaves/ahh.raw', import.meta.url).pathname} as=h seconds=0.001`);
check('.raw by path, cut to seconds', sh.buffers.get('h')?.length > 0 && sh.buffers.get('h').length <= config.sr * 0.0011, sh.buffers.get('h')?.length);
check('tab completes a wavetable name', complete(sh, os, '.read sinew', 11).tab.join('|') == 'sinewave.raw ', complete(sh, os, '.read sinew', 11).tab.join('|'));

/* breeding */
out.length = 0;
await sh.run('.breed new size=8 seed=3');
await sh.run('.breed goal centroid=1500 gens=2 dur=0.3');
check('goal run logs 3 generations', out.filter(l => /^gen \d/.test(l)).length == 3);

await sh.run('.breed keep 0 as=bred');
check('kept individual becomes nodes', sh.graph.has('bred') && sh.graph.get('bred').k == 'adsr');
await sh.run('.render bred dur=0.3');

let err = '';

try {
  await sh.run('.render nope');
} catch(e) {
  err = e.message;
}

check('unknown node is an error', /no node 'nope'/.test(err), err);

/* tab completion: each argument offers what belongs in its place */
{
  const tab = line => complete(sh, os, line, line.length).tab;
  const is = (line, ...want) => check(`tab '${line}'`, tab(line).join('|') == want.join('|'), tab(line).join('|'));

  is('.node');
  is('.node ', ...[...sh.graph.keys()].sort());
  is('.node x os', 'osc ');
  is('.node x osc ty', 'type=');
  is('.node x osc type=sa', 'type=saw ');
  is('.node x osc type=saw a', 'amp=');

/* the word values of module parameters, each one built and rendered */
for(const [kind, param] of [
  ['sndobj.oscili', 'wave'],
  ['sndobj.hilb', 'out'],
  ['labsound.oscillator', 'type'],
  ['labsound.noise', 'type'],
  ['labsound.biquadfilter', 'type'],
  ['labsound.waveshaper', 'oversample']
]) {
  if(!kinds.has(kind)) continue;

  const values = tab(`.node x ${kind} ${param}=`).map(v => v.trim());
  const bad = [];

  for(const v of values)
    try {
      await sh.run('.node src osc');
      await sh.run(`.node x ${kind} ${v}`);
      if(kinds.get(kind).arity) await sh.run('.connect src x');
      await sh.run('.render x dur=0.05 play=false');
    } catch(e) {
      bad.push(`${v}: ${e.message}`);
    }

  check(`tab completes and renders ${kind} ${param}=`, values.length > 1 && !bad.length, values, bad);
}

if(kinds.has('stk.fileloop')) check('tab completes file= with a wavetable', tab('.node x stk.fileloop file=sinew').join() == 'file=sinewave.raw ', tab('.node x stk.fileloop file=sinew'));

await sh.run('.drop x');
await sh.run('.drop src');
  is('.set f ty', 'type=');
  is('.set f type=low', 'type=lowpass ');
  is('.connect o f ', ...[...sh.graph.keys()].filter(n => n != 'o' && n != 'f').sort());
  is('.drop e', 'env ');
  is('.drop env ');
  is('.kinds ');
  is('.render env pl', 'play=');
  is('.render env play=t', 'play=true ');
  is('.render env as=', 'as=a', 'as=b', 'as=h', 'as=out', 'as=sweep', 'as=w');
  is('.sweep env f.f', 'f.freq ');
  is('.sweep env f.freq 200 ');
  is('.play sw', 'sweep ');
  is('.breed g', 'goal ');
  is('.breed goal cen', 'centroid=');
  is('.breed listen al', 'all ');
  is('.breed keep 0 a', 'as=');
  is('.breed table ');
  is('.read lab/shel');
  is('.read la', 'lab/');
  is('.breed load tests/lab/nothing');
  check('file= completes paths', tab('.render env file=la').join() == 'file=lab/', tab('.render env file=la').join());

  await sh.run('.sweep bred bred.0.0.amp 0.2 0.8 2 dur=0.1');
  check('a node name with dots can be swept', sh.buffers.get('sweep')?.length > 0);
}

/* a directive that throws at once must not escape into the repl, and late
 * output removes the drawn prompt and draws it again */
{
  const lines = [];
  const calls = [];

  const keys = [];
  let ghost = true;

  globalThis.repl = {
    directives: {},
    acceptGhost: () => (ghost ? (keys.push('ghost'), true) : false),
    completion: () => keys.push('complete'),
    isDirectiveLine: () => true,
    piped: false,
    readlineRemovePrompt: () => calls.push('remove'),
    readlinePrintPrompt: () => calls.push('print')
  };

  const shell = createShell({ log: s => (lines.push(s), calls.push('write')) });

  attach(shell);
  globalThis.repl.completion();
  ghost = false;
  globalThis.repl.completion();
  check('tab takes the grey text before completing', keys.join() == 'ghost,complete', keys.join());

  let threw = false;

  try {
    globalThis.repl.directives.connect[0]();
  } catch(e) {
    threw = true;
  }

  check('a throwing directive is reported, not thrown', !threw && lines.some(l => /^error: usage: \.connect/.test(l)), lines.join('|'));
  check('a sync error does not touch the prompt', calls.join() == 'write', calls.join());

  calls.length = 0;
  shell.log('later');
  check('late output redraws the prompt', calls.join() == 'remove,write,print', calls.join());
  check('the prompt is named lab', globalThis.repl.ps1 == 'lab> ');
}

/* the classes of each module as kinds; a parameter changes the sound */
{
  out.length = 0;
  await sh.run('.kinds');

  const columns = new Set(out.map(l => / (source|effect|combiner)\b/.exec(l).index));

  check('.kinds lines up the arity column', columns.size == 1, [...columns].join());

  for(const [kind, cls] of [['stk.biquad', 'BiQuad'], ['sndobj.pvtransp', 'PVTransp'], ['labsound.gain', 'GainNode']])
    if(kinds.has(kind)) check(`.kinds names the class of ${kind}`, out.some(l => l.startsWith(kind + ' ') && l.split(/ +/)[1] == cls));

  const peak = a => a.reduce((m, v) => Math.max(m, Math.abs(v)), 0);
  const rendered = async (kind, params, name) => {
    await sh.run(`.node ${name} ${kind} ${params}`);
    await sh.run(`.render ${name} dur=0.2 as=${name}`);

    return sh.buffers.get(name);
  };
  const differ = (a, b) => a.some((v, i) => Math.abs(v - b[i]) > 1e-4);

  /* a kind is named in any case, with or without its module */
  for(const [word, kind] of [
    ['osc', 'osc'],
    ['gain', 'gain'],
    ['oscili', 'sndobj.oscili'],
    ['Oscili', 'sndobj.oscili'],
    ['sndobj.OSCILI', 'sndobj.oscili'],
    ['stk.BiQuad', 'stk.biquad'],
    ['BiQuad', 'stk.biquad'],
    ['biquad', 'biquad'],
    ['Gain', 'sndobj.gain'],
    ['GainNode', 'labsound.gain'],
    ['oscillatornode', 'labsound.oscillator']
  ])
    if(!kind.includes('.') || kinds.has(kind)) {
      await sh.run(`.node al ${word}`);
      check(`'${word}' names ${kind}`, sh.graph.get('al').k == kind, sh.graph.get('al').k);
      await sh.run('.drop al');
    }

  if(kinds.has('sndobj.pvtransp')) {
    const tab = line => complete(sh, os, line, line.length).tab.join('|');

    check('tab completes a class name', tab('.node x PVTr') == 'PVTransp ', tab('.node x PVTr'));
    check('an alias completes its parameters', tab('.node x PVTransp pi') == 'pitch=', tab('.node x PVTransp pi'));
  }

  await sh.run('.node src osc type=saw');

  for(const kind of ['stk.sinewave', 'sndobj.oscili', 'labsound.oscillator', 'sndobj.pluck'])
    if(kinds.has(kind)) check(`${kind} sounds`, peak(await rendered(kind, '', 'k')) > 0.05);

  for(const [kind, a, b] of [
    ['stk.onepole', 'pole=0.1', 'pole=0.99'],
    ['sndobj.buttlp', 'freq=200', 'freq=5000'],
    ['labsound.biquadfilter', 'frequency=200', 'frequency=5000']
  ])
    if(kinds.has(kind)) {
      await sh.run(`.node fx ${kind} ${a}`);
      await sh.run('.connect src fx');
      await sh.run('.render fx dur=0.2 as=x');
      await sh.run(`.set fx ${b}`);
      await sh.run('.render fx dur=0.2 as=y');
      check(`${kind} follows its parameter`, differ(sh.buffers.get('x'), sh.buffers.get('y')));
      await sh.run('.drop fx');
    }

  /* two inputs: the carrier and the modulator of a ring modulator */
  if(kinds.has('sndobj.ring')) {
    await sh.run('.node m osc type=sine ratio=3');
    await sh.run('.node ring sndobj.ring');
    await sh.run('.connect src ring');
    await sh.run('.connect m ring');
    await sh.run('.render ring dur=0.2 as=r');
    check('sndobj.ring multiplies two inputs', peak(sh.buffers.get('r')) > 0.05);
  }

  /* labsound renders offline, also in a sweep and between block nodes */
  if(kinds.has('labsound.gain')) {
    await sh.run('.node lg labsound.gain');
    await sh.run('.node top adsr');
    await sh.run('.connect src lg top');
    out.length = 0;
    await sh.run('.sweep top lg.gain 0.1 0.9 3 dur=0.2');

    const rows = out.at(-1).split('\n').slice(1).map(l => l.trim().split(/\s+/).map(Number));

    check('a labsound parameter sweeps', rows.length == 3 && rows[2][2] > rows[0][2], out.at(-1));
  }
}

/* stretch and analysis of a buffer: half-second bursts of 440 Hz */
{
  const clicks = new Float32Array(config.sr * 6);

  for(let i = 0; i < clicks.length; i++) {
    const t = i % (config.sr / 2);

    if(t < config.sr / 10) clicks[i] = 0.8 * Math.sin((2 * Math.PI * 440 * i) / config.sr) * Math.exp(-t / 1200);
  }

  sh.buffers.set('clicks', clicks);

  /* null: the module is not built */
  const has = async name => {
    try {
      return await import(name);
    } catch(e) {
      console.log(`skip ${name}: ${e.message}`);
      return null;
    }
  };

  for(const engine of ['rubberband', 'soundtouch'])
    if(await has(engine)) {
      await sh.run(`.stretch clicks ratio=1.5 engine=${engine} as=long`);

      const got = sh.buffers.get('long').length / clicks.length;

      check(`${engine} stretches by the ratio`, Math.abs(got - 1.5) < 0.02, got);
    }

  if(await has('aubio')) {
    await sh.run('.node tone osc type=sine');
    await sh.run('.render tone freq=440 dur=1 hold=1 as=t');
    out.length = 0;
    await sh.run('.pitch t');
    check('.pitch finds A4', /t: median 4(39|40|41)\.\d Hz, A4/.test(out.at(-1)), out.at(-1));

    if(await has('rubberband')) {
      await sh.run('.stretch t semitones=12 as=up');
      await sh.run('.pitch up');
      check('.stretch semitones=12 is an octave up', /median 8[78]\d\.\d Hz, A5/.test(out.at(-1)), out.at(-1));
    }

    out.length = 0;
    await sh.run('.onsets clicks split=true as=c');
    check('.onsets finds every burst', /: 12 onsets /.test(out[0]), out[0]);
    check('split cuts one buffer per hit', Math.abs(sh.buffers.get('c1')?.length / config.sr - 0.5) < 0.05 && sh.buffers.has('c11'));

    out.length = 0;
    await sh.run('.tempo clicks');

    const bpm = +/([\d.]+) BPM/.exec(out[0])?.[1];

    check('.tempo finds 120 BPM', Math.abs(bpm - 120) < 3, out[0]);
  }

  let err = '';

  try {
    await sh.run('.stretch clicks ratio=0');
  } catch(e) {
    err = e.message;
  }

  check('a ratio of 0 is an error', /ratio must be/.test(err), err);
  check('tab completes a buffer for .tempo', complete(sh, os, '.tempo cli', 10).tab.join() == 'clicks ');
  check('tab completes an engine', complete(sh, os, '.stretch clicks engine=so', 25).tab.join() == 'engine=soundtouch ');
}

/* .midi: two overlapping notes and a drum hit, 480 ticks = 0.5 s */
{
  const file = `/tmp/lab-shell-test-${process.pid}.mid`;
  const ev = (tick, ...bytes) => ({ tick, bytes });
  const events = [ev(0, 0x90, 69, 127), ev(240, 0x90, 81, 64), ev(480, 0x80, 69, 0), ev(720, 0x80, 81, 0), ev(720, 0x99, 36, 100), ev(960, 0x89, 36, 0)];

  writeFileSync(file, write(fromTracks([{ events }], { ppq: 480, bpm: 120, end: 960 })));

  try {
    out.length = 0;
    await sh.run(`.midi load ${file}`);
    check('.midi load lists the notes', out.some(l => /track \d+: 3 notes/.test(l)), out.join('|'));

    await sh.run('.node m osc type=sine');
    out.length = 0;
    await sh.run('.midi render m tail=0.25 as=mm');

    const pcm = sh.buffers.get('mm');
    const level = (from, to) => Math.max(...pcm.slice(from * config.sr, to * config.sr));

    check('.midi render skips channel 10', out[0] == '2 notes', out[0]);
    check('the length is last key up plus tail', Math.abs(pcm.length / config.sr - 1) < 0.01, pcm.length / config.sr);
    check('both notes sound', level(0.05, 0.2) > 0.2 && level(0.6, 0.7) > 0.1);

    await sh.run('.midi render m drums=true tail=0.25 as=md');
    check('drums=true adds the hit', sh.buffers.get('md').length > pcm.length);

    let err = '';

    try {
      await sh.run('.midi render m track=9');
    } catch(e) {
      err = e.message;
    }

    check('an unknown track is an error', /no track 9/.test(err), err);

    const tab = line => complete(sh, os, line, line.length).tab.join('|');

    check('tab completes the .midi subcommand', tab('.midi re') == 'render ');
    check('tab completes a song', tab('.midi render m so') == 'song ', tab('.midi render m so'));
    check('tab completes a .mid file', tab('.midi load third_party/stk/projects/examples/midifiles/ta').endsWith('tango.mid '));
  } finally {
    rmSync(file, { force: true });
  }
}

/* .devices and .record need portaudio and, for recording, a working input */
{
  const out = [];
  const sh = createShell({ log: s => out.push(s) });
  let devices = false;

  try {
    await sh.run('.devices');
    devices = true;
  } catch(e) {
    console.log('skip .devices: ' + e.message);
  }

  if(devices) {
    const fails = async line => {
      try {
        await sh.run(line);
      } catch(e) {
        return e.message;
      }

      return '';
    };

    check('.devices lists index, channels and name', out.every(l => /^ *\d+  in +\d+  out +\d+ +\d+ Hz  \S+  ./.test(l)), out[0]);
    check('.record rejects an unknown device name', /no input device named/.test(await fails('.record device=no-such-device')));
    check('.record rejects a device index out of range', /no device 999/.test(await fails('.record device=999')));
    check('.record rejects seconds=0', /positive/.test(await fails('.record seconds=0')));

    const err = await fails('.record seconds=0.25 as=r');

    if(err) console.log('skip recording: ' + err);
    else check('.record stores the asked length', Math.abs(sh.buffers.get('r').length / config.sr - 0.25) < 0.01, sh.buffers.get('r').length);

    check('tab completes a .record option', complete(sh, os, '.record sec', 11).tab.join('|') == 'seconds=');
  }
}

/* .midi in: a keyboard node over a fake input, then over ALSA's loopback */
{
  const events = [];
  const node = keyboard(() => osc({ type: 'sine' }), { read: () => events.splice(0) }, { voices: 2 });
  const level = seconds => Math.max(...render(node, seconds));

  check('a keyboard is silent before a key', level(0.1) == 0);
  events.push({ status: 0x90, data1: 69, data2: 127 });
  check('note on sounds', level(0.1) > 0.2);
  events.push({ status: 0x90, data1: 69, data2: 0 });
  level(0.6); /* the release tail */
  check('velocity 0 releases, a bare oscillator too', level(0.1) == 0);

  const out = [];
  let played = null;
  let stopped = 0;
  const sh = createShell({ log: s => out.push(s), play: n => ((played = n), { stop: () => stopped++ }) });
  let pm = null;

  try {
    pm = await import('portmidi');
    await sh.run('.midi in');
  } catch(e) {
    pm = null;
    console.log('skip .midi in: ' + e.message);
  }

  if(pm) {
    const fails = async line => {
      try {
        await sh.run(line);
      } catch(e) {
        return e.message;
      }

      return '';
    };

    await sh.run('.node o osc type=sine');
    check('an unknown input is an error', /no MIDI input/.test(await fails('.midi in o device=no-such-device')));
    check('tab completes .midi in', complete(sh, os, '.midi i', 7).tab.join('|') == 'in ');

    if(!out.some(l => /Midi Through/.test(l))) console.log('skip loopback: no Midi Through port');
    else {
      await sh.run('.midi in o device=Through');
      pm.initialize();

      const id = [...Array(pm.countDevices()).keys()].find(i => pm.getDeviceInfo(i).output && /Through/.test(pm.getDeviceInfo(i).name));
      const port = pm.PortMidiStream.openOutput(id);

      port.writeShort(0x90, 69, 100);
      os.sleep(50);
      check('a key sent over ALSA sounds', Math.max(...render(played, 0.1)) > 0.1);
      port.writeShort(0x80, 69, 0);
      os.sleep(50);
      render(played, 0.6);
      check('and stops on note off', Math.max(...render(played, 0.1)) == 0);
      port.close();
      await sh.run('.midi in stop');
      check('.midi in stop stops the player', stopped == 1, stopped);
    }
  }
}

/* .midi out: a fake output, then the shell over ALSA's loopback */
{
  const sent = [];
  let closed = 0;
  const output = { send: b => sent.push([...b]), close: () => closed++ };
  const events = [
    { time: 0.05, bytes: [0x80, 60, 0] },
    { time: 0, bytes: [0xc0, 5] },
    { time: 0, bytes: [0x90, 60, 100] }
  ];
  let ended = false;

  await sendEvents(events, output, { finished: () => (ended = true) });
  await new Promise(r => os.setTimeout(r, 150));
  check('events go out in time order', String(sent.map(b => b[0])) == '192,144,128', JSON.stringify(sent));
  check('the end closes the output once', ended && closed == 1);

  sent.length = 0;

  const player = await sendEvents(
    [
      { time: 0, bytes: [0x91, 62, 90] },
      { time: 0, bytes: [0xb1, 64, 127] },
      { time: 60, bytes: [0x81, 62, 0] }
    ],
    output
  );

  player.stop();
  player.stop();
  check('stop lets the keys and the pedal go', JSON.stringify(sent.slice(2)) == '[[129,62,0],[177,64,0]]' && closed == 2, JSON.stringify(sent));

  const out = [];
  const sh = createShell({ log: s => out.push(s) });
  let pm = null;

  try {
    pm = await import('portmidi');
    await sh.run('.midi out');
  } catch(e) {
    pm = null;
    console.log('skip .midi out: ' + e.message);
  }

  if(pm) {
    const fails = async line => {
      try {
        await sh.run(line);
      } catch(e) {
        return e.message;
      }

      return '';
    };
    const tab = line => complete(sh, os, line, line.length).tab.join('|');

    await sh.run('.midi load third_party/stk/projects/examples/midifiles/tango.mid as=t');
    check('an unknown output is an error', /no MIDI output/.test(await fails('.midi out t device=no-such-device')));
    check('an unknown track is an error', /no track/.test(await fails('.midi out t track=99')));
    check('tab completes .midi out', tab('.midi o') == 'out ' && tab('.midi out t de') == 'device=', `${tab('.midi o')} ${tab('.midi out t de')}`);

    if(!out.some(l => /Midi Through/.test(l))) console.log('skip loopback: no Midi Through port');
    else {
      pm.initialize();

      const id = [...Array(pm.countDevices()).keys()].find(i => pm.getDeviceInfo(i).input && /Through/.test(pm.getDeviceInfo(i).name));
      const port = pm.PortMidiStream.openInput(id);

      await sh.run('.midi out t device=Through');
      const got = [];
      const heard = () => got.some(e => (e.status & 0xf0) == 0x90 && e.data2);

      for(let i = 0; i < 100 && !heard(); i++) {
        await new Promise(r => os.setTimeout(r, 50));

        if(port.poll()) got.push(...port.read());
      }

      check('the song arrives over ALSA', heard(), got.length);
      /* before the stop, which terminates PortMidi */
      port.close();
      await sh.run('.midi out stop');
    }
  }
}

/* .cut, .concat and .mix on constant levels */
{
  const out = [];
  const sh = createShell({ log: s => out.push(s) });
  const sr = config.sr;
  const flat = (seconds, v) => new Float32Array(Math.round(seconds * sr)).fill(v);
  const fails = async line => {
    try {
      await sh.run(line);
    } catch(e) {
      return e.message;
    }

    return '';
  };
  const got = name => sh.buffers.get(name);
  const at = (name, t) => got(name)[Math.round(t * sr)];
  const seconds = name => got(name).length / sr;

  sh.buffers.set('a', flat(1, 0.25));
  sh.buffers.set('b', flat(0.5, 0.5));
  sh.buffers.set('ramp', Float32Array.from({ length: sr }, (_, i) => i / sr));

  await sh.run('.cut ramp from=0.25 to=0.75');
  check('.cut from= to=', seconds('cut') == 0.5 && at('cut', 0) == 0.25, `${seconds('cut')} ${at('cut', 0)}`);
  await sh.run('.cut ramp from=0.5 dur=0.25 as=c');
  check('.cut from= dur=', seconds('c') == 0.25 && at('c', 0) == 0.5);
  check('.cut leaves the source alone', seconds('ramp') == 1);
  check('.cut needs a range', /usage/.test(await fails('.cut ramp')));
  check('.cut from past the end is an error', /past the end/.test(await fails('.cut ramp from=2')));

  await sh.run('.concat a b a');
  check('.concat joins in order', seconds('concat') == 2.5 && at('concat', 0.9) == 0.25 && at('concat', 1.2) == 0.5 && at('concat', 2) == 0.25, seconds('concat'));
  await sh.run('.concat a b gap=0.5 as=g');
  check('.concat gap= is silence', seconds('g') == 2 && at('g', 1.2) == 0 && at('g', 1.7) == 0.5, seconds('g'));
  check('.concat needs two', /usage/.test(await fails('.concat a')));
  check('.concat names a missing buffer', /nosuch/.test(await fails('.concat a nosuch')));

  await sh.run('.mix a b');
  check('.mix adds', seconds('mix') == 1 && at('mix', 0.2) == 0.75 && at('mix', 0.7) == 0.25);
  await sh.run('.mix a b gain=2,0.5 at=0,1.5 as=m');
  check('.mix gain= and at= per buffer', seconds('m') == 2 && at('m', 0.2) == 0.5 && at('m', 1.2) == 0 && at('m', 1.7) == 0.25, `${seconds('m')} ${at('m', 0.2)} ${at('m', 1.7)}`);
  await sh.run('.mix a b gain=2 as=n');
  check('one gain= applies to all', at('n', 0.2) == 1.5, at('n', 0.2));
  check('a list of the wrong length is an error', /3 values for 2/.test(await fails('.mix a b gain=1,2,3')));
  check('a bad gain is an error', /gain must be/.test(await fails('.mix a b gain=x')));
  check('a negative at= is an error', /negative/.test(await fails('.mix a b at=-1')));

  const tab = line => complete(sh, os, line, line.length).tab.join('|');

  check('tab completes buffers and options', tab('.cut ra') == 'ramp ' && tab('.mix a ra') == 'ramp ' && tab('.mix a b ga') == 'gain=' && tab('.concat a b ga') == 'gap=', [tab('.cut ra'), tab('.mix a ra'), tab('.mix a b ga'), tab('.concat a b ga')].join(' '));
}

/* .filter, .stop, .save and .load */
{
  const out = [];
  const stopped = [];
  const sh = createShell({
    log: s => out.push(s),
    playBuffer: () => Object.assign(new Promise(() => {}), { stop: () => stopped.push(1) })
  });
  const tone = Float32Array.from({ length: 24000 }, (_, i) => 0.4 * Math.sin((2 * Math.PI * 4000 * i) / config.sr));
  const level = a => Math.sqrt(a.reduce((s, v) => s + v * v, 0) / a.length);
  const fails = async line => {
    try {
      await sh.run(line);
    } catch(e) {
      return e.message;
    }

    return '';
  };

  sh.buffers.set('t', tone);
  await sh.run('node lp biquad type=lowpass frequency=200');
  await sh.run('filter t lp');
  check('.filter keeps the length', sh.buffers.get('filter').length == tone.length);
  check('.filter filters the buffer', level(sh.buffers.get('filter')) < level(tone) / 4, level(sh.buffers.get('filter')));

  await sh.run('filter t lp tail=0.5 as=long');
  check('.filter tail= adds samples', sh.buffers.get('long').length == tone.length + config.sr / 2);

  await sh.run('node ls labsound.biquadfilter type=lowpass frequency=200');
  await sh.run('filter t ls as=ls');
  const ls = level(sh.buffers.get('ls'));
  check('.filter feeds a labsound node', ls > 0 && ls < level(tone) / 4, ls);

  await sh.run('node o osc');
  check('.filter needs a free input', /no effect/.test(await fails('filter t o')));

  await sh.run('stop');
  check('.stop when silent', out.at(-1) == 'nothing is playing', out.at(-1));
  await sh.run('play t');
  await sh.run('play t');
  await sh.run('stop');
  check('.stop stops every sound', stopped.length == 2 && out.at(-1) == 'stopped 2', out.at(-1));

  const file = '/tmp/lab-graph-test.json';

  await sh.run('connect o lp');
  await sh.run(`save ${file}`);

  const saved = JSON.stringify([...sh.graph]);
  const other = createShell({ log: () => {} });

  await other.run('node gone osc');
  await other.run(`load ${file}`);
  check('.save and .load keep the graph', JSON.stringify([...other.graph]) == saved);

  writeFileSync(file, JSON.stringify({ nodes: { a: { k: 'biquad', p: {}, i: ['a'] } } }));

  let message = '';

  await other.run(`load ${file}`).catch(e => (message = e.message));
  check('.load rejects a cycle and keeps the graph', /cycle/.test(message) && JSON.stringify([...other.graph]) == saved, message);
  check('.filter, .stop, .save, .load complete', ['lp ', 'o '].every(n => complete(sh, os, '.filter t ', 10).tab.includes(n.trim())));
  rmSync(file);
}

/* colors and the .help text */
{
  const out = [];
  const sh = createShell({ log: s => out.push(s), color: true });
  /* without the ANSI escapes */
  const plain = s => s.replace(/\x1b\[[\d;]*m/g, '');
  const lines = ['t: 3.00 s, rms 0.424, pitch 220 Hz', 'lp: biquad {"type":"lowpass","frequency":300}', 'n.wav: 2 ch, 48000 Hz', "error: no node 'zz'", '  0.50 s     222.4  A3 +18', 'bred.0: osc(freq=220) /tmp/a.mid *out'];

  check(
    'paint adds colors and keeps the text',
    lines.every(l => paint(l) != l && plain(paint(l)) == l),
    lines.filter(l => plain(paint(l)) != l)
  );

  await sh.run('node o osc');
  await sh.run('nodes');
  check('the output is colored with color: true', out.at(-1).includes('\x1b[') && plain(out.at(-1)) == 'o: osc {}', out.at(-1));

  const grouped = Object.values(groups).flat();

  check(
    'every directive has a .help section',
    Object.keys(sh.commands).every(n => grouped.includes(n)),
    Object.keys(sh.commands).filter(n => !grouped.includes(n))
  );

  const help = plain(helpText(sh.commands, [['.q', 'exit']], 80));

  check(
    '.help lists every directive',
    Object.keys(sh.commands).every(n => help.includes(`  .${n} `)) && / {2}\.q +exit/.test(help)
  );
  check(
    '.help fits 80 columns',
    help.split('\n').every(l => l.length <= 82),
    help.split('\n').filter(l => l.length > 82)
  );
  check('.help keeps [NODE.]PARAM together', help.includes('[NODE.]PARAM'));

  const wide = plain(helpText(sh.commands, [], 180));

  check('.help puts the description beside the arguments when it fits', /\.render +NAME .*\[play=true\] +one note, measured/.test(wide) && /\.stretch +\[BUF\].*change length and pitch/.test(wide));
  check(
    '.help fits 180 columns',
    wide.split('\n').every(l => l.length <= 182),
    wide.split('\n').filter(l => l.length > 182)
  );
}

/* .write bits= and clipping */
{
  const out = [];
  const sh = createShell({ log: s => out.push(s) });
  const base = `/tmp/lab-bits-${Date.now()}`;
  /* half scale, and a stretch above full scale */
  const loud = Float32Array.from({ length: 4096 }, (_, i) => [1.5, -1.5, 1, 0.5][i % 4]);
  const made = [];
  const fails = async line => {
    try {
      await sh.run(line);
    } catch(e) {
      return e.message;
    }

    return '';
  };
  const written = async (ext, args = '') => {
    const file = `${base}-${made.length}.${ext}`;

    made.push(file);
    await sh.run(`.write loud ${file} ${args}`);
    await sh.run(`.info ${file}`);

    const info = out.at(-1);

    await sh.run(`.read ${file} as=got`);

    return { info, got: sh.buffers.get('got') };
  };
  const kept = got => got[0] > 0.98 && got[1] < -0.98 && got[2] > 0.98 && Math.abs(got[3] - 0.5) < 0.01;

  sh.buffers.set('loud', loud);

  try {
    for(const [ext, args, sub] of [
      ['wav', '', 'PCM_16'],
      ['wav', 'bits=8', 'PCM_U8'],
      ['aiff', 'bits=8', 'PCM_S8'],
      ['wav', 'bits=24', 'PCM_24'],
      ['wav', 'bits=32', 'PCM_32'],
      ['flac', 'bits=24', 'PCM_24']
    ]) {
      const { info, got } = await written(ext, args);

      check(`.write ${ext} ${args || 'default'} clips instead of wrapping`, info.includes(` ${sub},`) && kept(got), `${info} ${got.slice(0, 4)}`);
    }

    check('.write says how much it clipped', out.some(l => /2048 samples clipped/.test(l)));

    const { info, got } = await written('wav', 'bits=float');

    check('bits=float keeps levels above full scale', info.includes(' FLOAT,') && got[0] == 1.5, `${info} ${got[0]}`);
    check('flac has no float', /one of 8 16 24/.test(await fails(`.write loud ${base}.flac bits=float`)));
    check('ogg has no bits', /no bits/.test(await fails(`.write loud ${base}.ogg bits=16`)));
    check('an odd depth is an error', /bits must be/.test(await fails(`.write loud ${base}.wav bits=12`)));
    check('tab completes bits=', complete(sh, os, '.write loud x.wav bits=f', 24).tab.join('|') == 'bits=float ', complete(sh, os, '.write loud x.wav bits=f', 24).tab.join('|'));
  } finally {
    for(const f of made) rmSync(f, { force: true });
  }
}

/* .notes, .midi write and .play device= */
{
  const out = [];
  const sh = createShell({ log: s => out.push(s) });
  const file = `/tmp/lab-notes-${Date.now()}.mid`;
  const sr = config.sr;
  /* A4, silence, E5: half a second of each */
  const tune = Float32Array.from({ length: 1.5 * sr }, (_, i) => (i < sr / 2 ? Math.sin((2 * Math.PI * 440 * i) / sr) : i < sr ? 0 : Math.sin((2 * Math.PI * 659.26 * i) / sr)) * 0.8);
  const fails = async line => {
    try {
      await sh.run(line);
    } catch(e) {
      return e.message;
    }

    return '';
  };
  const tab = line => complete(sh, os, line, line.length).tab.join('|');

  sh.buffers.set('tune', tune);

  try {
    await sh.run('.notes tune as=t');

    const found = sh.songs.get('t')?.tracks[0].notes ?? [];

    check('.notes finds the two tones', String(found.map(n => n.note)) == '69,76', JSON.stringify(found));
    check('and when they sound', found[0]?.start < 0.1 && Math.abs(found[1]?.start - 1) < 0.1, JSON.stringify(found));
    check('a note ends at silence', Math.abs(found[0]?.dur - 0.48) < 0.05, found[0]?.dur);
    check('.notes logs note names', out.some(l => /A4/.test(l)) && out.some(l => /E5/.test(l)), out.join('|'));

    await sh.run(`.midi write ${file}`);
    await sh.run(`.midi load ${file} as=back`);

    const back = sh.songs.get('back').tracks.flatMap(t => t.notes);

    check('.midi write saves a file that loads again', String(back.map(n => n.note)) == '69,76' && Math.abs(back[1].start - found[1].start) < 0.002, JSON.stringify(back));
    check('.midi write needs a file', /usage/.test(await fails('.midi write')));
    check('.midi write rejects an unknown song', /song/.test(await fails(`.midi write nosuch ${file}`)));

    sh.buffers.set('quiet', new Float32Array(sr / 2));
    await sh.run('.notes quiet');
    check('.notes says when there are none', out.at(-1) == 'quiet: no notes found', out.at(-1));

    check('tab completes .notes and .midi write', tab('.notes tu') == 'tune ' && tab('.midi wr') == 'write ' && tab('.play tune dev') == 'device=', `${tab('.notes tu')} ${tab('.midi wr')} ${tab('.play tune dev')}`);

    check('.play rejects an unknown device', /output device|no device|portaudio/.test(await fails('.play tune device=no-such-device')));

    let player = null;

    try {
      player = await playOn(new Float32Array(sr / 4), { device: 'default' });
    } catch(e) {
      console.log('skip .play device=: ' + e.message);
    }

    if(player) {
      const began = Date.now();

      await player.done;
      check('a device plays the whole buffer and ends', Date.now() - began > 150, Date.now() - began);
    }
  } finally {
    rmSync(file, { force: true });
  }
}

/* .info, .read ranges and .resample on a two second ramp */
{
  const out = [];
  const sh = createShell({ log: s => out.push(s) });
  const file = `/tmp/lab-range-${Date.now()}.wav`;
  const sr = config.sr;
  const ramp = Float32Array.from({ length: 2 * sr }, (_, i) => i / (4 * sr));
  const fails = async line => {
    try {
      await sh.run(line);
    } catch(e) {
      return e.message;
    }

    return '';
  };
  const seconds = name => sh.buffers.get(name).length / sr;
  const first = name => sh.buffers.get(name)[0];
  const near = (a, b) => Math.abs(a - b) < 0.001;

  try {
    await writeSound(file, ramp);

    await sh.run(`.info ${file}`);
    check('.info names format, channels, rate and length', out.at(-1).endsWith(`: WAV PCM_16, 1 ch, ${sr} Hz, ${2 * sr} frames, 2.00 s`), out.at(-1));
    await sh.run('.info sinewave.raw');
    check('.info finds a wavetable', /RAW PCM_16 big endian, 1 ch, 22050 Hz/.test(out.at(-1)), out.at(-1));

    await sh.run(`.read ${file} from=0.5 to=1.5 as=a`);
    check('from= to= cuts the range', near(seconds('a'), 1) && near(first('a'), 0.125), `${seconds('a')} ${first('a')}`);
    await sh.run(`.read ${file} from=1 dur=0.25 as=b`);
    check('from= dur= cuts the range', near(seconds('b'), 0.25) && near(first('b'), 0.25), `${seconds('b')} ${first('b')}`);
    await sh.run(`.read ${file} from=1.5 to=9 as=c`);
    check('to= past the end stops there', near(seconds('c'), 0.5), seconds('c'));
    await sh.run(`.read ${file} seconds=0.5 as=d`);
    check('seconds= still works', near(seconds('d'), 0.5), seconds('d'));
    await sh.run('.read sinewave.raw from=0.01 dur=0.01 as=r');
    check('.raw takes a range', near(seconds('r'), 0.01), seconds('r'));

    check('to= and dur= together are an error', /not both/.test(await fails(`.read ${file} to=1 dur=1`)));
    check('to= before from= is an error', /not after/.test(await fails(`.read ${file} from=1 to=0.5`)));
    check('from= past the end is an error', /past the end/.test(await fails(`.read ${file} from=5`)));
    check('a negative time is an error', /time in seconds/.test(await fails(`.read ${file} from=-1`)));

    await sh.run('.resample a ratio=2 as=slow');
    check('.resample ratio=2 is twice as long', near(seconds('slow'), 2), seconds('slow'));
    await sh.run('.resample a ratio=0.5 as=fast');
    check('.resample ratio=0.5 is half as long', near(seconds('fast'), 0.5), seconds('fast'));
    check('.resample needs a ratio', /ratio=N/.test(await fails('.resample a')));

    const tab = line => complete(sh, os, line, line.length).tab.join('|');

    check('tab completes .read from=', tab('.read x.wav fr') == 'from=', tab('.read x.wav fr'));
    check('tab completes a file for .info', tab('.info lab/shell.j') == '' && tab('.info sinew') == 'sinewave.raw ', tab('.info sinew'));
    check('tab completes a buffer for .resample', tab('.resample sl') == 'slow ', tab('.resample sl'));
  } finally {
    rmSync(file, { force: true });
  }
}

process.exit(failed ? 1 : 0);
