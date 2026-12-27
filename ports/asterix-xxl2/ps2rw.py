"""RenderWare для PS2 -> вид ПК: текстуры (куски 0x16/0x15) и модели (0xF с данными для VU1, кусок 0x510).
Как лежат данные, прочитано в файлах игры и сверено с librw (aap, MIT) и ПК-версией тех же уровней.
  tex(d,p)       -> (имя, флаги, (w,h,бит,пиксели,палитра RGBA)), следующий
  geometry(d,p)  -> готовый кусок 0xF для ПК
  convert(d)     -> байты объекта, где все куски с моделями заменены, а размеры внешних кусков пересчитаны"""
import struct
import numpy as np
U = struct.unpack_from; P = struct.pack; V37 = 0x1c020037; ST = {'verts': 0, 'nv': 0, 'geo': 0, 'less': 0, 'more': 0}
def hd(d, p):
    if p + 12 > len(d): return None
    t, n, v = U('<3I', d, p); return (t, n) if v == V37 and p + 12 + n <= len(d) else None
def ck(t, b): return P('<3I', t, len(b), V37) + b
# ---------- текстуры
def unswz(px, w, h):
    """PSMT8/PSMT4, записанные как PSMCT32/16: индексы пикселей -> обычные строки (одна и та же формула, данные – по байту на пиксель)"""
    x = np.arange(w); y = np.arange(h)[:, None]; Y = lambda n: y >> n & 1; lg = w.bit_length() - 1
    X = x ^ ((Y(1) ^ Y(2)) << 2); nx = X & 7 | X >> 1 & ~7; ny = y & 1 | y >> 1 & ~1; s = (Y(1) | (X >> 3 & 1) << 1 | nx << 2 | ny << (lg + 1)) & (w * 4 - 1)
    return px[(y & ~3) * w + s]
