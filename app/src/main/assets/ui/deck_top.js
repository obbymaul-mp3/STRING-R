// STRING-R, the riff deck: the top screen. The riffs down the left, the song as channels of bars, bar numbers underneath.
// Nothing here needs a finger: the d-pad moves, A pastes the chosen riff, B deletes, X picks up, Y opens the menu.
'use strict';
document.documentElement.className = 'top deck';
window.NOCUR = true;
const CW = 2.2, RH = 2.5, NCOL = 32, GX = 23.6, GY = 6.2;
const TU = { row: 0, bar: 0, bar0: 0, focus: 0, clip: null, moved: 0, free: false, pops: [], copyLen: 4, trig: '', trigT: 0 };
let E = {};

function build() {
  const app = document.getElementById('app'), A = (cls, style, ...k) => h('div', { class: 'abs ' + cls, style }, k);
  const cell = (k, w) => { const v = h('div', { class: 'v' }); return [h('div', { class: 'dk-cell', style: `width:${w}rem;flex-shrink:0` }, h('div', { class: 'k' }, k), v), v]; };
  const c1 = cell('SONG', 22), c2 = cell('TEMPO', 9), c3 = cell('KEY', 12), c4 = cell('POSITION', 11), c5 = cell('LOOP', 11);
  E.title = c1[1]; E.bpm = c2[1]; E.key = c3[1]; E.pos = c4[1]; E.loop = c5[1]; E.mL = leds('', 'width:100%'); E.mR = leds('', 'width:100%');
  E.riffs = h('div'); E.chs = h('div'); E.blocks = h('div', { class: 'abs', style: 'inset:0' }); E.ruler = A('', `left:${GX}rem;top:${GY + DK.ROWS * RH}rem;width:${NCOL * CW}rem;height:1.8rem;overflow:hidden`);
  E.cur = h('div', { class: 'dk-cur' }); E.ghost = h('div', { class: 'dk-ghost' }); E.head = h('div', { class: 'dk-head2', style: `top:0;height:${DK.ROWS * RH}rem` }); E.info = h('div', { style: 'margin-left:auto;font-size:1.35rem;color:var(--acc);white-space:nowrap;overflow:hidden;min-width:0' });
  E.hint = h('div', { class: 'abs col', style: 'inset:0;align-items:center;justify-content:center;gap:.8rem;pointer-events:none;z-index:5' });
  E.grid = h('div', { class: 'dk-grid', style: `left:${GX}rem;top:${GY}rem;width:${NCOL * CW}rem;height:${DK.ROWS * RH}rem;background-image:linear-gradient(90deg,#3a4a6c 0 .1rem,transparent .1rem),linear-gradient(90deg,#1b2436 0 .06rem,transparent .06rem),linear-gradient(0deg,#1b2436 0 .06rem,transparent .06rem);background-size:${4 * CW}rem 100%,${CW}rem 100%,100% ${RH}rem` }, E.blocks, E.ghost, E.cur, E.head, E.hint);
  const key = (t, c) => h('span', { class: 'dk-key', style: `background:${c}` }, t), leg = (k, c, t) => { const s = h('span', null, t); return [h('div', { class: 'dk-legend' }, key(k, c), s), s]; };
  const l1 = leg('A', '#9be04e', 'PASTE'), l2 = leg('B', '#ff6b6b', 'DELETE'), l3 = leg('X', '#6f95ff', 'PICK UP'), l4 = leg('Y', '#ffd23c', 'MENU'), l5 = leg('L1 R1', '#d5dbe8', 'RIFF'), l8 = leg('L2 R2', '#d5dbe8', '4 BARS'), l6 = leg('START', '#d5dbe8', 'PLAY'), l7 = leg('SELECT', '#d5dbe8', 'RIFFS'); E.leg = [l1[1], l2[1], l3[1], l4[1], l5[1], l6[1], l7[1], l8[1]];
  E.stage = h('div', { class: 'abs', style: 'inset:0' },
    A('lcd', 'left:.8rem;top:.8rem;width:94.4rem;height:4.4rem;display:flex;align-items:stretch;overflow:hidden',
      h('div', { style: 'width:13rem;flex-shrink:0;font-size:2.7rem;letter-spacing:.12rem;color:var(--acc);display:flex;align-items:center;justify-content:center' }, 'STRING-R'), c1[0], c2[0], c3[0], c4[0], c5[0],
      h('div', { class: 'dk-cell grow', style: 'gap:.5rem' }, E.mL, E.mR)),
    A('lcd', `left:.8rem;top:${GY}rem;width:20.2rem;height:41.8rem;overflow:hidden`, h('div', { class: 'row', style: 'height:1.5rem;padding:0 .5rem;justify-content:space-between;background:var(--panel2)' }, h('span', { class: 'dk-h' }, 'RIFFS'), h('span', { class: 'dk-h' }, '16 SLOTS')), E.riffs),
    A('', `left:21.2rem;top:${GY}rem;width:2.4rem`, E.chs), E.grid, E.ruler,
    A('lcd', 'left:.8rem;top:48.8rem;width:94.4rem;height:4.2rem;display:flex;align-items:center;padding:0 1rem;overflow:hidden', l1[0], l2[0], l3[0], l4[0], l5[0], l8[0], l6[0], l7[0], E.info));
  app.append(E.stage);
}
const under = (row, bar) => { for (let t = 0; t < DK.SLOTS; t++) for (const [b0, bi, r] of dkT(t).pl) if (r === row && bar >= b0 && bar < b0 + dkBars(t, bi)) return { t, bar: b0, b: bi, len: dkBars(t, bi) }; return null; };
const songEnd = () => { let e = 0; for (let t = 0; t < DK.SLOTS; t++) for (const [b0, bi] of dkT(t).pl) e = Math.max(e, b0 + dkBars(t, bi)); return e; };

