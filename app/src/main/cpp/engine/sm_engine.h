// Stringer Max: the whole workstation. Tracks, their blocks of notes, the song timeline, the mixer, the master, and the text commands that drive it.
#pragma once
#include <array>
#include <cstdio>
#include <map>
#include <mutex>
#include <sstream>
#include "sm_voices.h"
#include "sm_crystal.h"
#include "sm_forge.h"

namespace sm {
constexpr int MAXT = 16, NP = 36, CH = 32, TPS = 24, BAR = 384, MAXBARS = 64, MAXSTEPS = MAXBARS * 16, NM = 16, NPADS = 16;
enum { VOL, PAN, CUT, RES, HPF, DRIVE, CRUSH, SENDA, SENDB, DUCK, EQLO, EQMID, EQHI, TUNE, SHIFT, WIDTH, I0 };
enum { T_DRUM, T_SYNTH, T_SAMPLER, T_MIDI };
enum { M_DTIME, M_DFB, M_DTONE, M_RSIZE, M_RDAMP, M_LOW, M_HIGH, M_GLUE, M_SAT, M_WIDE, M_LOUD, M_VOL };
static const int SCALES[8] = {0xAB5, 0x5AD, 0x5AB, 0x6AD, 0x9AD, 0x4A9, 0x295, 0xFFF};   // major, minor, phrygian, dorian, harmonic minor, minor pentatonic, major pentatonic, chromatic

struct Note { int start, len, pitch; float vel; int ch = 100; };   // ch: the chance, in percent, that the note sounds on any one pass
struct Lane { int param; std::vector<float> v; };
struct Clip { std::vector<Note> notes; std::vector<Lane> lanes; };
// a block is a few bars of notes belonging to one track; a placement puts a block at a bar of the song
struct Block { std::string name = "BLOCK"; int bars = 1; Clip c; int len() const { return bars * BAR; } };
struct Place { int bar, b, row = 0; };   // row: which channel of the song grid it is drawn on (the deck); it does not change the sound

// one channel of the mixer: tuning, drive, crush, filters, EQ, level, pan
struct Strip {
  SVF lpL, lpR, hpL, hpR; Biquad eq[3][2]; float eqv[3] = {-1, -1, -1}; Tuner tun; bool tunOn = false; float crPh = 0, crL = 0, crR = 0, gL = 0, gR = 0; std::atomic<float> peak{0};
  void process(float* l, float* r, int n, const float* P, float sr, float duckEnv, int keyMask, bool skipLP) {
    const float sh = std::round((P[SHIFT] - 0.5f) * 24);
    if (P[TUNE] > 0.01f || sh != 0) { if (!tunOn) { tun.init(sr); tunOn = true; } tun.run(l, r, n, P[TUNE], sh, keyMask); } else tunOn = false;
    if (P[DRIVE] > 0.005f) { const float d = P[DRIVE], g = 1 + d * d * 24, mk = 1 / (1 + d * 1.2f); for (int i = 0; i < n; i++) { l[i] = fastTanh(l[i] * g) * mk; r[i] = fastTanh(r[i] * g) * mk; } }
    if (P[CRUSH] > 0.005f) { const float c = P[CRUSH], step = 1 / (1 + c * c * 40), lv = std::pow(2.f, 15 - c * 12);
      for (int i = 0; i < n; i++) { crPh += step; if (crPh >= 1) { crPh -= 1; crL = std::round(l[i] * lv) / lv; crR = std::round(r[i] * lv) / lv; } l[i] = crL; r[i] = crR; } }
    if (P[HPF] > 0.01f) { hpL.set(cutHz(P[HPF] * 0.78f), 0.75f, sr); hpR.a1 = hpL.a1; hpR.a2 = hpL.a2; hpR.a3 = hpL.a3; hpR.k = hpL.k; for (int i = 0; i < n; i++) { l[i] = hpL.hp(l[i]); r[i] = hpR.hp(r[i]); } }
    if (!skipLP && P[CUT] < 0.995f) { lpL.set(cutHz(P[CUT]), 0.5f + P[RES] * 8, sr); lpR.a1 = lpL.a1; lpR.a2 = lpL.a2; lpR.a3 = lpL.a3; lpR.k = lpL.k; for (int i = 0; i < n; i++) { l[i] = lpL.lp(l[i]); r[i] = lpR.lp(r[i]); } }
    for (int b = 0; b < 3; b++) { const float v = P[EQLO + b];
      if (v != eqv[b]) { eqv[b] = v; const float db = (v - 0.5f) * 24; for (int c = 0; c < 2; c++) { if (b == 0) eq[b][c].lowShelf(180, db, sr); else if (b == 1) eq[b][c].peak(1200, db, 0.9f, sr); else eq[b][c].highShelf(6000, db, sr); } }
      if (std::fabs(v - 0.5f) > 0.01f) for (int i = 0; i < n; i++) { l[i] = eq[b][0].run(l[i]); r[i] = eq[b][1].run(r[i]); } }
    const float vol = P[VOL] * P[VOL] * 1.0f * (1 - P[DUCK] * duckEnv), tl = vol * 1.4142f * std::cos(P[PAN] * PI / 2), tr = vol * 1.4142f * std::sin(P[PAN] * PI / 2); float pk = 0;
    for (int i = 0; i < n; i++) { gL += (tl - gL) * 0.01f; gR += (tr - gR) * 0.01f; l[i] *= gL; r[i] *= gR; pk = std::max(pk, std::max(std::fabs(l[i]), std::fabs(r[i]))); }
    peak.store(std::max(pk, peak.load(std::memory_order_relaxed)), std::memory_order_relaxed);
  }
};

struct Track {
  int type = T_SYNTH, eng = 0, smp = -1, midiCh = 0; std::string name = "TRACK"; bool mute = false, solo = false; int meta[18] = {0}; float P[NP], Pe[NP]; Pad pads[NPADS]; std::vector<Block> blocks; std::vector<Place> pl;
  Strip strip; SynthVoice sv[8]; DrumVoice dv[NPADS]; SampVoice pv[8]; uint32_t order = 0; float lfo = 0, kickEnv = 0, lastHz = 0; int vowelSeq = 0, arpIdx = 0;
  std::unique_ptr<Reverb> rum; SVF rumLp; struct MN { int pitch, left; }; std::vector<MN> mnotes; std::vector<int> held;
  Track() { defaults(); }
  void defaults() { for (int i = 0; i < NP; i++) P[i] = 0; P[VOL] = 0.75f; P[PAN] = 0.5f; P[CUT] = 1; P[RES] = 0.15f; P[EQLO] = P[EQMID] = P[EQHI] = 0.5f; P[SHIFT] = 0.5f; std::memcpy(Pe, P, sizeof P); }
  void silence() { for (auto& v : sv) v.on = false; for (auto& v : dv) v.on = false; for (auto& v : pv) { v.on = false; v.s.reset(); } }
};

struct Engine {
  float sr = 48000; std::mutex mx; std::atomic<bool> offline{false}; std::atomic<int> version{1}, edits{0}, nTa{0}, barsA{1}; std::atomic<float> pk[MAXT + 1];
  std::unique_ptr<Track> trk[MAXT]; int nT = 0; std::string title = "UNTITLED";
  float bpm = 140, swing = 0, M[NM], perf[4] = {0.5f, 0, 0, 0}; int keyRoot = 9, scale = 1, mode = 0, edT = 0, edB = 0, loopA = 0, loopB = 4; double tick = 0; bool playing = false, recOn = false, loopOn = false, metro = false, ended = false, oneShot = false;
  std::map<std::string, int> sel; std::vector<std::shared_ptr<Sample>> smp;
  // live input
  float inP[NP]; Strip inStrip; Crystal cry; bool cryOn = false, cryKeys = true; bool inMon = false;
  ForgeSet fg; int fgIn = -1, fgRes = -1, fgCount = 0; bool fgPlay = false; double fgPos = 0; std::string fgWhat; std::vector<float> recL, recR; size_t recN = 0; std::atomic<bool> recAudio{false}, recArm{false}; double recTick = 0; std::atomic<float> inPeak{0};
  // buses and master
  Delay delay; Reverb reverb; Biquad mLow[2], mHigh[2]; float mEqV[2] = {-9, -9}; Limiter lim; Loudness loud; float glueEnv = 0, duckEnv = 0; SVF pfL, pfR, phL, phR; std::atomic<float> glueGr{0}, outPk[2];
  std::vector<float> pbL, pbR; int pbW = 0; double pbR_ = 0, tapeRate = 1; int stutLen = 0, stutPos = 0, stutStart = 0; bool stutOn = false, halfOn = false, tapeOn = false; float perfMix = 0; int metroLeft = 0; float metroPh = 0, metroHz = 1000;
  // reference track
  int refId = -1; bool refOn = false; double refPos = 0; float refGain = 1;
  // preview (auditioning a file before loading it)
  std::shared_ptr<Sample> pre; double prePos = 0; bool preOn = false;
  // midi out, undo, live recording
  uint32_t mq[512]; std::atomic<int> mqW{0}, mqR{0}; std::vector<std::string> undoS, redoS;
  struct Pend { int t, b, pitch, start; float vel; }; std::vector<Pend> pend;
  // the ring: a scene change waiting for the bar line, which track pushes the others down, and the last bar of live playing (for capture)
  int qA = -1, qB = -1, duckT = -1, ring = 0; uint32_t pass = 0; double clock = 0; struct Heard { int t, b, step, pitch; float vel; double at; }; std::vector<Heard> heard; std::atomic<int> heardN{0}; std::vector<std::array<int, 3>> suppress; std::atomic<float> cpu{0};

  explicit Engine(float rate) : sr(rate) { cry.init(sr); delay.init(sr); reverb.init(sr); lim.init(sr); loud.init(sr); pbL.assign(size_t(sr * 4), 0); pbR = pbL; outPk[0] = 0; outPk[1] = 0; for (auto& x : pk) x = 0; resetProject(); }

  // ---------------------------------------------------------------- the project
  void resetProject() {
    for (auto& t : trk) t.reset(); nT = 0; bpm = 140; swing = 0; keyRoot = 9; scale = 1; mode = 0; edT = edB = 0; loopA = 0; loopB = 4; loopOn = false; tick = 0; playing = false; title = "UNTITLED"; qA = qB = -1; duckT = -1; ring = 0; heard.clear(); heardN = 0; fgIn = fgRes = -1; fgPlay = false; fgWhat.clear(); cryOn = false; cryKeys = true; Crystal::defaults(cry.p); cry.allOff(); cry.sync = cry.keyLock = false; cry.duck = 0;
    const float m[NM] = {0.4f, 0.45f, 0.5f, 0.6f, 0.4f, 0.5f, 0.5f, 0.3f, 0.15f, 0.5f, 0.35f, 0.8f}; for (int i = 0; i < NM; i++) M[i] = i < 12 ? m[i] : 0;
    Track d; std::memcpy(inP, d.P, sizeof inP); inP[SENDB] = 0.15f; pend.clear(); suppress.clear();
  }
  int addTrack(int type) {
    if (nT >= MAXT) return -1; trk[nT].reset(new Track()); Track& T = *trk[nT]; T.type = type; float* P = T.P;
    static const char* nm[4] = {"DRUMS", "SYNTH", "SAMPLER", "FM-1"}; T.name = nm[type & 3];
    if (type == T_DRUM) { const int ty[8] = {D_KICK, D_SNARE, D_CLAP, D_CHAT, D_OHAT, D_TOM, D_RIM, D_CRASH}; for (int i = 0; i < NPADS; i++) { T.pads[i] = Pad(); T.pads[i].type = i < 8 ? ty[i] : int(D_EMPTY); } T.pads[3].level = 0.55f; T.pads[4].level = 0.5f; T.pads[7].level = 0.5f; P[I0] = 0; P[I0 + 1] = 0.5f; }
    if (type == T_SYNTH) { P[I0] = 0.02f; P[I0 + 1] = 0.45f; P[I0 + 2] = 0.7f; P[I0 + 3] = 0.3f; P[I0 + 4] = 0.45f; P[I0 + 5] = 0.3f; P[I0 + 6] = 0.3f; P[I0 + 7] = 0.4f; P[I0 + 9] = 0.6f; P[I0 + 10] = 0.5f; P[I0 + 12] = 0.5f; P[I0 + 15] = 0.4f; P[CUT] = 0.8f; }
    if (type == T_SAMPLER) { P[I0] = 0; P[I0 + 3] = 0.1f; P[I0 + 4] = 0; P[I0 + 5] = 1; P[I0 + 9] = 60 / 127.f; P[I0 + 11] = 0.5f; P[28] = 0.3f; P[29] = 0.4f; P[30] = 0.6f; P[31] = 0.3f; P[32] = 0.6f; }
    std::memcpy(T.Pe, P, sizeof T.P); return nT++;
  }
  void delTrack(int t) {
    if (t < 0 || t >= nT) return; allOff();
    for (int i = t; i < nT - 1; i++) trk[i] = std::move(trk[i + 1]); trk[nT - 1].reset(); nT--;
    if (edT >= nT) edT = std::max(0, nT - 1); edB = 0;
  }
  int addSample(std::shared_ptr<Sample> s, int id = -1) { if (id < 0) { id = int(smp.size()); smp.push_back(nullptr); } if (id >= int(smp.size())) smp.resize(id + 1); smp[id] = std::move(s); version++; return id; }
  std::shared_ptr<Sample> getSmp(int id) { return id >= 0 && id < int(smp.size()) ? smp[id] : nullptr; }
  int keyMask() const { const int m = SCALES[scale & 7]; int o = 0; for (int i = 0; i < 12; i++) if (m & (1 << i)) o |= 1 << ((i + keyRoot) % 12); return o; }
  float* params(int t) { return t == MAXT ? inP : (t >= 0 && t < nT ? trk[t]->P : nullptr); }

