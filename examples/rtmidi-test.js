#!/usr/bin/env qjsm
/* RtMidiIn and RtMidiOut: lists the ports, opens the first of each, collects three note-on messages
 * from the input (10 s at most) and echoes each one transposed up an octave to the output.
 *
 * Native:  QUICKJS_MODULE_PATH=<build-dir> qjsm examples/rtmidi-test.js   (connect a keyboard to the input)
 * Browser: web/examples.html (page keyboard = input 0, page MIDI log = output 0), same script. */
import * as os from 'os';
import * as std from 'std';
import { RtMidiIn, RtMidiOut } from 'stk';

const input = new RtMidiIn(0, 'rtmidi-test');
const output = new RtMidiOut(0, 'rtmidi-test');

for(const [dir, port] of [['in', input], ['out', output]])
  for(let i = 0; i < port.getPortCount(); i++)
    console.log(`${dir} ${i}: ${port.getPortName(i)}`);

input.ignoreTypes(true, true, true);
input.openPort(0, 'rtmidi-test in');
output.openPort(0, 'rtmidi-test out');
console.log('open', input.isPortOpen(), output.isPortOpen());

let seen = 0;
for(let waited = 0; waited < 10000 && seen < 3; waited += 5) {
  for(let m = input.getMessage(); m.data.length; m = input.getMessage()) {
    const [status, note, velocity] = m.data;
    console.log('in', Array.from(m.data).join(' '));

    if((status & 0xf0) == 0x90 && velocity > 0) {
      output.sendMessage([status, note + 12, velocity]);
      seen++;
    }
  }
  os.sleep(5);
}

input.closePort();
output.closePort();
console.log(`rtmidi-test: ${seen} notes echoed`);
std.exit(seen == 3 ? 0 : 1);
