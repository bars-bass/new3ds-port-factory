"""python n3ds.py ПАПКА [потоков] — собирает переведённую игру под New 3DS (ПАПКА/n3ds/xxl.3dsx). Сначала tools/x86aot/cc.py: он готовит p*.o."""
import os, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
here = Path(__file__).resolve().parent; root = here.parents[1]; aot = root / 'tools/x86aot'; sys.path.insert(0, str(root / 'tools')); from kit import find, EXE; sys.path.insert(0, str(here)); from games import TID, RU, LEAN, KAL, FAST; kit = find(); B = kit / 'devkitARM/bin'
out = Path(sys.argv[1]).resolve(); J = int(sys.argv[2]) if len(sys.argv) > 2 else 10; o3 = out / 'n3ds'; o3.mkdir(exist_ok=True); env = dict(os.environ, TMP=str(o3), TEMP=str(o3)); err = []
A = ['-march=armv6k', '-mtune=mpcore', '-mfloat-abi=hard', '-mtp=soft']; gfx = os.environ.get('GFX', 'gfx_pica'); GAME = os.environ.get('GAME', 'xxl'); X1 = GAME == 'xxl'      # GAME=другая игра – без кусков, привязанных к адресам первой части
F = ['-g', '-O2', '-w', '-std=gnu2x', *A, '-D__3DS__', '-munaligned-access', '-fwrapv', '-fno-peephole2', '-fno-strict-aliasing', '-fno-math-errno', '-ffunction-sections', f'-I{aot}', f'-I{out}', f'-I{here}', f'-I{root / "common/updater"}', f'-I{o3}', f'-DGAME_ID="{GAME}"', f'-DGAME_DIR="sdmc:/3ds/{GAME}"', f'-DGAME_NAME="{RU[GAME]}"', *([f'-DLEAN_MB={LEAN[GAME]}'] if GAME in LEAN else []), *([f'-DYP2=R32({KAL[GAME]:#x})', f'-DKAL_{GAME.upper()}'] if GAME in KAL else []), f'-DGAME_TID=0x{TID[GAME]:016x}ull', *([] if X1 else ['-DNOT_XXL1']), '-isystem', str(kit / 'libctru/include'), '-isystem', str(kit / 'portlibs/3ds/include'), *os.environ.get('CC_EXTRA', '').split()]      # CC_EXTRA – ключи для проверочной сборки
fix = out / 'fix.c'      # исправленный перевод отдельных функций, готовит split_fix.py
src = [out / 'table.c', out / 'winapi.c', root / 'common/updater/port_updater.c', *([fix] if fix.exists() else [])] + [p for p in sorted(here.glob('*.c')) if (X1 or p.stem not in ('fast', 'test_walk', 'cheats', 'dlc')) and not p.stem.startswith(('plat_', 'gfx_')) or p.stem in ('plat_3ds', 'plat_3ds_ui', 'plat_3ds_film', gfx, *([] if X1 else ['plat_3ds_video']))] + ([] if X1 else [here.parents[1] / 'ports/asterix-xxl2/kal2.c', o3 / 'fast.c'])
BOSS = GAME == 'xxl2' and (root / 'ports/asterix-xxl2/boss/boss.c').exists()      # код боссов из программы PS2, готовит ports/asterix-xxl2/boss/gen/make.py
if BOSS:
    e = [l.split() for l in (root / 'ports/asterix-xxl2/boss/boss_table.txt').read_text().splitlines()]; t = (out / 'table.c').read_text(); i = t.index('const FnEntry'); j = t.index('};', i); k = t.index('aot_count=') + 10; n = int(t[k:t.index(';', k)])
    (o3 / 'table.c').write_text(t[:i] + ''.join(f'void {f}(Ctx*);' for _, f in e) + t[i:j] + ''.join(f',{{0x{a}u,{f}}}' for a, f in e) + t[j:k] + f'{n + len(e)};\n'); src = [o3 / 'table.c' if p == out / 'table.c' else p for p in src] + [root / 'ports/asterix-xxl2/boss/boss.c']
if not X1:      # быстрые функции и защиты первой части с адресами этой игры
    t = (here / 'fast.c').read_text(encoding='utf-8')
    for a, b in FAST[GAME].items(): t = t.replace(a, b)
    (o3 / 'fast.c').write_text(t, encoding='utf-8')
def one(f):
    r = subprocess.run([B / f'arm-none-eabi-gcc{EXE}', '-c', *F, '-o', str(o3 / (f.stem + '.o')), str(f)], env=env, capture_output=True, text=True, errors='replace')
    if r.returncode: err.append((f.name, r.stderr[:2500]))
