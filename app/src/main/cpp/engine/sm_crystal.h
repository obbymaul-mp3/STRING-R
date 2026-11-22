// The rice bag: the grain engine of Nice Crystal 333, carried over as it was.
// A tape of sound (what is coming in right now, or a sample), a window on it (POSITION, LENGTH), and grains thrown from inside that window.
// Voice 0 is the PLAY drone; voices 1..8 are notes from a keyboard (the FM-1), each re-pitching the grains.
// Signal: dry (the input, or a tape head looping the window) and grains -> MIX -> DRIVE -> TONE -> SPACE -> VOLUME -> soft clip.
#pragma once
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>
#include <cstdint>

namespace sm {
struct Crystal {
  enum { POSITION, SIZE, DENSITY, PITCH, RANDOM, SPREAD, MIX, TONE, SPACE, DRIVE, SCAN, LIVE_LEN, RS, RE, VOLUME, PLAY, FREEZE, REVERSE, BYPASS, MONITOR, GAIN, LENGTH, ATTACK, SUSTAIN, COUNT };
  static constexpr int SUB = 64, CAP = 1 << 21, MASK = CAP - 1, CSH = 8, NCH = CAP >> CSH, MAXG = 160, NV = 9;
  static constexpr double TAU = 6.283185307179586;
  static double mSize(double v) { return 0.004 * std::pow(500.0, v); }
  static double mDensity(double v) { return 0.5 * std::pow(240.0, v); }
  static double mPitch(double v) { return (v - 0.5) * 48; }
  static double mLiveLen(double v) { return 0.5 * std::pow(120.0, v); }
  static double mLen(double v, double maxSec) { return std::min(maxSec, 0.01 * std::pow(std::max(maxSec, 0.0101) / 0.01, v)); }
  static double mGain(double v) { return std::pow(10.0, (v * 36 - 12) / 20); }
  static double mScan(double v) { double x = (v - 0.5) * 2; if (std::fabs(x) < 0.04) return 0; x = (std::fabs(x) - 0.04) / 0.96 * (x < 0 ? -1 : 1); return 2 * x * std::fabs(x); }
  static float tanhF(float x) { if (x > 3) return 1; if (x < -3) return -1; const float x2 = x * x; return x * (27 + x2) / (27 + 9 * x2); }
  static float clip(float x) { const float a = std::fabs(x); if (a <= 0.75f) return x; const float y = 0.75f + 0.25f * tanhF((a - 0.75f) / 0.25f); return x < 0 ? -y : y; }

