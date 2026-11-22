// STRING-R, the ring: sixteen standing stones round a heart. One bar, eight tracks, eight scenes.
// Four drums and four voices. Light a stone to put a step there; hold a step "in hand" to enchant it (octave, repeats, chance).
// Both screens load this file. Everything the ring knows lives in the engine as ordinary notes, so saving, undo and export just work:
//   track t, scene s  =  block s of track t, one bar long, placed at bar s.   Scene s plays as "loop 1 s s+1"; a change of scene waits for the bar line ("qloop").
//   a step            =  the notes inside one sixteenth: repeats are 2, 3 or 4 notes in the step, chance is the note's fifth number.
'use strict';
const RG = {
  TR: [{ n: 'KICK', c: '#e8b23c' }, { n: 'CLAP', c: '#ff8a4a' }, { n: 'HAT', c: '#f4e6c4' }, { n: 'PERC', c: '#b4f07a' },
    { n: 'BASS', c: '#8f82ff', base: 36 }, { n: 'LEAD', c: '#ff4fa8', base: 48 }, { n: 'ARP', c: '#4fd6c8', base: 48 }, { n: 'STAB', c: '#66b4ff', base: 48 }],
  // where the stones stand in the picture (bg/ring.png, 960 x 540): top centre, bottom centre, top right corner
  POS: {"heart":[480,232],"s0":[480,141],"s0b":[480,217],"s0r":[496,141],"s1":[565,160],"s1b":[560,222],"s1r":[581,160],"s2":[647,174],"s2b":[636,238],"s2r":[664,174],"s3":[720,197],"s3b":[703,265],"s3r":[738,197],"s4":[779,211],"s4b":[750,304],"s4r":[801,211],"s5":[792,274],"s5b":[764,354],"s5r":[816,274],"s6":[754,323],"s6b":[726,409],"s6r":[781,323],"s7":[644,365],"s7b":[626,454],"s7r":[675,365],"s8":[480,357],"s8b":[480,472],"s8r":[513,357],"s9":[316,365],"s9b":[334,454],"s9r":[347,365],"s10":[206,323],"s10b":[234,409],"s10r":[234,323],"s11":[168,274],"s11b":[196,354],"s11r":[192,274],"s12":[181,211],"s12b":[210,304],"s12r":[202,211],"s13":[240,197],"s13b":[257,265],"s13r":[259,197],"s14":[313,174],"s14b":[324,238],"s14r":[330,174],"s15":[395,160],"s15b":[400,222],"s15r":[411,160]},
  PAGES: ['PADS', 'SOUND', 'GROOVE', 'FX', 'MASTER'], memo: { v: -1, m: {} }, handT: 0, handK: '', pos: -1, held: {},
};
const SWORD = ['...k..........', '..kgk.........', 'kkkgkkkkkkkk..', 'kpgswwwwwwwwk.', 'kpgsbbbbbbbbbk', 'kkkgkkkkkkkk..', '..kgk.........', '...k..........'], SWC = { k: '#0b0716', g: '#e8b23c', p: '#ff4fa8', s: '#9fb4e8', w: '#fff', b: '#9fb4e8' };
function rSword(s, st = '') { let o = `<svg class="r-bob" aria-hidden="true" viewBox="0 0 14 8" shape-rendering="crispEdges" style="width:${1.4 * s}rem;height:${.8 * s}rem;flex-shrink:0;${st}">`; SWORD.forEach((r, y) => { for (let x = 0; x < 14; x++) if (r[x] !== '.') o += `<rect x="${x}" y="${y}" width="1" height="1" fill="${SWC[r[x]]}"/>`; }); return o + '</svg>'; }
const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

// ---------------------------------------------------------------- reading the ring out of the song
const rOn = () => !!(S.st && S.st.ring && S.st.tracks.length >= 8 && S.st.tracks.slice(0, 8).every(T => T.blocks.length >= 8));
const rT = () => clamp(sel('track', 0), 0, 7), rSc = () => clamp(S.st.loopA, 0, 7), rQ = () => (S.st.q >= 0 && S.st.q < 8 ? S.st.q : -1);
const rKeys = () => sel('rmode', 0) === 1, rNote = () => clamp(sel('rnote', 7), 0, 15), rHand = () => sel('rhand', -1), rPage = () => clamp(sel('rpage', 0), 0, RG.PAGES.length - 1);
// the pitch of pad i on a track: the i-th note of the song's scale, counted up from the track's own low note
function rPitch(t, i) { if (t < 4) return 0; const st = S.st, mask = D.SCALES[st.scale][1]; let p = RG.TR[t].base + st.key, n = 0; for (; p < 127; p++) if ((mask >> (((p - st.key) % 12 + 12) % 12)) & 1) { if (n++ === i) return p; } return 127; }
function rSteps(t, sc) { const M = RG.memo; if (M.v !== S.v) { M.v = S.v; M.m = {}; } const k = t * 8 + sc; if (M.m[k]) return M.m[k]; const B = S.st.tracks[t].blocks[sc], o = Array(16).fill(null);
  if (B) for (const [s, , p, v, c] of B.n) { const i = Math.floor(s / 24); if (i < 0 || i > 15) continue; if (!o[i]) o[i] = { p, r: 1, c: c == null ? 100 : c, v, s }; else { o[i].r = Math.min(4, o[i].r + 1); if (s < o[i].s) { o[i].p = p; o[i].s = s; } } }
  return (M.m[k] = o); }
const rFilled = (sc) => S.st.tracks.slice(0, 8).some(T => T.blocks[sc] && T.blocks[sc].n.length > 0);
const rStepCmds = (t, sc, i, x) => { const o = [`nstep ${t} ${sc} ${i}`]; if (x) { const d = 24 / x.r; for (let k = 0; k < x.r; k++) o.push(`n ${t} ${sc} ${i * 24 + k * d} ${t < 4 ? d : Math.max(5, d - 4)} ${x.p} ${x.v || 0.85} ${x.c}`); } return o; };
const rVoice = (t) => { const T = S.st.tracks[t]; if (t < 4) { const p = T.pads[0], sm = p.type === 9 ? S.st.smp.find(s => s.id === p.smp) : null; return sm ? sm.name : D.DRUMS[p.type]; } if (T.type === 3) return 'PLAYS THE FM-1'; if (T.type === 2) { const sm = S.st.smp.find(s => s.id === T.smp); return sm ? sm.name : 'NO SAMPLE YET'; } return T.name; };
const rKind = (t) => { const T = S.st.tracks[t]; return T.mute ? 'MUTE' : T.type === 3 ? 'FM-1' : (t < 4 ? T.pads[0].type === 9 : T.type === 2) ? 'SMPL' : 'THOR'; };
const rStepText = (t, x) => [(t >= 4 ? noteName(x.p) : ''), (x.r > 1 ? '×' + x.r : ''), (x.c < 100 ? x.c + '%' : '')].filter(Boolean).join(' ');

