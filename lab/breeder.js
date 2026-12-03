/*
 * breeder.js - breeding instruments by ear: the model behind lab/breed.html.
 *
 * A Breeder wraps an evolve.js Population: it renders one note per
 * individual (cached), keeps your ratings, breeds the next generation
 * from them and can step back. No DOM and no audio output, so it runs
 * on qjsm, node and in a browser alike.
 */
import { config } from './graph.js';
import { Population, makeRng, renderNote, describe, countNodes } from './evolve.js';

const FORMAT = 1;

export class Breeder {
  /* a population of random instruments.
   *
   *   number  size          individuals per generation
   *   number  seed          seed of the random source, default the clock
   *   object  note          { freq, dur } of the note each individual plays
   *   number  mutationRate  chance that a node of a child changes
   *   array   seeds         specs to start from instead of random ones
   *   array   ratings       a score or null per seed */
  constructor({ size = 12, seed = Date.now() % 1e9, note = {}, mutationRate = 0.3, seeds = [], ratings = [], generation = 0 } = {}) {
    this.seed = seed;
    this.note = { freq: 220, dur: 1.2, ...note };
    this.pop = new Population({ size, mutationRate, seeds, rng: makeRng(seed) });
    this.pop.generation = generation;
    this.pop.individuals.forEach((x, i) => (x.fitness = ratings[i] ?? null));
    this.history = [];
    this.cache = new Map();
  }

  get individuals() {
    return this.pop.individuals;
  }

  get generation() {
    return this.pop.generation;
  }

  /* the instrument as text, e.g. adsr[...](biquad[...](osc[...])) */
  describe(i) {
    return describe(this.individuals[i].spec);
  }

  /* how many nodes the instrument has */
  size(i) {
    return countNodes(this.individuals[i].spec);
  }

  /* the rendered note of individual i as mono Float32Array at config.sr,
   * rendered on first use and kept until the instrument or the note changes */
  pcm(i) {
    const { freq, dur } = this.note;
    const key = `${freq} ${dur} ${JSON.stringify(this.individuals[i].spec)}`;

    if(!this.cache.has(key)) this.cache.set(key, renderNote(this.individuals[i].spec, { freq, dur }));

    return this.cache.get(key);
  }

  /* give individual i a score (1 to 5 stars), or null to take it back */
  rate(i, score) {
    this.individuals[i].fitness = score;

    return this;
  }

  /* true when at least one individual is scored: next() needs that */
  get canBreed() {
    return this.individuals.some(x => x.fitness !== null);
  }

  /* breed the next generation from the scores; the elite stay as they are */
  next() {
    if(!this.canBreed) throw new Error('rate some individuals first');

    this.history.push(this.snapshot());
    this.pop.next();
    this.prune();

    return this;
  }

  /* go back one generation, scores included */
  back() {
    const s = this.history.pop();

    if(!s) return false;

    this.pop.individuals = s.individuals.map(x => ({ spec: JSON.parse(JSON.stringify(x.spec)), fitness: x.fitness }));
    this.pop.generation = s.generation;
    this.prune();

    return true;
  }

  /* start over with new random instruments */
  restart(seed = Date.now() % 1e9) {
    const { size, mutationRate } = this.pop;

    this.seed = seed;
    this.pop = new Population({ size, mutationRate, rng: makeRng(seed) });
    this.history = [];
    this.cache.clear();

    return this;
  }

  /* put a spec (an object or its JSON text) in place of individual i, unscored */
  replace(i, spec) {
    const { individuals } = new Population({ size: 1, seeds: [typeof spec == 'string' ? JSON.parse(spec) : spec] });

    this.individuals[i] = individuals[0];

    return this;
  }

  /* individual i as a standalone WAV file (16 bit mono, Uint8Array) */
  wav(i) {
    const pcm = this.pcm(i);
    const n = pcm.length;
    const b = new DataView(new ArrayBuffer(44 + n * 2));
    const tag = (o, s) => [...s].forEach((c, k) => b.setUint8(o + k, c.charCodeAt(0)));

    tag(0, 'RIFF');
    b.setUint32(4, 36 + n * 2, true);
    tag(8, 'WAVEfmt ');
    b.setUint32(16, 16, true);
    b.setUint16(20, 1, true);
    b.setUint16(22, 1, true);
    b.setUint32(24, config.sr, true);
    b.setUint32(28, config.sr * 2, true);
    b.setUint16(32, 2, true);
    b.setUint16(34, 16, true);
    tag(36, 'data');
    b.setUint32(40, n * 2, true);

    for(let k = 0; k < n; k++) b.setInt16(44 + k * 2, Math.round(Math.max(-1, Math.min(1, pcm[k])) * 32767), true);

    return new Uint8Array(b.buffer);
  }

  /* the whole population as plain data, for JSON.stringify and fromJSON */
  toJSON() {
    const { size, mutationRate } = this.pop;

    return { format: FORMAT, seed: this.seed, generation: this.generation, size, mutationRate, note: this.note, individuals: this.individuals.map(({ spec, fitness }) => ({ spec, fitness })) };
  }

  /* the Breeder saved by toJSON (an object or its text) */
  static fromJSON(data) {
    const o = typeof data == 'string' ? JSON.parse(data) : data;

    if(o.format !== FORMAT) throw new Error(`unknown breeder format ${o.format}`);

    return new Breeder({ size: o.size, seed: o.seed, note: o.note, mutationRate: o.mutationRate, generation: o.generation, seeds: o.individuals.map(x => x.spec), ratings: o.individuals.map(x => x.fitness) });
  }

  snapshot() {
    return { generation: this.generation, individuals: this.individuals.map(({ spec, fitness }) => ({ spec: JSON.parse(JSON.stringify(spec)), fitness })) };
  }

  /* forget renders of instruments that are gone */
  prune() {
    const live = new Set(this.individuals.map(x => `${this.note.freq} ${this.note.dur} ${JSON.stringify(x.spec)}`));

    for(const k of [...this.cache.keys()]) if(!live.has(k)) this.cache.delete(k);
  }
}
