"""python ports/gt4/play.py [КАДРОВ_МЕЖДУ_СНИМКАМИ СНИМКОВ ВИД СЕКУНД КРУГОВ ПОВТОРОВ] – игра в отдельной копии Azahar без окна и звука.
Машину ведёт автопилот, снимки верхнего экрана собираются в build/play.png, журнал печатается. Скорость консоли это не показывает."""
import os, re, shutil, subprocess, sys, time
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
from PIL import Image
here = Path(__file__).resolve().parent; root = here.parents[1]; sys.path.insert(0, str(root / 'tools'))
from quiet import quiet, hidden
a = list(map(int, sys.argv[1:7])); every, shots, view, limit, laps, again = a + [120, 6, 1, 90, 0, 0][len(a):]
emu = root / 'build/azahar-gt4-hw'; cfg = emu / 'user/config/qt-config.ini'
if not cfg.exists(): sys.exit('сначала python ports/gt4/emu.py hw – он готовит копию эмулятора')
quiet(cfg); c = cfg.read_text(encoding='utf-8') # ночью, с выключенным экраном, вертикальная синхронизация тормозит эмулятор в разы
for k, v in (('use_vsync', 'false'), ('frame_limit', '0')): c = re.sub(rf'^{k}\\default=.*\n{k}=.*$', lambda m: f'{k}\\default=false\n{k}={v}', c, flags=re.M)
cfg.write_text(c, encoding='utf-8', newline='\n')
sd = emu / 'user/sdmc/3ds/gt4'; sd.mkdir(parents=True, exist_ok=True)
full = here / os.environ.get('DATA', 'build/full/gt4') # всё, что сделал convert_all.py, или сжатое squeeze.py (DATA=build/small/gt4); в эмулятор – ссылками, без копий
for f in full.glob('*'):
    d = sd / f.name
    if f.is_dir():
        if d.exists() and not d.is_junction(): sys.exit(f'{d} – не ссылка, убери её сам')
        if d.is_junction() and d.resolve() != f.resolve(): os.rmdir(d) # убирается только ссылка
        if not d.exists(): subprocess.run(['cmd', '/c', 'mklink', '/J', str(d), str(f)], check=True, stdout=subprocess.DEVNULL)
    elif f.name in ('gt4.dat', 'sound.dat', 'list.txt') and (not d.exists() or d.stat().st_mtime < f.stat().st_mtime): shutil.copy2(f, d)
if os.environ.get('INSIDE'): (sd / 'list.txt').unlink(missing_ok=True) # проверка полной CIA: данные только изнутри
for f in sd.glob('shot*.bmp'): f.unlink()
dsp = sd.parent / 'dspfirm.cdc' # на консоли – прошивка звукового чипа с неё самой, эмулятору хватает пустого файла
if not dsp.exists(): dsp.write_bytes(bytes(1024))
keys = here / os.environ['KEYS'] if os.environ.get('KEYS') else None # сценарий нажатий вместо автопилота
(sd / 'keys.txt').unlink(missing_ok=True); (sd / 'sweep.txt').unlink(missing_ok=True)
if os.environ.get('SWEEP'): (sd / 'sweep.txt').write_text(os.environ['SWEEP'].replace(',', '\n') + '\n')
if keys: shutil.copy2(keys, sd / 'keys.txt')
(sd / 'autotest.txt').write_text(f'{every} {shots} {view} {laps} {again}\n'); log = sd / 'game.txt'; log.unlink(missing_ok=True)
p = hidden([str(emu / 'azahar.exe'), str(here / os.environ.get('APP', 'build/3ds-hw/gt4.3dsx'))], emu); t = time.time(); ok = False
while time.time() - t < limit and p.poll() is None:
    time.sleep(.5)
    if log.exists() and 'DONE' in log.read_text(errors='replace'): ok = True; break
p.terminate()
try: p.wait(8)
except subprocess.TimeoutExpired: p.kill()
print(log.read_text(errors='replace') if log.exists() else 'журнала нет')
az = emu / 'user/log/azahar_log.txt'; un = [l for l in az.read_text(errors='replace').splitlines() if 'nmapped' in l or 'Critical' in l] if az.exists() else []
print(f'{"готово" if ok else "НЕ ДОШЛО ДО КОНЦА"} за {time.time() - t:.0f} с, ошибок памяти: {len(un)}'); print('\n'.join(un[:3]))
im = [Image.open(f).convert('RGB') for f in sorted(sd.glob('shot*.bmp'))]
if im:
    w = min(3, len(im)); H = im[0].height; sheet = Image.new("RGB", (400 * w, H * ((len(im) + w - 1) // w)))
    for i, x in enumerate(im): sheet.paste(x, (i % w * 400, i // w * H))
    sheet.save(here / 'build/play.png'); print('build/play.png', len(im))
