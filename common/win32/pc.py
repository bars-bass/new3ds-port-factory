"""python pc.py ПАПКА [потоков] — собирает переведённую игру под ПК для отладки (компилятор Zig из tools/_venv)."""
import sys, subprocess, time, os
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import ziglang; Z = str(Path(ziglang.__file__).parent / 'zig.exe'); here = Path(__file__).resolve().parent; aot = here.parents[1] / 'tools/x86aot'
out = Path(sys.argv[1]).resolve(); J = int(sys.argv[2]) if len(sys.argv) > 2 else 10; pc = out / 'pc'; pc.mkdir(exist_ok=True); err = []
F = ['-target', 'x86_64-windows-gnu', '-g', '-w', '-std=gnu2x', '-fwrapv', '-fno-strict-aliasing', '-fno-math-errno', '-fno-sanitize=all', '-ffp-contract=off', '-DRT_RING', f'-I{aot}', f'-I{out}', f'-I{here}']
sys.path.insert(0, str(here)); from games import KAL; GAME = os.environ.get('GAME', 'xxl'); F += os.environ.get('CC_EXTRA', '').split() + ([f'-DYP2=R32({KAL[GAME]:#x})', f'-DKAL_{GAME.upper()}'] if GAME in KAL else [])      # другая игра: вместо cheats.c, dlc.c и fast.c – kal2.c
hd = max(p.stat().st_mtime for p in [aot / 'aot.h'])
def one(f):
    own = f.parent == here; o = pc / (f.stem + '.obj'); new = max(f.stat().st_mtime, hd, *(h.stat().st_mtime for h in here.glob('*.h')) if own or f.stem == 'winapi' else (0,))
    if o.exists() and o.stat().st_mtime > new: return
    r = subprocess.run([Z, 'cc', '-c', '-O1', *F, '-o', str(o), str(f)], capture_output=True, text=True, errors='replace')
    if r.returncode: err.append((f.name, r.stderr[:2500]))
t = time.time(); src = sorted(out.glob('p[0-9]*.c')) + [out / 'table.c', out / 'winapi.c'] + [p for p in sorted(here.glob('*.c')) if not p.stem.startswith('plat_') and not p.stem.startswith('gfx_') or p.stem in ('plat_pc', os.environ.get('GFX', 'gfx_null'))]
src = [p for p in src if p.stem != 'test_d3d' and (GAME not in KAL or p.stem not in ('fast', 'test_walk', 'cheats', 'dlc'))] + ([here.parents[1] / 'ports/asterix-xxl2/kal2.c'] if GAME in KAL else [])
with ThreadPoolExecutor(J) as p: list(p.map(one, src))
for n, e in err[:5]: print(n, e)
if err: sys.exit(f'ошибок {len(err)}')
rsp = pc / 'link.rsp'; rsp.write_text('\n'.join('"' + str(pc / (f.stem + '.obj')).replace('\\', '/') + '"' for f in src))
r = subprocess.run([Z, 'cc', '-target', 'x86_64-windows-gnu', '-g', '-o', str(pc / 'game.exe'), '@' + str(rsp).replace('\\', '/'), '-lwinmm'], capture_output=True, text=True, errors='replace')
print(r.stderr[:2500] if r.returncode else f'собрано за {time.time() - t:.0f} c: {pc / "game.exe"}'); sys.exit(r.returncode)
