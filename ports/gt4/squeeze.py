"""python ports/gt4/squeeze.py [build/full/gt4 [build/small/gt4]] – сжатие данных игры без потерь (LZ4), игра распаковывает их при загрузке.
Модели трасс и машин и снимки окружения: "G4LZ", размер, размер сжатого, 0, один блок LZ4. Каждый файл сразу распаковывается обратно и сверяется.
Остальное (звук, музыка, .run) почти не сжимается или читается кусками: на него делаются жёсткие ссылки. Нужен пакет lz4."""
import os, struct, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import lz4.block as L
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; a = sys.argv[1:]
src = Path(a[0]) if a else here / 'build/full/gt4'; dst = Path(a[1]) if len(a) > 1 else here / 'build/small/gt4'
def one(f):
    o = dst / f.relative_to(src); o.parent.mkdir(parents=True, exist_ok=True); n = f.stat().st_size
    if o.exists() and o.stat().st_mtime_ns >= f.stat().st_mtime_ns: return n, o.stat().st_size, 0
    o.unlink(missing_ok=True)
    if f.suffix in ('.g4m', '.g4a', '.env'):
        d = f.read_bytes(); c = L.compress(d, mode='high_compression', compression=12, store_size=False)
        if len(c) < n * .95:
            t = o.with_name(o.name + '.tmp'); t.write_bytes(struct.pack('<4s3I', b'G4LZ', n, len(c), 0) + c); b = t.read_bytes()
            if L.decompress(b[16:], uncompressed_size=n) != d: sys.exit(f'{f}: после распаковки другое')
            t.replace(o); return n, len(b), 1
    os.link(f, o); return n, n, 0
t = time.time(); F = [f for f in src.rglob('*') if f.is_file()]
with ThreadPoolExecutor(6) as ex: r = list(ex.map(one, F)) # lz4 отпускает блокировку Python
print(f'файлов {len(F)}, сжато и сверено сейчас {sum(x[2] for x in r)}: {sum(x[0] for x in r) / 2**20:.0f} -> {sum(x[1] for x in r) / 2**20:.0f} МБ, {time.time() - t:.0f} с')
