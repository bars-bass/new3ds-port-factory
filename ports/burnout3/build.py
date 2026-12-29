"""python ports/burnout3/build.py [ЧАСТЬ ФЛАГОВ] – сборка Burnout 3 под New 3DS: правки, данные из своего default.xbe, код, компоновка, CXI/CIA.
Env: JOBS (потоков, 8), PROF=1 – замер времени по функциям (build/3ds-prof), IND=1 – журнал косвенных вызовов для calls.py (build/3ds-ind), EA=1 – полная проверка каждого адреса (медленно, для поиска обращений к железу Xbox), ONLY=1 – без упаковки, DEFS – ещё -D."""
import concurrent.futures as cf, hashlib, json, os, re, subprocess, sys, time
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; root = here.parents[1]; tree = here / 'build/tree'; gen = here / 'build/generated'
dk = root.parents[1] / 'devkitPro'; gcc = dk / 'devkitARM/bin/arm-none-eabi-gcc.exe'; ctru = dk / 'libctru'; ea = bool(os.environ.get('EA')); prof = bool(os.environ.get('PROF')); dbg = ea or prof or bool(os.environ.get('DBG')); out = here / ('build/3ds-ea' if ea else 'build/3ds-prof' if prof else 'build/3ds-ind' if os.environ.get('IND') else 'build/3ds'); V = tree / 'src/platform/vita'
FL = '-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -ffp-contract=off -fno-strict-aliasing -ffunction-sections -fdata-sections -std=gnu11 -w -D__3DS__'.split()
PORT = [*FL, *'-DXB_EN_VITA -DXB_ESTATICO -DB3_SIN_ANILLO -DB3_COLA_FUERA'.split(), *(['-DB3_EA_FULL'] if ea else []), *(['-DB3_IND'] if os.environ.get('IND') else []), *[f'-D{d}' for d in os.environ.get('DEFS', '').split()], '-I', tree / 'src', '-I', tree / 'src/platform/xbox', '-I', V, '-I', here / 'shim', '-include', here / 'shim/b3_3ds.h']
SKIP = {'b3gxm.c', 'b3shacc.c', 'trofeos.c', 'intro_video.c', 'heapprof.c', 'relleno_sce.c', 'gl_mac.c', 'main.c', 'decomp_selftest.c', 'frontend_vita.c', 'host_simbolos.c', 'input_vita.c', 'logred.c', 'musica_vita.c', 'race_vita.c', 'render3d.c', 'vtext.c',
        'boot_shims_banco_sd.c', 'boot_shims_depura_red.c', 'boot_shims_host_diag.c', 'boot_shims_ventana.c'} # GXM, трофеи, своё меню автора, диагностика – не нужны
good = lambda d, p='*.c': sorted(f for f in d.glob(p) if not re.search(r' \d+\.c$', f.name)); names = lambda n: set((tree / 'docs/decomp' / n).read_text().split())
def jobs():
    hot = names('caliente.txt'); cold = (names('frias_tam.txt') | names('frias_extra.txt')) - names('carrera_calientes.txt'); full = set((here / 'ea_full.txt').read_text().split()); r = []
    for g, fs in (('lift', good(V / 'boot_lift')), ('nat', good(tree / 'src/decomp/sin_modulo') + good(tree / 'src/decomp/d3d_nat')), ('hot', good(V / 'caliente')), ('port', [f for f in good(V) if f.name not in SKIP] + [tree / 'src/platform/xbox' / n for n in ('xespacio.c', 'xdsound.c')]),
                  ('gen', [gen / n for n in ('faltan.c', 'ctors.c', 'tabla_fn.c')]), ('own', good(here / 'source') + [root / 'tools/_src/lz4/lz4.c'])):
        for f in fs:
            a = f.stem[3:]; x = [*PORT, '-Os' if g == 'gen' or g == 'lift' and a in cold else '-O2']
            if g == 'nat': x += ['-DB3_NATIVA=1'] + ([f'-D{f.stem}={f.stem}_nat'] if a in hot else [])
            if a in full: x.append('-DB3_EA_FULL')
            if prof and g not in ('own', 'gen'): x += ['-pg'] # замер по функциям: source/prof.c
            if g == 'own': x = [*FL, '-O2', '-I', gen, '-I', root / 'tools/_src/lz4', '-I', root / 'common/updater', *(['-DB3_EA_FULL'] if ea else []), *(['-DB3_WATCH'] if dbg else []), *(['-DB3_PROF'] if prof else []), '-I', here / 'shim', '-I', ctru / 'include', '-I', tree / 'src', '-I', V, '-include', here / 'shim/b3_3ds.h', *(['-pg'] if prof and f.name in ('gl.c', 'comb.c', 'tex.c', 'fast.c') else [])]
            r.append((g, f, [str(y) for y in x]))
    r.append(('upd', root / 'common/updater/port_updater.c', [str(y) for y in [*FL, '-O2', '-I', root / 'common/updater', '-I', ctru / 'include', '-I', dk / 'portlibs/3ds/include']]))
    return r + [('gen', gen / 'xb_defsyms_abs.S', []), ('own', here / 'source/bigcall.S', ['-march=armv6k', '-mfloat-abi=hard'])]