  struct Svf { double a1 = 0, a2 = 0, a3 = 0, k = 1.414, i1 = 0, i2 = 0, lp = 0, hp = 0;
    void set(double fc, double q, double sr) { fc = std::min(std::max(fc, 10.0), sr * 0.49); const double g = std::tan(3.141592653589793 * fc / sr); k = 1 / std::max(0.05, q); a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    void tick(double v0) { const double v3 = v0 - i2, v1 = a1 * i1 + a2 * v3, v2 = i2 + a2 * i1 + a3 * v3; i1 = 2 * v1 - i1; i2 = 2 * v2 - i2; lp = v2; hp = v0 - k * v1 - v2; } };
  struct Tone { Svf f[4];
    void update(double tone, double sr) { const double t = (tone - 0.5) * 2; double lpHz = 20000, hpHz = 15, lq = 0.707, hq = 0.707;
      if (t < -0.02) { const double x = (-t - 0.02) / 0.98; lpHz = 20000 * std::pow(80.0 / 20000, x); lq = 0.707 + 1.6 * x; } else if (t > 0.02) { const double x = (t - 0.02) / 0.98; hpHz = 15 * std::pow(7000.0 / 15, x); hq = 0.707 + 1.6 * x; }
      f[0].set(lpHz, lq, sr); f[1].set(lpHz, lq, sr); f[2].set(hpHz, hq, sr); f[3].set(hpHz, hq, sr); } };
  struct Fdn { double sr = 48000; int len[8]; std::vector<float> line[8], ap[4], pre; double lp[8], ph[8], g[8], o[8]; int w = 0, apL[4], apW[4] = {0, 0, 0, 0}, preL = 0, preW = 0; double dc = 0.5, outL = 0, outR = 0;
    void init(double rate) { sr = rate; const int base[8] = {1031, 1327, 1523, 1801, 2063, 2357, 2593, 2939}; const double sc = 1.35 * sr / 44100;
      for (int i = 0; i < 8; i++) { len[i] = std::min(8000, int(base[i] * sc)); line[i].assign(8192, 0); lp[i] = 0; ph[i] = i / 8.0; o[i] = 0; } const int al[4] = {142, 107, 379, 277}; for (int i = 0; i < 4; i++) { apL[i] = std::min(1000, int(al[i] * sr / 44100)); ap[i].assign(1024, 0); }
      pre.assign(8192, 0); preL = std::min(8000, int(0.028 * sr)); setDecay(6, 0.35); }
    void setDecay(double rt, double damp) { rt = std::max(0.2, rt); for (int i = 0; i < 8; i++) g[i] = std::pow(10.0, -3.0 * len[i] / (rt * sr)); const double fc = 9000 * std::pow(1800.0 / 9000, damp); dc = 1 - std::exp(-TAU * fc / sr); }
    void process(double inL, double inR) { double x = (inL + inR) * 0.5; pre[preW] = float(x); x = pre[(preW - preL) & 8191]; preW = (preW + 1) & 8191;
      for (int i = 0; i < 4; i++) { auto& b = ap[i]; const double d = b[(apW[i] - apL[i]) & 1023], v = x + 0.62 * d; b[apW[i]] = float(v); apW[i] = (apW[i] + 1) & 1023; x = d - 0.62 * v; }
      double sum = 0; for (int i = 0; i < 8; i++) { double delay = len[i]; if (i < 4) { ph[i] += (0.07 + 0.031 * i) / sr; if (ph[i] >= 1) ph[i] -= 1; delay += 6 * std::sin(TAU * ph[i]); }
        const double rp = w - delay; const int i0 = int(std::floor(rp)); const double t = rp - i0; auto& b = line[i]; const double a = b[i0 & 8191], c = b[(i0 + 1) & 8191]; lp[i] += (a + (c - a) * t - lp[i]) * dc; o[i] = lp[i]; sum += o[i]; }
      const double hm = sum * 0.25; for (int i = 0; i < 8; i++) line[i][w] = float(((i & 1) ? -x : x) * 0.5 + (o[i] - hm) * g[i]); w = (w + 1) & 8191;
      outL = (o[0] - o[2] + o[4] - o[6] + 0.5 * (o[1] + o[5])) * 0.42; outR = (o[1] - o[3] + o[5] - o[7] + 0.5 * (o[2] + o[6])) * 0.42; } };
  struct Grain { bool on = false; double pos = 0, inc = 0; int len = 0, age = 0, start = 0, aN = 1, sN = 1, voice = 0; float gL = 0, gR = 0, amp = 0; double ra = 0, rr = 0; };
  struct Voice { bool gate = false; int note = -1; double ratio = 1, vel = 1, env = 0, cd = 0; long stamp = 0; };