  // ---------------------------------------------------------------- notes on and off
  void midiOut(int st, int a, int b) { const int w = mqW.load(); mq[w & 511] = uint32_t(st) | (uint32_t(a) << 8) | (uint32_t(b) << 16); mqW.store(w + 1); }
  bool quietIn = false;   // a note that came from the FM-1's own keys is not sent back to it
  void noteOn(int t, int pitch, float vel, int gate) {
    if (t < 0 || t >= nT || pitch < 0 || pitch > 127) return; Track& T = *trk[t]; const float* P = T.Pe; if (t == duckT) duckEnv = 1;
    if (T.type == T_DRUM) { const int pd = pitch < NPADS ? pitch : ((pitch - 36) % NPADS + NPADS) % NPADS; const Pad& p = T.pads[pd]; auto s = p.type == D_SAMPLE ? getSmp(p.smp) : nullptr;
      if (p.type == D_CHAT) for (auto& v : T.dv) if (v.type == D_OHAT) v.on = false;
      T.dv[pd].trig(p, vel, sr, s.get()); if (p.type == D_KICK) { if (duckT < 0) duckEnv = 1; T.kickEnv = 1; } return; }
    if (T.type == T_MIDI) { if (quietIn) return; for (auto& m : T.mnotes) if (m.pitch == pitch) { midiOut(0x80 | T.midiCh, pitch, 0); m.left = -2; } T.mnotes.erase(std::remove_if(T.mnotes.begin(), T.mnotes.end(), [](const Track::MN& m) { return m.left == -2; }), T.mnotes.end());
      midiOut(0x90 | T.midiCh, pitch, std::max(1, int(vel * 127))); T.mnotes.push_back({pitch, gate}); return; }
    if (T.type == T_SYNTH) {
      SynthVoice* v = nullptr; for (auto& x : T.sv) if (x.on && x.pitch == pitch) { v = &x; break; } if (!v) for (auto& x : T.sv) if (!x.on) { v = &x; break; }
      if (!v) { v = &T.sv[0]; for (auto& x : T.sv) if (x.order < v->order) v = &x; }
      const int oct = int(std::lround((P[I0 + 10] - 0.5f) * 4)); const float hz = noteHz(float(pitch + oct * 12)); const bool was = v->on;
      v->on = true; v->pitch = pitch; v->vel = vel; v->gate = gate; v->stage = 1; v->fenv = 1; v->age = 0; v->order = ++T.order; v->tfreq = hz; v->freq = (P[I0 + 8] > 0.01f && T.lastHz > 0) ? T.lastHz : hz; T.lastHz = hz; v->vowel = T.vowelSeq++ % 5;
      if (!was) { v->aenv = 0; for (int k = 0; k < 7; k++) v->ph[k] = T.eng == 0 ? (k * 0.137 + 0.11 * (T.order % 7)) - std::floor(k * 0.137 + 0.11 * (T.order % 7)) : 0; v->sub = 0; v->fl.reset(); v->fr.reset(); for (auto& f : v->fm) f.reset(); }
      return; }
    auto s = getSmp(T.smp); if (!s || s->n() < 4) return;
    SampVoice* v = nullptr; for (auto& x : T.pv) if (x.on && x.pitch == pitch) { v = &x; break; } if (!v) for (auto& x : T.pv) if (!x.on) { v = &x; break; }
    if (!v) { v = &T.pv[0]; for (auto& x : T.pv) if (x.order < v->order) v = &x; }
    const int N = s->n(), mode = int(std::lround(P[I0 + 6] * 4)), root = int(std::lround(P[I0 + 9] * 127)), bars = int(std::lround(P[I0 + 8] * 16)); double a = clampf(P[I0 + 4], 0, 1) * N, b = clampf(P[I0 + 5], 0, 1) * N; if (b < a + 16) b = std::min<double>(N, a + 16);
    double rate = s->rate / sr; if (mode == 2) { const int k = ((pitch - 60) % 16 + 16) % 16; const double w = (b - a) / 16; a += k * w; b = a + w; } else rate *= std::pow(2.0, (pitch - root) / 12.0);
    v->on = true; v->s = s; v->pitch = pitch; v->vel = vel; v->gate = gate; v->stage = 1; v->aenv = P[I0] < 0.005f ? 1 : 0; v->order = ++T.order; v->start = a; v->end = b - 1; v->rate = rate; v->rev = P[I0 + 10] > 0.5f; v->loop = mode == 1 || mode == 4; v->oneshot = mode == 0; v->grain = mode == 4; v->gtimer = 0; v->scan = 0; for (auto& g : v->g) g.on = false;
    v->stretch = P[I0 + 7] > 0.5f; v->adv = bars > 0 ? (b - a) / (bars * 16.0 * TPS * tickSamples()) : s->rate / sr; v->pos = v->rev ? v->end : a; v->gp[0] = 0; v->gp[1] = 0.5f; v->seat(sr);
    if (!v->stretch && bars > 0 && mode == 0) v->rate = v->adv;
  }
  void noteOff(int t, int pitch) {
    if (t < 0 || t >= nT) return; Track& T = *trk[t];
    if (T.type == T_SYNTH) { for (auto& v : T.sv) if (v.on && v.pitch == pitch && v.gate < 0) v.stage = 4; }
    else if (T.type == T_SAMPLER) { for (auto& v : T.pv) if (v.on && v.pitch == pitch && v.gate < 0 && !v.oneshot) v.stage = 4; }
    else if (T.type == T_MIDI) { for (auto& m : T.mnotes) if (m.pitch == pitch && m.left < 0) { midiOut(0x80 | T.midiCh, pitch, 0); m.left = -2; } T.mnotes.erase(std::remove_if(T.mnotes.begin(), T.mnotes.end(), [](const Track::MN& m) { return m.left == -2; }), T.mnotes.end()); }
  }
  void allOff() { for (int t = 0; t < nT; t++) { Track& T = *trk[t]; for (auto& v : T.sv) if (v.on) v.stage = 4; for (auto& v : T.pv) if (v.on) v.stage = 4; for (auto& m : T.mnotes) midiOut(0x80 | T.midiCh, m.pitch, 0); T.mnotes.clear(); T.held.clear(); } pend.clear(); }
  double tickSamples() const { return sr * 60.0 / (bpm * 96.0); }

  // ---------------------------------------------------------------- the sequencer
  Block* blockAt(int t, int b) { return t >= 0 && t < nT && b >= 0 && b < int(trk[t]->blocks.size()) ? &trk[t]->blocks[b] : nullptr; }
  int songBars() const { int m = 1; for (int t = 0; t < nT; t++) for (auto& p : trk[t]->pl) if (p.b >= 0 && p.b < int(trk[t]->blocks.size())) m = std::max(m, p.bar + trk[t]->blocks[p.b].bars); return m; }
  // the block a track is playing at a position, and where inside that block the position falls
  Block* playingBlock(int t, double pos, double& local) {
    if (t < 0 || t >= nT) return nullptr;
    if (mode == 1) { if (t != edT) return nullptr; Block* B = blockAt(edT, edB); if (B) local = pos; return B; }
    for (auto& p : trk[t]->pl) { Block* B = blockAt(t, p.b); if (!B) continue; const double s = double(p.bar) * BAR; if (pos >= s && pos < s + B->len()) { local = pos - s; return B; } }
    return nullptr; }
  // the notes of one block that start between a and b (in the block's own ticks)
  void seqBlock(int t, Block& B, double a, double b) {
    Track& T = *trk[t]; Clip& c = B.c; if (c.notes.empty()) return; const double ts = tickSamples(); const int plen = B.len();
    if (T.type == T_SYNTH && T.Pe[I0 + 11] > 0.5f) {   // arpeggiator: the notes in the block are the held chord
      static const int div[5] = {48, 36, 24, 16, 12}; const int st = div[std::min(4, int(T.Pe[I0 + 12] * 4.99f))], octs = 1 + int(T.Pe[I0 + 13] * 2.99f), md = int(T.Pe[I0 + 14] * 3.99f);
      for (int q = int(std::ceil(a / st)); q * st < b; q++) { const int bt = q * st; int hp[16], hn = 0; float hv = 0.8f;
        for (auto& n : c.notes) if (n.start <= bt && bt < n.start + n.len && hn < 16) { hp[hn++] = n.pitch; hv = n.vel; }
        if (!hn) { T.arpIdx = 0; continue; } std::sort(hp, hp + hn); const int total = hn * octs; int k = T.arpIdx++ % (md == 2 ? std::max(1, total * 2 - 2) : total);
        if (md == 1) k = total - 1 - k; else if (md == 2) { if (k >= total) k = 2 * total - 2 - k; } else if (md == 3) k = int(T.dv[0].rng.uni() * total) % total;
        noteOn(t, hp[k % hn] + 12 * (k / hn), hv, std::max(64, int(st * 0.8 * ts))); }
      return; }
    for (auto& n : c.notes) { double s = n.start; if (swing > 0 && (n.start / TPS) % 2 == 1) s += swing * 12;
      if (s >= plen) s = plen - 1; if (s >= a && s < b) { bool skip = false;
        if (n.ch < 100) { uint32_t hsh = (pass + 1) * 2654435761u ^ uint32_t(t) * 40503u ^ uint32_t(n.start / TPS) * 69069u; hsh ^= hsh >> 13; hsh *= 0x5bd1e995u; hsh ^= hsh >> 15; if (int(hsh % 100) >= n.ch) continue; } for (size_t i = 0; i < suppress.size(); i++) if (suppress[i][0] == t && suppress[i][1] == n.pitch && suppress[i][2] == n.start) { suppress.erase(suppress.begin() + i); skip = true; break; }
        if (!skip) noteOn(t, n.pitch, n.vel, std::max(64, int(n.len * ts))); } }
  }
  void seqRange(double a, double b) {
    if (metro) for (int q = int(std::ceil(a / 96)); q * 96 < b; q++) { metroLeft = int(sr * 0.03f); metroHz = (q % 4 == 0) ? 1600.f : 1000.f; }
    if (mode == 1) { if (Block* B = blockAt(edT, edB)) seqBlock(edT, *B, a, b); return; }
    for (int t = 0; t < nT; t++) for (size_t i = 0; i < trk[t]->pl.size(); i++) { const Place p = trk[t]->pl[i]; Block* B = blockAt(t, p.b); if (!B) continue; const double s = double(p.bar) * BAR, e = s + B->len(); if (b <= s || a >= e) continue; seqBlock(t, *B, std::max(a, s) - s, std::min(b, e) - s); }
  }
  // starting in the middle of a long sample: pick it up where it would have been by now
  void chase() {
    if (mode != 0) return; const double ts = tickSamples();
    for (int t = 0; t < nT; t++) { Track& T = *trk[t]; if (T.type != T_SAMPLER) continue;
      for (size_t i = 0; i < T.pl.size(); i++) { const Place p = T.pl[i]; Block* B = blockAt(t, p.b); if (!B) continue; const double local = tick - double(p.bar) * BAR; if (local <= 0 || local >= B->len()) continue;
        for (auto& n : B->c.notes) { if (n.len < BAR / 2 || n.start >= local || n.start + n.len <= local) continue; const double el = (local - n.start) * ts;
          noteOn(t, n.pitch, n.vel, std::max(64, int((n.start + n.len - local) * ts)));
          for (auto& v : T.pv) if (v.on && v.order == T.order && !v.grain) { const double d = el * (v.stretch ? v.adv : v.rate); if (v.rev) v.pos -= d; else v.pos += d; v.gp[0] = 0; v.gp[1] = 0.5f; v.seat(sr); } } } }
  }
  // SONG plays the timeline (round the loop bars if the loop is on); BLOCK plays only the block being edited, round and round
  void advance(int n) {
    if (!playing) return; const double dt = n / tickSamples(); double a = tick, b = tick + dt, start = 0, end; bool wrap; clock += dt;
    if (!heard.empty() && heard.front().at < clock - BAR) { heard.erase(std::remove_if(heard.begin(), heard.end(), [&](const Heard& x) { return x.at < clock - BAR; }), heard.end()); heardN = int(heard.size()); }
    if (mode == 1) { Block* B = blockAt(edT, edB); end = B ? B->len() : BAR; wrap = !oneShot; }
    else if (loopOn && loopB > loopA) { start = double(loopA) * BAR; end = double(loopB) * BAR; wrap = true; if (a < start || a >= end) { a = start; b = a + dt; } }
    else { end = double(songBars()) * BAR; wrap = false; }
    if (a >= end) { a = start; b = a + dt; }
    if (b < end) { seqRange(a, b); tick = b; return; }
    seqRange(a, end);
    if (!wrap) { playing = false; ended = true; allOff(); tick = 0; version++; return; }
    pass++; const double over = b - end; if (mode == 0 && qA >= 0) { loopA = qA; loopB = qB; qA = qB = -1; start = double(loopA) * BAR; end = double(loopB) * BAR; version++; }
    b = start + std::min(over, end - start - 1.0); seqRange(start, b); tick = b;
  }
  void applyAuto() {
    for (int t = 0; t < nT; t++) { Track& T = *trk[t]; std::memcpy(T.Pe, T.P, sizeof T.P); if (!playing) continue; double local = 0; Block* B = playingBlock(t, tick, local); if (!B) continue; const int step = int(local / TPS);
      for (auto& l : B->c.lanes) if (step < int(l.v.size()) && l.v[step] >= 0 && l.param >= 0 && l.param < NP) T.Pe[l.param] = l.v[step]; }
  }

