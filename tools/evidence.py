"""Looks at what a gate is given: a picture is not one flat colour, a number stands in its log, a text has its links, a folder holds
nothing that must not be published. Used by factory.py; as a command it checks a folder before a commit:
  python tools/evidence.py ports/mygame"""
import hashlib, re, struct, subprocess, sys, zlib
from pathlib import Path

GAME = set('.iso .cia .3ds .cci .3dsx .cxi .nds .gba .gbc .gb .z64 .n64 .v64 .nes .sfc .smc .xci .nsp .nro .vpk .pkg .pbp .cso .chd .cue .gdi .rvz .wbfs .wad .xbe .xex .elb .exe .dll .so .apk .obb .ipa .elf .kwn .rws .xlv .dol'.split())
PRIVATE = [('a key or token', r'-----BEGIN [A-Z ]*PRIVATE KEY-----|\bgh[pousr]_[A-Za-z0-9]{20,}|\bgithub_pat_\w{20,}|\bglpat-[\w-]{15,}|\bAKIA[0-9A-Z]{16}\b|\bsk-[A-Za-z0-9_-]{20,}|\bxox[baprs]-[\w-]{10,}'),
           ('a home folder', r'(?i)\b[a-z]:[\\/]+(?:users|documents and settings)[\\/]+(?!public\b|<|%|\.\.\.)[^\\/\s"\'<>|]+|(?<![\w.])/(?:home|Users)/(?!runner\b|user\b|<|\$)[\w.-]+'),
           ('a mail address', r'\b[\w.+-]+@(?!users\.noreply\.github\.com)[\w-]+(?:\.[\w-]+)*\.[a-z]{2,}\b'), ('an address of a local network', r'\b(?:192\.168|10\.\d{1,3}|172\.(?:1[6-9]|2\d|3[01]))\.\d{1,3}\.\d{1,3}\b')]
BIG = 5 << 20


def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while b := f.read(1 << 20): h.update(b)
    return h.hexdigest()


def redact(text):
    """The same text without what tells who and where."""
    for what, rule in PRIVATE: text = re.sub(rule, f'[{what[2:] if what.startswith("a ") else what[3:]} removed]', text)
    return text


def _png(b):
    at, data, pal, head = 8, b'', b'', None
    while at + 8 <= len(b):
        n, kind = struct.unpack('>I4s', b[at:at + 8]); body = b[at + 8:at + 8 + n]; at += 12 + n
        if kind == b'IHDR': head = struct.unpack('>IIBBBBB', body)
        elif kind == b'PLTE': pal = body
        elif kind == b'IDAT': data += body
        elif kind == b'IEND': break
    if not head: raise ValueError('no header')
    w, h, depth, colour, _, _, laced = head
    if depth != 8 or laced or colour not in (0, 2, 3, 4, 6): raise ValueError('save it as a plain PNG with 8 bits a channel')
    if w * h > 64 << 20: raise ValueError('too large')
    n = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[colour]; raw = zlib.decompressobj().decompress(data, (w * n + 1) * h); row = w * n
    if len(raw) < (row + 1) * h: raise ValueError('cut off')
    last, out = bytearray(row), bytearray()
    for y in range(h):
        f, line = raw[y * (row + 1)], bytearray(raw[y * (row + 1) + 1:(y + 1) * (row + 1)])
        for i in range(row):
            a, u, c = line[i - n] if i >= n else 0, last[i], last[i - n] if i >= n else 0
            if f == 1: line[i] = (line[i] + a) & 255
            elif f == 2: line[i] = (line[i] + u) & 255
            elif f == 3: line[i] = (line[i] + (a + u >> 1)) & 255
            elif f == 4:
                p = a + u - c; pa, pu, pc = abs(p - a), abs(p - u), abs(p - c)
                line[i] = (line[i] + (a if pa <= pu and pa <= pc else u if pu <= pc else c)) & 255
        last = line; out += line
    if colour == 3: return w, h, b''.join(pal[3 * i:3 * i + 3] for i in out)
    return w, h, bytes(out) if n in (1, 3) else bytes(v for i, v in enumerate(out) if i % n != n - 1)      # without transparency


def _bmp(b):
    start, w, h, bits, packed = *struct.unpack('<I', b[10:14]), *struct.unpack('<ii', b[18:26]), *struct.unpack('<HI', b[28:34])
    if bits not in (24, 32) or packed not in (0, 3): raise ValueError('save it as a plain BMP with 24 or 32 bits')
    h, n = abs(h), bits // 8; row = (w * n + 3) // 4 * 4; body = b[start:start + row * h]
    if len(body) < row * h: raise ValueError('cut off')
    return w, h, b''.join(bytes(v for i, v in enumerate(body[y * row:y * row + w * n]) if i % n < 3) for y in range(h))


def shot(path):
    """(width, height, spread of brightness): below 16 of 255 it is one flat colour, a black screen above all."""
    b = Path(path).read_bytes()
    try: w, h, px = _png(b) if b[:8] == b'\x89PNG\r\n\x1a\n' else _bmp(b) if b[:2] == b'BM' else (0, 0, b'')
    except (struct.error, zlib.error, IndexError) as e: raise ValueError(f'a damaged picture ({e})')
    if not px: raise ValueError('not a PNG or BMP')
    return w, h, max(px) - min(px)


def number_in(path, value):
    """Does this number stand in the log? "31.2" is not found in "131.25"."""
    text = Path(path).read_text(encoding='utf-8', errors='replace')
    return bool(re.search(rf'(?<![\d.]){re.escape(str(value))}(?!\.?\d)', text))


def links_in(path): return len(set(re.findall(r'https://[^\s)>\]"\']+', Path(path).read_text(encoding='utf-8', errors='replace'))))


def files_of(folder):
    """What a commit of this folder would hold: git knows what is ignored; without git everything but build/."""
    folder = Path(folder).resolve()
    r = subprocess.run(['git', '-C', str(folder), 'ls-files', '-co', '--exclude-standard', '-z', '.'], capture_output=True)
    if r.returncode == 0: return [folder / n for n in r.stdout.decode('utf-8', 'replace').split('\0') if n and (folder / n).is_file()]
    return [f for f in folder.rglob('*') if f.is_file() and 'build' not in f.relative_to(folder).parts]


def unclean(folder):
    """What must not be published from this folder, as plain sentences."""
    out = []
    for f in files_of(folder):
        at = f.relative_to(Path(folder).resolve()).as_posix()
        if f.suffix.lower() in GAME: out.append(f'{at}: game file or built program')
        elif f.stat().st_size > BIG: out.append(f'{at}: {f.stat().st_size >> 20} MB is too large for source')
        else:
            b = f.read_bytes()
            if b'\0' in b[:4096]: continue
            text = b.decode('utf-8', 'replace')
            out += [f'{at}:{text.count(chr(10), 0, m.start()) + 1}: {what}' for what, rule in PRIVATE for m in list(re.finditer(rule, text))[:3]]
    return out


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    if len(sys.argv) < 2 or sys.argv[1] in ('-h', '--help'): print(__doc__); return 1
    bad = [b for d in sys.argv[1:] for b in unclean(d)]
    print('\n'.join(bad) or 'clean: no game files, keys, home folders, mail or local addresses'); return bool(bad)


if __name__ == '__main__': sys.exit(main())
