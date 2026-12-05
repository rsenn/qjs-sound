import * as m from 'midifile';
// Simple MIDI file with 1 track
const bytes = new Uint8Array([0x4d,0x54,0x68,0x64,0,0,0,6,0,1,0,1,0,96, 0x4d,0x54,0x72,0x6b, 0,0,0,0]);
const result = m.parse(bytes);
console.log("tracks count:", result.song.tracks.length);
