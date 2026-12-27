"""ru.py ПАПКА_ИГРЫ [картинка.png] – русский текст: ПАПКА/01GLOC.KWN (английский) + ru/*.txt -> ПАПКА/03GLOC.KWN.
Переводятся строки игры и системные сообщения, в оба шрифта дорисовываются русские буквы: картинка шрифта становится вдвое шире,
новые буквы лежат в правой половине. Похожие буквы (А, В, Е…) берутся из самого шрифта игры. Номера строк в ru/*.txt – как в GLOC;
одинаковые английские строки переводятся вместе, <n> – значок кнопки U+E00n. Устройство файла: docs в kal.gloc, шрифт – RwFont2D из xxl-editor."""
import re, struct, sys; from pathlib import Path
import numpy as np; from PIL import Image, ImageDraw, ImageFont, ImageFilter
sys.path.insert(0, str(Path(__file__).parent)); from kal import gloc; U = struct.unpack_from; W = 'C:/Windows/Fonts/'
ABC = 'АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдеёжзийклмнопрстуфхцчшщъыьэюя–«»'; LIKE = dict(zip('АВЕКМНОРСТХаеорсху', 'ABEKMHOPCTXaeopcxy')); CAPS = dict(zip('вкмнт', 'bkmht'))      # во втором шрифте строчные – это малые прописные
def tr(name):
    R = {}
    for l in (Path(__file__).parent / 'ru' / f'{name}.txt').read_text(encoding='utf-8').splitlines():
        i, s = l.split('|', 1); R[int(i)] = re.sub(r'<([0-9a-f])>', lambda m: chr(0xe000 + int(m[1], 16)), s)
    return R
def image(d, i):                                          # RwImage по адресу i: (конец, ш, в, точки, палитра)
    n, w, h, b, pi = U('<I', d, i + 4)[0], *U('<4I', d, i + 24); assert b == 8 and d[i:i + 4] == b'\x18\0\0\0'
    return i + 12 + n, w, h, np.frombuffer(d, 'u1', pi * h, i + 40).reshape(h, pi)[:, :w], np.frombuffer(d, 'u1', 1024, i + 40 + pi * h).reshape(256, 4)
def image_out(px, pal, ver): h, w = px.shape; b = struct.pack('<3I4I', 1, 16, ver, w, h, 8, w) + px.tobytes() + pal.tobytes(); return struct.pack('<3I', 0x18, len(b), ver) + b
def font_in(d, i):
    p = i + 12; h = U('<2I2f3I', d, p); ng, nw = U('<2I', d, p + 28); p += 36; wt = list(U(f'<{nw}H', d, p)); p += 2 * nw; ct = list(U('<128H', d, p)); p += 256
    gl = [U('<5fB', d, p + 21 * k) for k in range(ng)]; p += 21 * ng; nt = U('<I', d, p)[0]; assert nt == 1; return p + 36, h, wt, ct, gl, d[p:p + 36]
def font_out(h, wt, ct, gl, tail, ver):                   # размер куска игра пишет, считая таблицу широких букв по числу картинок, – повторяем
    b = struct.pack('<2I2f3I', *h) + struct.pack('<2I', len(gl), len(wt)) + struct.pack(f'<{len(wt)}H', *wt) + struct.pack('<128H', *ct) + b''.join(struct.pack('<5fB', *g) for g in gl) + tail
    return struct.pack('<3I', 0x199, 36 + 256 + 23 * len(gl) + len(tail), ver) + b
def near(rgba, pal):                                      # ближайший цвет палитры, прозрачность важнее
    a = rgba.reshape(-1, 4).astype('f4'); q = pal.astype('f4'); w = np.array([1, 1, 1, 3], 'f4'); o = np.empty(len(a), 'u1')
    k = a[:, 3:] / 255; a = np.concatenate([a[:, :3] * k, a[:, 3:]], 1); q = np.concatenate([q[:, :3] * q[:, 3:] / 255, q[:, 3:]], 1)
    for s in range(0, len(a), 4096): o[s:s + 4096] = (((a[s:s + 4096, None] - q[None]) * w) ** 2).sum(2).argmin(1)
    return o.reshape(rgba.shape[:2])