t = time.time(); T = kit / 'tools/bin'
for n in ('gfx_pica', 'gfx_fast', 'film'):
    subprocess.run([str(T / f'picasso{EXE}'), '-o', str(o3 / f'{n}.shbin'), str(here / f'{n}.v.pica')], check=True)
    (o3 / f'{n}_s.s').write_text(subprocess.run([str(T / f'bin2s{EXE}'), '-a', '4', '-H', str(o3 / f'{n}_shbin.h'), str(o3 / f'{n}.shbin')], check=True, capture_output=True, text=True).stdout + '\n')
    subprocess.run([str(B / f'arm-none-eabi-gcc{EXE}'), *A, '-c', '-o', str(o3 / f'{n}_s.o'), str(o3 / f'{n}_s.s')], check=True, env=env, capture_output=True)
with ThreadPoolExecutor(J) as p: list(p.map(one, src))
for n, e in err: print(n, e)
if err: sys.exit(1)
# функции игры, написанные заново (fast.c): в копии объектного файла прежняя становится слабой и получает второе имя x_...
NAT = [*(['f_00555880', 'f_0065b690', 'f_00418800'] if GAME == 'olympic' else ['f_00576eb0', *(['f_00534a40'] if BOSS else []), *(['f_004eb800'] if (root / 'ports/asterix-xxl2/limits.c').exists() else []), *(['f_004f17a0', 'f_0040fed0'] if 'KAL_TOUR' in os.environ.get('CC_EXTRA', '') else []), *(['f_00494690'] if 'KAL_WALK' in os.environ.get('CC_EXTRA', '') else [])]), *('f_' + b for b in FAST[GAME].values())] if not X1 else ['f_006212a0', 'f_00449520', 'f_004499f0', 'f_00471160', 'f_0041da70', 'f_004ca2f0', 'f_0058fe70', 'f_00444c00', 'f_00446360', 'f_00560bc0', 'f_00560cb0', 'f_00560d90', 'f_00560720'] + ([l[5:15] for l in fix.read_text(encoding='utf-8').splitlines() if l.startswith('void f_') and l[15:23] == '(Ctx*c){'] if fix.exists() else []); P = sorted(out.glob('p[0-9]*.o'))
for i, p in enumerate(P):
    d = p.read_bytes(); K = [n for n in NAT if b'.text.' + n.encode() + b'\0' in d]
    if not K: continue
    P[i] = o3 / ('w_' + p.name); subprocess.run([str(B / f'arm-none-eabi-objcopy{EXE}'), *(q for n in K for q in (f'--weaken-symbol={n}', f'--add-symbol=x_{n}=.text.{n}:0,global,function')), str(p), str(P[i])], check=True, env=env); NAT = [n for n in NAT if n not in K]
if NAT: sys.exit(f'нет функций для подмены: {NAT}')
rsp = o3 / 'link.rsp'; rsp.write_text('\n'.join('"' + str(p).replace('\\', '/') + '"' for p in [*P, *(o3 / (f.stem + '.o') for f in src), o3 / 'gfx_pica_s.o', o3 / 'gfx_fast_s.o', o3 / 'film_s.o']))
elf = o3 / 'xxl.elf'
for cmd in ([B / f'arm-none-eabi-gcc{EXE}', '-specs=3dsx.specs', '-g', *A, f'-Wl,-Map,{o3 / "xxl.map"}', f'@{rsp}', f'-L{kit / "portlibs/3ds/lib"}', f'-L{kit / "libctru/lib"}', '-lmbedtls', '-lmbedx509', '-lmbedcrypto', '-lcitro3d', '-lctru', '-lm', *(['-Wl,--wrap=f_004600a0'] if X1 else []), *os.environ.get('LD_EXTRA', '').split(), '-o', elf], [B / f'arm-none-eabi-size{EXE}', elf],
            [kit / f'tools/bin/smdhtool{EXE}', '--create', 'XXL', 'Ported with New 3DS Port Factory', 'New 3DS Port Factory', kit / 'libctru/default_icon.png', o3 / 'xxl.smdh'], [kit / f'tools/bin/3dsxtool{EXE}', elf, o3 / 'xxl.3dsx', f'--smdh={o3 / "xxl.smdh"}']):
    r = subprocess.run([str(x) for x in cmd], env=env, capture_output=True, text=True, errors='replace'); print('\n'.join(l for l in (r.stdout + r.stderr).splitlines() if 'GNU-stack' not in l and 'deprecated' not in l)[:3000])
    if r.returncode: sys.exit(r.returncode)
print(f'готово за {time.time() - t:.0f} c: {o3 / "xxl.3dsx"}, {(o3 / "xxl.3dsx").stat().st_size >> 20} МБ')
