"""Чтение файлов участков STRxx_yy.KWN (Asterix & Obelix XXL, ПК): объекты, узлы сцены, геометрия RenderWare, текстуры.
Формат описан в xxl-editor (AdrienTD). Файлы LVL читаются только поиском открытых текстур: искажённые защитой числа не восстанавливаем."""
import struct, sys
from pathlib import Path
import numpy as np
ORDER = [0, 9, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14]
class Rd:
    def __init__(s, d, p=0): s.d, s.p = d, p
    def get(s, f): v = struct.unpack_from('<' + f, s.d, s.p); s.p += struct.calcsize('<' + f); return v if len(v) > 1 else v[0]
    def arr(s, t, n, w=1): a = np.frombuffer(s.d, t, n * w, s.p); s.p += a.nbytes; return a.reshape(n, w) if w > 1 else a
    def chunk(s, want=None):
        t, n, _ = s.get('3I')
        if want is not None and t != want: raise ValueError(f'кусок {t:x} вместо {want:x} в {s.p - 12:x}')
        return n
def sector(path):
    """-> {(категория, класс): (первый номер, [(начало, конец), ...])}, данные"""
    d = Path(path).read_bytes(); r = Rd(d); cnt = []
    for _ in range(15): cnt.append([r.get('H') for _ in range(r.get('H'))])
    res = {}
    for c in ORDER:
        n, nxt = r.get('HI')
        for k, m in enumerate(cnt[c]):
            if not m: continue
            nc, first = r.get('IH'); L = []
            for _ in range(m): e = r.get('I'); L.append((r.p, e)); r.p = e
            assert r.p == nc; res[c, k] = (first, L)
        assert r.p == nxt
    assert r.p == len(d), (r.p, len(d)); return res, d
def ref(cat, cls, i): return cat | cls << 6 | i << 17
def image(r):
    end = r.chunk(0x18) + r.p; r.chunk(1); w, h, bpp, pitch = r.get('4I'); px = r.arr('u1', h * pitch).reshape(h, pitch)
    if bpp <= 8: pal = r.arr('u1', 1 << bpp, 4); im = pal[px[:, :w]]
    else: im = px[:, :w * 4].reshape(h, w, 4)
    return im                                              # RGBA
def texdict(r):
    T = {}
    for _ in range(r.get('I')):
        nm = r.d[r.p:r.p + 32].split(b'\0')[0].decode('latin1'); r.p += 32; flt, u, v = r.get('3I'); T[nm.lower()] = (image(r), u, v)
    return T
def geometry(r):
    """кусок 0xF -> словарь; материал: (цвет, имя текстуры, режим u, режим v)"""
    end = r.chunk(0xF) + r.p; r.chunk(1); fl, nt, nv, nm = r.get('4I'); assert not fl >> 24 & 1 and nm == 1
    g = {'flags': fl, 'col': r.arr('u1', nv, 4) if fl & 8 else None}
    ns = fl >> 16 & 255 or (2 if fl & 0x80 else 1 if fl & 4 else 0)
    g['uv'] = [r.arr('f4', nv, 2) for _ in range(ns)]; t = r.arr('u2', nt, 4); g['tri'] = t[:, [1, 0, 3]]; g['mat'] = t[:, 2]     # RW: v2 v1 mat v3
    g['sphere'] = r.get('4f'); hv, hn = r.get('2I'); g['pos'] = r.arr('f4', nv, 3) if hv else None; g['nrm'] = r.arr('f4', nv, 3) if hn else None
    r.chunk(8); r.chunk(1); n = r.get('I'); ix = [r.get('i') for _ in range(n)]; M = []
    for k in ix:
        if k >= 0: M.append(M[k]); continue
        me = r.chunk(7) + r.p; r.chunk(1); _, c, _, tx = r.get('4I'); r.get('3f'); nm, u, v = None, 1, 1
        if tx:
            te = r.chunk(6) + r.p; r.chunk(1); f = r.get('I'); u, v = f >> 8 & 15, f >> 12 & 15; k = r.chunk(2); nm = r.d[r.p:r.p + k].split(b'\0')[0].decode('latin1').lower(); r.p = te
        M.append((c, nm, u, v)); r.p = me
    g['mats'] = M; r.p = end; return g
def geo_object(d, a, b):
    """объект категории 10 -> (следующий, флаги, [геометрия по костюмам])"""
    r = Rd(d, a); nx, fl = r.get('2I'); G = []
    if not fl & 0x80:
        for _ in range(r.get('I') if fl & 0x2000 else 1):
            t, n, _ = r.get('3I')
            if t == 0xE: r.p += n; t, n, _ = r.get('3I')
            assert t == 0x14; e = r.p + n; r.chunk(1); r.p += 16; G.append(geometry(r)); r.p = e
    return nx, fl, G
def node(d, a, b):
    r = Rd(d, a); m = np.array(r.get('16f'), 'f4').reshape(4, 4); m[:, 3] = 0, 0, 0, 1; par, u1, u2, nx, ch = r.get('IHBII')
    return {'m': m, 'parent': par, 'unk1': u1, 'unk2': u2, 'next': nx, 'child': ch, 'geo': r.get('I') if b - r.p >= 4 else 0xffffffff, 'rest': d[r.p:b]}
def loose_textures(path):
    """открытые текстуры общего файла уровня: имя[32], три числа, картинка RenderWare"""
    d = Path(path).read_bytes(); T = {}; p = 0
    while (p := d.find(b'\x18\0\0\0', p)) >= 0:
        q = p - 44; p += 4
        if q < 0 or p + 24 > len(d): continue
        nm = d[q:q + 32].split(b'\0')[0]
        if not nm or not all(32 < c < 127 for c in nm) or max(struct.unpack_from('<3I', d, q + 32)) > 15 or struct.unpack_from('<I', d, p + 8)[0] != 1: continue
        r = Rd(d, q + 32); _, u, v = r.get('3I')
        try: T[nm.decode().lower()] = (image(r), u, v)
        except (ValueError, IndexError): continue
        p = r.p
    return T
if __name__ == '__main__':
    for f in sys.argv[1:]:
        o, d = sector(f); print(f, {k: (v[0], len(v[1]), sum(b - a for a, b in v[1])) for k, v in o.items()})
