// STRING-R, the riff deck: the bottom screen, worked by touch. Everything about the riff that is selected on the top screen:
// its sample, its steps if it is a one-shot, its effects. Then the mixer, the master and the song.
'use strict';
document.documentElement.className = 'bottom deck';
const TABS = ['RIFF', 'STEPS', 'EFFECTS', 'MIXER', 'MASTER', 'SONG'];
const BV = { tab: 0, step: -1, mp: '', target: -10, path: null, pick: '', taps: [] };
let B = {}, cur = null, curKey = '';
const upd = (el) => el.querySelectorAll('.dk-sl').forEach(s => s.upd && s.upd());
const pct = (v) => Math.round(v * 100) + '';

// a wide bar you drag sideways. o = { label, get, set, fmt, def, mid, steps, end }
function slider(o) {
  const fill = h('i'), val = h('span', { class: 'v' }), el = h('div', { class: 'dk-sl' + (o.mid ? ' mid' : '') }, fill, h('span', { class: 'l' }, o.label), val);
  const q = (v) => { v = clamp(v); if (o.steps) { const n = o.steps.length - 1; v = Math.round(v * n) / n; } return v; };
  el.upd = () => { const v = clamp(o.get() || 0); if (o.mid) { fill.style.left = (Math.min(v, .5) * 100) + '%'; fill.style.width = (Math.abs(v - .5) * 100) + '%'; } else fill.style.width = (v * 100) + '%'; val.textContent = o.steps ? o.steps[Math.round(v * (o.steps.length - 1))] : o.fmt ? o.fmt(v) : pct(v); };
  let on = false, x0 = 0, v0 = 0, last = 0;
  el.addEventListener('pointerdown', (e) => { try { el.setPointerCapture(e.pointerId); } catch (x) {} on = true; x0 = e.clientX; v0 = clamp(o.get() || 0); mark(); el.classList.add('down'); const now = Date.now(); if (now - last < 320 && o.def != null) { o.set(o.def); el.upd(); on = false; } last = now; });
  el.addEventListener('pointermove', (e) => { if (!on) return; const v = q(v0 + (e.clientX - x0) / el.clientWidth); if (v !== o.get()) { o.set(v); el.upd(); } });
  const end = () => { el.classList.remove('down'); if (on) { on = false; if (o.end) o.end(); C('bump'); } else if (o.end) { o.end(); C('bump'); } }; el.addEventListener('pointerup', end); el.addEventListener('pointercancel', end);
  el.upd(); return el;
}
const FM = { [P.PAN]: (v) => Math.abs(v - .5) < .02 ? 'CENTRE' : (v < .5 ? 'LEFT ' : 'RIGHT ') + Math.round(Math.abs(v - .5) * 200), [P.SHIFT]: (v) => { const s = Math.round((v - .5) * 24); return (s > 0 ? '+' : '') + s + ' ST'; }, eq: (v) => { const d = Math.round((v - .5) * 24); return (d > 0 ? '+' : '') + d + ' DB'; } };
function ps(k, idx, label, o = {}) { return slider({ label, get: () => dkT(k).P[idx], set: (v) => { dkT(k).P[idx] = v; C(`p ${k} ${idx} ${v.toFixed(4)}`); }, fmt: FM[idx], ...o }); }
const grid2 = (kids, cols = 2) => h('div', { style: `display:grid;grid-template-columns:repeat(${cols},minmax(0,1fr));gap:.5rem` }, kids);
const head = (t) => h('div', { class: 'dk-h', style: 'margin-top:.3rem' }, t);
const tog = (label, on, fn, style = 'flex:1') => btn(label, fn, on ? 'on' : '', style + ';min-width:0;padding:0 .4rem');

