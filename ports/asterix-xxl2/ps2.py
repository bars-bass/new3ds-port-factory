"""Полная XXL 2 для порта: уровни с диска PS2 + программа, меню и тексты из демо для ПК.
  python ps2.py ОБРАЗ.iso ДЕМО ВЫХОД [уровни через запятую | all] [rws] [языки, например 1]
Что меняется в файлах PS2: заголовок, текстуры, модели, звуки; у надписей добавляется байт, которого ждёт ПК; у менеджера игры – поля ПК; внутренние смещения.
Всё остальное у изданий совпадает (сверено на уровнях 0, 1, 3 и 4, которые есть в обоих)."""
import os, struct, sys, time
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
sys.path.insert(0, str(Path(__file__).parent))
from kal import *
import ps2rw as R
P = struct.pack; UI = {(13, 30), (13, 31), (13, 33), (13, 34)}; GEO = {(10, 1), (10, 2), (10, 3), (13, 3)}; MAN = (12, 167); STATE = (12, 222); VID = (13, 41)
START = os.environ['START'].split() if os.environ.get('START') else ['52eedbf6', '508ccd45', '03286289']                     # места, которые запускает меню демо: начала уровней 1, 2 и 3
def textures(x):
    t, n = R.hd(x, 0); assert t == 0x16; c = U('<H', x, 24)[0]; q = 12 + 12 + 4; o = [P('<I', c)]
    for _ in range(c): (nm, fl, im, _), q = R.tex(x, q); o.append(nm.ljust(32, b'\0')[:32] + P('<3I', 2 if fl & 255 in (2, 4, 6) else 1, fl >> 8 & 15, fl >> 12 & 15) + R.image(im))
    return b''.join(o)
def ui(x):
    """строка, ссылка, u32, на ПК ещё байт 1"""
    p = 2 + U('<H', x, 0)[0]; p += 20 if U('<I', x, p)[0] == 0xfffffffd else 4; return x[:p + 4] + b'\1' + x[p + 4:]
def blank(S):
    """ссылка на пустую надпись, которая есть в каждом уровне: ею закрываем места, где у ПК лишняя надпись демо"""
    L = [p for q in S.objs[(13, 23)] for p in q]; return P('<I', 13 | 23 << 6 | next(i for i, (s, e) in enumerate(L) if S.d[s:s + 8] == b'\1\0\0\3' + b'\xff' * 4) << 17)
def manager(x, pc, S):
    """поля, которые есть только на ПК: число после 6 первых, ссылка на надпись демо, 50 номеров кнопок настроек"""
    tab = pc['tab']; old = pc['old']; i = x.index(old); x = x[:i] + tab + x[i + len(old):]
    ev = lambda q: q + 4 + 4 * U('<I', x, q)[0]                # список событий: число и ссылки
    A = ev(20); B2 = ev(ev(ev(A + 12))); ref = lambda q: q + (20 if U('<I', x, q)[0] == 0xfffffffd else 4); C = ref(ref(ref(ref(ref(B2))) + 20) + 4); assert U('<I', x, C)[0] == 18, x[B2:C + 64].hex(); q = C + 4; Z = []
    for _ in range(18): z = 2 + U('<H', x, q)[0]; Z.append(x[q:q + z]); q += z
    # картинки и названия глав: на PS2 их 9 (по две картинки), в программе демо место для 3. Берём первые три; на уровнях 1–11 всё это пустое
    return x[:A] + pc['n6'] + x[A:B2] + blank(S) + x[B2:C] + P('<I', 6) + b''.join(Z[:6]) + x[q:q + 12] + x[q + 36:]
def state(x, src, dst):
    """внутри состояния лежат смещения «своё место + 5» и «конец объекта»"""
    y = bytearray(x); e = src + len(x); n = 0; q = 0
    while q + 4 <= len(x):
        v = U('<I', x, q)[0]
        if v == src + q + 5 or v == e and q + 4 <= len(x) and v - (src + q) in (4, 5): struct.pack_into('<I', y, q, v - src + dst); n += 1; q += 4
        else: q += 1
    return bytes(y)
def hud(x, S):
    """(12,225) надписи в игре: у ПК на одну ссылку больше; даём ей пустую надпись, которая есть в каждом уровне"""
    assert x[-16:-14] == b'\xcd\5', x[-24:].hex()
    return x[:-12] + blank(S) + x[-12:]
def flash(x):
    """(13,27) экран меню: у ПК таблица на 18 кнопок (на PS2 16), а перед куском 0x1B1 ещё одна ссылка, обычно пустая"""
    i = x.index(P('<I', 0x1b1)); assert U('<I', x, i + 8)[0] == 0x1c020037; return x[:i - 4] + b'\xff' * 8 + x[i - 4:i] + b'\xff' * 4 + x[i:]
