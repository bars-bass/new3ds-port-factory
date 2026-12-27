"""python vid.py ПАПКА_MOVIE_С_ДИСКА ИГРА – ролики полной игры для порта (устройство файлов – ports/asterix-xxl2/vid.py): ИГРА/MOVIE/NN/ИМЯ.VID и рядом .mpg.
На диске настоящие ролики Bink. Сюжетные, титры и бонусы – в .mpg, порт показывает их сам; фоны меню и загрузки – один кадр внутри .VID.
Дорожки: 0 – фон, дальше языки диска по порядку (английский, немецкий, испанский, итальянский, нидерландский), фон примешиваем сразу."""
import struct, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'asterix-xxl2')); from vid import ff
STILL = {*range(12), 30, 35, 39, 41, 42, 43, 47, *range(49, 56), 57, 75, *range(77, 87)}      # остальное – кино; номера сверены по обзорному листу кадров
def one(src, dst):
    n = int(src.stem[4:]); h = struct.unpack('<11I', open(src, 'rb').read(44)); fr, w, hg, sec, trk = h[2], h[5], h[6], h[2] * h[8] / h[7], h[10]; src = src.resolve(); dst.parent.mkdir(parents=True, exist_ok=True); pic = b''
    if n in STILL: pic = ff('-ss', f'{sec / 2:.2f}', '-i', src, '-frames:v', 1, '-f', 'rawvideo', '-pix_fmt', 'rgb565le', '-'); assert len(pic) == w * hg * 2, (src, len(pic))
    head = struct.pack('<9I', 0x694b4942, 0, fr, 0, 0, w, hg, h[7], h[8]); t = dst.with_suffix('.new'); t.write_bytes(head + pic); t.replace(dst)      # новый файл: прежний – жёсткая ссылка на копию игры, писать в него нельзя
    if n in STILL: return 0
    W, H = (400, 400 * hg // w & ~1) if w / hg > 1.4 else (400, 240); cut = '' if w / hg > 1.4 else 'crop=iw:ih*0.8:0:ih*0.117,'; P = (H + 15) // 16 * 16; m = dst.with_suffix('.mpg'); part = m.with_suffix('.part')
    if m.exists(): return m.stat().st_size
    if trk > 1: L = range(1, trk); fc = f'[0:1]asplit={trk - 1}' + ''.join(f'[a{i}]' for i in L) + ';' + ''.join(f'[a{i}][0:{i + 1}]amix=2:normalize=0:duration=longest,alimiter=limit=0.95:level=0[o{i}];' for i in L); au = [x for i in L for x in ('-map', f'[o{i}]')]
    else: fc = ''; au = ['-map', '0:1'] if trk else []
    ff('-i', src, '-filter_complex', fc + f'[0:0]fps=25,{cut}scale={W}:{H}:flags=lanczos,pad={W}:{P}:0:(oh-ih)/2[v]', '-map', '[v]', *au, '-c:v', 'mpeg1video', '-b:v', '800k', '-maxrate', '1300k', '-bufsize', '1000k', '-g', 25, '-bf', 0, *(['-c:a', 'mp2', '-ar', 32000, '-ac', 1, '-b:a', '64k'] if trk else []), '-f', 'mpeg', part)
    part.replace(m); return m.stat().st_size
def main(src, out):
    F = sorted(src.rglob('*.VID'))
    with ThreadPoolExecutor(3) as e: s = list(e.map(lambda f: one(f, out / 'MOVIE' / f.parent.name / f.name), F))
    print(f'роликов {len(F)}, из них кино {sum(map(bool, s))}, {sum(s) >> 20} МБ')
if __name__ == '__main__': main(*map(Path, sys.argv[1:3]))