// ---------------------------------------------------------------- playing and writing
// hear one note now without it being remembered for capture
function rHit(t, p, ms) { C(`non ${t} ${p} 0.9 1`); setTimeout(() => C(`noff ${t} ${p}`), ms || 160); }
function rPlay() { const st = S.st; if (st.playing) C('stop'); else { if (!st.loopOn || st.mode !== 0 || st.loopB !== st.loopA + 1 || st.loopA > 7) C(`qloop ${rSc()} ${rSc() + 1}`); C('play'); } sync(); }
function rTrack(t) { t = clamp(t, 0, 7); if (t === rT()) return; C(`sel track ${t}`); C('sel rhand -1'); C('sel pad 0'); sync(); }
function rScene(n) { n = clamp(n, 0, 7); C(`qloop ${n} ${n + 1}`); C('sel rhand -1'); sync(); if (S.st.playing && rQ() >= 0) toast('SCENE ' + (n + 1) + ' AT THE NEXT BAR'); }
// a pad or a stone in steps mode: empty lights it and takes it in hand; lit takes it in hand; in hand already puts it out
function rPad(i) { const t = rT(), sc = rSc(), x = rSteps(t, sc)[i];
  if (x) { if (rHand() === i) return edit(rStepCmds(t, sc, i, null), 'sel rhand -1'); C(`sel rhand ${i}`); sync(); if (!S.st.playing) rHit(t, x.p); return; }
  const p = rPitch(t, rNote()); edit(rStepCmds(t, sc, i, { p, r: 1, c: 100 }), `sel rhand ${i}`); if (!S.st.playing) rHit(t, p); }
function rEnchant(d) { const t = rT(), sc = rSc(), i = rHand(), x = rSteps(t, sc)[i]; if (!x) return setSel('rhand', -1); const y = { p: x.p, r: x.r, c: x.c, v: x.v };
  if (d === 'UP' || d === 'DOWN') { if (t < 4) return toast('DRUMS HAVE NO OCTAVE · ▶ REPEATS · ◀ CHANCE'); const p = y.p + (d === 'UP' ? 12 : -12); if (p < 12 || p > 108) return; y.p = p; }
  else if (d === 'RIGHT') y.r = y.r % 4 + 1; else y.c = y.c <= 25 ? 100 : y.c - 25;
  RG.handT = performance.now(); edit(rStepCmds(t, sc, i, y)); if (!S.st.playing) for (let k = 0; k < y.r; k++) setTimeout(() => rHit(t, y.p, 90), k * 110 / y.r); }
const pick = (a) => a[Math.floor(Math.random() * a.length)];
function euclid(k, rot = 0) { const o = Array(16).fill(false); for (let i = 0; i < k; i++) o[(Math.floor(i * 16 / k) + rot) % 16] = true; return o; }
// a row is sixteen of null or { d: scale step, r, c }
const rRowCmds = (t, sc, row) => [`nclear ${t} ${sc} 0`, ...row.flatMap((x, i) => x ? rStepCmds(t, sc, i, { p: rPitch(t, x.d || 0), r: x.r || 1, c: x.c || 100 }).slice(1) : [])];
function rDiceRow(t) { const row = Array(16).fill(null), m = (d = 0) => ({ d, r: 1, c: 100 }), rnd = Math.random;
  if (t === 0) { for (let s = 0; s < 16; s += 4) row[s] = m(); if (rnd() < .45) row[pick([10, 14, 7])] = m(); }
  else if (t === 1) { row[4] = m(); row[12] = m(); if (rnd() < .4) { row[15] = m(); row[15].c = 50; } }
  else if (t === 2) { const k = pick(['off', '16', 'gallop']); for (let s = 0; s < 16; s++) if (k === 'off' ? s % 4 === 2 : k === '16' ? true : s % 4 !== 0) row[s] = m(); if (k !== 'off') for (let s = 0; s < 16; s++) if (row[s] && s % 4 !== 2) row[s].c = pick([100, 100, 75, 50]); const r = pick([6, 14, 10]); if (row[r]) row[r].r = pick([2, 3]); }
  else if (t === 3) euclid(pick([3, 5, 7]), pick([0, 1, 2, 3])).forEach((on, s) => { if (on) row[s] = m(); });
  else if (t === 4) { const root = pick([0, 0, 3, 4]); for (let s = 0; s < 16; s++) if (s % 4 !== 0) row[s] = m(root); if (rnd() < .6) row[15] = m(root + pick([2, 4])); if (rnd() < .4) row[7] = m(root + 7); }
  else if (t === 5) { let n = pick([7, 8, 9, 11]); euclid(pick([5, 6, 7, 9]), pick([0, 2, 3])).forEach((on, s) => { if (on) { row[s] = m(n); n = clamp(n + pick([-2, -1, -1, 1, 1, 2]), 4, 14); } }); }
  else if (t === 6) { const sh = pick([[0, 2, 4, 2], [0, 2, 4, 7], [4, 2, 0, 2], [0, 4, 7, 4]]), b = pick([7, 7, 9]); for (let s = 0; s < 16; s++) row[s] = m(Math.min(15, b + sh[s % 4])); }
  else { const b = pick([7, 9, 11]); for (const s of pick([[0, 6, 12], [0, 3, 8, 11], [2, 10], [0, 8, 14]])) row[s] = m(b); }
  return row; }
function rDice(t = rT()) { edit(rRowCmds(t, rSc(), rDiceRow(t)), 'sel rhand -1'); toast('THE DICE WROTE ' + RG.TR[t].n); }
// a small Heartstring: the heart beats, and each drum that fires may wake the next
function rHeart() { const d = [0, 1, 2, 3].map(() => Array(16).fill(null)), m = (c = 100, r = 1) => ({ d: 0, r, c }), rnd = Math.random;
  for (let s = 0; s < 16; s += 4) { d[0][s] = m(); if (rnd() < .92) d[2][s + 2] = m(); if (rnd() < .45) d[2][s + 1] = m(75); if (rnd() < .35) d[2][s + 3] = m(50); if (s % 8 === 4) { d[1][s] = m(); if (rnd() < .25) d[3][s + 1] = m(); } if (rnd() < .3) d[3][s + 3] = m(); }
  if (rnd() < .5 && d[2][14]) d[2][14].r = 3; if (rnd() < .35) d[0][10] = m();
  edit(d.flatMap((row, t) => rRowCmds(t, rSc(), row)), 'sel rhand -1'); toast('HEARTSTRING WROTE THE DRUMS'); }
function rCapture() { if (!S.st.playing) return toast('PRESS START, PLAY, THEN CAPTURE'); if (!(S.m && S.m.heard)) return toast('NOTHING PLAYED IN THE LAST BAR'); mark(); const n = parseInt(C('capture')) || 0; sync(); toast('CAPTURED ' + n + ' NOTE' + (n === 1 ? '' : 'S') + ' ONTO THE STONES'); }
function rMute(t = rT()) { const T = S.st.tracks[t]; C(`trk mute ${t} ${T.mute ? 0 : 1}`); sync(); toast(RG.TR[t].n + (T.mute ? ' BACK IN' : ' MUTED')); }
function rClear() { edit(`nclear ${rT()} ${rSc()} 0`, 'sel rhand -1'); toast(RG.TR[rT()].n + ' CLEARED'); }
function rCopyScene() { const sc = rSc(); let j = -1; for (let k = 1; k < 8; k++) { const q = (sc + k) % 8; if (!rFilled(q)) { j = q; break; } } if (j < 0) return toast('ALL EIGHT SCENES ARE FULL');
  edit([0, 1, 2, 3, 4, 5, 6, 7].map(t => `ncopy ${t} ${sc} ${j}`), `qloop ${j} ${j + 1}`, 'sel rhand -1'); toast('COPIED TO SCENE ' + (j + 1) + ': CHANGE THIS ONE'); }