def ink(rgba): m = rgba[..., 3] > 200; m &= rgba[..., :3].max(2) > 90; y = np.where(m.any(1))[0]; return y[0], y[-1] + 1      # строки, где есть сама буква, без тени
def letters(px, pal, F, ttf, caps):
    """дорисовать буквы: (новая картинка, новые картинки букв, {буква: номер})"""
    end, h, wt, ct, gl, tail = F; H, W0 = px.shape; big = np.zeros((H, 2 * W0), 'u1'); big[:] = near(np.zeros((1, 1, 4), 'u1'), pal)[0, 0]; big[:, :W0] = px; img = pal[px]
    box = lambda c: [round(v * s - .5) for v, s in zip(gl[ct[ord(c)]][:4], (W0, H, W0, H))]; cut = lambda c: (lambda b: img[b[1]:b[3] + 1, b[0]:b[2] + 1])(box(c)); hgt = cut('H').shape[0]
    capt, base = ink(cut('H')); lowt = ink(cut('x' if not caps else 'h'))[0]; S = 8
    def fit(want, c):                                     # кегль, при котором буква c нужной высоты
        z = want * S * 1.4
        for _ in range(6): b = ImageFont.truetype(W + ttf, round(z)).getbbox(c, anchor='ls'); z *= want * S / (b[3] - b[1] if b[3] <= 0 else -b[1])
        return ImageFont.truetype(W + ttf, round(z))
    fu, fl = fit(base - capt, 'Н'), fit(base - lowt, 'Н' if caps else 'х'); G = [(g[0] / 2, g[1], g[2] / 2, g[3], g[4], g[5]) for g in gl]; at = {}; x, y = W0 + 2, 2
    ref = cut('H').astype('f4'); prof = [ref[r][ref[r, :, 3] > 250][:, :3] for r in range(hgt)]; prof = [q[q.sum(1) >= np.percentile(q.sum(1), 60)].mean(0) if len(q) > 3 else None for q in prof]
    good = [r for r in range(capt + 2, base - 1) if prof[r] is not None]; prof = np.array([prof[min(good, key=lambda g: abs(g - r))] for r in range(hgt)])
    for c in ABC:
        src = LIKE.get(c) or (caps and CAPS.get(c))
        if src: at[c] = ct[ord(src)]; continue
        up = c.isupper() or c in '«»–'; f = (fu if up else fl); t = c.upper() if caps else c; w = f.getlength(t) / S; pad = 3 if caps else 1; cw = round(w) + 2 * pad
        big_ = Image.new('L', (cw * S, hgt * S)); ImageDraw.Draw(big_).text((pad * S, base * S), t, font=f, fill=255, anchor='ls'); m = np.asarray(big_.resize((cw, hgt), Image.BOX), 'f4') / 255
        if caps:                                          # объёмная буква: светлая середина, тёмный край, коричневая тень
            soft = np.asarray(big_.filter(ImageFilter.GaussianBlur(S * .8)).resize((cw, hgt), Image.BOX), 'f4') / 255; lit = np.clip((soft - .35) / .5, 0, 1)[..., None] * .4 + .6
            p = prof if up else np.array([prof[min(hgt - 1, round(capt + (r - lowt) * (base - capt) / (base - lowt)))] if r >= lowt else prof[capt] for r in range(hgt)])
            sh = np.asarray(big_.filter(ImageFilter.MaxFilter(2 * S + 1)).filter(ImageFilter.GaussianBlur(S * 1.3)).resize((cw, hgt), Image.BOX), 'f4') / 255; a = np.maximum(m, sh * .85)[..., None]
            col = (p[:, None] * lit * m[..., None] + np.array([16, 6, 0]) * (1 - m[..., None])); o = np.concatenate([col, a * 255], 2)
        else: o = np.concatenate([np.full((hgt, cw, 3), 255, 'f4'), m[..., None] * 255], 2)
        if x + cw + 1 > 2 * W0: x = W0 + 2; y += hgt + 2
        assert y + hgt <= H, 'не хватило места в картинке шрифта'; big[y:y + hgt, x:x + cw] = near(np.clip(o, 0, 255), pal)
        at[c] = len(G); G.append(((x + .5) / (2 * W0), (y + .5) / H, (x + cw - .5) / (2 * W0), (y + hgt - .5) / H, (cw - 1) / h[2], 0)); x += cw + 2
    fw = h[6]; lo = min(fw, 0xab); wt = [65535] * (fw - lo) + wt; ct = list(ct)
    for c, k in at.items(): wt[ord(c) - lo] = k
    return big, (end, (*h[:6], lo), wt, ct, G, tail)
