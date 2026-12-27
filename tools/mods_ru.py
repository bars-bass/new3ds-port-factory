"""python tools/mods_ru.py ИГРА МОДЫ СЛАЙДЫ РУССКИЕ_СЛАЙДЫ КУДА – русские копии изменённых файлов модов Cesar's Challenge и Unfair XXL.
Файлы авторов только читаются. Тексты берутся из русской игры, строки авторов – из ports/asterix-xxl/mods-ru/*.json; картинки вставляются тем же размером."""
import json, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, str(Path(__file__).parent)); from akella_text import MAP
GAME, MODS, SL, RU, OUT = map(Path, sys.argv[1:6]); TR = Path('ports/asterix-xxl/mods-ru'); B = 'C:/Windows/Fonts/comicbd.ttf'
font = lambda z: ImageFont.truetype(B, z)
def wrap(t, f, w):
    L = ['']
    for x in t.split():
        if not L[-1] or f.getlength(L[-1] + ' ' + x) <= w: L[-1] = (L[-1] + ' ' + x).strip()
        else: L.append(x)
    return L
def fit(t, w, z):
    while max(font(z).getlength(x) for x in t.split()) > w: z -= 1
    return font(z), z
def text(d, xy, t, f, c): d.text(xy, t, font=f, fill=c, anchor='mm', stroke_width=3, stroke_fill='black')
# ---- строки игры
INV = {v: k for k, v in reversed(MAP.items())}
def enc(s): return ''.join(INV.get(c, c) for c in s)
def gloc(strings):
    d = (GAME / '01GLOC.KWN').read_bytes(); q = 62
    for _ in range(47): q += 8 + 2 * struct.unpack_from('<I', d, q + 4)[0]
    a = q + 4; left = tot = struct.unpack_from('<I', d, q)[0]; q = a; L = []
    while left: n = struct.unpack_from('<I', d, q)[0]; L.append(d[q + 4:q + 4 + 2 * n].decode('utf-16-le')); q += 4 + 2 * n; left -= n
    assert left == 0
    for k, v in strings.items(): L[int(k)] = enc(v) + '\0'
    more = sum(map(len, L)) - tot                                  # длина таблицы не меняется: дальше в файле лежат смещения
    for i in sorted(range(len(L)), key=lambda i: -(len(L[i]) - len(L[i].rstrip(' \0')))):
        if more > 0: b = L[i].rstrip('\0'); k = min(more, len(b) - len(b.rstrip(' '))); L[i] = b[:len(b) - k] + '\0'; more -= k
        elif more < 0: L[i] = L[i].rstrip('\0') + ' ' * -more + '\0'; more = 0
    r = d[:a] + b''.join(struct.pack('<I', len(s)) + s.encode('utf-16-le') for s in L) + d[q:]; assert len(r) == len(d) and more == 0; return r
# ---- картинки
def cesar_title(im, T):
    im = im.convert('RGBA'); d = ImageDraw.Draw(im); d.rectangle((0, 198, 1024, 330), fill='black'); f, _ = fit('ВЫЗОВ ЦЕЗАРЯ'.replace(' ', '_'), 960, 118); text(d, (512, 268), T[0], f, '#dfe8e8')
    d.rounded_rectangle((215, 415, 785, 745), 30, fill=(10, 8, 6, 255)); d.rounded_rectangle((215, 805, 785, 890), 24, fill=(10, 8, 6, 255))
    for t, y, z, c in zip(T[1:], (452, 528, 580, 624, 694, 846), (48, 72, 28, 44, 72, 42), ('white', '#00ecec', '#00a0a0', 'white', '#00ecec', 'white')): text(d, (500, y), t, font(z), c)
    return im
