# Writes the starter sounds the app ships with (app/src/main/assets/starter): a few loops at 130 BPM in A minor and a few one-shots,
# all made here from sine waves, saws and noise, so there is nothing borrowed in them.   python3 tools/make_starter.py
import numpy as np, wave, os
from scipy.signal import lfilter, butter
SR, BPM = 44100, 130.0
BEAT = 60.0 / BPM; STEP = BEAT / 4; BAR = BEAT * 4
OUT = os.path.join(os.path.dirname(__file__), '../app/src/main/assets/starter')
rng = np.random.default_rng(7)
def n_(sec): return int(round(sec * SR))
def t_(sec): return np.arange(n_(sec)) / SR
def hz(m): return 440.0 * 2 ** ((m - 69) / 12)
def lp(x, f, order=2): b, a = butter(order, min(0.49, f / SR * 2), 'low'); return lfilter(b, a, x)
def hp(x, f, order=2): b, a = butter(order, min(0.49, f / SR * 2), 'high'); return lfilter(b, a, x)
def saw(f, sec, ph=0.0): p = (np.cumsum(np.full(n_(sec), f / SR)) + ph) % 1.0; return 2 * p - 1
def put(buf, x, at):
    i = n_(at); j = min(len(buf), i + len(x))
    if j > i: buf[i:j] += x[:j - i]
def kick(sec=0.42, drive=1.6, top=160.0, low=46.0):
    t = t_(sec); f = low + (top - low) * np.exp(-t * 38); ph = 2 * np.pi * np.cumsum(f) / SR
    x = np.sin(ph) * np.exp(-t * 7.5) + 0.35 * hp(rng.standard_normal(len(t)), 3000) * np.exp(-t * 300)
    return np.tanh(x * drive) * 0.9
def hat(sec=0.07, tone=7000.0, dec=60.0):
    t = t_(sec); return hp(rng.standard_normal(len(t)), tone, 4) * np.exp(-t * dec) * 0.5
def clap(sec=0.32):
    t = t_(sec); nz = hp(lp(rng.standard_normal(len(t)), 5200), 900); env = np.zeros(len(t))
    for d in (0.0, 0.011, 0.023): env += np.where(t >= d, np.exp(-(t - d) * 85), 0)
    return nz * (env * 0.5 + np.where(t >= 0.03, np.exp(-(t - 0.03) * 16), 0) * 0.5) * 0.7
def svf(x, cut, res):   # a resonant low-pass whose cutoff moves, for the acid line and the plucks
    y = np.zeros(len(x)); lo = bp = 0.0; q = 1.0 - res * 0.92
    f = 2 * np.sin(np.pi * np.minimum(cut, SR / 6.5) / SR)
    for i in range(len(x)):
        lo += f[i] * bp; h = x[i] - lo - q * bp; bp += f[i] * h; y[i] = lo
    return y
def note(m, sec, cut0=2400.0, cut1=260.0, dec=9.0, res=0.3, det=0.006, amp_dec=3.0):
    t = t_(sec); x = saw(hz(m), sec) + 0.8 * saw(hz(m) * (1 + det), sec, 0.13) + 0.5 * saw(hz(m) * (1 - det), sec, 0.21)
    y = svf(x * 0.4, cut1 + (cut0 - cut1) * np.exp(-t * dec), res); fade = np.minimum(1, (sec - t) / 0.01)
    return y * np.exp(-t * amp_dec) * np.minimum(1, t / 0.002) * fade
def norm(x, peak=0.89): m = np.max(np.abs(x)); return x * (peak / m) if m > 0 else x
def write(name, x):
    x = norm(np.asarray(x, dtype=np.float64)); d = (np.clip(x, -1, 1) * 32767).astype('<i2')
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(d.tobytes())
    print(f'{name:22s} {len(x) / SR:6.2f} s')
def loop(bars): return np.zeros(n_(bars * BAR))
A1, C2, D2, E2, F1, G1 = 33, 36, 38, 40, 29, 31

os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith('.wav'): os.remove(os.path.join(OUT, f))
# ---- loops
b = loop(2)
for s in range(8): put(b, kick(), s * BEAT)
write('KICK 4x4 130', b)
b = loop(2)
for s in range(32):
    if s % 4 == 2: put(b, hat(0.22, 6000, 14) * 0.9, s * STEP)
    else: put(b, hat() * (0.75 if s % 2 == 0 else 0.4), s * STEP)