  // ---------------------------------------------------------------- rendering each kind of track
  void renderDrum(Track& T, float* l, float* r, int n) {
    float kick[CH]; std::memset(kick, 0, sizeof(float) * n); bool anyKick = false;
    for (int pd = 0; pd < NPADS; pd++) { DrumVoice& v = T.dv[pd]; if (!v.on) continue; const Pad& p = T.pads[pd]; const float g = p.level * p.level * 1.25f, gl = g * 1.4142f * std::cos(p.pan * PI / 2), gr = g * 1.4142f * std::sin(p.pan * PI / 2);
      for (int i = 0; i < n && v.on; i++) { float a = 0, b = 0; v.tick(a, b); l[i] += a * gl; r[i] += b * gr; if (v.type == D_KICK) { kick[i] += a * g; anyKick = true; } } }
    const float amt = T.Pe[I0];
    if (amt > 0.01f) {   // rumble: the kick's tail through a small dark room, pushed down while the kick itself hits
      if (!T.rum) { T.rum.reset(new Reverb()); T.rum->init(sr, 0.7f); } float rl[CH], rr[CH]; T.rum->run(kick, kick, rl, rr, n, 0.35f + T.Pe[I0 + 1] * 0.5f, 0.6f); T.rumLp.set(70 + T.Pe[I0 + 1] * 60, 0.8f, sr);
      const float kd = std::exp(-1 / (sr * 0.11f)); for (int i = 0; i < n; i++) { T.kickEnv *= kd; const float x = fastTanh(T.rumLp.lp(rl[i] + rr[i]) * 9) * amt * 0.9f * (1 - T.kickEnv) * (1 - T.kickEnv); l[i] += x; r[i] += x; } }
    (void)anyKick;
  }
  void renderSynth(Track& T, float* l, float* r, int n) {
    const float* P = T.Pe; const int eng = T.eng; auto sq = [](float x) { return x * x; };
    const float ka = 1 / ((0.001f + sq(P[I0]) * 2) * sr), kd = 1 - std::exp(-1 / ((0.01f + sq(P[I0 + 1]) * 3) * sr)), sus = P[I0 + 2], kr = 1 - std::exp(-1 / ((0.005f + sq(P[I0 + 3]) * 4) * sr));
    const float kf = 1 - std::exp(-1 / ((0.01f + sq(P[I0 + 7]) * 3) * sr)), glide = P[I0 + 8] > 0.01f ? 1 - std::exp(-1 / ((0.005f + sq(P[I0 + 8]) * 0.5f) * sr)) : 1;
    T.lfo += n * (0.1f + sq(P[I0 + 15]) * 20) / sr * 2 * PI; if (T.lfo > 2 * PI) T.lfo -= 2 * PI; const float lfo = std::sin(T.lfo), vib = 1 + P[I0 + 17] * 0.06f * lfo;
    const float det = P[I0 + 4], subL = P[I0 + 5], shape = P[I0 + 9]; static const float off[7] = {0, -0.33f, 0.33f, -0.66f, 0.66f, -1, 1};
    static const float FT[5][3] = {{800, 1150, 2900}, {400, 1700, 2600}, {280, 2250, 2900}, {450, 800, 2830}, {325, 700, 2530}};
    for (auto& v : T.sv) { if (!v.on) continue;
      const float cv = clampf(P[CUT] * (1 - P[I0 + 6] * 0.6f) + P[I0 + 6] * 0.75f * v.fenv + P[I0 + 16] * 0.35f * lfo, 0.02f, 1);
      v.fl.set(cutHz(cv), 0.5f + P[RES] * 9, sr); v.fr.a1 = v.fl.a1; v.fr.a2 = v.fl.a2; v.fr.a3 = v.fl.a3; v.fr.k = v.fl.k;
      if (eng == 3) { float x = det > 0.5f ? float(v.vowel) : shape * 3.999f; const int i0 = std::min(4, int(x)), i1 = std::min(4, i0 + 1); const float f = x - i0; for (int k = 0; k < 3; k++) v.fm[k].set(FT[i0][k] + (FT[i1][k] - FT[i0][k]) * f, 9, sr); }
      for (int i = 0; i < n; i++) {
        v.freq += (v.tfreq - v.freq) * glide; v.age += 1; if (v.gate > 0 && --v.gate == 0) v.stage = 4;
        if (v.stage == 1) { v.aenv += ka; if (v.aenv >= 1) { v.aenv = 1; v.stage = 2; } } else if (v.stage == 2) v.aenv += (sus - v.aenv) * kd; else if (v.stage == 4) { v.aenv -= v.aenv * kr + 1e-6f; if (v.aenv < 0.0004f) { v.on = false; break; } }
        v.fenv -= v.fenv * kf; float f = v.freq * vib, a = 0, b = 0; const double dt = f / sr;
        if (eng == 0) {   // supersaw: seven saws spread around the note
          for (int k = 0; k < 7; k++) { const double d = dt * (1 + off[k] * det * det * 0.045); v.ph[k] += d; if (v.ph[k] >= 1) v.ph[k] -= 1; const float s = float(2 * v.ph[k] - 1) - polyblep(v.ph[k], d), g = k == 0 ? 1 : 0.25f + shape * 0.75f; if (k == 0) { a += s * g * 0.7f; b += s * g * 0.7f; } else if (k & 1) { a += s * g; b += s * g * 0.25f; } else { a += s * g * 0.25f; b += s * g; } }
          v.sub += dt * 0.5; if (v.sub >= 1) v.sub -= 1; const float sb = std::sin(2 * PI * float(v.sub)) * subL * 1.5f; a = a * 0.3f + sb; b = b * 0.3f + sb;
        } else if (eng == 1) {   // bass: sine to saw to square, with a pitch punch at the start
          f *= 1 + det * 3 * std::exp(-v.age / (0.03f * sr)); const double d = f / sr; v.ph[0] += d; if (v.ph[0] >= 1) v.ph[0] -= 1; const float ph = float(v.ph[0]), sn = std::sin(2 * PI * ph), sw = (2 * ph - 1) - polyblep(v.ph[0], d);
          double p2 = v.ph[0] + 0.5; if (p2 >= 1) p2 -= 1; const float sqr = (ph < 0.5f ? 1.f : -1.f) + polyblep(v.ph[0], d) - polyblep(p2, d);
          a = shape < 0.5f ? sn + (sw - sn) * shape * 2 : sw + (sqr - sw) * (shape - 0.5f) * 2; v.sub += d * 0.5; if (v.sub >= 1) v.sub -= 1; a = a * 0.8f + std::sin(2 * PI * float(v.sub)) * subL * 1.2f; b = a;
        } else if (eng == 2) {   // chip: pulse waves and a stepped triangle, sixteen levels like an old console
          v.ph[0] += dt; if (v.ph[0] >= 1) v.ph[0] -= 1; const float ph = float(v.ph[0]);
          if (shape < 0.75f) { const float w = shape < 0.25f ? 0.125f : (shape < 0.5f ? 0.25f : 0.5f); a = ph < w ? 0.8f : -0.8f; } else { const float tr = ph < 0.5f ? ph * 4 - 1 : 3 - ph * 4; a = std::round(tr * 7.5f) / 7.5f; }
          if (det > 0.02f) { const float rate = 8 + det * 40, ar = std::fmod(v.age * rate / sr, 3.f); f = v.freq * (ar < 1 ? 1 : (ar < 2 ? 1.4983f : 2)); v.ph[0] += (f - v.freq * vib) / sr; if (v.ph[0] >= 1) v.ph[0] -= 1; }
          v.sub += dt * 0.5; if (v.sub >= 1) v.sub -= 1; a = a * 0.75f + (v.sub < 0.5 ? 0.6f : -0.6f) * subL; a = std::round(a * 8) / 8; b = a;
        } else {   // vox: a buzzing source through three mouth-shaped filters
          v.ph[0] += dt; if (v.ph[0] >= 1) v.ph[0] -= 1; const float src = (float(2 * v.ph[0] - 1) - polyblep(v.ph[0], dt)) + T.dv[0].rng.bi() * 0.04f * subL;
          a = v.fm[0].bp(src) * 1.0f + v.fm[1].bp(src) * 0.6f + v.fm[2].bp(src) * 0.35f; a *= 2.2f; b = a;
        }
        const float g = v.aenv * v.vel * 0.4f; if (eng == 3) { l[i] += a * g; r[i] += b * g; } else { l[i] += v.fl.lp(a) * g; r[i] += v.fr.lp(b) * g; }
      } }
  }
  void renderSampler(Track& T, float* l, float* r, int n) {
    const float* P = T.Pe; auto sq = [](float x) { return x * x; }; const float ka = 1 / ((0.0005f + sq(P[I0]) * 2) * sr), kr = 1 - std::exp(-1 / ((0.004f + sq(P[I0 + 3]) * 3) * sr)), gain = sq(P[I0 + 11] * 2), G = sr * 0.045f;
    for (auto& v : T.pv) { if (!v.on) continue; const Sample& s = *v.s; const float* L = s.L.data(); const float* R = s.R.data(); const int N = s.n();
      for (int i = 0; i < n; i++) {
        if (v.gate > 0 && --v.gate == 0 && !v.oneshot) v.stage = 4;
        if (v.stage == 1) { v.aenv += ka; if (v.aenv >= 1) { v.aenv = 1; v.stage = 3; } } else if (v.stage == 4) { v.aenv -= v.aenv * kr + 1e-6f; if (v.aenv < 0.0004f) { v.on = false; break; } }
        float a = 0, b = 0;
        if (v.grain) {   // grain mode: short pieces taken from around POSITION, scattered by SPRAY, layered by DENSITY
          Rng& rg = T.dv[0].rng; const double span = std::max(64.0, v.end - v.start); const float dur = (0.012f + sq(P[29]) * 0.5f) * sr, ov = 1 + P[30] * 9;
          if ((v.gtimer -= 1) <= 0) { v.gtimer = dur / ov * (0.7f + 0.6f * rg.uni());
            for (auto& g : v.g) if (!g.on) { double base = v.start + P[28] * span + (P[34] > 0.5f ? 0.0 : v.scan) + (rg.uni() - 0.5) * P[31] * span * 0.5; base = v.start + std::fmod(std::fmod(base - v.start, span) + span, span);
              double rt = v.rate; const float sh = P[33], x = rg.uni(); if (x < sh * 0.3f) rt *= 2; else if (x < sh * 0.6f) rt *= 0.5; const bool rev = (P[I0 + 10] > 0.5f) != (rg.uni() < sh * 0.3f);
              const float pan = 0.5f + (rg.uni() - 0.5f) * P[32]; g.on = true; g.pos = base; g.rate = rev ? -rt : rt; g.ph = 0; g.inc = 1 / dur; g.gl = 1.4142f * std::cos(pan * PI / 2); g.gr = 1.4142f * std::sin(pan * PI / 2); break; } }
          if (P[34] <= 0.5f) { v.scan += s.rate / sr; if (v.scan > span) v.scan = 0; }
          for (auto& g : v.g) { if (!g.on) continue; const int i0 = int(g.pos); if (i0 < 0 || i0 >= N - 1) { g.on = false; continue; } const float f = float(g.pos - i0), w = 0.5f - 0.5f * std::cos(2 * PI * g.ph);
            a += (L[i0] + (L[i0 + 1] - L[i0]) * f) * w * g.gl; b += (R[i0] + (R[i0 + 1] - R[i0]) * f) * w * g.gr; g.pos += g.rate; if ((g.ph += g.inc) >= 1) g.on = false; }
          const float norm = 1 / std::sqrt(std::max(1.f, ov * 0.5f)); a *= norm; b *= norm;
        } else if (!v.stretch) {
          if (v.pos < v.start || v.pos > v.end) { if (v.loop) v.pos = v.rev ? v.end : v.start; else { v.on = false; break; } }
          const int i0 = std::min(N - 2, std::max(0, int(v.pos))); const float f = float(v.pos - i0); a = L[i0] + (L[i0 + 1] - L[i0]) * f; b = R[i0] + (R[i0 + 1] - R[i0]) * f; v.pos += v.rev ? -v.rate : v.rate;
          const double left = v.rev ? v.pos - v.start : v.end - v.pos; if (!v.loop && left < 96) { const float e = float(std::max(0.0, left) / 96); a *= e; b *= e; }
        } else {   // time-stretch: two overlapping grains walk through the sound at the song's speed, each playing at the note's pitch
          if (v.pos > v.end || v.pos < v.start) { if (v.loop) v.pos = v.rev ? v.end : v.start; else { v.on = false; break; } }
          for (int g = 0; g < 2; g++) { v.gp[g] += 1 / G; if (v.gp[g] >= 1) { v.gp[g] -= 1; const double dir = v.rev ? -v.rate : v.rate; v.gb[g] = SampVoice::align(L, N, v.pos, v.gb[1 - g] + dir * v.gp[1 - g] * G, dir, int(s.rate * 0.012f), int(sr * 0.02f)); } const float w = 0.5f - 0.5f * std::cos(2 * PI * v.gp[g]); double sp = v.gb[g] + (v.rev ? -1.0 : 1.0) * v.gp[g] * G * v.rate;
            if (sp > v.end) sp = v.end; if (sp < v.start) sp = v.start; const int i0 = std::min(N - 2, std::max(0, int(sp))); const float f = float(sp - i0); a += (L[i0] + (L[i0 + 1] - L[i0]) * f) * w; b += (R[i0] + (R[i0 + 1] - R[i0]) * f) * w; }
          v.pos += v.rev ? -v.adv : v.adv;
        }
        const float g = v.aenv * v.vel * gain; l[i] += a * g; r[i] += b * g;
      }
      if (!v.on) v.s.reset(); }
  }