function render() {
  if (!S.st) return; if (!dkEnsure()) return; if (dkWatch()) return; fitAskOnce();
  const st = S.st, k = dkSlot(), kd = dkKind(k);
  fitTxt(E.title, S.poll.proj || st.title || 'NEW SONG', 1.2); E.bpm.textContent = st.bpm; E.key.textContent = dkSongKey(); E.loop.textContent = st.loopOn ? (st.loopA + 1) + ' – ' + st.loopB : 'OFF';
  // the riffs
  E.riffs.innerHTML = '';
  for (let i = 0; i < DK.SLOTS; i++) { const T = dkT(i), m = T.meta, on = i === k, nm = h('span', { class: 'nm' }, dkName(i));
    E.riffs.append(h('div', { class: 'dk-riff' + (m[0] ? '' : ' empty') + (on ? (TU.focus === 1 ? ' cur' : ' sel') : '') }, h('span', { class: 'no' }, pad2(i + 1)), h('span', { class: 'chip', style: m[0] ? `background:${dkCol(i)}` : 'border:.08rem solid #2b3852' }), nm,
      m[0] ? h('span', { class: 'tag' }, (T.mute ? 'MUTE ' : T.solo ? 'SOLO ' : '') + dkTag(i) + (m[1] > 0 ? ' ' + dkKeyName(dkKeyOf(i), true) : '')) : null)); }
  // the song
  if (!TU.free) { if (TU.bar < TU.bar0) TU.bar0 = Math.floor(TU.bar / 16) * 16; if (TU.bar >= TU.bar0 + NCOL) TU.bar0 = Math.max(0, Math.floor(TU.bar / 16) * 16 - 16); }
  E.chs.innerHTML = ''; for (let r = 0; r < DK.ROWS; r++) E.chs.append(h('div', { class: 'dk-ch' + (r === TU.row && TU.focus === 0 ? ' on' : '') }, pad2(r + 1)));
  E.blocks.innerHTML = ''; const anySolo = st.tracks.some(T => T.solo);
  for (let t = 0; t < DK.SLOTS; t++) { const T = dkT(t), col = dkCol(t), quiet = T.mute || (anySolo && !T.solo);
    for (const [b0, bi, r] of T.pl) { const len = dkBars(t, bi); if (b0 + len <= TU.bar0 || b0 >= TU.bar0 + NCOL || r >= DK.ROWS) continue;
      E.blocks.append(h('div', { class: 'dk-blk' + (quiet ? ' mute' : ''), style: `left:${(b0 - TU.bar0) * CW + .05}rem;top:${r * RH + .15}rem;width:${len * CW - .1}rem;height:${RH - .3}rem;background:${col}` }, T.name + (T.meta[0] === 2 ? ' ' + DK.VN[bi] : ''))); } }
  E.ruler.innerHTML = ''; for (let c = 0; c < NCOL; c++) { const b = TU.bar0 + c, lp = st.loopOn && b >= st.loopA && b < st.loopB; E.ruler.append(h('div', { class: 'dk-num' + (b % 4 === 0 ? ' b4' : '') + (lp ? ' lp' : ''), style: `left:${c * CW}rem;width:${CW}rem` }, b + 1)); }
  const glen = kd ? dkBars(k, dkVar(k)) : 1, cx = (TU.bar - TU.bar0) * CW;
  E.cur.style.cssText = `left:${cx}rem;top:${TU.row * RH}rem;width:${CW}rem;height:${RH}rem`; E.cur.classList.toggle('idle', TU.focus !== 0);
  E.ghost.style.cssText = kd && TU.focus === 0 ? `left:${cx}rem;top:${TU.row * RH + .15}rem;width:${glen * CW}rem;height:${RH - .3}rem;background:${dkCol(k)}` : 'display:none';
  const none = !st.tracks.some(T => T.meta[0]); E.hint.innerHTML = ''; if (none && !TU.pops.length) E.hint.append(h('div', { style: 'font-size:2.6rem;letter-spacing:.1rem;color:var(--text)' }, 'NO SAMPLES YET'), h('div', { style: 'font-size:1.7rem;color:var(--dim)' }, 'PRESS  Y  AND CHOOSE  LOAD A SAMPLE'), h('div', { style: 'font-size:1.4rem;color:var(--dim)' }, 'LOOPS ARE MEASURED IN BARS AND MATCHED TO THE SONG\'S TEMPO AND KEY FOR YOU'));
  // what the buttons do right now
  const u = under(TU.row, TU.bar), L = TU.focus === 0 ? ['PASTE', 'DELETE', u ? 'PICK UP' : 'HEAR RIFF', 'MENU', 'RIFF', st.playing ? 'STOP' : 'PLAY', 'RIFFS', '4 BARS'] : [kd ? 'RIFF MENU' : 'LOAD', 'BACK', 'HEAR IT', kd ? 'RIFF MENU' : 'LOAD', 'RIFF', st.playing ? 'STOP' : 'PLAY', 'SONG', '4 RIFFS'];
  E.leg.forEach((e, i) => { e.textContent = L[i]; });
  E.info.textContent = TU.focus === 0 ? `CH ${pad2(TU.row + 1)} · BAR ${TU.bar + 1}` + (u ? ' · ' + dkT(u.t).name : kd ? ' · ' + pad2(k + 1) + ' ' + dkT(k).name : '') : pad2(k + 1) + ' · ' + (kd ? dkT(k).name + ' · ' + (kd === 1 ? 'LOOP' : 'ONE-SHOT') : 'EMPTY SLOT');
  const p = TU.pops[TU.pops.length - 1]; if (p) p.draw(); head();
}
function head() { const m = S.m; if (!m) return; const x = (m.tick / BAR - TU.bar0) * CW, vis = x >= 0 && x <= NCOL * CW && (m.playing || m.tick > 0); E.head.style.display = vis ? 'block' : 'none'; if (vis) E.head.style.left = x.toFixed(2) + 'rem'; }
function onMeters() {
  const m = S.m; if (!dkOn()) return; const bar = Math.floor(m.tick / BAR), beat = Math.floor((m.tick % BAR) / 96) + 1; E.pos.textContent = (bar + 1) + ' . ' + beat; E.mL.set(meterFrac(m.pkL)); E.mR.set(meterFrac(m.pkR));
  if (m.playing && Date.now() - TU.moved > 3000 && (bar < TU.bar0 || bar >= TU.bar0 + NCOL)) { TU.bar0 = Math.floor(bar / 16) * 16; TU.free = true; render(); }
  head();
}

