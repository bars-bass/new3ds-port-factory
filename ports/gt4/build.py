"""Сборка ядра GT4 Revisited без графики.
python ports/gt4/build.py pc|3ds exact|hw     – эталон на ПК или замер на консоли, точный или аппаратный float
python ports/gt4/build.py 3ds hw --game       – сама игра (gt4.3dsx)
Файлы, которые не собрались (им нужна графика), пропускаются: если они нужны, об этом скажет компоновщик."""
import os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); sys.stderr.reconfigure(encoding='utf-8')
here = Path(__file__).resolve().parent; root = here.parents[1]
src = root / 'tools/_src/GT4-revisited'; eng = src / 'engine/gt3r'
plat, mode = sys.argv[1], sys.argv[2]
assert plat in ('pc', '3ds') and mode in ('exact', 'hw')
snd = '--sound' in sys.argv; mix = '--mix' in sys.argv # звук гонки в файл на ПК: микшером движка или нашим
out = here / 'build' / f'{plat}-{mode}{"-sound" * snd}{"-mix" * mix}'; out.mkdir(parents=True, exist_ok=True)
gen = here / 'build/generated'; gen.mkdir(exist_ok=True)
def put(p, t):
    if not p.exists() or p.read_text(encoding='utf-8') != t: p.write_text(t, encoding='utf-8')
ver = lambda f: re.search(r'VERSION (\d+)\.(\d+)\.(\d+)', re.search(r'project\([^)]*\)', (f / 'CMakeLists.txt').read_text(encoding='utf-8'))[0]).groups()
a = ver(eng); put(gen / 'gt3r_version.h', f'#pragma once\n#define GT3R_VERSION "{".".join(a)}"\n#define GT3R_VERSION_MAJOR {a[0]}\n#define GT3R_VERSION_MINOR {a[1]}\n#define GT3R_VERSION_PATCH {a[2]}\n')
put(gen / 'gt4r_version.h', f'#pragma once\n#define GT4R_VERSION "{".".join(ver(src))}"\n')

# Хлопки выхлопа: из файла движка нужна только логика, без отрисовки пламени.
first = gen / 'first/gt4r/race'; first.mkdir(parents=True, exist_ok=True)
t = (src / 'src/gt4r/race/exhaust_flames.h').read_text(encoding='utf-8')
put(first / 'exhaust_flames.h', re.sub(r'#include "render/.*\n|namespace render = .*\n', '', t[:t.index("// A car's exhaust end")]) + '} // namespace gt4r::race\n')
t = (src / 'src/gt4r/race/exhaust_flames.cpp').read_text(encoding='utf-8')
b = t[t.index('namespace gt4r::race'):t.index('Mat4 columns(')] + '} // namespace\n' + t[t.index('void ExhaustFlames::reset'):t.index('std::vector<ExhaustEnd> read_exhaust_ends')]
put(gen / 'exhaust_flames.cpp', '#include "gt4r/race/exhaust_flames.h"\n#include <algorithm>\n#include <bit>\n#include <cmath>\n#include <cstring>\n' + re.sub(r'using render::Mat4;\n|using RVec = .*\n', '', b) + '} // namespace gt4r::race\n')

kit = root.parents[1] / 'devkitPro'
over = [f'-I{here}/shim/over'] * (plat == '3ds') + [f'-I{here}/shim/mix'] * (mix or plat == '3ds') + ['-DGT4_SOUND=1'] * snd + ['-DGT4_MIX=1'] * mix
common = [*over, f'-I{gen}/first', '-O2', '-ffp-contract=off', '-ffunction-sections', '-fdata-sections', '-w', '-g1', f'-DGT4_HWFLOAT={int(mode == "hw")}',
          f'-I{src}/src', f'-I{eng}/src', f'-I{gen}', f'-I{here}/shim']
env = dict(os.environ, TMP=str(out), TEMP=str(out))
if plat == 'pc':
    # zig берём готовым из основной папки (только запуск), кэш – у себя.
    zig = next(p for p in (root / 'tools/_venv', root.parent / 'new3ds-ports/tools/_venv') if p.exists()) / 'Lib/site-packages/ziglang/zig.exe'
    env.update(ZIG_GLOBAL_CACHE_DIR=str(here / 'build/zig'), ZIG_LOCAL_CACHE_DIR=str(here / 'build/zig'))
    arch = ['-target', 'x86_64-windows-gnu', '-mcpu=baseline', '-fno-sanitize=undefined']
    cxx = [str(zig), 'c++', *arch, '-std=gnu++20', *common, f'-I{here}/shim/pc']; ar = [str(zig), 'ar']
    extra = [here / 'shim/pc/inflate.cpp']; exe = out / 'gt4head.exe'
