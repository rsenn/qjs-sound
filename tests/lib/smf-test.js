// smf-test: lib/smf.js on hand-built files: parse, write, the views, the
// pairing rule, SMPTE, sysex, damaged input. Runs on qjsm and node.
import * as tinytest from '../tinytest.js';

const { assert, assertStrictEquals, eq, tests } = tinytest;
const J = v => JSON.stringify(v, (k, x) => (x instanceof Uint8Array ? { u8: [...x] } : x));
const same = (a, b) => assertStrictEquals(J(a), J(b));

const u32 = n => [(n >>> 24) & 255, (n >>> 16) & 255, (n >> 8) & 255, n & 255];
const header = (format, ntrk, division) => [0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, format, 0, ntrk, division >> 8, division & 255];
const track = body => [0x4d, 0x54, 0x72, 0x6b, ...u32(body.length), ...body];
const file = (format, division, ...tracks) => Uint8Array.from([...header(format, tracks.length, division), ...tracks.flat()]);

/* format 1, 96 ppq: a tempo track and a track with running status, a sysex, a name */
const FIXTURE = file(
  1,
  96,
  track([0, 0xff, 0x03, 5, ...[...'tempo'].map(c => c.charCodeAt(0)), 0, 0xff, 0x51, 3, 0x07, 0xa1, 0x20, 96, 0xff, 0x51, 3, 0x03, 0xd0, 0x90, 0, 0xff, 0x2f, 0]),
  track([
    0, 0xff, 0x03, 3, 0x41, 0x63, 0x69, //
    0, 0xc2, 5, //
    0, 0x92, 60, 100, 48, 62, 90, 0, 60, 0, // running status; vel 0 ends 60
    10, 0xf0, 3, 0x7e, 0x7f, 0xf7, //
    38, 0x82, 62, 0, //
    0, 0xb2, 7, 99, //
    0, 0xe2, 0x00, 0x40, //
    0, 0xff, 0x2f, 0
  ])
);

// Import the backend based on SMF_BACKEND env var (top-level await works on qjsm and node)
const SMF_BACKEND = (typeof process !== 'undefined' && process.env && process.env.SMF_BACKEND) || '';
const SMF_ONLY = (typeof process !== 'undefined' && process.env && process.env.SMF_ONLY) || '';

const smf = await import(SMF_BACKEND === 'native' ? '../../lib/smf-native.js' : '../../lib/smf.js');

