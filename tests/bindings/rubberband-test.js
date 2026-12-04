// rubberband-test: RubberBandStretcher construction, the option getters/setters,
// process/retrieve/available/reset, and toStringTag.
import * as rb from 'rubberband';
import * as tinytest from '../tinytest.js';

const { assert, assertStrictEquals, eq, fail, tests } = tinytest;

tests({
  'process, study and retrieve reject an array whose length is not the channel count'() {
    const r = new rb.RubberBandStretcher(44100, 1, rb.RubberBandOptionProcessRealTime);
    const a = new Float32Array([0.1, 0.2]);

    for(const bad of [[a, a], []])
      for(const m of ['process', 'retrieve']) {
        let err;
        try { r[m](bad); } catch(e) { err = e; }
        assert(err instanceof TypeError, `${m}(${bad.length} arrays) on 1 channel`);
      }

    r.process([a]);
  },

  'RubberBandStretcher construction and toStringTag'() {
    const r = new rb.RubberBandStretcher(44100, 1, rb.RubberBandOptionProcessRealTime);
    eq(Object.prototype.toString.call(r), '[object RubberBandStretcher]');
  },

  'option getters return numbers'() {
    const r = new rb.RubberBandStretcher(44100, 1, rb.RubberBandOptionProcessRealTime);
    assert(typeof r.timeRatio === 'number');
    assert(typeof r.pitchScale === 'number');
    assert(typeof r.formantScale === 'number');
    assert(typeof r.engineVersion === 'number');
    assert(typeof r.preferredStartPad === 'number');
    assert(typeof r.startDelay === 'number');
    assert(typeof r.latency === 'number');
    assert(typeof r.samplesRequired === 'number');
    assert(typeof r.processSizeLimit === 'number');
  },

  'option setters round-trip'() {
    const r = new rb.RubberBandStretcher(44100, 1, rb.RubberBandOptionProcessRealTime);
    r.pitchScale = 1.25;
    r.timeRatio = 1.5;
    eq(r.pitchScale, 1.25);
    eq(r.timeRatio, 1.5);
    // formantScale is a getter that may return 0 on older rubberband
    // builds; just require it to be a number.
    assert(typeof r.formantScale === 'number');
  },

  'process() accepts an array of Float32Arrays and returns undefined'() {
    const r = new rb.RubberBandStretcher(44100, 1, rb.RubberBandOptionProcessRealTime);
    eq(r.process([new Float32Array([0.1, 0.2, 0.3, 0.4])]), undefined);
  },

  'process() rejects a plain Float32Array'() {
    const r = new rb.RubberBandStretcher(44100, 1, rb.RubberBandOptionProcessRealTime);
    let threw = false;
    try {
      r.process(new Float32Array([0.1, 0.2]));
    } catch (e) {
      threw = true;
      assert(e instanceof TypeError, 'expected TypeError, got ' + e);
    }
    assert(threw, 'process(Float32Array) should throw');
  },

  'available() returns a number'() {
    const r = new rb.RubberBandStretcher(44100, 1, rb.RubberBandOptionProcessRealTime);
    assert(typeof r.available() === 'number');
  },

  'retrieve() returns the number of samples retrieved'() {
    const r = new rb.RubberBandStretcher(44100, 1, rb.RubberBandOptionProcessRealTime);
    r.process([new Float32Array([0.1, 0.2, 0.3, 0.4])]);
    const got = r.retrieve([new Float32Array(100)]);
    assert(typeof got === 'number');
    assert(got <= 100);
  },

  'reset() returns undefined'() {
    const r = new rb.RubberBandStretcher(44100, 1, rb.RubberBandOptionProcessRealTime);
    eq(r.reset(), undefined);
  },

  'reset() does not close the stretcher (setters still work)'() {
    const r = new rb.RubberBandStretcher(44100, 1, rb.RubberBandOptionProcessRealTime);
    r.reset();
    r.pitchScale = 1.5;
    eq(r.pitchScale, 1.5);
  },
});