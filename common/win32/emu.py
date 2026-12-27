"""python emu.py ПАПКА [секунд] [подробность] [проверка] – запускает n3ds/xxl.3dsx в отдельной копии Azahar (её готовит tools/emutest.py) и печатает журнал.
Кампания дополнения пишется вторым словом проверки: python emu.py ПАПКА 40 0 "play caesar-bet"
AZAHAR=ПАПКА – другая копия эмулятора, чтобы две проверки шли сразу.
Файлы игры не копируются: в папку SD эмулятора ставится ссылка на gamedata."""
import os, subprocess, sys, time, shutil
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); root = Path(__file__).resolve().parents[2]; out = Path(sys.argv[1]).resolve(); sec = int(sys.argv[2]) if len(sys.argv) > 2 else 20; v = sys.argv[3] if len(sys.argv) > 3 else '0'; test = sys.argv[4] if len(sys.argv) > 4 else ''
emu = Path(os.environ.get('AZAHAR') or root / 'build/azahar').resolve(); G = os.environ.get('GAME', 'xxl'); sys.path.insert(0, str(Path(__file__).parent)); from games import UID; sd = emu / 'user/sdmc/3ds' / G; sd.mkdir(parents=True, exist_ok=True); log = sd / 'log.txt'; log.unlink(missing_ok=True)
for b in sd.glob('*.bmp'): b.unlink()
res = Path(os.environ.get('RES') or out / 'n3ds').resolve(); res.mkdir(parents=True, exist_ok=True)      # RES=ПАПКА – журнал и снимки отдельно, чтобы несколько прогонов одной сборки не затирали друг друга
own = os.environ.get('NOCOPY')      # NOCOPY=1 – файлы игры только внутри CIA, на SD их не класть
if not own and not (sd / 'game').exists(): subprocess.run(['cmd', '/c', 'mklink', '/J', str(sd / 'game'), str(root / os.environ.get('DATA', 'gamedata/asterix-xxl/game'))], check=True, stdout=subprocess.DEVNULL)
if not own and not (sd / 'GameModule.elb').exists(): shutil.copy(root / os.environ.get('MODULE', 'gamedata/asterix-xxl/disc/GameModule.elb'), sd / 'GameModule.elb')      # DATA и MODULE – другая игра
dsp = sd.parent / 'dspfirm.cdc'                           # на консоли это прошивка звукового чипа с неё самой; Azahar файл не исполняет, ему хватает пустого
if os.environ.get('NODSP'): dsp.unlink(missing_ok=True)
elif not dsp.exists(): dsp.write_bytes(bytes(1024))
(sd / 'autotest.txt').write_text(f'{sec} {v} {test}\n'); sys.path.insert(0, str(root / 'tools')); from quiet import quiet, hidden; cfg = emu / 'user/config/qt-config.ini'; quiet(cfg); d3 = os.environ.get('D3', '0')      # D3=50 – ползунок 3D на половине
import re; c = cfg.read_text(encoding='utf-8')
for k, w in (('render_3d', '1' if d3 != '0' else '0'), ('factor_3d', d3)): c = re.sub(rf'^{k}\\default=.*$', rf'{k}\\default={"true" if d3 == "0" else "false"}', c, flags=re.M); c = re.sub(rf'^{k}=.*$', f'{k}={w}', c, flags=re.M)
cfg.write_text(c, encoding='utf-8', newline='\n')      # проверки идут без звука
t = time.time(); app = next((emu / 'user/sdmc/Nintendo 3DS').rglob(f'title/00040000/{UID[G] << 8:08x}/content/*.app'), None) if os.environ.get('CIA') else out / 'n3ds/xxl.3dsx'
if not app: sys.exit('CIA не установлен: azahar.exe -i ФАЙЛ')      # CIA=1 – запускать установленный CIA вместо 3dsx
p = hidden([str(emu / 'azahar.exe'), str(app)], emu)      # окна не видно, фокус не забирает
while time.time() - t < sec + int(os.environ.get('WAIT', 25)) and p.poll() is None:
    time.sleep(.5)
    x = log.read_text(encoding='utf-8', errors='replace') if log.exists() else ''
    if re.search(r'(?m) done\s*$', x[-600:]) or os.environ.get('STOP') and re.search(os.environ['STOP'], x): break      # STOP=выражение – закончить раньше, когда такая строка появилась в журнале
p.terminate()
try: p.wait(8)
except subprocess.TimeoutExpired: p.kill()
for b in sd.glob('*.bmp'):
    from PIL import Image
    try: Image.open(b).save(res / (b.stem + '.png'))
    except OSError as e: print('снимок не читается:', b.name, b.stat().st_size, 'байт')      # пустой файл бывает, когда на диске кончилось место: журнал из-за него терять нельзя
(sd / 'autotest.txt').unlink(missing_ok=True); x = log.read_text(encoding='utf-8', errors='replace') if log.exists() else 'журнала нет\n'; 
lg = emu / 'user/log/azahar_log.txt'; bad = [l for l in lg.read_text(encoding='utf-8', errors='replace').splitlines() if 'unmapped' in l or 'broke execution' in l] if lg.exists() else []      # пустой адрес эмулятор прощает, консоль на нём падает
if bad: x = x.rstrip() + f'\nОШИБКА: обращений по пустым адресам и остановок {len(bad)}, первое: {bad[0].split(": ", 1)[-1]}\n'
(res / 'run.txt').write_text(x, encoding='utf-8'); print(x[-6000:], f'{time.time() - t:.0f} с', sep='')
