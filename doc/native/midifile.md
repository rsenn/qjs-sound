# midifile

Standard MIDI Files through craigsapp/midifile (vendored in `third_party/midifile`, BSD-2, C++11, no
dependencies). `parse` returns and `write` writes what `lib/smf.js`, the pure-JS implementation of the same Song, does (checked
on 4186 files). Like it, `write` checks only the ticks: other values are written as they are.
The Song and the midifile facts it depends on are in [`doc/plans/smf.md`](../plans/smf.md).

```js
import { parse, write, probe } from 'midifile';

probe();   // 30: the size of a one-note file written by midifile, proves the link
const { song, warnings } = parse(bytes);
write(song);    // the bytes of a Standard MIDI File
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
