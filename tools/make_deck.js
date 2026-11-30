// Writes the empty song the app starts with (blank.smx): sixteen sampler slots, each with four one-bar patterns, and the deck switched on.
//   node tools/make_deck.js
const fs = require('fs'), path = require('path');
function song(title) {
  const o = ['smx 2', `title "${title}"`, 'bpm 120', 'swing 0', 'key 0 0'];
  for (let t = 0; t < 16; t++) { o.push('trk add 2', `trk name ${t} "EMPTY"`, `p ${t} 0 0.7`); for (let b = 0; b < 4; b++) o.push(`blk add ${t} 1 "${'ABCD'[b]}"`); }
  o.push('sel track 0', 'sel bpmset 0', 'sel keyset 0'); for (let t = 0; t < 16; t++) o.push(`sel dv${t} 0`);   // what is selected lives outside the song, so a new song puts it back
  o.push('loop 0 0 4', 'm 0.4 0.45 0.5 0.6 0.4 0.5 0.5 0.3 0.15 0.5 0.38 0.8 0 0 0 0', 'ring 3', 'ducksrc -1');
  return o.join('\n') + '\n';
}
fs.writeFileSync(path.join(__dirname, '../app/src/main/assets/blank.smx'), song('NEW SONG'));
fs.writeFileSync(path.join(__dirname, '../app/src/main/assets/demo.smx'), song('NEW SONG'));