// ---------------------------------------------------------------- pop-ups worked with the d-pad
const popTop = () => TU.pops[TU.pops.length - 1];
function popBack() { const p = TU.pops.pop(); if (p) p.el.remove(); const q = popTop(); if (q) q.draw(); else render(); }
function popAll() { while (TU.pops.length) TU.pops.pop().el.remove(); }
// items: a list, or a function that makes the list afresh each time. An item: { label, r (text on the right), fn (A), adj (left/right), x (X), dim, stay }
function menu(title, items, opt = {}) {
  const box = h('div', { class: 'dk-menu', style: `min-width:${opt.w || 34}rem;max-width:80rem` }), el = h('div', { class: 'dk-pop' }, box), N = opt.n || 13;
  const p = { el, i: opt.i || 0, top: 0, its: [],
    draw() { const its = p.its = typeof items === 'function' ? items() : items; p.i = clamp(p.i, 0, Math.max(0, its.length - 1)); if (p.i < p.top) p.top = p.i; if (p.i >= p.top + N) p.top = p.i - N + 1; p.top = clamp(p.top, 0, Math.max(0, its.length - N));
      box.innerHTML = ''; box.append(h('div', { class: 't' }, typeof title === 'function' ? title() : title));
      its.slice(p.top, p.top + N).forEach((it, j) => { const on = p.top + j === p.i, r = typeof it.r === 'function' ? it.r() : it.r; box.append(h('div', { class: 'dk-mi' + (on ? ' on' : '') + (it.dim ? ' dim' : '') }, h('span', { class: 'nm' }, it.label), r != null ? h('span', { class: 'r' }, it.adj ? '◀  ' + r + '  ▶' : r) : null)); });
      const it = its[p.i] || {}; box.append(h('div', { class: 'dk-hint' }, (its.length > N ? `${p.i + 1} OF ${its.length}   ·   ` : '') + (it.adj ? '◀ ▶ CHANGE   ·   ' + (it.big ? 'L1 R1 BIG STEPS   ·   ' : '') : '') + (it.fn ? 'A ' + (it.a || 'CHOOSE') + '   ·   ' : '') + (it.x ? 'X ' + (it.xa || 'HEAR') + '   ·   ' : '') + 'B BACK')); },
    act(name) { const its = p.its, n = its.length, it = its[p.i]; if (!n) { if (name === 'B' || name === 'Y') popBack(); return; }
      if (name === 'UP') p.i = (p.i - 1 + n) % n; else if (name === 'DOWN') p.i = (p.i + 1) % n;
      else if (name === 'LEFT' || name === 'RIGHT') { if (it.adj) it.adj(name === 'RIGHT' ? 1 : -1); else p.i = clamp(p.i + (name === 'RIGHT' ? 8 : -8), 0, n - 1); }
      else if (['L1', 'R1', 'L2', 'R2'].includes(name)) { const d = name[0] === 'R' ? 1 : -1; if (it.adj && it.big) it.adj(d, true); else if (!it.adj) p.i = clamp(p.i + d * 8, 0, n - 1); else return; }
      else if (name === 'A1') { if (it.dim) return; if (it.fn) { if (!it.stay) popAll(); it.fn(); const q = popTop(); if (q) q.draw(); else render(); return; } if (it.adj) it.adj(1); }
      else if (name === 'X') { if (it.x) it.x(); return; }
      else if (name === 'B' || name === 'Y') { const r = opt.back && name === 'B' ? opt.back() : false; if (r === false) return popBack(); p.i = r; p.top = 0; }
      else return;
      if (popTop() === p) p.draw(); } };
  TU.pops.push(p); E.stage.append(el); p.draw(); return p;
}
const yesNo = (title, yes, fn) => menu(title, [{ label: 'NO, GO BACK', fn: () => {}, stay: false }, { label: yes, fn }], { w: 30 });

