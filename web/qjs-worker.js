// Dedicated Worker that runs an unmodified qjs-sound example script on the wasm build.
//
//   const w = new Worker('qjs-worker.js');
//   w.postMessage({ src, name: 'tr909bassdrum-test.js', args: [], ring: <SharedArrayBuffer|null> });
//
// Messages out: { src, name, args, files: [{ name, bytes }], ring, ringIn, midi, net }: the script, and the SharedArrayBuffers for audio, MIDI and network.
// Messages back: { log }, { file: path, bytes }, { midiOut: { port, bytes } }, { net: { op, ... } }, { done: exitCode }
// or { error }.
// The script keeps its blocking loops: RtWvOut.tick blocks (Atomics.wait) while the audio ring is
// full, os.sleep waits the same way. `import ... from 'std'|'os'|'stk'|'sndobj'` is rewritten to
// the objects built below (stk, sndobj, sndfile, samplerate from the wasm; std and os are stand-ins); `import.meta.url` becomes file:///examples/<name>.
importScripts('/build/wasm/em-sound.js');
globalThis.__dynImport = (spec) => Promise.reject(new Error('import(' + spec + '): not available in the browser build'));

const post = (m, t) => postMessage(m, t || []);
const sleepCell = new Int32Array(new SharedArrayBuffer(4));

class Exit { constructor(code) { this.code = code; } }

function makeStd() {
  return {
    open(path, mode) {
      const chunks = [];
      return {
        write(buf, off = 0, len = buf.byteLength - off) { chunks.push(new Uint8Array(buf, off, len).slice()); return len; },
        close() {
          const bytes = new Uint8Array(chunks.reduce((n, c) => n + c.length, 0));
          let o = 0;
          for(const c of chunks) { bytes.set(c, o); o += c.length; }
          post({ file: path, bytes }, [bytes.buffer]);
        }
      };
    },
    exit(code) { throw new Exit(code); },
    err: { puts: s => post({ log: String(s) }), printf: s => post({ log: String(s) }) },
    out: { puts: s => post({ log: String(s) }), printf: s => post({ log: String(s) }) }
  };
}

const makeOs = () => ({ sleep: ms => void Atomics.wait(sleepCell, 0, 0, ms) });

function rewrite(src, name) {
  const mod = "(std|os|stk|sndobj|sndfile|samplerate)";
  return src
    .replace(/^#!.*/, '//') // a shebang line is not valid inside a function body
    .replace(new RegExp(`import \\* as (\\w+) from ['"]${mod}['"];?`, 'g'), "const $1 = __qjs['$2'];")
    .replace(new RegExp(`import \\{([^}]*)\\} from ['"]${mod}['"];?`, 'g'),
             (m, names, mod) => `const {${names.replace(/ as /g, ': ')}} = __qjs['${mod}'];`)
    // a dynamic import() has no file system behind it: it rejects, like a missing optional module
    .replace(/(^|[^.\w$])import\(/g, '$1__dynImport(')
    .replace(/import\.meta\.url/g, JSON.stringify('file:///examples/' + name));
}

// files the page picked go into the wasm's in-memory file system (cwd /); files a script creates or changes there
// come back as { file, bytes }
function putFiles(M, files) {
  for(const { name, bytes } of files)
    M.FS.writeFile('/' + name.replace(/[\\/]/g, '_'), new Uint8Array(bytes));
}

const snapshot = M => new Map(M.FS.readdir('/').filter(n => n[0] != '.' && M.FS.isFile(M.FS.stat('/' + n).mode)).map(n => [n, M.FS.stat('/' + n).mtime.getTime()]));

function collect(M, before) {
  for(const [n, mtime] of snapshot(M))
    if(before.get(n) !== mtime) {
      const bytes = M.FS.readFile('/' + n);
      post({ file: n, bytes }, [bytes.buffer]);
    }
}

onmessage = async ({ data: { src, name, args = [], ring, ringIn, midi, net, files = [] } }) => {
  let M, before;
  try {
    globalThis.__qjsAudio = ring ? { sab: ring } : null;
    globalThis.__qjsAudioIn = ringIn ? { sab: ringIn } : null;
    globalThis.__qjsMidi = midi ? { sab: midi } : null;
    globalThis.__qjsNet = net ? { sab: net } : null;
    M = await createQjs({
      locateFile: f => '/build/wasm/' + f,
      print: s => post({ log: s }),
      printErr: s => post({ log: s })
    });
    // JS writes into a StkFrames.buffer / sndobj array mirror never reach C (no example does that); entering C skips
    // comparing every live mirror word by word, the main cost of a call otherwise
    M.qjsMirrorIn?.(false);
    globalThis.__qjs = { std: makeStd(), os: makeOs() };
    for(const name of ['stk', 'sndobj', 'sndfile', 'samplerate'])
      try { __qjs[name] = M.qjsLoad(name); } catch(e) { /* not linked into this build */ }
    globalThis.scriptArgs = ['x', ...args];
    globalThis.console = { log: (...a) => post({ log: a.join(' ') }), warn: (...a) => post({ log: a.join(' ') }), error: (...a) => post({ log: a.join(' ') }) };

    putFiles(M, files);
    before = snapshot(M);

    // an async function body, not a blob module: top-level await works, and a syntax error says what and where
    await new (Object.getPrototypeOf(async function() {}).constructor)(rewrite(src, name))();
    collect(M, before);
    post({ done: 0 });
  } catch(e) {
    if(e instanceof Exit) {
      collect(M, before);
      post({ done: e.code });
    }
    else post({ error: String(e && e.stack || e) });
  }
};