def run(j):
    g, f, x = j; o = out / g / (f.stem + '.o'); k = hashlib.md5(' '.join(x).encode()).hexdigest(); s = o.with_suffix('.d')
    if o.exists() and s.exists(): # пересобираем, если новее стал файл, заголовок или другие флаги
        t = o.stat().st_mtime; d = s.read_text(encoding='utf-8', errors='replace')
        if d.startswith(k) and all(stamp(p) <= t for p in re.findall(r'(?:\\ |\S)+', d[33:].split(':', 1)[1].replace('C:', 'C\0').split(': ', 1)[-1].replace('C\0', 'C:').replace('\\\n', ' '))): return None
    r = subprocess.run([str(gcc), *x, '-MMD', '-MF', str(s), '-c', str(f), '-o', str(o)], capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode: o.unlink(missing_ok=True); return f'{f.name}: ' + '\n'.join([l for l in r.stderr.splitlines() if 'error' in l][:4] or [r.stderr[-300:]])
    s.write_text(k + '\n' + (s.read_text(encoding='utf-8', errors='replace') if s.exists() else ':'), encoding='utf-8'); return ''
MAC = { # повторяющиеся куски source/shaders.pica
    'POS': [f'dp4 opos.{c}, M[{i}], ipos' for i, c in enumerate('xyzw')], 'COL': ['mul r1, CM, {}', 'add oclr, CA, r1'], 'UV0': ['mul r2.xy, T0.xy, iuv.xy', 'add r2.xy, T0.zw, r2.xy', 'mov otc0, r2'],
    # нормаль 11:11:10 -> r5.xyz
    'NRM': ['mul r4.y, n1.x, inrm.y', 'mul r4.z, n1.y, inrm.z', 'flr r4.yz, r4.xyzw', 'mov r5.x, inrm.x', 'mul r3.x, n1.z, inrm.y', 'add r5.x, r5.x, r3.x', 'mul r3.x, n1.w, r4.y', 'add r5.x, r5.x, -r3.x', 'mul r3.x, n2.x, inrm.z', 'add r5.y, r4.y, r3.x',
            'mul r3.x, n1.w, r4.z', 'add r5.y, r5.y, -r3.x', 'mul r3.x, n2.y, inrm.w', 'add r5.z, r4.z, r3.x', 'mov r6.xyz, n3.xyz', 'sge r6.xyz, r5.xyz, r6.xyz', 'mul r6.xyz, n4.xyz, r6.xyz', 'add r5.xyz, r5.xyz, -r6.xyz', 'mul r5.xyz, n5.xyz, r5.xyz'],
    # машина: X0-2 мир, X3-6 свет (квадратичная форма), X7 камера, X8 Френель; отражение – точка на круглой карте
    'CAR': ['dp3 r7.x, X[0].xyz, r5.xyz', 'dp3 r7.y, X[1].xyz, r5.xyz', 'dp3 r7.z, X[2].xyz, r5.xyz', 'mov r7.w, k.y', 'dp4 r8.x, X[3], r7', 'dp4 r8.y, X[4], r7', 'dp4 r8.z, X[5], r7', 'dp4 r8.w, X[6], r7', 'dp4 r1.x, r8, r7', 'max r1.x, k.x, r1.x',
            'dp4 r3.x, X[0], ipos', 'dp4 r3.y, X[1], ipos', 'dp4 r3.z, X[2], ipos', 'add r3.xyz, X[7].xyz, -r3.xyz', 'dp3 r3.w, r3.xyz, r3.xyz', 'max r3.w, n3.w, r3.w', 'rsq r3.w, r3.w', 'mul r3.xyz, r3.xyz, r3.www', 'dp3 r6.x, r7.xyz, r3.xyz', 'max r6.y, r6.x, -r6.x', 'add r6.y, X[8].w, -r6.y', 'mul r6.z, r6.y, r6.y', 'mul r6.z, r6.z, r6.z', 'mul r6.y, r6.z, r6.y', 'mul r6.y, X[8].y, r6.y', 'add r6.y, X[8].x, r6.y', 'min r6.y, X[8].z, r6.y',
            'mov r1.yz, r1.xx', 'mov r1.w, r6.y', 'max r1.w, k.x, r1.w', 'mov oclr, r1', 'mul r6.x, k.w, r6.x', 'mul r8.xyz, r7.xyz, r6.xxx', 'add r8.xyz, r8.xyz, -r3.xyz', 'add r6.x, k.y, r8.y', 'mul r6.x, k.w, r6.x', 'max r6.x, n3.w, r6.x', 'rsq r6.x, r6.x', 'mul r6.x, k.z, r6.x', 'mul r2.xy, r8.xz, r6.xx', 'add r2.xy, k.zz, r2.xy', 'mov otc1, r2', 'end'] }
def shaders(): # source/shaders.pica -> build/generated/shaders.h (сами шейдеры и их номера)
    src = here / 'source/shaders.pica'; o = gen / 'shaders.h'; head, *body = src.read_text(encoding='utf-8').split('\n;; '); d = gen / 'pica'; d.mkdir(exist_ok=True); fs = []; names_ = []
    if o.exists() and o.stat().st_mtime > max(src.stat().st_mtime, Path(__file__).stat().st_mtime): return
    for b in body:
        n, t = b.split('\n', 1); L = [f'.entry m_{n.strip()}\n.proc m_{n.strip()}'] # у каждого шейдера – только нужные ему выходы
        for l in t.splitlines(): w = l.split(None, 1); L += ['\t' + x.format(w[1] if len(w) > 1 else '') for x in MAC[w[0]]] if w and w[0] in MAC else [l]
        t = '\n'.join(L); h = '\n'.join(l for l in head.splitlines() if not l.startswith('.out ') or re.search(rf'\b{l.split()[1]}\b', t)); f = d / f'{n.strip()}.v.pica'; f.write_text(h + '\n' + t + '\n.end\n', encoding='utf-8', newline='\n'); fs.append(f); names_.append(n.strip())
    r = subprocess.run([str(dk / 'tools/bin/picasso.exe'), '-o', str(d / 'all.shbin'), *map(str, fs)], capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=30)
    if r.returncode: sys.exit('шейдеры: ' + r.stderr[-1500:])
    b = (d / 'all.shbin').read_bytes(); o.write_text('enum { ' + ', '.join(f'S_{n}' for n in names_) + ', S_COUNT };\nstatic const unsigned char shaders_bin[] __attribute__((aligned(4))) = { ' + ','.join(map(str, b)) + ' };\n'); print('шейдеров:', len(fs), 'байт:', len(b))
def variants(): # тексты вершинных программ автора -> их номера (vars.h: свёртка FNV, номер)
    t = (V / 'nv2a_nativo.inc').read_text(encoding='utf-8', errors='replace'); o = gen / 'vars.h'; r = {}
    def src(n): b = re.search(rf'static const char {n}\[\] =(.*?);\s*(?:/\*.*?\*/\s*)?\n(?=static|#|/\*|\s*$)', t, re.S).group(1); return ''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', re.sub(r'/\*.*?\*/', '', b, flags=re.S))).encode().decode('unicode_escape')
    def fnv(x):
        h = 2166136261
        for c in x.encode('latin-1'): h = (h ^ c) * 16777619 & 0xFFFFFFFF
        return h
    tab = re.findall(r'\{ (nat_vs_\w+), "', t[t.index('nat_var[NAT_VAR_N] ='):]); assert len(tab) == 27, len(tab)
    for i, n in [*enumerate(tab), (30, 'nat_vs_i'), (31, 'nat_vs_il'), (32, 'nat_vs')]: r.setdefault(fnv(src(n)), i)
    x = ', '.join(f'0x{h:08X}u, {i}' for h, i in r.items()) + '\n'
    if not o.exists() or o.read_text() != x: o.write_text(x)
ST = {}
def stamp(p):
    p = p.replace('\\ ', ' ')
    if p not in ST:
        try: ST[p] = os.stat(p).st_mtime
        except OSError: ST[p] = 1e18
    return ST[p]
def main():
    subprocess.run([sys.executable, str(here / 'patch.py')], check=True); t = time.time()
    lz = root / 'tools/_src/lz4'; lz.mkdir(parents=True, exist_ok=True) # распаковка данных игры: LZ4 1.10.0, лицензия BSD-2
    for n in ('lz4.c', 'lz4.h', 'LICENSE'):
        if not (lz / n).exists(): import urllib.request; urllib.request.urlretrieve(f'https://raw.githubusercontent.com/lz4/lz4/v1.10.0/lib/{n}', lz / n)
    if not (gen / 'tabla_fn.c').exists(): sys.exit('нет build/generated: сделайте скриптами автора gen_*.py, см. README')
    s = [f'.globl {n}\n.set {n}, 0x{0x14000000 + int(a, 16):08X}' for n, a in re.findall(r'(D_[0-9A-F]+)=xb_espacio\+(0x[0-9A-Fa-f]+)', (gen / 'xb_defsyms.rsp').read_text())]; a = '\n'.join(['.globl xb_espacio\n.set xb_espacio, 0x14000000', *s]) + '\n'; f = gen / 'xb_defsyms_abs.S'
    if not f.exists() or f.read_text() != a: f.write_text(a)
    shaders(); variants(); J = jobs(); [(out / g).mkdir(parents=True, exist_ok=True) for g in {j[0] for j in J}]; bad = []; n = 0
    with cf.ThreadPoolExecutor(int(os.environ.get('JOBS', 8))) as ex:
        for i, r in enumerate(ex.map(run, J)):
            if r is not None: n += 1
            if r: bad.append(r)
            if n and i % 1000 == 999: print(f'{i + 1}/{len(J)}, {time.time() - t:.0f} с', flush=True)
    print(f'собрано {n} из {len(J)}, ошибок {len(bad)}, {time.time() - t:.0f} с'); print('\n'.join(bad[:40]))
    if bad: sys.exit(1)
    rsp = out / 'link.rsp'; rsp.write_text('\n'.join('"' + (out / g / (f.stem + '.o')).as_posix() + '"' for g, f, _ in J), encoding='utf-8'); elf = out / 'burnout3.elf'
    r = subprocess.run([str(gcc), '-specs=3dsx.specs', *'-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -Wl,--gc-sections -Wl,--no-warn-rwx-segments -Wl,--no-enum-size-warning'.split(), *(['-Wl,--wrap=xb_ea_lento'] if ea else []), *([f'-Wl,--wrap={n}' for n in 'svcSendSyncRequest svcWaitSynchronization svcArbitrateAddress svcArbitrateAddressNoTimeout svcSleepThread malloc calloc realloc free memalign'.split()] if dbg else []), f'-Wl,-Map,{out / "burnout3.map"}', f'@{rsp}', '-L', str(dk / 'portlibs/3ds/lib'), '-L', str(ctru / 'lib'), '-lmbedtls', '-lmbedx509', '-lmbedcrypto', '-lcitro3d', '-lctru', '-lm', '-o', str(elf)], capture_output=True, text=True, encoding='utf-8', errors='replace')
    if r.returncode:
        u = sorted(set(re.findall(r"undefined reference to [`']([^']+)'", r.stderr))); print(f'нет {len(u)} имён:', ' '.join(u)[:3000]); print('\n'.join(l for l in r.stderr.splitlines() if 'undefined' not in l and 'in function' not in l)[-1500:]); sys.exit(1)
    print(subprocess.run([str(gcc).replace('gcc.exe', 'size.exe'), str(elf)], capture_output=True, text=True).stdout, f'{time.time() - t:.0f} с')
if __name__ == '__main__': main()