// ---------------------------------------------------------------- loading a sample: the folders and files, by d-pad
function files(k) {
  let path = ''; try { path = localStorage.getItem('dkpath') || ''; } catch (e) {} let L = null;
  const go = (p) => { path = p; try { L = JSON.parse(SMB.browse(p)); } catch (e) { L = null; } if (!L) L = { path: p, up: '', dirs: [], files: [] }; try { localStorage.setItem('dkpath', p); } catch (e) {} };
  go(path); if (path && !L.dirs.length && !L.files.length) go('');
  const first = () => (L.path && L.dirs.length + L.files.length ? 1 : 0);   // inside a folder the bar starts on the first thing in it, not on the way back
  const load = (f) => { C('pre'); C('sel track ' + k); SMB.load(f.p, 'track'); TU.focus = 0; sync(); setTimeout(() => sync(true), 800); setTimeout(() => sync(true), 2500); };
  menu(() => 'LOAD INTO SLOT ' + pad2(k + 1) + '  ·  ' + (L.path ? L.path.split('/').slice(-2).join(' / ').toUpperCase() : 'THIS DEVICE'), () => {
    const its = []; if (L.path) its.push({ label: '◂  BACK UP A FOLDER', fn: () => { go(L.up || ''); const p = popTop(); p.i = first(); p.top = 0; }, stay: true, a: 'OPEN' });
    for (const d of L.dirs) its.push({ label: '▸  ' + d.n, fn: () => { go(d.p); const p = popTop(); p.i = first(); p.top = 0; }, stay: true, a: 'OPEN' });
    for (const f of L.files) its.push({ label: '♪  ' + f.n, r: f.k > 1024 ? (f.k / 1024).toFixed(1) + ' MB' : f.k + ' KB', fn: () => load(f), a: 'LOAD', x: () => SMB.preview(f.p) });
    if (L.path && L.denied) its.push({ label: 'ALLOW STRING-R TO SEE YOUR FILES', fn: () => SMB.storage(), stay: true });
    else if (L.path && !L.dirs.length && !L.files.length) its.push({ label: 'NO SOUND FILES IN THIS FOLDER', dim: true });
    if (!L.path) its.push({ label: 'USE THE ANDROID FILE PICKER (NEEDS A FINGER)', fn: () => { C('sel track ' + k); SMB.pick('track'); } });
    return its; }, { w: 62, n: 13, i: first(), back: () => { C('pre'); if (!L.path) return false; go(L.up || ''); return first(); } });
}
function loadNew() { let k = dkSlot(); if (dkKind(k)) { k = S.st.tracks.findIndex((T, i) => i < DK.SLOTS && !T.meta[0]); if (k < 0) return toast('ALL 16 SLOTS ARE FULL · EMPTY ONE FIRST'); } C('sel track ' + k); sync(); files(k); }

