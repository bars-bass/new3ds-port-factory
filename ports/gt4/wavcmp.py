"""python ports/gt4/wavcmp.py ЭТАЛОН.wav НАШ.wav – сверка звука без прослушивания: громкость, спектр и левый/правый канал по кускам 0.25 с."""
import sys, wave
import numpy as np
sys.stdout.reconfigure(encoding='utf-8')
def load(p):
    w = wave.open(p); return np.frombuffer(w.readframes(w.getnframes()), '<i2').reshape(-1, 2).astype(float) / 32768
a, b = load(sys.argv[1]), load(sys.argv[2]); n = 12000; k = min(len(a), len(b)) // n
db = lambda x: 20 * np.log10(max(x, 1e-6)); rows = []
edges = np.geomspace(60, 12000, 19); f = np.fft.rfftfreq(n, 1 / 48000)
for i in range(k):
    x, y = a[i * n:(i + 1) * n], b[i * n:(i + 1) * n]
    X, Y = (np.abs(np.fft.rfft(s.mean(1) * np.hanning(n))) ** 2 for s in (x, y))
    bx, by = (np.array([10 * np.log10(P[(f >= l) & (f < h)].sum() + 1e-9) for l, h in zip(edges, edges[1:])]) for P in (X, Y))
    peak = lambda P: f[np.argmax(P * (f > 50))]
    rows.append((db(y.std()) - db(x.std()), np.corrcoef(bx, by)[0, 1], np.abs(by - bx).mean(), peak(X), peak(Y), db(x.std())))
r = np.array(rows); loud = r[r[:, 5] > -50]
print(f'кусков {len(loud)}: громкость наш/эталон {np.median(loud[:, 0]):+.1f} дБ (90% в пределах {np.percentile(np.abs(loud[:, 0]), 90):.1f}), форма спектра {np.median(loud[:, 1]):.3f} (хуже всего {loud[:, 1].min():.3f}), разница полос {np.median(loud[:, 2]):.1f} дБ')
same = np.abs(loud[:, 3] - loud[:, 4]) <= np.maximum(8, loud[:, 3] * .03); print(f'главный тон совпал в {same.mean() * 100:.0f}% кусков')