function build() {
  const app = document.getElementById('app'), A = (cls, style, ...k) => h('div', { class: 'abs ' + cls, style }, k);
  B.chip = h('div', { style: 'width:1.2rem;height:3rem;flex-shrink:0' }); B.name = h('div', { style: 'line-height:2rem;white-space:nowrap;overflow:hidden' }); B.sub = h('div', { style: 'font-size:1.15rem;line-height:1.3rem;color:var(--dim);white-space:nowrap;overflow:hidden' });
  B.play = btn('▶ PLAY', () => { const st = S.st; if (st.playing) { C('stop'); if (st.mode) C('mode 0'); } else { dkHush(); if (st.mode) C('mode 0'); C('play'); } sync(); }, '', 'width:9rem;height:4.4rem;font-size:1.5rem');
  B.body = A('', 'left:1rem;top:6.2rem;width:60rem;height:41.4rem');
  B.tabs = TABS.map((t, i) => h('button', { class: 'dk-tab', tap: () => { BV.tab = i; render(); } }, t));
  app.append(A('', 'left:1rem;top:.8rem;width:60rem;height:4.4rem;display:flex;gap:.5rem;align-items:stretch',
      btn('◀', () => step(-1), 'sq', 'height:4.4rem;width:4rem;font-size:1.6rem'),
      h('div', { class: 'lcd row grow', style: 'gap:.8rem;padding:0 .8rem;overflow:hidden' }, B.chip, h('div', { class: 'col grow', style: 'gap:.1rem;font-size:1.9rem' }, B.name, B.sub)),
      btn('▶', () => step(1), 'sq', 'height:4.4rem;width:4rem;font-size:1.6rem'), btn('HEAR', () => dkHear(dkSlot()), '', 'width:7rem;height:4.4rem;font-size:1.5rem'), B.play),
    B.body, A('', 'left:1rem;top:48.6rem;width:60rem;height:4.2rem;display:flex;gap:.4rem', B.tabs));
}
function step(d) { dkHush(); C('sel track ' + dkCycle(dkSlot(), d, DK.SLOTS)); sync(); }
function render() {
  if (!S.st || !dkOn()) return; fitAskOnce();
  const st = S.st, k = dkSlot(), T = dkT(k), m = T.meta, kd = m[0], sh = dkShift(k);
  if (st.mode === 1 && (BV.tab !== 1 || st.edT !== k || st.edB !== dkVar(k))) { C('stop'); C('mode 0'); return sync(); }   // a pattern left looping stops when you look away from it
  B.chip.style.background = kd ? dkCol(k) : '#2b3852'; fitTxt(B.name, pad2(k + 1) + '  ' + dkName(k), 1.2);
  B.sub.textContent = !kd ? 'EMPTY SLOT · LOAD A SAMPLE INTO IT' : (kd === 1 ? 'LOOP · ' + dkBars(k) + (dkBars(k) > 1 ? ' BARS' : ' BAR') : 'ONE-SHOT · PATTERN ' + DK.VN[dkVar(k)]) + ' · ' + dkKeyText(k) + (sh ? ' · MOVED ' + (sh > 0 ? '+' : '') + sh : '');
  B.play.textContent = st.playing ? '■ STOP' : '▶ PLAY'; B.play.classList.toggle('on', !!st.playing); B.tabs.forEach((t, i) => t.classList.toggle('on', i === BV.tab));
  const key = [BV.tab, k, kd, T.smp, dkVar(k), BV.tab === 3 ? st.tracks.map(X => X.meta[0] + '.' + X.meta[5]).join() : '', BV.tab === 0 ? dkBars(k) + '.' + m.join('.') : ''].join(':');
  if (key !== curKey) { curKey = key; B.body.innerHTML = ''; cur = [riffPage, stepsPage, fxPage, mixPage, masterPage, songPage][BV.tab](k); B.body.append(cur.el); }
  cur.update();
}
function onMeters() { if (dkOn() && cur && cur.fast) cur.fast(S.m); }
function onAct(name) { if (FIT.pop && (name === 'A1' || name === 'B')) return; }

// ---------------------------------------------------------------- loading by touch
function filesPop(k) {
  if (BV.path == null) { try { BV.path = localStorage.getItem('dkpath') || ''; } catch (e) { BV.path = ''; } }
  let L = null; const list = h('div', { class: 'scroll', style: 'height:30rem;border:.12rem solid var(--line);background:#0b0f18' }), pathEl = h('div', { class: 'lab hi grow', style: 'overflow:hidden' });
  const go = (p) => { BV.path = p; BV.pick = ''; try { L = JSON.parse(SMB.browse(p)); } catch (e) { L = null; } if (!L) L = { path: p, up: '', dirs: [], files: [] }; try { localStorage.setItem('dkpath', p); } catch (e) {} draw(); };
  const load = () => { if (!BV.pick) return toast('TAP A FILE FIRST'); C('pre'); C('sel track ' + k); SMB.load(BV.pick, 'track'); closePop(); sync(); setTimeout(() => sync(true), 800); setTimeout(() => sync(true), 2500); };
  function draw() { pathEl.textContent = L.path ? L.path.toUpperCase() : 'THIS DEVICE'; list.innerHTML = '';
    for (const d of L.dirs) list.append(h('div', { class: 'dk-it', tap: () => go(d.p) }, '▸  ' + d.n));
    for (const f of L.files) list.append(h('div', { class: 'dk-it' + (BV.pick === f.p ? ' on' : ''), tap: () => { BV.pick = f.p; SMB.preview(f.p); draw(); } }, '♪  ' + f.n, h('span', { class: 'tag' }, f.k > 1024 ? (f.k / 1024).toFixed(1) + ' MB' : f.k + ' KB')));
    if (L.path && !L.dirs.length && !L.files.length) list.append(h('div', { class: 'dk-it', style: 'white-space:normal;line-height:1.6;padding:1rem', tap: () => SMB.storage() }, L.denied ? 'STRING-R NEEDS PERMISSION TO SEE YOUR FILES. TAP HERE TO ALLOW IT.' : 'NO SOUND FILES IN THIS FOLDER.')); }
  popup('LOAD INTO SLOT ' + pad2(k + 1), h('div', { class: 'col gap' }, h('div', { class: 'row gap' }, btn('▲ UP', () => go(L.up || '')), pathEl, btn('ANDROID PICKER', () => { C('sel track ' + k); SMB.pick('track'); closePop(); })), list,
    h('div', { class: 'row gap' }, lab('TAP A FILE TO HEAR IT', 'hi'), h('div', { class: 'grow' }), btn('LOAD IT', load, 'on', 'width:14rem'))), 58);
  go(BV.path); if (BV.path && !L.dirs.length && !L.files.length && !L.denied) go('');
}

