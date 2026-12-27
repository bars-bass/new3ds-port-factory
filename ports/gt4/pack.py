"""python ports/gt4/pack.py ОБРАЗ СЛЕД ВЫХОД – «разреженный» образ: только блоки по 64 КБ, которые движок читал на ПК.
СЛЕД пишет gt4head при GT4_TRACE=файл. Выход содержит данные игры: в git и в CIA не класть, только на свою SD."""
import struct, sys
sys.stdout.reconfigure(encoding='utf-8')
img, trace, out = sys.argv[1:4]; B = 65536
used = open(trace, 'rb').read()
with open(img, 'rb') as f, open(out, 'wb') as o:
    size = f.seek(0, 2); assert len(used) == (size + B - 1) // B
    table, n = [], 0
    for u in used: n += bool(u); table.append(n if u else 0)
    o.write(struct.pack('<8sQII', b'GT4SPARS', size, B, n) + struct.pack(f'<{len(table)}I', *table)); o.write(bytes(-o.tell() % 512))
    for i, u in enumerate(used):
        if u: f.seek(i * B); o.write(f.read(B).ljust(B, b'\0'))
    print(f'{n} блоков, {o.tell() / 1048576:.1f} МБ')
