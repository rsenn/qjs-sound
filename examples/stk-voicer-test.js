#!/usr/bin/env qjsm
/* Voicer, BowTable/JetTable/ReedTable, FileWvIn and FileLoop: a device-free
 * check that runs the same under qjsm and on the wasm build.
 *
 * Run: QUICKJS_MODULE_PATH=<build-dir> qjsm examples/stk-voicer-test.js [in.wav]
 * wasm: node wasm/tests/run-example.mjs --tone in.wav em-sound.js examples/stk-voicer-test.js in.wav
 *
 * in.wav is a mono 16-bit file with at least 8 frames (default in.wav);
 * the file checks are skipped when it cannot be opened. */
import * as std from 'std';
import { Voicer, Clarinet, BowTable, JetTable, ReedTable, FileWvIn, FileLoop, StkFrames } from 'stk';

let failed = 0;
const check = (name, ok) => {
  console.log((ok ? 'PASS ' : 'FAIL ') + name);
  if(!ok) failed++;
};
const near = (a, b, eps = 1e-6) => Math.abs(a - b) <= eps;
const throws = (fn, type) => {
  try {
    fn();
  } catch(e) {
    return e.name === type;
  }
  return false;
};
const energy = (src, n) => {
  let sum = 0;

  for(let i = 0; i < n; i++) sum += Math.abs(src.tick());
  return sum;
};

/* tables: the closed forms of stk's BowTable, JetTable and ReedTable */
const bow = new BowTable();
check('BowTable.tick(10) follows the curve', near(bow.tick(10), Math.pow(Math.abs(10 * 0.1) + 0.75, -4)));
check('BowTable.tick(0.5) is clamped to 0.98', near(bow.tick(0.5), 0.98));
bow.setMaxOutput(0.5);
check('BowTable.setMaxOutput clamps', near(bow.tick(0), 0.5));
check('JetTable.tick(0.5)', near(new JetTable().tick(0.5), 0.5 * (0.25 - 1)));
check('ReedTable.tick(0.5)', near(new ReedTable().tick(0.5), 0.6 - 0.8 * 0.5));

/* Voicer: noteOn starts a voice and returns its tag, silence decays it */
const voicer = new Voicer(0.1);
const clarinet = new Clarinet(100);

voicer.addInstrument(clarinet);
check('Voicer.addInstrument rejects a non-instrument', throws(() => voicer.addInstrument({}), 'TypeError'));
check('Voicer.addInstrument rejects a duplicate', throws(() => voicer.addInstrument(clarinet), 'TypeError'));

const tag = voicer.noteOn(220, 100);
check('Voicer.noteOn returns a tag', tag >= 0);
check('Voicer sounds after noteOn', energy(voicer, 4000) > 0);
const loud = energy(voicer, 1000);

voicer.silence();
energy(voicer, 20000);
check('Voicer decays after silence', energy(voicer, 1000) < loud / 100);
check('Voicer.removeInstrument finds the instrument', voicer.removeInstrument(clarinet) === true);
check('Voicer.noteOn with no instrument returns -1', voicer.noteOn(220, 100) === -1);

const frames = new StkFrames(8, 1);
check('Voicer.tick(frames) channel overflow is a RangeError', throws(() => new Voicer().tick(frames, 1), 'RangeError'));

/* files: FileWvIn plays the file once, FileLoop wraps around */
const file = scriptArgs[1] ?? 'in.wav';
let fileOk = true;

try {
  fileOk = new FileWvIn(file).getSize() >= 8;
} catch(e) {
  fileOk = false;
  console.log('SKIP FileWvIn, FileLoop: cannot open ' + file);
}

if(fileOk) {
  const w = new FileWvIn(file);
  const size = w.getSize();

  check('FileWvIn.getSize', size >= 8);
  check('FileWvIn is not finished at the start', !w.isFinished());
  w.setRate(1); // the file's own rate may differ from the sample rate
  for(let i = 0; i < size + 4; i++) w.tick();
  check('FileWvIn finishes after getSize ticks', w.isFinished());
  check('FileWvIn without a file has size 0', new FileWvIn().getSize() === 0);

  const loop = new FileLoop(file);

  check('FileLoop.getSize', loop.getSize() === size);
  loop.setFrequency(1);
  check('FileLoop keeps sounding past the end', energy(loop, size * 3) > 0);
  check('FileLoop channelsOut', loop.channelsOut === 1);
}

std.exit(failed ? 1 : 0);
