"""python ports/burnout3/sound_check.py – разбор sound.raw (запуск с флагом pcm.txt=600) без динамиков: громкость, обрезка, тишина и совпадение с песней из .ima/.xwb."""
import sys
from pathlib import Path
import numpy as np
root = Path(__file__).resolve().parents[2]; a = np.fromfile(root / 'build/azahar-b3/user/sdmc/3ds/burnout3/sound.raw', '<i2'); a = a[:len(a) // 2 * 2].reshape(-1, 2).astype(float); n = len(a) // 48000; print('секунд', n)
for t in range(0, n, int(sys.argv[1]) if sys.argv[1:] and sys.argv[1].isdigit() else 5):
    c = a[t * 48000:(t + 1) * 48000]; m = abs(c).max(1); z = np.flatnonzero(np.diff(np.concatenate([[0], (m < 4).astype(int), [0]]))); L = (z[1::2] - z[::2]).max() if len(z) else 0
    print(f'{t:4} с: громкость {np.sqrt((c ** 2).mean()):6.0f}, пик {abs(c).max():6.0f}, обрезано {100 * (abs(c) >= 32767).mean():.2f}%, самая длинная дыра {L / 48:.0f} мс, скачков {(abs(np.diff(c[:, 0])) > 12000).sum()}')
def songs(): # песни из журнала против оригинала с диска
    import re, subprocess, music
    here = Path(__file__).resolve().parent; t = (here / 'build/run.txt').read_text(encoding='utf-8', errors='replace')
    def xc(x, y):
        k = 1 << int(np.ceil(np.log2(len(x) + len(y)))); c = np.fft.irfft(np.fft.rfft(y, k) * np.conj(np.fft.rfft(x, k)), k)[:len(y) - len(x)]; s = np.concatenate([[0], np.cumsum(y * y)]); e = np.sqrt(np.maximum(s[len(x):-1] - s[:-len(x) - 1], 1) * (x * x).sum()) + 1; q = c / e[:len(c)]; i = int(np.argmax(q)); return i, q[i]
    for f, p in dict.fromkeys(re.findall(r'МУЗЫКА: ux0:data/burnout3/(\S+)\.ima, место (\d+): \d', t)):
        b = (here / 'build/disc' / (f + '.xwb')).read_bytes(); w = next(x for x in music.waves(b) if x[0] == int(p))
        r = subprocess.run([str(music.tool()), '-v', 'error', '-t', '60', '-f', 'asf', '-i', 'pipe:0', '-ac', '1', '-ar', '48000', '-f', 's16le', 'pipe:1'], input=b[w[0]:w[0] + w[1]], capture_output=True, timeout=30).stdout; y = np.frombuffer(r, '<i2').astype(float); best = (0, 0, 0)
        for s in range(0, n - 1, 4):
            x = a[s * 48000:(s + 1) * 48000].mean(1)
            if x.std() > 5 and len(y) > 96000: i, v = xc(x, y); best = max(best, (v, s, i / 48000))
        print(f'{f} {p}: лучшее совпадение {best[0]:.3f} (запись {best[1]} с, место в песне {best[2]:.2f} с)')
if '--songs' in sys.argv: songs()