write('HATS 130', b)
b = loop(2)
for s in (4, 12, 20, 28): put(b, clap(), s * STEP)
put(b, clap() * 0.35, 31 * STEP); put(b, hat(0.05, 9000, 90) * 0.5, 15 * STEP)
write('CLAP 130', b)
b = loop(2); k = kick(0.9, 2.6, 120, 40); tail = lp(np.convolve(k, rng.standard_normal(n_(0.5)) * np.exp(-t_(0.5) * 7), 'full')[:n_(BEAT)], 110, 4)
for s in range(8): put(b, tail * np.minimum(1, t_(BEAT)[:len(tail)] / 0.09), s * BEAT)
write('RUMBLE 130', np.tanh(norm(b) * 2.2))
b = loop(2); seq = [A1, A1, A1, A1, A1, A1, G1, A1]
for bt in range(8):
    for s in (1, 2, 3): put(b, note(seq[bt] if s < 3 else seq[(bt + 1) % 8], STEP * 0.92, 900, 140, 14, 0.25, 0.004, 5), bt * BEAT + s * STEP)
write('BASS ROLL Am 130', lp(b, 1800))
b = loop(4); pat = [A1, None, A1 + 12, A1, None, C2, A1, E2, A1, None, A1 + 12, G1, A1, D2, None, C2] * 4; acc = [1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 1] * 4
for s, m in enumerate(pat):
    if m is None: continue
    sec = STEP * (1.6 if pat[(s + 1) % 64] is None else 0.95); t = t_(sec); cut = 220 + (2600 if acc[s] else 1100) * np.exp(-t * (9 if acc[s] else 16)) * (0.6 + 0.4 * np.sin(2 * np.pi * s / 64) ** 2 + 0.3)
    put(b, svf(saw(hz(m + 12), sec) * 0.5, cut, 0.86) * np.minimum(1, t / 0.002) * np.minimum(1, (sec - t) / 0.008) * (1.0 if acc[s] else 0.7), s * STEP)
write('ACID Am 130', np.tanh(norm(b) * 1.8))
b = loop(8); chords = [(57, 60, 64, 69), (53, 57, 60, 65), (48, 55, 60, 64), (55, 59, 62, 67)]
for i, ch in enumerate(chords):
    sec = 2 * BAR; t = t_(sec); x = np.zeros(len(t))
    for m in ch:
        for d in (-0.007, 0.0, 0.006): x += saw(hz(m) * (1 + d), sec, rng.random())
    env = np.minimum(1, t / 0.5) * np.minimum(1, (sec - t) / 0.35); put(b, lp(x, 1500) * env * 0.1, i * 2 * BAR)
write('PAD Am 130', lp(b, 3200))
b = loop(4); arp = [57, 60, 64, 69, 64, 60, 72, 69, 53, 57, 60, 65, 60, 57, 69, 65, 48, 55, 60, 64, 60, 55, 67, 64, 55, 59, 62, 67, 62, 59, 71, 67]
for s in range(64): put(b, note(arp[s % 32] + 12, STEP * 1.8, 5200, 500, 16, 0.2, 0.004, 9) * (1.0 if s % 4 == 0 else 0.7), s * STEP)
echo = np.zeros(len(b)); d = n_(STEP * 3); echo[d:] = b[:-d] * 0.35; write('PLUCK ARP Am 130', b + echo)
# ---- one-shots
write('KICK', kick(0.5))
write('KICK HARD', np.tanh(kick(0.45, 3.2, 220, 50) * 1.5))
write('CLAP', clap(0.4))
write('HAT', hat(0.09))
write('OPEN HAT', hat(0.4, 6000, 9))
x = np.zeros(n_(0.7))
for m in (57, 60, 64): x += note(m + 12, 0.7, 6000, 700, 10, 0.15, 0.008, 6)
write('STAB Am', x)
write('BASS NOTE A', note(A1 + 12, 0.6, 1600, 180, 10, 0.3, 0.004, 4))
t = t_(1.8); write('IMPACT', lp(rng.standard_normal(len(t)), 900) * np.exp(-t * 2.5) + np.sin(2 * np.pi * 38 * t) * np.exp(-t * 3) * 1.5)
