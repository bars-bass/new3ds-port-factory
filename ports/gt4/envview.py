"""python ports/gt4/envview.py ФАЙЛ.env – снимки окружения трассы одной картинкой (build/env.png): середина круга – небо, край – дорога."""
import struct, sys
from pathlib import Path
from PIL import Image
M = [(2, 8), (5, 17), (9, 29), (13, 42), (18, 60), (24, 80), (33, 106), (47, 183)]
def etc1(b, w, h): # плитки 8x8, снизу вверх
    im = Image.new('RGB', (w, h)); px = im.load(); at = 0
    for ty in range(0, h, 8):
        for tx in range(0, w, 8):
            for k in range(4):
                v = struct.unpack_from('<Q', b, at)[0]; at += 8
                c = [(v >> s) & 255 for s in (56, 48, 40)]; diff, flip = v >> 33 & 1, v >> 32 & 1; base = [[], []]
                for q in c:
                    if diff: a = q >> 3; d = (q & 7) - 8 * (q >> 2 & 1); base[0].append(a << 3 | a >> 2); a += d; base[1].append(a << 3 | a >> 2)
                    else: base[0].append((q >> 4) * 17); base[1].append((q & 15) * 17)
                for x in range(4):
                    for y in range(4):
                        s = (y if flip else x) >> 1; m = M[v >> (34 if s else 37) & 7]; i = x * 4 + y
                        d = m[v >> i & 1] * (-1 if v >> (16 + i) & 1 else 1)
                        px[tx + (k & 1) * 4 + x, h - 1 - (ty + (k >> 1) * 4 + y)] = tuple(max(0, min(255, z + d)) for z in base[s])
    return im
b = Path(sys.argv[1]).read_bytes(); n = struct.unpack_from('<I', b, 4)[0]; S = 64; W = 10
o = Image.new('RGB', (W * S, (n + W - 1) // W * S))
for i in range(n): o.paste(etc1(b[8320 + i * S * S // 2:8320 + (i + 1) * S * S // 2], S, S), (i % W * S, i // W * S))
o.resize((o.width * 2, o.height * 2)).save(Path(__file__).parent / 'build/env.png'); print(n)
