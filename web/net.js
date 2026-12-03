// WebSocket side of the InetWvIn/InetWvOut shims (layout and protocol: wasm/shims/qjs-net-lib.js).
//
//   const net = createNet();
//   worker.postMessage({ net: net.sab });
//   worker.onmessage = ({ data }) => data.net && net.handle(data.net);
//
// net.url(slot, protocol, host, port) picks the WebSocket URL; override it to reach another bridge.
// Default: ws://<host>:<port>, the host being the page's own when the script gave none or 'localhost'.
const RING = 1 << 16;

export function createNet() {
  const sab = new SharedArrayBuffer(64 + RING);
  const h = new Int32Array(sab, 0, 16);
  const ring = new Uint8Array(sab, 64);
  const sockets = [null, null];

  h[3] = RING;

  const set = (slot, status) => {
    Atomics.store(h, slot * 4, status);
    Atomics.notify(h, slot * 4);
  };

  const net = {
    sab,
    sockets,
    url: (slot, protocol, host, port) => `ws://${host && host != 'localhost' ? host : location.hostname}:${port}`,
    received: 0,
    sent: 0,

    handle(m) {
      if(m.op == 'open') {
        sockets[m.slot]?.close();

        let ws;
        try {
          ws = new WebSocket(net.url(m.slot, m.protocol, m.host, m.port));
        } catch(e) {
          set(m.slot, -1);
          return;
        }

        ws.binaryType = 'arraybuffer';
        sockets[m.slot] = ws;
        ws.onopen = () => set(m.slot, 2);
        ws.onerror = () => { if(Atomics.load(h, m.slot * 4) == 1) set(m.slot, -1); };
        ws.onclose = () => { if(sockets[m.slot] === ws) set(m.slot, Atomics.load(h, m.slot * 4) == 1 ? -1 : 3); };

        if(m.slot == 0)
          ws.onmessage = ({ data }) => {
            const bytes = new Uint8Array(data), w = Atomics.load(h, 1), r = Atomics.load(h, 2);
            if(RING - (w - r) < bytes.length) return; // ring full: the worker is behind, drop the packet
            for(let i = 0; i < bytes.length; i++) ring[(w + i) & (RING - 1)] = bytes[i];
            Atomics.store(h, 1, w + bytes.length);
            Atomics.notify(h, 1);
            net.received += bytes.length;
          };
      } else if(m.op == 'send') {
        const ws = sockets[1];
        if(ws && ws.readyState == WebSocket.OPEN) {
          ws.send(m.bytes);
          net.sent += m.bytes.length;
        }
      } else if(m.op == 'close') {
        const ws = sockets[m.slot];
        sockets[m.slot] = null;
        ws?.close();
      }
    }
  };

  return net;
}
