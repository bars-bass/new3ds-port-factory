"""python tools/speech_who.py ПАПКА_ИГРЫ lines.json ВЫХОД.json — приметы голоса каждой оригинальной реплики: высота и тембр (чтобы понять, кто говорит). Только чтение и числа."""
import json, sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).parent)); from rws2wav import segments
def feat(x, r=44100):
    x = x[::4].astype(float) / 32768; r //= 4; N, H = 512, 220; w = np.hanning(N); F = np.stack([x[i:i + N] for i in range(0, max(1, len(x) - N), H)]) if len(x) > N else np.zeros((1, N)); e = (F ** 2).mean(1); F = F[e > e.max() * .02] * w
    P = abs(np.fft.rfft(F, 1024)) ** 2; A = np.fft.irfft(P, axis=1)[:, :300]; lo, hi = r // 400, r // 70; k = A[:, lo:hi].argmax(1) + lo; v = A[np.arange(len(A)), k] / A[:, 0]; f0 = r / k[v > .45] if (v > .45).any() else np.array([0.])
    mel = 700 * (10 ** (np.linspace(0, 2595 * np.log10(1 + 5000 / 700), 28) / 2595) - 1); b = np.floor(1025 * mel / r).astype(int); M = np.stack([P[:, b[i]:max(b[i] + 1, b[i + 2])].mean(1) for i in range(26)], 1); L = np.log(M + 1e-9); C = L @ np.cos(np.pi / 26 * (np.arange(26)[:, None] + .5) * np.arange(1, 16))
    return [round(float(v), 3) for v in (np.median(f0), np.percentile(f0, 90), *C.mean(0), *C.std(0))]
def one(a): f, ids = a; return [(i, feat(x)) for i, (*_, x) in zip(ids, segments(f))]
if __name__ == '__main__':
    g = Path(sys.argv[1]); L = json.loads(Path(sys.argv[2]).read_text(encoding='utf-8')); J = {}
    for o in L: J.setdefault(g / f"LVL{o['level']:03}/WINAS/SPEECH/0/0_WIN{o['talk']}.RWS", []).append(o['id'])
    with ProcessPoolExecutor(4) as p: R = dict(sum(p.map(one, J.items()), []))
    Path(sys.argv[3]).write_text(json.dumps(R), encoding='utf-8'); print(len(R), 'реплик')