// ---------------------------------------------------------------- RIFF: the sample, how long it is, what key it plays in
function setKind(k, kind) { const sm = dkSmp(k), bars = kind === 1 ? dkPow2((sm ? sm.sec : 2) * S.st.bpm / 240) : 1; mark(); for (const c of dkShape(k, kind, bars)) C(c); sync(); for (const c of dkTune(k)) C(c); C('bump'); sync(); }
function setBars(k, bars) { mark(); for (const c of dkShape(k, 1, bars)) C(c); sync(); for (const c of dkTune(k)) C(c); C('bump'); sync(); }
function riffPage(k) {
  const T = dkT(k), m = T.meta, kd = m[0];
  if (!kd) return { el: h('div', { class: 'abs col', style: 'inset:0;align-items:center;justify-content:center;gap:1.4rem' }, h('div', { style: 'font-size:2.4rem' }, 'SLOT ' + pad2(k + 1) + ' IS EMPTY'), btn('LOAD A SAMPLE', () => filesPop(k), 'on', 'width:24rem;height:6rem;font-size:2rem'),
    h('div', { class: 'lab', style: 'white-space:normal;text-align:center;line-height:1.6;max-width:46rem' }, 'A LOOP IS MEASURED IN BARS AND STRETCHED TO THE SONG\'S TEMPO. A SHORT SOUND BECOMES A ONE-SHOT YOU PLAY IN STEPS. IF THE SAMPLE HAS A KEY, IT IS MOVED TO THE SONG\'S KEY.')), update() {} };
  const cv = h('canvas', { style: 'width:100%;height:8rem;display:block;background:#0b0f18;border:.12rem solid var(--line)' }), rows = h('div', { class: 'col', style: 'gap:.5rem' }), sl = [];
  const retune = () => { for (const c of dkTune(k)) C(c); drawWave(); };
  sl.push(ps(k, P.VOL, 'LEVEL', { def: .7 }), ps(k, P.PAN, 'PAN', { mid: true, def: .5 }), ps(k, P.S_GAIN, 'GAIN', { def: .5, fmt: (v) => { const g = (v * 2) ** 2; return (g > 0.001 ? (20 * Math.log10(g)).toFixed(0) : '-60') + ' DB'; } }), ps(k, P.S_START, 'START', { def: 0, end: retune }), ps(k, P.S_END, 'END', { def: 1, end: retune }), ps(k, P.S_ATK, 'FADE IN', { def: 0 }), ps(k, P.S_REL, 'FADE OUT', { def: .1 }));
  const el = h('div', { class: 'abs col', style: 'inset:0;gap:.5rem' }, cv, rows, grid2(sl, 3));
  let peaks = null, pid = -2;
  function drawWave() { const d = Math.min(2, devicePixelRatio || 1), w = cv.clientWidth, hh = cv.clientHeight; if (!w) return; cv.width = Math.round(w * d); cv.height = Math.round(hh * d); const g = cv.getContext('2d'); g.setTransform(d, 0, 0, d, 0, 0); g.clearRect(0, 0, w, hh);
    const X = dkT(k); if (pid !== X.smp) { pid = X.smp; try { peaks = SMB.peaks(X.smp, 240).split(',').map(Number); } catch (e) { peaks = null; } } if (!peaks || peaks.length < 4) return;
    const a = X.P[P.S_START], b = X.P[P.S_END], n = peaks.length, bw = w / n, col = dkCol(k); for (let i = 0; i < n; i++) { const f = i / n, inside = f >= a && f < b, ph = Math.max(1, peaks[i] * hh * 0.92); g.fillStyle = inside ? col : '#34425f'; g.fillRect(i * bw, (hh - ph) / 2, Math.max(1, bw - 0.5), ph); }
    if (X.meta[0] === 1) { const bars = dkBars(k); g.fillStyle = 'rgba(255,255,255,.55)'; for (let i = 1; i < bars; i++) g.fillRect((a + (b - a) * i / bars) * w, 0, 1, hh); } }
  function update() { const X = dkT(k), mm = X.meta, kind = mm[0], sh = dkShift(k), bars = dkBars(k); rows.innerHTML = '';
    rows.append(h('div', { class: 'row gap' }, btn('REPLACE SAMPLE', () => filesPop(k), '', 'flex:1.4;min-width:0;padding:0'), tog('REVERSE', X.P[P.S_REV] > .5, () => edit(`p ${k} ${P.S_REV} ${X.P[P.S_REV] > .5 ? 0 : 1}`, 'bump')), tog('MUTE', X.mute, () => { C(`trk mute ${k} ${X.mute ? 0 : 1}`); sync(); }), tog('SOLO', X.solo, () => { C(`trk solo ${k} ${X.solo ? 0 : 1}`); sync(); }), btn('EMPTY SLOT', () => confirmPop('EMPTY SLOT ' + pad2(k + 1) + '? ITS BLOCKS LEAVE THE SONG TOO', () => { dkHush(); dkClear(k); }), '', 'flex:1.1;min-width:0;padding:0')),
      h('div', { class: 'row gap' }, h('span', { class: 'dk-h', style: 'width:5.5rem' }, 'TYPE'), tog('LOOP', kind === 1, () => kind !== 1 && setKind(k, 1)), tog('ONE-SHOT', kind === 2, () => kind !== 2 && setKind(k, 2)),
        ...(kind === 1 ? [h('span', { class: 'dk-h', style: 'width:5.5rem;text-align:right' }, 'LENGTH'), btn('÷2', () => setBars(k, clamp(bars / 2, 1, 16)), bars <= 1 ? 'dim' : '', 'width:4rem;padding:0'), h('div', { class: 'lcd row', style: 'height:3.6rem;width:8rem;justify-content:center;font-size:1.5rem' }, bars + (bars > 1 ? ' BARS' : ' BAR')), btn('×2', () => setBars(k, clamp(bars * 2, 1, 16)), bars >= 16 ? 'dim' : '', 'width:4rem;padding:0')] : [h('div', { style: 'flex:2.2' })])),
      h('div', { class: 'row gap' }, h('span', { class: 'dk-h', style: 'width:5.5rem' }, 'ITS KEY'), btn(dkKeyText(k) + '  ▾', () => keyPop(k), '', 'width:15rem;padding:0'), h('span', { class: 'dk-h', style: 'width:5.5rem;text-align:right' }, 'PLAY IN'), tog('SONG KEY', mm[1] > 0 && !(mm[2] & 1), () => mm[1] > 0 ? dkMeta(k, 2, mm[2] & ~1) : toast('THIS SAMPLE HAS NO KEY · SET ONE FIRST')), tog('OWN KEY', !(mm[1] > 0) || !!(mm[2] & 1), () => dkMeta(k, 2, mm[2] | 1))),
      h('div', { class: 'row gap' }, h('span', { class: 'dk-h', style: 'width:5.5rem' }, 'TRANSPOSE'), btn('−', () => dkMeta(k, 3, clamp(mm[3] - 1, -24, 24)), '', 'width:4rem;padding:0;font-size:1.8rem'), h('div', { class: 'lcd row', style: 'height:3.6rem;width:8rem;justify-content:center;font-size:1.5rem' }, (mm[3] > 0 ? '+' : '') + mm[3]), btn('+', () => dkMeta(k, 3, clamp(mm[3] + 1, -24, 24)), '', 'width:4rem;padding:0;font-size:1.8rem'),
        h('span', { class: 'dk-h grow', style: 'text-align:center;color:var(--acc)' }, sh ? 'PLAYS ' + (sh > 0 ? '+' : '') + sh + ' SEMITONES' : 'PLAYS AT ITS OWN PITCH'),
        ...(kind === 1 ? [tog('STRETCH', !(mm[2] & 2), () => dkMeta(k, 2, mm[2] & ~2), 'width:8.5rem'), tog('TAPE', !!(mm[2] & 2), () => dkMeta(k, 2, mm[2] | 2), 'width:6.5rem')] : [])),
      h('div', { class: 'row', style: 'gap:.4rem' }, h('span', { class: 'dk-h', style: 'width:5.5rem' }, 'COLOUR'), DK.COL.map((c, i) => h('button', { style: `flex:1;height:2.4rem;background:${c};${dkCol(k) === c ? 'outline:.2rem solid #fff;outline-offset:-.2rem' : ''}`, 'aria-label': 'Colour ' + (i + 1), tap: () => dkMeta(k, 5, i + 1) }))));
    upd(el); drawWave(); }
  return { el, update };
}
function keyPop(k) {
  const cur = dkKeyPick(k), pick = (v) => { closePop(); dkSetKey(k, v); }, row = (off) => h('div', { style: 'display:grid;grid-template-columns:repeat(12,1fr);gap:.3rem' }, D.NOTES.map((n, i) => btn(n + (off ? 'm' : ''), () => pick(i + off + 2), cur === i + off + 2 ? 'on' : '', 'padding:0')));
  popup('WHAT KEY IS THIS SAMPLE IN?', h('div', { class: 'col gap' }, btn('LET THE APP LISTEN · IT FITS THE NOTES IT HEARS TO THE SONG', () => pick(0), cur === 0 ? 'on' : ''), lab('OR TELL IT · MAJOR', 'hi'), row(0), lab('MINOR', 'hi'), row(12), btn('NO KEY · DRUMS, NOISE, SPEECH · NEVER MOVED', () => pick(1), cur === 1 ? 'on' : '')), 58);
}