function rChain() { const on = !sel('rchain', 0); setSel('rchain', on ? 1 : 0); toast(on ? 'SCENES NOW PLAY ONE AFTER ANOTHER' : 'STAYING ON THIS SCENE'); }
function rSetMode(keys) { C(`sel rmode ${keys ? 1 : 0}`); C('sel rhand -1'); sync(); }
// one of the sixteen pads as a key: drums play the four drums across, voices play the scale
function rKeyDown(i) { const t = rT(); if (t < 4) { const d = i % 4; C(`non ${d} 0 0.9`); return [d, 0]; } const p = rPitch(t, i); C(`non ${t} ${p} 0.9`); if (rNote() !== i) { C(`sel rnote ${i}`); sync(); } return [t, p]; }
// what a touch button or a real button asks for
function rDo(a, v) {
  if (a === 'pad') return rPad(+v); if (a === 'trk') return rTrack(+v); if (a === 'scene') return rScene(+v); if (a === 'play') return rPlay();
  if (a === 'dice') return rDice(); if (a === 'heart') return rHeart(); if (a === 'capture') return rCapture(); if (a === 'mute') return rMute(v === '' || v == null ? rT() : +v); if (a === 'clear') return rClear();
  if (a === 'copy') return rCopyScene(); if (a === 'chain') return rChain(); if (a === 'mode') return rSetMode(!rKeys()); if (a === 'page') return setSel('rpage', +v);
  if (a === 'files') return setSel('view', sel('view', 0) !== 0 ? 0 : 3); if (a === 'back') return setSel('view', 0); if (a === 'undo') { C('undo'); return sync(); }
  if (a === 'tempo' && window.tempoPop) return tempoPop();
}
// the real buttons. The big screen listens to them; the small screen only turns its own pages and works its dials.
function rAct(name) {
  if (document.querySelector('.pop')) { if (name === 'B') closePop(); return; }
  if (name === 'PLAY') return rPlay(); if (name === 'VIEW') return;
  if (sel('view', 0) === 3 || sel('view', 0) === 2) { if (name === 'B') setSel('view', 0); return; }
  if (name === 'L1' || name === 'R1') { const cur = rQ() >= 0 ? rQ() : rSc(); return rScene((cur + (name === 'R1' ? 1 : 7)) % 8); }
  if (name === 'X') return rCapture(); if (name === 'REC') { C('metro ' + (S.st.metro ? 0 : 1)); sync(); return toast(S.st.metro ? 'CLICK ON' : 'CLICK OFF'); }
  const t = rT(), hand = rHand(), inHand = hand >= 0 && rSteps(t, rSc())[hand];
  if (name[0] === 'N' && name.length > 1 && !isNaN(+name.slice(1))) { if (inHand && t >= 4 && !rKeys()) { const x = inHand; RG.handT = performance.now(); edit(rStepCmds(t, rSc(), hand, { p: +name.slice(1), r: x.r, c: x.c, v: x.v })); } return; }   // a key on the FM-1 names the note of the step in hand
  if (rPage() !== 0) return;                                      // on the other pages the d-pad and B belong to the dials
  if (name === 'A0') return rSetMode(!rKeys()); if (name === 'Y') return rDice();
  if (name === 'B') { if (inHand) return edit(rStepCmds(t, rSc(), hand, null), 'sel rhand -1'); return rMute(); }
  if (['UP', 'DOWN', 'LEFT', 'RIGHT'].includes(name)) { if (inHand) return rEnchant(name); if (name === 'UP' || name === 'DOWN') return rTrack(t + (name === 'DOWN' ? 1 : -1));
    if (t >= 4) { const n = clamp(rNote() + (name === 'RIGHT' ? 1 : -1), 0, 15); setSel('rnote', n); rHit(t, rPitch(t, n)); } }
}

// ---------------------------------------------------------------- the big screen
let rgEl = null, rgHud = null, rgOver = null, rgOverKey = '', rgOverCur = null;
function rgShow(on) { if (rgEl) rgEl.style.display = on ? 'block' : 'none'; }
function rgTopBuild(app) {
  const Q = RG.POS; let o = `<img class="r-px" src="bg/ring.png" alt="" style="position:absolute;left:0;top:0;width:96rem;height:54rem"><div class="r-vig"></div><div id="rhb" class="r-so" style="left:${Q.heart[0] / 10 - 6}rem;top:${Q.heart[1] / 10 - 5.5}rem;width:12rem;height:11rem;border-radius:50%;background:radial-gradient(circle,rgba(255,120,190,.75),rgba(255,79,168,0) 68%);opacity:0"></div>`;
  for (let i = 0; i < 16; i++) { const tp = Q['s' + i], b = Q['s' + i + 'b'], hw = Math.max(7, (Q['s' + i + 'r'][0] - tp[0]) * 0.95) / 10, g = clamp(hw * 9, 8, 18) / 10, x = tp[0] / 10, y = tp[1] / 10, hh = (b[1] - tp[1]) / 10, tw = Math.max(4.4, hw * 2);
    o += `<div class="r-so" id="rst${i}" style="left:${x - hw}rem;top:${y - .2}rem;width:${hw * 2}rem;height:${hh}rem"></div><div class="r-so" id="rgm${i}" style="left:${x - g / 2}rem;top:${y - g * 1.9}rem;width:${g}rem;height:${g}rem;transform:rotate(45deg);display:none"></div><div class="r-so" style="left:${x}rem;top:${y - g * 1.9 - 2.2}rem;width:0;height:0"><div class="r-rune" id="rru${i}"></div></div>`
      + `<button data-act="pad" data-v="${i}" aria-label="stone ${i + 1}" style="position:absolute;left:${x - tw / 2}rem;top:${y - g * 2}rem;width:${tw}rem;height:${hh + g * 2}rem"></button>`; }
  rgEl = h('div', { id: 'rg' }); rgEl.innerHTML = o + '<div id="rghud"></div><div id="rgover" style="display:none"></div>'; app.append(rgEl); rgHud = rgEl.querySelector('#rghud'); rgOver = rgEl.querySelector('#rgover');
  rgEl.addEventListener('pointerdown', (e) => { const b = e.target.closest('[data-act]'); if (!b || !rgEl.contains(b)) return; e.preventDefault(); rDo(b.dataset.act, b.dataset.v); });
  setInterval(() => { if (rOn() && rHand() >= 0 && performance.now() - RG.handT > 7000) setSel('rhand', -1); }, 400);
}
function rgStones() { const t = rT(), row = rSteps(t, rSc()), c = RG.TR[t].c, pos = RG.pos, hand = rHand();
  for (let i = 0; i < 16; i++) { const e = document.getElementById('rst' + i), gm = document.getElementById('rgm' + i), x = row[i], ph = pos === i; if (!e) return;
    e.style.background = x ? `linear-gradient(180deg,${c} 0%,${c} 45%,transparent 100%)` : ph ? 'linear-gradient(180deg,rgba(255,255,255,.5),transparent)' : 'transparent'; e.style.opacity = x ? (ph ? 1 : .8) : 1; e.style.mixBlendMode = x || ph ? 'hard-light' : 'normal'; e.style.boxShadow = hand === i && x ? '0 0 0 .2rem #fff, 0 0 0 .4rem #ff4fa8' : 'none';
    gm.style.display = x || ph ? 'block' : 'none'; gm.style.background = ph ? '#fff' : c; gm.style.boxShadow = ph && x ? `0 0 0 .3rem ${c}, 0 0 0 .5rem #0b0716` : '0 0 0 .2rem #0b0716';
    document.getElementById('rru' + i).textContent = x ? [(x.r > 1 ? '×' + x.r : ''), (x.c < 100 ? x.c + '%' : '')].filter(Boolean).join(' ') : ''; } }
