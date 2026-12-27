"""python cc.py ПАПКА [потоков] [шаблон] [флаги] — собирает переведённые файлы под ARM11 параллельно."""
import os, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
here = Path(__file__).resolve().parent; sys.path.insert(0, str(here.parent)); from kit import find, EXE; kit = find()
G = str(kit / f'devkitARM/bin/arm-none-eabi-gcc{EXE}'); out = Path(sys.argv[1]).resolve(); J = int(sys.argv[2]) if len(sys.argv) > 2 else 10
pat = sys.argv[3] if len(sys.argv) > 3 else 'p*.c'; opt = sys.argv[4].split() if len(sys.argv) > 4 else ['-O2']
env = dict(os.environ, TMP=str(out), TEMP=str(out)); err = []
def one(f):
    o = f.with_suffix('.o')
    if o.exists() and o.stat().st_mtime > max(f.stat().st_mtime, (here / 'aot.h').stat().st_mtime): return 0
    t = time.time(); r = subprocess.run([G, '-c', *opt, '-std=gnu2x', '-march=armv6k', '-mtune=mpcore', '-mfloat-abi=hard', '-munaligned-access', '-fwrapv', '-fno-peephole2', '-fno-strict-aliasing', '-fno-math-errno', '-ffunction-sections', '-w', f'-I{here}', '-o', str(o), str(f)], env=env, capture_output=True, text=True, errors='replace')
    if r.returncode: err.append((f.name, r.stderr[:1500]))
    return time.time() - t
t = time.time(); fs = sorted(out.glob(pat))
with ThreadPoolExecutor(J) as p: ts = list(p.map(one, fs))
print(f'{len(fs)} файлов, {time.time() - t:.0f} c, ошибок {len(err)}, самый долгий {max(ts):.0f} c')
for n, e in err[:4]: print(n, e)
subprocess.run([str(kit / f'devkitARM/bin/arm-none-eabi-size{EXE}'), '-t', *[str(f.with_suffix('.o')) for f in fs if f.with_suffix('.o').exists()]], stdout=open(out / 'size.txt', 'w'))
print(open(out / 'size.txt').read().strip().split('\n')[-1])
