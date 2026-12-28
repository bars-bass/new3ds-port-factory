"""build/venv/Scripts/python ports/burnout3/films.py [ИМЯ…] [--all] – ролики диска (.xmv) -> .etv рядом: кадры сразу в ETC1, формате видеочипа 3DS, пишутся только изменившиеся квадраты 8×8.
Без имён – всё, кроме чужих языков; --all – и они. Нужны ffmpeg из общего окружения и пакеты etcpak, numpy (build/venv).
Файл: 'ETV1', ширина, высота картинки, ширина, высота исходника (u16), кадров, кадров в секунду × 1000 (u32); кадр: длина (u32), маска квадратов, сами квадраты по 32 байта."""
import concurrent.futures as cf, os, re, struct, subprocess, sys
from pathlib import Path
import etcpak, numpy as np
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; disc = here / 'build/disc'
FF = next((here.parents[2] / 'new3ds-ports/tools/_venv/Lib/site-packages/imageio_ffmpeg/binaries').glob('ffmpeg*.exe')); LOW = 0x4000 # фоновый приоритет
OTHER = re.compile(r'_(DUT|SPA|SWE)\.|^(dutch|spanis|swedis)30', re.I)
def one(p):
    t = subprocess.run([str(FF), '-hide_banner', '-i', str(p)], capture_output=True, text=True, errors='replace', creationflags=LOW).stderr
    m = re.search(r'Video: wmv2.*?, (\d+)x(\d+)', t); d = re.search(r'Duration: (\d+):(\d+):([\d.]+)', t); r = re.search(r'([\d.]+) fps', t)
    if not m: return p.name, 0, 0, 'нет картинки'
    sw, sh = int(m[1]), int(m[2]); fps = float(r[1]) if r else 30.; w, h = (400, 240) if sw >= 400 else (sw & ~7, sh & ~7); tw, th = w // 8, h // 8; out = p.with_suffix('.etv'); tmp = out.with_suffix('.tmp')
    ff = subprocess.Popen([str(FF), '-v', 'error', '-i', str(p), '-an', '-vf', f'fps={fps},scale={w}:{h}:flags=area,format=rgba', '-f', 'rawvideo', '-'], stdout=subprocess.PIPE, creationflags=LOW); n = 0; old = None
    with open(tmp, 'wb') as f:
        f.write(struct.pack('<4s4H2I', b'ETV1', w, h, sw, sh, 0, 0))
        while len(b := ff.stdout.read(w * h * 4)) == w * h * 4:
            a = np.frombuffer(b, np.uint8).reshape(th, 8, tw, 8, 4).swapaxes(1, 2) # квадраты
            if old is None: old = a.copy(); ch = np.ones((th, tw), bool)
            else:
                q = np.abs(a[..., :3].astype(np.int16) - old[..., :3]); ch = (q.mean((2, 3, 4)) > 1.6) | (q.max((2, 3, 4)) > 20); old[ch] = a[ch]
            k = int(ch.sum()); body = np.packbits(ch.reshape(-1), bitorder='little').tobytes().ljust((tw * th + 31) // 32 * 4, b'\0')
            if k:
                e = np.frombuffer(etcpak.compress_etc1_rgb(a[ch].reshape(k * 8, 8, 4).tobytes(), 8, k * 8), np.uint8).reshape(k * 4, 8)[:, ::-1]; body += e.tobytes() # столбик из квадратов: блоки идут как раз в порядке 3DS
            f.write(struct.pack('<I', len(body)) + body); n += 1
        f.seek(12); f.write(struct.pack('<2I', n, round(fps * 1000)))
    ff.wait(); tmp.replace(out); return p.name, n, out.stat().st_size, f'{sw}x{sh} -> {w}x{h}, {fps:g} к/с'
if __name__ == '__main__':
    a = [x for x in sys.argv[1:] if x[0] != '-']; L = [p for p in sorted(disc.rglob('*.xmv')) if (any(x.lower() in p.name.lower() for x in a) if a else '--all' in sys.argv or not OTHER.search(p.name)) and (a or not p.with_suffix('.etv').exists())]; tot = 0
    with cf.ProcessPoolExecutor(4) as ex:
        for name, n, size, note in ex.map(one, L): tot += size; print(f'{name}: кадров {n}, {size / 1e6:.1f} МБ, {note}', flush=True)
    print(f'всего {len(L)}, {tot / 1e6:.0f} МБ')
