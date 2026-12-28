"""python tools/squeeze.py ОТКУДА КУДА – копия данных игры, сжатая без потерь (common/win32/pack.c распаковывает на ходу).
Сжимаются .kwn и .rws блоками по 64 КБ (LZ4). Каждый файл сразу распаковывается и сверяется. Что сжимается хуже 95 % и всё остальное – жёсткая ссылка."""
import os, struct, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import lz4.block as L
sys.stdout.reconfigure(encoding='utf-8'); B = 65536; src, dst = map(Path, sys.argv[1:3])
def one(f):
    o = dst / f.relative_to(src); o.parent.mkdir(parents=True, exist_ok=True); n = f.stat().st_size; e = f.suffix.lower()
    if o.exists() and o.stat().st_mtime_ns >= f.stat().st_mtime_ns: return e, n, o.stat().st_size
    o.unlink(missing_ok=True)
    if e in ('.kwn', '.rws') and n:
        d = f.read_bytes(); at = 16 + (n + B - 1) // B * 4; ends = []; body = []
        for i in range(0, n, B): b = d[i:i + B]; c = L.compress(b, mode='high_compression', compression=12, store_size=False); body.append(c if len(c) < len(b) * .97 else b); at += len(body[-1]); ends.append(at)
        if at < n * .95:
            r = struct.pack(f'<4s3I{len(ends)}I', b'B3Z1', n, len(ends), 0, *ends) + b''.join(body); back = []; a = 16 + len(ends) * 4
            for i, z in enumerate(ends): m = min(B, n - i * B); c = r[a:z]; back.append(c if len(c) == m else L.decompress(c, uncompressed_size=m)); a = z
            assert b''.join(back) == d, f
            t = o.with_name(o.name + '.tmp'); t.write_bytes(r); t.replace(o); return e, n, len(r)
    os.link(f, o); return e, n, n
t = time.time(); F = [f for f in src.rglob('*') if f.is_file()]; S = {}
with ThreadPoolExecutor(6) as ex:
    for e, a, b in ex.map(one, F): s = S.setdefault(e, [0, 0]); s[0] += a; s[1] += b
for e, s in sorted(S.items()): print(f'{e}: {s[0] / 2**20:.0f} -> {s[1] / 2**20:.0f} МБ')
print(f'файлов {len(F)}, {sum(s[0] for s in S.values()) / 2**20:.0f} -> {sum(s[1] for s in S.values()) / 2**20:.0f} МБ, {time.time() - t:.0f} с')
