"""python ports/gt4/convert_all.py ОБРАЗ ПАПКА [ПЕСЕН] – все трассы и машины своего образа для sdmc:/3ds/gt4. Готовые файлы пропускаются."""
import subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
exe = Path(__file__).resolve().parent / 'build/pc-hw/gt4head.exe'; iso, out = sys.argv[1], Path(sys.argv[2]); [(out / d).mkdir(parents=True, exist_ok=True) for d in ('music', 'crs', 'car')]
def run(*a): return subprocess.run([str(exe), iso, *map(str, a)], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, encoding='utf-8', errors='replace').stdout
t = time.time(); print(run('pack', out).strip()); print(run('music', out, sys.argv[3] if len(sys.argv) > 3 else 10).strip().splitlines()[-1])
items = [l.split('|') for l in (out / 'list.txt').read_text(encoding='utf-8').splitlines()]
todo = [i[1] for i in items if not ((out / i[0] / f'{i[1]}.g4m').exists() and (out / i[0] / f'{i[1]}.{"run" if i[0] == "crs" else "snd"}').exists())]
parts = [todo[i:i + 12] for i in range(0, len(todo), 12)]; logs = []
with ThreadPoolExecutor(6) as ex:
    for k, r in enumerate(ex.map(lambda p: run('convert', out, *p), parts)): logs.append(r); print(f'{k + 1}/{len(parts)} {time.time() - t:.0f} с', flush=True)
(out.parent / 'convert.log').write_text('\n'.join(logs), encoding='utf-8')
bad = [l for r in logs for l in r.splitlines() if l.startswith('FAILED')]; miss = [i[1] for i in items if not (out / i[0] / f'{i[1]}.g4m').exists()]
print('\n'.join(bad)); print('нет файлов:', *miss); print(f'{sum(f.stat().st_size for f in out.rglob("*") if f.is_file()) / 2**20:.0f} МБ, {time.time() - t:.0f} с')