else:
    b = kit / 'devkitARM/bin'; arch = ['-march=armv6k', '-mtune=mpcore', '-mfloat-abi=hard', '-mtp=soft']
    cxx = [str(b / 'arm-none-eabi-g++.exe'), *arch, '-std=gnu++23', '-D_GNU_SOURCE', '-D__3DS__', '-DGT4_COURSE="tsukuba"', '-DGT4_STEPS=1200', '-mword-relocations', '-Wno-psabi', *common, f'-isystem{kit}/libctru/include', f'-isystem{kit}/portlibs/3ds/include']
    ar = [str(b / 'arm-none-eabi-ar.exe')]; extra = []; exe = out / 'gt4bench.elf'

# sources.txt – список нужных файлов движка, его пишет сам скрипт по карте первой удачной компоновки (--all – собрать заново всё).
lst = here / 'sources.txt'
if lst.exists() and '--all' not in sys.argv:
    lib = [src / x for x in lst.read_text().split()]
    if plat == 'pc': # проверка по записям с PS2 есть только на ПК
        more = [src / f'src/gt4r/race/{r}.cpp' for r in 'demonstration_run demonstration_run_prologue race_flow race_start license_rules license_prologue start_rule aspec_points sections display_mode_prologue spec_ii_switches'.split()]
        more += [f for d in ('sim', 'formats/replay', 'formats/db') for f in sorted((src / 'src/gt4r' / d).rglob('*.cpp'))]
        more += [src / f'src/gt4r/{x}.cpp' for x in 'race/gadgets race/gadget_bodies race/race_display save/codec menu/image_pack race/car_spec race/drive_camera formats/model/car_model formats/model/model_script'.split()] + [eng / f'src/{x}.cpp' for x in 'render/math3d race/hood_camera race/custom_cameras'.split()]
        more += [eng / f'src/{x}.cpp' for x in 'vfs/vfs vfs/mod_archive vfs/mod_manifest game/gt_parts game/data/car_database disc/disc disc/region disc/volume formats/png_writer'.split()]
        lib += [f for f in dict.fromkeys(more) if f not in lib]
else:
    dirs = [src / 'src/gt4r' / d for d in ('base', 'disc', 'formats', 'sim', 'script')] + [eng / 'src' / d for d in ('base', 'disc', 'formats', 'sim', 'vfs', 'game/data', 'track')]
    race = 'demonstration_run demonstration_run_prologue race_flow race_start license_rules license_prologue start_rule aspec_points sections display_mode_prologue spec_ii_switches'.split()
    lib = [f for d in dirs for f in sorted(d.rglob('*.cpp'))] + [src / f'src/gt4r/race/{r}.cpp' for r in race] + [eng / 'src/race/car_lamp_list.cpp']
own = sorted((here / 'source').glob('*.cpp')) + [here / 'shim/sdl_min.cpp'] + extra
game = '--game' in sys.argv
sounds = [src / f'src/gt4r/{x}.cpp' for x in 'audio/car_sound audio/race_sound audio/sound_library audio/sound_driver audio/layer_player audio/course_sound audio/sim_sound_state audio/race_tables audio/race_playlist audio/menu_sound formats/sound/inst_bank formats/sound/sound_index formats/sound/sqt race/race_flow'.split()]
sounds += [eng / f'src/{x}.cpp' for x in 'audio/surround_cue formats/ps_adpcm formats/sound/engn formats/sound/crss formats/sound/spu formats/sound/mads'.split()]
sounds = [f for f in sounds if f.exists()] + [gen / 'exhaust_flames.cpp']
if plat == 'pc' and not mix: sounds += [eng / 'src/audio/voice_mixer.cpp', eng / 'src/audio/spu_reverb.cpp']
if plat == 'pc' or game: lib += [f for f in sounds if f not in lib]
if snd:
    exe = out / 'gt4sound.exe'
    own = [f for f in own if f.name not in ('main_3ds.cpp', 'main_pc.cpp', 'convert.cpp')]
    lib += [src / 'src/gt4r/audio/render.cpp']
if game:
    exe = out / 'gt4.elf'
    own = [f for f in own if f.name not in ('main_3ds.cpp', 'main_pc.cpp', 'headless.cpp', 'convert.cpp', 'soundtest.cpp')] + sorted((here / 'source/game').glob('*.cpp')) + [root / 'tools/_src/lz4/lz4.c', root / 'common/updater/port_updater.c']
    cxx.extend([f'-I{root}/tools/_src/lz4', f'-I{root}/common/updater'])
    more = [src / f'src/gt4r/{x}.cpp' for x in 'race/car_pose race/drive_camera formats/model/model_script'.split()] + [eng / f'src/{x}.cpp' for x in 'formats/course/visibility render/math3d race/wheel_fx race/hood_camera race/custom_cameras'.split()]
    lib += [f for f in more if f not in lib]
    for f in (here / 'source/game').glob('*.pica'): # шейдер – сразу в заголовок
        n = f.name.split('.')[0]; bin = out / f'{n}.shbin'
        subprocess.run([str(kit / 'tools/bin/picasso.exe'), '-o', str(bin), str(f)], check=True)
        b_ = bin.read_bytes(); put(gen / f'{n}_shbin.h', f'#pragma once\n// из {f.name}\nalignas(4) static const unsigned char {n}_shbin[] = {{{",".join(map(str, b_))}}};\nstatic const unsigned {n}_shbin_size = {len(b_)};\n')
