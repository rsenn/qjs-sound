// MIDI of the page, shared with the worker through a SharedArrayBuffer (layout: wasm/shims/qjs-midi-lib.js).
//
//   const midi = createMidi();
//   await midi.open();                    // real Web MIDI devices, if the browser grants them
//   worker.postMessage({ midi: midi.sab });
//   midi.inject([0x90, 60, 100]);         // as if the page keyboard sent it (input 0)
//   midi.send(port, bytes, log);          // a worker's RtMidiOut message: output 0 is the page log
//
// Input 0 is "Page keyboard", output 0 is "Page MIDI log"; real devices follow, in the browser's order.
const RING = 8192;
const NAMES_AT = 64, NAMES_MAX = 4096, RING_AT = 4160;

export function createMidi() {
  const sab = new SharedArrayBuffer(RING_AT + RING);
  const h = new Int32Array(sab, 0, 16);
  const ring = new Uint8Array(sab, RING_AT);
  const inputs = [], outputs = [];
  let version = 0, last = performance.now();

  h[2] = RING;

  function publish() {
    const names = { in: ['Page keyboard', ...inputs.map(i => i.name)], out: ['Page MIDI log', ...outputs.map(o => o.name)] };
    const bytes = new TextEncoder().encode(JSON.stringify(names));
    if(bytes.length > NAMES_MAX) return;
    new Uint8Array(sab, NAMES_AT, NAMES_MAX).set(bytes);
    Atomics.store(h, 4, bytes.length);
    Atomics.store(h, 3, ++version);
  }

  // record: [port u8][length u8][delta f32 seconds][message bytes]; dropped when the ring is full
  function push(port, data) {
    const now = performance.now(), dt = new DataView(new ArrayBuffer(4));
    dt.setFloat32(0, (now - last) / 1000, true);
    last = now;

    const rec = [port, data.length, ...new Uint8Array(dt.buffer), ...data];
    const w = Atomics.load(h, 0), r = Atomics.load(h, 1);
    if(RING - (w - r) < rec.length || data.length > 255) return false;

    for(let i = 0; i < rec.length; i++) ring[(w + i) & (RING - 1)] = rec[i];
    Atomics.store(h, 0, w + rec.length);
    return true;
  }

  async function open() {
    if(!navigator.requestMIDIAccess) return 'no Web MIDI in this browser';

    try {
      // the permission prompt may never be answered: do not hold the page up for it
      const access = await Promise.race([navigator.requestMIDIAccess(), new Promise((_, no) => setTimeout(() => no(Error('timeout')), 3000))]);
      const scan = () => {
        inputs.length = outputs.length = 0;
        access.inputs.forEach(i => {
          const port = inputs.push(i);
          i.onmidimessage = e => push(port, e.data);
        });
        access.outputs.forEach(o => outputs.push(o));
        publish();
      };
      access.onstatechange = scan;
      scan();
      return `${inputs.length} inputs, ${outputs.length} outputs`;
    } catch(e) {
      return 'no Web MIDI devices: ' + e.message;
    }
  }

  function send(port, bytes, log) {
    if(port <= 0) log?.(bytes);
    if(port < 0) outputs.forEach(o => o.send(bytes));
    else if(port > 0) outputs[port - 1]?.send(bytes);
  }

  publish();
  return { sab, open, send, inject: data => push(0, data) };
}
