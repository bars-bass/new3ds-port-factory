"""python tools/iscab.py data1.hdr [ПАПКА] — список или распаковка установщика InstallShield 6+ (проверка MD5).
Формат по описанию проекта unshield (MIT)."""
import hashlib, struct, sys, zlib
from pathlib import Path, PureWindowsPath
sys.stdout.reconfigure(encoding='utf-8')
hdr = Path(sys.argv[1]); h = hdr.read_bytes()
sig, ver, _, D, _ = struct.unpack_from('<5I', h); assert sig == 0x28635349, 'не InstallShield'
major = (ver >> 12) & 15 if ver >> 24 == 1 else (ver & 0xffff) // 100
u32 = lambda o: struct.unpack_from('<I', h, o)[0]
T, ndir, nfile, T2 = D + u32(D + 0xc), u32(D + 0x1c), u32(D + 0x28), u32(D + 0x2c)
print(f'InstallShield {major}, папок {ndir}, файлов {nfile}')
assert major >= 6, 'старый формат не поддержан'
def s(o): e = h.index(b'\0', o); return h[o:e].decode('cp1251')
dirs = [s(T + u32(T + 4 * i)) for i in range(ndir)]
FD = struct.Struct('<HQQQ16s16xIH12xIIBH'); assert FD.size == 0x57
fds = [FD.unpack_from(h, T + T2 + i * 0x57) for i in range(nfile)]
vols = {}
def vol(n): return vols.setdefault(n, open(hdr.with_name(f'data{n}.cab'), 'rb'))
out = Path(sys.argv[2]) if len(sys.argv) > 2 else None; bad = ok = 0
for i in range(nfile):
    fl, size, csize, off, md5, nm, di, prev, nxt, lf, v = fds[i]
    if fl & 8 or not nm: continue
    name = PureWindowsPath(dirs[di]) / s(T + nm); print(f'{size:>11}  {name}')
    if not out: continue
    while lf & 1: fl, _, csize, off, md5, _, _, prev, _, lf, v = fds[prev]
    assert not fl & 1, 'файл разбит по томам'
    f = vol(v); f.seek(off); m = hashlib.md5(); assert '..' not in name.parts and not name.is_absolute()
    t = out.joinpath(*name.parts); t.parent.mkdir(parents=True, exist_ok=True); left = csize if fl & 4 else size; seed = 0
    with open(t, 'wb') as o:
        def rd(n):
            global seed
            b = f.read(n)
            if fl & 2: b = bytes((((x ^ 0xd5) >> 2 | (x ^ 0xd5) << 6) - (seed + k) % 0x47) & 255 for k, x in enumerate(b)); seed += n
            return b
        while left > 0:
            if fl & 4: n = struct.unpack('<H', rd(2))[0]; b = zlib.decompress(rd(n), -15); left -= n + 2
            else: b = rd(min(left, 1 << 20)); left -= len(b)
            o.write(b); m.update(b)
    if m.digest() == md5 and t.stat().st_size == size: ok += 1
    else: bad += 1; print('   !! не сошлось', name)
if out: print(f'распаковано верно {ok}, с ошибкой {bad}')
