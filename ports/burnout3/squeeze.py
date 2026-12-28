"""python ports/burnout3/squeeze.py – build/disc -> build/small: данные для карты, сжатые без потерь (source/pack.c распаковывает на ходу).
Блоки по 64 КБ, LZ4. Из .xwb и .xmv остаются заголовки, которые читает игра: сам звук порт берёт из .ima, кадры – из .etv; чтение вырезанного места видно в b3.log.
Первый пакет каждой волны разбирает ещё декодер игры: оставляем 256 КБ – весь буфер, который игра успевает
заполнить до него (ctx+0x14). С 8 и 64 КБ на части песен он отдавал обрывок, и игра зависала на заставке; строка WMA COMIENZO в boot.log показывает, сколько прочитано и отдано.
Каждый файл сразу распаковывается и сверяется. Что сжимается хуже чем до 95 %, остаётся как есть (жёсткая ссылка). Нужен пакет lz4."""
import os, struct, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import lz4.block as L
from music import waves
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; src = here / 'build/disc'; dst = here / 'build/small'; B = 65536
KIND = {'.dat', '.xwb', '.xmv', '.etv', '.bgd', '.bgv', '.btv', '.txd', '.bin'} # тот же список – в pack.c
def cut(f, d): # что нужно порту: список кусков
    if f.suffix.lower() == '.xmv': return [(0, 256 << 10)]
    if f.suffix.lower() != '.xwb' or not f.with_suffix('.ima').exists(): return [(0, len(d))] # нет .ima (испанский диктор) – не режем
    W = waves(d); r = [(0, min(w[0] for w in W))]
    for p, n, *_ in W: r.append((p, p + min(n, 0x42000 if d[p:p + 4] == b'\x30\x26\xb2\x75' else n)))
    return r
def one(f):
    o = dst / f.relative_to(src); o.parent.mkdir(parents=True, exist_ok=True); n = f.stat().st_size; e = f.suffix.lower()
    if o.exists() and o.stat().st_mtime_ns >= f.stat().st_mtime_ns: return e, n, o.stat().st_size, 0
    o.unlink(missing_ok=True)
    if e in KIND and n:
        d = f.read_bytes(); x = bytearray(n)
        for a, b in cut(f, d): x[a:b] = d[a:b]
        x = bytes(x); at = 16 + (n + B - 1) // B * 4; ends = []; body = []
        for i in range(0, n, B):
            b = x[i:i + B]; c = b'' if not any(b) else L.compress(b, mode='high_compression', compression=12, store_size=False); body.append(c if len(c) < len(b) * .97 else b); at += len(body[-1]); ends.append(at)
        if at < n * .95:
            t = o.with_name(o.name + '.tmp'); t.write_bytes(struct.pack(f'<4s3I{len(ends)}I', b'B3Z1', n, len(ends), 0, *ends) + b''.join(body)); r = t.read_bytes(); back = []; a = 16 + len(ends) * 4
            for i, z in enumerate(ends): m = min(B, n - i * B); c = r[a:z]; back.append(bytes(m) if not c else c if len(c) == m else L.decompress(c, uncompressed_size=m)); a = z
            back = b''.join(back); assert len(back) == n and all(back[a:b] == d[a:b] for a, b in cut(f, d)), f
            t.replace(o); return e, n, len(r), 1
    os.link(f, o); return e, n, n, 0
if __name__ == '__main__':
    t = time.time(); F = [src / 'default.xbe'] + [f for d in ('Data', 'Graphics', 'pveh', 'sound', 'tracks', 'ovid') for f in (src / d).rglob('*') if f.is_file()]; S = {}
    with ThreadPoolExecutor(6) as ex:
        for e, a, b, k in ex.map(one, F): s = S.setdefault(e, [0, 0, 0]); s[0] += a; s[1] += b; s[2] += k
    for e, s in sorted(S.items(), key=lambda x: x[1][1] - x[1][0]): print(f'{e}: {s[0] / 2**20:.0f} -> {s[1] / 2**20:.0f} МБ')
    print(f'файлов {len(F)}, {sum(s[0] for s in S.values()) / 2**20:.0f} -> {sum(s[1] for s in S.values()) / 2**20:.0f} МБ, {time.time() - t:.0f} с')
