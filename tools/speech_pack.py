"""Запись реплик обратно в формат игры. Заголовок берётся из исходного файла игрока, меняются только размеры и звук.
pack(исходный.RWS, [массив int16 44100 Гц моно на каждую реплику], новый.RWS)     lloc(исходный 00LLOCxx.KWN, {(разговор, реплика): секунд}, новый)"""
import struct, sys
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).parent)); from rws2wav import STEP, IDX, segments
U = struct.unpack_from
def encode(x):
    """int16 -> блоки IMA ADPCM по 36 байт. Блоки независимы, поэтому считаются сразу все; начальный шаг выбирается по ошибке"""
    x = np.asarray(x, int); n = -(-len(x) // 64); b = np.pad(x, (0, n * 64 - len(x))).reshape(n, 64); best = np.full(n, 1 << 60); out = np.zeros((n, 36), 'u1')
    for i0 in range(0, 89, 4):
        i = np.full(n, i0); p = b[:, 0].copy(); err = np.zeros(n, 'i8'); nib = np.zeros((n, 64), 'u1')
        for k in range(63):
            s = STEP[i]; d = b[:, k + 1] - p; sg = d < 0; d = abs(d); q = np.minimum((d * 4 // s), 7); v = (s >> 3) + (s >> 2) * (q & 1) + (s >> 1) * (q >> 1 & 1) + s * (q >> 2)
            p = np.clip(np.where(sg, p - v, p + v), -32768, 32767); i = np.clip(i + IDX[q], 0, 88); nib[:, k] = q | sg * 8; err += (b[:, k + 1] - p) ** 2
        w = err < best; best[w] = err[w]; o = np.zeros((n, 36), 'u1'); h = b[:, 0].astype('<i2').view('u1').reshape(n, 2); o[:, :2] = h; o[:, 2] = i0; o[:, 4:] = nib[:, ::2] | nib[:, 1::2] << 4; out[w] = o[w]
    return out
def pack(src, clips, dst):                                 # клип – звук или уже готовые блоки
    d = bytearray(Path(src).read_bytes()); hs = U('<I', d, 16)[0]; H = 24; n = U('<I', d, H + 32)[0]; assert n == len(clips), (n, len(clips))
    t = next(t for t in range(0x40, 0x90, 4) if U('<I', d, H + t + 4)[0] == 0 and (n == 1 or U('<I', d, H + t)[0] == U('<I', d, H + t + 36)[0]) and U('<I', d, H + t)[0] % 4096 == 0 and U('<I', d, H + t)[0])
    w = d.index(b'\x24\0\x24\0', 0x80); body = b''; first = None
    for k, x in enumerate(clips):
        e = x if x.ndim == 2 else encode(x); s = -(-len(e) // 57); buf = np.zeros((s, 4096), 'u1'); buf[:, :2052] = np.pad(e, ((0, s * 57 - len(e)), (0, 0))).reshape(s, 2052); used = 36 * len(e); first = first or used
        struct.pack_into('<2I', d, H + t + 32 * k, s * 4096, len(body)); struct.pack_into('<I', d, H + t + 32 * (n - 1) + 8 + 4 * k, used); body += buf.tobytes()
    struct.pack_into('<I', d, w + 24, first); struct.pack_into('<I', d, H + hs + 4, len(body)); new = bytes(d[:H + hs + 12]) + body; new = new[:4] + struct.pack('<I', len(new) - 12) + new[8:]
    Path(dst).parent.mkdir(parents=True, exist_ok=True); Path(dst).write_bytes(new)
def lloc(src, sec, dst):
    """длительности строк: по ним игра держит субтитр и ждёт следующую реплику"""
    d = bytearray(Path(src).read_bytes()); p = d.index(b'\1\0\0\0\x0a\0\0\0'); end = U('<I', d, p + 8)[0]; p += 12; k = 0
    while p < end:
        n = d[p + 4]; j = 0; tot = U('<f', d, p)[0]      # сюда входят и паузы
        for i in range(n):
            q = p + 6 + 4 * i; v = U('<f', d, q)[0]
            if v > 0: t = sec.get((k, j), v); struct.pack_into('<f', d, q, t); j += 1; tot += t - v
        struct.pack_into('<f', d, p, tot); p += 6 + 4 * n; k += 1
    Path(dst).parent.mkdir(parents=True, exist_ok=True); Path(dst).write_bytes(d)
if __name__ == '__main__':                                 # проверка: перепаковать реплики игры и сравнить
    from speech_map import durations
    for f in sys.argv[1:]:
        a = [x for *_, x in segments(f)]; o = Path('build/voice/test.rws'); pack(f, a, o); b = [x for *_, x in segments(o)]
        r = [10 * np.log10((x.astype(float) ** 2).mean() / max(1e-9, ((x.astype(float) - y[:len(x)]) ** 2).mean())) for x, y in zip(a, b)]; A, B = Path(f).read_bytes(), o.read_bytes(); hs = U('<I', A, 16)[0] + 36
        print(Path(f).name, len(a), len(b), [len(x) == len(y) for x, y in zip(a, b)].count(False), f'сигнал/шум не хуже {min(r):.0f} дБ', 'размер', len(A) == len(B), 'разных байт в заголовке', sum(x != y for x, y in zip(A[:hs], B[:hs])))
        o.unlink()
    g = Path('gamedata/asterix-xxl/game/LVL001/00LLOC01.KWN'); o = Path('build/voice/test.kwn'); lloc(g, {}, o); same = o.read_bytes() == g.read_bytes(); lloc(g, {(0, 0): 5.02}, o); a, b = durations(g.read_bytes()), durations(o.read_bytes()); o.unlink()
    print('длительности: без правок совпали', same, ', правка одной строки', a[0][1][0], '->', b[0][1][0], ', остальные целы', a[1:] == b[1:] and a[0][1][1:] == b[0][1][1:])
