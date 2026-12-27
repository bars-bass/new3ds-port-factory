"""Файлы движка Kal 2005–2007 (XXL 2, «Олимпийские игры»): LVLxx и STRxx_yy, ПК (.KWN) и PS2 (.KP2). Формат – по XXL-Editor (AdrienTD, MIT) и сверке с файлами.
  level(байты)  -> Level: head, types {(кат, кл): (всего, создать, меток, u8, признак, метки)}, objs {(кат, кл): ([общие], [свои])}, места смещений off, хвост tail
  sector(байты) -> то же для участка: objs {(кат, кл): (первый номер, [объекты])}
Объект – пара (начало, конец) в файле. Смещения в файле абсолютные, поэтому после любой вставки их надо пересчитать (offs)."""
import struct
from types import SimpleNamespace as NS
U = struct.unpack_from; ORDER = [0, 9, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14]; ORDER2 = [9, 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14]
MGR = bytes.fromhex('db31950bb4c1d648b30388bfce52f5f2')
def level(d):
    """порядок категорий у изданий разный (первой идёт 9 или 0): берём тот, при котором файл сходится"""
    err = None
    for o in (ORDER2, ORDER):
        try: return _level(d, o)
        except (AssertionError, struct.error) as e: err = err or e
    raise err
def _level(d, order):
    p = d.find(MGR, 0, 32); h = p - 1; assert p >= 0, 'нет метки менеджера'
    q = p + 20; T = {}; cnt = []
    for c in range(15):
        n = U('<H', d, q)[0]; q += 2; cnt.append(n)
        for k in range(n):
            a, b, g, x, f = U('<HHHBB', d, q); q += 8; m = g + (b if x else 0); T[c, k] = (a, b, g, x, f, [d[q + 16 * i:q + 16 * i + 16] for i in range(m)]); q += 16 * m
    he = q; q += 8; off = []; O = {}
    for c in order:
        n, nx = U('<HI', d, q); off.append(q + 2); q += 6
        for k in range(cnt[c]):
            a, b, g, x, f, m = T[c, k]
            if not b and not g: continue
            nc = U('<I', d, q)[0]; off.append(q); q += 4; G = []; L = []
            if f:
                ng = U('<H', d, q)[0]; q += 2; assert ng == g, (c, k, ng, g)
                for _ in range(g): e = U('<I', d, q)[0]; off.append(q); G.append((q + 4, e)); q = e
                q += 2
            for _ in range(b): e = U('<I', d, q)[0]; off.append(q); assert q < e <= nc, (c, k, hex(q)); L.append((q + 4, e)); q = e
            assert q == nc, (c, k, hex(q), hex(nc)); O[c, k] = (G, L); n -= 1
        assert q == nx and n == 0, (c, n, hex(q), hex(nx))
    off.append(q); return NS(d=d, head=h, ns=d[h], types=T, cnt=cnt, tend=he, order=order, objs=O, off=off, tail=q)
def sector(d, order=ORDER):
    q = 0; cnt = []
    for c in range(15): n = U('<H', d, q)[0]; cnt.append(U(f'<{n}H', d, q + 2)); q += 2 + 2 * n
    tend = q; off = []; O = {}
    for c in order:
        n, nx = U('<HI', d, q); off.append(q + 2); q += 6
        for k, m in enumerate(cnt[c]):
            if not m: continue
            nc, first = U('<IH', d, q); off.append(q); q += 6; L = []
            for _ in range(m): e = U('<I', d, q)[0]; off.append(q); assert q < e <= nc, (c, k); L.append((q + 4, e)); q = e
            assert q == nc, (c, k); O[c, k] = (first, L)
        assert q == nx, c
    return NS(d=d, cnt=cnt, tend=tend, objs=O, off=off, tail=q, order=order)
def game(d):
    """GAME: u32 объектов, метка менеджера, u32 номер; группы (u32 тип, u32 число, u8 есть метки, метки по 16); затем объекты (u32 конец, данные), таблица имён"""
    n = U('<I', d, 0)[0]; q = 24; T = []; i = 0
    while i < n:
        t, c, h = U('<IIB', d, q); q += 9; m = [d[q + 16 * j:q + 16 * j + 16] if h else None for j in range(c)]; q += 16 * c * h; T.append(((t & 63, t >> 6), c, h, m)); i += c
    O = []; off = []
    for k, c, h, m in T:
        for j in range(c): e = U('<I', d, q)[0]; off.append(q); assert q < e <= len(d), (k, hex(q)); O.append((k, m[j], q + 4, e)); q = e
    return NS(d=d, n=n, groups=T, objs=O, off=off, tail=q)
def gloc(d, trc, std):
    """тексты языка: (части, {номер: строка}, [строки])"""
    n = U('<I', d, 0)[0]; q = 4; p = 16; nl = U('<H', d, p)[0]; p += 2 + 8 * nl; tot = U('<I', d, p)[0]; p += 4; T = {}; S = []
    for _ in range(trc): i, l = U('<2I', d, p); p += 8; T[i] = d[p:p + 2 * l].decode('utf-16-le', 'replace'); p += 2 * l
    assert sum(map(len, T.values())) == tot, (tot, sum(map(len, T.values()))); st = U('<I', d, p)[0]; p += 4
    for _ in range(std): l = U('<I', d, p)[0]; p += 4; S.append(d[p:p + 2 * l].decode('utf-16-le', 'replace')); p += 2 * l
    return T, S, p, U('<3I', d, 4)[2]
