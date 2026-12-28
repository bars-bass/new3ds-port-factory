"""python ports/burnout3/xiso.py ОБРАЗ [ПАПКА [ШАБЛОН]] – список файлов своего образа Xbox и SHA-1 default.xbe; с папкой – достать файлы. Образ только читается."""
import fnmatch, hashlib, struct, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
WANT = '0c1a7e6fa5b8ab75178c428cbe3443903715836d'
f = open(sys.argv[1], 'rb')
def at(o, n): f.seek(o); return f.read(n)
base = next((b for b in (0, 0x18300000, 0x0FD90000, 0x02080000) if at(b + 0x10000, 20) == b'MICROSOFT*XBOX*MEDIA'), None)
if base is None: sys.exit('это не образ Xbox')
def walk(sec, size, pre):
    d = at(base + sec * 2048, size); todo = [0]; seen = set()
    while todo:
        o = todo.pop() * 4
        if o in seen or o + 14 > len(d): continue
        seen.add(o); l, r, s, n, a, k = struct.unpack_from('<HHIIBB', d, o)
        if l == 0xFFFF: continue
        todo += [x for x in (l, r) if x]; name = pre + d[o + 14:o + 14 + k].decode('latin1')
        if a & 16: yield from (walk(s, n, name + '/') if n else ())
        else: yield name, base + s * 2048, n
def chunks(o, n):
    while n: b = at(o, min(n, 1 << 22)); assert b, 'образ обрывается'; yield b; o += len(b); n -= len(b)
files = sorted(walk(*struct.unpack('<II', at(base + 0x10014, 8)), '')); print(f'файлов {len(files)}, {sum(x[2] for x in files) / 2**20:.0f} МБ, раздел с {base:#x}')
for name, o, n in files:
    if name.lower() == 'default.xbe':
        h = hashlib.sha1(); [h.update(b) for b in chunks(o, n)]; print(f'default.xbe {n} байт, SHA-1 {h.hexdigest()}:', 'то издание, что нужно' if h.hexdigest() == WANT else 'ДРУГОЕ ИЗДАНИЕ')
if len(sys.argv) > 2:
    for name, o, n in files:
        if len(sys.argv) > 3 and not fnmatch.fnmatch(name.lower(), sys.argv[3].lower()): continue
        p = Path(sys.argv[2], name); p.parent.mkdir(parents=True, exist_ok=True)
        with open(p, 'wb') as q: [q.write(b) for b in chunks(o, n)]
else:
    for name, o, n in files[:60]: print(f'{n:>11} {name}')