def conv(k, x, pc, S=None):
    if k == (12, 225): return hud(x, S)
    if k == (13, 27): return flash(x)
    if k == (9, 2): return textures(x)
    if k == (9, 3): import ps2snd; return ps2snd.bank(x)
    if k in GEO: return R.convert(x)
    if k in UI: return ui(x)
    if k == MAN and pc: return manager(x, pc, S)
    return x
def body(S, cnt, order, base, pc, lvl):
    """собрать все категории заново; base – место начала в новом файле"""
    d = S.d; o = bytearray(); w = lambda f, *a: o.extend(P('<' + f, *a)); put = lambda at: struct.pack_into('<I', o, at, base + len(o))
    for c in order:
        ks = sorted(k for k in S.objs if k[0] == c); w('HI', len(ks), 0); cat = len(o) - 4
        for k in ks:
            w('I', 0); cl = len(o) - 4
            if lvl:
                g, l = S.objs[k]
                if S.types[k][4]: w('H', len(g))
                for s, e in g:
                    w('I', 0); a = len(o) - 4; x = d[s:e]; o.extend(manager(x, pc, S) if k == MAN else state(x, s, base + len(o)) if k == STATE else hud(x, S) if k == (12, 225) else flash(x) if k == (13, 27) else x); put(a)
                if S.types[k][4]: w('H', 0)
            else: f, l = S.objs[k]; w('H', f)
            for s, e in l:
                w('I', 0); a = len(o) - 4; x = d[s:e]; o.extend(state(x, s, base + len(o)) if k == STATE else conv(k, x, pc, S)); put(a)
            put(cl)
        put(cat)
    return bytes(o)
def do_level(src, dst, pc):
    d = src.read_bytes(); L = level(d); head = d[L.head:L.tend + 8]; b = body(L, L.cnt, L.order, len(head), pc, True); q = len(head) + len(b); t = d[L.tail:]; assert U('<I', t, 0)[0] == L.tail + 4; o = head + b + P('<I', q + 4) + t[4:]
    dst.parent.mkdir(parents=True, exist_ok=True); dst.write_bytes(o); M = level(o); assert {k: tuple(map(len, v)) for k, v in M.objs.items()} == {k: tuple(map(len, v)) for k, v in L.objs.items()}, 'числа объектов разошлись'
    return f'{dst.name}: {len(d)} -> {len(o)}, моделей {R.ST["geo"]}'
def do_sector(src, dst, pc):
    d = src.read_bytes(); S = sector(d, ORDER2); o = d[:S.tend] + body(S, S.cnt, S.order, S.tend, pc, False); assert S.tail == len(d); dst.write_bytes(o); sector(o, ORDER2); return f'{dst.name}: {len(d)} -> {len(o)}'
def do_rws(a):
    iso, l, s, dst = a; import ps2snd
    with open(iso, 'rb') as f: f.seek(l * 2048); d = f.read(s)
    x = ps2snd.stream(d, 32000); dst.parent.mkdir(parents=True, exist_ok=True); dst.write_bytes(x); return len(x)
# Боссы (уровни 8–11): их логики нет в программе ПК-демо, она переведена из программы PS2 (boss/boss.c). Нет этого файла – место боя заменяем местом «возврат от босса»
# того же мира: игра идёт так, будто бой выигран
SKIP = {} if (Path(__file__).resolve().parent / 'boss/boss.c').exists() else {'3b29504c': '6357efc7', '21de6c23': '375656af', 'b35185aa': 'dc204485', '1d4fd562': '312d6e6e'}      # Венеция, Луксор, пираты, дворец Цезаря
def pcfields(demo):
    """из ПК-уровня 1: первое число, таблица номеров на 299 и она же без 50 номеров ПК"""
    L = level((demo / 'LVL001/LVL01.KWN').read_bytes()); g, l = L.objs[MAN]; s, e = (g + l)[0]; x = L.d[s:e]; assert len(x) == 1496, len(x); t = x[-16 - 299 * 4:-16]; return x, t
