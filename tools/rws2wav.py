"""python tools/rws2wav.py ФАЙЛ.RWS ПАПКА — реплики или музыка XXL (ПК) в WAV, по файлу на сегмент."""
import struct, sys, wave
from pathlib import Path
import numpy as np
STEP = np.array([7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767])
IDX = np.array([-1,-1,-1,-1,2,4,6,8])
def blocks(b):                      # (N,36) моно IMA ADPCM -> (N,64)
    p = b[:, 0].astype(int) | b[:, 1].astype(int) << 8; p = np.where(p > 32767, p - 65536, p)
    i = np.clip(b[:, 2].astype(int), 0, 88); out = [p.copy()]
    nib = np.stack([b[:, 4:] & 15, b[:, 4:] >> 4], 2).reshape(len(b), 64).astype(int)
    for k in range(63):
        n = nib[:, k]; s = STEP[i]; d = (s >> 3) + (s >> 2) * (n & 1) + (s >> 1) * (n >> 1 & 1) + s * (n >> 2 & 1)
        p = np.clip(np.where(n & 8, p - d, p + d), -32768, 32767); i = np.clip(i + IDX[n & 7], 0, 88); out.append(p.copy())
    return np.stack(out, 1).astype('<i2')
def segments(path):
    d = Path(path).read_bytes(); assert struct.unpack_from('<I', d)[0] == 0x80D
    hs = struct.unpack_from('<I', d, 16)[0]; h = d[24:24 + hs]; base = 24 + hs + 12
    n = struct.unpack_from('<I', h, 32)[0]
    # таблица сегментов: 32 байта на запись (…, размер с выравниванием, смещение), затем точные размеры
    for t in range(0x40, 0x90, 4):
        al = [struct.unpack_from('<2I', h, t + 32 * j) for j in range(n)]
        if al[0][1] == 0 and al[0][0] and all(al[j][0] + al[j][1] == al[j + 1][1] for j in range(n - 1)) and al[-1][0] + al[-1][1] <= len(d) - base + 4096: break
    else: raise ValueError('таблица сегментов не найдена')
    u = t + 32 * (n - 1) + 8; use = struct.unpack_from(f'<{n}I', h, u)
    w = d.index(b'\x24\x00\x24\x00', 0x80); sect = struct.unpack_from('<I', d, w - 8)[0]; per = struct.unpack_from('<I', d, w + 4)[0] * 36
    rate = struct.unpack_from('<I', d, w + 16)[0]; bits, ch = d[w + 28], d[w + 29]
    for (asz, off), us in zip(al, use):
        a = np.frombuffer(d, 'u1', asz, base + off).reshape(-1, sect)[:, :per].reshape(-1)[:us // 36 * 36].reshape(-1, 36)
        yield rate, ch, us, asz, blocks(a).reshape(-1)
if __name__ == '__main__':
    o = Path(sys.argv[2]); o.mkdir(parents=True, exist_ok=True)
    for i, (r, ch, us, asz, x) in enumerate(segments(sys.argv[1])):
        assert ch == 1, 'пока только моно'
        w = wave.open(str(o / f'{Path(sys.argv[1]).stem}_{i:02}.wav'), 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(r); w.writeframes(x.tobytes()); w.close()
        print(i, r, us, asz, f'{len(x)/r:.2f} c, пик {abs(x.astype(int)).max()}')
