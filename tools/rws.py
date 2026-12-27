"""python tools/rws.py ФАЙЛ.RWS ВЫХОД.wav [секунд] [частота] – музыка и реплики RenderWare Audio (IMA ADPCM, блоки по 36 байт на канал) в WAV.
Выход с расширением .raw пишется без заголовка, 16 бит. Несколько реплик в одном файле идут подряд."""
import struct, sys, wave
import numpy as np
STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
IDX = np.array([-1, -1, -1, -1, 2, 4, 6, 8] * 2); STEP = np.array(STEP)
UUID = bytes.fromhex('936538ef11b62d43957fa71ade44227a')
def load(path, sec=None):
    b = open(path, 'rb').read(); u = b.find(UUID)
    if b[:4] != b'\x0d\x08\0\0' or u < 0: sys.exit('это не RWS с IMA ADPCM')
    r = u - 28; rate = struct.unpack_from('<I', b, r)[0]; bits, ch = b[r + 12], b[r + 13]; hd = struct.unpack_from('<I', b, 16)[0]
    d = 24 + hd; kind, n = struct.unpack_from('<II', b, d); assert kind == 0x80f and bits == 4 and rate in (11025, 16000, 22050, 24000, 32000, 44100, 48000), (hex(kind), bits, rate)
    d += 12; k = 36 * ch; clu, used, size = (struct.unpack_from('<I', b, u - o)[0] for o in (52, 36, 20))      # кусок, занято в куске, всего полезных байт
    raw = np.frombuffer(b, 'u1', n // clu * clu, d).reshape(-1, clu)[:, :used].reshape(-1); assert used % k == 0; blocks = (min(size, len(raw)) if clu != used else len(raw)) // k
    if sec: blocks = min(blocks, int(sec * rate / 64) + 1)
    a = raw[:blocks * k].reshape(blocks, 9, ch, 4)                     # слово заголовка, затем 8 слов данных, каналы чередуются словами
    pred = a[:, 0, :, 0].astype('i4') | a[:, 0, :, 1].astype('i1').astype('i4') << 8; ix = np.clip(a[:, 0, :, 2].astype('i4'), 0, 88); bad = int((a[:, 0, :, 2] > 88).sum())
    by = a[:, 1:].transpose(0, 2, 1, 3).reshape(blocks, ch, 32); nib = np.stack([by & 15, by >> 4], 3).reshape(blocks, ch, 64).astype('i4'); out = np.empty((blocks, ch, 64), 'i2'); jump = []
    for i in range(64):                                                                    # первый отсчёт готовый, последний полубайт лишний, как в 5ed7f0 игры; блоки независимы
        q = nib[:, :, i]; s = STEP[ix]; e = s * (2 * (q & 7) + 1) >> 3; out[:, :, i] = pred; pred = np.clip(np.where(q & 8, pred - e, pred + e), -32768, 32767); ix = np.clip(ix + IDX[q], 0, 88)
    return out.transpose(0, 2, 1).reshape(-1, ch), rate, bad, float(np.abs(out[:-1, :, 63].astype('i4') - out[1:, :, 0]).mean() / max(1e-9, np.abs(np.diff(out.astype('i4'), axis=2)).mean())) if blocks > 1 else 0
if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8'); s, rate, bad, gap = load(sys.argv[1], float(sys.argv[3]) if len(sys.argv) > 3 else None)
    if len(sys.argv) > 4:
        to = int(sys.argv[4]); x = np.arange(int(len(s) * to / rate)) * rate / to; s = np.stack([np.interp(x, np.arange(len(s)), s[:, c]) for c in range(s.shape[1])], 1).round().astype('<i2'); rate = to
    if sys.argv[2].endswith('.raw'): s.astype('<i2').tofile(sys.argv[2])
    else:
        w = wave.open(sys.argv[2], 'wb'); w.setparams((s.shape[1], 2, rate, 0, 'NONE', '')); w.writeframes(s.astype('<i2').tobytes()); w.close()
    print(f'{len(s) / rate:.1f} с, {rate} Гц, каналов {s.shape[1]}, испорченных блоков {bad}, скачок на стыке блоков {gap:.2f} от обычного, громкость {np.sqrt((s.astype(float) ** 2).mean()):.0f}')
