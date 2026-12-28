"""python ports/burnout3/tracks.py [СЕКУНД] [ТРАССА ...] – проехать пилотом игры каждую трассу (подмена папки, track.txt) и собрать снимки и время кадра.
Берёт готовую сборку build/t/burnout3.cxi; итог – build/tracks.txt и build/tracks/*.png.
EMU=2 – на втором эмуляторе: две половины списка можно гонять одновременно."""
import os, re, shutil, subprocess, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; out = here / 'build/tracks'; out.mkdir(exist_ok=True)
emu = '2' if os.environ.get('EMU') == '2' else ''; sec = sys.argv[1] if len(sys.argv) > 1 else '50'; names = sys.argv[2:] or [f'{r.name}/{t.name}' for r in (here / 'build/disc/tracks').iterdir() if r.is_dir() for t in sorted(r.iterdir()) if (t / 'SOUND.AWD').exists()]
for n in names:
    (here / f'build/play{emu}.png').unlink(missing_ok=True)
    e = dict(os.environ, AUTO='race', FLAGS=f'video_falso.on piloto_ia.on track.txt={n} shots.txt=120+9+1800'); r = subprocess.run([sys.executable, str(here / 'play.py'), sec, 't'], env=e, capture_output=True, text=True, encoding='utf-8').stdout.strip().splitlines()
    log = (here / f'build/run{emu}.txt').read_text(encoding='utf-8', errors='replace'); f = [int(b) for a, b, c in re.findall(r'КАДРЫ (\d+): (\d+) мкс на кадр, вызовов (\d+)', log) if int(a) >= 1800 and int(c) > 150]; m = [int(x) for x in re.findall(r'линейной (\d+) КБ', log)]
    w = re.findall(r'WMA COMIENZO: leidos (\d+), entregados (\w+) de (\w+)', log); cut = sum(a != b for _, a, b in w); nw = f'{len(w)} (до {max([int(x[0]) for x in w] or [0]) >> 10} КБ)' # начало звука должно быть целым
    s = f'{n}: волн {nw}, оборванных {cut}, ' + (f'среднее {sum(f) / len(f) / 1000:.1f} мс, худшее {max(f) / 1000:.1f}, доля хуже 33 мс {sum(x > 34000 for x in f) * 100 // len(f)} %, замеров {len(f)}, памяти в остатке {min(m)} КБ' if f else 'ДО ГОНКИ НЕ ДОШЛА') + ' | ' + ' '.join(r[:1])
    print(s, flush=True); open(here / 'build/tracks.txt', 'a', encoding='utf-8').write(s + '\n')
    if (here / f'build/play{emu}.png').exists(): shutil.copy2(here / f'build/play{emu}.png', out / (n.replace('/', '_') + '.png'))
