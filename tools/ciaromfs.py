"""python tools/ciaromfs.py ФАЙЛ.cia [КУДА [ПАПКА ...]] – что лежит внутри своей незашифрованной CIA; с КУДА – достать (всё или только названные папки верхнего уровня)."""
import struct, sys
from collections import defaultdict
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
def tree(p):
    f = open(p, 'rb'); h = f.read(32); hs, _, _, cert, tik, tmd = struct.unpack('<IHHIII', h[:20]); up = lambda v: (v + 63) & ~63
    n = up(hs) + up(cert) + up(tik) + up(tmd); f.seek(n); q = f.read(512); assert q[256:260] == b'NCCH', 'не NCCH или зашифровано'
    r = n + struct.unpack('<I', q[0x1B0:0x1B4])[0] * 512; b = r + 0x1000; f.seek(b); _, _, _, do, ds, _, _, fo, fs, da = struct.unpack('<10I', f.read(40)); f.seek(b + do); D = f.read(ds); f.seek(b + fo); F = f.read(fs)
    st = [(0, '')]; out = []
    while st:
        o, path = st.pop(); _, sib, ch, fi, _, nl = struct.unpack_from('<6I', D, o); path = path + D[o + 24:o + 24 + nl].decode('utf-16le') + ('/' if o else '')
        if o and sib != 0xFFFFFFFF: st.append((sib, path[:path[:-1].rfind('/') + 1]))
        if ch != 0xFFFFFFFF: st.append((ch, path))
        while fi != 0xFFFFFFFF: _, sb, off, size, _, nl = struct.unpack_from('<IIQQII', F, fi); out.append((path + F[fi + 32:fi + 32 + nl].decode('utf-16le'), b + da + off, size)); fi = sb
    return f, out
if __name__ == '__main__':
    f, T = tree(sys.argv[1]); S = defaultdict(lambda: [0, 0])
    for n, _, z in T: k = '/'.join(n.split('/')[:2 if n.startswith('mods/') else 1]); S[k][0] += 1; S[k][1] += z
    for k, (c, z) in sorted(S.items()): print(f'{k}: файлов {c}, {z / 2**20:.1f} МБ')
    if len(sys.argv) > 2:
        want = sys.argv[3:]; dst = Path(sys.argv[2]).resolve()
        for n, o, z in T:
            if want and n.split('/')[0] not in want: continue
            p = (dst / n).resolve(); assert dst in p.parents; p.parent.mkdir(parents=True, exist_ok=True); f.seek(o)
            with p.open('wb') as g:
                while z: b = f.read(min(z, 1 << 20)); assert b; g.write(b); z -= len(b)