// ---------------------------------------------------------------- STEPS: where a one-shot hits in its bar
function stepsPage(k) {
  const kd = dkKind(k);
  if (kd !== 2) return { el: h('div', { class: 'abs col', style: 'inset:0;align-items:center;justify-content:center;gap:1.2rem' }, h('div', { style: 'font-size:2rem' }, kd ? 'THIS RIFF IS A LOOP' : 'THIS SLOT IS EMPTY'), h('div', { class: 'lab', style: 'white-space:normal;text-align:center;line-height:1.6;max-width:44rem' }, kd ? 'A LOOP PLAYS AS ONE PIECE, SO IT HAS NO STEPS. TO PLAY THIS SAMPLE IN STEPS, SWITCH IT TO ONE-SHOT ON THE RIFF PAGE.' : 'LOAD A SHORT SOUND, A KICK OR A STAB, AND ITS STEPS APPEAR HERE.')), update() {} };
  const vars = h('div', { class: 'row gap' }), steps = h('div', { style: 'display:grid;grid-template-columns:repeat(8,minmax(0,1fr));gap:.5rem' }), tools = h('div', { class: 'col', style: 'gap:.5rem' }), cells = [];
  const el = h('div', { class: 'abs col', style: 'inset:0;gap:.6rem' }, vars, steps, tools, h('div', { class: 'lab', style: 'white-space:normal;line-height:1.5' }, 'TAP A STEP TO PUT A HIT THERE. TAP A HIT TO SELECT IT, TAP IT AGAIN TO TAKE IT OUT. ON THE TOP SCREEN, A PASTES THIS PATTERN INTO THE SONG, ONE BAR AT A TIME.'));
  const notes = () => { const b = dkVar(k), Bk = dkT(k).blocks[b]; return Bk ? Bk.n : []; }, at = (s) => notes().find(n => Math.floor(n[0] / STEP) === s);
  const put = (s, pitch, vel) => [`nstep ${k} ${dkVar(k)} ${s}`, `n ${k} ${dkVar(k)} ${s * STEP} ${STEP} ${pitch} ${vel.toFixed(2)}`];
  function update() { const b = dkVar(k), X = dkT(k), col = dkCol(k), looping = S.st.playing && S.st.mode === 1 && S.st.edT === k && S.st.edB === b;
    vars.innerHTML = ''; vars.append(h('span', { class: 'dk-h', style: 'width:6rem;flex-shrink:0' }, 'PATTERN'), ...DK.VN.map((v, i) => { const n = X.blocks[i] ? X.blocks[i].n.length : 0; return btn(v + (n ? '  ·  ' + n : ''), () => { BV.step = -1; setSel('dv' + k, i); }, i === b ? 'on' : '', 'flex:1;min-width:0'); }),
      btn(looping ? '■ STOP' : '▶ LOOP IT', () => { if (looping) { C('stop'); C('mode 0'); } else { dkHush(); C('stop'); C(`ed ${k} ${b}`); C('mode 1'); C('play'); } sync(); }, looping ? 'hot' : '', 'width:10rem'));
    steps.innerHTML = ''; cells.length = 0;
    for (let s = 0; s < 16; s++) { const n = at(s), off = n ? n[2] - 60 : 0, c = h('button', { class: 'dk-step' + (s % 4 === 0 ? ' b' : '') + (n ? ' on' : '') + (BV.step === s && n ? ' pick' : ''), style: n ? `background:${col};opacity:${0.45 + 0.55 * n[3]}` : '', 'aria-label': 'Step ' + (s + 1),
        tap: () => { if (!n) { BV.step = s; edit(put(s, 60, 0.9)); if (!S.st.playing) dkHear(k); } else if (BV.step === s) { BV.step = -1; edit(`nstep ${k} ${dkVar(k)} ${s}`); } else { BV.step = s; update(); } } }, h('span', { style: 'font-size:1.7rem' }, s + 1), n && off ? h('span', null, (off > 0 ? '+' : '') + off) : null); cells.push(c); steps.append(c); }
    const n = BV.step >= 0 ? at(BV.step) : null; tools.innerHTML = '';
    const lb = (t, w = 6) => h('span', { class: 'dk-h', style: `width:${w}rem;flex-shrink:0` }, t);
    tools.append(h('div', { class: 'row gap' }, lb('PITCH'), btn('−', () => n && edit(put(BV.step, clamp(n[2] - 1, 36, 84), n[3])), n ? '' : 'dim', 'width:4.4rem;padding:0;font-size:1.8rem'), h('div', { class: 'lcd row', style: 'height:3.6rem;width:12rem;justify-content:center;font-size:1.4rem' }, n ? 'STEP ' + (BV.step + 1) + ' · ' + ((n[2] - 60 > 0 ? '+' : '') + (n[2] - 60)) : 'TAP A HIT'), btn('+', () => n && edit(put(BV.step, clamp(n[2] + 1, 36, 84), n[3])), n ? '' : 'dim', 'width:4.4rem;padding:0;font-size:1.8rem'),
        h('span', { class: 'dk-h', style: 'width:4rem;text-align:right;flex-shrink:0' }, 'HIT'), ...[['SOFT', .5], ['MEDIUM', .7], ['HARD', .9]].map(([l, v]) => btn(l, () => n && edit(put(BV.step, n[2], v)), n ? (Math.abs(n[3] - v) < .05 ? 'on' : '') : 'dim', 'flex:1;min-width:0;padding:0'))),
      h('div', { class: 'row gap' }, lb('FILL'), ...[['EVERY BEAT', 4], ['OFF-BEATS', -4], ['EVERY 8TH', 2], ['EVERY 16TH', 1]].map(([l, e]) => btn(l, () => { const o = [`nclear ${k} ${dkVar(k)} 0`]; for (let s = 0; s < 16; s++) if (e > 0 ? s % e === 0 : s % 4 === 2) o.push(`n ${k} ${dkVar(k)} ${s * STEP} ${STEP} 60 0.9`); BV.step = -1; edit(o); }, '', 'flex:1;min-width:0;padding:0')), btn('CLEAR', () => { BV.step = -1; edit(`nclear ${k} ${dkVar(k)} 0`); }, '', 'flex:1;min-width:0;padding:0')));
  }
  return { el, update, fast(m) { const on = m.playing && S.st.mode === 1 && S.st.edT === k, s = on ? Math.floor((m.tick % BAR) / STEP) : -1; cells.forEach((c, i) => c.classList.toggle('now', i === s)); } };
}

