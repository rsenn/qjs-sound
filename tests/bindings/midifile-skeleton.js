// midifile-skeleton: the module loads, links midifile and exports the planned
// names; parse() and write() are not written yet and throw.
import * as midifile from 'midifile';
import * as tinytest from '../tinytest.js';

const { assert, eq, tests } = tinytest;

tests({
  'exports parse, write and probe'() {
    for(const name of ['parse', 'write', 'probe']) eq('function', typeof midifile[name]);
  },

  'probe reaches the linked library: header, track header, one note'() {
    eq(14 + 8 + 4 + 4, midifile.probe());
  },

  'parse validates input type and throws TypeError for bad input'() {
    let msg = '';
    try {
      midifile.parse(5);
    } catch(e) {
      msg = e.message;
    }
    assert(/bytes must be an ArrayBuffer or a TypedArray/.test(msg), 'got "' + msg + '"');
  },

  'parse validates input and throws not a MIDI file for bad data'() {
    let msg = '';
    try {
      midifile.parse(new Uint8Array(14));
    } catch(e) {
      msg = e.message;
    }
    eq('not a MIDI file', msg);
  },

  'write validates song object'() {
    let msg = '';
    try {
      midifile.write({});
    } catch(e) {
      msg = e.message;
    }
    assert(/song\.tracks must be an array/.test(msg), 'got "' + msg + '"');
  }
});
