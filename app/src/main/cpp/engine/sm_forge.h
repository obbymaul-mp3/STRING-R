// The forge: Crystallise from Nice Crystal 333, carried over.
// It reads the key of a sample, builds one to three layers of the grain engine (sm_crystal.h) with their own sequences of parameter jumps,
// all locked to the chosen key and tempo, renders them off line and gives back a loop that joins its own beginning without a seam.
#pragma once
#include "sm_crystal.h"
#include <functional>
#include <string>

namespace sm {
struct ForgeSet {   // what the player has chosen at the forge
  int bars = 2, depth = 1, own = 0, third = 3, gate = 0; uint32_t seed = 1;
  float cut = 0, size = 0, gatk = 0, gbody = 0, space = 1, drive = 1, bass = 0, sub = 0, punch = 0;   // the sculpt dials
  // one bar of the loop can be given its own settings, which win over whatever the forge rolled for it.
  // 0 grains, 1 grain size, 2 pitch (semitones), 3 filter, 4 space, 5 drive, 6 reverse, 7 freeze, 8 level. barM has a bit for each one that is set.
  enum { BARK = 9 }; uint32_t barM[8] = {0, 0, 0, 0, 0, 0, 0, 0}; float barV[8][BARK] = {{0}};
};
struct Forge {
  typedef Crystal C;
  struct Rng { uint32_t s; double operator()() { s += 0x6D2B79F5u; uint32_t t = s; t = (t ^ (t >> 15)) * (1u | t); t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t; return ((t ^ (t >> 14)) >> 0) / 4294967296.0; } };
  static double cl(double x, double a, double b) { return x < a ? a : x > b ? b : x; }
  static float vSize(double s) { return float(cl(std::log(std::max(0.004, s) / 0.004) / std::log(500.0), 0, 1)); }
  static float vDens(double g) { return float(cl(std::log(std::max(0.5, g) / 0.5) / std::log(240.0), 0, 1)); }
  static float vPitch(double st) { return float(cl(0.5 + cl(st, -24, 24) / 48, 0, 1)); }
  static float vVol(double x) { return float(std::sqrt(std::max(0.0, x) / 1.6)); }
  static float vScan(double sp) { if (std::fabs(sp) < 1e-3) return 0.5f; const double xp = (sp < 0 ? -1 : 1) * std::sqrt(std::min(2.0, std::fabs(sp)) / 2); return float(0.5 + (xp < 0 ? -1 : 1) * (std::fabs(xp) * 0.96 + 0.04) / 2); }
  static float lenInv(double sec, double maxSec) { return float(cl(std::log(std::max(sec, 0.01) / 0.01) / std::log(std::max(maxSec, 0.0101) / 0.01), 0, 1)); }