// ---------------------------------------------------------------- EFFECTS on the selected riff
function fxPage(k) {
  if (!dkKind(k)) return { el: h('div', { class: 'abs col', style: 'inset:0;align-items:center;justify-content:center' }, h('div', { style: 'font-size:2rem' }, 'THIS SLOT IS EMPTY')), update() {} };
  const duck = btn('', () => choose('WHICH RIFF PUSHES THE OTHERS DOWN?', [{ label: 'NONE', on: S.st.duckT < 0 }, ...S.st.tracks.map((T, i) => T.meta[0] ? { label: pad2(i + 1) + ' ' + T.name, on: S.st.duckT === i, t: i } : null).filter(Boolean)], (i, it) => { C('ducksrc ' + (it.t == null ? -1 : it.t)); sync(); }, 2, 56), '', 'flex:1;min-width:0;padding:0 .6rem');
  const RST = [[P.DRIVE, 0], [P.CRUSH, 0], [P.HPF, 0], [P.CUT, 1], [P.RES, .15], [P.SENDA, 0], [P.SENDB, 0], [P.DUCK, 0], [P.EQLO, .5], [P.EQMID, .5], [P.EQHI, .5], [P.SHIFT, .5], [P.TUNE, 0]];
  const el = h('div', { class: 'abs col', style: 'inset:0;gap:.5rem' }, head('TONE'),
    grid2([ps(k, P.HPF, 'LOW CUT', { def: 0 }), ps(k, P.CUT, 'HIGH CUT', { def: 1 }), ps(k, P.RES, 'RESONANCE', { def: .15 }), ps(k, P.DRIVE, 'DRIVE', { def: 0 }), ps(k, P.CRUSH, 'CRUSH', { def: 0 }), ps(k, P.SHIFT, 'PITCH SHIFT', { mid: true, def: .5 })]),
    head('EQ'), grid2([ps(k, P.EQLO, 'LOW', { mid: true, def: .5, fmt: FM.eq }), ps(k, P.EQMID, 'MID', { mid: true, def: .5, fmt: FM.eq }), ps(k, P.EQHI, 'HIGH', { mid: true, def: .5, fmt: FM.eq })], 3),
    head('SPACE · THE ECHO AND THE ROOM THEMSELVES ARE SET ON THE MASTER PAGE'), grid2([ps(k, P.SENDA, 'ECHO', { def: 0 }), ps(k, P.SENDB, 'REVERB', { def: 0 })]),
    head('MOVEMENT'), grid2([ps(k, P.DUCK, 'DUCK UNDER ANOTHER RIFF', { def: 0 }), ps(k, P.TUNE, 'AUTO-TUNE TO THE SONG KEY', { def: 0 })]),
    h('div', { class: 'row gap', style: 'margin-top:.3rem' }, duck, btn('RESET THESE EFFECTS', () => edit(RST.map(([i, v]) => `p ${k} ${i} ${v}`), 'bump'), '', 'width:20rem;padding:0')),
    h('div', { class: 'lab' }, 'DOUBLE-TAP A BAR TO PUT IT BACK WHERE IT STARTED'));
  return { el, update() { const d = S.st.duckT; duck.textContent = 'DUCKING FOLLOWS: ' + (d >= 0 && dkT(d) && dkKind(d) ? pad2(d + 1) + ' ' + dkT(d).name : 'NOTHING YET · TAP TO CHOOSE'); upd(el); } };
}

