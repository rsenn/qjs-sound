/*
 * evolve-test.js - random, mutated and crossed instruments always build and
 * sound, a seeded run repeats, and selection improves a score (offline).
 *
 *   QUICKJS_MODULE_PATH=build/<triplet> qjsm tests/lab/evolve-test.js
 */
import process from 'process';
import { rms, config } from '../../lab/graph.js';
import { loadModules } from '../../lab/adapters.js';
import { kinds, makeRng, randomSpec, mutate, crossover, countNodes, describe, gene, buildSpec, renderNote, renderSpec, features, spectralDistance, fitnessMatch, fitnessGoal, Population, registerModules, instrumentOf } from '../../lab/evolve.js';

let failed = 0;

function check(name, ok, info = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`);
  if(!ok) failed++;
}

const m = await loadModules();

registerModules(m);
console.log('kinds:', [...kinds.keys()].join(' '));

/* the same seed gives the same instrument */
const rngA = makeRng(7);
const rngB = makeRng(7);

check('seeded random is repeatable', describe(randomSpec({ rng: rngA })) == describe(randomSpec({ rng: rngB })));

/* every registered kind builds and makes a finite sound */
{
  const bad = [];
  const file = new URL('../../third_party/stk/rawwaves/ahh.raw', import.meta.url).pathname;
  const needsFile = /^(stk\.(fileloop|filewvin|granulate)|labsound\.(audiobuffersource|convolver))$/;

  for(const [name, k] of kinds) {
    const src = gene('osc', { type: 'saw' });
    const spec = gene('adsr', {}, gene(name, needsFile.test(name) ? { file } : {}, ...Array.from({ length: k.arity }, () => src)));
    const pcm = await renderSpec(spec, { dur: 0.15 });

    if(pcm.some(v => v !== v || Math.abs(v) === Infinity)) bad.push(name);
  }

  check('every kind renders finite', !bad.length, bad.join(' '));
}

/* random, mutated and crossed specs build, stay finite and mostly sound */
{
  const rng = makeRng(42);
  const stats = { n: 0, silent: 0, nonfinite: 0, big: 0, maxNodes: 0 };
  let a = randomSpec({ rng });

  for(let i = 0; i < 25; i++) {
    const b = randomSpec({ rng, depth: 1 + (i % 4) });
    const specs = [b, mutate(a, { rng, rate: 0.5 }), crossover(a, b, { rng })];

    for(const s of specs) {
      const pcm = renderNote(s, { dur: 0.25 });
      const peak = pcm.reduce((m, v) => Math.max(m, Math.abs(v)), 0);

      stats.n++;
      stats.maxNodes = Math.max(stats.maxNodes, countNodes(s));
      if(!Number.isFinite(peak) || pcm.some(v => v !== v)) stats.nonfinite++;
      else if(rms(pcm) < 1e-4) stats.silent++;
      else if(peak > 20) stats.big++;
      if(s.k != 'adsr') throw new Error('root is not an envelope: ' + describe(s));
    }

    a = specs[1 + (i % 2)];
  }

  console.log(JSON.stringify(stats));
  check('no instrument blows up', stats.nonfinite == 0);
  check('most instruments sound', stats.silent / stats.n < 0.3, `silent ${stats.silent}/${stats.n}`);
  check('size stays bounded', stats.maxNodes <= 24, `max ${stats.maxNodes}`);
}

/* measuring: a 440 Hz sine has its centroid and pitch there */
{
  const f = features(renderNote(gene('adsr', { s: 1 }, gene('osc', { type: 'sine' })), { freq: 440, dur: 0.3, hold: 0.3 }));

  check('features: centroid and pitch of a sine', Math.abs(f.centroid - 440) < 120 && Math.abs(f.pitch - 440) < 8, `${f.centroid.toFixed(0)} Hz, ${f.pitch.toFixed(0)} Hz`);
}

/* selection: scores of a seeded run never fall and end higher than they began */
{
  const target = renderNote(gene('adsr', { a: 0.01, d: 0.3, s: 0.4, r: 0.2 }, gene('biquad', { type: 'lowpass', freq: 1200, q: 2 }, gene('osc', { type: 'saw' }))), { dur: 0.3, hold: 0.18 });
  const fit = fitnessMatch(target, { hold: 0.18 });
  const best = [];
  const pop = new Population({ size: 12, rng: makeRng(3) });

  await pop.run(fit, 6, p => void best.push(p.best().fitness));

  check('match fitness: the target scores 0', Math.abs(fit(gene('adsr', { a: 0.01, d: 0.3, s: 0.4, r: 0.2 }, gene('biquad', { type: 'lowpass', freq: 1200, q: 2 }, gene('osc', { type: 'saw' }))))) < 1e-6);
  check('best score never falls (elitism)', best.every((v, i) => !i || v >= best[i - 1]), best.map(v => v.toFixed(2)).join(' '));
  check('best score improves', best[best.length - 1] > best[0] + 0.05, `${best[0].toFixed(2)} -> ${best[best.length - 1].toFixed(2)}`);
  check('the winner builds', !!buildSpec(pop.best().spec));
}

/* a goal given in numbers is reached more closely after selection */
{
  const fit = fitnessGoal({ centroid: 2500, decay: 0.15 }, { dur: 0.4 });
  const pop = new Population({ size: 12, rng: makeRng(5) });
  const first = (await pop.evaluate(fit)).best().fitness;

  await pop.run(fit, 6);
  check('goal fitness improves', pop.best().fitness > first, `${first.toFixed(2)} -> ${pop.best().fitness.toFixed(2)}`);
}

/* by ear: rate, breed, and an unrated generation is refused */
{
  const pop = new Population({ size: 6, rng: makeRng(9) });
  let threw = false;

  try {
    pop.next();
  } catch(e) {
    threw = true;
  }

  pop.rate(2, 5).rate(0, 1);
  pop.next();
  check('next() needs scores; ratings breed', threw && pop.individuals.length == 6 && pop.generation == 1);
}

/* a spec plays as a polyphonic instrument */
{
  const inst = instrumentOf(randomSpec({ rng: makeRng(11) }), { voices: 3 });

  inst.noteOn(220);
  inst.noteOn(330);
  check('a spec makes a polyphonic instrument', inst.voices.length == 3);
}

process.exit(failed ? 1 : 0);
