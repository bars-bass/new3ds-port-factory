"""python tools/kwn2xlv.py ПАПКА_ИГРЫ НОМЕР_УРОВНЯ ФАЙЛ.xlv – статичный мир уровня из STR*.KWN в формат XLV1 (common/platform-test/source/level.h).
Ничего не дорисовывает и не упрощает: те же точки, цвета и текстуры. Результат получен из файлов игры, в репозиторий не класть."""
import struct, sys
from pathlib import Path
import numpy as np
from PIL import Image
sys.path.insert(0, str(Path(__file__).parent)); import kwn
NIL = 0xffffffff
def swizzle(im, bpp):
    """RGBA сверху вниз -> плитки PICA, первый ряд – верх картинки (v переворачивает add); GPU_RGBA8 = A B G R, GPU_RGB8 = B G R в памяти"""
    h, w = im.shape[:2]; px = im[..., [3, 2, 1, 0]] if bpp == 4 else im[..., [2, 1, 0]]
    t = px.reshape(h // 8, 8, w // 8, 8, bpp).transpose(0, 2, 1, 3, 4).reshape(-1, 64, bpp)
    order = np.zeros(64, int)
    for y in range(8):
        for x in range(8): order[sum((x >> i & 1) << 2 * i | (y >> i & 1) << 2 * i + 1 for i in range(3))] = y * 8 + x
    return t[:, order].tobytes()
def bleed(im):
    """Цвет под полностью прозрачными точками берём у соседей: иначе сглаживание тянет его в края листвы. Видимые точки не меняются."""
    c, w = im[..., :3].astype(float), (im[..., 3] > 0).astype(float)
    if w.all() or not w.any(): return im
    c *= w[..., None]
    for _ in range(16):
        if w.all(): break
        sc, sw = np.zeros_like(c), np.zeros_like(w)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)): sc += np.roll(c, (dy, dx), (0, 1)); sw += np.roll(w, (dy, dx), (0, 1))
        m = (w == 0) & (sw > 0); c[m] = sc[m] / sw[m][:, None]; w[m] = 1
    o = im.copy(); m = (im[..., 3] == 0) & (w > 0); o[m, :3] = np.round(c[m]); return o
def pot(n): return min(1024, max(8, 1 << (n - 1).bit_length()))
root, lvl, out = Path(sys.argv[1]) / f'LVL{int(sys.argv[2]):03}', int(sys.argv[2]), Path(sys.argv[3])
common = kwn.loose_textures(root / f'LVL{lvl:02}.KWN'); texid, texs, V, I, B, nv, ni, lost, skin = {}, [], [], [], [], 0, 0, set(), 0
def tex(name, local, sec):
    if not name: return -1, False
    src, key = (local, (sec, name)) if name in local else (common, (-1, name))
    if name not in src: lost.add(name); return -1, False
    if key not in texid:
        im = src[name][0]; h, w = im.shape[:2]; W, H = pot(w), pot(h)
        if (W, H) != (w, h): im = np.array(Image.fromarray(im, 'RGBA').resize((W, H), Image.LANCZOS))
        texid[key] = len(texs), bool((im[..., 3] < 250).any()); a = texid[key][1]
        texs.append((W, H, 0 if a else 1, swizzle(bleed(im) if a else im, 4 if a else 3)))
    return texid[key]
def add(g, M, local, sec):
    global nv, ni
    if g['pos'] is None: return
    P = g['pos'] @ M[:3, :3] + M[3, :3]; n = len(P); uv = g['uv'][0].copy() if g['uv'] else np.zeros((n, 2), 'f4'); uv[:, 1] = 1 - uv[:, 1]
    col = g['col'] if g['col'] is not None else np.full((n, 4), 255, 'u1')
    for m, (c, name, _, _) in enumerate(g['mats']):
        t = g['tri'][g['mat'] == m]
        if not len(t): continue
        use, ix = np.unique(t, return_inverse=True); ti, alpha = tex(name, local, sec); mc = np.array([c >> 8 * k & 255 for k in range(4)], float) / 255
        q = np.zeros(len(use), [('p', '<f4', 3), ('c', 'u1', 4), ('t', '<f4', 2)]); q['p'] = P[use]; q['t'] = uv[use]
        q['c'] = np.round(col[use] * (mc if g['flags'] & 0x40 else 1)); alpha |= bool((q['c'][:, 3] < 250).any())
        V.append(q.tobytes()); I.append(ix.astype('<u2').tobytes()); lo, hi = q['p'].min(0), q['p'].max(0)
        B.append(struct.pack('<i3I6fI', ti, nv, ni, t.size, *lo, *hi, alpha)); nv += len(use); ni += t.size
for sec, f in enumerate(sorted(root.glob(f'STR{lvl:02}_*.KWN'))):
    o, d = kwn.sector(f); local = kwn.texdict(kwn.Rd(d, o[9, 2][1][0][0])) if (9, 2) in o else {}; geo, N, b0 = {}, {}, len(B)
    for (c, k), (first, L) in o.items():
        for i, (a, b) in enumerate(L):
            if c == 10 and k in (1, 2): geo[kwn.ref(c, k, first + i)] = kwn.geo_object(d, a, b)
            if c == 11: N[kwn.ref(c, k, first + i)] = kwn.node(d, a, b)
    skin += sum(k & 0xfff == 0xca for k in (n['geo'] for n in N.values()))
    for n in N.values():
        M, p = n['m'], n['parent']
        while p in N: M, p = M @ N[p]['m'], N[p]['parent']
        k, seen = n['geo'], set()
        while k in geo and k not in seen:
            seen.add(k)
            for g in geo[k][2][:1]: add(g, M, local, sec)
            k = geo[k][0]
    print(f'{f.name}: частей {len(B) - b0}')
out.parent.mkdir(parents=True, exist_ok=True)
with open(out, 'wb') as f:
    f.write(struct.pack('<2I', 0x31564C58, len(texs)))
    for w, h, fmt, data in texs: f.write(struct.pack('<2H2I', w, h, fmt, len(data)) + data)
    f.write(struct.pack('<2I', nv, ni) + b''.join(V) + b''.join(I)); f.write(struct.pack('<2I', len(B), len(B)) + b''.join(B) + struct.pack('<3I', 0, 0, 0))
print(f'точек {nv}, треугольников {ni // 3}, частей {len(B)}, текстур {len(texs)}, файл {out.stat().st_size / 1e6:.1f} МБ; без текстуры: {sorted(lost)}; пропущено фигур со скелетом: {skin}')