// SMF_ONLY filter: only run tests whose name contains the substring
const allTests = {
  'parse reads format, ppq and track ends'() {
    const { song, warnings } = smf.parse(FIXTURE);

    eq(0, warnings.length);
    eq(1, song.format);
    eq(96, song.ppq);
    eq(undefined, song.smpte);
    same(song.tracks.map(t => t.end), [96, 96]);
  },

  'events keep running status, sysex and meta in file order'() {
    const { song } = smf.parse(FIXTURE);
    const ev = song.tracks[1].events;

    same(ev[0], { tick: 0, meta: 3, data: Uint8Array.of(0x41, 0x63, 0x69) });
    same(ev[1], { tick: 0, bytes: [0xc2, 5] });
    same(ev[2], { tick: 0, bytes: [0x92, 60, 100] });
    same(ev[3], { tick: 48, bytes: [0x92, 62, 90] });
    same(ev[4], { tick: 48, bytes: [0x92, 60, 0] });
    same(ev[5], { tick: 58, bytes: [0xf0, 0x7e, 0x7f, 0xf7] });
    eq(9, ev.length);
  },

  'write(parse(x)) parses to the same song'() {
    const { song } = smf.parse(FIXTURE);

    same(smf.parse(smf.write(song)).song, song);
  },

  'channelView: notes in the order they end, controllers, name, bpm'() {
    const v = smf.channelView(smf.parse(FIXTURE).song);
    const t = v.tracks[1];

    eq(120, v.bpm);
    eq('Aci', t.name);
    same(t.notes, [{ tick: 0, dur: 48, note: 60, vel: 100, ch: 2 }, { tick: 48, dur: 48, note: 62, vel: 90, ch: 2 }]);
    same(t.ccs, [{ tick: 96, cc: 7, value: 99, ch: 2 }]);
    same(t.progs, [{ tick: 0, program: 5, ch: 2 }]);
    same(t.bends, [{ tick: 96, value: 0x2000, ch: 2 }]);
    same(t.sysex, [{ tick: 58, data: [0x7e, 0x7f] }]);
    eq(undefined, v.tracks[0].sysex);
  },

  'notes pairing: off without on ignored, repeated on replaces, open dropped'() {
    const e = (tick, ...bytes) => ({ tick, bytes });

    same(smf.notes([e(0, 0x80, 60, 0), e(1, 0x90, 60, 80), e(2, 0x90, 60, 90), e(3, 0x80, 60, 0), e(4, 0x90, 61, 70)]), [{ tick: 2, dur: 1, note: 60, vel: 90, ch: 0 }]);
    same(smf.notes([e(0, 0x90, 60, 80), e(5, 0x90, 60, 0)]), [{ tick: 0, dur: 5, note: 60, vel: 80, ch: 0 }]);
    // same note on two channels does not pair across them
    eq(0, smf.notes([e(0, 0x90, 60, 80), e(5, 0x81, 60, 0)]).length);
  },

  'merged: tracks interleaved by tick, file order kept, 0x7d sysex dropped'() {
    const m = smf.merged(smf.parse(FIXTURE).song);

    same(m.tempos, [{ tick: 0, us: 500000 }, { tick: 96, us: 250000 }]);
    same(m.events.map(e => e.tick), [0, 0, 48, 48, 58, 96, 96, 96]);

    const iMuse = { format: 0, ppq: 96, tracks: [{ end: 0, events: [{ tick: 0, bytes: [0xf0, 0x7d, 1, 0xf7] }, { tick: 0, bytes: [0xf0, 0x41, 0xf7] }] }] };

    same(smf.merged(iMuse).events, [{ tick: 0, bytes: [0xf0, 0x41, 0xf7] }]);
  },

  'tempo map and timeline: 500000 then 250000 us per quarter'() {
    const { song } = smf.parse(FIXTURE);
    const map = smf.tempoMap(song);

    same(map.map(m => [m.tick, m.us, m.ms]), [[0, 500000, 0], [96, 250000, 500]]);
    eq(500, smf.ticksToMs(song, 96));
    eq(625, smf.ticksToMs(song, 144)); // 48 ticks at 250000 us
    eq(144, smf.msToTicks(song, 625));
    eq(500, smf.timeline(song).length);
  },

  'tempoMap defaults to 120 bpm without a tempo event'() {
    const song = { format: 0, ppq: 480, tracks: [{ end: 0, events: [] }] };

    same(smf.tempoMap(song), [{ tick: 0, us: 500000, ms: 0 }]);
    eq(1000, smf.ticksToMs(song, 960));
  },

  'SMPTE division is parsed, written back and used as the clock'() {
    for(const [code, fps] of [[-24, 24], [-25, 25], [-29, 29.97], [-30, 30]]) {
      const bytes = file(0, ((code & 255) << 8) | 40, track([0, 0x90, 60, 100, 0, 0xff, 0x2f, 0]));
      const { song, warnings } = smf.parse(bytes);

      eq(0, warnings.length);
      same(song.smpte, { fps, tpf: 40 });
      eq(undefined, song.ppq);
      same(smf.write(song).slice(0, 14), bytes.slice(0, 14));
    }

    const { song } = smf.parse(file(0, (0xe7 << 8) | 40, track([0, 0xff, 0x2f, 0])));

    eq(1000, smf.ticksToMs(song, 1000)); // 25 fps * 40 ticks = 1000 ticks per second
    eq(1000, Math.round(smf.msToTicks(song, 1000)));
    eq(0, smf.songInfo(song).tempos.length);
  },

  'sysex 0xf0 and 0xf7 continuation survive a round trip'() {
    const song = { format: 0, ppq: 96, tracks: [{ end: 10, events: [{ tick: 0, bytes: [0xf0, 1, 2] }, { tick: 5, bytes: [0xf7, 3, 4, 0xf7] }] }] };
    const back = smf.parse(smf.write(song)).song;

    same(back, song);
  },

  'meta events of every kind are kept raw'() {
    const song = { format: 0, ppq: 96, tracks: [{ end: 0, events: [{ tick: 0, meta: 0x7f, data: Uint8Array.of(0x7d, 1, 2, 3) }, { tick: 0, meta: 0x01, data: new Uint8Array(200) }] }] };

    same(smf.parse(smf.write(song)).song, song);
  },

  'a non-ASCII track name is UTF-8 and survives'() {
    const song = smf.fromTracks([{ name: 'Drüms', events: [] }]);
    const v = smf.channelView(smf.parse(smf.write(song)).song);

    eq('Drüms', v.tracks[1].name);
    eq('tempo', v.tracks[0].name);
  },

  'fromTracks: tempo track first, sorted events, end padding'() {
    const events = [{ tick: 10, bytes: [0x80, 60, 0] }, { tick: 10, bytes: [0x90, 60, 100] }, { tick: 0, bytes: [0x90, 60, 100] }];
    const { song } = smf.parse(smf.write(smf.fromTracks([{ name: 'n', events }], { bpm: 100, end: 960 })));

    eq(2, song.tracks.length);
    same(song.tracks.map(t => t.end), [960, 960]);
    same(song.tracks[1].events.map(e => e.bytes && e.bytes[0]), [undefined, 0x90, 0x80, 0x90]);
    eq(120, smf.channelView(smf.parse(smf.write(smf.fromTracks([], { bpm: 120 }))).song).bpm);
  },

  'a note-off sorts before a note-on at the same tick'() {
    same(smf.sortEvents([{ tick: 1, bytes: [0x90, 60, 9] }, { tick: 1, bytes: [0x80, 60, 0] }, { tick: 1, meta: 1, data: new Uint8Array(0) }]).map(e => e.bytes ? e.bytes[0] : 'm'), [0x80, 'm', 0x90]);
  },

  'songInfo: tempo, time and key signatures, names'() {
    const song = {
      format: 1,
      ppq: 480,
      tracks: [{ end: 960, events: [{ tick: 0, meta: 3, data: Uint8Array.of(0x58) }, { tick: 0, meta: 0x58, data: Uint8Array.of(6, 3, 24, 8) }, { tick: 480, meta: 0x59, data: Uint8Array.of(0xfe, 1) }, { tick: 0, meta: 0x51, data: Uint8Array.of(7, 0xa1, 0x20) }] }, { end: 0, events: [] }]
    };
    const i = smf.songInfo(song);

    same(i.names, ['X', '']);
    same(i.timeSignatures, [{ tick: 0, num: 6, den: 8, clocks: 24, thirtyseconds: 8 }]);
    same(i.keySignatures, [{ tick: 480, sf: -2, minor: true }]);
    same(i.tempos.map(t => [t.tick, t.us, t.bpm]), [[0, 500000, 120]]);
    eq(960, i.length);
  },

  'damaged input: lenient warns and keeps what it read, strict throws'() {
    const cut = FIXTURE.slice(0, FIXTURE.length - 6);
    const { song, warnings } = smf.parse(cut);

    assert(warnings.length > 0, 'a warning');
    assert(song.tracks.length === 2 && song.tracks[1].events.length > 3, 'events before the cut survive');

    let threw = false;

    try {
      smf.parse(cut, { strict: true });
    } catch(e) {
      threw = true;
    }
    assert(threw, 'strict throws');
  },

  'a chunk length that is too long does not swallow the next track'() {
    const t1 = track([0, 0x90, 60, 100, 0, 0xff, 0x2f, 0]);
    const t2 = track([0, 0x90, 62, 100, 0, 0xff, 0x2f, 0]);

    t1.splice(4, 4, ...u32(t1.length - 8 + 6)); // claims 6 more bytes than the track has

    const { song, warnings } = smf.parse(Uint8Array.from([...header(1, 2, 96), ...t1, ...t2]));

    eq(2, song.tracks.length);
    assert(warnings.length > 0, 'warns');
    eq(62, song.tracks[1].events[0].bytes[1]);
  },

  'a stray byte between two tracks is searched past'() {
    const t1 = track([0, 0x90, 60, 100, 0, 0xff, 0x2f, 0]);
    const t2 = track([0, 0x90, 62, 100, 0, 0xff, 0x2f, 0]);
    const { song, warnings } = smf.parse(Uint8Array.from([...header(1, 2, 96), ...t1, 0x2f, ...t2]));

    eq(2, song.tracks.length);
    assert(warnings.length > 0, 'warns');
    eq(62, song.tracks[1].events[0].bytes[1]);
  },

  'not a MIDI file throws, also when lenient'() {
    for(const b of [new Uint8Array(0), Uint8Array.from([1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15])]) {
      let msg = '';

      try {
        smf.parse(b);
      } catch(e) {
        msg = e.message;
      }
      eq('not a MIDI file', msg);
    }
  },

  'write rejects a bad tick'() {
    let threw = false;

    try {
      smf.write({ format: 0, ppq: 96, tracks: [{ end: 0, events: [{ tick: -1, bytes: [0x90, 1, 1] }] }] });
    } catch(e) {
      threw = e instanceof RangeError;
    }
    assert(threw, 'RangeError');
  },

  'input may be a node Buffer: the Song holds plain, unshared Uint8Arrays'() {
    if(typeof Buffer === 'undefined') return;

    const buf = Buffer.from(FIXTURE);
    const { song } = smf.parse(buf);

    assert(Object.getPrototypeOf(song.tracks[1].events[0].data) === Uint8Array.prototype, 'plain Uint8Array');
    same(song, smf.parse(FIXTURE).song);
    buf.fill(0);
    eq(3, song.tracks[1].events[0].data.length);
    eq(0x41, song.tracks[1].events[0].data[0]); // not a view on the input
  },

  'a large meta event (100000 bytes) writes and reads'() {
    const data = new Uint8Array(100000).fill(65);
    const song = { format: 0, ppq: 96, tracks: [{ end: 0, events: [{ tick: 0, meta: 1, data }] }] };

    eq(100000, smf.parse(smf.write(song)).song.tracks[0].events[0].data.length);
  },

  'a note-on with velocity 0 sorts like a note-off'() {
    same(smf.sortEvents([{ tick: 1, bytes: [0x90, 60, 9] }, { tick: 1, bytes: [0x90, 60, 0] }]).map(e => e.bytes[2]), [0, 9]);
  },

  'a long delta round trips (4-byte vlq)'() {
    const song = { format: 0, ppq: 96, tracks: [{ end: 5000000, events: [{ tick: 5000000, bytes: [0x90, 1, 1] }] }] };

    same(smf.parse(smf.write(song)).song, song);
  }
};

// Filter tests based on SMF_ONLY
const filteredTests = SMF_ONLY
  ? Object.fromEntries(Object.entries(allTests).filter(([name]) => name.includes(SMF_ONLY)))
  : allTests;

tests(filteredTests);