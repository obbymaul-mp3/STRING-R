// STRING-R, the riff deck: what the two screens share.
// A song is 16 channels of bars. A riff is one sample (a loop or a one-shot) living in one of 16 slots; a slot is one engine track.
// Each slot remembers a little about its sample in the track's "meta":
//   0 kind (0 empty, 1 loop, 2 one-shot)   1 key + 1 (0 = no key; 1..12 major, 13..24 minor)   2 flags (1 keep its own key, 2 tape speed)
//   3 transpose in semitones               4 analysed sample id + 1                             5 colour + 1 (0 = by slot)
//   6..17 how strongly each of the twelve notes sounds in the sample (0..1000), measured when it is loaded
// Flag 4 in meta 2 means the key was heard, not told: such a riff is fitted to the song's key by its notes, whatever name the key was given.
'use strict';
const DK = { SLOTS: 16, ROWS: 16, VARS: 4,
  COL: ['#ff5d5d', '#ff9a3d', '#ffd23c', '#a4e84f', '#3fdc9c', '#3ecbff', '#6f95ff', '#b07cff', '#ff74d2', '#d5dbe8'],
  VN: ['A', 'B', 'C', 'D'],
  DRUMS: ['KICK', 'KICKS', 'KIK', 'BD', 'SNARE', 'SNARES', 'SNR', 'SD', 'CLAP', 'CLAPS', 'HAT', 'HATS', 'HIHAT', 'HH', 'OHH', 'CHH', 'PERC', 'PERCS', 'DRUM', 'DRUMS', 'BREAK', 'BREAKS', 'BREAKBEAT', 'TOM', 'TOMS', 'CYM', 'CYMBAL', 'RIDE', 'CRASH', 'SHAKER', 'RIM', 'RIMSHOT', 'IMPACT', 'FX', 'SFX', 'RISER', 'NOISE', 'SWEEP', 'TOP', 'TOPS', 'BEAT', 'BEATS', 'RUMBLE'] };
const dkOn = () => !!(S.st && S.st.ring === 3 && S.st.tracks.length >= DK.SLOTS && S.st.tracks[0].meta);
const dkSlot = () => clamp(sel('track', 0), 0, DK.SLOTS - 1);
const dkT = (k) => S.st.tracks[k];
const dkKind = (k) => dkT(k).meta[0];
const dkVar = (k) => dkKind(k) === 2 ? clamp(sel('dv' + k, 0), 0, DK.VARS - 1) : 0;
const dkCol = (k) => { const c = dkT(k).meta[5]; return DK.COL[(c > 0 ? c - 1 : k) % DK.COL.length]; };
const dkBars = (k, b = 0) => { const B = dkT(k).blocks[b]; return B ? B.bars : 1; };
const dkKeyName = (d, short) => d < 0 ? (short ? '' : 'NO KEY') : D.NOTES[d % 12] + (short ? (d >= 12 ? 'm' : '') : (d >= 12 ? ' MINOR' : ' MAJOR'));
const dkSongKey = () => D.NOTES[S.st.key] + (S.st.scale === 0 ? ' MAJOR' : ' MINOR');
const dkSmp = (k) => S.st.smp.find(s => s.id === dkT(k).smp);
const dkEmptySong = () => S.st.tracks.every(T => !T.pl.length);
const dkName = (k) => dkKind(k) ? dkT(k).name : 'EMPTY';
// ---- keys. Two classic key profiles (how much each note of a major and a minor scale tends to sound), and a riff's own twelve notes.
const DK_MAJ = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88], DK_MIN = [6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17];
function dkCorr(ch, key, shift = 0) { const pr = key >= 12 ? DK_MIN : DK_MAJ, t = key % 12; let mx = 0, my = 0; for (let i = 0; i < 12; i++) { mx += ch[i]; my += pr[i]; } mx /= 12; my /= 12; let sxy = 0, sxx = 0, syy = 0;
  for (let i = 0; i < 12; i++) { const a = ch[((i - shift) % 12 + 12) % 12] - mx, b = pr[((i - t) % 12 + 12) % 12] - my; sxy += a * b; sxx += a * a; syy += b * b; } return sxx > 0 && syy > 0 ? sxy / Math.sqrt(sxx * syy) : 0; }
