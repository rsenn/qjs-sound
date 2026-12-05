import * as m from 'midifile';

// Test format 1, ppq 96, no tracks - should equal {"format":1,"ppq":96,"tracks":[]}
const bytes = new Uint8Array([0x4d,0x54,0x68,0x64,0,0,0,6,0,1,0,1,0,96]);
const result = m.parse(bytes);
console.log("format 1 ppq 96:", JSON.stringify(result.song));

// Test SMPTE divisions match lib/smf.js
const smpte_tests = [
  [-24, 24],
  [-25, 25],
  [-29, 29.97],
  [-30, 30],
];

for(const [code, expected_fps] of smpte_tests) {
  const division = ((code & 255) << 8) | 40;
  const smpte_bytes = new Uint8Array([0x4d,0x54,0x68,0x64,0,0,0,6,0,0,0,1,division >> 8, division & 255]);
  const result = m.parse(smpte_bytes);
  console.log("SMPTE code " + code + ":", JSON.stringify(result.song));
}