function rgHudDraw() { const st = S.st, t = rT(), sc = rSc(), q = rQ(), tr = RG.TR[t], heard = S.m ? S.m.heard : 0, hand = rHand(), row = rSteps(t, sc), files = sel('view', 0) === 3 || sel('view', 0) === 2; let o = '';
  o += `<div class="r-wood" style="position:absolute;left:1rem;top:1rem;height:4.4rem;padding:0 1.2rem;display:flex;align-items:center;gap:1.2rem"><span class="r-jac r-sh" style="font-size:3.4rem;line-height:1;color:#e8b23c">String-R</span><span class="r-lab r-sh" style="color:#e9d9b0">SCENE ${sc + 1}${q >= 0 ? ' › ' + (q + 1) : ''}</span><button data-act="tempo" class="r-lab r-sh" style="height:4rem">${Math.round(st.bpm)} BPM</button><button data-act="play" class="r-lab r-sh" style="height:4rem;color:${st.playing ? '#b4f07a' : '#a996e6'}">${st.playing ? '▶ PLAYING' : '■ STOPPED'}</button></div>`;
  o += `<div style="position:absolute;right:1rem;top:1rem;display:flex;gap:.8rem"><div class="r-slab" style="height:4.4rem;padding:0 1.2rem;display:flex;align-items:center;gap:.8rem"><span style="width:1.2rem;height:1.2rem;background:${heard ? '#ff4fa8' : '#3a3058'};transform:rotate(45deg)"></span><span class="r-lab r-sh" id="rcap" style="color:${heard ? '#fff' : '#a996e6'}">${heard ? heard + ' NOTE' + (heard > 1 ? 'S' : '') + ' HEARD · X KEEPS THEM' : 'CAPTURE IS LISTENING'}</span></div><button data-act="undo" class="r-slab r-tb" style="height:4.4rem;width:4.8rem" aria-label="undo">↶</button><button data-act="files" class="r-slab r-tb ${files ? 'on' : ''}" style="height:4.4rem;padding:0 1.2rem">${files ? 'BACK TO THE RING' : 'SONG · SAMPLES'}</button></div>`;
  o += '<div style="position:absolute;left:.8rem;top:6.6rem;width:12.8rem;display:flex;flex-direction:column;gap:.4rem">';
  RG.TR.forEach((r, i) => { const s = i === t, rw = rSteps(i, sc), T = st.tracks[i], k = rKind(i); o += `<button data-act="trk" data-v="${i}" class="${s ? 'r-wood' : 'r-slab'}" style="position:relative;height:5rem;padding:.4rem .4rem .4rem ${s ? 3.2 : .8}rem;overflow:hidden;display:flex;flex-direction:column;justify-content:center;gap:.4rem;text-align:left;opacity:${T.mute ? .45 : 1}">${s ? rSword(2, 'position:absolute;left:.3rem;top:1.7rem') : ''}<span style="display:flex;align-items:center;gap:.6rem"><span style="width:.9rem;height:.9rem;background:${r.c};transform:rotate(45deg);flex-shrink:0"></span><span class="r-sh" style="font-size:1.7rem;letter-spacing:.1rem;color:${s ? '#fff' : '#e9d9b0'};white-space:nowrap">${r.n}</span><span class="r-lab" style="font-size:1.2rem;color:${k === 'FM-1' ? '#ff9ad2' : '#a996e6'}">${k}</span></span><span style="display:flex;gap:.2rem">${rw.map((x, j) => `<i style="width:.5rem;height:.6rem;background:${x ? r.c : j % 4 === 0 ? '#4a3f6e' : '#2a2342'}"></i>`).join('')}</span></button>`; });
  o += '</div>';
  const hint = files ? 'B GOES BACK TO THE RING' : rPage() !== 0 ? RG.PAGES[rPage()] + ' IS ON THE SMALL SCREEN · ◀▶ PICKS A DIAL · ▲▼ TURNS IT · SELECT TURNS THE PAGE' : hand >= 0 && row[hand] ? `STEP ${hand + 1} IN HAND · ${t >= 4 ? '▲▼ OCTAVE · ' : ''}▶ REPEATS · ◀ CHANCE · B REMOVES IT${t >= 4 ? ' · AN FM-1 KEY NAMES ITS NOTE' : ''}` : rKeys() ? 'THE PADS ARE KEYS · PLAY OVER THE LOOP · X KEEPS THE LAST BAR' : `${tr.n}: TAP PADS TO LIGHT STONES${t >= 4 ? ' · ◀▶ NOTE ' + noteName(rPitch(t, rNote())) : ''} · Y DICE · A KEYS · L2 FILTER · R2 STUTTER`;
  o += `<div class="r-slab" style="position:absolute;left:14.6rem;right:1rem;bottom:1rem;height:3.4rem;padding:0 1.2rem;display:flex;align-items:center;justify-content:center;overflow:hidden"><span class="r-lab r-sh" style="color:#e9d9b0">${hint}</span></div>`;
  rgHud.innerHTML = o; }
function rgTopRender() { const v = sel('view', 0), over = v === 3 ? 'files' : v === 2 ? 'wave' : ''; const hk = rHand() + ':' + rT() + ':' + rSc(); if (hk !== RG.handK) { RG.handK = hk; RG.handT = performance.now(); }
  rgStones(); rgHudDraw();
  if (over !== rgOverKey) { rgOverKey = over; rgOver.innerHTML = ''; rgOverCur = null; rgOver.style.display = over ? 'block' : 'none'; if (over) { rgOverCur = over === 'files' ? rgFiles() : sampleView(); rgOver.append(h('div', { class: 'abs r-old', style: 'left:1rem;top:.8rem;right:1rem;bottom:.8rem' }, rgOverCur.el)); } }
  if (rgOverCur) rgOverCur.update(); }
