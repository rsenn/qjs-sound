// Minimal WebSocket relay for the Inet tests: every binary message is forwarded to the other connections on the same
// port, so an InetWvOut and an InetWvIn in the browser meet at one port.
//
//   node web/wsrelay.mjs 2006 [2007 ...]
//
// RFC 6455 handshake and binary/close/ping frames only; no extensions, no fragmentation, no TLS.
import http from 'node:http';
import crypto from 'node:crypto';

const clients = new Map(); // port -> Set of sockets

function frame(payload) {
  const n = payload.length;
  const head = n < 126 ? Buffer.from([0x82, n]) : n < 65536 ? Buffer.from([0x82, 126, n >> 8, n & 255]) : null;
  if(!head) throw Error('frame too large');
  return Buffer.concat([head, payload]);
}

function* messages(sock) {
  while(sock.buf.length >= 2) {
    const op = sock.buf[0] & 15;
    let len = sock.buf[1] & 127, at = 2;
    if(len == 126) { if(sock.buf.length < 4) return; len = sock.buf.readUInt16BE(2); at = 4; }
    else if(len == 127) { if(sock.buf.length < 10) return; len = Number(sock.buf.readBigUInt64BE(2)); at = 10; }
    const masked = sock.buf[1] & 128;
    if(sock.buf.length < at + (masked ? 4 : 0) + len) return;
    const key = masked ? sock.buf.subarray(at, at + 4) : null;
    const body = Buffer.from(sock.buf.subarray(at + (masked ? 4 : 0), at + (masked ? 4 : 0) + len));
    if(key) for(let i = 0; i < len; i++) body[i] ^= key[i & 3];
    sock.buf = sock.buf.subarray(at + (masked ? 4 : 0) + len);
    yield { op, body };
  }
}

for(const port of process.argv.slice(2).map(Number)) {
  const set = new Set();
  clients.set(port, set);

  http.createServer().on('upgrade', (req, sock) => {
    const accept = crypto.createHash('sha1').update(req.headers['sec-websocket-key'] + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
    sock.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${accept}\r\n\r\n`);
    sock.buf = Buffer.alloc(0);
    set.add(sock);
    console.log(`port ${port}: ${set.size} connected`);

    sock.on('data', d => {
      sock.buf = Buffer.concat([sock.buf, d]);
      for(const { op, body } of messages(sock)) {
        if(op == 8) { sock.end(); return; }
        if(op == 2) for(const other of set) if(other !== sock) other.write(frame(body));
      }
    });
    sock.on('close', () => set.delete(sock));
    sock.on('error', () => set.delete(sock));
  }).listen(port, '127.0.0.1', () => console.log(`relay on ws://localhost:${port}`));
}
