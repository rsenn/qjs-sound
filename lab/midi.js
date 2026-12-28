/*
 * midi.js - load a Standard MIDI File and render it with a lab instrument
 * (lib/smf.js, pure JS; fs for the file).
 *
 * Every function returns data and prints nothing, like io.js.
 */
import { channelView, tempoMap, ticksToMs, parse } from '../lib/smf.js';
import { config } from './graph.js';

/* General MIDI percussion, channel 10 */
const DRUMS = 9;

/* read a MIDI file as its notes on a clock in seconds.
 *
 *   returns  { file, bpm, length, warnings, tracks: [{ name,
 *            notes: [{ start, dur, note, vel, ch }],
 *            events: [{ time, bytes }] }] }  channel messages, as in the file
 *
 *   throws   Error for a missing file or one that is not MIDI */
export async function loadSong(file) {
  const { default: fs } = await import('fs');
  const { song, warnings } = parse(fs.readFileSync(file));
  const map = tempoMap(song);
  const view = channelView(song);
  const sec = tick => ticksToMs(song, tick, map) / 1000;
  const tracks = view.tracks.map((t, i) => ({
    name: t.name,
    notes: t.notes.map(n => ({ start: sec(n.tick), dur: sec(n.tick + n.dur) - sec(n.tick), note: n.note, vel: n.vel, ch: n.ch })),
    events: song.tracks[i].events.filter(e => e.meta === undefined && e.bytes[0] < 0xf0).map(e => ({ time: sec(e.tick), bytes: e.bytes }))
  }));
  const length = tracks.reduce((m, t) => t.notes.reduce((a, n) => Math.max(a, n.start + n.dur), m), 0);

  return { file, bpm: view.bpm, length, warnings, tracks };
}

/* play every note of a song on one instrument and mix the result. equal
 * notes (pitch and length) are rendered once.
 *
 *   object    song     from loadSong()
 *   function  voice    async ({ freq, hold, dur }) returns the samples
 *   number    track    only this track, default all
 *   number    seconds  stop taking notes here, default the whole song
 *   number    tail     seconds a note rings after key up, default 0.5
 *   boolean   drums    also play channel 10, default false
 *
 *   returns  { pcm, notes, scaled }  scaled: the gain that avoided clipping */
export async function renderSong(song, voice, { track, seconds = Infinity, tail = 0.5, drums = false } = {}) {
  if(track !== undefined && !song.tracks[track]) throw new Error(`no track ${track}, the file has 0 .. ${song.tracks.length - 1}`);
  if(!(tail >= 0 && tail <= 30)) throw new Error(`tail must be 0 .. 30, got ${tail}`);

  const tracks = track === undefined ? song.tracks : [song.tracks[track]];
  const notes = tracks.flatMap(t => t.notes).filter(n => n.start < seconds && (drums || n.ch != DRUMS));

  if(!notes.length) throw new Error('no notes to play (channel 10 needs drums=true)');

  const end = notes.reduce((m, n) => Math.max(m, n.start + n.dur), 0) + tail;
  const pcm = new Float32Array(Math.ceil(end * config.sr));
  const made = new Map();

  for(const n of notes) {
    /* 10 ms steps, so near-equal lengths share one rendering */
    const hold = Math.max(1, Math.round(n.dur * 100)) / 100;
    const key = `${n.note}:${hold}`;
    let one = made.get(key);

    if(!one) made.set(key, (one = await voice({ freq: 440 * 2 ** ((n.note - 69) / 12), hold, dur: hold + tail })));

    const at = Math.round(n.start * config.sr);
    const count = Math.min(one.length, pcm.length - at);
    const gain = n.vel / 127;

    for(let i = 0; i < count; i++) pcm[at + i] += one[i] * gain;
  }

  const peak = pcm.reduce((m, v) => Math.max(m, Math.abs(v)), 0);
  const scaled = peak > 1 ? 0.98 / peak : 1;

  if(scaled < 1) for(let i = 0; i < pcm.length; i++) pcm[i] *= scaled;

  return { pcm, notes: notes.length, scaled };
}