KEYS = {0: 'A', 1: 'B', 7: 'Y', 8: 'X', 9: 'R', 11: 'L'}      # значок U+E00n -> кнопка 3DS, как в K_ (common/win32/plat_3ds.c): действие, прыжок, удар, захват, смена героя, Идефикс
def keys(px, pal, F):
    """на тёмных кнопках вместо звёздочек и стрелок – буквы кнопок 3DS"""
    gl, wt, lo = F[4], F[2], F[1][6]; H, W0 = px.shape; px = px.copy(); f = ImageFont.truetype(W + 'arialbd.ttf', 8 * 20)
    face = lambda n: (lambda b: [round(b[0] * W0 - .5), round(b[1] * H - .5), round(b[2] * W0 - .5) + 1, round(b[3] * H - .5) + 1])(gl[wt[0xe000 + n - lo]]) if 0xe000 + n - lo < len(wt) and wt[0xe000 + n - lo] != 65535 else None
    if not face(1): return px
    b = face(1); clean = pal[px[b[1]:b[3], b[0]:b[2]]].astype('f4'); body = clean[clean.shape[0] // 2, 5, :3].copy()
    for n, c in KEYS.items():
        b = face(n); w, h = b[2] - b[0], b[3] - b[1]; o = clean.copy(); m = Image.new('L', (w * 8, h * 8)); ImageDraw.Draw(m).text((w * 4 - 4, h * 4 - 4), c, font=f, fill=255, anchor='mm')
        m = np.asarray(m.resize((w, h), Image.BOX), 'f4')[..., None] / 255; o[4:-5, 4:-5, :3] = body; o[..., :3] = o[..., :3] * (1 - m) + 255 * m; px[b[1]:b[3], b[0]:b[2]] = near(o, pal)
    return px
def build(en, show=None, rus=True):
    d = en; ntr = 47; std = 927; T, S, p, _ = gloc(d, ntr, std); q = 18 + 8 * U('<H', d, 16)[0] + 4; assert U('<4I', d, 0)[0] == 4
    game = {**tr('text1'), **tr('text2')} if rus else {695: 'Press A', **dict(enumerate('B A Y X ZL ZR L R SELECT START'.split(), 790))}; sysm = tr('system') if rus else {}; same = {}
    for i, s in game.items(): same.setdefault(S[i], s)
    S2 = [(game.get(i, None) or (rus and same.get(s) and same[s].rstrip('\0')) or s.rstrip('\0')) + '\0' for i, s in enumerate(S)]; T2 = {i: sysm[i] + '\0' if i in sysm else s for i, s in T.items()}; e = lambda s: s.encode('utf-16-le')
    A = d[16:q - 4] + struct.pack('<I', sum(map(len, T2.values()))) + b''.join(struct.pack('<2I', i, len(s)) + e(s) for i, s in T2.items()) + struct.pack('<I', sum(map(len, S2))) + b''.join(struct.pack('<I', len(s)) + e(s) for s in S2)
    # дальше три куска «класс, номер, конец»: (13,39) пустой, (13,16) шрифты, последний пустой
    o1 = p; e1 = U('<I', d, o1 + 8)[0]; o2 = e1; e2 = U('<I', d, o2 + 8)[0]; F = d[o2 + 12:e2]; fonts = {b'texte_blanc-windows0.png': ('GOTHICB.TTF', False), b'lithos-26-bold.png': ('Candarab.ttf', True)}; ver = 0
    fi = [i for i in range(len(F) - 60) if F[i:i + 4] == b'\x99\1\0\0' and U('<I', F, i + 8)[0] in (0x1c020055, 0x1c020037)]; rep = []
    for i in fi:
        f = font_in(F, i); name = f[5][4:].split(b'\0')[0]
        if name not in fonts: continue
        k = F.index(struct.pack('<H', len(name)) + name); k += 2 + len(name); ver = U('<I', F, k + 8)[0]; end, w, h, px, pal = image(F, k); px = keys(px, pal, f); rep += [(k, end, image_out(px, pal, ver))]
        if not rus: continue
        big, f2 = letters(px, pal, f, *fonts[name]); rep[-1:] = [(k, end, image_out(big, pal, ver)), (i, f[0], font_out(*f2[1:], U('<I', F, i + 8)[0]))]
        if show: a = pal[big].astype('f4'); Image.fromarray((a[..., :3] * a[..., 3:] / 255 + 70 * (1 - a[..., 3:] / 255)).astype('u1')).save(f'{show}-{name[:6].decode()}.png')
    for a, b, new in sorted(rep, reverse=True): F = F[:a] + new + F[b:]
    H = d[:16]; out = H + A; out = out[:12] + struct.pack('<I', len(out)) + out[16:]; k1 = d[o1:o1 + 8]; out += k1 + struct.pack('<I', len(out) + e1 - o1) + d[o1 + 12:e1]
    out += d[o2:o2 + 8] + struct.pack('<I', len(out) + 12 + len(F)) + F; r = e2
    while r < len(d): z = U('<I', d, r + 8)[0]; out += d[r:r + 8] + struct.pack('<I', len(out) + z - r) + d[r + 12:z]; r = z
    return out
if __name__ == '__main__':      # английский берётся из демо: в папке игры он уже с буквами кнопок 3DS
    g = Path(sys.argv[1]); src = Path('gamedata/asterix-xxl2-demo/01GLOC.KWN').read_bytes(); o = build(src, sys.argv[2] if len(sys.argv) > 2 else None); (g / '03GLOC.KWN').write_bytes(o); T, S, *_ = gloc(o, 47, 927); print('03GLOC.KWN', len(o), S[65], T[0])
    o = build(src, rus=False); (g / '01GLOC.KWN').unlink(missing_ok=True); (g / '01GLOC.KWN').write_bytes(o); print('01GLOC.KWN', len(o), 'было', len(src))
