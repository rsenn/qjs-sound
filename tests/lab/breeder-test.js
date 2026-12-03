/*
 * breeder-test.js - the model behind lab/breed.html: render, rate, breed,
 * step back, save and load (offline).
 *
 *   QUICKJS_MODULE_PATH=build/<triplet> qjsm tests/lab/breeder-test.js
 *   node tests/lab/breeder-test.js build/wasm/em-sound.js      stk and sndobj from the wasm build
 *
 * With the wasm build the instruments use the same stk and sndobj
 * bindings a browser gets; without an argument qjsm's own are used.
 */
import process from 'process';
import { rms } from '../../lab/graph.js';
import { loadModules } from '../../lab/adapters.js';
import { registerModules, kinds, describe } from '../../lab/evolve.js';
import { Breeder } from '../../lab/breeder.js';

let failed = 0;

function check(name, ok, info = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`);
  if(!ok) failed++;
}

const [wasm] = process.argv.slice(2);
let given;

if(wasm) {
  const { createRequire } = await import('node:module');
  const { resolve } = await import('node:path');
  const M = await createRequire(import.meta.url)(resolve(wasm))();

  M.qjsMirrorIn?.(false);
  given = { stk: M.qjsLoad('stk'), sndobj: M.qjsLoad('sndobj'), rawwavePath: '/third_party/stk/rawwaves/' };
}

registerModules(await loadModules(given));

const names = [...kinds.keys()];

console.log('kinds:', names.join(' '));
check('the stk and sndobj kinds are registered', names.some(k => k.startsWith('stk.')) && names.includes('sndobj.reson'));

const b = new Breeder({ seed: 3, size: 12 });

check('a population of the asked size', b.individuals.length == 12);
check('nothing is rated, so it cannot breed', !b.canBreed);

{
  let threw = false;

  try {
    b.next();
  } catch(e) {
    threw = true;
  }

  check('next() without a rating throws and keeps the generation', threw && b.generation == 0 && !b.history.length);
}

/* every individual renders a finite note; most of them sound */
{
  const sounding = b.individuals.filter((x, i) => rms(b.pcm(i)) > 0.002).length;
  const bad = b.individuals.filter((x, i) => b.pcm(i).some(v => v !== v || Math.abs(v) === Infinity)).length;

  check('every note is finite', bad == 0);
  check('most individuals sound', sounding >= 8, `${sounding} of 12`);
}

check('a render is kept', b.pcm(0) === b.pcm(0));
check('the same seed makes the same instruments', new Breeder({ seed: 3, size: 12 }).describe(5) == b.describe(5));

/* rate, breed, step back */
b.rate(2, 5).rate(7, 4).rate(4, 1);

const best = JSON.stringify(b.individuals[2].spec);
const before = b.toJSON();

check('rating makes it breedable', b.canBreed);
b.next();
check('the generation counts up', b.generation == 1 && b.history.length == 1);
check('the population keeps its size', b.individuals.length == 12);
check('the best rated instrument stays', b.individuals.some(x => JSON.stringify(x.spec) == best && x.fitness == 5));
check('children start unrated', b.individuals.filter(x => x.fitness === null).length >= 9);
check('every child renders', b.individuals.every((x, i) => b.pcm(i).length > 0));

{
  const ok = b.back();

  check('back() restores generation and ratings', ok && b.generation == 0 && JSON.stringify(b.toJSON().individuals) == JSON.stringify(before.individuals));
  check('back() with no history says so', !b.back());
}

/* save and load */
{
  const text = JSON.stringify(b);
  const c = Breeder.fromJSON(text);

  check('a saved population loads again', JSON.stringify(c.toJSON().individuals) == JSON.stringify(b.toJSON().individuals) && c.generation == b.generation);
  check('a loaded population plays the same notes', c.pcm(2).every((v, k) => v === b.pcm(2)[k]));
  check('an unknown format is refused', (() => { try { Breeder.fromJSON({ format: 99 }); } catch(e) { return true; } })());
}

/* replace one instrument by a given spec */
b.replace(0, '{"k":"osc","p":{"type":"sine","ratio":1,"amp":0.5},"i":[]}');
/* a spec gets its envelope from sanitize(), so the oscillator sits inside an adsr */
check('replace() puts a spec in', b.describe(0).includes('(osc[sine 1 0.5])') && b.individuals[0].fitness === null);

/* a WAV file of the note */
{
  const w = b.wav(0);
  const text = (o, n) => String.fromCharCode(...w.slice(o, o + n));

  check('a WAV file of the note', text(0, 4) == 'RIFF' && text(8, 4) == 'WAVE' && w.length == 44 + b.pcm(0).length * 2);
}

/* with the wasm build, stk and sndobj units appear in bred instruments and sound */
if(wasm) {
  let found;

  for(let seed = 1; seed < 60 && !found; seed++) {
    const p = new Breeder({ seed, size: 16 });
    const i = p.individuals.findIndex((x, k) => /stk\.|sndobj\./.test(p.describe(k)) && rms(p.pcm(k)) > 0.002);

    if(i >= 0) found = p.describe(i);
  }

  check('a bred instrument uses a wasm stk or sndobj unit and sounds', !!found, found?.slice(0, 80));
}

process.exit(failed ? 1 : 0);