def tex(d, p):
    t, n = hd(d, p); assert t == 0x15; end = p + 12 + n; q = p + 24; cc, flt = U('<2I', d, q); assert cc == 0x325350; q += 8; S = []
    for _ in range(2): t, n = hd(d, q); assert t == 2; S.append(d[q + 12:q + 12 + n].split(b'\0')[0]); q += 12 + n
    q += 12; t, n = hd(d, q); q += 12; w, h, dep, fmt = U('<4I', d, q); pxs, pls, tot, mip = U('<4I', d, q + 48); ver = fmt >> 16 & 0; q += n
    t, n = hd(d, q); a = np.frombuffer(d, 'u1', n, q + 12); new = fmt & 0x20000; o = 0x50 if new else 0
    if dep in (4, 8):
        nc = 1 << dep; mw, mh = (32, 4) if dep == 4 else (16, 4); W, H = max(w, mw), max(h, mh)
        r = a[o:o + W * H * dep // 8]
        if dep == 4: r = np.stack([r & 15, r >> 4], 1).reshape(-1)
        im = (unswz(r, W, H) if new else r.reshape(H, W))[:h, :w]
        pal = a[pxs + o:pxs + o + nc * 4].reshape(nc, 4).copy()
        if dep == 8: i = np.arange(256); i = i & ~0x18 | (i & 8) << 1 | (i & 16) >> 1; pal = pal[i]
        pal[:, 3] = np.minimum(pal[:, 3].astype(int) * 255 // 128, 255); return (S[0], flt, (w, h, dep, im, pal), fmt), end
    assert dep == 32, dep; im = a[o:o + w * h * 4].reshape(h, w, 4).copy(); im[..., 3] = np.minimum(im[..., 3].astype(int) * 255 // 128, 255)
    return (S[0], flt, (w, h, 32, im, None), fmt), end
def image(t):
    w, h, dep, im, pal = t; pitch = w * (4 if dep == 32 else 1); return ck(0x18, ck(1, P('<4I', w, h, dep, pitch)) + im.tobytes() + (pal.tobytes() if pal is not None else b''))
# ---------- модели
def vif(d, p, e, out):
    q = p
    while q < e:
        im, n, c = U('<HBB', d, q); q += 4; c &= 0x7f
        if c >= 0x60:
            w = (32, 16, 8, 5)[c & 3]; k = (c >> 2 & 3) + 1; out.append((c, im & 0x3ff, n, q)); q += (w * k * n + 31) // 32 * 4
        elif c == 0x20: q += 4
        elif c in (0x30, 0x31): q += 16
        elif c in (0x50, 0x51): q += im * 16
        elif c in (0x14, 0x15, 0x17): out.append((c, im, n, q))
        elif c not in (0, 1, 2, 3, 4, 5, 6, 7, 0x10, 0x11, 0x13): raise ValueError(f'VIF {c:x}')
def mesh(d, p, sz):
    """-> список партий; партия {0: место+признак, 1: развёртка, 2: цвет или нормаль, 3: нормаль или веса}"""
    q = p; ops = []
    while q < p + sz:
        a, b = U('<2I', d, q); qwc = a & 0xffff; t = a >> 28
        if t == 3:                                          # ref: команда здесь, данные – по смещению от начала
            o = []; vif(d, q + 8, q + 12, []); c = U('<HBB', d, q + 12); assert c[2] & 0x7f >= 0x60; k = c[2] & 0x7f; ops.append((k, c[0] & 0x3ff, c[1], p + b * 16)); q += 16; continue
        vif(d, q + 8, q + 16 + qwc * 16, ops); q += 16 + qwc * 16
        if t in (6, 7, 0): break
    B = []; cur = {}
    for c, ad, n, o in ops:
        if c < 0x60:
            if cur: B.append(cur); cur = {}
            continue
        v = np.frombuffer(d, {0: '<u4', 1: '<u2', 2: 'u1'}[c & 3], n * ((c >> 2 & 3) + 1), o).reshape(n, -1); assert ad < 5, ad; cur[ad] = (c, v)   # полей у вершины бывает 5: место, развёртка, цвет, нормаль, веса
    return B
def geometry(d, p):
    t, n = hd(d, p); end = p + 12 + n; q = p + 12; _, sn = hd(d, q); fl, nt, nv, nm = U('<4I', d, q + 12); sph = d[q + 28:q + 44]
    if not fl >> 24 & 1: return d[p:end]
    assert nm == 1 and sn == 40; q += 12 + sn; ml = q; _, n = hd(d, q); q += 12 + n; mats = d[ml:q]; t, n = hd(d, q); assert t == 3; e = q + 12 + n; q += 12; X = {}; rest = []
    while q < e: t, n = hd(d, q); X[t] = (q + 12, n); rest += [t]; q += 12 + n
    o, n = X[0x50e]; mf, nms, tot = U('<3I', d, o); M = [U('<2I', d, o + 12 + 8 * i) for i in range(nms)]
    o, n = X[0x510]; o += 12; assert U('<I', d, o)[0] == 4; o += 4; tid = {}; att = []; tris = []; IX = []
    ns = fl >> 16 & 255 or (1 if fl & 4 else 0); skin = 0x116 in X
    for cnt, mat in M:
        sz = U('<I', d, o)[0]; o += 8; strip = []; seen = 0
        for b in mesh(d, o, sz):
            pv = b[0][1]; k = len(pv); adc = pv[:, 3] & 0x8000 if pv.shape[1] == 4 else np.zeros(k, 'u4'); pos = pv[:, :3]; row = [pos.tobytes()]; w = [12]
            f = {}
            for a in (1, 2, 3, 4):
                if a in b: c, v = b[a]; f['uv' if a == 1 else 'wt' if c == 0x6c else 'nr' if c == 0x6a else 'co'] = v
            ids = []
            for i in range(k):
                key = (pos[i].tobytes(), *(f[x][i].tobytes() if x in f else b'' for x in ('uv', 'co', 'nr', 'wt')))
                j = tid.get(key)
                if j is None: j = tid[key] = len(att); att.append(key)
                ids.append(j)
            # куски ленты между признаками. PS2 рисует обе стороны, поэтому сторону берём по нормалям; без нормалей – по чётности места в партии
            seg = []; st = 0
            for i in range(2, k + 1):
                if i == k or adc[i]:
                    if i - st > 2: seg.append((st, i))
                    st = i - 1
            fp = pos.copy().view('<f4'); nf = f['nr'].view('i1')[:, :3].astype('f4') if 'nr' in f else None
            for s, z in seg:
                r = s & 1
                if nf is not None:
                    v0, v1, v2 = fp[s:z - 2], fp[s + 1:z - 1], fp[s + 2:z]; g = np.cross(v1 - v0, v2 - v0); m = (g * (nf[s:z - 2] + nf[s + 1:z - 1] + nf[s + 2:z])).sum(1)
                    g = np.sign(m) * np.where(np.arange(len(m)) & 1, -1, 1); g = g.sum()
                    if g: r = int(g < 0)
                    else: ST['tie'] = ST.get('tie', 0) + 1
                elif len(seg) > 1: ST['nonorm'] = ST.get('nonorm', 0) + 1
                L = ids[s:z]
                for i in range(2, len(L)):
                    a, bb, c = L[i - 2:i + 1]
                    if a != bb and bb != c and a != c: tris.append((bb, a, c, mat) if (i ^ r) & 1 else (a, bb, c, mat))
                if strip: strip += [strip[-1], L[0]]
                if (len(strip) ^ r) & 1: strip.append(L[0])
                strip += L
        o += sz; IX.append((strip, mat))
    N = len(att); ST['geo'] += 1; ST['nv'] += nv; ST['verts'] += N; ST['less'] += N < nv; ST['more'] += N > nv
    if not N: raise ValueError('модель без вершин')
    pos = b''.join(a[0] for a in att); uv = b''.join(a[1] for a in att); co = b''.join(a[2] for a in att); nr = b''.join(a[3] for a in att); wt = b''.join(a[4] for a in att)
    # нормали пишем строго по признаку 0x10: игра выделяет под них место по нему, лишние портят её кучу
    if not fl & 0x10: nr = b''
    elif not nr: ST['made'] = ST.get('made', 0) + 1; nr = b'\0\x7f\0' * N
    s = P('<4I', fl & 0xffffff, len(tris), N, 1)
    if fl & 8: s += co or b'\xff' * 4 * N
    for _ in range(ns): s += uv or bytes(8 * N)
    s += b''.join(P('<4H', b2, a, m, c) for a, b2, c, m in tris) + sph + P('<2I', 1, 1 if nr else 0) + pos
    if nr: x = np.frombuffer(nr, 'i1').reshape(-1, 3).astype('f4') / 127; s += x.astype('<f4').tobytes()
    ti = sum(len(a) for a, _ in IX); ex = []
    for t in rest:
        o, n = X[t]
        if t in (0x510, 0x110, 0x134): continue
        if t == 0x50e: b = P('<3I', mf, nms, ti) + b''.join(P(f'<2I{len(a)}I', len(a), m, *a) for a, m in IX)
        elif t == 0x116:
            o += 16; nb, nu = d[o], d[o + 1]; b = d[o:o + 4 + nu]; o += 4 + nu; mtx = d[o:o + nb * 64]; o += nb * 64 + 16; lim, nmsh, rle = U('<3i', d, o); assert nmsh == 0, 'разбитая по костям модель'
            assert len(wt) == 16 * N, 'нет весов'; w = np.frombuffer(wt, '<u4').reshape(-1, 4); ix = ((w & 0x3ff) >> 2).astype(int); ix = np.maximum(ix - 1, 0); wv = (w & ~np.uint32(0x3ff)).view('<f4'); ix[wv == 0] = 0
            b += ix.astype('u1').tobytes() + wv.tobytes() + mtx + bytes(12)
        else: b = d[o:o + n]
        ex.append(ck(t, b))
    return ck(0xf, ck(1, s) + mats + ck(3, b''.join(ex)))
BOX = {0x14, 0x10, 0x1a, 3}
def box(d, p):
    t, n = hd(d, p); e = p + 12 + n
    if t == 0xf: return geometry(d, p)
    if t not in BOX: return d[p:e]
    q = p + 12; o = b''
    while q < e:
        h = hd(d, q)
        if not h: return d[p:e]                             # внутри не куски – не трогаем
        o += box(d, q); q += 12 + h[1]
    return ck(t, o)
def convert(d, s=0, e=None):
    e = len(d) if e is None else e; d = d[s:e]; o = []; q = 0; tag = P('<I', V37)
    while True:
        i = d.find(tag, q)
        if i < 0: o.append(d[q:]); return b''.join(o)
        p = i - 8; h = hd(d, p) if p >= q else None
        if h and h[0] in BOX | {0xf}: o.append(d[q:p]); o.append(box(d, p)); q = p + 12 + h[1]
        else: o.append(d[q:i + 4]); q = i + 4
