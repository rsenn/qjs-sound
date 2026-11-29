/* examples.js - snippets for the lab REPL and the browser page.
 *
 * Each runs as the body of an async function with the lab helpers as
 * globals; the same text works in `qjsm -i lab/lab.js` and in index.html.
 */
export const examples = [
  {
    name: 'beep',
    code: `await tone(440, 0.4);`
  },
  {
    name: 'scale',
    code: `for(const n of [60, 62, 64, 65, 67, 69, 71, 72]) await tone(mtof(n), 0.25, { type: 'triangle' });`
  },
  {
    name: 'chord',
    code: `chord([60, 64, 67, 72].map(mtof), 1.5, { type: 'sawtooth', gain: 0.15 });
await sleep(1600);`
  },
  {
    name: 'sweep',
    code: `const o = webosc({ type: 'sine', frequency: 100 });
o.connect(ctx().destination);
o.start();
o.frequency.exponentialRampToValueAtTime(2000, ctx().currentTime + 2);
await sleep(2100);
o.stop();`
  },
  {
    name: 'filtered noise',
    code: `const c = ctx();
const b = c.createBuffer(1, c.sampleRate * 2, c.sampleRate);
const d = b.getChannelData(0);
for(let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
const s = new AudioBufferSourceNode(c, { buffer: b });
const f = new BiquadFilterNode(c, { type: 'bandpass', Q: 8, frequency: 300 });
const g = new GainNode(c, { gain: 0.4 });
s.connect(f).connect(g).connect(c.destination);
f.frequency.exponentialRampToValueAtTime(4000, c.currentTime + 2);
s.start();
await sleep(2100);`
  },
  {
    name: 'instrument (js blocks)',
    code: `const inst = instrument(() => chain(
  osc({ type: 'saw' }),
  biquad({ freq: 1800, q: 2 }),
  adsr({ a: 0.01, d: 0.2, s: 0.5, r: 0.4 })
), { voices: 4 });
const h = play(inst);
for(const n of [60, 64, 67, 72]) {
  inst.noteOn(mtof(n));
  await sleep(350);
  inst.noteOff(mtof(n));
}
await sleep(600);
h.stop();`
  },
  {
    name: 'fm bell (js blocks)',
    code: `const voice = () => {
  const mod = chain(osc({ ratio: 3.5 }), adsr({ a: 0.001, d: 0.5, s: 0, r: 0.3 }));
  return chain(osc({ fm: 600 }).from(mod), adsr({ a: 0.001, d: 1.2, s: 0, r: 0.5 }));
};
const bell = instrument(voice, { voices: 4 });
const h = play(bell);
for(const n of [72, 76, 79, 84]) { bell.noteOn(mtof(n)); await sleep(400); }
await sleep(1500);
h.stop();`
  },
  {
    name: 'stk + sndobj + web audio',
    code: `/* needs the stk and sndobj modules (qjsm); the browser has neither */
const { block, sr } = config;
const clar = stk('Clarinet', { args: [100] });
const formant = sndobj(src => new lib.sndobj.Reson(1200, 600, src, null, null, block, sr));
const node = chain(clar, formant, gain({ gain: 0.8 }));

const c = ctx();
const bus = new GainNode(c);
const echo = new DelayNode(c, { delayTime: 0.3 });
const fb = new GainNode(c, { gain: 0.4 });
bus.connect(c.destination);
bus.connect(echo);
echo.connect(fb);
fb.connect(echo);
echo.connect(c.destination);

const h = play(node, { out: bus });
for(const n of [57, 60, 64]) { clar.noteOn(mtof(n), 0.8); await sleep(500); clar.noteOff(); await sleep(100); }
await sleep(1200);
h.stop();`
  },
  {
    name: 'random instruments',
    code: `/* four random instruments; the same seed gives the same four */
const rng = makeRng(2026);

for(let i = 0; i < 4; i++) {
  const spec = randomSpec({ rng });

  console.log(i, describe(spec));
  await audition(spec, { freq: mtof(57 + 3 * i), dur: 1 });
}`
  },
  {
    name: 'evolve to a goal',
    code: `/* breed instruments toward a bright, short sound at 220 Hz; scores are
   minus the log distance to the goal, 0 is a match */
const pop = new Population({ size: 12, rng: makeRng(5) });
const goal = fitnessGoal({ centroid: 2500, decay: 0.15 }, { dur: 0.4 });

await pop.run(goal, 6, (p, g) => console.log('generation', g, 'best', p.best().fitness.toFixed(2)));
console.log(pop.table());
console.log(JSON.stringify(pop.best().spec));
await audition(pop.best());`
  },
  {
    name: 'breed by ear',
    code: `/* listen to eight, then score them yourself and breed:
     pop.rate(3, 5); pop.rate(6, 4); pop.next(); await tour(pop)
   unrated individuals count as worst */
globalThis.pop = new Population({ size: 8, rng: makeRng(1) });
await tour(pop, { dur: 0.8 });
console.log(pop.table());`
  }
];
