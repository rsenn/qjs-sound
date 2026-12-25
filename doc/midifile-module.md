# Implementation plan: `lib/smf.js` functions in `quickjs-midifile.cpp`

Fine-grained, bounded tasks to bring the native `midifile` module to
byte/shape parity with `lib/smf.js`. Companion to `doc/plans/smf.md` (the goal
and acceptance criteria) and TODO.md item 23 (the coarse task index).

## Scope decision

Per `lib/smf-native.js` and `doc/plans/smf.md` §4, the native module implements
only **`parse`, `write`, `probe`** — the I/O hot path. The view/clock/sequencer
functions (`text`, `sortEvents`, `fromTracks`, `notes`, `channelView`,
`merged`, `tempoMap`, `ticksToMs`, `msToTicks`, `timeline`, `songInfo`) stay
in JS: `lib/smf-native.js` re-exports them from `lib/smf.js` unchanged. There
are therefore no C++ tasks for them — their parity follows automatically once
native `parse` returns the identical Song shape, and that is what every task
below verifies.

## Starting state (what the skeleton already has)

`quickjs-midifile.cpp` (836 lines) already contains: typed-array input
extraction (`get_bytes`), MThd/SMPTE header decode (fps -24/-25/-29→29.97/-30,
unknown rates fall back to 25), the chunk walker with printable-chunk skip and
garbage resync, all five warning strings, strict mode via the shared `warn()`
helper, running status for channel events, `write` with stable tick sort
(3-value sort by tick + original index), SMPTE division encoding, and
`probe()`. What remains is closing the verified deltas below.

## Verified deltas: skeleton vs `lib/smf.js` reference

**Parse side**

- **D1 — running status dies after meta/sysex.** The skeleton zeroes
  `running_status` in both the `0xff` and `0xf0/0xf7` branches; `lib/smf.js`
  keeps it across meta and sysex events (only a new status byte or a data
  byte reassigns it). Fixture: `90 40 64` / `ff 51 03 50 00 00` / `90 41 70`
  — the last event must be byte `[0x90, 0x41, 0x70]`, not a data-without-
  status warning.
- **D2 — end-of-track only when `meta_len == 0`.** `lib/smf.js` treats *any*
  `0x2f` meta as the terminator: it consumes the VLQ length + payload, pushes
  nothing, and stops. The skeleton pushes a `{meta:0x2f, data}` event when
  `meta_len > 0` and keeps parsing.
