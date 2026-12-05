# sndobj: fix the open sndobj-* BUGS by patches (state 2026-12-04, interrupted)

Goal: every `sndobj-*` entry in `BUGS` is fixed in the library by a patch in `patches/`, proved by a C++ test in
`tests/vendor/`, and the binding workaround for it removed. Same recipe as `patches/sndobj-{randh,hilb,convol}-*`
(commit 19208da): `CMakeLists.txt` copies `third_party/sndobj/{src,include}` to
`<build>/third_party/sndobj-patched` and runs `patch -p1` for every `patches/sndobj-*.patch` in name order.

## Done (not yet built or run)

- Seven patches written from a scratch git repo and checked to apply in name order on a clean copy
  (`patch -p1`, no rejects); the header comment of each carries bug and repro.
- Seven tests in `tests/vendor/sndobj-<bug>.cpp`, wired in the `foreach(_t ...)` of `CMakeLists.txt`
  (one `test-<name>` executable each, `add_test`).

| BUGS entry (= patch and test name) | Change in the library |
|---|---|
| `sndobj-balance-uninitialized-delays-and-nan` | `Balance.cpp`: all of `m_delay[0..3]`, `m_delay2[0..3]` zeroed; gain 0 (not `HUGE_VAL`) while the input power is 0 |
| `sndobj-buttbp-wrong-difference-equation` | `ButtBP.cpp` (shared by ButtLP/HP/BR): `w = x - b1*w1 - b2*w2; y = a*w + a1*w1 + a2*w2` |
| `sndobj-envtable-notetable-unwritten-entries` | `EnvTable.cpp`: tail entries up to `m_L` hold the end value; `NoteTable.cpp`: guard point `m_table[m_L] = m_table[m_L-1]` (the table stays 127 notes, `len` 127) |
| `sndobj-lp-response-ignores-frequency` | `Lp.h` `SetLPparam`: poles at radius `exp(-PI*bw/sr)`, angle `2*PI*fr/sr`, unity gain at DC, same recurrence in `Lp.cpp` |
| `sndobj-pv-output-written-past-block` | `PVMorph/PVFilter/PVMask.cpp`: bins 0 and 1 go to `m_output[0]`, `m_output[1]`; `PVS.cpp`: synthesis loop starts at bin 1 (`i = 2`), bins 0 and N/2 are set before it |
| `sndobj-pvmask-ignores-mask-input` | `PVMask.cpp`: the constructor passes `mask` (not `inmaskgobj`) as second input |
| `sndobj-syncgrain-reads-past-shorter-table` | `SyncGrain.cpp`: finished grains are skipped, a grain past the (new, shorter) envelope table is stopped before the read |

Decisions worth knowing:

- **Lp has no reference.** The upstream formula could not be checked (it looks like Csound's `lowres` with a
  misplaced parenthesis and no sample rate). The patch defines the response from the documented parameters (resonant
  low-pass at `fr`, bandwidth `bw`) in the closed form above; this is a design choice, not a restoration. If the
  user prefers the old sound, drop `patches/sndobj-lp-*.patch` and keep the doc note.
- **NoteTable** keeps 127 entries (`tests/bindings/sndobj-test.js` pins `len === 127`); only the guard is written.
- **PVS fix is a behaviour change**: the old loop started at bin 0 and added the Nyquist amplitude to the DC phase.

## Left to do, in this order

1. Build and run: `cmake -S . -B build/x86_64-linux-gnu && cmake --build build/x86_64-linux-gnu -j8`,
   `ctest -R sndobj` (10 executables plus `sndobj-test`, `sndobj-buzz-nan-frequency`). Fix a test that fails for a
   wrong test (not a wrong patch) and note it here. Expected on the unpatched sources: each new test fails.
2. `valgrind -q --leak-check=no build/x86_64-linux-gnu/test-sndobj-pv-output-written-past-block` and
   `test-sndobj-syncgrain-reads-past-shorter-table` must report no invalid read/write (the poisoned table in the
   syncgrain test also makes a wrong read audible without valgrind).
3. Remove the workarounds from the binding and `sndobj-fixes.hpp`: `BalanceFixed` (`quickjs-sndobj.cpp` Balance
   case), `ButtFixed<>` (four cases), the `SetMaskInput(mask)` line and its comment in the PVMask case, the EnvTable
   tail loop and the NoteTable `tab[127] = tab[126]` line. `PluckFixed` stays (its Randh bug is already patched
   but the class also owns `rePluck`; check whether it can go too, then update the file header comment).
4. `ctest -R "sndobj|stk"` plus `tests/bindings/sndobj-test.js` under valgrind once (about 5 minutes): the Butt,
   Balance, EnvTable, NoteTable and PVMask tests there now exercise the patched library.
5. `doc/native/sndobj.md`: shrink "Upstream defects the binding works around" to what is still subclassed
   (Pluck), say which defects `patches/sndobj-*.patch` fix, rewrite the `Lp` section (the "gentle low-pass, judge by
   ear" text is wrong after the patch) and the `EnvTable` tail sentence; `doc/api-interoperability.md` if it names these.
6. `BUGS`: delete the seven entries (leave the one-line status notes out). `ChangeLog`: replace the "written, not
   built" entry by the real result. `TODO.md`: drop item 8 of the pending list.
7. Do not commit before 1 to 4 pass; the user commits.
