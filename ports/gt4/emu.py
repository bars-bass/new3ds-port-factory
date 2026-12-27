"""python ports/gt4/emu.py hw|exact [СЕКУНД] – проверочный запуск замера в отдельной копии Azahar, без окна и звука.
Проверяет только запуск и совпадение чисел (hash) с ПК. Время шага в эмуляторе о скорости консоли не говорит."""
import shutil, subprocess, sys, time
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
here = Path(__file__).resolve().parent; root = here.parents[1]; sys.path.insert(0, str(root / 'tools'))
from quiet import quiet, hidden
mode = sys.argv[1]; limit = int(sys.argv[2]) if len(sys.argv) > 2 else 100
emu = root / f'build/azahar-gt4-{mode}'
if not (emu / 'azahar.exe').exists(): shutil.copytree(root.parents[1] / 'Azahar', emu, ignore=shutil.ignore_patterns('user'))
cfg = emu / 'user/config/qt-config.ini'
if not cfg.exists():
    cfg.parent.mkdir(parents=True)
    pairs = lambda d: ''.join(f'{k}\\default=false\n{k}={v}\n' for k, v in d.items())
    cfg.write_text('[System]\n' + pairs({'is_new_3ds': 'true'}) + '[Miscellaneous]\n' + pairs({'check_for_update_on_start': 'false'}) + '[UI]\n' + pairs({'confirmClose': 'false', 'firstStart': 'false', 'enable_discord_presence': 'false'}), encoding='utf-8')
quiet(cfg)
sd = emu / 'user/sdmc/3ds/gt4bench'; sd.mkdir(parents=True, exist_ok=True)
spr = here / 'build/gt4.spr'
if not (sd / 'gt4.spr').exists() or (sd / 'gt4.spr').stat().st_mtime < spr.stat().st_mtime: shutil.copy2(spr, sd / 'gt4.spr')
log = sd / f'result-{mode}.txt'; log.unlink(missing_ok=True)
p = hidden([str(emu / 'azahar.exe'), str(here / f'build/3ds-{mode}/gt4bench.3dsx')], emu); t = time.time(); ok = False
while time.time() - t < limit and p.poll() is None:
    time.sleep(.5)
    if log.exists() and 'DONE' in log.read_text(errors='replace'): ok = True; break
p.terminate()
try: p.wait(8)
except subprocess.TimeoutExpired: p.kill()
print(log.read_text(errors='replace') if log.exists() else 'журнала нет')
az = emu / 'user/log/azahar_log.txt'; un = [l for l in az.read_text(errors='replace').splitlines() if 'nmapped' in l] if az.exists() else []
print(f'{"готово" if ok else "НЕ ДОШЛО ДО КОНЦА"} за {time.time() - t:.0f} с, unmapped: {len(un)}'); print('\n'.join(un[:3])); sys.exit(not ok)
