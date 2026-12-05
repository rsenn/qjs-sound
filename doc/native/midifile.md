# midifile

Standard MIDI Files through craigsapp/midifile (vendored in `third_party/midifile`, BSD-2, C++11, no
dependencies). **Skeleton**: the module loads and links, `parse` and `write` throw until they are written.
The plan, the Song they will return and the midifile facts they depend on are in
[`doc/plans/smf.md`](../plans/smf.md); the pure-JS implementation of the same Song is `lib/smf.js`.

```js
import { parse, write, probe } from 'midifile';

probe();   // 30: the size of a one-note file written by midifile, proves the link
parse(bytes);   // throws Error "midifile.parse: not implemented"
write(song);    // throws Error "midifile.write: not implemented"
```

## Build

`BUILD_MIDIFILE` is `AUTO` (an installed `MidiFile.h` and `libmidifile`, else the vendored copy), `ON` or `OFF`;
`MODULE_MIDIFILE` switches the module. The vendored build compiles the five library sources only
(`cmake/deps/BuildMidifile.cmake`), not the command line tools its own CMakeLists would add.

An installed copy is found only when `MidiFile.h` sits directly in an include path (upstream's own install
rules put it in `include/midifile/`, which is not looked at). Like every library here, `BUILD_MIDIFILE=OFF`
or `DEPS_BUILD=NONE` with no installed copy stops the configure; `MODULE_MIDIFILE=OFF` or
`DEPS_MISSING=DISABLE` skips the module instead. The wasm build (`wasm/`) only builds stk and sndobj.

Test: `tests/bindings/midifile-skeleton.js` (ctest `midifile-skeleton`).