function rgTopMeters() { const m = S.m, st = S.st; const pos = m.playing ? Math.floor((((m.tick - st.loopA * BAR) % BAR) + BAR) % BAR / 24) : -1;
  if (pos !== RG.pos) { RG.pos = pos; rgStones(); if (pos >= 0 && pos % 4 === 0) { const e = document.getElementById('rhb'); if (e) { e.classList.remove('r-beat'); void e.offsetWidth; e.classList.add('r-beat'); } } }
  if (m.heard !== RG.heardShown) { RG.heardShown = m.heard; rgHudDraw(); }
  // the chain: once this scene is playing, line up the next one that has anything in it
  if (st.playing && sel('rchain', 0) && st.q < 0 && pos >= 2) { const sc = rSc(); for (let k = 1; k < 8; k++) { const j = (sc + k) % 8; if (rFilled(j)) { C(`qloop ${j} ${j + 1}`); sync(); break; } } } }
// songs and samples, over the ring
function rgFiles() {
  const list = h('div', { class: 'abs list scroll lcd', style: 'left:0;top:3.6rem;width:46rem;height:30rem' }), pathEl = h('div', { class: 'lcd mono grow row', style: 'height:3.2rem;padding:0 .8rem;font-size:.75rem;letter-spacing:.1rem;color:#fff;overflow:hidden;white-space:nowrap' }), acts = h('div', { class: 'abs col gap', style: 'left:0;top:34.2rem;width:46rem' }), proj = h('div', { class: 'abs list scroll lcd', style: 'left:47.4rem;top:7.5rem;width:28rem;height:19rem' }), name = h('span', { class: 'mich chrome', style: 'font-size:1.3rem' });
  const saveAs = () => ask('NAME THIS SONG', S.poll.proj || S.st.title, (v) => { SMB.save(v.toUpperCase()); sync(true); setTimeout(update, 200); });
  const el = h('div', { class: 'abs', style: 'left:1.5rem;top:0;width:75.4rem;height:41rem' }, h('div', { class: 'abs row gap', style: 'left:0;top:.1rem;width:46rem' }, btn('▲ UP', () => go(U.listing ? U.listing.up : '')), pathEl, btn('FIND WITH ANDROID', () => { prep(); SMB.pick(target()); })), list, acts,
    h('div', { class: 'abs col gap', style: 'left:47.4rem;top:.1rem;width:28rem' }, h('div', { class: 'row gap', style: 'align-items:baseline' }, lab('SONG', 'hi'), name), h('div', { class: 'row gap' }, btn('SAVE', () => { const n = S.poll.proj; if (n) SMB.save(n); else saveAs(); setTimeout(update, 200); }, 'on'), btn('SAVE AS', saveAs), btn('NEW', () => confirmPop('START A NEW RING?', () => { SMB.fresh('blank'); C('sel view 0'); sync(true); })), btn('DEMO', () => confirmPop('OPEN THE DEMO RING?', () => { SMB.fresh('demo'); C('sel view 0'); sync(true); })))), proj,
    h('div', { class: 'abs col gap', style: 'left:47.4rem;top:27.4rem;width:28rem' }, lab('EXPORT · 24-BIT WAV TO MUSIC / STRINGERMAX', 'hi'), h('div', { class: 'row gap' }, btn('ALL SCENES', () => SMB.export('song', ''), 'hot'), btn('STEMS', () => SMB.export('stems', S.st.tracks.map(T => T.type === 3 ? '' : T.name).join('|')))), h('div', { class: 'row gap', style: 'margin-top:.6rem' }, btn('START SCREEN', () => { C('sel view 0'); setSel('home', 1); }), btn('BACK TO THE RING', () => setSel('view', 0), 'on'))));
  const target = () => rT() < 4 ? 'pad 0' : 'track';
  // a voice track becomes a sampler before a file lands on it
  function prep() { const t = rT(); if (t >= 4 && S.st.tracks[t].type !== 2) rVoiceType(t, 2); }
  function go(p) { U.path = p; U.pick = ''; try { U.listing = JSON.parse(SMB.browse(p)); } catch (e) { U.listing = { path: p, up: '', dirs: [], files: [] }; } update(); }
  function update() {
    if (!U.listing) return go(U.path); const L = U.listing, t = rT(); pathEl.textContent = (L.path || 'CHOOSE WHERE TO LOOK').toUpperCase(); list.innerHTML = '';
    for (const d of L.dirs) list.append(h('div', { class: 'it', tap: () => go(d.p) }, h('span', { style: 'color:#f2c14e;font-size:1rem' }, '▸'), d.n));
    for (const f of L.files) list.append(h('div', { class: 'it' + (U.pick === f.p ? ' on' : ''), tap: () => { U.pick = f.p; SMB.preview(f.p); update(); } }, h('span', { style: `color:${U.pick === f.p ? '#1a0b33' : '#ff5fb4'};font-size:1rem` }, '♪'), f.n, h('span', { class: 'tag' }, f.k > 1024 ? (f.k / 1024).toFixed(1) + ' MB' : f.k + ' KB')));
    if (L.path && !L.dirs.length && !L.files.length) list.append(h('div', { class: 'it', style: 'white-space:normal;line-height:1.6;padding:1rem', tap: () => SMB.storage() }, L.denied ? 'STRING-R NEEDS PERMISSION TO SEE YOUR MUSIC FILES. TAP HERE TO ALLOW IT.' : 'NO SOUND FILES HERE. COPY SAMPLES INTO THE THOR\'S MUSIC FOLDER, OR USE FIND WITH ANDROID.'));
    acts.innerHTML = ''; const pk = U.pick;
    acts.append(lab(pk ? 'PUT ' + pk.split('/').pop().toUpperCase().slice(0, 30) + ' ON' : 'TAP A FILE TO HEAR IT, THEN CHOOSE THE TRACK IT GOES ON', 'hi'),
      h('div', { class: 'row', style: 'gap:.3rem' }, RG.TR.map((r, i) => btn(r.n, () => rTrack(i), i === t ? 'on' : 'off', 'flex:1;padding:0;height:2.8rem')), h('div', { style: 'width:.4rem' }), btn('LOAD', () => { if (!pk) return toast('TAP A FILE FIRST'); prep(); SMB.load(pk, target()); setTimeout(() => sync(true), 700); setTimeout(() => sync(true), 1800); }, 'hot', 'height:2.8rem'), btn('■', () => C('pre'), 'sq', 'height:2.8rem')));
    name.textContent = S.poll.proj || 'NOT SAVED YET'; proj.innerHTML = ''; let ps = []; try { ps = JSON.parse(SMB.projects()); } catch (e) {}
    for (const p of ps) proj.append(h('div', { class: 'it' + (p.n === S.poll.proj ? ' on' : '') }, h('button', { class: 'grow', style: 'height:2.8rem;text-align:left', tap: () => confirmPop('OPEN ' + p.n + '?', () => { SMB.open(p.n); C('sel view 0'); sync(true); }) }, p.n), h('button', { style: 'width:2.2rem;height:2.2rem;border:.1rem solid currentColor', 'aria-label': 'Delete ' + p.n, tap: () => confirmPop('DELETE ' + p.n + '?', () => { SMB.remove(p.n); setTimeout(update, 100); }) }, '✕')));
    if (!ps.length) proj.append(h('div', { class: 'it' }, 'YOUR SAVED SONGS APPEAR HERE'));
  }
  return { el, update };
}
// what makes the sound of a voice track: 1 the Thor's synth, 2 your own sample, 3 the FM-1 over MIDI
function rVoiceType(t, type) { const T = S.st.tracks[t]; if (T.type === type) return; mark(); C(`trk type ${t} ${type}`);
  if (type === 2) for (const [k, v] of [[16, 0], [19, .1], [20, 0], [21, 1], [22, 0], [23, 0], [24, 0], [25, 60 / 127], [26, 0], [27, .5], [28, .3], [29, .4], [30, .6], [31, .3], [32, .6], [33, 0], [34, 0], [2, 1]]) C(`p ${t} ${k} ${v}`);
  sync(); if (type === 1) applySound(t, D.SOUNDS.find(s => s.name === ['ROLLING BASS', 'ANTHEM PLUCK', 'CHIP LEAD', 'RAVE STAB'][t - 4]) || D.SOUNDS[0]); }

