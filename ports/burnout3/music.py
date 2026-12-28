"""python ports/burnout3/music.py [всё] – музыка, диджей и звук роликов из банков .xwb своего диска (WMA) -> .ima рядом (IMA ADPCM блоками по 1024 байта): консоль читает их с SD понемногу.
Файл: 'IMA3', число волн, затем на волну 6 чисел: место в .xwb, место в .ima, байт, отсчётов, частота, каналов. Испанские реплики (S_*) – только с аргументом «всё»."""
import concurrent.futures as cf, os, struct, subprocess, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; root = here.parents[1]; disc = here / 'build/disc'
def tool():
    for r in (root, root.parent / 'new3ds-ports'):
        for f in (r / 'tools/_venv/Lib/site-packages/imageio_ffmpeg/binaries').glob('ffmpeg*.exe'): return f
    sys.exit('нет ffmpeg: python -m pip install imageio-ffmpeg в tools/_venv')
def waves(b):
    seg = [struct.unpack_from('<II', b, 8 + 8 * i) for i in range(4)]; n, = struct.unpack_from('<I', b, seg[0][0] + 4); r = []
    for i in range(n): _, fm, po, pl = struct.unpack_from('<IIII', b, seg[1][0] + i * 24); r.append((seg[3][0] + po, pl, fm >> 5 & 0x3FFFF, fm & 3))
    return r
def conv(a):
    ff, d, rate, ch = a
    r = subprocess.run([str(ff), '-v', 'error', '-f', 'asf', '-i', 'pipe:0', '-ac', str(ch), '-ar', str(rate), '-c:a', 'adpcm_ima_wav', '-block_size', '1024', '-f', 'wav', 'pipe:1'], input=d, capture_output=True); w = r.stdout; i = 12
    while i + 8 <= len(w):
        k, n = w[i:i + 4], struct.unpack_from('<I', w, i + 4)[0]
        if k == b'data': w = w[i + 8:]; w = w[:len(w) // 1024 * 1024]; return w, len(w) // 1024 * ((1024 - 4 * ch) * 2 // ch + 1), r.stderr.decode(errors='replace')[:200]
        i += 8 + n + (n & 1)
    return b'', 0, r.stderr.decode(errors='replace')[:200]
def main():
    ff = tool(); every = len(sys.argv) > 1; tot = 0
    with cf.ThreadPoolExecutor(int(os.environ.get('JOBS', 6))) as ex:
        for f in sorted(disc.rglob('*.xwb')):
            o = f.with_suffix('.ima'); speech = '_DJ' in f.name
            if f.name.startswith('S_') and not every or o.exists() and o.stat().st_mtime > f.stat().st_mtime: continue
            b = f.read_bytes(); W = waves(b); rate, ch = (24000, 1) if speech else (44100, 2); R = list(ex.map(conv, [(ff, b[p:p + n], rate, ch) for p, n, _, t in W])); at = 8 + 24 * len(W); at += -at % 1024; head = [b'IMA3', struct.pack('<I', len(W))]; body = []
            for (p, n, _, t), (d, fr, err) in zip(W, R):
                if not d or err: print(f.name, p, 'ошибка' if not d else 'замечание', err)
                head.append(struct.pack('<6I', p, at, len(d), fr, rate, ch)); body.append(d); at += len(d)
            h = b''.join(head); q = o.with_suffix('.tmp'); q.write_bytes(h + bytes(-len(h) % 1024) + b''.join(body)); q.replace(o); tot += at; print(f'{f.relative_to(disc)}: волн {len(W)}, {len(b) >> 20} -> {at >> 20} МБ', flush=True)
    print('всего МБ:', tot >> 20)
if __name__ == '__main__': main()
