// JS side of the InetWvIn/InetWvOut shims (InetWvIn.cpp, InetWvOut.cpp): raw stk sample streams over a WebSocket.
//
// A browser cannot listen or open raw sockets, and a worker parked in a blocking loop never gets WebSocket events,
// so the page owns the WebSocket (web/net.js) and shares it through a SharedArrayBuffer:
//   * outgoing bytes go to the page by postMessage({ net: { op: 'send', bytes } }) (sending needs no event loop)
//   * incoming bytes arrive in a ring the page writes and the worker reads
//
// globalThis.__qjsNet = { sab }. Layout: Int32 header (16 ints), then the ring bytes from offset 64.
//   slot 0 = InetWvIn  [0] status  [1] ring write bytes  [2] ring read bytes  [3] ring capacity (power of two)
//   slot 1 = InetWvOut [4] status
// status: 0 idle, 1 connecting, 2 open, -1 failed, 3 closed by the remote.
//
// The wire format is stk's own (big-endian samples of the chosen format, no header), so a plain WebSocket peer, or a
// WebSocket-to-TCP/UDP bridge in front of a real stk InetWvOut/InetWvIn, speaks it unchanged. Which URL a slot opens
// is the page's decision (web/net.js: ws://<host>:<port> by default; InetWvIn listen() has no host, it connects to
// the page's own host, the server end being the WebSocket peer).
//
// qjs_net_open(slot, protocol, port, hostPtr)  blocks until open: 0 ok, -1 failed or 10 s timeout
// qjs_net_close(slot)
// qjs_net_send(ptr, size)                      0 ok, -1 not open
// qjs_net_read(ptr, size, wait)                bytes read (0 none), -1 closed and drained; wait: block until `size`
//                                              bytes are there or the peer closes
// qjs_net_available()                          bytes in the ring
mergeInto(LibraryManager.library, {
  $qjsNet: {
    h: null,
    ring: null,

    get() {
      const n = globalThis.__qjsNet;
      if(!n || !n.sab) return false;
      if(!this.h) {
        this.h = new Int32Array(n.sab, 0, 16);
        this.ring = new Uint8Array(n.sab, 64);
      }
      return true;
    }
  },

  qjs_net_open__deps: ['$qjsNet', '$UTF8ToString'],
  qjs_net_open__sig: 'iiiii',
  qjs_net_open: (slot, protocol, port, hostPtr) => {
    if(!qjsNet.get()) return -1;

    const h = qjsNet.h;
    if(slot == 0) {
      Atomics.store(h, 1, 0);
      Atomics.store(h, 2, 0);
    }

    Atomics.store(h, slot * 4, 1);
    postMessage({ net: { op: 'open', slot, protocol, port, host: UTF8ToString(hostPtr) } });

    const t0 = Date.now();
    while(Atomics.load(h, slot * 4) == 1) {
      if(Date.now() - t0 > 10000) return -1;
      Atomics.wait(h, slot * 4, 1, 100);
    }
    return Atomics.load(h, slot * 4) == 2 ? 0 : -1;
  },

  qjs_net_close__deps: ['$qjsNet'],
  qjs_net_close__sig: 'vi',
  qjs_net_close: (slot) => {
    if(!qjsNet.get()) return;
    postMessage({ net: { op: 'close', slot } });
    Atomics.store(qjsNet.h, slot * 4, 0);
  },

  qjs_net_send__deps: ['$qjsNet'],
  qjs_net_send__sig: 'iii',
  qjs_net_send: (ptr, size) => {
    if(!qjsNet.get() || Atomics.load(qjsNet.h, 4) != 2) return -1;
    postMessage({ net: { op: 'send', bytes: HEAPU8.slice(ptr, ptr + size) } });
    return 0;
  },

  qjs_net_read__deps: ['$qjsNet'],
  qjs_net_read__sig: 'iiii',
  qjs_net_read: (ptr, size, wait) => {
    if(!qjsNet.get()) return -1;

    const { h, ring } = qjsNet, cap = h[3];
    let got = 0;

    for(;;) {
      const w = Atomics.load(h, 1), r = Atomics.load(h, 2);
      const n = Math.min(w - r, size - got);

      for(let i = 0; i < n; i++) HEAPU8[ptr + got + i] = ring[(r + i) & (cap - 1)];
      if(n) Atomics.store(h, 2, r + n);
      got += n;

      if(got == size || !wait) break;
      if(Atomics.load(h, 0) != 2) break;
      Atomics.wait(h, 1, Atomics.load(h, 1), 100);
    }

    if(!got && Atomics.load(h, 0) != 2 && Atomics.load(h, 1) == Atomics.load(h, 2)) return -1;
    return got;
  },

  qjs_net_available__deps: ['$qjsNet'],
  qjs_net_available__sig: 'i',
  qjs_net_available: () => (qjsNet.get() ? Atomics.load(qjsNet.h, 1) - Atomics.load(qjsNet.h, 2) : 0)
});
