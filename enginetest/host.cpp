#include <cstring>
// Runs the engine on a computer: a line-based host for tests and for previewing the screens.
//   host test <script.smx> <out.wav>   render the song and print checks
//   host serve [script.smx]            read "cmd ...", "state", "meters", "run N", "peaks id bins" lines; answer one line each
#include <chrono>
#include <fstream>
#include <iostream>
#include "sm_engine.h"
using namespace sm;
static std::string slurp(const char* p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }
int main(int argc, char** argv) {
  Engine e(48000); const std::string mode = argc > 1 ? argv[1] : "serve";
  if (mode == "test") {
    e.load(slurp(argv[2])); const std::string d1 = e.dump(); e.load(d1); const std::string d2 = e.dump(); printf("roundtrip %s (%zu bytes)\n", d1 == d2 ? "ok" : "DIFFERS", d1.size());
    std::vector<float> L, R; auto t0 = std::chrono::steady_clock::now(); e.render(0, 0, L, R); const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    float pk = 0; double sq = 0; bool bad = false; for (size_t i = 0; i < L.size(); i++) { if (!std::isfinite(L[i]) || !std::isfinite(R[i])) bad = true; pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i]))); sq += L[i] * L[i] + R[i] * R[i]; }
    printf("rendered %.1f s in %.0f ms (%.1fx realtime), peak %.3f, rms %.1f dB, integrated %.1f LUFS, %s\n", L.size() / 48000.0, ms, L.size() / 48.0 / ms, pk, 10 * std::log10(sq / (2 * L.size()) + 1e-12), e.loud.integ.load(), bad ? "NaN FOUND" : "finite");
    if (argc > 3) Engine::writeWav(argv[3], L, R, 48000);
    for (int t = 0; t < e.nT; t++) { std::vector<float> a, b; e.render(2, t, a, b); float p = 0; for (float v : a) p = std::max(p, std::fabs(v)); printf("  track %d %-10s peak %.3f\n", t, e.trk[t]->name.c_str(), p); }
    e.exec("mark"); e.exec("n 0 0 0 24 5 1"); e.exec("undo"); printf("undo %s\n", e.dump() == d2 ? "ok" : "DIFFERS"); std::string st = e.state(); printf("state %zu bytes\n", st.size());
    return bad || d1 != d2;
  }
  if (argc > 2) e.load(slurp(argv[2]));
  std::string line; float l[4096], r[4096];
  while (std::getline(std::cin, line)) {
    std::string out;
    if (line == "state") out = e.state(); else if (line == "meters") out = e.meters();
    else if (line.rfind("run ", 0) == 0) { int n = atoi(line.c_str() + 4); while (n > 0) { const int k = std::min(n, 4096); static float il[4096], ir[4096]; static long ph = 0; for (int i = 0; i < k; i++, ph++) { const int note = (ph / 12000) % 4; const float env = std::exp(-float(ph % 12000) / 5000.f), f = 220.f * std::pow(2.f, (note * 3) / 12.f); il[i] = ir[i] = 0.4f * env * std::sin(ph * 6.2831853f * f / 48000.f); } e.process(l, r, k, il, ir); n -= k; } }
    else if (line.rfind("peaks ", 0) == 0) { int id = 0, bins = 0; sscanf(line.c_str() + 6, "%d %d", &id, &bins); out = e.peaks(id, bins); }
    else if (line.rfind("tone ", 0) == 0) { int t = 0, kind = 0; float secs = 2; char nm[64] = "PLUCK"; sscanf(line.c_str() + 5, "%d %f %d %63s", &t, &secs, &kind, nm); for (char& c : nm) if (c == '_') c = ' ';
      auto s = std::make_shared<sm::Sample>(); const int n = std::max(64, int(secs * 48000)); s->L.resize(n); s->R.resize(n); s->rate = 48000; s->name = nm; s->path = std::string("/x/") + nm + ".wav"; unsigned rs = 12345;
      for (int i = 0; i < n; i++) { const float tt = i / 48000.f, env = std::exp(-std::fmod(tt, kind == 2 ? 0.25f : 0.5f) * (kind == 1 ? 14 : 5)); float v = 0; rs = rs * 1664525u + 1013904223u;
        if (kind == 1) v = 2.2f * std::sin(6.2831853f * 55 * tt * (1 + 3 * env)) + 0.6f * (float(rs >> 8) / 8388608.f - 1) * (std::fmod(tt, 0.25f) < 0.03f ? 1 : 0.1f);
        else if (kind == 2) for (float f : {146.83f, 220.f, 293.66f, 349.23f}) v += std::sin(6.2831853f * f * tt) + 0.3f * std::sin(6.2831853f * 3 * f * tt);
        else for (float f : {220.f, 261.63f, 329.63f}) v += std::sin(6.2831853f * f * tt) + 0.4f * std::sin(6.2831853f * 2 * f * tt);
        s->L[i] = s->R[i] = 0.2f * env * v; }
      const int id = e.addSample(s); char b[64]; if (t < 0) { snprintf(b, sizeof b, "fg in %d", id); } else if (t < 4 && t < e.nT && e.trk[t]->type == sm::T_DRUM) snprintf(b, sizeof b, "pad %d 0 smp %d", t, id); else { snprintf(b, sizeof b, "trk type %d 2", t); e.exec(b); snprintf(b, sizeof b, "trk smp %d %d", t, id); } e.exec(b); out = std::to_string(id); }
    else if (line.rfind("wav ", 0) == 0) {   // wav <track> <path to a 16-bit wav>: load a real file the way the app would
      int t = 0; char pth[512] = ""; sscanf(line.c_str() + 4, "%d %511[^\n]", &t, pth); FILE* f = fopen(pth, "rb"); out = "-1";
      if (f) { std::vector<unsigned char> d; unsigned char buf[65536]; size_t k; while ((k = fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + k); fclose(f);
        if (d.size() > 44) { const int ch = d[22] | (d[23] << 8), rate = d[24] | (d[25] << 8) | (d[26] << 16) | (d[27] << 24); size_t o = 12; while (o + 8 < d.size() && memcmp(&d[o], "data", 4)) o += 8 + (d[o + 4] | (d[o + 5] << 8) | (d[o + 6] << 16) | (d[o + 7] << 24)); o += 8;
          if (o < d.size() && ch > 0) { auto s = std::make_shared<sm::Sample>(); const size_t n = (d.size() - o) / (2 * ch); s->L.resize(n); s->R.resize(n); s->rate = float(rate); std::string nm = pth; nm = nm.substr(nm.find_last_of('/') + 1); nm = nm.substr(0, nm.find_last_of('.')); for (char& c : nm) c = char(toupper(c)); s->name = nm; s->path = pth;
            for (size_t i = 0; i < n; i++) { const short a = short(d[o + i * 2 * ch] | (d[o + i * 2 * ch + 1] << 8)), b2 = ch > 1 ? short(d[o + i * 2 * ch + 2] | (d[o + i * 2 * ch + 3] << 8)) : a; s->L[i] = a / 32768.f; s->R[i] = b2 / 32768.f; }
            const int id = e.addSample(s); char b[96]; snprintf(b, sizeof b, "trk smp %d %d", t, id); e.exec(b); std::string q = "trk name " + std::to_string(t) + " \"" + nm + "\""; e.exec(q); out = std::to_string(id); } } } }
    else if (line.rfind("wavout ", 0) == 0) {   // wavout <frames> <path>: play on and keep what comes out, for tests that listen
      int n = 0; char pth[512] = ""; sscanf(line.c_str() + 7, "%d %511[^\n]", &n, pth); std::vector<float> L, R; while (n > 0) { const int k = std::min(n, 4096); e.process(l, r, k, nullptr, nullptr); L.insert(L.end(), l, l + k); R.insert(R.end(), r, r + k); n -= k; } Engine::writeWav(pth, L, R, 48000); out = "ok"; }
    else if (line.rfind("cmd ", 0) == 0) out = e.exec(line.substr(4));
    for (char& c : out) if (c == '\n') c = '\x01';
    std::cout << out << std::endl;
  }
}
