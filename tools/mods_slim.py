"""python tools/mods_slim.py ОТКУДА КУДА [ФАЙЛ ...] – облегчает уровни мода (LVLnnn/*.KWN) под память New 3DS. Исходные файлы только читаются.
Без потерь: одинаковые вершины сливаются, нормали убираются там, где у модели нет ни освещения, ни отражений.
С потерей: KEEP=0.4 – модели тяжелее 300 треугольников упрощаются до этой доли (meshoptimizer в tools/_src, собран zig); длинные звуки идут в 11 кГц, остальные не выше 22 кГц; картинки больше 512 точек по стороне уменьшаются до 512x256 (экран консоли 400x240).
Модели с костями (враги, герои) не трогаются. Перед правкой каждый файл собирается без изменений и сверяется с исходным."""
import ctypes, os, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image
ORDER = [0, 9, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14]
U = lambda f, d, p: struct.unpack_from('<' + f, d, p)
def load(d):
    """файл -> (шапка, [(категория, [(класс, приставка, [объекты])])], хвост); LVL мода начинается с "Asterix " и открытых полей"""
    p = 0
    def g(f):
        nonlocal p
        v = U(f, d, p)[0]; p += struct.calcsize('<' + f); return v
    lvl = d[:8] == b'Asterix '; cnt = []; inst = {}
    if lvl: p = 17
    for c in range(15):
        L = []
        for k in range(g('H')):
            if lvl: g('H'); L.append(g('H')); inst[c, k] = g('B')
            else: L.append(g('H'))
        cnt.append(L)
    if lvl: p += 8
    head = d[:p]; cats = []
    for c in ORDER:
        n, nxt, K = g('H'), g('I'), []
        for k, m in enumerate(cnt[c]):
            if not m: continue
            nc = g('I'); st = b''; O = []
            if not lvl or inst[c, k]: st = d[p:p + 2]; p += 2
            for _ in range(m): e = g('I'); O.append(d[p:e]); p = e
            assert p == nc; K.append((k, st, O))
        assert p == nxt and len(K) == n; cats.append((c, K))
    return head, cats, d[p:]
def save(head, cats, tail):
    o = bytearray(head)
    for c, K in cats:
        o += struct.pack('<H', len(K)); a = len(o); o += bytes(4)
        for k, st, O in K:
            b = len(o); o += bytes(4) + st
            for x in O: o += struct.pack('<I', len(o) + 4 + len(x)); o += x
            struct.pack_into('<I', o, b, len(o))
        struct.pack_into('<I', o, a, len(o))
    return bytes(o + tail)
def chunk(t, v, b): return struct.pack('<3I', t, len(b), v) + b
def kids(d, p, e):
    L = []
    while p < e: t, n, v = U('3I', d, p); L.append((t, v, p + 12, p + 12 + n)); p += 12 + n
    assert p == e; return L