- **D3 — truncated VLQ in meta/sysex branches breaks silently.**
  `if(!read_vlq(...)) break;` without the `lib/smf.js` warning
  `track N: event cut off at byte <p>` (the channel branch does warn; these
  two don't).
- **D4 — unknown SMPTE rate not warned.** `lib/smf.js` warns
  `unknown SMPTE frame rate <256-(division>>8)>` then continues with 25; the
  skeleton substitutes 25 in silence.

**Write side**

- **D6 — non-integer ticks.** `lib/smf.js` throws
  `RangeError('bad tick <t>')` for any tick that is not a non-negative
  integer; the skeleton's `JS_ToInt64` rounds 3.7 → 3 and only rejects
  `< 0 || > 0x0fffffff`.
- **D7 — meta `data` / sysex `bytes` must be TypedArrays.** `lib/smf.js`
  spreads any iterable — a hand-built `number[]` Song works; the skeleton
  errors on plain arrays.
- **D8 — unknown `smpte.fps` throws.** `lib/smf.js` silently writes the 25
  fps division byte (`find(...) || 25`); the skeleton throws
  `RangeError('midifile.write: unknown SMPTE frame rate')`.
- **D9 — channel status range-validated in `write`.** The skeleton rejects
  statuses outside `0x80..0xef` and non-`0xf0/0xf7` system bytes;
  `lib/smf.js` writes `event.bytes` verbatim. Byte-identity with the JS
  reference means dropping the audit (the writer is the inverse of its own
  parser, not a linter).
- **D10 — `track.end` semantics.** `lib/smf.js` uses `(tr.end || 0)`; verify
  the skeleton treats a *missing* `end` as 0 and that falsy-but-valid values
  behave the same.

## Tasks

Each task is one bounded edit (~5–90 lines) plus one test file; everything
runs through the existing ctest hooks (`smf-native` runs
`tests/lib/smf-test.js` with `SMF_BACKEND=native`; `test-m*.js` live in
`tests/bindings/` and are registered in `CMakeLists.txt`).

| # | Task | Code touch | Test file | Acceptance |
|---|------|-----------|-----------|------------|
| T0 | **Fixture generator** — `tests/bindings/midifile-fixtures.js` (JS-only): emits ~14 byte-level fixtures into `tests/bindings/fixtures/` covering running-status-after-meta, 0x2f-with-payload, truncated VLQ in meta and in sysex, odd SMPTE division, long chunk length, garbage resync, empty track, out-of-order ticks for `write`, SMPTE `write`, array-data Song, non-integer tick, 0xf7 continuation | new, ~90 | `qjsm tests/bindings/midifile-fixtures.js` regenerates all | T1–T9 import fixtures from here; generator committed alongside |
| T1 | **D1** stop zeroing `running_status` in the meta/sysex branches of `js_midifile_parse` | ~4 lines | `test-m11.js` | parse of the running-status fixture deepEquals `lib/smf.js` parse |
| T2 | **D2** any `0x2f` meta ends the track: consume VLQ + payload, push nothing, stop | ~6 | `test-m12.js` | event stream + `track.end` match JS |
| T3 | **D3** emit the cut-off warning on truncated VLQ in the meta and sysex branches (lenient and strict paths) | ~4 | `test-m13.js` | warning string byte-identical to JS `parse` warning |
| T4 | **D4** warn on unknown SMPTE rate, keep the fps 25 fallback | ~5 | `test-m14.js` | `{fps:25, tpf:...}` + warning matches JS |
| T5 | **D6** `RangeError('bad tick <t>')` when tick is not a non-negative integer: check `JS_IsNumber` + floor-identity before `JS_ToInt64` in `js_midifile_write` | ~8 | `test-m15.js` | identical RangeError text to JS `write` |
| T6 | **D7** accept plain arrays for `meta.data` and `bytes` (element-by-element copy when not a TypedArray) | ~20 | `test-m16.js` | output bytes equal JS `write` of the same Song |
| T7 | **D8** unknown `smpte.fps` → write the 25 fps division byte, no throw | ~5 | `test-m17.js` | bytes equal JS `write` |
| T8 | **D9** drop channel-status range validation in `write`; pass channel/system bytes through | −10 | `test-m18.js` | bytes equal JS `write` for the audit-range fixture |
| T9 | **D10** `end`: missing → 0, keep `(tr.end \|\| 0)` semantics | ~3 | `test-m19.js` | end-of-track delta matches JS |
| T10 | **JS↔C diff driver** — `tests/bindings/midifile-diff.js`: for every fixture, `native.parse` vs `smf.parse` deepEqual on **both** `song` and `warnings`; `native.write(smf.parse(b).song)` byte-equal to `smf.write(...)`; register ctest `midifile-diff` | new, ~70 | `qjsm tests/bindings/midifile-diff.js` | exit 0, one diff() per fixture |
| T11 | **Corpus gate** — extend `tests/bindings/midifile-corpus.js` to compare warnings (currently bytes only) and add a `parse(write(parse(f)))` round-trip assert | ~25 | `SMF_CORPUS=$(ls tests/midi/*.mid \| tr ' ' '\n') qjsm tests/bindings/midifile-corpus.js` | zero diffs across every `tests/midi` file, warnings included |
| T12 | **Gate + docs** (TODO 23l/23m): time JS vs native parse/write over the corpus; write the parity section into `doc/native/midifile.md`; ChangeLog entry; tick 23l/23m in TODO.md | doc ~20 lines | timing table in the doc | doc committed, TODO updated |

**Order.** T0 first (fixtures are shared). T1–T9 are independent of each
other and can land in any order, each with its own commit and its own
`smf-native` ctest run green. T10 (the diff driver that asserts the union)
lands after all of T1–T9; T11 after T10; T12 closes the item.

**Bound check.** No task touches `third_party/midifile` or `smf::MidiFile`
at all — the module stops *using* the midifile library for parse/write and
only keeps it as the output-reader oracle in the diff/corpus tests and for
the `miditool` binary (TODO 24).

## Explicit non-goals

- Re-implementing the ten view/clock functions in C++ — they stay in
  `lib/smf.js` and are re-exported by `lib/smf-native.js`.
- `miditool` subcommands (TODO 24) — separate work item.
- Patches to `third_party/midifile` (`patches/`, TODO 23f) — no longer on
  the critical path for parse/write parity, only for the tools' oracle use.
- SMPTE *playback* clocking in the views (`ticksToMs` under SMPTE) — stays
  JS as today.

## Per-task detail (for the implementer)

**T1.** In the `b == 0xFF` branch, the final `running_status = 0;` line and
the equivalent in the `0xf0/0xf7` branch are removed; the `else` (data-byte)
branch keeps its reset. JS reference: `lib/smf.js` `parseTrack`, the meta and
sysex blocks never touch `run`.

**T2.** Replace `if(meta_type == 0x2F && meta_len == 0)` with
`if(meta_type == 0x2F)` and move the `p += meta_len` *before* the
`end_of_track = true; break;` so a 0x2f with payload is consumed exactly as
the JS does (`q += n` then stop; `end` is the current tick, not the last
*pushed* event).

**T3.** Both `if(!read_vlq(data, track_end, &p, &meta_len)) break;` and the
sysex equivalent gain the same
`warn(... "track N: event cut off at byte <p>" ...); break;` the channel
branch already has.

**T4.** In the header decode, when `fps_code` is not one of -24/-25/-29/-30:
emit `warn("unknown SMPTE frame rate " + (256 - (division_raw >> 8)))`
(lenient) / throw (strict) before falling back to 25.

**T5.** Before `JS_ToInt64` in the event loop:
`if(JS_IsNumber(tick_val) && JS_NumberEqual? ...)` — practically: read with
`JS_ToFloat64`, require `isfinite && floor(v) == v && v >= 0`, else
`JS_ThrowRangeError(ctx, "midifile.write: bad tick <v>")` with the JS text
(`'bad tick ' + tick`). Note the JS throws *per event* before writing that
track — preserve ordering.

**T6.** `js_typedarray_copy`-style helper: when the property is a JS array
(`JS_IsArray`), read length + elements, copy. `event.bytes` for sysex and
`event.data` for meta both go through it.

**T7.** `js_smpte_fps_code`: on no match, use -25 (the 25 fps byte) instead
of throwing; matches `find(...) || 25`.

**T8.** Delete the `status` range check block in the channel/sysex write
path; keep the VLQ byte-count logic for sysex (`0xf0`/`0xf7` prefix +
length-1 payload).

**T9.** Read `track.end` with the `|| 0` idiom: `JS_GetPropertyStr` then
coerce — `undefined` → 0, falsy number → 0 (JS `|| 0` semantics: only 0,
NaN, undefined, null → 0).

**T10.** tinytest driver: for each fixture file, load `lib/smf.js` and the
native module in the same qjsm process, `deepEqual(songNative, songJs)`,
`deepEqual(warningsNative, warningsJs)`, and
`byteEqual(nativeWrite(jsParse(song)), jsWrite(jsParse(bytes)))`. Register
as ctest `midifile-diff` next to `smf-native` in `CMakeLists.txt`.

**T11.** `midifile-corpus.js` already deep-compares parsed Songs; add the
warnings array to the comparison and assert
`parse(write(parse(f).song))` re-parse equality (byte round-trip).

**T12.** `console.time` / `Date.now` loops over the corpus for JS parse and
native parse (and write); table into `doc/native/midifile.md`; ChangeLog
entry; tick 23l, 23m.
