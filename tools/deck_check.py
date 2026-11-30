# Listens to what the engine does with loops and one-shots, the way the riff deck uses them: is a stretched loop in time, is a moved
# sample at the right pitch, does a loop joined half-way sound at once.   python3 tools/deck_check.py   (needs /tmp/smhost, numpy)
import subprocess, numpy as np, wave, os, sys, tempfile
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); HOST = os.environ.get('SMHOST', '/tmp/smhost'); TMP = tempfile.mkdtemp(); fails = []
def wav_write(path, x, sr=48000):
    with wave.open(path, 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr); w.writeframes((np.clip(x, -1, 1) * 32767).astype('<i2').tobytes())
def wav_read(path):
    w = wave.open(path); raw = w.readframes(w.getnframes())
    if w.getsampwidth() == 3: b = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3).astype(np.int32); d = ((b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16)) ^ 0x800000) - 0x800000; d = d / 8388608.0
    else: d = np.frombuffer(raw, dtype='<i2').astype(float) / 32768
    return d.reshape(-1, w.getnchannels()).mean(axis=1)
def run(lines, frames):
    out = os.path.join(TMP, 'o.wav'); p = subprocess.run([HOST, 'serve', os.path.join(ROOT, 'app/src/main/assets/blank.smx')], input='\n'.join(lines + [f'wavout {frames} {out}']) + '\n', capture_output=True, text=True); return wav_read(out)
def freq(x, sr=48000, lo=60, hi=3000):
    n = len(x); m = np.abs(np.fft.rfft(x * np.hanning(n))); f = np.fft.rfftfreq(n, 1 / sr); k = np.argmax(np.where((f >= lo) & (f <= hi), m, 0)); a, b, c = m[k - 1], m[k], m[k + 1]; return (k + 0.5 * (a - c) / (a - 2 * b + c)) * sr / n
def check(name, ok, detail=''):
    print(('ok   ' if ok else 'FAIL ') + name + ('  ' + detail if detail else ''))
    if not ok: fails.append(name)
def riff(t, path, bars, stretch, shift=0, rev=0):   # what deck.js sends for a loop
    return [f'wav {t} {path}', f'cmd p {t} 22 0', f'cmd p {t} 24 {bars / 16}', f'cmd p {t} 23 {stretch}', f'cmd p {t} 25 {(60 - shift) / 127}', f'cmd p {t} 26 {rev}', f'cmd blk bars {t} 0 {bars}', f'cmd nclear {t} 0 0', f'cmd n {t} 0 0 {bars * 384} 60 0.9']
sine = os.path.join(TMP, 'sine.wav'); t = np.arange(4 * 48000) / 48000; wav_write(sine, 0.5 * np.sin(2 * np.pi * 440 * t))
clk = os.path.join(TMP, 'click.wav'); c = np.zeros(4 * 48000)
for b in range(8): c[b * 24000:b * 24000 + 300] = 0.8 * np.sin(2 * np.pi * 1500 * np.arange(300) / 48000)   # eight clicks, 120 BPM, two bars
wav_write(clk, c)
FX0 = ['cmd m 11 0.8', 'cmd m 10 0.17', 'cmd m 7 0', 'cmd m 8 0']
# 1. a loop that already fits plays untouched
x = run(FX0 + ['cmd bpm 120'] + riff(0, sine, 2, 0) + ['cmd pl add 0 0 0 0', 'cmd play'], 4 * 48000); check('loop at its own tempo keeps its pitch', abs(freq(x[24000:96000]) - 440) < 1.5, f'{freq(x[24000:96000]):.1f} Hz')
check('and lasts its two bars', np.abs(x[int(3.7 * 48000):int(3.9 * 48000)]).max() > 0.02)
# 2. stretched to a faster song: same pitch, clicks on the new beat
x = run(FX0 + ['cmd bpm 150'] + riff(0, sine, 2, 1) + ['cmd pl add 0 0 0 0', 'cmd play'], int(3.2 * 48000)); f = freq(x[24000:96000]); check('stretched loop keeps its pitch', abs(f - 440) < 3, f'{f:.1f} Hz')
x = run(FX0 + ['cmd bpm 150'] + riff(0, clk, 2, 1) + ['cmd pl add 0 0 0 0', 'cmd play'], int(3.2 * 48000)); env = np.abs(x); beat = 0.4 * 48000; worst = 0
for b in range(8):
    a = int(b * beat); seg = env[max(0, a - 2400):a + 2400]; worst = max(worst, abs(np.argmax(seg) - (a - max(0, a - 2400))) / 48.0) if seg.max() > 0.02 else 999
check('stretched loop lands on the beat', worst < 25, f'worst click is {worst:.1f} ms off')
# 3. moved to the song key: up three semitones, with and without stretching
for st, nm in ((1, 'stretched'), (0, 'one-shot')):
    lines = FX0 + ['cmd bpm 150'] + (riff(0, sine, 2, 1, 3) if st else [f'wav 0 {sine}', 'cmd p 0 22 0', 'cmd p 0 24 0', 'cmd p 0 23 0', f'cmd p 0 25 {57 / 127}', 'cmd n 0 0 0 24 60 0.9']) + ['cmd pl add 0 0 0 0', 'cmd play']
    x = run(lines, 2 * 48000); f = freq(x[12000:60000]); want = 440 * 2 ** (3 / 12); check(f'{nm} riff moved +3 semitones', abs(f - want) < 4, f'{f:.1f} Hz, want {want:.1f}')
# 4. tape speed: the pitch moves with the tempo
x = run(FX0 + ['cmd bpm 150'] + riff(0, sine, 2, 0) + ['cmd pl add 0 0 0 0', 'cmd play'], 2 * 48000); f = freq(x[12000:60000]); check('tape loop speeds up with the song', abs(f - 550) < 4, f'{f:.1f} Hz, want 550.0')
# 5. joining a loop in its second bar sounds at once, and at the right place
x = run(FX0 + ['cmd bpm 120'] + riff(0, clk, 2, 1) + ['cmd pl add 0 0 0 0', 'cmd seek 1', 'cmd play'], 48000); k = np.argmax(np.abs(x) > 0.05); check('a loop joined half-way plays straight away', 0 <= k < 1500 and np.abs(x).max() > 0.1, f'first sound after {k / 48:.1f} ms')
# 6. backwards and stretched still plays
x = run(FX0 + ['cmd bpm 150'] + riff(0, sine, 2, 1, 0, 1) + ['cmd pl add 0 0 0 0', 'cmd play'], 2 * 48000); check('reversed stretched loop sounds', np.abs(x[12000:]).max() > 0.1 and abs(freq(x[12000:60000]) - 440) < 4)
# 7. the starter sounds: found as loops of the right length
st = os.path.join(ROOT, 'app/src/main/assets/starter')
for nm, bars in (('KICK 4x4 130', 2), ('PAD Am 130', 8), ('ACID Am 130', 4)):
    p = subprocess.run([HOST, 'serve', os.path.join(ROOT, 'app/src/main/assets/blank.smx')], input=f'wav 0 {os.path.join(st, nm + ".wav")}\ncmd smpinfo 0\n', capture_output=True, text=True); secs = float(p.stdout.split('\n')[1].split(';')[0]); check(f'{nm} is {bars} bars at 130', abs(secs * 130 / 240 - bars) < 0.01, f'{secs:.3f} s')
print('ALL GOOD' if not fails else f'{len(fails)} FAILED'); sys.exit(1 if fails else 0)