// ---------------------------------------------------------------- MIXER: all sixteen riffs
function mixPage() {
  const cols = [], row = h('div', { class: 'abs', style: 'inset:0;display:grid;grid-template-columns:repeat(16,minmax(0,1fr));gap:.25rem' });
  for (let t = 0; t < DK.SLOTS; t++) { const has = !!dkKind(t), cap = h('div', { class: 'abs', style: 'left:.15rem;right:.15rem;height:1.4rem;background:#eaf0fa;pointer-events:none' }), lv = h('i', { class: 'abs', style: 'left:0;right:0;bottom:0;height:0;background:rgba(155,224,78,.35);pointer-events:none' }), tr = h('div', { style: 'position:relative;flex:1;background:#0b0f18;border:.12rem solid var(--line);overflow:hidden' }, lv, cap);
    const place = () => { const v = dkT(t).P[0]; cap.style.bottom = `calc(${(v * 100).toFixed(1)}% - ${(v * 1.4).toFixed(2)}rem)`; }, setV = (e) => { const r = tr.getBoundingClientRect(), v = clamp(1 - (e.clientY - r.top - rem() * .7) / (r.height - rem() * 1.4)); dkT(t).P[0] = v; C(`p ${t} 0 ${v.toFixed(4)}`); place(); };
    let d = false; tr.addEventListener('pointerdown', (e) => { if (!dkKind(t)) return; try { tr.setPointerCapture(e.pointerId); } catch (x) {} d = true; mark(); setV(e); }); tr.addEventListener('pointermove', (e) => { if (d) setV(e); }); const up = () => { if (d) { d = false; C('bump'); } }; tr.addEventListener('pointerup', up); tr.addEventListener('pointercancel', up);
    const no = h('button', { style: `height:3rem;font-size:1.4rem;color:var(--ink);background:${has ? dkCol(t) : '#2b3852'}`, 'aria-label': 'Select riff ' + (t + 1), tap: () => { C('sel track ' + t); sync(); } }, pad2(t + 1)), mu = btn('M', () => { C(`trk mute ${t} ${dkT(t).mute ? 0 : 1}`); sync(); }, 'sm', 'padding:0;width:100%'), so = btn('S', () => { C(`trk solo ${t} ${dkT(t).solo ? 0 : 1}`); sync(); }, 'sm', 'padding:0;width:100%');
    cols.push({ t, place, no, mu, so, lv, cur: 0 }); row.append(h('div', { class: 'col', style: `gap:.3rem;min-width:0;${has ? '' : 'opacity:.35'}` }, no, tr, mu, so)); }
  return { el: row, update() { const k = dkSlot(); for (const c of cols) { const T = dkT(c.t); c.place(); c.no.style.outline = c.t === k ? '.2rem solid #fff' : 'none'; c.mu.classList.toggle('hot', !!T.mute); c.so.classList.toggle('on', !!T.solo); } },
    fast(m) { for (const c of cols) { const f = meterFrac(m.trk[c.t] || 0); c.cur = f > c.cur ? f : c.cur * 0.8 + f * 0.2; c.lv.style.height = (c.cur * 100).toFixed(1) + '%'; } } };
}

