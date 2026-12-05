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

  'parse and write say they are not implemented'() {
    for(const f of [() => midifile.parse(new Uint8Array(14)), () => midifile.write({})]) {
      let msg = '';

      try {
        f();
      } catch(e) {
        msg = e.message;
      }
      assert(/not implemented/.test(msg), 'got "' + msg + '"');
    }
  }
});