// ---------------------------------------------------------------- the small screen
let rbHead = null, rbTabs = null, rbPads = null, rbBody = null, rbKey = '', rbCur = null;
function rgBotBuild(app) {
  rgEl = h('div', { id: 'rg' }); rbHead = h('div'); rbTabs = h('div'); rbPads = h('div'); rbBody = h('div', { class: 'abs r-old', style: 'left:1.2rem;top:9.6rem;width:59.6rem;height:41rem;display:none' });
  rgEl.append(h('div', { class: 'r-vig', style: 'box-shadow:inset 0 0 9rem 2rem rgba(0,0,0,.8)' }), rbHead, rbTabs, rbPads, rbBody); app.append(rgEl);
  rgEl.addEventListener('pointerdown', (e) => { const b = e.target.closest('[data-act]'); if (!b || !rgEl.contains(b)) return; e.preventDefault();
    if (b.dataset.act === 'pad' && rKeys()) { const k = rKeyDown(+b.dataset.v); RG.held[e.pointerId] = k; b.style.filter = 'brightness(1.8)'; const up = (ev) => { if (ev.pointerId !== e.pointerId) return; removeEventListener('pointerup', up, true); removeEventListener('pointercancel', up, true); delete RG.held[e.pointerId]; C(`noff ${k[0]} ${k[1]}`); if (b.isConnected) b.style.filter = ''; }; addEventListener('pointerup', up, true); addEventListener('pointercancel', up, true); return; }
    rDo(b.dataset.act, b.dataset.v); });
}
function rgBotDraw() { const st = S.st, t = rT(), sc = rSc(), q = rQ(), tr = RG.TR[t], T = st.tracks[t], row = rSteps(t, sc), keys = rKeys(), pg = rPage(), hand = rHand(), fm = T.type === 3;
  rbHead.innerHTML = `<div class="r-wood" style="position:absolute;left:1rem;top:.6rem;width:60rem;height:4.4rem;padding:0 .6rem 0 1.2rem;display:flex;align-items:center;gap:1rem"><button data-act="trk" data-v="${t - 1}" class="r-slab r-tb" style="height:3.4rem;width:3.4rem" aria-label="previous track">▲</button><button data-act="trk" data-v="${t + 1}" class="r-slab r-tb" style="height:3.4rem;width:3.4rem" aria-label="next track">▼</button><span style="width:1.2rem;height:1.2rem;background:${tr.c};transform:rotate(45deg);flex-shrink:0"></span><span class="r-jac r-sh" style="font-size:3.4rem;line-height:1;color:#fff">${tr.n[0] + tr.n.slice(1).toLowerCase()}</span><span class="r-lab r-sh" style="color:${fm ? '#ff9ad2' : '#e9d9b0'};overflow:hidden;text-overflow:ellipsis;min-width:0;flex:1">${esc(((v, n) => v.length > n ? v.slice(0, n - 1) + '…' : v)(rVoice(t).toUpperCase(), T.mute ? 6 : pg !== 0 ? 22 : t < 4 ? 14 : 8))}${T.mute ? ' · MUTED' : ''}</span>${t >= 4 && pg === 0 ? `<span class="r-lab r-sh" style="color:#fff">NOTE ${noteName(rPitch(t, rNote()))}</span>` : ''}${pg === 0 ? `<button data-act="mode" class="r-slab r-tb ${keys ? 'on' : ''}" style="height:3.4rem;width:13.6rem">${keys ? 'PADS: KEYS' : 'PADS: STEPS'}</button>` : ''}<button data-act="play" class="r-slab r-tb ${st.playing ? 'hot' : ''}" style="height:3.4rem;width:4.6rem" aria-label="${st.playing ? 'stop' : 'play'}">${st.playing ? '■' : '▶'}</button></div>`;
  rbTabs.innerHTML = `<div style="position:absolute;left:1rem;top:5.6rem;width:60rem;height:3.4rem;display:grid;grid-template-columns:repeat(${RG.PAGES.length},1fr);gap:.6rem">` + RG.PAGES.map((p, i) => `<button data-act="page" data-v="${i}" class="r-slab r-tb ${i === pg ? 'on' : ''}" style="height:3.4rem">${p}</button>`).join('') + '</div>';
  rbPads.style.display = pg === 0 ? 'block' : 'none'; rbBody.style.display = pg === 0 ? 'none' : 'block';
  if (pg === 0) { let o = '<div style="position:absolute;left:1rem;top:9.6rem;width:37rem;height:37rem;display:grid;grid-template-columns:repeat(4,1fr);grid-template-rows:repeat(4,1fr);gap:.8rem">';
    for (let i = 0; i < 16; i++) { let lit = false, lb = '', sub = '', col = tr.c; if (keys) { if (t < 4) { lb = RG.TR[i % 4].n; col = RG.TR[i % 4].c; } else { lb = noteName(rPitch(t, i)); lit = i === rNote(); } } else { const x = row[i]; lit = !!x; lb = String(i + 1); if (x) sub = rStepText(t, x); }
      const hd = !keys && hand === i && row[i]; o += `<button data-act="pad" data-v="${i}" id="rpd${i}" aria-label="${keys ? 'key ' + lb : 'step ' + (i + 1)}" class="r-stone" style="position:relative;min-width:0;min-height:0;display:flex;flex-direction:column;align-items:flex-start;justify-content:space-between;padding:.7rem .9rem;overflow:hidden;${lit ? `background-image:none;background:${col};color:#0b0716;` : ''}${hd ? 'outline:.3rem solid #fff;outline-offset:-.1rem;' : ''}${!keys && i % 4 === 0 && !lit ? 'border-color:#6a5a2a;' : ''}"><span style="font-size:${keys ? 2.2 : 2}rem;line-height:1;${lit ? '' : 'text-shadow:.2rem .2rem 0 #000;'}">${lb}</span><span style="font-size:1.5rem;line-height:1;white-space:nowrap">${sub}</span></button>`; }
    o += '</div>'; const b = (tx, a, v = '', cls = '') => `<button data-act="${a}" data-v="${v}" class="r-slab r-tb ${cls}" style="height:4.2rem;width:100%;flex-shrink:0">${tx}</button>`;
    o += `<div style="position:absolute;left:39rem;top:9.6rem;width:22rem;height:37rem;display:flex;flex-direction:column;gap:.7rem">${b('Y · DICE', 'dice')}${b('♥ DRUMS', 'heart', '', 'hot')}${b('X · CAPTURE', 'capture')}${b(T.mute ? 'B · UNMUTE' : 'B · MUTE', 'mute')}${b('CLEAR TRACK', 'clear')}<span style="flex-grow:1"></span>${b('COPY SCENE ▸', 'copy', '', 'on')}${b(sel('rchain', 0) ? 'CHAIN: ON' : 'CHAIN: OFF', 'chain', '', sel('rchain', 0) ? 'on' : '')}</div>`;
    o += '<div style="position:absolute;left:1rem;top:47.6rem;width:60rem;height:4.2rem;display:grid;grid-template-columns:repeat(8,1fr);gap:.6rem">' + [0, 1, 2, 3, 4, 5, 6, 7].map(i => `<button data-act="scene" data-v="${i}" aria-label="scene ${i + 1}" class="r-slab r-tb ${i === sc ? 'on' : i === q ? 'hot' : ''}" style="height:4.2rem;${rFilled(i) || i === sc ? '' : 'opacity:.45'}">${i + 1}</button>`).join('') + '</div>';
    rbPads.innerHTML = o; rbKey = ''; return; }
  const key = [pg, t, T.type, T.eng, V.page, pg === 1 && T.type === 2 ? Math.round(T.P[P.S_MODE] * 4) : 0, pg === 1 && t < 4 ? T.pads[0].type : 0].join(':');
  if (key !== rbKey) { rbKey = key; rbBody.innerHTML = ''; rbCur = pg === 1 ? rgSound(t) : pg === 2 ? rgGroove() : pg === 3 ? fxTab() : masterTab(); rbBody.append(rbCur.el); for (const e of rbBody.querySelectorAll('.lab')) if (/AUTOMATION IN THE NOTES VIEW/.test(e.textContent)) e.remove(); }
  rbCur.update(); }
function rgBotMeters() { const m = S.m, st = S.st, pos = m.playing ? Math.floor((((m.tick - st.loopA * BAR) % BAR) + BAR) % BAR / 24) : -1;
  if (pos !== RG.pos) { if (rPage() === 0 && !rKeys()) for (const i of [RG.pos, pos]) { const e = document.getElementById('rpd' + i); if (e) e.style.filter = i === pos ? 'brightness(1.9)' : ''; } RG.pos = pos; }
  if (rbCur && rbCur.fast && rPage() !== 0) rbCur.fast(m); }
// the buttons on the small screen: SELECT turns the page; away from the pads the d-pad works the dials
function rgBotAct(name) { if (name === 'VIEW') return setSel('rpage', (rPage() + 1) % RG.PAGES.length); if (rPage() === 0 || document.querySelector('.pop')) return;
  const ks = [...rbBody.querySelectorAll('.knob')]; if (!ks.length) return; let i = ks.findIndex(k => k.classList.contains('focus')); const pk = (j) => { ks.forEach(k => k.classList.remove('focus')); ks[j].classList.add('focus'); if (ks[j].focusMe) ks[j].focusMe(); };
  if (name === 'LEFT' || name === 'RIGHT') return pk(i < 0 ? 0 : (i + (name === 'RIGHT' ? 1 : ks.length - 1)) % ks.length); if (!['UP', 'DOWN', 'B'].includes(name)) return; if (i < 0) { i = 0; pk(0); }
  if (name === 'UP') ks[i].nudge(1); else if (name === 'DOWN') ks[i].nudge(-1); else if (!ks[i].resetV()) toast('THIS DIAL HAS NO RESET'); }
// SOUND: what this track is made of. A drum is one synth drum or one sample of yours; a voice is the Thor's synth, a sample of yours, or the FM-1.
function rgSound(t) {
  const loadBtn = (label) => btn(label, () => { C('sel pad 0'); C('sel view 3'); sync(); toast('PICK A FILE ON THE TOP SCREEN'); }, 'on');
  if (t < 4) { const pd = () => S.st.tracks[t].pads[0], nameB = h('b', { style: 'display:block;width:17.6rem;text-align:left' }, ''), hint = lab('', 'hi');
    const pk = (f, label) => knob({ label, get: () => pd()[f], set: (v) => { pd()[f] = v; C(`pad ${t} 0 ${f} ${v.toFixed(4)}`); } });
    const el = h('div', { class: 'abs col', style: 'inset:0;gap:.8rem' },
      h('div', { class: 'row gap' }, h('button', { class: 'btn two', style: 'width:20rem', tap: () => choose('WHAT THIS DRUM IS', D.DRUMS.slice(0, 9).map((d, i) => ({ label: d, on: i === pd().type })), (i) => { edit(`pad ${t} 0 type ${i}`); rHit(t, 0); }, 3, 50) }, lab('THE DRUM · TAP TO CHANGE'), nameB), loadBtn('LOAD MY SAMPLE'), h('div', { class: 'grow' }), hold(h('button', { class: 'btn hot', style: 'width:9rem' }, 'HIT IT'), () => C(`non ${t} 0 0.9 1`), () => {})),
      hint, kgrid(5, [pk('tune', 'TUNE'), pk('decay', 'LENGTH'), pk('level', 'LEVEL'), pk('tone', 'TONE'), pk('pan', 'PAN')], 'align-content:space-evenly'),
      lab('THE WHOLE TRACK', 'hi'), kgrid(5, [[P.DRIVE, 'DRIVE'], [P.CUT, 'HIGH CUT'], [P.SENDA, 'DELAY'], [P.SENDB, 'REVERB'], t === 0 ? [P.RUMBLE, 'RUMBLE'] : [P.CRUSH, 'CRUSH']].map(k => pknob(t, k)), 'align-content:space-evenly'));
    return { el, update() { const p = pd(), sm = p.type === 9 ? S.st.smp.find(s => s.id === p.smp) : null; fitTxt(nameB, sm ? sm.name : D.DRUMS[p.type]); hint.textContent = sm ? 'YOUR SAMPLE · TUNE IS ITS PITCH, LENGTH CUTS IT SHORT' : 'A SYNTH DRUM · LOAD MY SAMPLE PUTS YOUR OWN SOUND HERE'; upd(el); } }; }
  const T = S.st.tracks[t], inner = [null, synthSound, samplerSound, rgMidi][T.type](t); if (T.type === 2) for (const e of [...inner.el.children]) if (e.classList.contains('lab')) e.remove();
  const box = h('div', { style: 'position:relative;flex:1;min-height:0' }, inner.el);
  const el = h('div', { class: 'abs col', style: 'inset:0;gap:.6rem' }, h('div', { class: 'row gap' }, lab('THIS VOICE IS', 'hi'), btn('THE THOR\'S SYNTH', () => rVoiceType(t, 1), T.type === 1 ? 'on' : '', 'flex:1'), btn('MY SAMPLE', () => { rVoiceType(t, 2); if (S.st.tracks[t].smp < 0) { C('sel view 3'); sync(); toast('PICK A FILE ON THE TOP SCREEN'); } }, T.type === 2 ? 'on' : '', 'flex:1'), btn('THE FM-1', () => rVoiceType(t, 3), T.type === 3 ? 'hot' : '', 'flex:1')), box);
  return { el, update() { inner.update(); }, fast: inner.fast }; }
function rgMidi(t) { const chL = h('div', { class: 'mich', style: 'font-size:2.6rem;color:#fff;width:8rem;text-align:center' }), dev = lab('', 'hi');
  const el = h('div', { class: 'abs col', style: 'inset:0;gap:1.2rem;align-items:center;justify-content:center' }, h('div', { class: 'mich chrome', style: 'font-size:1.6rem;line-height:2.2rem' }, 'This voice plays the FM-1'), lab('ITS STONES GO OUT OVER USB. THE FM-1 MAKES THE SOUND.', 'hi'), lab('PLAY THE FM-1\'S OWN KEYS OVER THE LOOP AND PRESS X TO KEEP THEM.', 'hi'), dev,
    h('div', { class: 'row gap' }, lab('MIDI CHANNEL', 'hi'), btn('−', () => edit(`trk ch ${t} ${(S.st.tracks[t].ch + 15) % 16}`), 'sq'), chL, btn('+', () => edit(`trk ch ${t} ${(S.st.tracks[t].ch + 1) % 16}`), 'sq')));
  return { el, update() { chL.textContent = S.st.tracks[t].ch + 1; }, fast() { dev.textContent = S.poll.midi ? 'CONNECTED: ' + S.poll.midi.toUpperCase() : 'NO FM-1 FOUND — PLUG IT INTO THE USB-C PORT'; } }; }
// GROOVE: swing, tempo, key, and who ducks to the kick
function rgGroove() {
  const st0 = S.st, cols = h('div', { style: 'display:grid;grid-template-columns:repeat(8,minmax(0,1fr));gap:.4rem' }), keyB = h('b', null, ''), srcB = h('b', null, ''), allB = btn('', () => { const src = S.st.duckT < 0 ? 0 : S.st.duckT, any = S.st.tracks.slice(0, 8).some((T, i) => i !== src && T.P[P.DUCK] > .01), d = any ? 0 : (RG.depth || .6); edit([0, 1, 2, 3, 4, 5, 6, 7].map(i => `p ${i} ${P.DUCK} ${i === src ? 0 : d}`), 'bump'); }, '', 'flex:1;min-width:0;padding:0;height:4.2rem'), clickB = btn('', () => { C('metro ' + (S.st.metro ? 0 : 1)); sync(); }, '', 'width:9rem;height:4.2rem');
  const swing = knob({ label: 'SWING', def: 0, get: () => S.st.swing, set: (v) => { S.st.swing = v; C(`swing ${v.toFixed(3)}`); }, fmt: (v) => Math.round(50 + v * 25) + '%' });
  const tempo = knob({ label: 'TEMPO', def: (138 - 60) / 140, get: () => (S.st.bpm - 60) / 140, set: (v) => { S.st.bpm = Math.round(60 + v * 140); C(`bpm ${S.st.bpm}`); }, fmt: (v) => String(Math.round(60 + v * 140)) });
  const depth = knob({ label: 'DUCK DEPTH', def: .6, get: () => { const a = S.st.tracks.slice(0, 8).map(T => T.P[P.DUCK]).filter(v => v > .01); return a.length ? Math.max(...a) : (RG.depth || .6); }, set: (v) => { v = Math.max(.05, v); RG.depth = v; S.st.tracks.slice(0, 8).forEach((T, i) => { if (T.P[P.DUCK] > .01) { T.P[P.DUCK] = v; C(`p ${i} ${P.DUCK} ${v.toFixed(3)}`); } }); } });
  const lv = RG.TR.map((r, i) => pknob(i, [P.VOL, r.n], true)), dk = RG.TR.map((r, i) => btn('', () => { const T = S.st.tracks[i]; edit(`p ${i} ${P.DUCK} ${T.P[P.DUCK] > .01 ? 0 : (RG.depth || .6)}`, 'bump'); }, '', 'height:3rem;padding:0;width:100%;font-size:.7rem')), mu = RG.TR.map((r, i) => btn('', () => { C(`trk mute ${i} ${S.st.tracks[i].mute ? 0 : 1}`); sync(); }, '', 'height:3rem;padding:0;width:100%;font-size:.7rem'));
  RG.TR.forEach((r, i) => cols.append(h('div', { class: 'col', style: 'gap:.4rem;align-items:center;min-width:0' }, lv[i], dk[i], mu[i])));
  const el = h('div', { class: 'abs col', style: 'inset:0;gap:.7rem' },
    h('div', { class: 'row', style: 'gap:1rem;align-items:flex-start' }, swing, tempo, depth, h('div', { class: 'col grow', style: 'gap:.6rem' },
      h('div', { class: 'row gap' }, h('button', { class: 'btn two grow', style: 'height:4.2rem', tap: () => choose('THE KEY OF THE SONG', D.NOTES.map((n, i) => ({ label: n, on: i === S.st.key })), (i) => choose('AND ITS SCALE', D.SCALES.map((s, k) => ({ label: s[0], on: k === S.st.scale })), (k) => edit(`key ${i} ${k}`), 2, 46), 4, 46) }, lab('KEY · THE PADS FOLLOW IT'), keyB), clickB),
      h('div', { class: 'row gap' }, allB, h('button', { class: 'btn two', style: 'width:10rem;height:4.2rem', tap: () => choose('WHICH TRACK PUSHES THE OTHERS DOWN', RG.TR.map((r, i) => ({ label: r.n, on: i === S.st.duckT })), (i) => edit(`ducksrc ${i}`, `p ${i} ${P.DUCK} 0`), 4, 50) }, lab('DUCK TO'), srcB)))),
    lab('SWING PUSHES EVERY SECOND SIXTEENTH LATE. DUCK DIPS A TRACK EACH TIME THE KICK HITS: THE PUMPING SOUND.', 'hi'),
    h('div', { class: 'lcd', style: 'padding:.6rem;flex:1;min-height:0;display:flex;flex-direction:column;gap:.5rem' }, lab('EACH TRACK: LEVEL · DUCK · MUTE', 'hi'), cols));
  function update() { const st = S.st, src = st.duckT < 0 ? 0 : st.duckT, any = st.tracks.slice(0, 8).some((T, i) => i !== src && T.P[P.DUCK] > .01);
    keyB.textContent = D.NOTES[st.key] + ' ' + D.SCALES[st.scale][0]; srcB.textContent = 'THE ' + RG.TR[src].n; allB.textContent = any ? 'DUCKING: ON' : 'DUCK ALL TO ' + RG.TR[src].n; allB.classList.toggle('on', any); clickB.textContent = st.metro ? 'CLICK: ON' : 'CLICK: OFF'; clickB.classList.toggle('on', !!st.metro);
    RG.TR.forEach((r, i) => { const T = st.tracks[i], d = T.P[P.DUCK] > .01; dk[i].textContent = i === src ? 'SOURCE' : d ? 'DUCKS' : 'NO DUCK'; dk[i].classList.toggle('on', d && i !== src); dk[i].classList.toggle('dim', i === src); mu[i].textContent = T.mute ? 'MUTED' : 'MUTE'; mu[i].classList.toggle('hot', !!T.mute); });
    upd(el); }
  void st0; return { el, update };
}
