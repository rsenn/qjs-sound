// labsound-offline-param-and-convolver: ConvolverNode.buffer returns the
// AudioBuffer that was assigned (c.buffer === ab), and the pan AudioParam of
// a StereoPannerNode has defaultValue 0 as in Web Audio.

import * as ls from 'labsound';
import * as std from 'std';

let failed = 0;
const check = (name, ok, info = '') => {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`);
  if(!ok) failed++;
};

const ctx = new ls.OfflineAudioContext(1, 1024, 44100);

const ab = ctx.createBuffer(1, 64, 44100);
const conv = new ls.ConvolverNode(ctx);
check('buffer is null before assignment', conv.buffer === null);
conv.buffer = ab;
check('buffer === assigned AudioBuffer', conv.buffer === ab);

const ab2 = ctx.createBuffer(1, 32, 44100);
conv.buffer = ab2;
check('buffer follows a second assignment', conv.buffer === ab2 && conv.buffer !== ab);

const pan = new ls.StereoPannerNode(ctx).pan;
check('pan.defaultValue is 0', pan.defaultValue === 0, String(pan.defaultValue));
check('pan.value is 0', pan.value === 0, String(pan.value));
check('gain.defaultValue is unchanged', ctx.createGain().gain.defaultValue === 1);

std.exit(failed ? 1 : 0);
