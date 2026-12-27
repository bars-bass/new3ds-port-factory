"""python g4mview.py ФАЙЛ.g4m [вид|РЕЖИМ] – проходы модели: режим, флаги, картинка, цвет точек; картинки режима – в build/tex.png."""
import struct, sys
from PIL import Image
sys.stdout.reconfigure(encoding='utf-8')
d = open(sys.argv[1], 'rb').read(); nt, nm, np, nv, ni, vs, ot, om, op, ovi, ov, oi, od, sz = struct.unpack_from('<14I', d, 4); want = int(sys.argv[2]) if len(sys.argv) > 2 else 2
def rgb4(c): return [(c >> s & 15) * 17 for s in (8, 4, 0)]
MOD = [(2, 8), (5, 17), (9, 29), (13, 42), (18, 60), (24, 80), (33, 106), (47, 183)]
def etc(b): # блок 4x4 -> точки [x][y]
    v = int.from_bytes(b, 'little'); lo, hi = v & 0xFFFFFFFF, v >> 32; flip, dif = hi & 1, hi >> 1 & 1; t = (hi >> 5 & 7, hi >> 2 & 7)
    if dif:
        a = [hi >> s & 31 for s in (27, 19, 11)]; q = [(x := hi >> s & 7) - (8 if x > 3 else 0) for s in (24, 16, 8)]; c = [[(k & 31) << 3 | (k & 31) >> 2 for k in r] for r in (a, [x + y for x, y in zip(a, q)])]
    else: c = [[(hi >> s & 15) * 17 for s in r] for r in ((28, 20, 12), (24, 16, 8))]
    o = {}
    for x in range(4):
        for y in range(4):
            i = x * 4 + y; m = MOD[t[(y if flip else x) >> 1]][lo >> i & 1]; m = -m if lo >> (i + 16) & 1 else m; o[x, y] = tuple(min(255, max(0, k + m)) for k in c[(y if flip else x) >> 1])
    return o
def tex(i):
    w, h, f, mips, cu, cv, off, n = struct.unpack_from('<HHBBBBII', d, ot + 16 * i); b = d[off:]; im = Image.new('RGBA', (w, h)); p = 0
    if f == 11: return w, h, f, None
    for ty in range(0, h, 8):
        for tx in range(0, w, 8):
            for by, bx in ((0, 0), (0, 4), (4, 0), (4, 4)):
                al = None
                if f == 13: al = int.from_bytes(b[p:p + 8], 'little'); p += 8
                e = etc(b[p:p + 8]); p += 8
                for (x, y), c in e.items(): im.putpixel((tx + bx + x, ty + by + y), (*c, 255 if al is None else (al >> 4 * (x * 4 + y) & 15) * 17))
    return w, h, f, im
seen = {}
for i in range(nm):
    node, pr, k, v0, nvv, *box = struct.unpack_from('<i4I9f', d, om + 56 * i)
    for j in range(pr, pr + k):
        idx, n, t, mode, fl, ar = struct.unpack_from('<IIhBBB', d, op + 16 * j)
        if mode != want: continue
        c = [struct.unpack_from('<4B', d, ov + 28 * (v0 + struct.unpack_from('<H', d, oi + 2 * (idx + q))[0]) + 20) for q in range(n)]; m = [sum(x[z] for x in c) // n for z in range(4)]; seen.setdefault((t, fl), []).append((node, n // 3, m, [round(x) for x in box[3:9]]))
ims = []
for (t, fl), L in sorted(seen.items()):
    q = tex(t) if t >= 0 else None; print('картинка', t, q and q[:3], 'флаги', fl, 'проходов', len(L), 'первый', L[0]); q and q[3] and ims.append((t, q[3]))
if ims:
    s = Image.new('RGB', (8 * 130, 262 * ((len(ims) + 7) // 8)), (90, 0, 90))
    for k, (t, im) in enumerate(ims): x, y = k % 8 * 130, k // 8 * 262; s.paste(im.convert('RGB').resize((128, 128)), (x, y)); s.paste(im.getchannel('A').resize((128, 128)), (x, y + 130))
    s.save('build/tex.png')
