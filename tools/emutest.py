"""Прогоняет сценарий порта в отдельной копии Azahar и забирает журнал и скриншоты.
   python tools/emutest.py platform-test [сценарий.txt] [--timeout 60]
Настройки и сохранения основного Azahar не трогает: копия эмулятора лежит в build/."""
import argparse, io, shutil, subprocess, sys, time
from pathlib import Path
from PIL import Image

sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8")   # консоль Windows не в UTF-8
ROOT = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(); ap.add_argument('port'); ap.add_argument('script', nargs='?', default='smoke.txt'); ap.add_argument('--data', help='файл или папка, которые положить на SD рядом с портом'); ap.add_argument('--timeout', type=int, default=60)
a = ap.parse_args()
port = next(p for p in (ROOT / 'ports' / a.port, ROOT / 'common' / a.port) if (p / 'tests').exists())
src, emu = ROOT.parents[1] / 'Azahar', ROOT / 'build' / 'azahar'
if not (emu / 'azahar.exe').exists(): shutil.copytree(src, emu, ignore=shutil.ignore_patterns('user'))
cfg = emu / 'user/config/qt-config.ini'
if not cfg.exists():
    cfg.parent.mkdir(parents=True)
    pairs = lambda d: ''.join(f'{k}\\default=false\n{k}={v}\n' for k, v in d.items())
    cfg.write_text('[System]\n' + pairs({'is_new_3ds': 'true'}) + '[Miscellaneous]\n' + pairs({'check_for_update_on_start': 'false'}) +
                   '[UI]\n' + pairs({'confirmClose': 'false', 'firstStart': 'false', 'enable_discord_presence': 'false'}), encoding='utf-8')
from quiet import quiet, hidden; quiet(cfg)                        # проверки идут без звука
data = emu / f'user/sdmc/3ds/{a.port}'
for old in list(data.glob('*.bmp')) + list(data.glob('autotest.log')) + list(data.glob('settings.ini')): old.unlink()
data.mkdir(parents=True, exist_ok=True)
fixture = port / 'tests/sdcard'
if fixture.exists(): shutil.copytree(fixture, data, dirs_exist_ok=True)
if a.data:
    for f in (sorted(Path(a.data).glob('*.xlv')) if Path(a.data).is_dir() else [Path(a.data)]):
        t = data / f.name
        if not t.exists() or t.stat().st_mtime < f.stat().st_mtime or t.stat().st_size != f.stat().st_size: shutil.copy2(f, t)
shutil.copy(port / 'tests' / a.script, data / 'autotest.txt')
p = hidden([str(emu / 'azahar.exe'), str(port / f'{a.port}.3dsx')], emu)
log, t0, ok = data / 'autotest.log', time.time(), False
while time.time() - t0 < a.timeout and p.poll() is None:
    time.sleep(.5)
    if log.exists() and log.read_text(errors='replace').rstrip().endswith('done'): ok = True; break
p.terminate()
try: p.wait(8)
except subprocess.TimeoutExpired: p.kill()
print(log.read_text(encoding='utf-8', errors='replace') if log.exists() else 'журнала нет: программа не дошла до автотеста')
out = ROOT / 'build' / 'shots' / a.port; shutil.rmtree(out, ignore_errors=True); out.mkdir(parents=True)
shots = sorted(data.glob('*_top.bmp'))
for top in shots:
    im = Image.new('RGB', (400, 480)); im.paste(Image.open(top), (0, 0)); im.paste(Image.open(str(top).replace('_top', '_bot')), (40, 240)); im.save(out / (top.stem[:6] + '.png'))
print(f'{"готово" if ok else "НЕ ДОШЛО ДО КОНЦА"} за {time.time() - t0:.0f} с, скриншоты: {len(shots)} в {out}')
# Строки "#! поле знак число" в сценарии проверяют последний state перед ними.
states = [dict(kv.split('=', 1) for kv in l.split()[1:]) for l in (log.read_text(encoding='utf-8', errors='replace') if log.exists() else '').splitlines() if l.startswith('state ')]
OPS, n, bad, done = {'=': lambda x, y: abs(x - y) < .06, '>': lambda x, y: x > y, '<': lambda x, y: x < y}, -1, 0, 0
for line in (port / 'tests' / a.script).read_text(encoding='utf-8').splitlines():
    if line.strip() == 'state': n += 1
    if not line.startswith('#!'): continue
    field, op, value = line[2:].split(); done += 1
    got = float(states[n][field]) if 0 <= n < len(states) else float('nan')
    if not OPS[op](got, float(value)): bad += 1; print(f'ПРОВАЛ: state {n}: {field} {op} {value}, получено {got}')
print(f'проверок {done}, провалов {bad}')
sys.exit(bool(bad) or not ok)