// ---------------------------------------------------------------- MASTER: the whole song's sound, the echo and the room
function masterPage() {
  const M = D.M, ms = (i, label, o = {}) => slider({ label, get: () => S.st.M[i], set: (v) => { S.st.M[i] = v; C(`m ${i} ${v.toFixed(4)}`); }, ...o });
  const chips = h('div', { style: 'display:grid;grid-template-columns:repeat(4,1fr);gap:.4rem' }), big = h('div', { style: 'font-size:2.6rem;width:9rem;text-align:right' }), integ = h('span', { class: 'lab hi' }), gr = leds('', 'flex:1');
  D.MASTERS.forEach(p => chips.append(btn(p.name, () => { edit(Object.entries(p.m).map(([i, v]) => `m ${i} ${v}`), 'bump'); BV.mp = p.name; BV.target = p.target; C('lufs'); render(); }, '', 'padding:0;min-width:0')));
  const el = h('div', { class: 'abs col', style: 'inset:0;gap:.5rem' }, head('A FINISH FOR THE WHOLE SONG · ONE TAP'), chips,
    h('div', { class: 'lcd row', style: 'padding:.5rem 1rem;gap:1rem' }, h('span', { class: 'lab' }, 'LOUDNESS NOW'), big, h('span', { class: 'lab' }, 'LUFS'), h('div', { class: 'col grow', style: 'gap:.4rem' }, h('div', { class: 'row gap' }, h('span', { class: 'lab' }, 'WHOLE SONG'), integ), h('div', { class: 'row gap' }, h('span', { class: 'lab' }, 'LIMITING'), gr))),
    grid2([ms(M.LOUD, 'LOUDNESS'), ms(M.GLUE, 'GLUE'), ms(M.SAT, 'WARMTH'), ms(M.WIDE, 'WIDTH', { mid: true, def: .5 }), ms(M.LOW, 'LOW', { mid: true, def: .5 }), ms(M.HIGH, 'HIGH', { mid: true, def: .5 }), ms(M.VOL, 'OUTPUT', { def: .8 })], 3),
    head('THE ECHO AND THE ROOM THAT EVERY RIFF SENDS TO'), grid2([ms(M.DTIME, 'ECHO TIME', { steps: D.DELAYS }), ms(M.DFB, 'ECHO REPEAT'), ms(M.DTONE, 'ECHO TONE'), ms(M.RSIZE, 'ROOM SIZE'), ms(M.RDAMP, 'ROOM DARK')], 3),
    h('div', { class: 'row gap' }, h('div', { class: 'grow' }), btn('EXPORT THE SONG AS A WAV', () => SMB.export('song', ''), 'hot', 'width:24rem;padding:0')));
  return { el, update() { upd(el); chips.querySelectorAll('.btn').forEach(c => c.classList.toggle('on', c.textContent === BV.mp)); },
    fast(m) { big.textContent = m.short <= -69 ? '--' : m.short.toFixed(1); integ.textContent = (m.integ <= -69 ? '--' : m.integ.toFixed(1)) + ' LUFS  ·  TARGET ' + BV.target; gr.set(clamp((m.lim + m.glue * 0.5) / 12)); } };
}

