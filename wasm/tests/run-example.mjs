// Runs an unmodified example script of examples/ under node on the wasm build (the same import rewrite web/qjs-worker.js does).
//
//   node wasm/tests/run-example.mjs [--tone name] [--put name=hostfile] <em-sound.js> <examples/script.js> [args...]
//
// --tone name writes a 0.25 s, 8 kHz, mono, 16-bit WAV of a 440 Hz sine into the wasm's file system (an input for
// the examples that take a file); --put copies a host file in. Files the script leaves in the file system are listed.
//
// 'stk', 'sndobj', 'sndfile', 'samplerate' come from the wasm, 'std' and 'os' are small stand-ins; the exit status is the
// script's (std.exit). Files a script writes with std.open are kept in memory.
import { createRequire } from 'node:module';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';

const argv = process.argv.slice(2), puts = [], tones = [];
while(argv[0]?.startsWith('--')) {
  const opt = argv.shift(), value = argv.shift();
  if(opt == '--tone') tones.push(value);
  else if(opt == '--put') puts.push(value.split('='));
}
const [wasmJs, example, ...args] = argv;
const M = await createRequire(import.meta.url)(path.resolve(wasmJs))();

class Exit { constructor(code) { this.code = code; } }

const modules = {
  std: {
    open: () => { const chunks = []; return { write(b, o = 0, n = b.byteLength - o) { chunks.push(Buffer.from(b, o, n)); return n; }, close() {} }; },
    exit: code => { throw new Exit(code); },
    err: process.stderr, out: process.stdout
  },
  os: { sleep: ms => void Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, ms) }
};

for(const name of ['stk', 'sndobj', 'sndfile', 'samplerate'])
  try { modules[name] = M.qjsLoad(name); } catch(e) { /* not linked */ }

function tone(name) {
  const n = 2000, wav = Buffer.alloc(44 + n * 2);
  wav.write('RIFF', 0); wav.writeUInt32LE(36 + n * 2, 4); wav.write('WAVEfmt ', 8); wav.writeUInt32LE(16, 16);
  wav.writeUInt16LE(1, 20); wav.writeUInt16LE(1, 22); wav.writeUInt32LE(8000, 24); wav.writeUInt32LE(16000, 28);
  wav.writeUInt16LE(2, 32); wav.writeUInt16LE(16, 34); wav.write('data', 36); wav.writeUInt32LE(n * 2, 40);
  for(let i = 0; i < n; i++) wav.writeInt16LE(Math.round(0.5 * 32767 * Math.sin(2 * Math.PI * 440 * i / 8000)), 44 + i * 2);
  M.FS.writeFile('/' + name, wav);
}

for(const name of tones) tone(name);
for(const [name, host] of puts) M.FS.writeFile('/' + name, fs.readFileSync(host));

M.qjsMirrorIn?.(false); // as web/qjs-worker.js
globalThis.__qjs = modules;
globalThis.scriptArgs = ['x', ...args];

const names = '(std|os|stk|sndobj|sndfile|samplerate)';
const src = fs.readFileSync(example, 'utf8')
  .replace(new RegExp(`import \\* as (\\w+) from ['"]${names}['"];?`, 'g'), "const $1 = __qjs['$2'];")
  .replace(new RegExp(`import \\{([^}]*)\\} from ['"]${names}['"];?`, 'g'), (m, n, mod) => `const {${n.replace(/ as /g, ': ')}} = __qjs['${mod}'];`)
  .replace(/import\.meta\.url/g, JSON.stringify('file:///examples/' + path.basename(example)));

const tmp = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'qjs-example-')), path.basename(example));
fs.writeFileSync(tmp, src);

const listed = () => M.FS.readdir('/').filter(n => n[0] != '.' && M.FS.isFile(M.FS.stat('/' + n).mode)).map(n => `${n} (${M.FS.stat('/' + n).size} bytes)`);
let code = 0;

try {
  await import(tmp);
} catch(e) {
  if(!(e instanceof Exit)) throw e;
  code = e.code;
}

if(process.env.QJS_STATS) console.log('qjs stats', JSON.stringify(M.qjsStats()));
console.log('files:', listed().join(', '));
process.exit(code);
