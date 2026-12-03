/*
 * breed.js - the page logic of lab/breed.html: a grid of instruments to
 * play and rate, and a button that breeds the next generation.
 *
 * The instruments are graphs of plain JS blocks and, when the wasm build
 * exists (build/wasm/em-sound.js), real STK and SndObj units. Each is
 * rendered once as a note and played back as an AudioBuffer.
 */
import { config } from './graph.js';
import { loadModules } from './adapters.js';
import { registerModules, kinds } from './evolve.js';
import { loadWasm } from './web-modules.js';
import { Breeder } from './breeder.js';

const $ = id => document.getElementById(id);
const STORE = 'qjs-sound-breeder';
const NOTES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const mtof = n => 440 * 2 ** ((n - 69) / 12);

let breeder;
let audio;
let current; /* { i, source } of the instrument that plays */

const h = (tag, attrs = {}, ...kids) => {
  const e = Object.assign(document.createElement(tag), attrs);

  e.append(...kids);

  return e;
};

/* ---------- start: modules, then the population ---------- */

const status = (text, err = false) => {
  $('status').textContent = text;
  $('status').className = err ? 'err' : '';
};

let given;
let info;

try {
  given = await loadWasm();
} catch(e) {
  info = `plain JS blocks only: ${e.message}`;
}

registerModules(await loadModules(given));

const names = [...kinds.keys()];

if(given) info = `wasm: ${names.filter(k => k.startsWith('stk.')).length} stk and ${names.filter(k => k.startsWith('sndobj.')).length} sndobj kinds, ${names.length} in all`;

status(info, !given);

for(let n = 36; n <= 84; n++) $('note').add(new Option(`${NOTES[n % 12]}${Math.floor(n / 12) - 1}  ${mtof(n).toFixed(0)} Hz`, n, n == 57, n == 57));

function readNote() {
  return { freq: mtof(+$('note').value), dur: +$('dur').value };
}

function save() {
  try {
    localStorage.setItem(STORE, JSON.stringify(breeder));
  } catch(e) {}
}

try {
  const s = localStorage.getItem(STORE);

  if(s) breeder = Breeder.fromJSON(s);
} catch(e) {}

breeder ??= new Breeder({ note: readNote() });

/* ---------- the grid ---------- */

function setNote({ freq, dur }) {
  $('note').value = String(Math.round(69 + 12 * Math.log2(freq / 440)));
  $('dur').value = String(dur);
}

function stars(i) {
  const box = h('span', { className: 'stars' });
  const score = breeder.individuals[i].fitness ?? 0;

  for(let s = 1; s <= 5; s++) {
    const b = h('button', { textContent: '★', title: `${s} star${s > 1 ? 's' : ''}`, className: s <= score ? 'on' : '' });

    b.onclick = () => {
      breeder.rate(i, score == s ? null : s);
      save();
      draw();
    };
    box.append(b);
  }

  return box;
}

/* gain that brings the peak of pcm to 0.6, at most 20x: loudness should not decide the rating */
function levelOf(pcm) {
  let peak = 0;

  for(const v of pcm) peak = Math.max(peak, Math.abs(v));

  return peak > 1e-4 ? Math.min(20, 0.6 / peak) : 1;
}

function wave(canvas, pcm) {
  const w = (canvas.width = 480);
  const hgt = (canvas.height = 112);
  const g = canvas.getContext('2d');
  const per = pcm.length / w;
  const level = levelOf(pcm);

  g.fillStyle = getComputedStyle(document.body).getPropertyValue('--accent');

  for(let x = 0; x < w; x++) {
    let lo = 0;
    let hi = 0;

    for(let k = Math.floor(x * per); k < Math.floor((x + 1) * per); k++) {
      lo = Math.min(lo, pcm[k] * level);
      hi = Math.max(hi, pcm[k] * level);
    }

    const y0 = (1 - Math.min(1, hi)) * (hgt / 2);
    const y1 = (1 - Math.max(-1, lo)) * (hgt / 2);

    g.fillRect(x, y0, 1, Math.max(1, y1 - y0));
  }
}

