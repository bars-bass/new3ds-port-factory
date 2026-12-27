"""python ports/gt4/phys_all.py ОБРАЗ [ШАГОВ] – физика на ПК на каждой трассе меню, машин столько, сколько мест на старте (до 6).
Печатает трассы, где гонка не запустилась или едут не все. Подробно – build/phys95.txt."""
import concurrent.futures as cf, re, subprocess, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; data = here / 'build/full/gt4'; steps = sys.argv[2] if len(sys.argv) > 2 else '2400'
C = [l.split('|') for l in (data / 'list.txt').read_text(encoding='utf-8').splitlines() if l.startswith('crs|')]
def one(c):
    n = min(6, int(c[3])); r = subprocess.run([str(here / 'build/pc-hw/gt4head.exe'), sys.argv[1], 'check', str(data), c[1], str(n), steps], capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=300)
    l = next((x for x in r.stdout.splitlines() if 'from gt4.dat' in x), ''); m = re.search(r'едут (\d+)', l); return c[1], n, int(m[1]) if m else -1, l or (r.stderr.strip().splitlines() or ['?'])[-1]
with cf.ThreadPoolExecutor(8) as ex: R = list(ex.map(one, C))
(here / 'build/phys95.txt').write_text('\n'.join(x[3] for x in R), encoding='utf-8'); print(f'трасс {len(R)}, запустились {sum(x[2] >= 0 for x in R)}, едут все {sum(x[2] == x[1] for x in R)}')
for x in R:
    if x[2] != x[1]: print(x[3][:220])
