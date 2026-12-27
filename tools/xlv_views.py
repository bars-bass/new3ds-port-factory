"""python tools/xlv_views.py ФАЙЛ.xlv ЧИСЛО [ДАЛЬ] – подбирает точки съёмки на высоте героя: над полом, с открытой далью. Печатает команды автотеста."""
import math, struct, sys
import numpy as np
np.seterr(all='ignore'); d = open(sys.argv[1], 'rb').read(); want = int(sys.argv[2]); far = float(sys.argv[3]) if len(sys.argv) > 3 else 25; p = 8
for _ in range(struct.unpack_from('<I', d, 4)[0]): p += 12 + struct.unpack_from('<I', d, p + 8)[0]
nv, ni = struct.unpack_from('<2I', d, p); p += 8; V = np.frombuffer(d, [('p', '<f4', 3), ('r', 'V12')], nv, p)['p']; p += nv * 24
I = np.frombuffer(d, '<u2', ni, p); p += ni * 2; nb, = struct.unpack_from('<I', d, p); p += 8; T = []
for k in range(nb):
    _, fv, fi, n = struct.unpack_from('<i3I', d, p + 44 * k)
    if not struct.unpack_from('<I', d, p + 44 * k + 40)[0]: T.append(V[I[fi:fi + n].astype(int) + fv].reshape(-1, 3, 3))
T = np.concatenate(T).astype('f8'); A, B, C = T[:, 0], T[:, 1], T[:, 2]; N = np.cross(B - A, C - A); L = np.linalg.norm(N, axis=1); up = np.abs(N[:, 1]) > .7 * L
def hit(o, r):
    r = np.array(r); e1, e2 = B - A, C - A; h = np.cross(r, e2); f = 1 / (e1 * h).sum(1); s = o - A; u = f * (s * h).sum(1); q = np.cross(s, e1); v = f * (q @ r); t = f * (e2 * q).sum(1)
    t = t[(u >= 0) & (v >= 0) & (u + v <= 1) & (t > .05)]; return t.min() if len(t) else 1e9
rng = np.random.default_rng(5); w = np.where(up, L, 0); best = []
for k in rng.choice(len(T), 160, p=w / w.sum()):
    o = T[k].mean(0) + (0, 3.5, 0)
    if hit(o, (0., 1., 0.)) < 1e9: continue                       # под крышей или под землёй
    for yaw in rng.uniform(0, 2 * math.pi, 2):
        c = [hit(o, (math.sin(yaw + q), -.02, math.cos(yaw + q))) for q in (-.3, 0, .3)]
        if max(c) < 1e8: best.append((abs(min(c) - far), *o, yaw))
best.sort(); pick = []
for b in best:
    if all(math.dist(b[1:4], q[1:4]) > 40 for q in pick): pick.append(b)
    if len(pick) == want: break
for b in pick: print(f'cam {b[1]:.1f} {b[2]:.1f} {b[3]:.1f} {b[4]:.2f} -0.06')
