import * as m from 'midifile';
try { m.parse(5); } catch(e) { console.log(e.message); }