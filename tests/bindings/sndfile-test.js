// sndfile-test: SndFile read path (open, getters, read, seek, close), the
// SF_* constants, and the write path.
import * as sf from 'sndfile';
import * as tinytest from '../tinytest.js';

const { assert, assertStrictEquals, eq, fail, tests } = tinytest;

const TEST_WAV = '/tmp/qjs-sndfile-test-input.wav';
const FRAMES = 4410;

// one 100 ms, 440 Hz mono tone at 44100 Hz, written through the binding
{
  const w = new sf.SndFile(TEST_WAV, sf.SFM_WRITE, {
    samplerate: 44100,
    channels: 1,
    format: sf.SF_FORMAT_WAV | sf.SF_FORMAT_PCM_16,
  });
  const tone = new Float32Array(FRAMES);
  for(let i = 0; i < FRAMES; i++) tone[i] = 0.5 * Math.sin((2 * Math.PI * 440 * i) / 44100);
  w.write(tone, FRAMES);
  w.close();
}

tests({
  'SndFile construction and toStringTag (read)'() {
    const f = new sf.SndFile(TEST_WAV, sf.SFM_READ);
    eq(Object.prototype.toString.call(f), '[object SndFile]');
    f.close();
  },

  'SndFile getters on a read file'() {
    const f = new sf.SndFile(TEST_WAV, sf.SFM_READ);
    assert(typeof f.frames === 'number' || typeof f.frames === 'bigint');
    eq(Number(f.frames), FRAMES);
    eq(f.samplerate, 44100);
    eq(f.channels, 1);
    assert(typeof f.samplerate === 'number');
    assert(typeof f.channels === 'number');
    assert(typeof f.format === 'number');
    assert(typeof f.sections === 'number');
    assert(typeof f.seekable === 'boolean');
    f.close();
  },

  'SndFile.read with Float32Array'() {
    const f = new sf.SndFile(TEST_WAV, sf.SFM_READ);
    const buf = new Float32Array(1000);
    const n = f.read(buf, 1000);
    assert(typeof n === 'number' || typeof n === 'bigint');
    eq(Number(n), 1000);
    assert(Math.abs(buf[10] - 0.5 * Math.sin((2 * Math.PI * 440 * 10) / 44100)) < 1e-3, 'sample 10 ' + buf[10]);
    f.close();
  },

  'SndFile.read with Int16Array'() {
    const f = new sf.SndFile(TEST_WAV, sf.SFM_READ);
    const buf = new Int16Array(1000);
    const n = f.read(buf, 1000);
    assert(typeof n === 'number' || typeof n === 'bigint');
    assert(n >= 0);
    assert(n <= 1000);
    f.close();
  },

  'SndFile.read rejects a Uint8Array (element kind mismatch)'() {
    const f = new sf.SndFile(TEST_WAV, sf.SFM_READ);
    let threw = false;
    try {
      f.read(new Uint8Array(1000));
    } catch (e) {
      threw = true;
      assert(e instanceof Error, 'expected Error, got ' + e);
    }
    assert(threw, 'read(Uint8Array) should throw');
    f.close();
  },

  'SndFile.seek with SEEK_SET'() {
    const f = new sf.SndFile(TEST_WAV, sf.SFM_READ);
    const pos = f.seek(0, sf.SEEK_SET);
    eq(pos, 0);
    const pos2 = f.seek(100, sf.SEEK_SET);
    assert(typeof pos2 === 'number' || typeof pos2 === 'bigint');
    f.close();
  },

  'SndFile.seek with SEEK_CUR'() {
    const f = new sf.SndFile(TEST_WAV, sf.SFM_READ);
    const pos = f.seek(5, sf.SEEK_CUR);
    assert(typeof pos === 'number' || typeof pos === 'bigint');
    f.close();
  },

  'SndFile.close is idempotent'() {
    const f = new sf.SndFile(TEST_WAV, sf.SFM_READ);
    f.close();
    f.close();
  },

  'SndFile methods after close throw'() {
    const f = new sf.SndFile(TEST_WAV, sf.SFM_READ);
    f.close();
    let threw = false;
    try {
      f.read(new Float32Array(100));
    } catch (e) {
      threw = true;
      assert(e instanceof TypeError, 'expected TypeError, got ' + e);
    }
    assert(threw, 'read after close should throw');
  },

  'SndFile.open non-existent file throws InternalError'() {
    let threw = false;
    try {
      new sf.SndFile('/tmp/does-not-exist-12345.wav', sf.SFM_READ);
    } catch (e) {
      threw = true;
      assert(e instanceof Error, 'expected Error, got ' + typeof e);
      assert(e.name === 'InternalError', 'expected InternalError, got ' + e.name);
    }
    assert(threw, 'opening missing file should throw');
  },

  'SF format constants are present'() {
    assert(typeof sf.SF_FORMAT_WAV === 'number');
    assert(typeof sf.SF_FORMAT_AIFF === 'number');
    assert(typeof sf.SF_FORMAT_PCM_16 === 'number');
    assert(typeof sf.SF_FORMAT_FLOAT === 'number');
    assert(typeof sf.SF_FORMAT_DOUBLE === 'number');
    assert(typeof sf.SFM_READ === 'number');
    assert(typeof sf.SFM_WRITE === 'number');
    assert(typeof sf.SFM_RDWR === 'number');
    assert(typeof sf.SEEK_SET === 'number');
    assert(typeof sf.SEEK_CUR === 'number');
    assert(typeof sf.SEEK_END === 'number');
  },

  'SndFile.info static method'() {
    const info = sf.SndFile.info(TEST_WAV);
    assert(typeof info.frames === 'number' || typeof info.frames === 'bigint');
    assert(typeof info.samplerate === 'number');
    assert(typeof info.channels === 'number');
    assert(typeof info.format === 'number');
    assert(typeof info.sections === 'number');
    assert(typeof info.seekable === 'boolean');
  },

  'write mode with an info object creates a readable file'() {
    const path = '/tmp/qjs-sndfile-write-test.wav';
    const w = new sf.SndFile(path, sf.SFM_WRITE, {
      samplerate: 22050,
      channels: 1,
      format: sf.SF_FORMAT_WAV | sf.SF_FORMAT_PCM_16,
    });
    w.close();
    const info = sf.SndFile.info(path);
    assert(info.samplerate === 22050, 'samplerate ' + info.samplerate);
    assert(info.channels === 1, 'channels ' + info.channels);
  },

  'write mode with a non-object info throws TypeError'() {
    let err;
    try {
      new sf.SndFile('/tmp/qjs-sndfile-write-test2.wav', sf.SFM_WRITE, 5);
    } catch(e) {
      err = e;
    }
    assert(err instanceof TypeError, 'expected TypeError, got ' + err);
  },
});