  double sr = 48000; float p[COUNT]; std::vector<float> L, R, peak; int mode = 1, bufLen = 0, bufOff = 0, wh = 0, filled = 0; double bufRate = 48000, scanOff = 0;
  Grain grains[MAXG]; Voice voices[NV]; long stamp = 0; int nextSlot = 0; float rise[1026]; Tone tone; Fdn rev; double lastTone = 0.5, lastSpace = -1;
  struct { double mix, drv, vol, space, tone, gate, ig; } c, s; double dcLx = 0, dcLy = 0, dcRx = 0, dcRy = 0;
  float inL[SUB], inR[SUB], dL[SUB], dR[SUB], wL[SUB], wR[SUB];
  double tapeRel = 0, tapeAbs = 0, tapeOld = 0, tapeX = 1, lastWinS = -1, lastWinL = 0, winS = 0, winL = 0, phF = 0, winX0 = 0, winFrac = 1, ph = 0, dispTape = 0, rl = 0, rrd = 0;
  // three things the first Nice Crystal did not have: grains in time with the song, random pitch that stays in key, and ducking to the kick
  bool sync = false, keyLock = false; float duck = 0, duckEnv = 0; double bpm = 120;
  static double syncRate(double v, double bpm) { static const double per[9] = {0.5, 1, 2, 3, 4, 6, 8, 12, 16}; return bpm / 60 * per[std::max(0, std::min(8, int(v * 8.999)))]; }   // grains per second, from grains per beat
  double rate() const { return sync ? syncRate(p[DENSITY], bpm) : mDensity(p[DENSITY]); }
  int wrapLen = 0, off = 0; float inPk = 0, outPk = 0; int activeGrains = 0, activeVoices = 0; uint32_t rs = 0x2545F491u;
  double rnd() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs & 0xFFFFFF) / double(0x1000000); }
  static void defaults(float* q) { const float d[COUNT] = {0.30f, 0.62f, 0.55f, 0.5f, 0.25f, 0.5f, 0.85f, 0.5f, 0.4f, 0, 0.859f, 0.77052f, 0, 1, 0.8f, 0, 0, 0, 0, 0, 12 / 36.f, 0.75f, 0.5f, 0}; std::memcpy(q, d, sizeof d); }

