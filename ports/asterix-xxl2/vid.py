"""python vid.py ПАПКА_С_VID ДЕМО PS2 ИГРА – ролики диска PS2 (Bink) для порта: ИГРА/Video/N/ИМЯ.vid и рядом .mpg.
.vid: заголовок как у Bink (36 байт: размер, число кадров, частота), дальше один кадр RGB565 – его порт отдаёт игре вместо видео (меню, загрузка, обучение).
.mpg: сюжетные ролики, их порт показывает сам на весь верхний экран: MPEG-1, 25 кадров/с, звук MP2, три дорожки – французский, английский, немецкий (фон уже примешан)."""
import re, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import imageio_ffmpeg, numpy as np; from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, str(Path(__file__).parent)); from ps2 import game, VID
FF = imageio_ffmpeg.get_ffmpeg_exe(); FILM = {*range(16), 17, 18, 24, 26, 27}      # остальные игра показывает внутри своих окон
def names(g): return {o[1]: m.group(1).decode() for o in g.objs if o[0] == VID and o[1] and (m := re.search(rb'((?:W|PS2)_V\d+)', g.d[o[2]:o[3]]))}
def ff(*a): r = subprocess.run([FF, '-hide_banner', '-loglevel', 'error', '-y', *map(str, a)], capture_output=True, stdin=subprocess.DEVNULL); assert not r.returncode, r.stderr[-600:]; return r.stdout
COMBO = {33: ('Комбо «Молния»', 'B A Y B', 'A'), 35: ('Комбо «Дождь менгиров»', 'B X B X', 'A'), 37: ('Комбо «Двойной торнадо»', 'B A X Y', 'A')}      # в ролике внизу кнопки PS2: X – B, квадрат – A, круг – Y, треугольник – X
def pad3ds(px, w, h, keys):
    a = np.frombuffer(px, '<u2').reshape(h, w); im = np.stack([(a >> 11) * 255 // 31, (a >> 5 & 63) * 255 // 63, (a & 31) * 255 // 31], 2).astype('u1'); S = 4; o = Image.fromarray(im).resize((400 * S, 300 * S), Image.LANCZOS); D = ImageDraw.Draw(o); f = ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf', 23 * S)
    for x, c in zip((140, 180, 220, 260, 336), keys.split() + ['A']): b = [(x - 18) * S, (271 - 18) * S, (x + 18) * S, (271 + 18) * S]; D.ellipse(b, fill=(16, 16, 20)); D.ellipse([v + d * S for v, d in zip(b, (2, 2, -2, -2))], fill={'A': (200, 44, 48), 'B': (206, 150, 24), 'X': (40, 92, 190), 'Y': (36, 140, 70)}[c]); D.text((x * S, 271 * S), c, font=f, fill='white', anchor='mm')
    q = np.asarray(o.resize((w, h), Image.LANCZOS)).astype('u2'); return ((q[..., 0] >> 3) << 11 | (q[..., 1] >> 2) << 5 | q[..., 2] >> 3).astype('<u2').tobytes()
def one(src, dst):
    n = int(re.search(r'\d+', src.stem.split('_V')[1])[0]); h = struct.unpack('<11I', open(src, 'rb').read(44)); fr, w, hg, sec, trk = h[2], h[5], h[6], h[2] * h[8] / h[7], h[10]; dst.parent.mkdir(parents=True, exist_ok=True)
    still = ff('-ss', 14 if n in COMBO else f'{sec / 2:.2f}', '-i', src, '-frames:v', 1, '-f', 'rawvideo', '-pix_fmt', 'rgb565le', '-') if n not in FILM else b''; assert n in FILM or len(still) == w * hg * 2, (src, len(still))
    if n in COMBO: still = pad3ds(still, w, hg, COMBO[n][1]); dst.with_suffix('.txt').write_bytes('\n'.join(COMBO[n]).encode())      # порт покажет это на нижнем экране, пока идёт ролик
    dst.write_bytes(struct.pack('<9I', 0x694b4942, 0, fr, 0, 0, w, hg, h[7], h[8]) + still)
    if n not in FILM: return 0
    W, H = (400, 176) if hg == 150 else (400, 240); m = dst.with_suffix('.mpg'); k = min(trk, 4)
    if m.exists(): return m.stat().st_size
    if k == 4: fc = '[0:1]asplit=3[a][b][c];' + ''.join(f'[{x}][0:{i}]amix=2:normalize=0:duration=longest,alimiter=limit=0.95:level=0[o{i}];' for i, x in ((2, 'a'), (3, 'b'), (4, 'c'))); au = ['-map', '[o2]', '-map', '[o3]', '-map', '[o4]']
    else: fc = ''; au = ['-map', '0:1'] if k else []
    ff('-i', src, '-filter_complex', fc + f'[0:0]fps=25,scale={W}:{H}:flags=lanczos[v]', '-map', '[v]', *au, '-c:v', 'mpeg1video', '-b:v', '900k', '-maxrate', '1400k', '-bufsize', '1000k', '-g', 25, '-bf', 0, *(['-c:a', 'mp2', '-ar', 32000, '-ac', 1, '-b:a', '64k'] if k else []), '-f', 'mpeg', m)
    return m.stat().st_size
def main(vid, demo, ps2, out):
    A, B = names(game((demo / 'GAME.KWN').read_bytes())), names(game((ps2 / 'GAME.KP2').read_bytes())); J = []
    for u, s in B.items():      # программа из демо зовёт общие ролики именами ПК; папка – номер из имени, делённый на 10 (у имён ПК и PS2 одинаково)
        nm = A.get(u, s); J.append((vid / f'{s}.VID', out / 'Video' / str(int(nm.split('_V')[1]) // 10) / f'{nm}.vid'))
    with ThreadPoolExecutor(4) as e: s = list(e.map(lambda j: one(*j), J))
    print(f'роликов {len(J)}, из них сюжетных {sum(map(bool, s))}, {sum(s) >> 20} МБ')
if __name__ == '__main__': main(*map(Path, sys.argv[1:5]))
