"""Звук PS2 -> ПК для RenderWare Audio.
  stream(байты .RWS PS2, частота) -> байты .rws ПК (IMA ADPCM); музыка стерео, речь моно
  bank(байты словаря звуков)      -> тот же словарь с обычными отсчётами 16 бит
Библиотека собирается сама: python -m ziglang cc -O2 -shared ps2snd.c"""
import ctypes, struct, subprocess, sys
from pathlib import Path
import numpy as np
U = struct.unpack_from; P = struct.pack; H = Path(__file__).parent; DLL = Path('build/ps2/ps2snd.dll')
PS = bytes.fromhex('9897ead9bcbb7b4496b2654759102e16'); IMA = bytes.fromhex('936538ef11b62d43957fa71ade44227a'); PCM = bytes.fromhex('17d21bd08735ed4eb9d9b8e86ea9b995'); V55 = 0x1c020055
_L = None
def lib():
    global _L
    if _L is None:
        s = H / 'ps2snd.c'
        if not DLL.exists() or DLL.stat().st_mtime < s.stat().st_mtime: DLL.parent.mkdir(parents=True, exist_ok=True); subprocess.run([sys.executable, '-m', 'ziglang', 'cc', '-O2', '-shared', '-o', str(DLL), str(s)], check=True)
        _L = ctypes.CDLL(str(DLL.resolve()))
    return _L
def vag(b):
    n = len(b) // 16; o = np.empty(n * 28, '<i2'); lib().vag(bytes(b), n, o.ctypes.data_as(ctypes.c_void_p)); return o
def ima(x):
    n = -(-len(x) // 64); ch = x.shape[1]; x = np.ascontiguousarray(np.pad(x, ((0, n * 64 - len(x)), (0, 0)), 'edge'), '<i2'); o = np.empty(n * 36 * ch, 'u1'); lib().ima(x.ctypes.data_as(ctypes.c_void_p), n, ch, o.ctypes.data_as(ctypes.c_void_p)); return o.tobytes()
def rate(x, a, b):
    if a == b: return x
    from scipy.signal import resample_poly
    from math import gcd
    g = gcd(a, b); return np.clip(np.rint(resample_poly(x.astype('f4'), b // g, a // g, axis=0)), -32768, 32767).astype('<i2')
def read(d):
    """-> [отсчёты каждого куска], частота, место описания формата"""
    hs = U('<I', d, 16)[0]; o = 24; n = U('<I', d, o + 32)[0]; u = d.index(PS); w = u - 28; r, _, _, bits, ch = U('<IIIBB', d, w); clu, il, used = U('<I', d, u - 52)[0], U('<H', d, u - 44)[0], U('<I', d, u - 36)[0]
    t = o + 96 + 32 * n; sz = U(f'<{n}I', d, t); al = [U('<2I', d, o + 96 + 32 * i + 24) for i in range(n)]; body = 24 + hs + 12; S = []
    for (a, off), z in zip(al, sz):
        a = min(a, len(d) - body - off) // clu * clu; x = np.frombuffer(d, 'u1', a, body + off).reshape(-1, clu)[:, :used]; x = x.reshape(-1, ch, il); S.append(np.stack([vag(x[:, c].tobytes())[:z // ch // 16 * 28] for c in range(ch)], 1))
    return S, r, (o, hs, n, t, w, ch, body)
def stream(d, to=None):
    S, r, (o, hs, n, t, w, ch, body) = read(d); to = to or r; hd = bytearray(d[:body]); clu, used = (0x8800, 0x8040) if ch == 2 else (0x1000, 0x804); out = b''; k = used // (36 * ch)
    for i, x in enumerate(S):
        b = ima(rate(x, r, to)); m = len(b) // (36 * ch); s = -(-m // k); a = np.frombuffer(b.ljust(s * used, b'\0'), 'u1').reshape(s, used); a = np.pad(a, ((0, 0), (0, clu - used))).tobytes()
        struct.pack_into('<2I', hd, o + 96 + 32 * i + 24, len(a), len(out)); struct.pack_into('<I', hd, t + 4 * i, len(b)); out += a
    struct.pack_into('<I', hd, o + 52, clu); u = w + 28; hd[u:u + 16] = IMA
    # отсчётов в кадре, порция, чередование: как в файлах ПК
    struct.pack_into('<2I', hd, u - 56, 7 if ch == 2 else 64, clu); struct.pack_into('<4HI', hd, u - 44, *((4, 4, 0x1008, 0) if ch == 2 else (36, 36, 57, 0)), used)
    struct.pack_into('<I', hd, w, to); struct.pack_into('<I', hd, w + 8, U('<I', hd, t)[0]); struct.pack_into('<I', hd, body - 8, len(out)); struct.pack_into('<I', hd, 4, len(hd) + len(out) - 12); return bytes(hd) + out
def bank(d):
    """объект (9,3): u8, u32 число, по 6 байт, кусок 0x809"""
    n = U('<I', d, 1)[0]; q = 5 + 6 * n
    if q == len(d): return d                                # пустой набор
    o = [d[:q]]; ck = lambda t, b: P('<3I', t, len(b), V55) + b; t, m, _ = U('<3I', d, q); assert t == 0x809; e = q + 12 + m; q += 12; t, m, _ = U('<3I', d, q); inf = d[q + 12:q + 12 + m]; q += 12 + m; t, m, _ = U('<3I', d, q); assert t == 0x80c; q += 12; assert U('<I', d, q)[0] == n; q += 4; L = [P('<I', n)]
    for _ in range(n):
        t, m, _ = U('<3I', d, q); q += 12; z = q + m; t, m, _ = U('<3I', d, q); i = bytearray(d[q + 12:q + 12 + m]); q += 12 + m; t, m, _ = U('<3I', d, q); b = d[q + 12:q + 12 + m]; q = z
        k = 0
        while (k := i.find(PS, k)) >= 0:
            x = U('<I', i, k - 20)[0]; struct.pack_into('<I', i, k - 20, len(b) // 16 * 56); i[k - 16] = 16; i[k:k + 16] = PCM
        L.append(ck(0x802, ck(0x803, bytes(i)) + ck(0x804, vag(b).tobytes())))
    return b''.join(o) + ck(0x809, ck(0x80a, inf) + ck(0x80c, b''.join(L))) + d[e:]
