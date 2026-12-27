// midifile-corpus: compares native and JS backends on a corpus of MIDI files.
// Set SMF_CORPUS=<text file with one .mid path per line> to run.
// Without it, the test prints "skipped: no corpus" and exits 0.

import * as tinytest from '../tinytest.js';
import * as fs from 'fs';

const { assert, eq, tests } = tinytest;

const CORPUS_FILE = (typeof process !== 'undefined' && process.env && process.env.SMF_CORPUS) || '';

if(!CORPUS_FILE) {
  console.log('skipped: no corpus');
  tests({ 'corpus diff (skipped)'() { eq(0, 0); } });
} else {
  // Read corpus file paths
  let corpusPaths;
  try {
    const content = fs.readFileSync(CORPUS_FILE, 'utf-8');
    corpusPaths = content.trim().split('\n').filter(p => p.trim());
  } catch(e) {
    console.log('skipped: cannot read corpus file');
    tests({ 'corpus diff (skipped)'() { eq(0, 0); } });
    corpusPaths = [];
  }

  const J = v => JSON.stringify(v, (k, x) => (x instanceof Uint8Array ? { u8: [...x] } : x));
  const same = (a, b) => assert(J(a) === J(b), 'not equal');

  const smf_native = await import('../../lib/smf-native.js');
  const smf_js = await import('../../lib/smf.js');

  let differences = 0;
  const firstDiffs = [];

  for(const path of corpusPaths) {
    try {
      let data;
      try {
        data = new Uint8Array(fs.readFileSync(path));
      } catch(e) {
        console.log('unreadable: ' + path);
        continue;
      }

      // a file both parsers reject with the same message is no difference
      const attempt = smf => {
        try {
          return smf.parse(data);
        } catch(e) {
          return { error: e.message };
        }
      };
      const native = attempt(smf_native);
      const js = attempt(smf_js);

      if(native.error !== undefined || js.error !== undefined) {
        if(native.error !== js.error) {
          differences++;
          if(firstDiffs.length < 5) firstDiffs.push({ path, reason: 'error' });
        }
        continue;
      }

      const { song: nativeSong, warnings: nativeWarnings } = native;
      const { song: jsSong, warnings: jsWarnings } = js;

      // Check for ticks above 0x0fffffff
      let skip = false;
      for(const tr of nativeSong.tracks) {
        for(const ev of tr.events) {
          if(ev.tick > 0x0fffffff) {
            skip = true;
            break;
          }
        }
        if(skip) break;
      }
      if(skip) continue;

      // Compare parse results
      if(J(nativeSong) !== J(jsSong) || J(nativeWarnings) !== J(jsWarnings)) {
        differences++;
        if(firstDiffs.length < 5) firstDiffs.push({ path, reason: 'parse' });
        continue;
      }

      // Compare write results
      const nativeBytes = smf_native.write(nativeSong);
      const jsBytes = smf_js.write(jsSong);

      if(Array.from(nativeBytes).join(',') !== Array.from(jsBytes).join(',')) {
        differences++;
        if(firstDiffs.length < 5) firstDiffs.push({ path, reason: 'write' });
      }
    } catch(e) {
      // If either throws, count as difference
      differences++;
      if(firstDiffs.length < 5) firstDiffs.push({ path, reason: 'exception: ' + e.message });
    }
  }

  console.log('First 5 differences:');
  for(const d of firstDiffs) {
    console.log('  ' + d.path + ' (' + d.reason + ')');
  }
  console.log('Total differences: ' + differences);

  tests({
    'corpus diff'() {
      eq(0, differences);
    }
  });
}