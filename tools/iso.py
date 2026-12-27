"""python tools/iso.py ОБРАЗ [ПАПКА [НАЧАЛО_ПУТИ ...]] — список файлов образа ISO9660/Joliet или распаковка в папку, можно только нужных путей.
7-Zip иногда принимает диск за вложенный архив (CHM каталога «Акеллы»), поэтому читаем сами."""
import struct, sys
from pathlib import Path, PurePosixPath
sys.stdout.reconfigure(encoding='utf-8')
f = open(sys.argv[1], 'rb')
def rd(lba, n): f.seek(lba * 2048); return f.read(n)
root = None; only = tuple(x.lower() for x in sys.argv[3:])
for s in range(16, 32):
    d = rd(s, 2048)
    if d[0] == 255 or d[1:6] != b'CD001': break
    if d[0] == 1 and root is None: root, jol = d[156:190], False
    if d[0] == 2 and d[88:91] in (b'%/@', b'%/C', b'%/E'): root, jol = d[156:190], True
def walk(rec, path):
    lba, size = struct.unpack_from('<I', rec, 2)[0], struct.unpack_from('<I', rec, 10)[0]
    d = rd(lba, size); p = 0
    while p < size:
        n = d[p]
        if n == 0: p = (p // 2048 + 1) * 2048; continue
        r = d[p:p + n]; nm = r[33:33 + r[32]]; p += n
        if nm in (b'\0', b'\1'): continue
        nm = (nm.decode('utf-16-be') if jol else nm.decode('latin1')).split(';')[0]
        if '/' in nm or '\\' in nm or nm in ('.', '..'): raise SystemExit(f'подозрительное имя: {nm!r}')
        if r[25] & 2: yield from walk(r, path / nm)
        else: yield path / nm, struct.unpack_from('<I', r, 2)[0], struct.unpack_from('<I', r, 10)[0]
out = Path(sys.argv[2]) if len(sys.argv) > 2 else None
tot = 0
for p, lba, size in walk(root, PurePosixPath('.')):
    if only and not str(p).lower().startswith(only): continue
    tot += size; print(f'{size:>11}  {p}')
    if out:
        t = out / p; t.parent.mkdir(parents=True, exist_ok=True); f.seek(lba * 2048)
        with open(t, 'wb') as o:
            while size: b = f.read(min(size, 1 << 20)); o.write(b); size -= len(b)
print(f'всего {tot}')