  void init(double rate) { sr = rate; defaults(p); L.assign(CAP, 0); R.assign(CAP, 0); peak.assign(NCH, 0); for (int i = 0; i < 1026; i++) rise[i] = i > 1024 ? 1.f : float(0.5 - 0.5 * std::cos(3.141592653589793 * i / 1024));
    rev.init(sr); tone.update(0.5, sr); const double sub = sr / 32; auto k = [&](double t) { return 1 - std::exp(-1 / (t * sub)); };
    c = {k(0.03), k(0.03), k(0.03), k(0.15), k(0.025), k(0.004), k(0.03)}; s = {p[MIX], 0, p[VOLUME] * p[VOLUME] * 1.6, p[SPACE], 0.5, 0, 1}; mode = 1; bufLen = 0; bufOff = 0; wh = 0; filled = 0; bufRate = sr; kill(); }
  int liveWin() const { return std::max(SUB * 8, std::min(CAP - 8192, int(mLiveLen(p[LIVE_LEN]) * sr))); }
  void kill() { for (auto& g : grains) g.on = false; for (auto& v : voices) v.cd = 0; tapeX = 1; lastWinS = -1; s.gate = 0; }
  // a sample poured into the bag
  void load(const float* l, const float* r, int n0, double rate) { const int n = std::min(n0, CAP); for (int i = 0; i < n; i++) { L[i] = l[i]; R[i] = r[i]; }
    for (int ch = 0; ch < NCH; ch++) { const int a = ch << CSH; float pk = 0; if (a < n) { const int e = std::min(n, a + 256); for (int i = a; i < e; i++) pk = std::max(pk, std::fabs(0.5f * (L[i] + R[i]))); } peak[ch] = pk; }
    bufOff = 0; bufLen = n; bufRate = rate; wh = n & MASK; filled = n; mode = 0; kill(); scanOff = 0; tapeRel = 0; }
  void clear() { kill(); std::fill(peak.begin(), peak.end(), 0.f); if (mode == 1) { std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f); filled = 0; } else bufLen = 0; }
  // 1 = LIVE (the tape keeps rolling), 0 = SAMPLE. Going from LIVE to SAMPLE is the GRAB: it keeps what was just played.
  void setMode(int m) { if (m == mode) return; kill(); if (m == 1) { wh = (bufOff + bufLen) & MASK; filled = 0; std::fill(peak.begin(), peak.end(), 0.f); } else { const int w = std::min(liveWin(), filled); bufLen = w; bufOff = (wh - w) & MASK; bufRate = sr; scanOff = 0; } mode = m; }
  void noteOn(int note, double vel) { int sl = -1; for (int i = 1; i < NV; i++) if (voices[i].note == note && voices[i].gate) { sl = i; break; } if (sl < 0) for (int i = 1; i < NV; i++) if (!voices[i].gate && voices[i].env < 0.001) { sl = i; break; }
    if (sl < 0) { double best = 1e300; for (int i = 1; i < NV; i++) { const double st = voices[i].stamp + (voices[i].gate ? 1e9 : 0); if (st < best) { best = st; sl = i; } } }
    Voice& v = voices[sl]; v.note = note; v.ratio = std::pow(2.0, (note - 60) / 12.0); v.vel = std::min(1.0, std::max(0.05, vel)); v.gate = true; v.stamp = ++stamp; v.cd = 0; }
  void noteOff(int note) { for (int i = 1; i < NV; i++) if (voices[i].note == note) voices[i].gate = false; }
  void allOff() { for (int i = 1; i < NV; i++) voices[i].gate = false; }

  void read(double pos) { const int n = wrapLen; int i1 = int(pos); const double t = pos - i1; if (i1 >= n) i1 -= n; if (i1 < 0) i1 = 0;
    const int i0 = i1 == 0 ? n - 1 : i1 - 1, i2 = i1 + 1 >= n ? i1 + 1 - n : i1 + 1, i3 = i2 + 1 >= n ? i2 + 1 - n : i2 + 1, o = off; const int p0 = (o + i0) & MASK, p1 = (o + i1) & MASK, p2 = (o + i2) & MASK, p3 = (o + i3) & MASK;
    double x0 = L[p0], x1 = L[p1], x2 = L[p2], x3 = L[p3]; rl = (((0.5 * (x3 - x0) + 1.5 * (x1 - x2)) * t + (x0 - 2.5 * x1 + 2 * x2 - 0.5 * x3)) * t + 0.5 * (x2 - x0)) * t + x1;
    x0 = R[p0]; x1 = R[p1]; x2 = R[p2]; x3 = R[p3]; rrd = (((0.5 * (x3 - x0) + 1.5 * (x1 - x2)) * t + (x0 - 2.5 * x1 + 2 * x2 - 0.5 * x3)) * t + 0.5 * (x2 - x0)) * t + x1; }
  void write(float l, float r) { L[wh] = l; R[wh] = r; const int ch = wh >> CSH; const float m = std::fabs(0.5f * (l + r)); if ((wh & 255) == 0) peak[ch] = m; else if (m > peak[ch]) peak[ch] = m; wh = (wh + 1) & MASK; }
  void spawn(int vi, int offset) { int slot = -1; for (int k = 0; k < MAXG; k++) { const int i = (nextSlot + k) % MAXG; if (!grains[i].on) { slot = i; break; } } if (slot < 0) return; nextSlot = (slot + 1) % MAXG;
    const Voice& v = voices[vi]; const double rn = p[RANDOM], sizeS = mSize(p[SIZE]); const int len = std::max(32, int(sizeS * sr)); double semis = mPitch(p[PITCH]);
    if (keyLock) { semis = std::round(semis); if (rnd() < rn * 0.5) semis += rnd() < 0.5 ? -12 : 12; } else semis += (rnd() * 2 - 1) * rn * rn * 7;
    if (rn > 0.6 && rnd() < (rn - 0.6) * 0.6) semis += rnd() < 0.5 ? -12 : 12;
    const double ratio = v.ratio * std::pow(2.0, semis / 12); bool rv = p[REVERSE] > 0.5f; if (rn > 0.75 && rnd() < (rn - 0.75) * 1.2) rv = !rv;
    const double srcF = mode == 0 ? bufRate / sr : 1, span = len * ratio * srcF; double start;
    if (mode == 0) { if (winL < 1 || wrapLen < 1) return; const double s0 = phF + (rnd() * 2 - 1) * rn * rn * winL, rel = std::fmod(std::fmod(s0 - winS, winL) + winL, winL); start = std::fmod(winS + rel + (rv ? span : 0), double(wrapLen)); if (start < 0) start += wrapLen; }
    else { const int w = std::min(liveWin(), filled); const double margin = 4 * SUB + 8, minD = (rv ? 0 : std::max(0.0, len * (ratio - 1))) + margin; double usable = w - minD - (rv ? span : 0); if (usable < 0) usable = 0;
      const double pp = winX0 + rnd() * winFrac; start = std::fmod(wh - (minD + (1 - pp) * usable), double(CAP)); if (start < 0) start += CAP; }
    const double pan = std::max(-1.0, std::min(1.0, p[SPREAD] * (rnd() * 2 - 1))), ang = (pan + 1) * 3.141592653589793 / 4;
    const double shS = 0.95 * p[SUSTAIN], shA = (1 - shS) * std::min(0.98, std::max(0.02, double(p[ATTACK])));
    const int aN = std::max(1, int(std::lround(shA * len))), sN = std::min(len - 1, aN + int(std::lround(shS * len))), rN = std::max(1, len - sN);
    const double comp = std::sqrt(0.375 / (0.375 * (1 - shS) + shS)), norm = comp / std::sqrt(std::max(1.0, rate() * sizeS));
    Grain& g = grains[slot]; g.on = true; g.pos = start; g.inc = ratio * srcF * (rv ? -1 : 1); g.len = len; g.age = 0; g.start = offset; g.gL = float(std::cos(ang)); g.gR = float(std::sin(ang)); g.amp = float(v.env * norm * (vi == 0 ? 1 : 0.75)); g.voice = vi; g.aN = aN; g.sN = sN; g.ra = 1024.0 / aN; g.rr = 1024.0 / rN; }
  float genv(const Grain& g, int age) const { if (age < g.aN) { const double f = age * g.ra; const int i = int(f); return float(rise[i] + (rise[i + 1] - rise[i]) * (f - i)); } if (age < g.sN) return 1; const double f = std::min(1024.0, (g.len - age) * g.rr); const int i = int(f); return float(rise[i] + (rise[i + 1] - rise[i]) * (f - i)); }

  // n <= SUB frames. in may be null (nothing plugged in). Adds nothing to out: it writes it.
  void process(float* oL, float* oR, int n, const float* xL, const float* xR) {
    const bool live = mode == 1, frozen = p[FREEZE] > 0.5f; const double inv = 1.0 / n;
    auto st = [&](double& sv, double cv, double t) { const double a = sv; sv += (t - sv) * cv; return a; };
    const double mix0 = st(s.mix, c.mix, p[BYPASS] > 0.5f ? 0 : p[MIX]), mix1 = s.mix, drv0 = st(s.drv, c.drv, p[DRIVE]), drv1 = s.drv, vol0 = st(s.vol, c.vol, p[VOLUME] * p[VOLUME] * 1.6), vol1 = s.vol, g0 = st(s.gate, c.gate, 1), g1 = s.gate, ig0 = st(s.ig, c.ig, mGain(p[GAIN])), ig1 = s.ig;
    st(s.tone, c.tone, p[TONE]); if (std::fabs(s.tone - lastTone) > 1e-4) { tone.update(s.tone, sr); lastTone = s.tone; }
    st(s.space, c.space, p[SPACE]); const double space = s.space; if (std::fabs(space - lastSpace) > 0.002) { rev.setDecay(1.2 + 16 * space * std::sqrt(space), 0.25 + 0.35 * (1 - space)); lastSpace = space; }
    const bool want = live || p[MONITOR] > 0.5f;
    for (int i = 0; i < n; i++) { float l = 0, r = 0; if (want && xL) { l = xL[i]; r = xR[i]; } const float g = float(ig0 + (ig1 - ig0) * (i + 1) * inv); inL[i] = l * g; inR[i] = r * g; inPk = std::max(inPk, std::max(std::fabs(inL[i]), std::fabs(inR[i]))); }
    if (live && !frozen) { for (int i = 0; i < n; i++) write(inL[i], inR[i]); filled = std::min(CAP, filled + n); }
    if (live) { wrapLen = CAP; off = 0; } else { wrapLen = bufLen; off = bufOff; }
    const bool have = live ? filled > SUB * 16 : wrapLen >= 512; double rs0 = std::min(p[RS], p[RE]), re0 = std::max(p[RS], p[RE]); if (re0 - rs0 < 0.002) re0 = std::min(1.0, rs0 + 0.002); const double phv = p[POSITION];
    if (!live) { const double Lw = std::max(1, wrapLen), regS = rs0 * Lw, regLen = std::max(1.0, (re0 - rs0) * Lw), lenF = std::max(std::min(regLen, 64.0), std::min(regLen, mLen(p[LENGTH], regLen / bufRate) * bufRate));
      winS = regS + phv * (regLen - lenF); winL = lenF; if (!frozen && have) { scanOff += mScan(p[SCAN]) * n * (bufRate / sr) / lenF; scanOff -= std::floor(scanOff); } phF = winS + scanOff * lenF; ph = phF / Lw; }
    else { const double ws = liveWin() / sr; winFrac = std::min(1.0, mLen(p[LENGTH], ws) / ws); winX0 = phv * (1 - winFrac); ph = winX0 + winFrac * 0.5; }
    if (live) { std::memcpy(dL, inL, n * sizeof(float)); std::memcpy(dR, inR, n * sizeof(float)); dispTape = 1; }
    else if (have) { const int Lw = wrapLen; const double ws = winS, wl = winL, rate = (bufRate / sr) * (p[REVERSE] > 0.5f ? -1 : 1); auto wrapB = [&](double x) { x = std::fmod(x, double(Lw)); return x < 0 ? x + Lw : x; };
      if (lastWinS < 0) tapeRel = 0; else if (std::fabs(ws - lastWinS) > 32 || std::fabs(wl - lastWinL) > 32) { tapeOld = tapeAbs; tapeX = 0; tapeRel = std::fmod(tapeRel, wl); } lastWinS = ws; lastWinL = wl;
      for (int i = 0; i < n; i++) { const double ab = ws + tapeRel; read(wrapB(ab)); double l = rl, r = rrd; if (tapeX < 1) { read(wrapB(tapeOld)); l = rl + (l - rl) * tapeX; r = rrd + (r - rrd) * tapeX; tapeX = std::min(1.0, tapeX + 1.0 / 256); tapeOld += rate; }
        dL[i] = float(l); dR[i] = float(r); tapeAbs = ab; tapeRel += rate; if (tapeRel >= wl || tapeRel < 0) { tapeOld = ab + rate; tapeX = 0; tapeRel = tapeRel >= wl ? tapeRel - wl : tapeRel + wl; } }
      dispTape = wrapB(tapeAbs) / Lw; }
    else { std::memset(dL, 0, sizeof dL); std::memset(dR, 0, sizeof dR); }
    if (!live && p[MONITOR] > 0.5f) for (int i = 0; i < n; i++) { dL[i] += inL[i]; dR[i] += inR[i]; }
    std::memset(wL, 0, sizeof wL); std::memset(wR, 0, sizeof wR);
    voices[0].gate = p[PLAY] > 0.5f; voices[0].ratio = 1; voices[0].vel = 1; const double subR = sr / std::max(1, n), att = 1 - std::exp(-1 / (0.02 * subR)), rel = 1 - std::exp(-1 / (0.35 * subR)), interval = sr / rate(); int av = 0;
    for (int vi = 0; vi < NV; vi++) { Voice& v = voices[vi]; v.env += ((v.gate ? v.vel : 0) - v.env) * (v.gate ? att : rel); if (!v.gate && v.env < 0.0005) { v.env = 0; v.cd = 0; continue; } av++; if (!have) continue;
      while (v.cd < n) { spawn(vi, std::max(0, int(v.cd))); v.cd += std::max(1.0, sync ? interval : interval * (1 + (rnd() * 2 - 1) * 0.95 * p[RANDOM])); } v.cd -= n; }
    activeVoices = av; int ag = 0;
    if (have) { const int wl = wrapLen; for (auto& g : grains) { if (!g.on) continue; ag++; const float aL = g.amp * g.gL, aR = g.amp * g.gR;
        for (int i = g.start; i < n; i++) { const float e = genv(g, g.age); read(g.pos); wL[i] += float(rl) * e * aL; wR[i] += float(rrd) * e * aR; g.pos += g.inc; if (g.pos >= wl) g.pos -= wl; else if (g.pos < 0) g.pos += wl; if (++g.age >= g.len) { g.on = false; break; } }
        g.start = 0; } }
    else for (auto& g : grains) g.on = false;
    activeGrains = ag;
    for (int i = 0; i < n; i++) { const double t = (i + 1) * inv, mx = mix0 + (mix1 - mix0) * t, dg = std::cos(mx * 1.5707963267948966), wg = std::sin(mx * 1.5707963267948966); double l = dL[i] * dg + wL[i] * wg, r = dR[i] * dg + wR[i] * wg;
      const double dv = drv0 + (drv1 - drv0) * t; if (dv > 0.001) { const double k = 1 + 24 * dv * dv; l = l + dv * (tanhF(float(l * k)) * 0.8 - l); r = r + dv * (tanhF(float(r * k)) * 0.8 - r); }
      tone.f[0].tick(l); l = tone.f[0].lp; tone.f[1].tick(r); r = tone.f[1].lp; tone.f[2].tick(l); l = tone.f[2].hp; tone.f[3].tick(r); r = tone.f[3].hp;
      rev.process(l, r); l = l * (1 - 0.4 * space) + rev.outL * space * 1.3; r = r * (1 - 0.4 * space) + rev.outR * space * 1.3; const double g = (vol0 + (vol1 - vol0) * t) * (g0 + (g1 - g0) * t) * (1 - duck * duckEnv); l *= g; r *= g;
      double y = l - dcLx + 0.9975 * dcLy; dcLx = l; dcLy = y; l = clip(float(y)); y = r - dcRx + 0.9975 * dcRy; dcRx = r; dcRy = y; r = clip(float(y));
      if (!std::isfinite(l) || !std::isfinite(r)) { l = r = 0; dcLx = dcLy = dcRx = dcRy = 0; for (auto& f : tone.f) f.i1 = f.i2 = 0; }
      oL[i] = float(l); oR[i] = float(r); outPk = std::max(outPk, float(std::max(std::fabs(l), std::fabs(r)))); }
  }
  // what the screen needs: the shape of the tape in `bins` pieces, 0..1
  void peaks(float* out, int bins) const { int start, len; if (mode == 1) { len = liveWin(); start = (wh - len) & MASK; } else { start = bufOff; len = bufLen; } if (len <= 0) { for (int b = 0; b < bins; b++) out[b] = 0; return; }
    for (int b = 0; b < bins; b++) { const long a = start + (long)len * b / bins; long e = start + (long)len * (b + 1) / bins; if (e <= a) e = a + 1; float pk = 0; for (long ch = a >> CSH; ch <= (e - 1) >> CSH; ch++) pk = std::max(pk, peak[ch & (NCH - 1)]); out[b] = pk; } }
  // where grain g sits along the tape, 0..1 (or -1 when it is not sounding)
  double grainX(const Grain& g) const { if (!g.on) return -1; if (mode == 1) { const int len = liveWin(); double d = std::fmod(double(wh) - g.pos + CAP, double(CAP)); return 1 - std::min(1.0, d / len); } return wrapLen > 0 ? g.pos / wrapLen : -1; }
};
}
