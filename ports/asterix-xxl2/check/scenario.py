"""Сценарий уровня XXL 2 словами: какое условие кому какое сообщение посылает.

    tools/_venv/Scripts/python ports/asterix-xxl2/check/scenario.py 9 "mort|druide"      # уровень и образец (имя или сообщение)
    tools/_venv/Scripts/python ports/asterix-xxl2/check/scenario.py 9 --places           # места-датчики: центр и размер

В файле уровня лежат имена всех объектов (французские), сами условия и списки событий. Условие (12,140) – сравнение «Egal», (12,139) – «и / или» над ними.
Сообщения игре (12,167): 266A(N) – босс побеждён, 266D/266E – полосы ролика, 266F – конец игры; 200(1), 202, 203 точке появления – открыть, запомнить, перейти к ней."""
import re, struct, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]; F = ROOT / 'gamedata/asterix-xxl2-full'; sys.path.insert(0, str(ROOT / 'ports/asterix-xxl2'))
def nm(r): return f'{r & 63}:{r >> 6 & 0x7ff}:{r >> 17}'
def names(d):
    o = {}
    for m in re.finditer(rb'[\x4c\x0c\xcc\x02\x82\xc2\x42\x8c][\x00-\x7f][\x00-\xff][\x00-\x1f]([\x04-\xff]\x00)[ -\xff]{4,250}', d):
        r, k = struct.unpack_from('<IH', d, m.start()); s = d[m.start() + 6:m.start() + 6 + k]
        if len(s) == k and all(c >= 32 for c in s): o[r] = s.decode('cp1252', 'replace')
    return o
def events(d, i, nx, nk):
    """список событий: число, затем [кому][u16 сообщение][u32 вид довода: 0 – байт, иначе 4 байта или ссылка]"""
    c, = struct.unpack_from('<I', d, i + 4)
    if not 0 < c < 60: return None
    p = i + 8; e = []
    for _ in range(c):
        t, = struct.unpack_from('<I', d, p); p += 4
        if t == 0xfffffffd: who = 'GUID ' + d[p:p + 4].hex(); p += 16
        else: who = f'{nm(t)}«{nk.get(t, "")[:44]}»'
        msg, k = struct.unpack_from('<HI', d, p); p += 6
        if k > 5: return None
        if k and struct.unpack_from('<I', d, p)[0] == 0xfffffffd: a = 'GUID ' + d[p + 4:p + 8].hex(); p += 20
        else: w = 4 if k else 1; z = int.from_bytes(d[p:p + w], 'little'); a = str(z) if z < 100000 else hex(z); p += w
        e.append(f'{who} {msg:x}({a})')
    return e if p == nx else None
def scenario(n, pat='.'):
    d = (F / f'LVL{n:03d}/LVL{n:02d}.KWN').read_bytes(); nk = names(d); q = re.compile(pat, re.I); k = 0
    for r, s in nk.items():
        if (r & 0x1ffff) not in (12 | 139 << 6, 12 | 140 << 6): continue
        for m in re.finditer(re.escape(struct.pack('<I', r)), d):
            i = m.start(); nx, = struct.unpack_from('<I', d, i - 4)
            if not i < nx < i + 4000: continue
            try: e = events(d, i, nx, nk)
            except struct.error: e = None
            if e:
                k += 1
                if q.search(s + ' '.join(e)): print(nm(r), s[:150]); print('      →', '; '.join(e))
                break
    print(f'уровень {n}: списков событий {k}')
def places(n):
    from ps2 import level
    d = (F / f'LVL{n:03d}/LVL{n:02d}.KWN').read_bytes(); L = level(d); nk = names(d)
    def ob(a, b, c): g, l = L.objs[(a, b)]; s, e = (g + l)[c]; return L.d[s:e]
    g, l = L.objs[(12, 160)]
    for i in range(len(g + l)):
        r, = struct.unpack_from('<I', ob(12, 160, i), 4); s = ob(r & 63, r >> 6 & 0x7ff, r >> 17); w = nk.get(12 | 160 << 6 | i << 17, '')
        if s[0] == 0: v = struct.unpack_from('<6f', s, 1); print(f'{i:3d} {w[:46]:46s} ящик {[round(x, 1) for x in v[3:]]} – {[round(x, 1) for x in v[:3]]}')
        else: print(f'{i:3d} {w[:46]:46s} вид {s[0]}, центр и радиус {[round(x, 2) for x in struct.unpack_from("<4f", s, 1)]}')
if __name__ == '__main__':
    a = sys.argv[1:]; sys.argv = sys.argv[:1]; n = int(a[0])
    places(n) if '--places' in a else scenario(n, a[1] if len(a) > 1 else '.')