if game: # шрифт – туда же
    bin = out / 'font.bcfnt'; subprocess.run([str(kit / 'tools/bin/mkbcfnt.exe'), '-s', '20', '-w', str(here / 'font.txt'), '-o', str(bin), str(root / 'tools/_src/font/RussoOne-Regular.ttf')], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    b_ = bin.read_bytes(); put(gen / 'font_data.h', f'#pragma once\nalignas(8) static const unsigned char font_data[] = {{{",".join(map(str, b_))}}};\n')
def obj(f): return out / (re.sub(r'[^\w.]', '_', str(f.relative_to(root))) + '.o')
def fresh(f):
    o = obj(f); d = o.with_suffix('.d')
    if not o.exists() or not d.exists(): return False
    t = o.stat().st_mtime
    deps = re.findall(r'(?:\\ |\S)+', d.read_text(encoding='utf-8', errors='replace').replace('\\\n', ' ').split(': ', 1)[-1])
    try: return all(os.stat(x.replace('\\ ', ' ')).st_mtime <= t for x in deps)
    except OSError: return False
def cc(f):
    o = obj(f); bad = o.with_suffix('.err')
    if fresh(f): return f, None
    if f in lib and bad.exists() and bad.stat().st_size and bad.stat().st_mtime > max(f.stat().st_mtime, (here / 'build.py').stat().st_mtime): return f, 'раньше не собрался'
    vfs = [f'-I{here}/shim/over', '-DVfs=SoundVfs'] if snd and (f in own or f in sounds) else [] # на ПК файловый слой подменяем только звуку
    cmd = [str(b / 'arm-none-eabi-gcc.exe') if (plat == '3ds' and f.suffix == '.c') else cxx[0], *(['-std=gnu11' if x == '-std=gnu++23' else x for x in cxx[1:]] if (plat == '3ds' and f.suffix == '.c') else cxx[1:])]
    r = subprocess.run([*cmd[:2], *vfs, *cmd[2:], '-MMD', '-MF', str(o.with_suffix('.d')), '-c', str(f), '-o', str(o)], capture_output=True, text=True, encoding='utf-8', errors='replace', env=env, cwd=out)
    if r.returncode: o.unlink(missing_ok=True); bad.write_text(r.stderr, encoding='utf-8'); return f, r.stderr
    bad.unlink(missing_ok=True); return f, None
t = time.time()
with ThreadPoolExecutor(int(os.environ.get('JOBS', '11'))) as ex: res = list(ex.map(cc, own + lib))
bad = [(f, e) for f, e in res if e]
print(f'{plat}-{mode}: собрано {len(res) - len(bad)} из {len(res)}, {time.time() - t:.0f} с; журналы ошибок – {out}\\*.err')
for f, e in bad:
    if f in own: sys.exit(f'{f}\n{e[:3000]}')
arc = out / 'libgt4.a'; arc.unlink(missing_ok=True)
rsp = out / 'objs.rsp'; rsp.write_text('\n'.join(str(obj(f)).replace('\\', '/') for f, e in res if not e and f in lib))
subprocess.run([*ar, 'rcs', str(arc), f'@{rsp}'], check=True, env=env)
mine = [str(obj(f)) for f in own]
if plat == 'pc': link = [str(zig), 'c++', *arch, *mine, str(arc), '-Wl,--gc-sections', '-lpsapi', '-o', str(exe)]
else: link = [cxx[0], '-specs=3dsx.specs', '-g', *arch, f'-Wl,--gc-sections,-Map,{exe.with_suffix(".map")}', *mine, str(arc), f'-L{kit}/portlibs/3ds/lib', f'-L{kit}/libctru/lib', '-lmbedtls', '-lmbedx509', '-lmbedcrypto', '-lz', '-lcitro2d', '-lcitro3d', '-lctru', '-lm', '-o', str(exe)]
r = subprocess.run(link, capture_output=True, text=True, encoding='utf-8', errors='replace', env=env)
(out / 'link.log').write_text(r.stderr, encoding='utf-8')
if r.returncode:
    u = sorted(set(re.findall(r'undefined (?:symbol: |reference to `)([^\n\']+)', r.stderr)))
    sys.exit('не скомпоновалось:\n' + ('\n'.join(u[:60]) or r.stderr[-3000:]))
if not lst.exists() and plat == '3ds':
    m = exe.with_suffix('.map').read_text(encoding='utf-8', errors='replace')
    used = [f for f in lib if f'({obj(f).name})' in m]
    lst.write_text('\n'.join(f.relative_to(src).as_posix() for f in used) + '\n'); print(f'sources.txt: нужно {len(used)} из {len(lib)}')
if plat == '3ds': subprocess.run([str(kit / 'tools/bin/3dsxtool.exe'), str(exe), str(exe.with_suffix('.3dsx'))], check=True); subprocess.run([str(b / 'arm-none-eabi-size.exe'), str(exe)])
print('готово', exe)