// ---------------------------------------------------------------- SONG: its name, tempo and key, saving and opening
function songPage() {
  const name = h('div', { style: 'white-space:nowrap;overflow:hidden;width:100%;text-align:left' }), bpm = h('div', { class: 'lcd row', style: 'height:4.4rem;width:9rem;justify-content:center;font-size:2.4rem' }), keys = h('div', { style: 'display:grid;grid-template-columns:repeat(12,minmax(0,1fr));gap:.3rem' }), mm = h('div', { class: 'row gap' }), met = btn('METRONOME', () => { C('metro ' + (S.st.metro ? 0 : 1)); sync(); }, '', 'flex:1;min-width:0;padding:0;height:4.4rem');
  const setB = (v) => dkSong('bpm ' + clamp(Math.round(v * 10) / 10, 40, 240)), saveAs = () => ask('NAME THIS SONG', S.poll.proj || '', (v) => { SMB.save(v.toUpperCase()); sync(true); setTimeout(render, 300); });
  const open = () => { let ps = []; try { ps = JSON.parse(SMB.projects()); } catch (e) {} if (!ps.length) return toast('NO SAVED SONGS YET'); choose('OPEN A SONG', ps.map(p => p.n), (i) => { C('stop'); SMB.open(ps[i].n); sync(true); setTimeout(() => sync(true), 1200); }, 2, 54); };
  const el = h('div', { class: 'abs col', style: 'inset:0;gap:.6rem' },
    h('div', { class: 'row gap' }, h('button', { class: 'lcd col grow', style: 'height:4.4rem;padding:0 1rem;justify-content:center;align-items:flex-start;gap:.1rem', tap: saveAs }, h('span', { class: 'lab' }, 'SONG · TAP TO NAME IT'), h('div', { style: 'font-size:1.9rem;width:100%' }, name)), btn('SAVE', () => { if (S.poll.proj) { dkSave(); setTimeout(render, 300); } else saveAs(); }, 'on', 'width:8rem;height:4.4rem'), btn('OPEN', open, '', 'width:8rem;height:4.4rem'), btn('NEW', () => confirmPop('START A NEW, EMPTY SONG?', () => { C('stop'); SMB.fresh('blank'); sync(true); }), '', 'width:8rem;height:4.4rem')),
    head('TEMPO · EVERY LOOP FOLLOWS IT'),
    h('div', { class: 'row gap' }, btn('−10', () => setB(S.st.bpm - 10), '', 'width:5.5rem;height:4.4rem;padding:0'), btn('−1', () => setB(S.st.bpm - 1), '', 'width:5.5rem;height:4.4rem;padding:0'), bpm, btn('+1', () => setB(S.st.bpm + 1), '', 'width:5.5rem;height:4.4rem;padding:0'), btn('+10', () => setB(S.st.bpm + 10), '', 'width:5.5rem;height:4.4rem;padding:0'),
      h('button', { class: 'btn', style: 'flex:1;height:4.4rem;min-width:0;padding:0', onpointerdown: () => { const n = performance.now(); BV.taps = BV.taps.filter(t => n - t < 2500); BV.taps.push(n); if (BV.taps.length > 2) setB(60000 / ((BV.taps[BV.taps.length - 1] - BV.taps[0]) / (BV.taps.length - 1))); } }, 'TAP THE BEAT'), met),
    head('KEY · EVERY RIFF THAT HAS A KEY IS MOVED TO IT'), keys, mm,
    slider({ label: 'SWING · PUSHES THE OFF-BEAT STEPS OF ONE-SHOTS LATE', get: () => S.st.swing, set: (v) => { S.st.swing = v; C('swing ' + v.toFixed(3)); }, def: 0 }),
    head('OUT OF THE APP · WAV FILES GO TO MUSIC / STRINGERMAX'),
    h('div', { class: 'row gap' }, btn('EXPORT THE SONG', () => SMB.export('song', ''), 'hot', 'flex:1;min-width:0;padding:0'), btn('EXPORT EACH RIFF', () => SMB.export('stems', S.st.tracks.map(T => T.meta[0] && T.pl.length ? T.name : '').join('|')), '', 'flex:1;min-width:0;padding:0'), btn('UNDO', () => { C('undo'); sync(); }, '', 'width:8rem;padding:0'), btn('REDO', () => { C('redo'); sync(); }, '', 'width:8rem;padding:0')),
    h('div', { class: 'row gap' }, btn('FIT THE PICTURE TO THIS SCREEN', fitPop, '', 'flex:1;min-width:0;padding:0'), h('div', { class: 'lab', style: 'flex:1.2;white-space:normal;line-height:1.4' }, 'FOR THE TOP SCREEN: PRESS Y THERE AND CHOOSE FIT THE PICTURE.')));
  return { el, update() { const st = S.st; fitTxt(name, S.poll.proj || 'NOT SAVED YET', 1.2); bpm.textContent = st.bpm; met.classList.toggle('on', !!st.metro); keys.innerHTML = ''; D.NOTES.forEach((n, i) => keys.append(btn(n, () => dkSong(`key ${i} ${st.scale === 0 ? 0 : 1}`), st.key === i ? 'on' : '', 'padding:0;min-width:0')));
    mm.innerHTML = ''; mm.append(tog('MAJOR', st.scale === 0, () => dkSong(`key ${st.key} 0`)), tog('MINOR', st.scale !== 0, () => dkSong(`key ${st.key} 1`))); upd(el); } };
}
window.addEventListener('load', () => { build(); start(); });