async function draw() {
  const grid = $('grid');
  const { individuals } = breeder;

  grid.replaceChildren();
  $('next').disabled = !breeder.canBreed;
  $('back').disabled = !breeder.history.length;
  $('seed').placeholder = `seed ${breeder.seed}`;
  $('size').value = individuals.length;
  document.title = `Instrument breeder - generation ${breeder.generation}`;

  const canvases = individuals.map((x, i) => {
    const play = h('button', { textContent: '▶ play', title: `${(i + 1) % 10}` });
    const spec = h('div', { className: 'spec', textContent: breeder.describe(i), title: 'click to expand' });
    const wav = h('button', { className: 'small', textContent: 'wav', title: 'download the note as a WAV file' });
    const json = h('button', { className: 'small', textContent: 'json', title: 'copy the instrument spec' });
    const canvas = h('canvas');
    const card = h('div', { className: 'card', id: `card${i}` }, h('div', { className: 'top' }, h('span', { className: 'num', textContent: `#${i + 1} · ${breeder.size(i)} nodes` }), stars(i), play), canvas, spec, h('div', { className: 'top' }, wav, json));

    play.onclick = () => playIt(i);
    spec.onclick = () => spec.classList.toggle('open');
    wav.onclick = () => download(new Blob([breeder.wav(i)], { type: 'audio/wav' }), `instrument-g${breeder.generation}-${i + 1}.wav`);
    json.onclick = () => navigator.clipboard?.writeText(JSON.stringify(x.spec));
    grid.append(card);

    return canvas;
  });

  /* render one at a time so the page stays alive */
  const t = performance.now();

  for(const [i, c] of canvases.entries()) {
    await new Promise(r => setTimeout(r));

    if(i >= breeder.individuals.length) break;

    wave(c, breeder.pcm(i));
  }

  status(`${info} · rendered in ${(performance.now() - t).toFixed(0)} ms`, !given);
}

/* ---------- playing ---------- */

function stop() {
  if(!current) return;

  try {
    current.source.stop();
  } catch(e) {}

  $(`card${current.i}`)?.classList.remove('playing');
  current = undefined;
}

function playIt(i) {
  audio ??= new AudioContext({ sampleRate: config.sr });

  if(audio.state == 'suspended') audio.resume();

  stop();

  const pcm = breeder.pcm(i);
  const buf = audio.createBuffer(1, pcm.length, config.sr);
  const source = audio.createBufferSource();
  const gain = audio.createGain();

  buf.copyToChannel(pcm, 0);
  source.buffer = buf;
  gain.gain.value = levelOf(pcm);
  source.connect(gain).connect(audio.destination);
  source.onended = () => {
    if(current?.source == source) stop();
  };
  source.start();
  current = { i, source };
  $(`card${i}`)?.classList.add('playing');
}

/* ---------- controls ---------- */

function download(blob, name) {
  const a = h('a', { href: URL.createObjectURL(blob), download: name });

  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}

function next() {
  if(!breeder.canBreed) return;

  stop();
  breeder.next();
  save();
  draw();
}

function fresh() {
  stop();
  breeder = new Breeder({ size: +$('size').value || 12, seed: $('seed').value === '' ? undefined : +$('seed').value, note: readNote(), mutationRate: +$('mut').value });
  save();
  draw();
}

$('next').onclick = next;
$('fresh').onclick = fresh;
$('back').onclick = () => {
  stop();
  breeder.back();
  save();
  draw();
};
$('mut').oninput = () => (breeder.pop.mutationRate = +$('mut').value);
$('note').onchange = $('dur').onchange = () => {
  stop();
  breeder.note = readNote();
  save();
  draw();
};
$('save').onclick = () => download(new Blob([JSON.stringify(breeder, null, 1)], { type: 'application/json' }), `instruments-g${breeder.generation}.json`);
$('load').onclick = () => $('file').click();
$('file').onchange = async () => {
  try {
    breeder = Breeder.fromJSON(await $('file').files[0].text());
    setNote(breeder.note);
    $('mut').value = breeder.pop.mutationRate;
    stop();
    save();
    draw();
  } catch(e) {
    status(`cannot load: ${e.message}`, true);
  }

  $('file').value = '';
};
document.addEventListener('keydown', e => {
  if(e.target.matches('input, select')) return;

  if(e.key == 'Enter') next();
  else if(/^[0-9]$/.test(e.key) && (+e.key + 9) % 10 < breeder.individuals.length) playIt((+e.key + 9) % 10);
  else if(e.key == 'Escape') stop();
});

setNote(breeder.note);
$('mut').value = breeder.pop.mutationRate;

/* a hook for tests and for poking at it from the console */
globalThis.breed = { get breeder() { return breeder; }, playIt, next, draw };

await draw();