  // ---------------------------------------------------------------- one block of sound
  void process(float* outL, float* outR, int frames, const float* inL, const float* inR) {
    int done = 0;
    while (done < frames) { const int n = std::min(CH, frames - done); chunk(outL + done, outR + done, n, inL ? inL + done : nullptr, inR ? inR + done : nullptr); done += n; }
  }
  void chunk(float* oL, float* oR, int n, const float* inL, const float* inR) {
    float mL[CH] = {0}, mR[CH] = {0}, aL[CH] = {0}, aR[CH] = {0}, bL[CH] = {0}, bR[CH] = {0}, tl[CH], tr[CH];
    advance(n); applyAuto(); duckEnv *= std::exp(-n / (sr * 60.f / bpm * 0.32f)); const int km = keyMask(); bool anySolo = false; for (int t = 0; t < nT; t++) anySolo |= trk[t]->solo;
    for (int t = 0; t < nT; t++) {
      Track& T = *trk[t]; if (T.type == T_MIDI) { for (auto& m : T.mnotes) if (m.left > 0) { m.left -= n; if (m.left <= 0) { midiOut(0x80 | T.midiCh, m.pitch, 0); m.left = -2; } } T.mnotes.erase(std::remove_if(T.mnotes.begin(), T.mnotes.end(), [](const Track::MN& m) { return m.left == -2; }), T.mnotes.end()); continue; }
      std::memset(tl, 0, sizeof(float) * n); std::memset(tr, 0, sizeof(float) * n);
      if (T.type == T_DRUM) renderDrum(T, tl, tr, n); else if (T.type == T_SYNTH) renderSynth(T, tl, tr, n); else renderSampler(T, tl, tr, n);
      T.strip.process(tl, tr, n, T.Pe, sr, duckEnv, km, T.type == T_SYNTH && T.eng != 3);
      if (T.mute || (anySolo && !T.solo)) continue;
      const float sa = T.Pe[SENDA] * T.Pe[SENDA], sb = T.Pe[SENDB] * T.Pe[SENDB];
      for (int i = 0; i < n; i++) { mL[i] += tl[i]; mR[i] += tr[i]; aL[i] += tl[i] * sa; aR[i] += tr[i] * sa; bL[i] += tl[i] * sb; bR[i] += tr[i] * sb; }
    }
    if (inL) {   // the live input: recorded dry, heard through its own channel
      float pk = 0; for (int i = 0; i < n; i++) { tl[i] = inL[i]; tr[i] = inR[i]; pk = std::max(pk, std::max(std::fabs(tl[i]), std::fabs(tr[i]))); } inPeak.store(std::max(pk, inPeak.load()));
      if (recArm.load() && pk > 0.006f) { recArm = false; recN = 0; recTick = (playing && mode == 0) ? std::floor(tick / TPS) * TPS : 0; recAudio = true; }   // armed: the take starts with the first sound
      if (recAudio.load() && recN + n <= recL.size()) { std::memcpy(recL.data() + recN, tl, n * sizeof(float)); std::memcpy(recR.data() + recN, tr, n * sizeof(float)); recN += n; }
      if (inMon) { inStrip.process(tl, tr, n, inP, sr, duckEnv, km, false); const float sa = inP[SENDA] * inP[SENDA], sb = inP[SENDB] * inP[SENDB];
        for (int i = 0; i < n; i++) { mL[i] += tl[i]; mR[i] += tr[i]; aL[i] += tl[i] * sa; aR[i] += tr[i] * sa; bL[i] += tl[i] * sb; bR[i] += tr[i] * sb; } }
    }
    if (cryOn && !offline.load()) { float cl[CH], cr[CH]; cry.bpm = bpm; cry.duckEnv = duckEnv; cry.process(cl, cr, n, inL, inR); for (int i = 0; i < n; i++) { mL[i] += cl[i]; mR[i] += cr[i]; } }
    if (fgPlay) { auto fs = getSmp(fgRes); const int N = fs ? fs->n() : 0; if (N < 64 || offline.load()) fgPlay = false; else { const double rt = fs->rate / sr; if (playing) { const double lt = double(N) / fs->rate * bpm / 60 * (BAR / 4.0), want = std::fmod(tick, lt) / lt * N; if (std::fabs(want - fgPos) > 256 && std::fabs(want - fgPos) < N - 256) fgPos = want; }
        for (int i = 0; i < n; i++) { int i0 = int(fgPos); if (i0 >= N) { fgPos -= N; i0 = int(fgPos); } mL[i] += fs->L[i0] * 0.8f; mR[i] += fs->R[i0] * 0.8f; fgPos += rt; } } }
    if (preOn && pre) { const int N = pre->n(); const double rt = pre->rate / sr; for (int i = 0; i < n; i++) { const int i0 = int(prePos); if (i0 >= N - 1) { preOn = false; break; } mL[i] += pre->L[i0] * 0.8f; mR[i] += pre->R[i0] * 0.8f; prePos += rt; } }
    static const float divs[8] = {0.25f, 1 / 3.f, 0.5f, 0.75f, 1, 1.5f, 2, 3};   // in beats
    delay.run(aL, aR, tl, tr, n, sr * 60 / bpm * divs[std::min(7, int(M[M_DTIME] * 7.99f))], M[M_DFB] * 0.92f, M[M_DTONE]); for (int i = 0; i < n; i++) { mL[i] += tl[i]; mR[i] += tr[i]; bL[i] += tl[i] * 0.2f; bR[i] += tr[i] * 0.2f; }
    reverb.run(bL, bR, tl, tr, n, M[M_RSIZE], M[M_RDAMP]); for (int i = 0; i < n; i++) { mL[i] += tl[i]; mR[i] += tr[i]; }
    if (metroLeft > 0) for (int i = 0; i < n && metroLeft > 0; i++, metroLeft--) { metroPh += metroHz / sr; const float s = std::sin(2 * PI * metroPh) * 0.25f * std::min(1.f, metroLeft / 200.f); mL[i] += s; mR[i] += s; }
    perform(mL, mR, n); master(mL, mR, n);
    if (refOn) { auto s = getSmp(refId); if (s && s->n() > 2) { const int N = s->n(); const double rt = s->rate / sr; for (int i = 0; i < n; i++) { if (refPos >= N - 1) refPos = 0; const int i0 = int(refPos); mL[i] = s->L[i0] * refGain; mR[i] = s->R[i0] * refGain; refPos += rt; } } }
    float p0 = 0, p1 = 0; for (int i = 0; i < n; i++) { oL[i] = mL[i]; oR[i] = mR[i]; p0 = std::max(p0, std::fabs(mL[i])); p1 = std::max(p1, std::fabs(mR[i])); }
    outPk[0].store(std::max(p0, outPk[0].load())); outPk[1].store(std::max(p1, outPk[1].load())); loud.run(oL, oR, n);
    for (int t = 0; t < nT; t++) { const float v = trk[t]->strip.peak.exchange(0); if (v > pk[t].load()) pk[t].store(v); } { const float v = inStrip.peak.exchange(0); if (v > pk[MAXT].load()) pk[MAXT].store(v); } nTa.store(nT); barsA.store(songBars());
  }
  // hold-to-play effects over the whole mix: DJ filter, stutter, half speed, tape stop
  void perform(float* l, float* r, int n) {
    const int N = int(pbL.size()); const float fv = perf[0]; const bool st = perf[1] > 0.5f, hf = perf[2] > 0.5f, tp = perf[3] > 0.5f; const int beat = int(sr * 60 / bpm);
    if (st && !stutOn) { stutLen = std::max(256, beat / (perf[1] > 0.9f ? 8 : 4)); stutStart = (pbW - stutLen + N) % N; stutPos = 0; } stutOn = st;
    if (hf && !halfOn) pbR_ = pbW; halfOn = hf; if (tp && !tapeOn) { pbR_ = pbW; tapeRate = 1; } tapeOn = tp;
    if (std::fabs(fv - 0.5f) > 0.03f) { if (fv < 0.5f) { pfL.set(cutHz(0.25f + fv * 1.5f), 2.2f, sr); pfR.a1 = pfL.a1; pfR.a2 = pfL.a2; pfR.a3 = pfL.a3; pfR.k = pfL.k; for (int i = 0; i < n; i++) { l[i] = pfL.lp(l[i]); r[i] = pfR.lp(r[i]); } }
      else { phL.set(cutHz((fv - 0.5f) * 1.5f), 2.2f, sr); phR.a1 = phL.a1; phR.a2 = phL.a2; phR.a3 = phL.a3; phR.k = phL.k; for (int i = 0; i < n; i++) { l[i] = phL.hp(l[i]); r[i] = phR.hp(r[i]); } } }
    for (int i = 0; i < n; i++) {
      if (!stutOn) { pbL[pbW] = l[i]; pbR[pbW] = r[i]; }
      float a = l[i], b = r[i];
      if (stutOn) { const int p = (stutStart + stutPos) % N; const float e = std::min(1.f, std::min(stutPos, stutLen - stutPos) / 64.f); a = pbL[p] * e; b = pbR[p] * e; if (++stutPos >= stutLen) stutPos = 0; }
      else if (tapeOn || halfOn) { const int i0 = int(pbR_) % N, i1 = (i0 + 1) % N; const float f = float(pbR_ - std::floor(pbR_)); a = pbL[i0] + (pbL[i1] - pbL[i0]) * f; b = pbR[i0] + (pbR[i1] - pbR[i0]) * f;
        if (tapeOn) { tapeRate *= 1 - 1 / (sr * 0.25f); pbR_ += tapeRate; if (tapeRate < 0.02f) { a = b = 0; } else { a *= float(std::min(1.0, tapeRate * 3)); b *= float(std::min(1.0, tapeRate * 3)); } }
        else { pbR_ += 0.5; double lag = pbW - pbR_; if (lag < 0) lag += N; if (lag > beat * 2) pbR_ = pbW - 32; } if (pbR_ >= N) pbR_ -= N; if (pbR_ < 0) pbR_ += N; }
      l[i] = a; r[i] = b; if (!stutOn) { if (++pbW >= N) pbW = 0; }
    }
  }
  void master(float* l, float* r, int n) {
    if (M[M_LOW] != mEqV[0]) { mEqV[0] = M[M_LOW]; for (auto& b : mLow) b.lowShelf(90, (M[M_LOW] - 0.5f) * 12, sr); } if (M[M_HIGH] != mEqV[1]) { mEqV[1] = M[M_HIGH]; for (auto& b : mHigh) b.highShelf(8000, (M[M_HIGH] - 0.5f) * 12, sr); }
    const float glue = M[M_GLUE], thr = dbGain(-4 - glue * 20), ratio = 1 + glue * 3, mk = dbGain(glue * 7), sat = M[M_SAT], wide = M[M_WIDE] * 2, loudG = dbGain(M[M_LOUD] * 24 - 4), vol = std::min(1.f, M[M_VOL] * M[M_VOL] * 1.5625f);
    const float ca = 1 - std::exp(-1 / (sr * 0.012f)), cr = 1 - std::exp(-1 / (sr * 0.18f)); float gmin = 1;
    for (int i = 0; i < n; i++) {
      float a = mHigh[0].run(mLow[0].run(l[i] * 0.5f)), b = mHigh[1].run(mLow[1].run(r[i] * 0.5f));
      const float pk = std::max(std::fabs(a), std::fabs(b)); glueEnv += (pk - glueEnv) * (pk > glueEnv ? ca : cr); float g = 1; if (glue > 0.01f && glueEnv > thr) g = std::pow(glueEnv / thr, 1 / ratio - 1); if (g < gmin) gmin = g; a *= g * mk; b *= g * mk;
      if (sat > 0.01f) { const float d = 1 + sat * 3; a = a * (1 - sat) + fastTanh(a * d) / fastTanh(d) * sat * 0.9f + 0; b = b * (1 - sat) + fastTanh(b * d) / fastTanh(d) * sat * 0.9f; }
      const float mid = (a + b) * 0.5f, side = (a - b) * 0.5f * wide; l[i] = (mid + side) * loudG; r[i] = (mid - side) * loudG;
    }
    glueGr.store(-20 * std::log10(std::max(gmin, 1e-4f))); lim.run(l, r, n, 0.966f, 1 / (sr * 0.12f)); for (int i = 0; i < n; i++) { l[i] *= vol; r[i] *= vol; }
  }

