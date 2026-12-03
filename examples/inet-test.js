#!/usr/bin/env qjsm
/* InetWvOut -> InetWvIn over UDP: sends a quantised sine (four packets of 1024 frames, SINT16, big-endian) and reads it
 * back, comparing the values.
 *
 * Native:  QUICKJS_MODULE_PATH=<build-dir> qjsm examples/inet-test.js          (UDP loopback on this machine)
 * Browser: web/examples.html with `node web/wsrelay.mjs 2006` running: both ends meet at the relay. */
import * as os from 'os';
import * as std from 'std';
import { InetWvIn, InetWvOut, StkFrames } from 'stk';

const PORT = 2006;
const FRAMES = 1024;
const PACKETS = 4;

const input = new InetWvIn(FRAMES, 8);
input.listen(PORT, 1, 2 /* STK_SINT16 */, 1 /* PROTO_UDP */);

const output = new InetWvOut(FRAMES);
output.connect(PORT, 1, 'localhost', 1, 2);

const sent = new Float64Array(FRAMES * PACKETS);
const frames = new StkFrames(FRAMES, 1);

for(let p = 0; p < PACKETS; p++) {
  for(let i = 0; i < FRAMES; i++)
    sent[p * FRAMES + i] = 0.5 * Math.sin((2 * Math.PI * 440 * (p * FRAMES + i)) / 44100);

  frames.fromFloat32(Float32Array.from(sent.subarray(p * FRAMES, (p + 1) * FRAMES)));
  output.tick(frames);
  os.sleep(20);
}

const got = new StkFrames(FRAMES * PACKETS, 1);
input.tick(got);
const recv = got.toFloat32();

let maxError = 0;
for(let i = 0; i < sent.length; i++)
  maxError = Math.max(maxError, Math.abs(recv[i] - sent[i]));

console.log(`inet-test: ${sent.length} frames, max error ${maxError.toExponential(2)}, connected ${input.isConnected()}`);
output.disconnect();
std.exit(maxError < 1 / 16000 ? 0 : 1);
