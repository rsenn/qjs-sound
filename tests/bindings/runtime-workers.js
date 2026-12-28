// a module stays usable after an os.Worker, a second JSRuntime, imported it.
// one process per module:
//
//   qjsm tests/bindings/runtime-workers.js sndfile
import * as os from 'os';
import * as std from 'std';

const TIMEOUT_MS = 5000;

const AUBIO_ARGS = {
  AubioNotes: ['default', 256, 256, 44100],
  AubioOnset: ['default', 256, 256, 44100],
  AubioPitch: ['default', 256, 256, 44100],
  AubioTempo: ['default', 1024, 256, 44100],
};

// new.target without a prototype object: the constructor picks its own
function construct(ctor, args) {
  const target = function() {};

  target.prototype = null;
  return Reflect.construct(ctor, args, target);
}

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
  aubio: {
    setup(module) {
      const protos = {};

      for(const [name, args] of Object.entries(AUBIO_ARGS)) protos[name] = Object.getPrototypeOf(new module[name](...args));

      return protos;
    },
    check(module, protos) {
      for(const [name, args] of Object.entries(AUBIO_ARGS)) {
        const obj = new module[name](...args);

        assert(Object.getPrototypeOf(obj) === protos[name], name + ' prototype of this context');
        assert(protos[name] === module[name].prototype, name + ' is Class.prototype');
        assert(Object.getPrototypeOf(construct(module[name], args)) === protos[name], name + ' fallback prototype');
      }
    },
  },
  portaudio: {
    setup({ Pa_Initialize, PaDeviceInfo, HostApiInfo, devices, hostApis }) {
      Pa_Initialize();

      const device = Object.getPrototypeOf(new PaDeviceInfo());
      const hostApi = Object.getPrototypeOf(new HostApiInfo());

      return { device, hostApi, devices, hostApis };
    },
    check({ Pa_Terminate, PaDeviceInfo, HostApiInfo }, { device, hostApi, devices, hostApis }) {
      assert(Object.getPrototypeOf(new PaDeviceInfo()) === device, 'PaDeviceInfo prototype');
      assert(Object.getPrototypeOf(new HostApiInfo()) === hostApi, 'HostApiInfo prototype');

      if(devices.length) assert(Object.getPrototypeOf(devices[0]) === device, 'devices[0] prototype');
      else console.log('skip: no audio device');

      if(hostApis.length) assert(Object.getPrototypeOf(hostApis[0]) === hostApi, 'hostApis[0] prototype');

      Pa_Terminate();
    },
  },
  portmidi: {
    setup({ initialize, countDevices, getDeviceInfo, devices }) {
      initialize();

      const list = Object.getPrototypeOf(devices);
      const info = countDevices() > 0 ? Object.getPrototypeOf(getDeviceInfo(0)) : null;

      return { list, info };
    },
    check({ terminate, countDevices, getDeviceInfo, devices, PortMidiStream }, { list, info }) {
      let opened = false;

      assert(Object.getPrototypeOf(devices) === list, 'devices prototype');

      if(info) {
        assert(Object.getPrototypeOf(getDeviceInfo(0)) === info, 'getDeviceInfo(0) prototype');
        assert(Object.getPrototypeOf(devices[0]) === info, 'devices[0] prototype');
      }

      for(let id = 0; id < countDevices() && !opened; id++) {
        if(!getDeviceInfo(id).output) continue;

        const stream = PortMidiStream.openOutput(id);

        assert(Object.getPrototypeOf(stream) === PortMidiStream.prototype, 'stream prototype');
        stream.close();
        opened = true;
      }

      if(!opened) console.log('skip: no MIDI output device');

      terminate();
    },
  },
  rubberband: {
    setup({ RubberBandStretcher }) {
      return Object.getPrototypeOf(new RubberBandStretcher(44100, 1));
    },
    check({ RubberBandStretcher }, proto) {
      assert(Object.getPrototypeOf(new RubberBandStretcher(44100, 1)) === proto, 'prototype of this context');
    },
  },
  samplerate: {
    setup({ SampleRateConverter, SRC_SINC_BEST_QUALITY }) {
      return Object.getPrototypeOf(new SampleRateConverter(SRC_SINC_BEST_QUALITY, 1));
    },
    check({ SampleRateConverter, SRC_SINC_BEST_QUALITY }, proto) {
      const converter = new SampleRateConverter(SRC_SINC_BEST_QUALITY, 1);

      assert(Object.getPrototypeOf(converter) === proto, 'prototype of this context');
      assert(converter.channels === 1, 'channels');
    },
  },
  soundtouch: {
    setup({ SoundTouch }) {
      return Object.getPrototypeOf(new SoundTouch());
    },
    check({ SoundTouch }, proto) {
      const st = new SoundTouch(44100, 1);

      assert(Object.getPrototypeOf(st) === proto, 'prototype of this context');
      assert(st.channels === 1, 'channels');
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
