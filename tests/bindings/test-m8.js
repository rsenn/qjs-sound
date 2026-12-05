import * as m from 'midifile';

// Test 1: strict=false (default) - should warn but not throw
const cut = new Uint8Array([0x4d,0x54,0x68,0x64,0,0,0,6,0,1,0,1,0,96, 0x4d,0x54,0x72,0x6b, 0,0,0,10, 0x90,0x01,0x01]); // truncated
const result = m.parse(cut, { strict: false });
console.log("lenient: warnings =", result.warnings.length);
console.log("  has song:", !!result.song);

// Test 2: strict=true - should throw
let threw = false;
try {
  m.parse(cut, { strict: true });
} catch(e) {
  threw = true;
  console.log("strict: threw:", e.message);
}
console.log("strict threw:", threw);

// Test 3: strict with string - should throw TypeError
let threw2 = false;
try {
  m.parse(cut, "strict");
} catch(e) {
  threw2 = true;
  console.log("string options threw:", e.message);
}
console.log("string options threw:", threw2);

// Test 4: undefined/null options - should be lenient
const r1 = m.parse(cut, undefined);
const r2 = m.parse(cut, null);
console.log("undefined options:", r1.warnings.length, "warnings");
console.log("null options:", r2.warnings.length, "warnings");
