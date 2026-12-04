// aubio-tempo-exported: AubioTempo is exported and processes a hop.
import { AubioTempo } from 'aubio';
import * as tinytest from '../tinytest.js';

const { assert, eq, tests } = tinytest;

tests({
  'AubioTempo is exported and tagged'() {
    const t = new AubioTempo('default', 1024, 256, 44100);
    eq(Object.prototype.toString.call(t), '[object AubioTempo]');
  },

  'AubioTempo.process returns a length-1 Float32Array'() {
    const t = new AubioTempo('default', 1024, 256, 44100);
    const r = t.process(new Float32Array(256));
    assert(r instanceof Float32Array);
    eq(r.length, 1);
    eq(t.bpm, 0);
  },

  'AubioTempo.process rejects a wrong hop length'() {
    const t = new AubioTempo('default', 1024, 256, 44100);
    let err;
    try { t.process(new Float32Array(100)); } catch(e) { err = e; }
    assert(err instanceof RangeError);
  },
});
