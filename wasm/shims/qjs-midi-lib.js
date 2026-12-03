// JS side of the Web MIDI backend (RtMidiWeb.cpp). The page owns the real Web MIDI access (web/midi.js)
// and shares it with the worker through a SharedArrayBuffer, because a worker parked in a blocking loop
// never sees postMessage and Web MIDI is a main-thread API.
//
// globalThis.__qjsMidi = { sab } before the module starts. Layout (bytes):
//   0..63    Int32 header: [0] ring write  [1] ring read  [2] ring capacity  [3] names version  [4] names length
//   64..4159 UTF-8 JSON { "in": [names], "out": [names] }
//   4160..   input ring: records [port u8][length u8][delta f32 seconds][length message bytes]
// The page is the only writer of the ring write counter and the names; the worker only advances the read counter.
// Counters are byte counts that wrap as int32; capacity is a power of two.
//
// qjs_midi_count(out)                       number of ports
// qjs_midi_name(out, index, ptr, capacity)  length of the name written at ptr, -1 if there is no such port
// qjs_midi_pop(ptr, capacity, port, dtPtr)  next message of the port (-1 every port) as bytes, 0 if none;
//                                           its delta time as a double at dtPtr
// qjs_midi_flush()                          drops the queued input
// qjs_midi_send(port, ptr, size)            postMessage({ midiOut: { port, bytes } }), -1 every port
mergeInto(LibraryManager.library, {
  $qjsMidi: {
    ring: null,
    names: null,
    version: -1,

    open() {
      const m = globalThis.__qjsMidi;
      if(!m || !m.sab) return null;
      if(!this.ring) this.ring = { h: new Int32Array(m.sab, 0, 16), b: new Uint8Array(m.sab, 4160), nameBytes: new Uint8Array(m.sab, 64, 4096) };
      return this.ring;
    },

    ports(out) {
      const r = this.open();
      if(!r) return [];

      const v = Atomics.load(r.h, 3);
      if(v != this.version) {
        const len = Atomics.load(r.h, 4);
        this.names = JSON.parse(new TextDecoder().decode(r.nameBytes.slice(0, len)));
        this.version = v;
      }
      return (out ? this.names.out : this.names.in) || [];
    }
  },

  qjs_midi_count__deps: ['$qjsMidi'],
  qjs_midi_count__sig: 'ii',
  qjs_midi_count: (out) => qjsMidi.ports(out).length,

  qjs_midi_name__deps: ['$qjsMidi', '$stringToUTF8', '$lengthBytesUTF8'],
  qjs_midi_name__sig: 'iiiii',
  qjs_midi_name: (out, index, ptr, capacity) => {
    const name = qjsMidi.ports(out)[index];
    if(name === undefined) return -1;
    stringToUTF8(name, ptr, capacity);
    return Math.min(lengthBytesUTF8(name), capacity - 1);
  },

  qjs_midi_pop__deps: ['$qjsMidi'],
  qjs_midi_pop__sig: 'iiiii',
  qjs_midi_pop: (ptr, capacity, port, dtPtr) => {
    const r = qjsMidi.open();
    if(!r) return 0;

    const { h, b } = r, cap = b.length;
    let rd = Atomics.load(h, 1);

    for(;;) {
      const wr = Atomics.load(h, 0);
      if(wr - rd < 6) return 0;

      const at = i => b[(rd + i) & (cap - 1)];
      const from = at(0), len = at(1), total = 6 + len;
      if(wr - rd < total) return 0;

      if(port < 0 || from == port) {
        if(len > capacity) { Atomics.store(h, 1, rd + total); return 0; }

        const dt = new DataView(new ArrayBuffer(4));
        for(let i = 0; i < 4; i++) dt.setUint8(i, at(2 + i));
        HEAPF64[dtPtr >> 3] = dt.getFloat32(0, true);
        for(let i = 0; i < len; i++) HEAPU8[ptr + i] = at(6 + i);

        Atomics.store(h, 1, rd + total);
        return len;
      }

      rd += total;
      Atomics.store(h, 1, rd);
    }
  },

  qjs_midi_flush__deps: ['$qjsMidi'],
  qjs_midi_flush__sig: 'v',
  qjs_midi_flush: () => {
    const r = qjsMidi.open();
    if(r) Atomics.store(r.h, 1, Atomics.load(r.h, 0));
  },

  qjs_midi_send__sig: 'viii',
  qjs_midi_send: (port, ptr, size) => {
    postMessage({ midiOut: { port, bytes: HEAPU8.slice(ptr, ptr + size) } });
  }
});
