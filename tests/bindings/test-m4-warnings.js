import * as m from 'midifile';
// MIDI file with junk before tracks
const bytes = new Uint8Array([0x4d,0x54,0x68,0x64,0,0,0,6,0,1,0,1,0,96, 0x00,0x00,0x00,0x00, 0x4d,0x54,0x72,0x6b, 0,0,0,0]);
const result = m.parse(bytes);
console.log("warnings:", JSON.stringify(result.warnings));
