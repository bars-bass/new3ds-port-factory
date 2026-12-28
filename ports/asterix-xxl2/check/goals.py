"""Список целей для робота прохождения (walk2.c): по файлу walk_NN.txt на уровень, из условий самой игры (triggers.py).
    tools/_venv/Scripts/python ports/asterix-xxl2/check/goals.py ПАПКА [уровни…]
Строки:  T номер важность число_строк имя   – условие;  дальше его дерево сверху вниз:
         & число / | число                  – «все» / «хоть одно» и сколько у него веток
         L сравнение действие кат класс номер x y z вид   – лист; живое значение робот спрашивает у игры по номеру сравнения (12,140)
Действия: I войти в датчик, O выйти, H ударить предмет, P встать на него, Q сойти, N подойти к отряду, K побить отряд, E побить врага, W ждать, U робот не умеет.
Важность: 0 – сюжет участка, 1 – переход на другой участок, 2 – на другой уровень, 9 – только вид и звук."""
import re, struct, sys
from pathlib import Path
import triggers
from triggers import load, F
LOOK = {'12:60', '12:65', '12:10', '12:229', '12:8', '12:189', '12:187', '12:217', '12:216', '12:244', '12:191'}
NOTE = re.compile(r'musique|HDR|black.?screen|Interieur|Exterieur', re.I)
def owners(L, d):      # событие (12,141) лежит в данных хозяина – так узнаём, чьё оно
    own = {}
    for k in L.objs:
        if k in ((12, 139), (12, 140), (12, 141)): continue
        g, l = L.objs[k]
        for i, (s, e) in enumerate(g + l):
            for m in re.finditer(rb'(?=\x4c\x23)', d[s:e]):
                if m.start() + 4 <= e - s:
                    r, = struct.unpack_from('<I', d, s + m.start())
                    if r >> 17 < len(L.objs[12, 141][1]): own.setdefault(r >> 17, (*k, i))
    return own
def act(k, prop, op, val):
    no = val == 'Faux'; c = f'{k[0]}:{k[1]}'
    if c == '12:160': return 'O' if ('Sortie' in prop) != no else 'I'
    if c == '4:24':
        if re.search(r'mort|à tuer|Nombre d.ennemi total|^Nombre de', prop): return 'K' if not no else 'W'
        if 'Distance' in prop: return 'N' if op.startswith('Inf') else 'W'
        return 'W'
    if c == '4:95': return 'N' if 'Leader' in prop and not no else 'W'
    if c in ('2:245', '2:244', '2:228'): return 'E' if not no else 'W'
    if c == '2:52': return 'H'
    if c == '2:238': return 'H' if 'Activation' in prop and not no else 'W'
    if c == '2:21': return 'W' if 'Meca' in prop else 'D' if 'autre' in prop and not no else 'Q' if ('sact' in prop) != no else 'P'
    if c in ('2:102', '2:230', '2:263'): return 'W' if ('Intact' in prop) != no else 'H'
    if c == '12:232': return 'P' if not no else 'W'
    if c in ('2:253', '2:259', '2:158', '2:159', '2:246', '2:258', '2:249'): return 'C' if not no else 'W'
    if c == '2:220': return 'Q' if 'Sortie' in prop else 'C' if not no else 'W'
    if c in ('2:235', '2:236'): return 'R' if not no and 'Meca' not in prop and 'Initial' not in prop else 'W'
    if c == '2:250': return 'B' if not no and 'début' not in prop else 'W'
    if c == '2:254': return 'U'
    return 'W'
def make(n):
    T, nk, L, d = load(n); own = owners(L, d); g, l = L.objs[12, 141]; O = []
    def ob(r): g, l = L.objs[r & 63, r >> 6 & 0x7ff]; s, e = (g + l)[r >> 17]; return d[s:e]
    def squad(k):      # у зоны боя (4,95) ищем её отряд
        g, l = L.objs[k[0], k[1]]; s, e = (g + l)[k[2]]
        for m in re.finditer(rb'(?=\x04\x06)', d[s:e]):
            r = struct.unpack_from('<I', d, s + m.start())[0] if m.start() + 4 <= e - s else 0
            if r and r >> 17 < sum(map(len, L.objs[4, 24])): return 4, 24, r >> 17
        return k
    def leaf(r):
        _, k, a, b = struct.unpack_from('<4I', ob(r)); x = ob(a); f, = struct.unpack_from('<I', x); w = (0, 0, 0); t = triggers.re.sub
        prop = t(r' \(/.*', '', nk.get(a, '')).split(' :: ')[-1]; val = t(r' \(/.*', '', nk.get(b, '')); op = t(r' \(.*', '', nk.get(r, ''))
        if f >> 2 & 3 == 2: w = own.get(a >> 17, w)
        elif f >> 2 & 3 == 0:
            q, = struct.unpack_from('<I', x, 4)
            if q != 0xfffffffd: w = (q & 63, q >> 6 & 0x7ff, q >> 17)
        A = act(w, prop, op, val); p = [0, 0, 0]; kind = 0
        if w[:2] == (12, 160):
            s, = struct.unpack_from('<I', ob(12 | 160 << 6 | w[2] << 17), 4); s = ob(s); kind = s[0]
            if kind & 3 == 0: v = struct.unpack_from('<6f', s, 1); p = [(v[i] + v[i + 3]) / 2 for i in range(3)]
            else: p = struct.unpack_from('<3f', s, 1)
        if w[:2] == (4, 95): w = squad(w)
        return f'L {r >> 17} {A} {w[0]} {w[1]} {w[2]} {p[0]:.2f} {p[1]:.2f} {p[2]:.2f} {kind}'
    def tree(t, o):
        if t[0] == '=': o.append(leaf(t[5]))
        else: o.append(f'{"|" if t[2] & 6 or t[0].startswith(("Au", "Un")) else "&"} {len(t[1])}'); [tree(x, o) for x in t[1]]
    for i, name, t, e in T:
        if t is None: continue
        o = []; tree(t, o); s = ' '.join(e or []); who = {re.sub(r':\d+«.*', '', x) for x in e or [] if not x.startswith('GUID')}
        pr = 2 if re.search(r' 203\(', s) else 9 if e and who and who <= LOOK and 'GUID' not in s or NOTE.search(name.split(' (')[0]) else 1 if '12:4:' in s or re.search(r'SAS', name) else 0
        O.append(f'T {i} {pr} {len(o)} {name.split(" (")[0].replace(" ", "_")[:44]}'); O += o
    return O
if __name__ == '__main__':
    a = sys.argv[1:]; out = Path(a[0]); out.mkdir(parents=True, exist_ok=True)
    for n in map(int, a[1:] or (1, 2, 3, 4, 6, 7, 8, 9, 10, 11)):
        o = make(n); (out / f'walk_{n:02d}.txt').write_bytes(('\n'.join(o) + '\n').encode()); c = {}
        for x in o:
            k = 'условий' if x[0] == 'T' else x.split()[2] if x[0] == 'L' else 0; c[k] = c.get(k, 0) + 1
        c.pop(0, 0); print(n, c)