const dkChroma = (k) => dkT(k).meta.slice(6, 18);
function dkDetect(ch) { let best = -2, key = -1; if (!ch.some(v => v > 0)) return { key: -1, conf: 0 }; for (let q = 0; q < 24; q++) { const r = dkCorr(ch, q); if (r > best) { best = r; key = q; } } return { key, conf: best }; }
const dkSongK = () => S.st.key + (S.st.scale === 0 ? 0 : 12);
// the move, in semitones, that makes a riff's notes sit best in the song's key: the nearest way wins a tie
function dkFit(ch) { let best = -2, s = 0; for (const d of [0, -1, 1, -2, 2, -3, 3, -4, 4, -5, 5, -6]) { const r = dkCorr(ch, dkSongK(), d); if (r > best + 1e-9) { best = r; s = d; } } return s; }
const dkAuto = (k) => { const m = dkT(k).meta; return m[1] > 0 && !!(m[2] & 4) && m.slice(6, 18).some(v => v > 0); };
// how many semitones a riff is moved so that it sits in the song's key (never more than six either way), plus its own transpose
function dkShift(k) {
  const m = dkT(k).meta; let s = m[3];
  if (m[1] > 0 && !(m[2] & 1)) { if (dkAuto(k)) s += dkFit(dkChroma(k)); else { const d = m[1] - 1, rel = d >= 12 ? (d - 12 + 3) % 12 : d, song = (S.st.key + (S.st.scale === 0 ? 0 : 3)) % 12; let x = ((song - rel) % 12 + 12) % 12; if (x > 6) x -= 12; s += x; } }
  return s;
}
// the key to show for a riff: the one it was told, or, for a heard one, the key its notes amount to next to the song's
function dkKeyOf(k) { const m = dkT(k).meta; if (!(m[1] > 0)) return -1; if (!dkAuto(k)) return m[1] - 1; const f = dkFit(dkChroma(k)); return ((S.st.key - f) % 12 + 12) % 12 + (S.st.scale === 0 ? 0 : 12); }
// a key written in a file's name: "Am", "F#m", "C MAJ", "D MINOR". A bare letter is not taken as a key.
function dkNameKey(name) {
  const tk = name.toUpperCase().split(/[^A-Z0-9#]+/).filter(Boolean), PC = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
  for (let i = 0; i < tk.length; i++) { let m = /^([A-G])(#|B)?(M|MIN|MINOR|MAJ|MAJOR)?$/.exec(tk[i]); if (!m) continue; let mode = m[3], sure = !!mode && mode.length > 1;
    if (!mode && /^(MIN|MINOR|MAJ|MAJOR)$/.test(tk[i + 1] || '')) { mode = tk[i + 1]; sure = true; } if (!mode && m[2] !== '#') continue; if (m[2] === 'B' && !mode) continue;
    const pc = (PC[m[1]] + (m[2] === '#' ? 1 : m[2] === 'B' ? 11 : 0)) % 12; return { key: pc + (mode && mode[1] !== 'A' ? 12 : 0), sure: sure || m[2] === '#' }; }
  return null;
}
// the engine settings that follow from a slot's meta, the tempo and the song key
function dkTune(k) {
  const T = dkT(k), m = T.meta, out = []; if (!m[0]) return out;
  const sh = dkShift(k), set = (i, v) => { if (Math.abs((T.P[i] || 0) - v) > 0.0005) out.push(`p ${k} ${i} ${v.toFixed(4)}`); };
  set(P.S_MODE, 0); set(P.S_ROOT, clamp(60 - sh, 0, 127) / 127);
  if (m[0] === 1) { const bars = dkBars(k), sm = dkSmp(k), secs = sm ? sm.sec * Math.max(0.01, T.P[P.S_END] - T.P[P.S_START]) : 0, ratio = secs > 0 ? secs * S.st.bpm / 240 / bars : 0;
    const tape = !!(m[2] & 2) || (sh === 0 && Math.abs(ratio - 1) < 0.004);   // a loop that already fits is left untouched
    set(P.S_BARS, bars / 16); set(P.S_STRETCH, tape ? 0 : 1); }
  else { set(P.S_BARS, 0); set(P.S_STRETCH, 0); }
  return out;
}
const dkTuneAll = () => { const o = []; for (let k = 0; k < DK.SLOTS; k++) o.push(...dkTune(k)); return o; };
// change the tempo or the key: every riff follows
function dkSong(...cmds) { mark(); for (const c of cmds) { C(c); if (c.startsWith('bpm ')) C('sel bpmset 1'); if (c.startsWith('key ')) C('sel keyset 1'); } sync(); const t = dkTuneAll(); if (t.length) { for (const c of t) C(c); C('bump'); sync(); } }
// change something about one riff
function dkMeta(k, i, v, ...more) { mark(); C(`trk meta ${k} ${i} ${v}`); for (const c of more.flat()) C(c); sync(); const t = dkTune(k); for (const c of t) C(c); if (t.length) { C('bump'); sync(); } }
// write the one long note that plays a loop, or keep a one-shot's steps
function dkShape(k, kind, bars) {
  const T = dkT(k), o = [`trk meta ${k} 0 ${kind}`];
  if (kind === 1) { o.push(`blk bars ${k} 0 ${bars}`, `nclear ${k} 0 0`, `n ${k} 0 0 ${bars * BAR} 60 0.9`); }
  else { for (let b = 0; b < DK.VARS; b++) { if (!T.blocks[b]) continue; const long = T.blocks[b].bars !== 1 || T.blocks[b].n.some(n => n[1] > 96); if (long) o.push(`blk bars ${k} ${b} 1`, `nclear ${k} ${b} 0`); if (b === 0 && (long || !T.blocks[b].n.length)) o.push(`n ${k} 0 0 24 60 0.9`); } }
  return o;
}
const dkPow2 = (x) => clamp(Math.pow(2, Math.round(Math.log2(Math.max(0.01, x)))), 1, 16);
// a new sample has landed in a slot: measure it and set the slot up. Runs on the top screen only.
function dkAnalyse(k) {
  const T = dkT(k), sm = dkSmp(k), raw = C('smpinfo ' + T.smp).split(';').map(Number), cmds = [`trk meta ${k} 4 ${T.smp + 1}`];
  if (!sm || raw.length < 4 || !(raw[0] > 0)) { for (const c of cmds) C(c); sync(); return; }
  const [secs, , , peak] = raw, ch = raw.slice(4, 16).map(v => v || 0), det = dkDetect(ch), hint = dkNameKey(sm.name), first = dkEmptySong() && !S.st.tracks.some((X, i) => i !== k && X.meta[0] === 1), said = [];
  let kind = 2, bars = 1, bpm = S.st.bpm;
  if (secs >= 1.2) {
    if (first && !sel('bpmset', 0)) { const bh = (/(?:^|[^0-9])(\d{2,3})(?:[^0-9]|$)/.exec(sm.name) || [])[1], hb = bh >= 70 && bh <= 190 ? +bh : 0;
      if (hb) bars = dkPow2(secs * hb / 240); else { bars = 1; while (bars < 16 && 240 * bars / secs < 85) bars *= 2; }
      const nb = Math.round(2400 * bars / secs) / 10; if (nb >= 60 && nb <= 200) { bpm = nb; kind = 1; if (Math.abs(nb - S.st.bpm) > 0.05) { cmds.push('bpm ' + nb); said.push('TEMPO ' + nb); } } }
    if (kind !== 1) { const exact = secs * bpm / 240, near = Math.abs(Math.log2(exact / dkPow2(exact))) < 0.085; if (exact >= 0.7 && (near || secs >= 4)) { kind = 1; bars = dkPow2(exact); } }   // a loop is a whole number of bars, or long
  }
  // the key: a name in the file is believed if the sound does not contradict it; otherwise the app goes by what it hears
  const drums = sm.name.toUpperCase().split(/[^A-Z]+/).some(w => DK.DRUMS.includes(w));   // a kick has a pitch too, but nobody wants it moved to the song's key
  const tonal = det.key >= 0 && det.conf >= 0.6 && !drums, named = hint && det.key >= 0 && det.conf >= 0.4 && (hint.sure || dkCorr(ch, hint.key) >= 0.7 * det.conf) ? hint.key : -1;
  const keyed = named >= 0 || tonal, key = named >= 0 ? named : det.key;
  cmds.push(`trk meta ${k} 1 ${keyed ? key + 1 : 0}`, `trk meta ${k} 2 ${keyed && named < 0 ? 4 : 0}`, `trk meta ${k} 3 0`, `p ${k} ${P.S_START} 0`, `p ${k} ${P.S_END} 1`, `p ${k} ${P.S_REV} 0`, `p ${k} ${P.S_ATK} 0`,
    `p ${k} ${P.S_GAIN} ${(Math.sqrt(clamp(0.8 / Math.max(0.05, peak), 0.5, 2.5)) / 2).toFixed(3)}`, ...dkShape(k, kind, bars));
  for (let i = 0; i < 12; i++) cmds.push(`trk meta ${k} ${6 + i} ${Math.round(ch[i])}`);
  if (keyed && !sel('keyset', 0) && dkEmptySong() && !S.st.tracks.some((X, i) => i !== k && X.meta[1] > 0)) { cmds.push(`key ${key % 12} ${key >= 12 ? 1 : 0}`); said.push('KEY ' + dkKeyName(key)); }
  for (const c of cmds) C(c); sync(); for (const c of dkTuneAll()) C(c); C('bump'); sync();
  const msg = sm.name + ' · ' + (kind === 1 ? bars + (bars > 1 ? ' BARS' : ' BAR') : 'ONE-SHOT') + (keyed ? ' · ' + dkKeyName(dkKeyOf(k)) : '') + (said.length ? ' · SONG: ' + said.join(', ') : '');
  setTimeout(() => toast(msg), 350);   // after the app's own LOADED notice, so this is the one that stays
}
function dkWatch() { for (let k = 0; k < DK.SLOTS; k++) { const T = dkT(k); if (T.smp >= 0 && T.meta[4] !== T.smp + 1 && dkSmp(k)) { dkAnalyse(k); return true; } } return false; }
// a song from the old app, or nothing at all: start a clean deck
function dkEnsure() { if (!S.st || dkOn()) return true; if (dkEnsure.t && Date.now() - dkEnsure.t < 1500) return false; dkEnsure.t = Date.now(); const old = S.st.tracks.length > 0; SMB.fresh('blank'); sync(true); if (old) setTimeout(() => toast('THAT SONG WAS MADE IN THE OLD APP · A NEW ONE HAS BEEN STARTED'), 400); return dkOn(); }
function dkClear(k) { const o = [`pl clear ${k}`, `trk smp ${k} -1`, `trk name ${k} "EMPTY"`, `trk mute ${k} 0`, `trk solo ${k} 0`]; for (let i = 0; i < 18; i++) o.push(`trk meta ${k} ${i} 0`); for (let b = 0; b < DK.VARS; b++) o.push(`blk bars ${k} ${b} 1`, `nclear ${k} ${b} 0`); edit(o); }
// hear a riff on its own
let dkHearT = 0, dkHearK = -1;
function dkHear(k) { const again = dkHearK === k; dkHush(); if (again || !dkKind(k)) return; if (S.st.playing) return toast('STOP THE SONG TO HEAR A RIFF ON ITS OWN'); C(`non ${k} 60 0.9`); dkHearK = k; const ms = dkKind(k) === 1 ? dkBars(k) * 240000 / S.st.bpm : 1500; dkHearT = setTimeout(() => { C(`noff ${k} 60`); dkHearK = -1; }, ms); }
function dkHush() { clearTimeout(dkHearT); if (dkHearK >= 0) C('hush ' + dkHearK); dkHearK = -1; }   // only the riff being heard: the song plays on
const dkTag = (k) => { const kd = dkKind(k); return !kd ? '' : kd === 1 ? dkBars(k) + ' BAR' : 'SHOT'; };
function dkSaveName() { let ps = []; try { ps = JSON.parse(SMB.projects()).map(p => p.n); } catch (e) {} let i = 1; while (ps.includes('SONG ' + i)) i++; return 'SONG ' + i; }
function dkSave() { const n = S.poll.proj || dkSaveName(); SMB.save(n); sync(true); }
const dkCycle = (v, d, n) => ((v + d) % n + n) % n;
// choosing a riff's key by hand: 0 = let the app listen, 1 = no key, 2..25 = the 24 keys
const dkKeyPick = (k) => { const m = dkT(k).meta; return dkAuto(k) ? 0 : m[1] > 0 ? m[1] + 1 : 1; };
function dkSetKey(k, pick) { const m = dkT(k).meta; if (pick === 0) { const d = dkDetect(dkChroma(k)); if (d.key < 0) return toast('NO PITCH WAS HEARD IN THIS SAMPLE'); return dkMeta(k, 1, d.key + 1, `trk meta ${k} 2 ${m[2] | 4}`); } dkMeta(k, 1, pick === 1 ? 0 : pick - 1, `trk meta ${k} 2 ${m[2] & ~4}`); }
const dkKeyCycle = (k, d) => dkSetKey(k, dkCycle(dkKeyPick(k), d, 26));
const dkKeyText = (k) => { const m = dkT(k).meta; return m[1] > 0 ? dkKeyName(dkKeyOf(k)) + (dkAuto(k) ? ' · HEARD' : '') : 'NO KEY'; };
function dkPlayFrom(bar) { C('seek ' + bar); C('play'); sync(); }
