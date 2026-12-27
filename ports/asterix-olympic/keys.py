"""python keys.py ОТКУДА КУДА – кнопки 3DS в текстах «Олимпийских игр»: тексты игры (0xGLOC.KWN) и шрифты уровней (LVL???/0xLLOC??.KWN).
Кнопку в тексте игра пишет меткой #£_НАБОР_0_ДЕЙСТВИЕ_# и сама ставит значок геймпада для ПК: чёрная кнопка с номером 1–12. Номера в картинке шрифта
меняем на буквы кнопок 3DS (как K_ в common/win32/plat_3ds.c). В меню порт меняет кнопки местами (A – да, B – назад), поэтому там метка заменяется самим значком."""
import re, struct, sys; from pathlib import Path
import numpy as np; from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, str(Path(__file__).parent.parent / 'asterix-xxl2')); from ru import image, near, W; U = struct.unpack_from
PAD = ['B', 'A', 'Y', 'X', 'ZL', 'ZR', 'L', 'R', 'SE', 'ST']; NAME = ['B', 'A', 'Y', 'X', 'ZL', 'ZR', 'L', 'R', 'SELECT', 'START', '11', '12']      # 11 и 12 – зоны нижнего экрана
MENU = {4: 0xE812, 5: 0xE810}      # действия меню: 4 – да (A), 5 – назад (B); E810 + 2n – значок кнопки n
ENTER = {'Press ENTER': 'Press A', 'EINGABE drücken': 'A drücken', 'Premi il tasto INVIO': 'Premi A', 'Pulsa ENTRAR': 'Pulsa A', 'Druk op de Enter-toets': 'Druk op A'}
def font(d):
    """конец картинок, буквы, {код: номер буквы} первого шрифта"""
    i = d.index(b'\x99\1\0\0' + d[d.index(b'.png') + 14:][:0]); p = i
    while U('<I', d, p + 8)[0] != 0x1c020065: p = d.index(b'\x99\1\0\0', p + 1)
    p += 12; lo, ng, nw = U('<3I', d, p + 24); p += 36; w = U(f'<{nw}H', d, p); p += 2 * nw + 256
    return [U('<5fB', d, p + 21 * k) for k in range(ng)], lambda c: w[c - lo]
def paint(d):
    """значки кнопок в шрифте уровня: размер файла не меняется"""
    m = re.search(rb'century-230\.png', d); k = m.end() + 2; e, w, h, px, pal = image(d, k); G, at = font(d); px = px.copy(); a = pal[px].astype('f4')
    for n, t in enumerate(PAD):
        for down in (0, 1):
            x0, y0, x1, y1, _, tex = G[at(0xE810 + 2 * n + down)]; x0, y0, x1, y1 = (round(v * s) for v, s in ((x0, w), (y0, h), (x1, w), (y1, h))); c = a[y0:y1, x0:x1].copy(); assert tex == 0
            L = c[..., :3].max(2) * (c[..., 3] > 128); ys, xs = np.where(L > 130); cy, cx = (ys.min() + ys.max() + 1) / 2, (xs.min() + xs.max() + 1) / 2; H = ys.max() - ys.min() + 1      # где стоит номер
            bad = np.zeros(L.shape, bool); bad[max(0, ys.min() - 3):ys.max() + 4, max(0, xs.min() - 3):xs.max() + 4] = True
            for r in np.where(bad.any(1))[0]: q = np.where(bad[r])[0]; l, z = q[0] - 1, q[-1] + 1; t_ = np.linspace(0, 1, len(q))[:, None]; c[r, q] = c[r, l] * (1 - t_) + c[r, z] * t_      # стираем: цвет берём с краёв строки
            S = 8; f = ImageFont.truetype(W + 'arialbd.ttf', round(H * S * (1.42 if len(t) == 1 else 1.15))); o = Image.new('L', (c.shape[1] * S, c.shape[0] * S)); ImageDraw.Draw(o).text((cx * S, cy * S), t, font=f, fill=255, anchor='mm')
            u = np.asarray(o.resize((c.shape[1], c.shape[0]), Image.BOX), 'f4')[..., None] / 255; c[..., :3] = c[..., :3] * (1 - u) + 255 * u; c[..., 3:] = np.maximum(c[..., 3:], 255 * u); px[y0:y1, x0:x1] = near(c, pal)
    return d[:e - len(px) * px.shape[1] - 1024] + px.tobytes() + pal.tobytes() + d[e:], pal[px]
def text(d):
    """строки: сначала без номеров, потом системные «номер, строка»; за ними три куска «класс, номер, конец» с адресами в файле"""
    S = []; p = 16; end = U('<I', d, 12)[0]; nl = U('<H', d, p)[0]; p += 2 + 8 * nl; head = d[16:p]; tot = U('<I', d, p)[0]; p += 4; s = 0
    while s < tot: l = U('<I', d, p)[0]; S.append(d[p + 4:p + 4 + 2 * l].decode('utf-16-le')); p += 4 + 2 * l; s += l
    assert s == tot and p < end; tail = d[p:end]; n = 0
    for i, t in enumerate(S):
        t = re.sub(r'#£_2001415474_1_(\d+)_#', lambda m: chr(MENU[int(m[1])]) if int(m[1]) in MENU else m[0], t); q = t.rstrip('\0'); t = ENTER.get(q, q) + t[len(q):]; n += t != S[i]; S[i] = t
    k = next(i for i, t in enumerate(S) if re.fullmatch(r'\D{0,8}0\D{0,8}\0', t) and re.fullmatch(r'\D{0,8}11\D{0,8}\0', S[i + 11])); print('  названия кнопок:', *S[k:k + 12]); S[k:k + 12] = [t + '\0' for t in NAME]; e = lambda t: t.encode('utf-16-le')
    b = head + struct.pack('<I', sum(map(len, S))) + b''.join(struct.pack('<I', len(t)) + e(t) for t in S) + tail; dz = 16 + len(b) - end; r = bytearray(d[end:])
    for q in range(0, len(r) - 3, 4):
        if end < U('<I', r, q)[0] <= len(d): struct.pack_into('<I', r, q, U('<I', r, q)[0] + dz)      # концы кусков
    return d[:12] + struct.pack('<I', end + dz) + b + bytes(r), n
def main(src, dst):
    for f in sorted(src.glob('0?GLOC.KWN')): b, n = text(f.read_bytes()); save(dst / f.name, b); print(f.name, 'строк заменено', n)
    F = sorted(src.glob('LVL???/0?LLOC??.KWN'))
    for f in F: save(dst / f.parent.name / f.name, paint(f.read_bytes())[0])
    print('шрифтов', len(F))
def save(p, b): p.parent.mkdir(parents=True, exist_ok=True); p.unlink(missing_ok=True); p.write_bytes(b)      # unlink: файл может быть жёсткой ссылкой на файл диска
if __name__ == '__main__': main(*map(Path, sys.argv[1:3]))
