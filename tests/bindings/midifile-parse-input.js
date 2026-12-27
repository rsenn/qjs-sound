// midifile-parse-input: input validation for parse (M2)
// Tests that parse throws correct errors for bad input types and non-MIDI files.
import * as midifile from 'midifile';
import * as tinytest from '../tinytest.js';

const { assert, eq, tests } = tinytest;

tests({
  'parse(5) throws TypeError'() {
    let msg = '';
    try {
      midifile.parse(5);
    } catch(e) {
      msg = e.message;
    }
    assert(msg.includes('ArrayBuffer or a TypedArray'), 'got "' + msg + '"');
  },

  'parse("x") throws TypeError'() {
    let msg = '';
    try {
      midifile.parse("x");
    } catch(e) {
      msg = e.message;
    }
    assert(msg.includes('ArrayBuffer or a TypedArray'), 'got "' + msg + '"');
  },

  'parse(new Uint8Array(3)) throws "not a MIDI file"'() {
    let msg = '';
    try {
      midifile.parse(new Uint8Array(3));
    } catch(e) {
      msg = e.message;
    }
    eq('not a MIDI file', msg);
  },

  'parse(new ArrayBuffer(20)) throws "not a MIDI file"'() {
    let msg = '';
    try {
      midifile.parse(new ArrayBuffer(20));
    } catch(e) {
      msg = e.message;
    }
    eq('not a MIDI file', msg);
  },

  'parse(bytes.subarray(2)) of a non-MThd array throws "not a MIDI file"'() {
    // A valid MThd header is at least 14 bytes: "MThd" + 4-byte length + format + ntrk + division
    const nonMthd = new Uint8Array([0, 0, 0, 0, 0, 0, 0, 6, 0, 0, 0, 1, 0, 96]);
    let msg = '';
    try {
      midifile.parse(nonMthd.subarray(2));
    } catch(e) {
      msg = e.message;
    }
    eq('not a MIDI file', msg);
  },

  'Uint8Array view with byteOffset 4 over a bigger buffer that holds a real header at offset 4 gets past the check'() {
    // Build a buffer with 4 bytes of garbage, then a valid MThd header
    const validHeader = Uint8Array.of(0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 0, 0, 1, 0, 96);
    const buffer = new Uint8Array(4 + validHeader.length);
    buffer.set(validHeader, 4);
    const view = new Uint8Array(buffer.buffer, 4, validHeader.length); // byteOffset=4
    let msg = '';
    try {
      // This should get past the "not a MIDI file" check (though it may fail later for other reasons)
      midifile.parse(view);
    } catch(e) {
      msg = e.message;
    }
    // The key is that it does NOT say "not a MIDI file" - it found the MThd at offset 4
    assert(!msg.includes('not a MIDI file'), 'should not say "not a MIDI file", got "' + msg + '"');
  },

  'SMPTE codes give fps and tpf'() {
    for(const [code, fps] of [[-24, 24], [-25, 25], [-29, 29.97], [-30, 30]]) {
      const bytes = Uint8Array.of(0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 0, 0, 0, code & 255, 40);

      eq(JSON.stringify({ fps, tpf: 40 }), JSON.stringify(midifile.parse(bytes).song.smpte));
    }
  },

  'a format 1 file without tracks gives an empty Song'() {
    const bytes = Uint8Array.of(0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 1, 0, 0, 0, 96);

    eq('{"format":1,"ppq":96,"tracks":[]}', JSON.stringify(midifile.parse(bytes).song));
  },

  'not a MIDI file and strict warnings are a plain Error'() {
    const truncated = Uint8Array.of(0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 0, 0, 1, 0, 96);

    for(const call of [() => midifile.parse(new Uint8Array(20)), () => midifile.parse(truncated, { strict: true })]) {
      let error;

      try {
        call();
      } catch(e) {
        error = e;
      }

      eq(Error, error && error.constructor);
    }
  },

  'a throwing strict getter is passed on'() {
    let msg = '';

    try {
      midifile.parse(new Uint8Array(20), {
        get strict() {
          throw new Error('from the getter');
        }
      });
    } catch(e) {
      msg = e.message;
    }

    eq('from the getter', msg);
  },

  'setters on Object.prototype do not run'() {
    const bytes = Uint8Array.of(0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 0x4d, 0x54, 0x72, 0x6b, 0, 0, 0, 8, 0, 0x90, 60, 64, 0, 0xff, 0x2f, 0);
    const names = ['tick', 'end', 'events', 'format', 'song'];
    let ran = 0;

    for(const name of names) Object.defineProperty(Object.prototype, name, { set: () => ran++, configurable: true });

    const { song } = midifile.parse(bytes);

    for(const name of names) delete Object.prototype[name];

    eq(0, ran);
    eq(0, song.tracks[0].events[0].tick);
  }
});