def do_game(demo, ps2, out):
    a = game((demo / 'GAME.KWN').read_bytes()); b = game((ps2 / 'GAME.KP2').read_bytes()); have = {o[1] for o in a.objs if o[1]}; add = [o for o in b.objs if o[0] == VID and o[1] not in have]; by = {o[1].hex()[:8]: o[1] for o in b.objs if o[1]}; ub = {o[1]: o for o in b.objs if o[1]}
    G = []; O = []; i = 0; done = False
    for k, c, h, m in a.groups:
        ob = a.objs[i:i + c]; i += c; data = []
        for kk, u, s, e in ob:
            x = a.d[s:e]
            if k == MAN:                                      # три места из меню демо -> начала уровней
                r = []; q = 0
                while q < len(x): z = 20 if U('<I', x, q)[0] == 0xfffffffd else 4; r.append(x[q:q + z]); q += z
                for j, st in zip((19, 20, 21), START): assert len(r[j]) == 20; r[j] = r[j][:4] + by[st]
                x = b''.join(r)
            elif k == STATE and u in ub: y = ub[by[SKIP[u.hex()[:8]]] if u.hex()[:8] in SKIP else u]; x = b.d[y[2]:y[3]]
            elif k == (13, 39): n = U('<I', x, 0)[0]; x = P('<I', n + len(add)) + x[4:4 + 20 * n] + b''.join(b'\xfd\xff\xff\xff' + v[1] for v in add) + x[4 + 20 * n:]
            data.append(x)
        if k == VID and not done: m = m + [v[1] for v in add]; c += len(add); data += [b.d[v[2]:v[3]] for v in add]; done = True
        G.append(P('<IIB', k[0] | k[1] << 6, c, h) + (b''.join(m) if h else b'')); O += data
    assert done; o = bytearray(P('<I', a.n + len(add)) + a.d[4:24] + b''.join(G))
    for x in O: o += P('<I', len(o) + 4 + len(x)) + x
    o += a.d[a.tail:]; (out / 'GAME.KWN').write_bytes(o); g = game(bytes(o)); assert g.n == a.n + len(add); return f'GAME: роликов добавлено {len(add)}'
def job(a):
    f, s, d, pc = a; R.ST.update(geo=0)
    try: return f(s, d, pc)
    except Exception as e: import traceback; return f'СБОЙ {s.name}: ' + traceback.format_exc()[-700:]
def main(iso, demo, out, lv='all', what='kwn', lang='0,1,2'):
    demo, out = Path(demo), Path(out); ps2 = Path('gamedata/asterix-xxl2-ps2'); t = time.time(); out.mkdir(parents=True, exist_ok=True); lv = [0, 1, 2, 3, 4, 6, 7, 8, 9, 10, 11] if lv == 'all' else [int(x) for x in lv.split(',')]
    if what == 'kwn':
        print(do_game(demo, ps2, out)); x, tab = pcfields(demo); L = level((ps2 / 'LVL001/LVL01.KP2').read_bytes()); g, l = L.objs[MAN]; s, e = (g + l)[0]; y = L.d[s:e]; pc = dict(n6=x[24:28], tab=tab, old=y[-16 - 249 * 4:-16]); assert len(manager(y, pc, L)) == len(x); J = []
        for n in lv:
            D = ps2 / f'LVL{n:03}'
            for p in sorted(D.glob('*.KP2')):
                q = out / D.name / (p.stem + '.KWN'); q.parent.mkdir(parents=True, exist_ok=True)
                if 'LLOC' in p.name: q.write_bytes(p.read_bytes())
                else: J.append((do_level if p.name.startswith('LVL') else do_sector, p, q, pc))
        with ProcessPoolExecutor(5) as E:
            for r in E.map(job, J): print(r)
    else:
        import contextlib, io; ns = {'__name__': 'i'}; av = sys.argv; sys.argv = ['iso.py', iso]
        with contextlib.redirect_stdout(io.StringIO()): exec(Path('tools/iso.py').read_text(encoding='utf-8').replace("sys.stdout.reconfigure(encoding='utf-8')", ''), ns)
        sys.argv = av; J = []; import ps2snd; ps2snd.lib(); lang = lang.split(',')
        for p, l, s in ns['walk'](ns['root'], ns['PurePosixPath']('.')):
            q = str(p)
            if not q.endswith('.RWS') or int(q[3:6]) not in lv: continue
            z = q.split('/')
            if 'SPEECH' in z:
                if z[3] not in lang: continue
                z[-1] = z[-1].replace('_PS2', '_WIN')
            else: z[-1] = z[-1].replace('PS2AS', 'WINAS').replace('.RWS', '.rws')
            z[1] = 'WINAS'; q = out.joinpath(*z)
            if not q.exists(): J.append((iso, l, s, q))
        with ProcessPoolExecutor(5) as E: print('файлов', len(J), 'байт', sum(E.map(do_rws, J)))
    print(f'{time.time() - t:.0f} с')
if __name__ == '__main__': sys.stdout.reconfigure(encoding='utf-8'); main(*sys.argv[1:])
