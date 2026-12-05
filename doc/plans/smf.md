# SMF: one Song, a JS codec and a native backend

Standard MIDI Files are read and written in several projects, each with its own copy
(glassloom `app/music/midifile.js`, qjs-ort `lab/midi-model.js` and `lab/demos/common.js`).
`lib/smf.js` is the one pure-JS implementation; `quickjs-midifile.cpp` (craigsapp/midifile) is
planned as a faster backend for `parse()` and `write()` only. Decided 2026-12-04.

## Layers

| Layer | Where | Backend |
|---|---|---|
| `parse(bytes, {strict})`, `write(song)` | `lib/smf.js`, later `quickjs-midifile.cpp` | JS or native, same Song |
| `channelView`, `merged`, `timeline`/`tempoMap`/`ticksToMs`/`msToTicks`, `songInfo`, `notes`, `fromTracks`, `sortEvents` | `lib/smf.js` | JS only, on the Song |
| quantizers, generators, app formats (glassloom's `notesToSteps`, `glm` meta; qjs-ort's 16ths) | the client | the client |

## The Song

```js
{ format, ppq | smpte: { fps, tpf },
  tracks: [ { end, events: [ { tick, bytes } | { tick, meta, data } ] } ] }
```

- channel events and sysex are plain arrays of wire bytes (a sysex starts with 0xf0, or 0xf7 for a
  continuation, and keeps its closing 0xf7); meta data is a raw `Uint8Array`
- the end-of-track event is `end`, never an event; a track name is the meta 0x03 event, decoded by the
  views (UTF-8, Latin-1 when that is not valid), not a field
- `write(song)` writes exactly the Song `parse()` returned: `parse(write(s)).song` equals `s`. Conveniences
  (tempo track from a bpm, names, end padding, note-off before note-on) are `fromTracks()` and
  `sortEvents()`, so a native `write` never has to know them
- `smpte.fps` is 24, 25, 29.97 (header byte -29, drop frame) or 30; under SMPTE `ticksToMs` ignores tempo

## Rules the views apply

- `notes()` pairs per channel and key: velocity-0 note-on is an off, an off without an open note is ignored,
  a repeated on replaces the open one (the earlier is lost), notes still open at the end are dropped; the
  result is in the order the notes end
- the first meta 0x03 of a track is its name (glassloom took the last one; a file with two names has the
  track name first)
- `channelView().bpm` is the first tempo event of the file in track order, two decimals, 120 without one

## Lenient reading

`parse()` never throws on damage, it returns `warnings` (`strict: true` throws the first one). It throws
`not a MIDI file` without an MThd header only. What it recovers:

- a chunk length that overruns the file: the track ends at the data; one that is too long (the next MTrk
  follows the end-of-track event): resumes at that MTrk
- garbage between tracks (a stray byte): scans forward for the next MTrk
- more MTrk chunks than the header counts: all are read (warns)
- a data byte with no running status, a stray 0xf1..0xfe byte: skipped
- events after the end-of-track event of a track are ignored (glassloom read them)

## Clients and what stays theirs

| Client | Uses | Keeps |
|---|---|---|
| glassloom | `parse`, `write`, `fromTracks`, `channelView`, `merged`, `timeline` | `glm` meta (0x7f, `7d GLM 1` + JSON), generators, quantizers, bpm to 2 decimals |
| qjs-ort | `parse`, `write`, `sortEvents`, `notes` | notes in 16ths, bpm as an integer (0 without a tempo), first program per channel, format 0 writer, throw on SMPTE |

glassloom's `writeMidi` took a sysex in file form (`[0xf0, length, ...data, 0xf7]`) while its reader returns wire
form; a migrated writer takes the wire form (`[0xf0, ...data, 0xf7]`) like the Song. Shown in a scratch copy of
glassloom whose `readMidi`, `readEvents`, `writeMidi` and `smfTimeline` delegate to `lib/smf.js`: its
`tests/midifile.test.mjs` and `smf-time.test.mjs` pass, with that one conversion in the adapter.

qjs-ort and other projects copy `lib/smf.js` unchanged (the banner names the source; `diff` shows drift).

## Conformance

- `tests/lib/smf-test.js` (ctest `smf-lib`): hand-built files, SMPTE, sysex, damaged input, on qjsm and node
- done once against glassloom: `fromTracks`+`write` equals its `writeMidi` byte for byte; `channelView`,
  `merged`, `timeline` equal `readMidi`, `readEvents`, `smfTimeline` on 153 of 181 corpus files (all `.mid`
  files found under `~/Sources`, every 20th plus the known-bad ones), compared after two normalizations: the
  track name (first meta 0x03, not last) and tracks beyond the header's count dropped. The other 28: 12 are
  not MIDI files (both throw), 1 is an SMPTE file glassloom rejects, 14 are in directories named `Invalid` or
  `MIDIBad` (different recovery), 1 is damaged (`JZZ-midi-SMF/test/midi/6.mid`, a stray byte between tracks,
  all 15 tracks recovered here, 6 there)
- done for qjs-ort: writes of both writers byte-identical, reads equal on all valid files
- planned: the same corpus through the native backend, diffed against `lib/smf.js` and against the npm
  `midi-file` package

## Native backend (planned, not written)

`quickjs-midifile.cpp` is a skeleton: it loads, links midifile and exports `parse` and `write` as "not
implemented" plus `probe()`. Facts about midifile 98917df, read in its source:

- `read()` aborts on the first bad byte (`m_rwstatus`) and prints to `std::cerr`; there is no lenient mode,
  no warnings list. The binding needs its own pre-scan (header, chunk walk) or a lenient fallback to the JS
  parser when midifile fails, and `std::cerr` redirected while reading
- SMPTE is reduced to `ticksPerQuarterNote = fps * subframes` (`MidiFile.cpp:407`), with -29 read as 29 and the
  split lost: the binding reads header bytes 12 and 13 itself to fill `smpte`
- `write()` calls `back()` on an empty track list: a track needs an end-of-track event first
- running status with meta/sysex is an error there, the JS parser carries it
- a meta or sysex length of 81 80 00 is mis-decoded (BUGS: midifile-meta-length-second-vlq-byte-0x80); a
  patch in `patches/` or the pre-scan covers it
- events carry tick and raw bytes (`MidiEvent`, `MidiMessage`), so Song events map one to one; time in
  seconds is not wanted (the JS views do it)

Why not libremidi: C++20, throws on malformed meta, and a Song needs no player or device layer. midifile is
C++11, BSD-2, no dependencies.

Written when the first client needs the speed (large files); until then `lib/smf.js` is enough.

## Order

1. `lib/smf.js` and its tests, qjs-ort migrated (done)
2. glassloom migrated to a copy of `lib/smf.js`, its `tests/midifile.test.mjs` and `smf-time.test.mjs` as the
   conformance suite
3. native `parse`/`write`, corpus diff of both backends