_mo = None; OPT = int(os.environ.get('OPT', '1')); KEEP = float(os.environ.get('KEEP', '1')); ERR = float(os.environ.get('ERR', '.004'))      # KEEP – какую долю треугольников оставить крупным моделям, ERR – на сколько можно сдвинуть поверхность (доля размера модели)
def simplify(pos, attr, w, idx):
    """индексы треугольников -> меньше индексов по тем же вершинам; края модели стоят на месте, чтобы не было щелей с соседями"""
    global _mo
    if _mo is None: _mo = ctypes.CDLL(str(Path(__file__).resolve().parent / '_src/meshoptimizer/meshopt.dll')); _mo.meshopt_simplifyWithAttributes.restype = ctypes.c_size_t
    Z, F, P = ctypes.c_size_t, ctypes.c_float, lambda a: a.ctypes.data_as(ctypes.c_void_p); out = np.zeros(len(idx), 'u4'); idx = np.ascontiguousarray(idx, 'u4'); err = F()
    n = _mo.meshopt_simplifyWithAttributes(P(out), P(idx), Z(len(idx)), P(pos), Z(len(pos)), Z(12), P(attr), Z(4 * attr.shape[1]), P(w), Z(attr.shape[1]), None, Z(int(len(idx) * KEEP) // 3 * 3), F(ERR), ctypes.c_uint(OPT), ctypes.byref(err))
    return out[:n]
def lists(tri):
    """кусок BinMesh: простые списки треугольников по материалам"""
    ids = np.unique(tri[:, 2]); b = b''
    for mt in ids: q = tri[tri[:, 2] == mt][:, [1, 0, 3]].astype('<u4').ravel(); b += struct.pack('<2I', len(q), mt) + q.tobytes()
    return struct.pack('<3I', 0, len(ids), 3 * len(tri)) + b
def geometry(d, p, e, fx, st):
    """содержимое куска 0xF -> новое содержимое или None"""
    v = U('I', d, p - 4)[0]; K = kids(d, p, e); assert [k[0] for k in K] == [1, 8, 3]; X = kids(d, *K[2][2:])
    if [x[0] for x in X] not in ([], [0x50E]): return None           # кости и прочее, что нумерует вершины
    a = K[0][2]; fl, nt, nv, nm = U('4I', d, a); q = a + 16
    if fl >> 24 & 1 or nm != 1 or not nv or nv > 65535: return None
    arr = []; ns = fl >> 16 & 255 or (2 if fl & 0x80 else 1 if fl & 4 else 0)
    if fl & 8: arr.append(np.frombuffer(d, 'u1', nv * 4, q).reshape(nv, 4)); q += nv * 4
    for _ in range(ns): arr.append(np.frombuffer(d, 'u1', nv * 8, q).reshape(nv, 8)); q += nv * 8
    tri = np.frombuffer(d, '<u2', nt * 4, q).reshape(nt, 4).copy(); q += nt * 8; sph = d[q:q + 16]; hv, hn = U('2I', d, q + 16); q += 24
    if not hv: return None
    pos = np.frombuffer(d, 'u1', nv * 12, q).reshape(nv, 12); q += nv * 12; nrm = None
    if hn: nrm = np.frombuffer(d, 'u1', nv * 12, q).reshape(nv, 12); q += nv * 12
    assert q == K[0][3]
    cut = 0
    if nrm is not None and not fx and not fl & 0x20 and not d.count(struct.pack('<I', 0x120), *K[1][2:]): nrm = None; fl &= ~0x10; cut = nv
    row = np.ascontiguousarray(np.hstack(arr + [pos] + ([nrm] if nrm is not None else [])))
    _, first, inv = np.unique(row.view([('', 'u1', row.shape[1])]).ravel(), return_index=True, return_inverse=True); inv = inv.ravel()
    if len(first) * 3 < nv and nv > 100: st['заготовок не тронуто'] += 1; return None if X else d[p:K[2][2] - 12] + chunk(3, K[2][1], chunk(0x50E, v, lists(tri)))      # повторена целиком много раз: в такую модель игра сама пишет вершины по номерам
    rank = np.argsort(np.argsort(first)); inv = rank[inv]; keep = np.sort(first)      # порядок вершин прежний, выпадают только повторы
    st['нормалей убрано'] += cut; st['вершин было'] += nv; st['вершин стало'] += len(keep); tri[:, [0, 1, 3]] = inv[tri[:, [0, 1, 3]]]
    arr = [x[keep] for x in arr]; pos = pos[keep]; nrm = nrm[keep] if nrm is not None else None; st['треугольников было'] += nt; m = bytearray(d[X[0][2]:X[0][3]]) if X else None
    if KEEP < 1 and nt > 300 and m is not None and len(np.unique(tri[:, 2])) <= U('I', m, 4)[0]:
        P3 = np.ascontiguousarray(pos).view('<f4').reshape(-1, 3); size = float(np.ptp(P3, axis=0).max()) or 1; at = []; w = []; k = 0
        if fl & 8: at.append(arr[0].astype('f4') / 255); w += [.5, .5, .5, .5]; k = 1
        for u in arr[k:]: at.append(np.ascontiguousarray(u).view('<f4').reshape(-1, 2)); w += [.3, .3]
        A = np.ascontiguousarray(np.hstack(at), 'f4') if at else np.zeros((len(P3), 1), 'f4'); w = np.array(w or [0], 'f4'); parts = []
        for mt in np.unique(tri[:, 2]):
            q = tri[tri[:, 2] == mt]; q = q[(q[:, 0] != q[:, 1]) & (q[:, 1] != q[:, 3]) & (q[:, 0] != q[:, 3])]; i = simplify(P3, A, w, q[:, [1, 0, 3]].ravel()).reshape(-1, 3)      # в файле порядок v2 v1 материал v3
            z = np.zeros((len(i), 4), '<u2'); z[:, 1], z[:, 0], z[:, 3], z[:, 2] = i[:, 0], i[:, 1], i[:, 2], mt; parts.append(z)
        new = np.vstack(parts)
        if len(new) and len(new) < nt * .9:                # иначе выигрыша нет, остаётся как было
            used = np.unique(new[:, [0, 1, 3]]); back = np.zeros(len(P3), 'i8'); back[used] = np.arange(len(used)); new[:, [0, 1, 3]] = back[new[:, [0, 1, 3]]]
            arr = [x[used] for x in arr]; pos = pos[used]; nrm = nrm[used] if nrm is not None else None; tri = new; nt = len(new); fl &= ~1; m = lists(new); inv = None; st['моделей упрощено'] += 1
    st['треугольников стало'] += nt; keep = slice(None); nk = len(pos)
    s = struct.pack('<4I', fl, nt, nk, 1) + b''.join(x[keep].tobytes() for x in arr) + tri.tobytes() + sph + struct.pack('<2I', 1, nrm is not None) + pos[keep].tobytes() + (nrm[keep].tobytes() if nrm is not None else b'')
    mats = d[K[1][2] - 12:K[1][3]]; s = chunk(1, K[0][1], s)
    if not X: return s + mats + chunk(3, K[2][1], chunk(0x50E, v, lists(tri)))      # без готового списка граней движок строит его сам, и очень долго
    if inv is None: return s + mats + chunk(3, K[2][1], chunk(0x50E, X[0][1], m))
    _, n, tot = U('3I', m, 0); r = 12
    for _ in range(n): c = U('I', m, r)[0]; r += 8; ix = np.frombuffer(m, '<u4', c, r); m[r:r + 4 * c] = inv[ix].astype('<u4').tobytes(); r += 4 * c
    assert r == len(m); return s + mats + chunk(3, K[2][1], chunk(0x50E, X[0][1], bytes(m)))
def model(d, st):
    """объект категории 10: внутри один или несколько атомиков (костюмы)"""
    fl = U('I', d, 4)[0]; o = bytearray(d[:8]); p = 8
    if fl & 0x80: return d
    n = 1
    if fl & 0x2000: n = U('I', d, 8)[0]; o += d[8:12]; p = 12
    for _ in range(n):
        t, s, v = U('3I', d, p)
        if t == 0xE: o += d[p:p + 12 + s]; p += 12 + s; t, s, v = U('3I', d, p)
        assert t == 0x14; e = p + 12 + s; K = kids(d, p + 12, e); body = b''
        fx = any(k[0] == 3 and d.count(struct.pack('<I', 0x120), k[2], k[3]) for k in K)
        for t2, v2, a, b in K:
            g = geometry(d, a, b, fx, st) if t2 == 0xF else None
            body += chunk(t2, v2, g) if g is not None else d[a - 12:b]
        o += chunk(0x14, v, body); p = e
    return bytes(o + d[p:])
def textures(d, st):
    n = U('I', d, 0)[0]; o = bytearray(d[:4]); p = 4
    for _ in range(n):
        t, s, v = U('3I', d, p + 44); assert t == 0x18; e = p + 56 + s; w, h, bpp, pitch = U('4I', d, p + 68)
        if bpp == 32 and max(w, h) > 512:
            px = np.frombuffer(d, 'u1', h * pitch, p + 84).reshape(h, pitch)[:, :w * 4].reshape(h, w, 4); W, H = 512, 256
            im = np.asarray(Image.fromarray(px, 'RGBA').resize((W, H), Image.LANCZOS)); v1 = U('I', d, p + 64)[0]; st['картинок уменьшено'] += 1
            o += d[p:p + 44] + chunk(0x18, v, chunk(1, v1, struct.pack('<4I', W, H, 32, W * 4)) + im.tobytes())
        else: o += d[p:e]
        p = e
    return bytes(o + d[p:])
def sounds(d, st):
    """словарь звуков: длиннее 100 КБ (шум ветра, воды) -> 11 кГц, выше 22 кГц -> 22 кГц; меняется и частота в описании, поэтому высота звука прежняя"""
    n = U('I', d, 1)[0]; h = bytearray(d[:5 + 30 * n]); p = len(h)
    if not n: return d
    def res(i, k):                                         # один звук: описание (0x803) и точки (0x804)
        (t1, v1, a, b), (t2, v2, s, e) = k; f = bytearray(d[a:b]); rate, _, size, bits, ch = U('3I2B', f, 4); new = rate
        if bits == 16 and size == e - s and d[a + 32:a + 36].hex() == '17d21bd0':
            new = 11025 if size > 100000 else 22050 if rate > 22050 else rate
        if new >= rate: return d[a - 12:b] + d[s - 12:e]
        x = np.frombuffer(d, '<i2', size // 2, s).reshape(-1, ch).astype('f8'); m = int(len(x) * new / rate); F = np.fft.rfft(x, axis=0)[:m // 2 + 1]; y = np.fft.irfft(F, m, axis=0) * m / len(x)
        y = np.clip(np.rint(y), -32768, 32767).astype('<i2').tobytes(); st['звуков уменьшено'] += 1; st['звук, КБ'] -= (size - len(y)) >> 10
        for q in (4, 48): struct.pack_into('<I', f, q, new); struct.pack_into('<I', f, q + 8, len(y))
        assert U('H', h, 5 + 30 * i + 17)[0] == rate; struct.pack_into('<H', h, 5 + 30 * i + 17, new); return chunk(0x803, v1, bytes(f)) + chunk(0x804, v2, y)
    t, s, v = U('3I', d, p); assert t == 0x809; o = b''
    for t2, v2, a, b in kids(d, p + 12, p + 12 + s):
        if t2 != 0x80C: o += d[a - 12:b]; continue
        k = U('I', d, a)[0]; q = a + 4; L = [d[a:a + 4]]; assert k == n
        for i in range(k): t3, s3, v3 = U('3I', d, q); L.append(chunk(t3, v3, res(i, kids(d, q + 12, q + 12 + s3)))); q += 12 + s3
        assert q == b; o += chunk(0x80C, v2, b''.join(L))
    return bytes(h) + chunk(0x809, v, o) + d[p + 12 + s:]
def slim(d, st):
    h, C, t = load(d); assert save(h, C, t) == d, 'разбор неточен'
    C = [(c, [(k, s, [textures(x, st) if (c, k) == (9, 2) else sounds(x, st) if (c, k) == (9, 3) else model(x, st) if (c, k) == (10, 2) else x for x in O]) for k, s, O in K]) for c, K in C]; return save(h, C, t)
if __name__ == '__main__':
    from collections import Counter
    a, b = Path(sys.argv[1]), Path(sys.argv[2]); names = sys.argv[3:] or [str(f.relative_to(a)) for f in sorted(a.glob('LVL*/*.KWN')) if 'LLOC' not in f.name]
    for n in names:
        d = (a / n).read_bytes(); st = Counter(); r = slim(d, st); o = b / n; o.parent.mkdir(parents=True, exist_ok=True); o.unlink(missing_ok=True); o.write_bytes(r)      # unlink: файл мог быть жёсткой ссылкой на исходный
        print(f'{n}: {len(d) >> 10} -> {len(r) >> 10} КБ', dict(st))