  // ---- the key of a sample: 0..11 major, 12..23 minor, or -1
  static void fft(std::vector<float>& re, std::vector<float>& im) { const int n = int(re.size()); for (int i = 1, j = 0; i < n; i++) { int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
    for (int len = 2; len <= n; len <<= 1) { const double ang = -6.283185307179586 / len, wr = std::cos(ang), wi = std::sin(ang); for (int i = 0; i < n; i += len) { double cr = 1, ci = 0; for (int j = 0; j < len / 2; j++) { const int a = i + j, b = a + len / 2; const double vr = re[b] * cr - im[b] * ci, vi = re[b] * ci + im[b] * cr;
          re[b] = float(re[a] - vr); im[b] = float(im[a] - vi); re[a] += float(vr); im[a] += float(vi); const double t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } } }
  // how strongly each of the twelve notes sounds in a piece of audio (the loudest partials of up to 32 windows, folded into one octave)
  static bool chromaOf(const std::vector<float>& mono, double sr, double* chroma) {
    const int N = sr > 30000 ? 16384 : 8192, n = int(mono.size()); for (int i = 0; i < 12; i++) chroma[i] = 0; if (n < N / 2) return false; std::vector<float> win(N), re(N), im(N), mag(N / 2); double tot = 0; for (int i = 0; i < N; i++) win[i] = float(0.5 - 0.5 * std::cos(6.283185307179586 * i / (N - 1)));
    const int span = std::max(0, n - N), frames = std::min(32, std::max(1, span / (N / 2) + 1)); const double binHz = sr / N; const int kLo = std::max(2, int(38 / binHz)), kHi = std::min(N / 2 - 2, int(4200 / binHz));
    for (int f = 0; f < frames; f++) { const int off = frames > 1 ? int(double(span) * f / (frames - 1)) : 0; double en = 0; for (int i = 0; i < N; i++) { const float s = off + i < n ? mono[off + i] : 0; re[i] = s * win[i]; im[i] = 0; en += s * s; } if (en < 1e-6 * N) continue; fft(re, im); float mx = 0;
      for (int k = 0; k < N / 2; k++) { mag[k] = std::hypot(re[k], im[k]); mx = std::max(mx, mag[k]); } double fc[12] = {0}, sum = 0;
      for (int k = kLo; k <= kHi; k++) { const double m = mag[k]; if (m < 0.03 * mx || m <= mag[k - 1] || m < mag[k + 1]) continue; const double a = mag[k - 1], c = mag[k + 1], den = a - 2 * m + c, d = den != 0 ? 0.5 * (a - c) / den : 0, hz = (k + d) * binHz; const int pc = ((int(std::lround(69 + 12 * std::log2(hz / 440))) % 12) + 12) % 12; fc[pc] += std::sqrt(m); }
      for (double v : fc) sum += v; if (sum <= 0) continue; const double w = std::sqrt(en / N); for (int i = 0; i < 12; i++) chroma[i] += fc[i] / sum * w; tot += w; }
    if (tot <= 0) return false; for (int i = 0; i < 12; i++) chroma[i] /= tot; return true; }
  static int detectKey(const std::vector<float>& mono, double sr, double& conf) { static const double MAJ[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88}, MIN[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};
    conf = 0; double chroma[12]; if (!chromaOf(mono, sr, chroma)) return -1; double best = -2; int key = -1;
    for (int k = 0; k < 24; k++) { const double* prof = k < 12 ? MAJ : MIN; double mx = 0, my = 0, x[12]; for (int i = 0; i < 12; i++) { x[i] = prof[((i - k % 12) + 12) % 12]; mx += chroma[i]; my += x[i]; } mx /= 12; my /= 12; double sxy = 0, sxx = 0, syy = 0; for (int i = 0; i < 12; i++) { const double a = chroma[i] - mx, b = x[i] - my; sxy += a * b; sxx += a * a; syy += b * b; }
      const double r = sxx > 0 && syy > 0 ? sxy / std::sqrt(sxx * syy) : 0; if (r > best) { best = r; key = k; } }
    conf = best; return key; }

  // ---- a layer: where it starts, how it moves, and its sequence of jumps
  struct Lock { float v[C::COUNT]; uint32_t m = 0; int hold = 1; void set(int k, double x) { v[k] = float(x); m |= 1u << k; } void put(float* p) const { for (int k = 0; k < C::COUNT; k++) if (m & (1u << k)) p[k] = v[k]; } void add(const Lock& o) { for (int k = 0; k < C::COUNT; k++) if (o.m & (1u << k)) set(k, o.v[k]); } };
  struct Ev { double at, len; int note; float vel; };
  enum { GLACIER, SHARDS, FROST_PULSE, SNOWFALL, BLACK_ICE, PRISM };
  struct Layer { int kind = 0; float gain = 1; bool play = true; float p[C::COUNT]; std::vector<Ev> notes; double base = 0, sweep = 0, ph = 0, poss[8] = {0}; bool pat[16] = {false}; int every = 1;
    std::vector<Lock> scenes, steps; int sceneLen = 1, spb = 4, patSteps = 16; Lock fill[8]; std::vector<int> reverseBars; int freezeBar = -1; };
  struct Ctx { double shift = 0, bps = 2, beat = 0.5, sampleSec = 1, LB = 8; int depth = 1, root = 0, third = 3; std::vector<float> w; double tot = 0;
    double pos(Rng& r) const { double x = r() * tot; const int n = int(w.size()); for (int i = 0; i < n; i++) { x -= w[i]; if (x <= 0) return std::min(0.98, (i + r()) / n); } return r(); }
    float len(double beats) const { return lenInv(std::min(sampleSec, beats * beat), sampleSec); } float lenSec(double sec) const { return lenInv(std::min(sampleSec, sec), sampleSec); }
    double keyFreq(Rng& r, double lo, double hi) const { const int deg[4] = {0, 0, third, 7}; double f = 440 * std::pow(2.0, (root + deg[int(r() * 4) & 3] - 69) / 12.0); while (f > hi) f /= 2; while (f < lo) f *= 2; return f; }
    double tunedPeriod(Rng& r, double sr) const { const double f = keyFreq(r, 55, 220); return std::max(64 / sr, (1 + int(r() * 3)) / f); } };
  static void euclid(bool* out, int k, int n, int rot) { bool t[32]; for (int i = 0; i < n; i++) t[i] = ((i * k) % n) < k; for (int i = 0; i < n; i++) out[i] = t[(i + rot) % n]; }
  template <class T, size_t N> static T pk(Rng& r, const T (&a)[N]) { return a[std::min(N - 1, size_t(r() * N))]; }
  static float rTone(Rng& r) { const double u = r(); return float(u < 0.42 ? 0.08 + r() * 0.32 : u < 0.72 ? 0.42 + r() * 0.16 : 0.6 + r() * 0.28); }
  static float rScan(Rng& r, bool rhythmic) { static const double A[7] = {1, 1, -1, 2, 0.5, -2, 0}, B[10] = {0, 0.05, -0.05, 0.15, -0.15, 0.5, -0.5, 1, -1, 2}; return vScan(rhythmic ? pk(r, A) : pk(r, B)); }
  static bool rhythmic(int k) { return k == SHARDS || k == FROST_PULSE || k == BLACK_ICE; }

  static Layer arch(int kind, Rng& r, const Ctx& c) { Layer ly; ly.kind = kind; C::defaults(ly.p); float* p = ly.p; p[C::VOLUME] = vVol(1); p[C::MIX] = 1; const double LB = c.LB; static const double S012[4] = {0, 0, -12, 12};
    if (kind == GLACIER) { static const double L48[2] = {4, 8}; ly.base = c.pos(r); ly.sweep = 0.06 + 0.04 * c.depth * r(); ly.ph = r() * 6.283; ly.gain = 0.9f;
      p[C::SIZE] = vSize(0.6 + r() * 1.0); p[C::DENSITY] = vDens(12 + r() * 18); p[C::RANDOM] = float(0.18 + r() * 0.2 + 0.02 * c.depth); p[C::SPREAD] = float(0.8 + r() * 0.2); p[C::TONE] = float(0.3 + r() * 0.14); p[C::SPACE] = float(0.75 + r() * 0.2); p[C::DRIVE] = float(r() * 0.06); p[C::SCAN] = float(0.52 + r() * 0.04);
      p[C::PITCH] = vPitch(c.shift + pk(r, S012)); p[C::LENGTH] = c.len(std::min(LB, pk(r, L48))); p[C::ATTACK] = float(0.5 + r() * 0.3); p[C::SUSTAIN] = float(r() * 0.3); p[C::POSITION] = float(ly.base); }
    else if (kind == SHARDS) { static const int SUBS[4] = {4, 4, 3, 2}, KS[4] = {5, 7, 9, 11}; static const double PT[3] = {0, 0, 12}, LN[2] = {0.5, 1}; const int sub = pk(r, SUBS); euclid(ly.pat, pk(r, KS), 16, int(r() * 16)); for (int i = 0; i < 4; i++) ly.poss[i] = c.pos(r); ly.gain = 0.62f;
      p[C::SIZE] = vSize(0.04 + r() * 0.11); p[C::DENSITY] = vDens(c.bps * sub); p[C::RANDOM] = 0.01f * c.depth; p[C::SPREAD] = float(0.3 + r() * 0.6); p[C::TONE] = float(0.5 + r() * 0.2); p[C::SPACE] = float(0.2 + r() * 0.25); p[C::DRIVE] = float(0.1 + r() * 0.3); p[C::SCAN] = 0.859f;
      p[C::PITCH] = vPitch(c.shift + pk(r, PT)); p[C::LENGTH] = c.len(pk(r, LN)); p[C::ATTACK] = float(0.03 + r() * 0.12); p[C::SUSTAIN] = float(0.3 + r() * 0.4); p[C::POSITION] = float(ly.poss[0]); }
    else if (kind == FROST_PULSE) { static const int EV[3] = {1, 1, 2}, KS[3] = {3, 5, 6}; static const double PT[3] = {0, 0, -12}, LN[3] = {0.25, 0.5, 1}; ly.every = pk(r, EV); for (int i = 0; i < 8; i++) ly.poss[i] = c.pos(r); euclid(ly.pat, pk(r, KS), 8, int(r() * 8)); ly.gain = 0.75f;
      p[C::SIZE] = vSize(0.08 + r() * 0.2); p[C::DENSITY] = vDens(c.bps * 2); p[C::RANDOM] = 0.05f; p[C::SPREAD] = 0.4f; p[C::MIX] = float(0.25 + r() * 0.25); p[C::TONE] = float(0.45 + r() * 0.15); p[C::SPACE] = float(0.25 + r() * 0.2); p[C::DRIVE] = float(0.15 + r() * 0.25); p[C::SCAN] = 0.859f;
      p[C::PITCH] = vPitch(c.shift + pk(r, PT)); p[C::LENGTH] = c.len(pk(r, LN)); p[C::ATTACK] = 0.1f; p[C::SUSTAIN] = 0.6f; p[C::POSITION] = float(ly.poss[0]); }
    else if (kind == SNOWFALL) { static const int SET[5] = {72, 84, 96, 84, 72}; const double pr = 0.14 + r() * 0.18; for (int s = 0; s < int(LB * 4); s++) if (r() < pr) ly.notes.push_back({s / 4.0, 0.12 + r() * 0.3, pk(r, SET), float(0.4 + r() * 0.5)}); ly.gain = 0.42f; ly.play = false;
      p[C::SIZE] = vSize(0.03 + r() * 0.09); p[C::DENSITY] = vDens(40 + r() * 40); p[C::RANDOM] = 0.3f; p[C::SPREAD] = 1; p[C::TONE] = float(0.55 + r() * 0.1); p[C::SPACE] = float(0.85 + r() * 0.15); p[C::DRIVE] = 0; p[C::SCAN] = 0.5f; p[C::PITCH] = vPitch(c.shift); p[C::LENGTH] = c.len(1); p[C::ATTACK] = 0.05f; p[C::SUSTAIN] = 0.2f; p[C::POSITION] = float(c.pos(r)); }
    else if (kind == BLACK_ICE) { static const double PT[2] = {-12, -24}, LN[2] = {2, 4}; ly.gain = 0.55f;
      p[C::SIZE] = vSize(0.3 + r() * 0.5); p[C::DENSITY] = vDens(8 + r() * 8); p[C::RANDOM] = 0.1f; p[C::SPREAD] = 0.15f; p[C::TONE] = float(0.15 + r() * 0.13); p[C::SPACE] = float(0.25 + r() * 0.15); p[C::DRIVE] = float(0.3 + r() * 0.3); p[C::SCAN] = 0.51f;
      p[C::PITCH] = vPitch(c.shift + pk(r, PT)); p[C::LENGTH] = c.len(std::min(LB, pk(r, LN))); p[C::ATTACK] = 0.4f; p[C::SUSTAIN] = 0.4f; p[C::POSITION] = float(c.pos(r)); }
    else { static const int ARP[5][6] = {{0, 12, 24, 12, 99, 99}, {0, 12, 0, 24, 99, 99}, {12, 0, 12, 24, 0, 12}, {0, 24, 12, 24, 99, 99}, {-12, 0, 12, 0, 99, 99}}; static const double ST[3] = {0.5, 0.25, 0.25}; const int* arp = ARP[std::min(4, int(r() * 5))]; int an = 0; while (an < 6 && arp[an] != 99) an++; const double step = pk(r, ST);
      for (int i = 0; i * step < LB; i++) ly.notes.push_back({i * step, step * 0.85, 60 + arp[i % an], 0.7f}); ly.gain = 0.5f; ly.play = false;
      p[C::SIZE] = vSize(0.08 + r() * 0.17); p[C::DENSITY] = vDens(30 + r() * 30); p[C::RANDOM] = 0.08f; p[C::SPREAD] = 0.9f; p[C::TONE] = float(0.45 + r() * 0.15); p[C::SPACE] = float(0.5 + r() * 0.25); p[C::DRIVE] = 0.05f; p[C::SCAN] = 0.53f; p[C::PITCH] = vPitch(c.shift); p[C::LENGTH] = c.len(1); p[C::ATTACK] = 0.2f; p[C::SUSTAIN] = 0.5f; p[C::POSITION] = float(c.pos(r)); }
    return ly; }
  // how a layer moves with the beat (b = beats into the loop)
  static void automate(const Layer& ly, double b, double LB, float* cur) { switch (ly.kind) {
      case GLACIER: cur[C::POSITION] = float(cl(ly.base + ly.sweep * std::sin(6.283 * b / LB + ly.ph), 0, 1)); cur[C::TONE] = float(std::min(0.95, ly.p[C::TONE] + 0.1 * (0.5 - 0.5 * std::cos(6.283 * b / LB)))); break;
      case SHARDS: cur[C::POSITION] = float(ly.poss[int(b / 4) % 4]); cur[C::VOLUME] = vVol(ly.pat[int(b * 4) % 16] ? 1 : 0.22); break;
      case FROST_PULSE: cur[C::POSITION] = float(ly.poss[int(b / ly.every) % 8]); cur[C::VOLUME] = vVol(ly.pat[int(b * 2) % 8] ? 1 : 0.3); break;
      case BLACK_ICE: cur[C::VOLUME] = vVol(0.25 + 0.75 * std::sqrt(b - std::floor(b))); break; default: break; } }
  // every loop gets its own filter, space, scan, drive, width and grain shape
  static void broaden(Layer& ly, Rng& r, int depth) { float* p = ly.p; p[C::TONE] = rTone(r); p[C::SPACE] = float(0.05 + r() * 0.95); p[C::SCAN] = rScan(r, ly.kind == FROST_PULSE); p[C::DRIVE] = float(r() < 0.5 ? r() * 0.2 : 0.2 + r() * 0.6); p[C::SPREAD] = float(r());
    p[C::ATTACK] = float(r() < 0.5 ? 0.02 + r() * 0.2 : 0.3 + r() * 0.6); p[C::SUSTAIN] = float(r() * 0.85); if (!rhythmic(ly.kind)) p[C::RANDOM] = float(std::min(0.9, p[C::RANDOM] + r() * 0.3 + 0.03 * depth)); }
  // one jump from the vocabulary: a filter flick, a reverb throw, a reverse, an octave flip, a micro-loop tuned to the key, a hole...
  static Lock word(Layer& ly, Rng& r, const Ctx& c, double sr) { static const double KEYSAFE[9] = {0, 0, 0, 12, -12, 12, -12, 24, -24}; Lock o; switch (int(r() * 16)) {
      case 0: o.set(C::TONE, rTone(r)); break; case 1: o.set(C::SPACE, r() < 0.5 ? 0.9 + r() * 0.1 : r() * 0.15); break; case 2: o.set(C::SCAN, rScan(r, true)); break; case 3: o.set(C::REVERSE, 1); break;
      case 4: o.set(C::PITCH, vPitch(c.shift + pk(r, KEYSAFE))); break; case 5: o.set(C::POSITION, c.pos(r)); break;
      case 6: o.set(C::LENGTH, c.lenSec(c.tunedPeriod(r, sr))); o.set(C::SCAN, vScan(1)); o.set(C::MIX, 0.2); break;
      case 7: o.set(C::SIZE, vSize(0.008 + r() * 0.03)); o.set(C::DENSITY, vDens(c.keyFreq(r, 30, 120))); break; case 8: o.set(C::SIZE, vSize(0.5 + r() * 1.2)); break;
      case 9: o.set(C::DRIVE, 0.7 + r() * 0.3); o.set(C::TONE, 0.62 + r() * 0.25); break; case 10: o.set(C::FREEZE, 1); break; case 11: o.set(C::SPREAD, r() < 0.5 ? 0 : 1); o.set(C::ATTACK, 0.02); o.set(C::SUSTAIN, 0.9); break;
      case 12: case 13: o.set(C::VOLUME, vVol(0.03)); break; default: o.set(C::TONE, rTone(r)); o.set(C::SPACE, r()); break; } (void)ly; return o; }
  static void sequence(Layer& ly, Rng& r, const Ctx& c, double sr) { static const int SL[3] = {2, 4, 4}, SPR[5] = {4, 4, 4, 3, 8}, SPA[4] = {4, 4, 2, 3}, PB[4] = {4, 8, 8, 16}; const bool rh = rhythmic(ly.kind); ly.sceneLen = pk(r, SL); ly.scenes.assign(ly.sceneLen, Lock());
    for (int i = 1; i < ly.sceneLen; i++) { Lock& s = ly.scenes[i]; if (r() < 0.8) s.set(C::TONE, rTone(r)); if (r() < 0.7) s.set(C::SPACE, 0.05 + r() * 0.95); if (r() < 0.7) s.set(C::SCAN, rScan(r, ly.kind == FROST_PULSE)); if (r() < 0.4) s.set(C::DRIVE, r() * 0.8); if (r() < 0.4) s.set(C::SIZE, cl(ly.p[C::SIZE] + (r() - 0.5) * 0.4, 0, 1)); }
    ly.spb = rh ? pk(r, SPR) : pk(r, SPA); ly.patSteps = pk(r, PB) * ly.spb; ly.steps.assign(ly.patSteps, Lock()); const double pLock = std::min(0.8, 0.34 + 0.07 * c.depth);
    for (int st = 0; st < ly.patSteps; st++) { if (r() > pLock) continue; Lock o; const int n = 1 + int(r() * std::min(3.0, 1 + c.depth / 2.0)); for (int k = 0; k < n; k++) o.add(word(ly, r, c, sr)); o.hold = r() < 0.25 ? 2 : 1; ly.steps[st] = o; }
    for (int i = 0; i < 8; i++) { ly.fill[i] = Lock(); if (r() < 0.6) { ly.fill[i].add(word(ly, r, c, sr)); ly.fill[i].add(word(ly, r, c, sr)); } } }

  struct Biquad { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z[8] = {0};
    Biquad& set(int type, double f, double q, double db, double sr) { const double A = std::pow(10.0, db / 40), w = 6.283185307179586 * std::min(f, sr * 0.45) / sr, c = std::cos(w), s = std::sin(w), al = s / (2 * q); double B0, B1, B2, a0, A1, A2;
      if (type == 0) { B0 = (1 + c) / 2; B1 = -(1 + c); B2 = B0; a0 = 1 + al; A1 = -2 * c; A2 = 1 - al; } else if (type == 1) { B0 = (1 - c) / 2; B1 = 1 - c; B2 = B0; a0 = 1 + al; A1 = -2 * c; A2 = 1 - al; }
      else if (type == 2) { B0 = 1 + al * A; B1 = -2 * c; B2 = 1 - al * A; a0 = 1 + al / A; A1 = -2 * c; A2 = 1 - al / A; } else { const double sq = 2 * std::sqrt(A) * al; B0 = A * ((A + 1) - (A - 1) * c + sq); B1 = 2 * A * ((A - 1) - (A + 1) * c); B2 = A * ((A + 1) - (A - 1) * c - sq); a0 = (A + 1) + (A - 1) * c + sq; A1 = -2 * ((A - 1) + (A + 1) * c); A2 = (A + 1) + (A - 1) * c - sq; }
      b0 = B0 / a0; b1 = B1 / a0; b2 = B2 / a0; a1 = A1 / a0; a2 = A2 / a0; return *this; }
    double tick(double x, int ch) { double* q = z + ch * 4; const double y = b0 * x + b1 * q[0] + b2 * q[1] - a1 * q[2] - a2 * q[3]; q[1] = q[0]; q[0] = x; q[3] = q[2]; q[2] = y; return y; } };

  // src: the sample (any rate). Out: `bars` bars at `bpm`, at rate sr. root 0..11 and set.third (3 minor, 4 major) are the key to land in.
  static bool run(const std::vector<float>& sL, const std::vector<float>& sR, double rate, double sr, double bpm, int root, const ForgeSet& set, std::vector<float>& outL, std::vector<float>& outR, std::string* what = nullptr) {
    const int nS = std::min<int>(int(sL.size()), C::CAP - 1); if (nS < 256 || rate < 1000) return false; const int bars = set.bars >= 8 ? 8 : set.bars >= 4 ? 4 : set.bars >= 2 ? 2 : 1, depth = std::max(1, std::min(6, set.depth));
    const double beat = 60 / bpm, LB = bars * 4.0; const int loopFrames = int(std::lround(LB * beat * sr)), xf = int(std::lround(0.04 * sr)), total = 2 * loopFrames + xf; if (loopFrames < 2048) return false;
    // which way to move the sample so that its scale is the song's
    double shift = 0; if (!set.own) { std::vector<float> mono(std::min(nS, int(rate * 60))); for (size_t i = 0; i < mono.size(); i++) mono[i] = 0.5f * (sL[i] + sR[i]); double conf = 0; const int k = detectKey(mono, rate, conf);
      if (k >= 0 && conf >= 0.5) { const int tm = set.third == 3 ? (root + 3) % 12 : root, sm0 = k >= 12 ? (k % 12 + 3) % 12 : k; int d = ((tm - sm0) % 12 + 12) % 12; if (d > 6) d -= 12; shift = d; } }
    Ctx c; c.shift = shift; c.depth = depth; c.bps = bpm / 60; c.beat = beat; c.sampleSec = nS / rate; c.LB = LB; c.root = root; c.third = set.third == 4 ? 4 : 3;
    { const int win = std::max(1, int(rate * 0.25)), n = std::max(1, nS / win); c.w.assign(n, 0); for (int i = 0; i < n; i++) { double s = 0; for (int j = i * win; j < std::min(nS, (i + 1) * win); j += 8) s += sL[j] * sL[j]; c.w[i] = float(std::sqrt(s) + 1e-6); c.tot += c.w[i]; } }
    Rng r{set.seed * 2654435761u + 12345u}; static const int FIRST[8] = {SHARDS, FROST_PULSE, SHARDS, FROST_PULSE, BLACK_ICE, PRISM, GLACIER, SNOWFALL}; std::vector<int> kinds{pk(r, FIRST)}; auto has = [&](int k) { return std::find(kinds.begin(), kinds.end(), k) != kinds.end(); };
    if (depth >= 2) { const bool amb = !rhythmic(kinds[0]); static const int AMB[3] = {GLACIER, SNOWFALL, PRISM}, RHY[3] = {SHARDS, FROST_PULSE, BLACK_ICE}; kinds.push_back(amb ? pk(r, RHY) : pk(r, AMB)); }
    if (depth >= 4) { static const int EX[4] = {SNOWFALL, BLACK_ICE, PRISM, GLACIER}; for (int tries = 0; tries < 12; tries++) { const int k = pk(r, EX); if (!has(k)) { kinds.push_back(k); break; } } }
    std::vector<Layer> layers; for (int k : kinds) { Layer ly = arch(k, r, c); broaden(ly, r, depth); sequence(ly, r, c, sr); layers.push_back(std::move(ly)); }
    if (depth >= 3 && bars >= 2) { Layer& Ly = layers[int(r() * layers.size()) % layers.size()]; for (int b : {bars / 2 - 1, bars - 1}) if (r() < 0.7) Ly.reverseBars.push_back(b); }
    if (depth >= 5 && bars >= 4) { Layer& Ly = layers[int(r() * layers.size()) % layers.size()]; Ly.freezeBar = bars - 1 - int(r() * 3); }
    if (what) { static const char* NM[6] = {"GLACIER", "SHARDS", "FROST PULSE", "SNOWFALL", "BLACK ICE", "PRISM"}; what->clear(); for (size_t i = 0; i < kinds.size(); i++) { if (i) *what += " + "; *what += NM[kinds[i]]; } }
    std::vector<float> mixL(loopFrames, 0.f), mixR(loopFrames, 0.f), stL(total), stR(total), gL(loopFrames), gR(loopFrames); Crystal* e = new Crystal();
    for (size_t li = 0; li < layers.size(); li++) { const Layer& ly = layers[li]; e->init(sr); e->load(sL.data(), sR.data(), nS, rate); e->keyLock = true; e->rs = (set.seed ^ 0x5bd1e995u) + uint32_t(li) * 7919u + 1u; std::memcpy(e->p, ly.p, sizeof ly.p); e->p[C::PLAY] = ly.play ? 1 : 0; float bl[32], br[32], cur[C::COUNT];
      for (int pos = 0; pos < total; pos += 32) { const int n = std::min(32, total - pos); const double b0 = pos / sr / beat, b1 = (pos + n) / sr / beat, bl32 = std::fmod(b0, LB); std::memcpy(cur, ly.p, sizeof cur); cur[C::REVERSE] = 0; cur[C::FREEZE] = 0; cur[C::PLAY] = ly.play ? 1 : 0;
        automate(ly, bl32, LB, cur); ly.scenes[int(bl32 / 4) % ly.sceneLen].put(cur); const Lock* lock = nullptr;
        if (bl32 >= LB - 1) lock = &ly.fill[int((bl32 - (LB - 1)) * 8) % 8]; else { const int st = int(bl32 * ly.spb) % ly.patSteps; if (ly.steps[st].m) lock = &ly.steps[st]; else if (st > 0 && ly.steps[st - 1].m && ly.steps[st - 1].hold > 1) lock = &ly.steps[st - 1]; }
        if (lock) lock->put(cur);
        if (set.cut != 0) cur[C::TONE] = float(cl(cur[C::TONE] + set.cut * 0.45, 0.02, 0.98)); if (set.size != 0) cur[C::SIZE] = float(cl(cur[C::SIZE] + set.size * 0.25, 0, 1)); if (set.gatk != 0) cur[C::ATTACK] = float(cl(cur[C::ATTACK] + set.gatk * 0.6, 0.02, 0.98));
        if (set.gbody != 0) cur[C::SUSTAIN] = float(cl(cur[C::SUSTAIN] + set.gbody * 0.6, 0, 1)); if (set.space != 1) cur[C::SPACE] = float(cl(cur[C::SPACE] * set.space, 0, 1)); if (set.drive != 1) cur[C::DRIVE] = float(cl(cur[C::DRIVE] * set.drive, 0, 1));
        for (int b : ly.reverseBars) if (bl32 >= b * 4 + 2 && bl32 < b * 4 + 4) cur[C::REVERSE] = 1; if (ly.freezeBar >= 0 && bl32 >= ly.freezeBar * 4 && bl32 < ly.freezeBar * 4 + 4) cur[C::FREEZE] = 1;
        { const int bi = std::max(0, std::min(7, int(bl32 / 4))); const uint32_t bm = set.barM[bi]; if (bm) { const float* bv = set.barV[bi]; if (bm & 1) cur[C::DENSITY] = bv[0]; if (bm & 2) cur[C::SIZE] = bv[1]; if (bm & 4) cur[C::PITCH] = vPitch(c.shift + std::round(bv[2])); if (bm & 8) cur[C::TONE] = bv[3];
            if (bm & 16) cur[C::SPACE] = bv[4]; if (bm & 32) cur[C::DRIVE] = bv[5]; if (bm & 64) cur[C::REVERSE] = bv[6] > 0.5f ? 1 : 0; if (bm & 128) cur[C::FREEZE] = bv[7] > 0.5f ? 1 : 0; if (bm & 256) cur[C::VOLUME] = vVol(double(cur[C::VOLUME]) * cur[C::VOLUME] * 1.6 * bv[8]); } }
        cur[C::BYPASS] = 0; cur[C::MONITOR] = 0; cur[C::RS] = 0; cur[C::RE] = 1; std::memcpy(e->p, cur, sizeof cur);
        for (const Ev& ev : ly.notes) for (int k = int(b0 / LB); k <= int(b1 / LB); k++) { const double on = k * LB + ev.at, off = on + ev.len; if (on >= b0 && on < b1) e->noteOn(ev.note, ev.vel); if (off >= b0 && off < b1) e->noteOff(ev.note); }
        e->process(bl, br, n, nullptr, nullptr); for (int i = 0; i < n; i++) { stL[pos + i] = bl[i] * ly.gain; stR[pos + i] = br[i] * ly.gain; } }
      // the second pass is the loop (it already holds the first pass's tail); its first 40 ms are blended with the start of the third, so the end runs into the beginning
      for (int i = 0; i < loopFrames; i++) { gL[i] = stL[loopFrames + i]; gR[i] = stR[loopFrames + i]; } for (int i = 0; i < xf; i++) { const double x = double(i) / xf, a = std::cos(x * 1.5707963), cc = std::sin(x * 1.5707963); gL[i] = float(stL[2 * loopFrames + i] * a + gL[i] * cc); gR[i] = float(stR[2 * loopFrames + i] * a + gR[i] * cc); }
      // the gate: cut the layer into notes on a grid (0 = leave it whole)
      if (set.gate <= 0) { for (int i = 0; i < loopFrames; i++) { mixL[i] += gL[i]; mixR[i] += gR[i]; } }
      else { const double stepLen = beat * sr / set.gate, ka = 1 - std::exp(-1 / (0.004 * sr)), kd = 1 - std::exp(-1 / (0.18 * sr * 0.5)); const int warm = std::min(loopFrames, int(stepLen * 2)); double g = 0; bool rising = true; long last = -1;
        for (int j = -warm; j < loopFrames; j++) { const int i = j < 0 ? j + loopFrames : j; const long step = long(i / stepLen); if (step != last) { last = step; rising = true; } if (rising) { g += (1.25 - g) * ka; if (g >= 1) { g = 1; rising = false; } } else g += (0 - g) * kd; if (j >= 0) { mixL[i] += float(gL[i] * g); mixR[i] += float(gR[i] * g); } } } }
    delete e;
    // the master: low end, a sub on the key's root, punch, then level
    { const int N = loopFrames; Biquad shelf, subA, subB; const bool useShelf = std::fabs(set.bass) > 0.05f, useSub = set.sub > 0.001f, usePunch = std::fabs(set.punch) > 0.01f; if (useShelf) shelf.set(3, 110, 0.707, set.bass, sr); subA.set(1, 220, 0.707, 0, sr); subB.set(1, 220, 0.707, 0, sr);
      double subF = 440 * std::pow(2.0, (root - 69) / 12.0); while (subF < 41) subF *= 2; while (subF >= 82) subF /= 2; subF = std::max(1.0, std::round(subF * N / sr)) * sr / N; const double subW = 6.283185307179586 * subF / sr, sa = 1 - std::exp(-1 / (0.004 * sr)), srl = 1 - std::exp(-1 / (0.12 * sr));
      const double fA = 1 - std::exp(-1 / (0.0008 * sr)), fR = 1 - std::exp(-1 / (0.03 * sr)), sA = 1 - std::exp(-1 / (0.025 * sr)), sR2 = 1 - std::exp(-1 / (0.25 * sr)), gS = 1 - std::exp(-1 / (0.002 * sr)); double subEnv = 0, ef = 0, es = 0, pg = 1; const int warm = std::min(N, int(2 * sr));
      if (useShelf || useSub || usePunch) for (int j = -warm; j < N; j++) { const int i = j < 0 ? j + N : j; double l = mixL[i], rr = mixR[i]; if (useShelf) { l = shelf.tick(l, 0); rr = shelf.tick(rr, 1); }
          if (useSub) { const double lo = std::fabs(subB.tick(subA.tick((l + rr) * 0.5, 0), 0)); subEnv += (lo - subEnv) * (lo > subEnv ? sa : srl); const double sv = std::sin(subW * i) * subEnv * set.sub * 2.2; l += sv; rr += sv; }
          if (usePunch) { const double a = std::fabs(l) + std::fabs(rr); ef += (a - ef) * (a > ef ? fA : fR); es += (a - es) * (a > es ? sA : sR2); const double want = cl(std::pow((ef + 1e-5) / (es + 1e-5), set.punch * 1.6), 0.25, 4); pg += (want - pg) * gS; l *= pg; rr *= pg; }
          if (j >= 0) { mixL[i] = float(l); mixR[i] = float(rr); } }
      float peak = 0; for (int i = 0; i < N; i++) { if (!std::isfinite(mixL[i]) || !std::isfinite(mixR[i])) mixL[i] = mixR[i] = 0; peak = std::max(peak, std::max(std::fabs(mixL[i]), std::fabs(mixR[i]))); } const float norm = peak > 1e-4f ? 0.89f / peak : 1; for (int i = 0; i < N; i++) { mixL[i] *= norm; mixR[i] *= norm; } if (peak <= 1e-4f) return false; }
    outL = std::move(mixL); outR = std::move(mixR); return true; }
};
}