  // ---------------------------------------------------------------- saving: the project as a list of commands
  static void qs(std::string& o, const std::string& s) { o += '"'; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if (c != '\n') o += c; } o += '"'; }
  static void fl(std::string& o, float v) { char b[32]; snprintf(b, sizeof b, " %.5g", v); o += b; }
  std::string dump() {
    std::string o = "smx 2\n"; char b[160]; o += "title "; qs(o, title); o += "\n"; snprintf(b, sizeof b, "bpm %.4g\nswing %.4g\nkey %d %d\n", bpm, swing, keyRoot, scale); o += b;
    for (size_t i = 0; i < smp.size(); i++) if (smp[i]) { snprintf(b, sizeof b, "smp %d ", int(i)); o += b; qs(o, smp[i]->name); o += ' '; qs(o, smp[i]->path); o += "\n"; }
    for (int t = 0; t < nT; t++) { Track& T = *trk[t]; snprintf(b, sizeof b, "trk add %d\ntrk eng %d %d\ntrk smp %d %d\ntrk ch %d %d\ntrk mute %d %d\ntrk solo %d %d\ntrk name %d ", T.type, t, T.eng, t, T.smp, t, T.midiCh, t, int(T.mute), t, int(T.solo), t); o += b; qs(o, T.name); o += "\n";
      snprintf(b, sizeof b, "pall %d", t); o += b; for (int i = 0; i < NP; i++) fl(o, T.P[i]); o += "\n";
      if (T.type == T_DRUM) for (int i = 0; i < NPADS; i++) { const Pad& p = T.pads[i]; snprintf(b, sizeof b, "pad %d %d %d %.4g %.4g %.4g %.4g %.4g %d\n", t, i, p.type, p.tune, p.decay, p.level, p.pan, p.tone, p.smp); o += b; } }
    for (int t = 0; t < nT; t++) { Track& T = *trk[t];
      for (size_t k = 0; k < T.blocks.size(); k++) { const Block& B = T.blocks[k]; snprintf(b, sizeof b, "blk add %d %d ", t, B.bars); o += b; qs(o, B.name); o += "\n";
        for (auto& n : B.c.notes) { if (n.ch < 100) snprintf(b, sizeof b, "n %d %d %d %d %d %.3g %d\n", t, int(k), n.start, n.len, n.pitch, n.vel, n.ch); else snprintf(b, sizeof b, "n %d %d %d %d %d %.3g\n", t, int(k), n.start, n.len, n.pitch, n.vel); o += b; }
        for (auto& l : B.c.lanes) { snprintf(b, sizeof b, "au %d %d %d", t, int(k), l.param); o += b; for (float v : l.v) fl(o, v); o += "\n"; } }
      for (auto& p : T.pl) { if (p.row) snprintf(b, sizeof b, "pl add %d %d %d %d\n", t, p.bar, p.b, p.row); else snprintf(b, sizeof b, "pl add %d %d %d\n", t, p.bar, p.b); o += b; }
      for (int i = 0; i < 18; i++) if (T.meta[i]) { snprintf(b, sizeof b, "trk meta %d %d %d\n", t, i, T.meta[i]); o += b; } }
    snprintf(b, sizeof b, "loop %d %d %d\n", int(loopOn), loopA, loopB); o += b;
    o += "m"; for (int i = 0; i < NM; i++) fl(o, M[i]); o += "\npall 16"; for (int i = 0; i < NP; i++) fl(o, inP[i]); o += "\n";
    snprintf(b, sizeof b, "ref %d\n", refId); o += b; if (ring || duckT >= 0) { snprintf(b, sizeof b, "ring %d\nducksrc %d\n", ring, duckT); o += b; } if (fgIn >= 0 || fgRes >= 0) { snprintf(b, sizeof b, "fg in %d\nfg res %d\n", fgIn, fgRes); o += b; }
    if (cryOn) { for (int i = 0; i < Crystal::COUNT; i++) { snprintf(b, sizeof b, "cry p %d %.4g\n", i, cry.p[i]); o += b; } snprintf(b, sizeof b, "cry keys %d\ncry sync %d\ncry lock %d\ncry duck %.3g\ncry on 1\n", int(cryKeys), int(cry.sync), int(cry.keyLock), cry.duck); o += b; } return o;
  }
  void load(const std::string& text) { allOff(); for (int t = 0; t < nT; t++) trk[t]->silence(); resetProject(); std::istringstream is(text); std::string line; while (std::getline(is, line)) if (!line.empty()) exec(line, true); mode = 0; edT = edB = 0; tick = 0; version++; }
  void mark() { undoS.push_back(dump()); if (undoS.size() > 40) undoS.erase(undoS.begin()); redoS.clear(); }
  void restore(const std::string& s) { const bool wp = playing; const int md = mode, et = edT, eb = edB; const double tk = tick; const std::string tt = title; load(s); title = tt; playing = wp; mode = md; edT = std::min(et, std::max(0, nT - 1)); edB = eb; if (!blockAt(edT, edB)) { edB = 0; if (mode == 1 && !blockAt(edT, 0)) mode = 0; } tick = tk; }

