import * as m from 'midifile';

// Test various inputs
const tests = [
  { name: "number 5", val: 5 },
  { name: "string x", val: "x" },
  { name: "Uint8Array(3)", val: new Uint8Array(3) },
  { name: "ArrayBuffer(20)", val: new ArrayBuffer(20) },
];

for(const t of tests) {
  try {
    m.parse(t.val);
    console.log(t.name + ": no error (unexpected)");
  } catch(e) {
    console.log(t.name + ": " + e.message);
    console.log("  constructor: " + e.constructor.name);
  }
}

// Also test what happens with get_bytes logic
import * as std from 'std';
console.log("--- Direct test of typedarray logic ---");
// Can't test C from JS, but we can see what happens