// ---------------------------------------------------------------- the menus
function setKind(k, kind) { const sm = dkSmp(k), bars = kind === 1 ? dkPow2((sm ? sm.sec : 2) * S.st.bpm / 240) : 1; mark(); for (const c of dkShape(k, kind, bars)) C(c); sync(); for (const c of dkTune(k)) C(c); C('bump'); sync(); }
function setBars(k, bars) { mark(); for (const c of dkShape(k, 1, bars)) C(c); sync(); for (const c of dkTune(k)) C(c); C('bump'); sync(); }
function riffMenu(k) {
  if (!dkKind(k)) return files(k);
  menu(() => pad2(k + 1) + '  ·  ' + dkT(k).name, () => { const T = dkT(k), m = T.meta, kd = m[0], sh = dkShift(k), its = [];
    its.push({ label: 'PASTE WITH THIS RIFF', fn: () => { TU.focus = 0; } }, { label: 'HEAR IT', fn: () => dkHear(k), stay: true, a: 'PLAY' },
      { label: 'TYPE', r: kd === 1 ? 'LOOP' : 'ONE-SHOT', adj: () => setKind(k, kd === 1 ? 2 : 1) });
    if (kd === 1) its.push({ label: 'LENGTH', r: dkBars(k) + (dkBars(k) > 1 ? ' BARS' : ' BAR'), adj: (d) => setBars(k, clamp(d > 0 ? dkBars(k) * 2 : dkBars(k) / 2, 1, 16)) });
    else its.push({ label: 'PATTERN', r: DK.VN[dkVar(k)] + '  (STEPS ARE ON THE LOWER SCREEN)', adj: (d) => setSel('dv' + k, dkCycle(dkVar(k), d, DK.VARS)) });
    its.push({ label: 'KEY OF THE SAMPLE', r: dkKeyText(k), adj: (d) => dkKeyCycle(k, d) },
      { label: 'PLAY IT IN', r: m[1] > 0 ? ((m[2] & 1) ? 'ITS OWN KEY' : 'THE SONG KEY, ' + dkSongKey()) : '—', dim: !(m[1] > 0), adj: () => { if (m[1] > 0) dkMeta(k, 2, m[2] ^ 1); } },
      { label: 'TRANSPOSE', r: (m[3] > 0 ? '+' : '') + m[3] + '   (NOW ' + (sh > 0 ? '+' : '') + sh + ')', big: true, adj: (d, big) => dkMeta(k, 3, clamp(m[3] + d * (big ? 12 : 1), -24, 24)) });
    if (kd === 1) its.push({ label: 'SPEED', r: (m[2] & 2) ? 'TAPE: PITCH MOVES WITH TEMPO' : 'STRETCH: PITCH STAYS', adj: () => dkMeta(k, 2, m[2] ^ 2) });
    its.push({ label: 'REVERSE', r: T.P[P.S_REV] > .5 ? 'ON' : 'OFF', adj: () => edit(`p ${k} ${P.S_REV} ${T.P[P.S_REV] > .5 ? 0 : 1}`, 'bump') },
      { label: 'LEVEL', r: Math.round(T.P[P.VOL] * 100), big: true, adj: (d, big) => edit(`p ${k} ${P.VOL} ${clamp(T.P[P.VOL] + d * (big ? 0.2 : 0.05)).toFixed(2)}`, 'bump') },
      { label: 'MUTE', r: T.mute ? 'ON' : 'OFF', adj: () => { C(`trk mute ${k} ${T.mute ? 0 : 1}`); sync(); } }, { label: 'SOLO', r: T.solo ? 'ON' : 'OFF', adj: () => { C(`trk solo ${k} ${T.solo ? 0 : 1}`); sync(); } },
      { label: 'COLOUR', r: '■ ' + (((m[5] > 0 ? m[5] - 1 : k) % DK.COL.length) + 1), adj: (d) => dkMeta(k, 5, dkCycle((m[5] > 0 ? m[5] - 1 : k) % DK.COL.length, d, DK.COL.length) + 1) },
      { label: 'REPLACE THE SAMPLE', fn: () => files(k) }, { label: 'EMPTY THIS SLOT', fn: () => yesNo('EMPTY SLOT ' + pad2(k + 1) + '? ITS BLOCKS LEAVE THE SONG TOO', 'YES, EMPTY IT', () => { dkHush(); dkClear(k); }), stay: true });
    return its; }, { w: 50, n: 14 });
}
const allPl = () => { const o = []; for (let t = 0; t < DK.SLOTS; t++) for (const [bar, b, row] of dkT(t).pl) o.push({ t, bar, b, row, len: dkBars(t, b) }); return o; };
function relay(fn) { const o = []; for (let t = 0; t < DK.SLOTS; t++) if (dkT(t).pl.length) o.push(`pl clear ${t}`); for (const p of allPl()) { const nb = fn(p); if (nb != null && nb >= 0 && nb < 999) o.push(`pl add ${p.t} ${nb} ${p.b} ${p.row}`); } edit(o); }
function barsMenu() {
  menu('BARS', () => [
    { label: 'COPY BARS FROM HERE', r: TU.copyLen + (TU.copyLen > 1 ? ' BARS' : ' BAR'), adj: (d) => { TU.copyLen = clamp(d > 0 ? TU.copyLen * 2 : TU.copyLen / 2, 1, 32); }, fn: () => { TU.clip = { len: TU.copyLen, items: allPl().filter(p => p.bar >= TU.bar && p.bar < TU.bar + TU.copyLen).map(p => ({ ...p, bar: p.bar - TU.bar })) }; toast(`COPIED ${TU.copyLen} BAR${TU.copyLen > 1 ? 'S' : ''} · ${TU.clip.items.length} BLOCK${TU.clip.items.length === 1 ? '' : 'S'}`); } },
    { label: 'PASTE THEM HERE', dim: !TU.clip, r: TU.clip ? TU.clip.len + ' BARS' : 'NOTHING COPIED', fn: () => { const c = TU.clip, o = []; for (const p of allPl()) if (p.bar < TU.bar + c.len && p.bar + p.len > TU.bar) o.push(`pl del ${p.t} ${p.bar}`); for (const p of c.items) o.push(`pl add ${p.t} ${TU.bar + p.bar} ${p.b} ${p.row}`); edit(o); TU.bar = Math.min(998, TU.bar + c.len); } },
    { label: 'INSERT AN EMPTY BAR HERE', fn: () => relay(p => p.bar >= TU.bar ? p.bar + 1 : p.bar) },
    { label: 'REMOVE THIS BAR', fn: () => relay(p => p.bar > TU.bar ? p.bar - 1 : (p.bar + p.len > TU.bar && p.bar <= TU.bar ? null : p.bar)) },
    { label: 'CLEAR CHANNEL ' + pad2(TU.row + 1), fn: () => edit(allPl().filter(p => p.row === TU.row).map(p => `pl del ${p.t} ${p.bar}`)) },
    { label: 'CLEAR THE WHOLE SONG', fn: () => yesNo('TAKE EVERY BLOCK OUT OF THE SONG?', 'YES, CLEAR IT', () => relay(() => null)), stay: true }], { w: 44 });
}
function songMenu() {
  menu('SONG', () => { let ps = []; try { ps = JSON.parse(SMB.projects()); } catch (e) {} const nm = S.poll.proj; return [
    { label: 'SAVE', r: nm || 'AS ' + dkSaveName(), fn: () => dkSave() },
    { label: 'SAVE AS A NEW SONG', r: dkSaveName(), fn: () => { SMB.save(dkSaveName()); sync(true); } },
    { label: 'OPEN A SONG', r: ps.length + ' SAVED  ▸', dim: !ps.length, stay: true, fn: () => menu('OPEN A SONG', ps.map(p => ({ label: p.n, fn: () => { C('stop'); SMB.open(p.n); TU.bar = 0; TU.row = 0; sync(true); setTimeout(() => sync(true), 1200); } })), { w: 40 }) },
    { label: 'NEW SONG', stay: true, fn: () => yesNo('START A NEW, EMPTY SONG?', 'YES, NEW SONG', () => { C('stop'); SMB.fresh('blank'); TU.bar = 0; TU.row = 0; sync(true); }) },
    { label: 'EXPORT THE SONG AS A WAV', fn: () => { if (!songEnd()) return toast('THE SONG IS EMPTY'); SMB.export('song', ''); } },
    { label: 'EXPORT EACH RIFF AS ITS OWN WAV', fn: () => { if (!songEnd()) return toast('THE SONG IS EMPTY'); SMB.export('stems', S.st.tracks.map((T, i) => T.meta[0] && T.pl.length ? T.name : '').join('|')); } },
    { label: 'TO NAME THE SONG, USE THE SONG PAGE ON THE LOWER SCREEN', dim: true }]; }, { w: 52 });
}
function mainMenu() {
  const LP = [0, 1, 2, 4, 8, 16];
  menu('MENU', () => { const st = S.st, k = dkSlot(), ll = st.loopOn ? st.loopB - st.loopA : 0; return [
    { label: 'LOAD A SAMPLE', fn: loadNew }, { label: 'THIS RIFF', r: (dkKind(k) ? dkT(k).name : 'EMPTY') + '  ▸', stay: true, fn: () => riffMenu(k) },
    { label: 'PLAY FROM BAR 1', fn: () => dkPlayFrom(0) },
    { label: 'TEMPO', r: st.bpm, big: true, adj: (d, big) => dkSong('bpm ' + clamp(Math.round(st.bpm) + d * (big ? 10 : 1), 40, 240)) },
    { label: 'KEY', r: D.NOTES[st.key], adj: (d) => dkSong(`key ${dkCycle(st.key, d, 12)} ${st.scale === 0 ? 0 : 1}`) },
    { label: 'MAJOR OR MINOR', r: st.scale === 0 ? 'MAJOR' : 'MINOR', adj: () => dkSong(`key ${st.key} ${st.scale === 0 ? 1 : 0}`) },
    { label: 'SWING', r: Math.round(st.swing * 100) + '%', adj: (d) => edit('swing ' + clamp(st.swing + d * 0.05).toFixed(2)) },
    { label: 'LOOP FROM BAR ' + (TU.bar + 1), r: ll ? ll + (ll > 1 ? ' BARS' : ' BAR') : 'OFF', adj: (d) => { const n = LP[dkCycle(Math.max(0, LP.indexOf(ll)), d, LP.length)]; C(n ? `loop 1 ${TU.bar} ${TU.bar + n}` : 'loop 0'); sync(); } },
    { label: 'METRONOME', r: st.metro ? 'ON' : 'OFF', adj: () => { C('metro ' + (st.metro ? 0 : 1)); sync(); } },
    { label: 'BARS: COPY, PASTE, INSERT, REMOVE', r: '▸', stay: true, fn: barsMenu },
    { label: 'UNDO', dim: !st.undo, stay: true, fn: () => { C('undo'); sync(); } }, { label: 'REDO', dim: !st.redo, stay: true, fn: () => { C('redo'); sync(); } },
    { label: 'SONG: SAVE, OPEN, NEW, EXPORT', r: '▸', stay: true, fn: songMenu },
    { label: 'FIT THE PICTURE TO THIS SCREEN', fn: fitPop }]; }, { w: 46, n: 14 });
}