  // ---------------------------------------------------------------- commands
  static std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> o; size_t i = 0; while (i < s.size()) { while (i < s.size() && s[i] == ' ') i++; if (i >= s.size()) break;
      if (s[i] == '"') { std::string t; i++; while (i < s.size() && s[i] != '"') { if (s[i] == '\\' && i + 1 < s.size()) i++; t += s[i++]; } i++; o.push_back(t); }
      else { size_t j = s.find(' ', i); if (j == std::string::npos) j = s.size(); o.push_back(s.substr(i, j - i)); i = j; } }
    return o; }
  Clip* clip(int t, int b) { Block* B = blockAt(t, b); return B ? &B->c : nullptr; }
  // put a block on the timeline; whatever it lands on makes way
  void place(int t, int bar, int b, int row = 0) {
    Block* B = blockAt(t, b); if (!B || bar < 0 || bar > 999) return; Track& T = *trk[t]; const int e = bar + B->bars;
    T.pl.erase(std::remove_if(T.pl.begin(), T.pl.end(), [&](const Place& p) { Block* o = blockAt(t, p.b); const int oe = p.bar + (o ? o->bars : 1); return !(oe <= bar || p.bar >= e); }), T.pl.end());
    T.pl.push_back({bar, b, std::max(0, std::min(63, row))}); std::sort(T.pl.begin(), T.pl.end(), [](const Place& x, const Place& y) { return x.bar < y.bar; }); }
  // the ring keeps scene n in bars n*8 .. n*8+8; a track's block (1, 2, 4 or 8 bars) is laid end to end to fill them
  void ringPlace(int t, int sc) { if (t < 0 || t >= nT) return; Track& T = *trk[t]; if (sc < 0 || sc >= int(T.blocks.size())) return; auto& pl = T.pl; pl.erase(std::remove_if(pl.begin(), pl.end(), [&](const Place& p) { return p.bar >= sc * 8 && p.bar < sc * 8 + 8; }), pl.end());
    int bars = T.blocks[sc].bars; bars = bars >= 8 ? 8 : bars >= 4 ? 4 : bars >= 2 ? 2 : 1; T.blocks[sc].bars = bars; for (int k = 0; k < 8 / bars; k++) pl.push_back({sc * 8 + k * bars, sc}); std::sort(pl.begin(), pl.end(), [](const Place& x, const Place& y) { return x.bar < y.bar; }); }
  int ringBars(int sc) { int m = 1; for (int t = 0; t < std::min(nT, 8); t++) if (sc >= 0 && sc < int(trk[t]->blocks.size())) m = std::max(m, std::min(8, trk[t]->blocks[sc].bars)); return m; }
  void fixOverlaps(int t) { if (t < 0 || t >= nT) return; auto& pl = trk[t]->pl; std::sort(pl.begin(), pl.end(), [](const Place& x, const Place& y) { return x.bar < y.bar; });
    for (size_t i = 0; i + 1 < pl.size();) { Block* B = blockAt(t, pl[i].b); const int e = pl[i].bar + (B ? B->bars : 1); if (pl[i + 1].bar < e) pl.erase(pl.begin() + i + 1); else i++; } }
  std::string exec(const std::string& line, bool loading = false) {
    auto a = split(line); if (a.empty()) return ""; const std::string& c = a[0]; auto I = [&](size_t i) { return i < a.size() ? atoi(a[i].c_str()) : 0; }; auto F = [&](size_t i) { return i < a.size() ? float(atof(a[i].c_str())) : 0.f; };
    bool edit = true;
    if (c == "p") { float* P = params(I(1)); const int k = I(2); if (P && k >= 0 && k < NP) { P[k] = clampf(F(3), 0, 1); if (I(1) >= 0 && I(1) < nT) trk[I(1)]->Pe[k] = P[k]; if (recOn && playing && I(1) < nT) { double local = 0; if (Block* B = playingBlock(I(1), tick, local)) setAutoB(*B, k, int(local / TPS), P[k]); } } edit = false; }
    else if (c == "nudge") { float* P = params(I(1)); const int k = I(2); if (P && k >= 0 && k < NP) P[k] = clampf(P[k] + F(3), 0, 1); }
    else if (c == "mnudge") { const int k = I(1); if (k >= 0 && k < NM) M[k] = clampf(M[k] + F(2), 0, 1); }
    else if (c == "pall") { float* P = params(I(1)); if (P) for (int i = 0; i < NP && i + 2 < int(a.size()); i++) P[i] = F(i + 2); }
    else if (c == "m") { if (a.size() > 3) for (int i = 0; i < NM && i + 1 < int(a.size()); i++) M[i] = F(i + 1); else if (I(1) >= 0 && I(1) < NM) M[I(1)] = clampf(F(2), 0, 1); }
    else if (c == "perf") { if (I(1) >= 0 && I(1) < 4) perf[I(1)] = F(2); edit = false; }
    // non t pitch vel [1]: a note played by hand. nin: the same from the FM-1's own keys. A fifth word means: just let me hear it, do not remember it for capture
    else if (c == "non" || c == "nin") { const int t = I(1), pitch = I(2); const float vel = a.size() > 3 ? F(3) : 0.85f; if (c == "nin" && cryOn && cryKeys) { cry.noteOn(std::max(0, std::min(127, pitch)), vel); edit = false; return ""; } quietIn = c == "nin"; noteOn(t, pitch, vel, -1); quietIn = false;
      if (playing && !(a.size() > 4 && I(4)) && t >= 0 && t < nT && pitch >= 0 && pitch < 128) { double lc = 0; if (Block* HB = playingBlock(t, tick, lc)) { const int steps = HB->len() / TPS; heard.push_back({t, int(HB - trk[t]->blocks.data()), int(std::lround(lc / TPS)) % steps, trk[t]->type == T_DRUM ? (pitch < NPADS ? pitch : ((pitch - 36) % NPADS + NPADS) % NPADS) : pitch, vel, clock}); if (heard.size() > 64) heard.erase(heard.begin()); heardN = int(heard.size()); } }
      double local = 0; Block* B = (recOn && playing && pitch >= 0 && pitch < 128) ? playingBlock(t, tick, local) : nullptr;
      if (B) { const int plen = B->len(), bi = int(B - trk[t]->blocks.data()); int st = int(std::lround(local / TPS)) * TPS; if (st >= plen) st = 0;
        if (trk[t]->type == T_DRUM) { addNoteB(*B, st, TPS, pitch % NPADS, vel); if (st > local) suppress.push_back({t, pitch % NPADS, st}); version++; } else pend.push_back({t, bi, pitch, st, vel}); }
      edit = false; }
    else if (c == "capture") { int k = 0; for (auto& x : heard) if (Block* B = blockAt(x.t, x.b)) { const int s0 = x.step * TPS; auto& ns = B->c.notes; ns.erase(std::remove_if(ns.begin(), ns.end(), [&](const Note& n) { return n.start >= s0 && n.start < s0 + TPS; }), ns.end()); addNoteB(*B, s0, TPS, x.pitch, x.vel); k++; } heard.clear(); heardN = 0; version++; return std::to_string(k); }
    else if (c == "noff") { const int t = I(1), pitch = I(2); if (cryOn) cry.noteOff(pitch); noteOff(t, pitch);
      for (size_t i = 0; i < pend.size(); i++) if (pend[i].t == t && pend[i].pitch == pitch) { if (Block* B = blockAt(t, pend[i].b)) { double local = 0; const int plen = B->len(); if (playingBlock(t, tick, local) != B) local = pend[i].start + TPS;
          int len = int(std::lround((local - pend[i].start) / TPS)) * TPS; if (len <= 0) len += plen; len = std::max(TPS, std::min(len, plen));
          addNoteB(*B, pend[i].start, len, pitch, pend[i].vel); if (pend[i].start > local) suppress.push_back({t, pitch, pend[i].start}); version++; } pend.erase(pend.begin() + i); break; }
      edit = false; }
    else if (c == "play") { if (!playing) { playing = true; ended = false; if (mode == 0 && !loopOn && tick >= double(songBars()) * BAR) tick = 0; loud.reset(); chase(); } }
    else if (c == "stop") { if (!playing) tick = (mode == 0 && loopOn) ? double(loopA) * BAR : 0; playing = false; allOff(); }
    else if (c == "seek") { tick = double(std::max(0, std::min(999, I(1)))) * BAR; allOff(); if (playing) chase(); }
    else if (c == "mode") { const int m = I(1) ? 1 : 0; if (m != mode) { mode = m; tick = a.size() > 2 ? double(std::max(0, I(2))) * BAR : 0; allOff(); } }
    else if (c == "ed") { const int t = I(1), b = I(2); if (blockAt(t, b)) { if (t != edT || b != edB) { edT = t; edB = b; if (mode == 1) { tick = 0; allOff(); } } } }
    else if (c == "loop") { loopOn = I(1) != 0; if (a.size() > 3) { loopA = std::max(0, std::min(998, I(2))); loopB = std::max(loopA + 1, std::min(999, I(3))); } }
    else if (c == "qloop") { const int qa = std::max(0, std::min(998, I(1))), qb = std::max(qa + 1, std::min(999, I(2))); if (playing && loopOn && mode == 0) { if (qa == loopA && qb == loopB) qA = qB = -1; else { qA = qa; qB = qb; } } else { mode = 0; loopOn = true; loopA = qa; loopB = qb; qA = qB = -1; if (!playing) tick = double(loopA) * BAR; } }
    else if (c == "ducksrc") duckT = std::max(-1, std::min(MAXT - 1, I(1))); else if (c == "ring") { const int v = std::max(0, std::min(3, I(1))); if (v == 2 && ring == 1) { for (int t = 0; t < std::min(nT, 8); t++) { Track& T = *trk[t]; T.pl.clear(); for (int sc = 0; sc < std::min<int>(8, T.blocks.size()); sc++) ringPlace(t, sc); } loopA = std::min(7, loopA) * 8; loopB = loopA + ringBars(loopA / 8); qA = qB = -1; } ring = v; }
    else if (c == "fg") { const std::string w = a.size() > 1 ? a[1] : ""; const float v = F(2); edit = false;
      if (w == "bars") fg.bars = I(2); else if (w == "depth") fg.depth = std::max(1, std::min(6, I(2))); else if (w == "own") fg.own = I(2) != 0; else if (w == "third") fg.third = I(2) == 4 ? 4 : 3; else if (w == "gate") fg.gate = std::max(0, std::min(8, I(2))); else if (w == "seed") fg.seed = uint32_t(std::max(1, I(2)));
      else if (w == "cut") fg.cut = clampf(v, -1, 1); else if (w == "size") fg.size = clampf(v, -1, 1); else if (w == "gatk") fg.gatk = clampf(v, -1, 1); else if (w == "gbody") fg.gbody = clampf(v, -1, 1); else if (w == "space") fg.space = clampf(v, 0, 2); else if (w == "drive") fg.drive = clampf(v, 0, 2);
      else if (w == "bass") fg.bass = clampf(v, -12, 12); else if (w == "sub") fg.sub = clampf(v, 0, 1); else if (w == "punch") fg.punch = clampf(v, -1, 1); else if (w == "run") { std::vector<float> fl, fr; return std::to_string(forge("", fl, fr)); }
      else if (w == "bar") { const int bi = I(2), k = I(3); if (bi >= 0 && bi < 8 && k >= 0 && k < ForgeSet::BARK) { fg.barV[bi][k] = k == 2 ? clampf(F(4), -24, 24) : clampf(F(4), 0, 1); fg.barM[bi] |= 1u << k; } } else if (w == "barclr") { const int bi = I(2); for (int q = 0; q < 8; q++) if (bi < 0 || bi == q) fg.barM[q] = 0; }
      else if (w == "in") { fgIn = I(2); if (!loading) { fgRes = -1; fgPlay = false; } } else if (w == "res") fgRes = I(2); else if (w == "play") { fgPlay = I(2) != 0 && getSmp(fgRes); fgPos = 0; } else if (w == "put") { edit = true; if (!forgePut(I(2))) return "0"; return "1"; } version++; }
    else if (c == "cry") { const std::string w = a.size() > 1 ? a[1] : ""; edit = false;
      if (w == "on") { cryOn = I(2) != 0; if (!cryOn) cry.allOff(); version++; } else if (w == "p") { const int k = I(2); if (k >= 0 && k < Crystal::COUNT) cry.p[k] = clampf(F(3), 0, 1); }
      else if (w == "mode") { cry.setMode(I(2) != 0 ? 1 : 0); version++; } else if (w == "clear") { cry.clear(); version++; } else if (w == "keys") { cryKeys = I(2) != 0; if (!cryKeys) cry.allOff(); version++; }
      else if (w == "load") { const int id = I(2); if (id >= 0 && id < int(smp.size()) && smp[id] && smp[id]->n() > 64) { cry.load(smp[id]->L.data(), smp[id]->R.data(), smp[id]->n(), smp[id]->rate); version++; return "1"; } return "0"; }
      else if (w == "sync") { cry.sync = I(2) != 0; version++; } else if (w == "lock") { cry.keyLock = I(2) != 0; version++; } else if (w == "duck") cry.duck = clampf(F(2), 0, 1);
      else if (w == "non") cry.noteOn(std::max(0, std::min(127, I(2))), a.size() > 3 ? F(3) : 0.85f); else if (w == "noff") cry.noteOff(I(2)); else if (w == "def") { Crystal::defaults(cry.p); version++; }
      else if (w == "view") { std::string o; char b[200]; const double secs = cry.mode == 1 ? cry.liveWin() / cry.sr : cry.bufLen / std::max(1.0, cry.bufRate);
        snprintf(b, sizeof b, "%d;%.3f;%.4f;%.4f;%.4f;%.4f;%d;%d;%.3f;%.3f;%d|", cry.mode, secs, cry.mode == 1 ? cry.winX0 : (cry.wrapLen > 0 ? cry.winS / cry.wrapLen : 0), cry.mode == 1 ? cry.winFrac : (cry.wrapLen > 0 ? cry.winL / cry.wrapLen : 1), cry.ph, cry.dispTape, cry.activeGrains, cry.activeVoices, cry.inPk, cry.outPk, cry.mode == 1 ? cry.filled : cry.bufLen); o += b; cry.inPk = cry.outPk = 0;
        float pk[160]; cry.peaks(pk, 160); for (int i = 0; i < 160; i++) { snprintf(b, sizeof b, i ? ",%d" : "%d", int(std::min(99.f, pk[i] * 99))); o += b; } o += "|"; int k = 0;
        for (auto& g : cry.grains) { if (!g.on || k >= 96) continue; snprintf(b, sizeof b, k ? ",%d,%d,%d" : "%d,%d,%d", int(cry.grainX(g) * 999), int(cry.genv(g, g.age) * 99), int((g.gR - g.gL) * 70 + 50)); o += b; k++; } return o; } }
    else if (c == "rlen") { const int t = I(1), sc = I(2), want = I(3) >= 8 ? 8 : I(3) >= 4 ? 4 : I(3) >= 2 ? 2 : 1; Block* B = blockAt(t, sc); if (B && sc >= 0 && sc < 8) { while (B->bars < want) { const int len = B->len(); const size_t n0 = B->c.notes.size(); for (size_t i = 0; i < n0; i++) { Note n = B->c.notes[i]; n.start += len; B->c.notes.push_back(n); } B->bars *= 2; }
        if (B->bars > want) { B->bars = want; const int len = B->len(); B->c.notes.erase(std::remove_if(B->c.notes.begin(), B->c.notes.end(), [&](const Note& n) { return n.start >= len; }), B->c.notes.end()); } for (auto& l : B->c.lanes) l.v.resize(B->bars * 16, -1);
        ringPlace(t, sc); pend.clear(); if (loopOn && loopA == sc * 8) { loopB = loopA + ringBars(sc); if (qA == loopA) qB = loopB; } } } else if (c == "tick") return std::to_string(tick);
    else if (c == "rec") recOn = I(1) != 0; else if (c == "metro") metro = I(1) != 0; else if (c == "inmon") inMon = I(1) != 0;
    else if (c == "bpm") bpm = clampf(F(1), 40, 240); else if (c == "swing") swing = clampf(F(1), 0, 1); else if (c == "key") { keyRoot = ((I(1) % 12) + 12) % 12; scale = I(2) & 7; }
    else if (c == "title") { if (a.size() > 1) title = a[1]; }
    else if (c == "trk") { const std::string& s = a.size() > 1 ? a[1] : c; const int t = I(2);
      if (s == "add") { const int r = addTrack(I(2)); version++; return std::to_string(r); }
      if (t < 0 || t >= nT) return ""; Track& T = *trk[t];
      if (s == "del") delTrack(t); else if (s == "eng") T.eng = I(3) & 3; else if (s == "smp") T.smp = I(3); else if (s == "meta") { const int k = I(3); if (k >= 0 && k < 18) T.meta[k] = I(4); } else if (s == "ch") T.midiCh = I(3) & 15; else if (s == "mute") T.mute = I(3) != 0; else if (s == "solo") T.solo = I(3) != 0; else if (s == "name" && a.size() > 3) T.name = a[3];
      else if (s == "type") { T.silence(); T.type = I(3) & 3; } }
    else if (c == "pad") { const int t = I(1), i = I(2); if (t >= 0 && t < nT && i >= 0 && i < NPADS) { Pad& p = trk[t]->pads[i];
        if (a.size() >= 10) { p.type = ((I(3) % D_COUNT) + D_COUNT) % D_COUNT; p.tune = F(4); p.decay = F(5); p.level = F(6); p.pan = F(7); p.tone = F(8); p.smp = I(9); }
        else if (a.size() >= 5) { const std::string& f = a[3]; if (f == "type") p.type = ((I(4) % D_COUNT) + D_COUNT) % D_COUNT; else if (f == "tune") p.tune = F(4); else if (f == "decay") p.decay = F(4); else if (f == "level") p.level = F(4); else if (f == "pan") p.pan = F(4); else if (f == "tone") p.tone = F(4); else if (f == "smp") { p.smp = I(4); p.type = D_SAMPLE; p.tune = 0.5f; p.decay = 1; } } } }
    else if (c == "kitdump") { const int t = I(1); if (t < 0 || t >= nT) return ""; std::string o; char b[200]; for (int i = 0; i < NPADS; i++) { const Pad& p = trk[t]->pads[i]; auto sm_ = p.type == D_SAMPLE ? getSmp(p.smp) : nullptr; snprintf(b, sizeof b, "%d %d %.4g %.4g %.4g %.4g %.4g ", i, p.type, p.tune, p.decay, p.level, p.pan, p.tone); o += b; qs(o, sm_ ? sm_->path : ""); o += "\n"; } snprintf(b, sizeof b, "x %.4g %.4g\n", trk[t]->P[I0], trk[t]->P[CRUSH]); o += b; return o; }
    else if (c == "blk") { const std::string s = a.size() > 1 ? a[1] : ""; const int t = I(2); if (t < 0 || t >= nT) return ""; Track& T = *trk[t]; const int b = I(3);
      if (s == "add") { if (T.blocks.size() >= 64) return "-1"; Block B; B.bars = std::max(1, std::min(MAXBARS, I(3))); B.name = a.size() > 4 ? a[4] : "BLOCK " + std::to_string(T.blocks.size() + 1); T.blocks.push_back(B); version++; return std::to_string(T.blocks.size() - 1); }
      Block* B = blockAt(t, b); if (!B) return "";
      if (s == "del") { T.blocks.erase(T.blocks.begin() + b); T.pl.erase(std::remove_if(T.pl.begin(), T.pl.end(), [&](const Place& p) { return p.b == b; }), T.pl.end()); for (auto& p : T.pl) if (p.b > b) p.b--; pend.clear(); if (edT == t) { if (edB == b) { edB = 0; if (mode == 1) { mode = 0; tick = 0; allOff(); } } else if (edB > b) edB--; } }
      else if (s == "name") { if (a.size() > 4) B->name = a[4]; }
      else if (s == "bars") { B->bars = std::max(1, std::min(MAXBARS, I(4))); const int len = B->len(); B->c.notes.erase(std::remove_if(B->c.notes.begin(), B->c.notes.end(), [&](const Note& n) { return n.start >= len; }), B->c.notes.end()); fixOverlaps(t); if (mode == 1 && tick >= len) tick = 0; }
      else if (s == "copy") { if (T.blocks.size() >= 64) return "-1"; Block N = *B; N.name = B->name + " +"; T.blocks.push_back(N); version++; return std::to_string(T.blocks.size() - 1); }
      else if (s == "double") { if (B->bars * 2 <= MAXBARS) { const int len = B->len(); const size_t n0 = B->c.notes.size(); for (size_t i = 0; i < n0; i++) { Note n = B->c.notes[i]; n.start += len; B->c.notes.push_back(n); } for (auto& l : B->c.lanes) { l.v.resize(B->bars * 16, -1); const size_t m = l.v.size(); for (size_t i = 0; i < m; i++) l.v.push_back(l.v[i]); } B->bars *= 2; fixOverlaps(t); } }
      else if (s == "split") { const int at = I(4); if (at <= 0 || at >= B->bars || T.blocks.size() >= 64) return "-1"; Block N; N.bars = B->bars - at; N.name = B->name + " B"; const int cutT = at * BAR;
        for (auto& n : B->c.notes) if (n.start >= cutT) { Note m = n; m.start -= cutT; N.c.notes.push_back(m); } B->c.notes.erase(std::remove_if(B->c.notes.begin(), B->c.notes.end(), [&](const Note& n) { return n.start >= cutT; }), B->c.notes.end());
        for (auto& l : B->c.lanes) { Lane m{l.param, {}}; if (int(l.v.size()) > at * 16) { m.v.assign(l.v.begin() + at * 16, l.v.end()); l.v.resize(at * 16); } N.c.lanes.push_back(m); }
        B->bars = at; T.blocks.push_back(N); const int ni = int(T.blocks.size()) - 1; std::vector<Place> add; for (auto& p : T.pl) if (p.b == b) add.push_back({p.bar + at, ni}); for (auto& p : add) T.pl.push_back(p); fixOverlaps(t); version++; return std::to_string(ni); } }
    else if (c == "n") { if (Block* B = blockAt(I(1), I(2))) addNoteB(*B, I(3), I(4), I(5), a.size() > 6 ? F(6) : 0.8f, a.size() > 7 ? I(7) : 100); }
    else if (c == "nstep") { if (Clip* k = clip(I(1), I(2))) { const int s0 = I(3) * TPS; k->notes.erase(std::remove_if(k->notes.begin(), k->notes.end(), [&](const Note& n) { return n.start >= s0 && n.start < s0 + TPS; }), k->notes.end()); } }
    else if (c == "ncopy") { Clip* x = clip(I(1), I(2)); Clip* y = clip(I(1), I(3)); if (x && y) y->notes = x->notes; }
    else if (c == "nd") { if (Clip* k = clip(I(1), I(2))) { const int st = I(3), pi = I(4); k->notes.erase(std::remove_if(k->notes.begin(), k->notes.end(), [&](const Note& n) { return n.start == st && n.pitch == pi; }), k->notes.end()); } }
    else if (c == "nclear") { if (Clip* k = clip(I(1), I(2))) { k->notes.clear(); if (I(3)) k->lanes.clear(); } }
    else if (c == "nshift") { if (Clip* k = clip(I(1), I(2))) for (auto& n : k->notes) n.pitch = std::max(0, std::min(127, n.pitch + I(3))); }
    else if (c == "au") { const int t = I(1), k = I(3); if (Block* B = blockAt(t, I(2))) { Clip* cl = &B->c; if (a.size() <= 4) { cl->lanes.erase(std::remove_if(cl->lanes.begin(), cl->lanes.end(), [&](const Lane& l) { return l.param == k; }), cl->lanes.end()); }
        else if (a.size() == 6 && !loading) setAutoB(*B, k, I(4), F(5)); else if (k >= 0 && k < NP) { Lane* L = nullptr; for (auto& l : cl->lanes) if (l.param == k) L = &l; if (!L) { cl->lanes.push_back({k, {}}); L = &cl->lanes.back(); } L->v.clear(); for (size_t i = 4; i < a.size() && i < 4 + MAXSTEPS; i++) L->v.push_back(F(i)); } } }
    else if (c == "pl") { const std::string s = a.size() > 1 ? a[1] : ""; const int t = I(2); if (t < 0 || t >= nT) return ""; Track& T = *trk[t]; const int bar = I(3);
      auto at = [&](int br) { for (size_t i = 0; i < T.pl.size(); i++) { Block* B = blockAt(t, T.pl[i].b); if (br >= T.pl[i].bar && br < T.pl[i].bar + (B ? B->bars : 1)) return int(i); } return -1; };
      if (s == "add") place(t, bar, I(4), a.size() > 5 ? I(5) : 0); else if (s == "del") { const int i = at(bar); if (i >= 0) T.pl.erase(T.pl.begin() + i); }
      else if (s == "move") { const int i = at(bar); if (i >= 0 && I(4) >= 0) { const int b = T.pl[i].b; T.pl.erase(T.pl.begin() + i); place(t, I(4), b); } }
      else if (s == "dup") { const int i = at(bar); if (i >= 0) { Block* B = blockAt(t, T.pl[i].b); if (B) place(t, T.pl[i].bar + B->bars, T.pl[i].b); } }
      else if (s == "clear") { T.pl.clear(); allOff(); } }
    else if (c == "smpinfo") { auto sp = getSmp(I(1)); edit = false; if (!sp || sp->n() < 16) return "";   // seconds; key (0..11 major, 12..23 minor, -1 unknown); how sure (0..1); peak
      const int n = sp->n(); std::vector<float> mono(std::min(n, int(sp->rate * 60))); float pk = 0; for (size_t i = 0; i < mono.size(); i++) { mono[i] = 0.5f * (sp->L[i] + sp->R[i]); pk = std::max(pk, std::fabs(mono[i])); } double conf = 0; const int k = Forge::detectKey(mono, sp->rate, conf);
      double ch[12]; Forge::chromaOf(mono, sp->rate, ch); std::string out; char o[96]; snprintf(o, sizeof o, "%.4f;%d;%.3f;%.3f", n / sp->rate, k, conf, pk); out = o; for (int i = 0; i < 12; i++) { snprintf(o, sizeof o, ";%d", int(std::lround(ch[i] * 1000))); out += o; } return out; }
    else if (c == "smp") { const int id = I(1); if (id >= 0 && id < 4096) { if (id >= int(smp.size())) smp.resize(id + 1); if (!smp[id]) smp[id] = std::make_shared<Sample>(); if (a.size() > 2) smp[id]->name = a[2]; if (a.size() > 3) smp[id]->path = a[3]; } }
    else if (c == "sel") { if (a.size() > 2) sel[a[1]] = I(2); }
    else if (c == "ref") { if (a.size() > 2) refOn = I(2) != 0; else { refId = I(1); } refPos = refOn ? refPos : 0; }
    else if (c == "pre") { preOn = false; }
    else if (c == "hush") { if (a.size() > 1) { if (I(1) >= 0 && I(1) < nT) for (auto& v : trk[I(1)]->pv) { v.on = false; v.s.reset(); } } else allOff(); preOn = false; edit = false; }
    else if (c == "lufs") loud.reset();
    else if (c == "mark") { mark(); edit = false; }
    else if (c == "bump") {}
    else if (c == "undo") { if (!undoS.empty()) { redoS.push_back(dump()); const std::string s = undoS.back(); undoS.pop_back(); restore(s); } }
    else if (c == "redo") { if (!redoS.empty()) { undoS.push_back(dump()); const std::string s = redoS.back(); redoS.pop_back(); restore(s); } }
    else if (c == "new") { allOff(); for (int t = 0; t < nT; t++) trk[t]->silence(); resetProject(); undoS.clear(); redoS.clear(); }
    else if (c == "dump") return dump();
    else if (c == "smx") {}
    else return "?";
    if (edit) version++;
    if (!loading && c != "sel" && c != "perf" && c != "non" && c != "nin" && c != "noff" && c != "tick") edits++;
    return "";
  }
  void addNoteB(Block& B, int start, int len, int pitch, float vel, int ch = 100) { ch = std::max(1, std::min(100, ch)); Clip* k = &B.c; if (k->notes.size() > 4000 || pitch < 0 || pitch > 127) return; start = std::max(0, std::min(start, B.len() - 1));
    for (auto& n : k->notes) if (n.start == start && n.pitch == pitch) { n.len = std::max(1, len); n.vel = vel; n.ch = ch; return; } k->notes.push_back({start, std::max(1, len), pitch, clampf(vel, 0.02f, 1), ch}); }
  void setAutoB(Block& B, int param, int step, float v) { Clip* k = &B.c; if (step < 0 || step >= B.bars * 16 || param < 0 || param >= NP) return; Lane* L = nullptr; for (auto& l : k->lanes) if (l.param == param) L = &l;
    if (!L) { if (v < 0) return; k->lanes.push_back({param, {}}); L = &k->lanes.back(); } if (int(L->v.size()) <= step) L->v.resize(step + 1, -1); L->v[step] = v; }

  // ---------------------------------------------------------------- what the screens read
  std::string state() {
    std::string o; o.reserve(16384); char b[720]; auto num = [&](float v) { snprintf(b, sizeof b, "%.4g", v); o += b; };
    snprintf(b, sizeof b, "{\"v\":%d,\"bpm\":%.4g,\"swing\":%.3g,\"key\":%d,\"scale\":%d,\"playing\":%d,\"mode\":%d,\"edT\":%d,\"edB\":%d,\"loopOn\":%d,\"loopA\":%d,\"loopB\":%d,\"bars\":%d,\"rec\":%d,\"metro\":%d,\"inMon\":%d,\"undo\":%d,\"redo\":%d,\"refId\":%d,\"refOn\":%d,\"ring\":%d,\"duckT\":%d,\"q\":%d,\"title\":", version.load(), bpm, swing, keyRoot, scale, int(playing), mode, edT, edB, int(loopOn), loopA, loopB, songBars(), int(recOn), int(metro), int(inMon), int(undoS.size()), int(redoS.size()), refId, int(refOn), ring, duckT, qA); o += b; qs(o, title); snprintf(b, sizeof b, ",\"cry\":{\"on\":%d,\"mode\":%d,\"keys\":%d,\"sync\":%d,\"lock\":%d,\"duck\":%.3g,\"secs\":%.3f,\"p\":[", int(cryOn), cry.mode, int(cryKeys), int(cry.sync), int(cry.keyLock), cry.duck, cry.mode == 1 ? cry.liveWin() / cry.sr : cry.bufLen / std::max(1.0, cry.bufRate)); o += b; for (int i = 0; i < Crystal::COUNT; i++) { if (i) o += ','; num(cry.p[i]); } o += "]}"; snprintf(b, sizeof b, ",\"fg\":{\"bars\":%d,\"depth\":%d,\"own\":%d,\"gate\":%d,\"seed\":%u,\"cut\":%.3g,\"size\":%.3g,\"gatk\":%.3g,\"gbody\":%.3g,\"space\":%.3g,\"drive\":%.3g,\"bass\":%.3g,\"sub\":%.3g,\"punch\":%.3g,\"in\":%d,\"res\":%d,\"play\":%d,\"what\":", fg.bars, fg.depth, fg.own, fg.gate, fg.seed, fg.cut, fg.size, fg.gatk, fg.gbody, fg.space, fg.drive, fg.bass, fg.sub, fg.punch, getSmp(fgIn) ? fgIn : -1, getSmp(fgRes) ? fgRes : -1, int(fgPlay)); o += b; qs(o, fgWhat); o += ",\"barv\":["; for (int q = 0; q < 8; q++) { o += q ? ",[" : "["; for (int k = 0; k < ForgeSet::BARK; k++) { if (k) o += ','; if (fg.barM[q] & (1u << k)) num(fg.barV[q][k]); else o += "null"; } o += "]"; } o += "]}";
    o += ",\"sel\":{"; { bool f = true; for (auto& kv : sel) { if (!f) o += ','; f = false; qs(o, kv.first); snprintf(b, sizeof b, ":%d", kv.second); o += b; } } o += "},\"M\":["; for (int i = 0; i < NM; i++) { if (i) o += ','; num(M[i]); } o += "],\"inP\":["; for (int i = 0; i < NP; i++) { if (i) o += ','; num(inP[i]); }
    o += "],\"tracks\":[";
    for (int t = 0; t < nT; t++) { Track& T = *trk[t]; if (t) o += ','; snprintf(b, sizeof b, "{\"type\":%d,\"eng\":%d,\"smp\":%d,\"ch\":%d,\"mute\":%d,\"solo\":%d,\"name\":", T.type, T.eng, T.smp, T.midiCh, int(T.mute), int(T.solo)); o += b; qs(o, T.name);
      o += ",\"meta\":["; for (int i = 0; i < 18; i++) { snprintf(b, sizeof b, i ? ",%d" : "%d", T.meta[i]); o += b; } o += "]";
      o += ",\"P\":["; for (int i = 0; i < NP; i++) { if (i) o += ','; num(T.P[i]); } o += "]";
      if (T.type == T_DRUM) { o += ",\"pads\":["; for (int i = 0; i < NPADS; i++) { const Pad& p = T.pads[i]; if (i) o += ','; snprintf(b, sizeof b, "{\"type\":%d,\"tune\":%.3g,\"decay\":%.3g,\"level\":%.3g,\"pan\":%.3g,\"tone\":%.3g,\"smp\":%d}", p.type, p.tune, p.decay, p.level, p.pan, p.tone, p.smp); o += b; } o += "]"; }
      o += ",\"pl\":["; for (size_t i = 0; i < T.pl.size(); i++) { if (i) o += ','; snprintf(b, sizeof b, "[%d,%d,%d]", T.pl[i].bar, T.pl[i].b, T.pl[i].row); o += b; }
      o += "],\"blocks\":["; for (size_t k = 0; k < T.blocks.size(); k++) { const Block& B = T.blocks[k]; if (k) o += ','; snprintf(b, sizeof b, "{\"bars\":%d,\"name\":", B.bars); o += b; qs(o, B.name); o += ",\"n\":["; bool f = true;
        for (auto& n : B.c.notes) { if (!f) o += ','; f = false; if (n.ch < 100) snprintf(b, sizeof b, "[%d,%d,%d,%.3g,%d]", n.start, n.len, n.pitch, n.vel, n.ch); else snprintf(b, sizeof b, "[%d,%d,%d,%.3g]", n.start, n.len, n.pitch, n.vel); o += b; }
        o += "],\"a\":{"; f = true; for (auto& l : B.c.lanes) { if (!f) o += ','; f = false; snprintf(b, sizeof b, "\"%d\":[", l.param); o += b; for (size_t i = 0; i < l.v.size(); i++) { if (i) o += ','; num(l.v[i]); } o += "]"; } o += "}}"; }
      o += "]}"; }
    o += "],\"smp\":["; { bool f = true; for (size_t i = 0; i < smp.size(); i++) if (smp[i]) { if (!f) o += ','; f = false; snprintf(b, sizeof b, "{\"id\":%d,\"sec\":%.6g,\"name\":", int(i), smp[i]->n() / smp[i]->rate); o += b; qs(o, smp[i]->name); o += "}"; } }
    o += "]}"; return o;
  }
  // fast numbers for the meters: no lock needed, read many times a second
  std::string meters() {
    std::string o; char b[96]; snprintf(b, sizeof b, "%d,%d,%d,%.2f,%d,%.1f,%.1f,%.1f,%.2f,%.2f,%.3f,%.3f,%.3f,%.1f,%.2f", version.load(), int(playing), mode, tick, barsA.load(), loud.mom.load(), loud.shortT.load(), loud.integ.load(), lim.gr.load(), glueGr.load(), outPk[0].exchange(0), outPk[1].exchange(0), inPeak.exchange(0), float(recN / sr), cpu.load()); o += b;
    const int nn = std::min(int(MAXT), nTa.load()); for (int t = 0; t < nn; t++) { snprintf(b, sizeof b, ",%.3f", pk[t].exchange(0)); o += b; } snprintf(b, sizeof b, ";%.3f;%d", pk[MAXT].exchange(0), heardN.load()); o += b; return o;
  }
  std::string peaks(int id, int bins) { auto s = getSmp(id); if (!s || s->n() < 2) return ""; std::string o; char b[16]; const int N = s->n();
    for (int k = 0; k < bins; k++) { const int a0 = int(int64_t(N) * k / bins), e = std::max(a0 + 1, int(int64_t(N) * (k + 1) / bins)); float pk = 0; const int st = std::max(1, (e - a0) / 64); for (int i = a0; i < e; i += st) pk = std::max(pk, std::max(std::fabs(s->L[i]), std::fabs(s->R[i]))); snprintf(b, sizeof b, k ? ",%.3f" : "%.3f", pk); o += b; }
    return o; }

  // ---------------------------------------------------------------- export: the song, a pattern or one track written as a WAV
  static bool writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int rate) {
    FILE* f = fopen(path.c_str(), "wb"); if (!f) return false; const uint32_t n = uint32_t(L.size()), bytes = n * 6; auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); u32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(2); u32(rate); u32(rate * 6); u16(6); u16(24); fwrite("data", 1, 4, f); u32(bytes);
    std::vector<uint8_t> buf; buf.reserve(6 * 4096); for (uint32_t i = 0; i < n; i++) { for (int c = 0; c < 2; c++) { const int32_t v = int32_t(std::lrint(clampf(c ? R[i] : L[i], -1, 1) * 8388607.0)); buf.push_back(v & 255); buf.push_back((v >> 8) & 255); buf.push_back((v >> 16) & 255); } if (buf.size() >= 6 * 4096) { fwrite(buf.data(), 1, buf.size(), f); buf.clear(); } }
    if (!buf.empty()) fwrite(buf.data(), 1, buf.size(), f); fclose(f); return true; }
  // what 0: the whole song with its tail; 1: the block being edited, exactly, as a loop; 2: one track of the song
  // The forge stands on its own: a sample is put on its anvil (fgIn), a strike crystallises it into a loop in the song's key and tempo (fgRes),
  // the loop can be heard in time with the ring, and only when asked is it put on a track. Every strike works from the anvil's sample, never from its own result.
  int forge(const std::string& path, std::vector<float>& L, std::vector<float>& R) { auto S0 = getSmp(fgIn); if (!S0 || S0->n() < 256) return -1; fgPlay = false;
    if (!Forge::run(S0->L, S0->R, S0->rate, sr, bpm, keyRoot, fg, L, R, &fgWhat)) return -1;
    auto s = std::make_shared<Sample>(); s->L = L; s->R = R; s->rate = sr; s->name = "CRYSTAL " + std::to_string(++fgCount) + " " + S0->name; if (s->name.size() > 28) s->name.resize(28); s->path = path; fgRes = addSample(s); fgPos = 0; fgPlay = true; version++; return fgRes; }
  bool forgePut(int t) { auto s = getSmp(fgRes); if (!s || t < 0 || t >= std::min(nT, 8)) return false; Track& T = *trk[t]; const bool drum = T.type == T_DRUM; const int id = fgRes; char b[96];
    const int bars = std::max(1, std::min(8, int(std::lround(s->n() / s->rate * bpm / 240)))), sb = bars >= 8 ? 8 : bars >= 4 ? 4 : bars >= 2 ? 2 : 1, sc = std::max(0, std::min(7, loopA / 8));
    if (drum) { Pad& p = T.pads[0]; p.type = D_SAMPLE; p.smp = id; p.decay = 1; p.tune = 0.5f; } else { T.type = T_SAMPLER; T.smp = id; const float d[19] = {0, 0, 0, 0.1f, 0, 1, 0, 0, 0, 60 / 127.f, 0, 0.5f, 0.3f, 0.4f, 0.6f, 0.3f, 0.6f, 0, 0}; for (int i = 0; i < 19 && I0 + i < NP; i++) if (i != 1 && i != 2) T.P[I0 + i] = T.Pe[I0 + i] = d[i]; }
    if (ring == 2) { snprintf(b, sizeof b, "rlen %d %d %d", t, sc, sb); exec(b); snprintf(b, sizeof b, "nclear %d %d 0", t, sc); exec(b); snprintf(b, sizeof b, "n %d %d 0 %d %d 0.9", t, sc, sb * BAR, drum ? 0 : 60); exec(b); }
    fgPlay = false; version++; return true; }
  bool render(int what, int arg, std::vector<float>& L, std::vector<float>& R) {
    const bool wp = playing, wl = loopOn, wr = recOn, wmet = metro, wasMon = inMon; const int md = mode; const double tk = tick; std::vector<bool> solo, mute;
    allOff(); for (int t = 0; t < nT; t++) { trk[t]->silence(); solo.push_back(trk[t]->solo); mute.push_back(trk[t]->mute); if (what == 2) { trk[t]->solo = t == arg; trk[t]->mute = false; } }
    delay.clear(); reverb.clear(); loud.reset(); lim.init(sr); std::fill(pbL.begin(), pbL.end(), 0.f); std::fill(pbR.begin(), pbR.end(), 0.f); recOn = false; metro = false; inMon = false;
    mode = what == 1 ? 1 : 0; loopOn = false; oneShot = what == 1; tick = 0; ended = false; playing = true;
    float l[CH], r[CH]; const size_t maxN = size_t(sr * 60 * 12); int tail = what == 1 ? 0 : int(sr * 2.5f); L.clear(); R.clear();
    // a ring is rendered scene by scene: each scene that has anything in it, once through, in order
    auto ringFilled = [&](int sc) { for (int t = 0; t < std::min(nT, 8); t++) if (sc < int(trk[t]->blocks.size()) && !trk[t]->blocks[sc].c.notes.empty()) return true; return false; };
    const bool rr = ring == 2 && what != 1; if (rr) { int f = 0; while (f < 8 && !ringFilled(f)) f++; if (f >= 8) { playing = false; ended = true; } else tick = double(f) * 8 * BAR; }
    while (L.size() < maxN) { if (rr && playing) { const int sc = int(tick / BAR) / 8; if (tick >= double(sc * 8 + ringBars(sc)) * BAR) { int f = sc + 1; while (f < 8 && !ringFilled(f)) f++; if (f >= 8) { playing = false; ended = true; } else tick = double(f) * 8 * BAR; } }
      chunk(l, r, CH, nullptr, nullptr); L.insert(L.end(), l, l + CH); R.insert(R.end(), r, r + CH); if (ended) { if (tail <= 0) break; tail -= CH; } }
    if (what == 1) { Block* B = blockAt(edT, edB); const size_t want = size_t((B ? B->len() : BAR) * tickSamples()); if (L.size() > want) { L.resize(want); R.resize(want); } }
    playing = wp; mode = md; loopOn = wl; recOn = wr; metro = wmet; oneShot = false; tick = tk; inMon = wasMon; ended = false; allOff(); for (int t = 0; t < nT; t++) { trk[t]->silence(); trk[t]->solo = solo[t]; trk[t]->mute = mute[t]; } delay.clear(); reverb.clear();
    return !L.empty();
  }
};
}  // namespace sm
