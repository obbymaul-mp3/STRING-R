// Writes the two songs the app ships with: an empty ring (blank.smx) and a small trance loop to play with (demo.smx).
// A ring song is eight tracks, each with eight one-bar blocks (the scenes) placed at bars 0..7. Scene n plays as "loop 1 n n+1".
//   node tools/make_ring.js
const fs = require('fs'), path = require('path'), vm = require('vm');
const D = vm.runInNewContext(fs.readFileSync(path.join(__dirname, '../app/src/main/assets/ui/data.js'), 'utf8') + ';SMD');
const snd = (n) => D.SOUNDS.find(s => s.name === n), base = { 2: .8, 3: .15, 5: 0, 6: 0, 7: 0, 12: .5, 16: .02, 17: .45, 18: .7, 19: .3, 20: .45, 21: .3, 22: .3, 23: .4, 24: 0, 25: .6, 26: .5, 27: 0, 31: .4, 32: 0, 33: 0 };
const DR = [['KICK', '0 0.45 0.4 0.9 0.5 0.45'], ['CLAP', '2 0.5 0.45 0.75 0.5 0.5'], ['HAT', '3 0.6 0.25 0.68 0.5 0.7'], ['PERC', '6 0.5 0.3 0.6 0.5 0.5']];
const ME = [['BASS', 'ROLLING BASS', 36, .6], ['LEAD', 'ANTHEM PLUCK', 48, .35], ['ARP', 'CHIP LEAD', 48, .35], ['STAB', 'RAVE STAB', 48, .45]];
const KEY = 9, MASK = D.SCALES[1][1];
const deg = (b, i) => { let p = b + KEY, n = 0; for (;; p++) if (MASK & (1 << (((p - KEY) % 12 + 12) % 12))) { if (n++ === i) return p; } };
function song(title, scenes) {
  const o = ['smx 2', `title "${title}"`, 'bpm 138', 'swing 0', `key ${KEY} 1`];
  DR.forEach(([n, p], t) => { o.push('trk add 0'); for (let i = 0; i < 16; i++) o.push(i ? `pad ${t} ${i} 10 0.5 0.5 0.8 0.5 0.5 -1` : `pad ${t} 0 ${p} -1`); o.push(`p ${t} 16 0`, `p ${t} 0 ${t === 0 ? .8 : .7}`, `trk name ${t} "${n}"`); });
  ME.forEach(([n, s, b, duck], k) => { const t = 4 + k, S = snd(s); o.push('trk add 1', `trk eng ${t} ${S.eng}`); for (const [i, v] of Object.entries({ ...base, ...S.p })) o.push(`p ${t} ${i} ${v}`); o.push(`p ${t} 9 ${duck}`, `p ${t} 0 ${k === 0 ? .75 : .62}`, `trk name ${t} "${s}"`); });
  for (let t = 0; t < 8; t++) for (let sc = 0; sc < 8; sc++) { o.push(`blk add ${t} 1 "SCENE ${sc + 1}"`);
    for (const [st, d = 0, r = 1, c = 100] of ((scenes[sc] || [])[t] || [])) { const p = t < 4 ? 0 : deg(ME[t - 4][2], d); for (let i = 0; i < r; i++) o.push(`n ${t} ${sc} ${st * 24 + i * (24 / r)} ${Math.max(6, 24 / r - (t < 4 ? 0 : 4))} ${p} 0.85${c < 100 ? ' ' + c : ''}`); }
    o.push(`pl add ${t} ${sc} ${sc}`); }
  o.push('loop 1 0 1', 'm 0.4 0.45 0.5 0.6 0.4 0.5 0.5 0.3 0.15 0.5 0.38 0.8 0 0 0 0', 'ring 1', 'ring 2', 'ducksrc 0');   // ring 2 lays the scenes out eight bars apart
  return o.join('\n') + '\n';
}
const four = [0, 4, 8, 12].map(s => [s]), offb = [2, 6, 10, 14].map(s => [s]);
const A = [four, [[4], [12]], [...offb, [1, 0, 1, 50], [14, 0, 2]].sort((x, y) => x[0] - y[0]).filter((x, i, a) => !i || a[i - 1][0] !== x[0] || x.length > 1), [[3], [11, 0, 1, 75]],
  [1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15].map(s => [s, s === 15 ? 2 : 0]), [], [0, 2, 3, 6, 8, 10, 11, 14].map((s, i) => [s, [7, 9, 11, 9, 7, 9, 12, 11][i]]), []];
const B = [[...four, [14, 0, 1, 50]], [[4], [12], [15, 0, 1, 50]], [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15].filter(s => s % 4).map(s => [s, 0, s === 14 ? 3 : 1, s % 4 === 2 ? 100 : 75]), [[3], [6], [11], [14, 0, 1, 50]],
  A[4], [0, 3, 6, 10, 12].map((s, i) => [s, [9, 11, 12, 11, 9][i]]), A[6], [[0, 7], [6, 7], [12, 9]]];
fs.writeFileSync(path.join(__dirname, '../app/src/main/assets/blank.smx'), song('NEW RING', []));
fs.writeFileSync(path.join(__dirname, '../app/src/main/assets/demo.smx'), song('FIRST RING', [A, B]));
