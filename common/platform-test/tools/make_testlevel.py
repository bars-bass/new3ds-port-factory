"""Тестовая сцена «Полигон» для проверки оболочки. Вся геометрия и текстуры нарисованы здесь, данных игры нет."""
import math, struct, sys
from pathlib import Path
import numpy as np

rng = np.random.default_rng(7)
SUN = np.array([0.45, 0.8, 0.4]) / np.linalg.norm([0.45, 0.8, 0.4])
MORTON = [sum(((x >> i & 1) << 2 * i) | ((y >> i & 1) << 2 * i + 1) for i in range(3)) for y in range(8) for x in range(8)]

def rgb565(img):
    """HxWx3 0..255 -> плитки 8x8 в порядке PICA (строки снизу вверх)."""
    img = np.clip(img, 0, 255).astype(np.uint16)[::-1]
    h, w = img.shape[:2]
    px = (img[..., 0] >> 3 << 11) | (img[..., 1] >> 2 << 5) | (img[..., 2] >> 3)
    out = np.zeros(w * h, np.uint16)
    for ty in range(0, h, 8):
        for tx in range(0, w, 8):
            t = (ty // 8 * (w // 8) + tx // 8) * 64
            out[[t + m for m in MORTON]] = px[ty:ty + 8, tx:tx + 8].reshape(-1)
    return out.tobytes()

def noise(n, octaves=4):
    out = np.zeros((n, n))
    for o in range(octaves):
        s = 4 << o
        g = rng.random((s, s)); i = np.arange(n) * s / n; a = i.astype(int); f = i - a; b = (a + 1) % s
        f = f * f * (3 - 2 * f)
        top = g[a][:, a] * (1 - f) + g[a][:, b] * f; bot = g[b][:, a] * (1 - f) + g[b][:, b] * f
        out += (top * (1 - f)[:, None] + bot * f[:, None]) / 2 ** o
    return (out - out.min()) / (out.max() - out.min())

def mix(a, b, t): return np.array(a) * (1 - t[..., None]) + np.array(b) * t[..., None]

def textures():
    n = 128
    y, x = np.mgrid[0:n, 0:n]
    grass = mix((70, 118, 38), (136, 172, 62), noise(n, 5))
    dirt = mix((150, 112, 66), (200, 164, 108), noise(n, 5))
    row = y // 32; bx = (x + row % 2 * 32) % 64
    stone = mix((150, 142, 128), (206, 198, 180), noise(n)) * np.where((y % 32 < 3) | (bx < 3), .55, 1)[..., None]
    wood = mix((112, 72, 38), (168, 116, 64), noise(n)) * np.where(x % 32 < 2, .5, .88 + .12 * np.sin(x * .9 + noise(n) * 6))[..., None]
    thatch = mix((168, 126, 52), (228, 190, 96), (np.sin(x * .8 + noise(n) * 9) + 1) / 2) * np.where(y % 32 < 4, .7, 1)[..., None]
    return [grass, dirt, stone, wood, thatch]
GRASS, DIRT, STONE, WOOD, THATCH = range(5)

class Mesh:
    def __init__(s): s.b = {}
    def tri(s, tex, p, uv, col=(255, 255, 255), a=255):
        p = [np.array(q, float) for q in p]; n = np.cross(p[1] - p[0], p[2] - p[0]); l = np.linalg.norm(n)
        if l < 1e-9: return
        k = .56 + .5 * max(0, float(n @ SUN) / l)
        v, i = s.b.setdefault((tex, a < 255), ([], []))
        for q, t in zip(p, uv): i.append(len(v)); v.append((*q, *[min(255, int(c * k)) for c in col], a, *t))
    def quad(s, tex, p, uv=((0, 0), (1, 0), (1, 1), (0, 1)), **k):
        s.tri(tex, (p[0], p[1], p[2]), (uv[0], uv[1], uv[2]), **k); s.tri(tex, (p[0], p[2], p[3]), (uv[0], uv[2], uv[3]), **k)
    def box(s, tex, lo, hi, rep=2., **k):
        (x0, y0, z0), (x1, y1, z1) = lo, hi; w, h, d = (x1 - x0) / rep, (y1 - y0) / rep, (z1 - z0) / rep
        def r(a, b): return ((0, 0), (a, 0), (a, b), (0, b))
        s.quad(tex, ((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)), r(w, h), **k)
        s.quad(tex, ((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)), r(w, h), **k)
        s.quad(tex, ((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)), r(d, h), **k)
        s.quad(tex, ((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)), r(d, h), **k)
        s.quad(tex, ((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0)), r(w, d), **k)
        s.quad(tex, ((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)), r(w, d), **k)
    def lathe(s, tex, c, prof, seg=12, rep=2., **k):
        """prof: список (радиус, высота) снизу вверх."""
        for i in range(seg):
            a, b = 2 * math.pi * i / seg, 2 * math.pi * (i + 1) / seg
            for (r0, y0), (r1, y1) in zip(prof, prof[1:]):
                P = lambda r, t, y: (c[0] + r * math.sin(t), c[1] + y, c[2] + r * math.cos(t))
                u0, u1 = i * max(r0, r1) * 2 * math.pi / seg / rep, (i + 1) * max(r0, r1) * 2 * math.pi / seg / rep
                s.quad(tex, (P(r0, a, y0), P(r0, b, y0), P(r1, b, y1), P(r1, a, y1)), ((u0, y0 / rep), (u1, y0 / rep), (u1, y1 / rep), (u0, y1 / rep)), **k)

world, grounds, items, models = [], [], [], []

def height(x, z):
    r = math.hypot(x, z); edge = max(0, r - 34)
    return .35 * math.sin(x * .16) * math.cos(z * .13) * min(1, max(0, (r - 10) / 8)) + edge * edge * .035

def terrain(N=40, S=2.4):
    H = [[height((i - N / 2) * S, (j - N / 2) * S) for i in range(N + 1)] for j in range(N + 1)]
    P = lambda i, j: ((i - N / 2) * S, H[j][i], (j - N / 2) * S)
    for cj in range(0, N, 10):
        for ci in range(0, N, 10):                      # участок 10x10 клеток: отсечение по камере
            m, v, t = Mesh(), [], []
            for j in range(cj, cj + 10):
                for i in range(ci, ci + 10):
                    q = [P(i, j + 1), P(i + 1, j + 1), P(i + 1, j), P(i, j)]
                    cx, cz = q[0][0] + S / 2, q[0][2] - S / 2
                    path = abs(cx - 3 * math.sin(cz * .12)) < 2.6 or math.hypot(cx, cz) < 9
                    m.quad(DIRT if path else GRASS, q, [(p[0] / 6, -p[2] / 6) for p in q], col=(255, 255, 250) if path else (225, 240, 215))
                    b = len(v); v += q; t += [b, b + 1, b + 2, b, b + 2, b + 3]
            world.append(m); grounds.append((v, t, []))

def solid_box(tex, lo, hi, **k):
    m = Mesh(); m.box(tex, lo, hi, **k); world.append(m)
    c = [(lo[0], hi[1], hi[2]), (hi[0], hi[1], hi[2]), (hi[0], hi[1], lo[2]), (lo[0], hi[1], lo[2])]
    grounds.append((c, [0, 1, 2, 0, 2, 3], [(i, (i + 1) % 4, lo[1] - hi[1], -.1) for i in range(4)]))

def ring_wall(c, r, h, seg=12):
    v = [(c[0] + r * math.sin(2 * math.pi * i / seg), c[1], c[2] + r * math.cos(2 * math.pi * i / seg)) for i in range(seg)]
    grounds.append((v, [], [(i, (i + 1) % seg, 0., h) for i in range(seg)]))

def hut(x, z, r):
    y = height(x, z) - .3; m = Mesh()
    m.lathe(STONE, (x, y, z), [(r, 0), (r, 2.6)], 14)
    m.lathe(THATCH, (x, y, z), [(r + .8, 2.3), (r * .55, 4.1), (.01, 5.4)], 14)
    a = math.atan2(-x, -z); f, s = np.array([math.sin(a), 0, math.cos(a)]), np.array([math.cos(a), 0, -math.sin(a)])
    o = np.array([x, y, z]) + f * (r + .04)
    m.quad(WOOD, (o - s * .75, o + s * .75, o + s * .75 + [0, 2.1, 0], o - s * .75 + [0, 2.1, 0]), col=(200, 170, 140))
    world.append(m); ring_wall((x, y, z), r + .1, 4)

def tree(x, z, k):
    y = height(x, z); m = Mesh()
    m.lathe(WOOD, (x, y - .2, z), [(.38 * k, 0), (.26 * k, 2.6 * k)], 7)
    m.lathe(GRASS, (x, y + 2 * k, z), [(.1, 0), (1.9 * k, .7 * k), (2.1 * k, 1.7 * k), (1.2 * k, 3 * k), (.01, 3.6 * k)], 9, col=(150, 215, 110))
    world.append(m); ring_wall((x, y - .2, z), .45 * k, 3, 6)

def palisade(r=33, n=96, gate=(-.13, .13)):
    v, w = [], []
    for s in range(8):
        m = Mesh()
        for i in range(n // 8 * s, n // 8 * (s + 1)):
            a = 2 * math.pi * i / n - math.pi
            if gate[0] < a < gate[1]: continue
            x, z = r * math.sin(a), r * math.cos(a)
            m.lathe(WOOD, (x, height(x, z) - .3, z), [(.95, 0), (.95, 3.4), (.01, 4.5)], 6, col=(235, 225, 210))
        world.append(m)
    for i in range(n):
        a = 2 * math.pi * i / n - math.pi; v.append((r * math.sin(a), -1., r * math.cos(a)))
        if not (gate[0] < a < gate[1] or gate[0] < a + 2 * math.pi / n < gate[1]): w.append((i, (i + 1) % n, 0., 9.))
    grounds.append((v, [], w))

def figure(name, size, girth, shirt, trousers, hair, helmet, stripes=False):
    skin, parts = (238, 182, 140), []
    def part(kind, pivot, build): m = Mesh(); build(m); parts.append((m, pivot, kind))
    leg, body, rad = .55 * size, .75 * size, .3 * girth
    def torso(m):
        prof = [(rad * .75, 0), (rad, body * .35), (rad * .85, body * .75), (rad * .45, body)]
        if stripes:
            for i in range(6):
                a, b = i / 6 * body * .55, (i + 1) / 6 * body * .55; rr = lambda y: rad * (.75 + .3 * math.sin(y / body * math.pi))
                m.lathe(-1, (0, leg, 0), [(rr(a), a), (rr(b), b)], 12, col=(240, 240, 240) if i % 2 else trousers)
            m.lathe(-1, (0, leg, 0), [(rad * 1.02, body * .55), (rad * .8, body * .8), (rad * .4, body)], 12, col=skin)
        else:
            m.lathe(-1, (0, leg, 0), prof, 12, col=shirt)
            m.lathe(-1, (0, leg, 0), [(rad * 1.04, body * .3), (rad * 1.04, body * .42)], 12, col=(70, 150, 60))
        hy, hr = leg + body - .02, .24 * size ** .5
        m.lathe(-1, (0, hy, 0), [(.02, 0), (hr * .9, hr * .4), (hr, hr), (hr * .75, hr * 1.7), (.01, hr * 2)], 12, col=skin)
        m.lathe(-1, (0, hy + hr * .75, -hr * .98), [(.01, -.1), (.1, 0), (.01, .1)], 7, col=(244, 160, 120))                       # нос
        for s in (-1, 1): m.box(-1, (s * .13 - .12, hy + hr * .42, -hr * 1.12), (s * .13 + .12, hy + hr * .62, -hr * .8), col=hair)      # усы
        m.lathe(-1, (0, hy + hr * 1.25, 0), [(hr * 1.06, 0), (hr * .95, hr * .55), (.01, hr * 1.05)], 12, col=helmet)
        for s in (-1, 1):
            if name != 'roman': m.box(-1, (s * hr - .03, hy + hr * 1.5, -.08), (s * hr + .03, hy + hr * 2.5, .1), col=(250, 250, 250))  # крылья
        if name == 'roman': m.box(-1, (-.04, hy + hr * 2, -.25), (.04, hy + hr * 2.7, .25), col=(200, 40, 30))                     # гребень
    part(0, (0, 0, 0), torso)
    for s, k in ((-1, 1), (1, 2)):
        part(k, (s * (rad * .82 + .07), leg + body * .82, 0), lambda m: m.lathe(-1, (0, 0, 0), [(.01, .06), (.1 * size, -.05), (.08 * size, -body * .7), (.1 * size, -body * .85), (.01, -body * .95)][::-1], 7, col=skin))
    for s, k in ((-1, 3), (1, 4)):
        def l(m):
            m.lathe(-1, (0, 0, 0), [(.12 * size, -leg + .1), (.14 * size, .05)], 8, col=trousers)
            m.box(-1, (-.11 * size, -leg, -.24 * size), (.11 * size, -leg + .14, .1 * size), col=(110, 66, 34))
        part(k, (s * rad * .42, leg, 0), l)
    models.append((name, parts))

def prop(name, build): m = Mesh(); build(m); models.append((name, [(m, (0, 0, 0), 0)]))

def build():
    terrain(); palisade()
    for i in range(9):
        if i == 4: continue
        a = 2 * math.pi * i / 9 + math.pi; hut(21 * math.sin(a), 21 * math.cos(a), 2.7 + .4 * (i % 3))
    for x, z, k in ((9, 11, 1.2), (-10, 9, 1), (12, -10, 1.1), (-13, -11, 1.3), (27, 6, 1), (-27, -5, 1.1), (7, 29, 1), (-29, 9, .9)): tree(x, z, k)
    for i in range(6): solid_box(STONE, (13.5 - 1.6 * i - 1.6, -.6, -3.2), (13.5 - 1.6 * i, .5 + .5 * i, 0))     # лестница
    solid_box(STONE, (-1, -.6, -5.4), (3.9, 3.2, 0)); solid_box(WOOD, (-9, -.6, 2), (-7, 1.2, 4)); solid_box(WOOD, (-6.6, -.6, 2.4), (-5.2, .9, 3.8))
    m = Mesh(); m.quad(-1, ((-19, .22, 16), (-11, .22, 16), (-11, .22, 9), (-19, .22, 9)), col=(70, 140, 200), a=150); world.append(m)  # прозрачность
    items.extend([(1, (0, 1, 13), 0., 0), (1, (1.6, 1, 14), 0., 1), (2, (0, 1, -14), math.pi, 6), (2, (14, 1, 10), math.pi / 2, 4), (2, (1, 1, 36), 0., 6), (4, (1.4, 3.9, -2.6), 0., 0)])
    items.extend((3, (3 * math.sin(z * .12), height(0, z) + .5, z), 0., 0) for z in range(-6, 9, 3) if not -6 < z < 1)
    figure('asterix', .92, 1.0, (32, 32, 38), (200, 34, 30), (240, 200, 60), (225, 225, 235))
    figure('obelix', 1.25, 2.15, (0, 0, 0), (60, 110, 200), (214, 96, 34), (150, 120, 80), stripes=True)
    figure('roman', 1.0, 1.1, (190, 44, 36), (238, 182, 140), (90, 60, 40), (222, 180, 60))
    prop('helmet', lambda m: m.lathe(-1, (0, .3, 0), [(.32, 0), (.3, .2), (.01, .42)], 10, col=(236, 190, 60)))
    prop('potion', lambda m: m.lathe(-1, (0, .2, 0), [(.01, 0), (.3, .12), (.3, .4), (.1, .55), (.1, .75), (.01, .76)], 10, col=(80, 220, 120)))

def save(path):
    out, vb, ib, batches = bytearray(), bytearray(), bytearray(), []; nv = ni = 0
    def add(mesh):
        nonlocal nv, ni; ids = []
        for (tex, alpha), (v, i) in mesh.b.items():
            assert len(v) < 65536
            p = np.array([q[:3] for q in v]); batches.append(struct.pack('<iIII6fI', tex, nv, ni, len(i), *p.min(0), *p.max(0), int(alpha))); ids.append(len(batches) - 1)
            for q in v: vb.extend(struct.pack('<3f4B2f', *q))
            ib.extend(struct.pack(f'<{len(i)}H', *i)); nv += len(v); ni += len(i)
        return ids
    for m in world: add(m)
    nw = len(batches); mods = []
    for name, parts in models: mods.append((name, [(b, piv, k) for m, piv, k in parts for b in add(m)]))
    out += b'XLV1'; T = textures(); out += struct.pack('<I', len(T))
    for t in T: d = rgb565(t); out += struct.pack('<HHII', t.shape[1], t.shape[0], 3, len(d)) + d
    out += struct.pack('<II', nv, ni) + vb + ib + struct.pack('<II', len(batches), nw) + b''.join(batches) + struct.pack('<I', len(grounds))
    for v, t, w in grounds:
        lo = [min(q[k] for q in v) for k in range(3)]; hi = [max(q[k] for q in v) for k in range(3)]
        out += struct.pack('<6fI', *lo, *hi, len(v)) + b''.join(struct.pack('<3f', *q) for q in v) + struct.pack(f'<I{len(t)}H', len(t) // 3, *t)
        out += struct.pack('<I', len(w)) + b''.join(struct.pack('<HHff', *q) for q in w)
    out += struct.pack('<I', len(mods))
    for name, parts in mods: out += name.encode().ljust(32, b'\0') + struct.pack('<I', len(parts)) + b''.join(struct.pack('<I3fI', b, *p, k) for b, p, k in parts)
    out += struct.pack('<I', len(items)) + b''.join(struct.pack('<I3ffI', t, *p, y, n) for t, p, y, n in items)
    Path(path).write_bytes(out); print(f'{path}: {len(out) >> 10} КБ, вершин {nv}, пакетов {len(batches)}, стен {sum(len(g[2]) for g in grounds)}')

build(); save(sys.argv[1])
Path(sys.argv[1]).with_suffix('.ini').write_text('name=Полигон (проверка порта)\n', encoding='utf-8')
