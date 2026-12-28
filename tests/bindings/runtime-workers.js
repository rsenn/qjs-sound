// a module stays usable after an os.Worker, a second JSRuntime, imported it.
// one process per module:
//
//   qjsm tests/bindings/runtime-workers.js sndfile
import * as os from 'os';
import * as std from 'std';

const TIMEOUT_MS = 5000;

// per module: setup() runs before the worker starts, check() after it ended
const cases = {
  sndfile: {
    setup({ SndFile, SF_FORMAT_WAV, SF_FORMAT_PCM_16, SFM_WRITE, SFM_READ }) {
      const path = '/tmp/qjs-sound-runtime-workers.wav';
      const info = { samplerate: 44100, channels: 1, format: SF_FORMAT_WAV | SF_FORMAT_PCM_16 };

      new SndFile(path, SFM_WRITE, info).close();

      const file = new SndFile(path, SFM_READ);
      const proto = Object.getPrototypeOf(file);

      file.close();
      return { path, proto };
    },
    check({ SndFile, SFM_READ }, { path, proto }) {
      const file = new SndFile(path, SFM_READ);

      assert(Object.getPrototypeOf(file) === proto, 'prototype of this context');
      assert(file.channels === 1, 'channels');
      file.close();
      os.remove(path);
    },
  },
  labsound: {
    setup({ OfflineAudioContext }) {
      return new OfflineAudioContext(1, 128, 44100);
    },
    check({ GainNode }, context) {
      const gain = context.createGain();

      assert(gain.constructor === GainNode, 'constructor of this context');
      assert('gain' in gain, 'gain property');
    },
  },
};

function assert(ok, what) {
  if(!ok) throw new Error('failed: ' + what);
}

function fail(error) {
  console.log(error.message + '\n' + error.stack);
  std.exit(1);
}

async function workerMain() {
  const parent = os.Worker.parent;

  parent.onmessage = async ({ data: name }) => {
    try {
      await import(name);
      parent.postMessage('ok');
    } catch(error) {
      parent.postMessage(error.message);
    }
    parent.onmessage = null;
  };
}

async function main(name) {
  const test = cases[name];

  assert(test, 'known module name, got ' + name);

  const module = await import(name);
  const state = test.setup(module);
  const worker = new os.Worker('./runtime-workers.js');
  const timer = os.setTimeout(() => fail(new Error('no answer from the worker')), TIMEOUT_MS);

  worker.onmessage = ({ data }) => {
    try {
      assert(data === 'ok', 'import in the worker: ' + data);
      worker.onmessage = null;
      os.clearTimeout(timer);
      os.sleep(300); // lets the worker's runtime go away

      test.check(module, state);
      std.gc();
      console.log(name + ': ok');
    } catch(error) {
      fail(error);
    }
  };
  worker.postMessage(name);
}

if(os.Worker.parent) workerMain();
else main(scriptArgs[1]).catch(fail);