// ---------------------------------------------------------------- the buttons
function pickSlot(k) { dkHush(); C('sel track ' + k); sync(); }
function stepRiff(d) { const have = []; for (let i = 0; i < DK.SLOTS; i++) if (dkKind(i)) have.push(i); if (!have.length) return toast('NO RIFFS YET · PRESS Y TO LOAD A SAMPLE'); const k = dkSlot(); let j = have.indexOf(k); if (j < 0) j = d > 0 ? -1 : 0; pickSlot(have[dkCycle(j, d, have.length)]); }
function paste() {
  const k = dkSlot(), kd = dkKind(k); if (!kd) return toast(S.st.tracks.some(T => T.meta[0]) ? 'THIS SLOT IS EMPTY · L1 R1 CHOOSE A RIFF' : 'NO RIFFS YET · PRESS Y TO LOAD A SAMPLE');
  const b = dkVar(k), len = dkBars(k, b), o = []; if (TU.bar + len > 999) return;
  for (const p of allPl()) if (p.row === TU.row && p.bar < TU.bar + len && p.bar + p.len > TU.bar) o.push(`pl del ${p.t} ${p.bar}`);
  o.push(`pl add ${k} ${TU.bar} ${b} ${TU.row}`); TU.bar = Math.min(998, TU.bar + len); edit(o);
}
function onAct(name) {
  if (!S.st || !dkOn()) return; TU.moved = Date.now(); TU.free = false;
  if (FIT.pop) { if (name === 'DOWN') FIT.pop.nudge(1); else if (name === 'UP') FIT.pop.nudge(-1); else if (name === 'A1' || name === 'B') FIT.pop.done(); return; }
  if (name === 'A0') return;
  if (name === 'L2' || name === 'R2') { const now = Date.now(); if (TU.trig === name && now - TU.trigT < 60) return; TU.trig = name; TU.trigT = now; }   // a trigger can arrive as a button and as an axis
  const st = S.st, k = dkSlot();
  if (name === 'PLAY') { if (st.playing) { C('stop'); if (st.mode) C('mode 0'); } else { dkHush(); if (st.mode) C('mode 0'); C('seek ' + (TU.pops.length ? Math.floor((S.m ? S.m.tick : 0) / BAR) : TU.bar)); C('play'); } return sync(); }
  const p = popTop(); if (p) return p.act(name);
  if (name === 'L1') return stepRiff(-1); if (name === 'R1') return stepRiff(1);
  if (name === 'VIEW') { TU.focus ^= 1; return render(); }
  if (name === 'REC') { const e = songEnd(); TU.bar = TU.bar === 0 ? Math.min(998, e) : 0; return render(); }
  if (TU.focus === 1) {
    if (name === 'UP' || name === 'DOWN') return pickSlot(dkCycle(k, name === 'DOWN' ? 1 : -1, DK.SLOTS));
    if (name === 'L2' || name === 'R2') return pickSlot(clamp(k + (name === 'R2' ? 4 : -4), 0, DK.SLOTS - 1));
    if (name === 'RIGHT' || name === 'B') { TU.focus = 0; return render(); }
    if (name === 'A1' || name === 'Y') return riffMenu(k);
    if (name === 'X') return dkHear(k);
    return;
  }
  if (name === 'UP') TU.row = Math.max(0, TU.row - 1); else if (name === 'DOWN') TU.row = Math.min(DK.ROWS - 1, TU.row + 1);
  else if (name === 'LEFT') { if (TU.bar === 0) TU.focus = 1; else TU.bar--; } else if (name === 'RIGHT') TU.bar = Math.min(998, TU.bar + 1);
  else if (name === 'L2') TU.bar = Math.max(0, (Math.ceil(TU.bar / 4) - 1) * 4); else if (name === 'R2') TU.bar = Math.min(996, (Math.floor(TU.bar / 4) + 1) * 4);
  else if (name === 'A1') return paste();
  else if (name === 'B') { const u = under(TU.row, TU.bar); if (u) { TU.bar = u.bar; return edit(`pl del ${u.t} ${u.bar}`); } if (TU.bar > 0) TU.bar--; }
  else if (name === 'X') { const u = under(TU.row, TU.bar); if (u) { C('sel track ' + u.t); if (dkKind(u.t) === 2) C(`sel dv${u.t} ${u.b}`); TU.bar = u.bar; return sync(); } return dkHear(k); }
  else if (name === 'Y') return mainMenu();
  else return;
  render();
}
window.addEventListener('load', () => { build(); start(); });