def cesar_credit(im, s):
    im = im.convert('RGBA'); W, H = im.size; k = W / 256
    if 'text' in s:
        im = Image.new('RGBA', im.size); f, z = fit(s['text'], W - 12, round(k * (46 if len(s['text']) < 12 else 27))); L = wrap(s['text'], f, W - 12); y = H * .4 - len(L) * z * .6
    else:
        a, b = (round(H * v) for v in s['figure']); A = np.array(im); A[:a] = 0; A[b:] = 0; im = Image.fromarray(A); f, z = fit(s['name'], W - 14, round(46 * k)); L = wrap(s['name'], f, W - 14)
        y = (a / 2 if a else (b + H) / 2) - len(L) * z * .6
    d = ImageDraw.Draw(im)
    for l in L: text(d, (W / 2, y + z * .6), l, f, s.get('color', 'white')); y += z * 1.2
    if 'sub' in s: text(d, (W / 2, y + 14 * k), s['sub'], font(round(22 * k)), s['color'])
    return im
def unfair_credit(im, T):                                            # заголовки белые, имена голубые: меняем только строки без голубого
    A = np.array(im.convert('RGBA')).astype(int); r, g, b, a = np.moveaxis(A, 2, 0); blue = ((a > 128) & (g > 170) & (r < 110) & (b > 170)).sum(1); white = ((a > 128) & (r > 225) & (g > 225) & (b > 225)).sum(1); H, W = a.shape
    R = []; y = 290 if len(T) > 1 else 262
    while y < H and len(R) < len(T):
        if white[y] > 3 and blue[y] == 0:
            e = y
            while e < H and white[e] > 0 and blue[e] == 0: e += 1
            if e - y > 14: R.append((y, e))
            y = e
        y += 1
    assert len(R) == len(T), R
    A[[k for y, e in R for k in range(y - 3, e)]] = 0; im = Image.fromarray(A.astype('u1')); d = ImageDraw.Draw(im)
    for (y, e), t in zip(R, T): text(d, (W / 2, (y + e) / 2 - 2), t, font(42), 'white')
    return im
def put(D, off, im):
    w, h, bpp, pitch = struct.unpack_from('<4I', D, off + 24); assert bpp == 32 and pitch == w * 4
    D[off + 40:off + 40 + h * pitch] = im.convert('RGBA').resize((w, h), Image.LANCZOS).tobytes()
def level(m, names, pic):
    G = {}
    for n in names: _, l, o = Path(n).stem.split('_'); G.setdefault(int(l), []).append((int(o, 16), n))
    for l, L in sorted(G.items()):
        p = next((MODS / m / 'files' / f'LVL00{l}').glob(f'LVL0{l}.K*')); D = bytearray(p.read_bytes()); n = len(D)
        for o, x in L: put(D, o, pic(x))
        assert len(D) == n; q = OUT / m / 'files' / p.relative_to(MODS / m / 'files'); q.parent.mkdir(parents=True, exist_ok=True); q.write_bytes(D); print(m, p.name, 'картинок', len(L))
C, U = (json.load(open(TR / f'{m}.json', encoding='utf-8')) for m in ('cesar', 'unfair'))
for m, T, e in (('cesar', C, 'KWN'), ('unfair', U, 'KSX')):
    o = OUT / m / 'files'; (o / 'Credits').mkdir(parents=True, exist_ok=True); (o / f'01GLOC.{e}').write_bytes(gloc(T['strings']))
    for k, s in T['credits'].items(): (cesar_credit if m == 'cesar' else unfair_credit)(Image.open(MODS / m / 'files/Credits' / f'Credit{k}.png'), s).save(o / 'Credits' / f'Credit{k}.png')
level('cesar', ['cesar_0_00129ff6.png'], lambda n: cesar_title(Image.open(SL / n), C['title']))
N = [x[0] for x in (l.split() for l in open(SL / 'list.txt', encoding='utf-8')) if x[1:3] == ['960', '540']]
level('unfair', N + ['unfair_0_002e8f76.png'], lambda n: Image.open(RU / ('disclaimer.png' if '_0_' in n else n)))
