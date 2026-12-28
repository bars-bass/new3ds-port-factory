"""python ports/burnout3/probe.py [ШАГ] [ГРУППА ...] – пробная сборка порта для Vita под ARM11, без default.xbe и без компоновки.
ШАГ N берёт каждый N-й файл (1 – все). Объектные файлы остаются в build/o, повторный запуск собирает только недостающее.
Итог: build/probe.json и таблица: сколько собралось, причины ошибок, размер кода. Env JOBS, CF (замена -O2), OUT (папка)."""
import collections, concurrent.futures as cf, json, os, re, subprocess, sys, time
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; root = here.parents[1]; src = root / 'tools/_src/burnout3-vita'
bin_ = root.parents[1] / 'devkitPro/devkitARM/bin'; ctru = root.parents[1] / 'devkitPro/libctru/include'; out = here / os.environ.get('OUT', 'build/o'); V = src / 'src/platform/vita'
FL = [*os.environ.get('CF', '-O2').split(), *'-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -ffp-contract=off -fno-strict-aliasing -ffunction-sections -std=gnu11 -D__3DS__ -DXB_EN_VITA -DXB_ESTATICO -DB3_SIN_INL_DE -DB3_SIN_ANILLO -w'.split(),
      '-I', src / 'src', '-I', src / 'src/platform/xbox', '-I', here / 'shim', '-I', ctru]
def group(d, pat='*.c'): return sorted(f for f in d.glob(pat) if not re.search(r' \d+\.c$', f.name))
hot = set((src / 'docs/decomp/caliente.txt').read_text().split()) if (src / 'docs/decomp/caliente.txt').exists() else set()
G = {'boot_lift': group(V / 'boot_lift', 'fn_*.c'), 'sin_modulo': group(src / 'src/decomp/sin_modulo'), 'd3d_nat': group(src / 'src/decomp/d3d_nat'), 'caliente': group(V / 'caliente'),
     'vita': [f for f in group(V) if f.name not in ('gl_mac.c',)], 'xbox': group(src / 'src/platform/xbox'), 'engine': sorted((src / 'src/engine').rglob('*.c')) + sorted((src / 'src/game').glob('*.c'))}
rd = lambda n: set((src / 'docs/decomp' / n).read_text().split())
cold = (rd('frias_tam.txt') | rd('frias_extra.txt')) - rd('carrera_calientes.txt') # автор собирает их с -Os, как и мы
def one(a):
    g, f = a; o = out / g / (f.stem + '.o'); e = o.with_suffix('.err')
    if o.exists(): return g, f.name, 'ok', '', 0
    t = time.time(); ex = ['-DB3_NATIVA=1'] if g in ('sin_modulo', 'd3d_nat') else [] # как у автора: только переписанным вручную
    if g == 'sin_modulo' and f.stem[3:] in hot: ex.append(f'-D{f.stem}={f.stem}_nat')
    if g == 'boot_lift' and f.stem[3:] in cold: ex += ['-Os']
    if g == 'xbox' and f.name == 'xwma.c': ex += ['-fno-short-enums']
    try: r = subprocess.run([str(x) for x in (bin_ / 'arm-none-eabi-gcc.exe', *FL, *ex, '-c', f, '-o', o)], capture_output=True, text=True, errors='replace', timeout=300)
    except subprocess.TimeoutExpired: return g, f.name, 'timeout', 'дольше 300 с', 300
    if r.returncode: e.write_text(r.stderr, encoding='utf-8'); m = re.search(r'(?:fatal error|error|Error): (.*)', r.stderr); return g, f.name, 'bad', (m.group(1) if m else r.stderr[-200:]).strip()[:160], time.time() - t
    return g, f.name, 'ok', '', time.time() - t
def sizes(g):
    fs = [str(x) for x in sorted((out / g).glob('*.o'))]; tot = [0, 0, 0]
    for i in range(0, len(fs), 150):
        for l in subprocess.run([str(bin_ / 'arm-none-eabi-size.exe'), *fs[i:i + 150]], capture_output=True, text=True).stdout.splitlines()[1:]:
            for k, v in enumerate(l.split()[:3]): tot[k] += int(v)
    return tot
def main():
    step = int(sys.argv[1]) if len(sys.argv) > 1 else 1; gs = sys.argv[2:] or list(G); jobs = [(g, f) for g in gs for f in G[g][::step]]; t = time.time(); res = []
    for g in gs: (out / g).mkdir(parents=True, exist_ok=True)
    with cf.ThreadPoolExecutor(int(os.environ.get('JOBS', 8))) as ex:
        for i, r in enumerate(ex.map(one, jobs)):
            res.append(r)
            if i % 500 == 499: print(f'{i + 1}/{len(jobs)} {time.time() - t:.0f} с', flush=True)
    for g in gs:
        r = [x for x in res if x[0] == g]; s = sizes(g); ok = sum(x[2] == 'ok' for x in r); print(f'{g}: {ok}/{len(r)} (всего {len(G[g])}), код {s[0] / 2**20:.2f} МБ, данные {s[1] / 2**20:.2f}, нули {s[2] / 2**20:.2f}, процессора {sum(x[4] for x in r):.0f} с')
    c = collections.Counter((x[0], x[3]) for x in res if x[2] != 'ok')
    for (g, w), n in c.most_common(40): print(f'  {n:4} {g}: {w}')
    (here / f'build/probe-{"-".join(gs) if len(gs) < 3 else "all"}-{step}.json').write_text(json.dumps(res, ensure_ascii=False, indent=0), encoding='utf-8'); print(f'{time.time() - t:.0f} с')
if __name__ == '__main__': main()
