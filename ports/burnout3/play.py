"""python ports/burnout3/play.py [СЕКУНД] [СБОРКА] – игра в отдельной копии Azahar без окна и звука; журнал – build/run.txt, снимки – build/play.png.
Env: FLAGS – выключатели порта через пробел (файлы *.on или имя=текст), AUTO – маршрут нажатий из routes (race), STOP – строка журнала, после которой закончить. Скорость консоли это не показывает."""
import os, re, shutil, subprocess, sys, time
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; root = here.parents[1]; sys.path.insert(0, str(root / 'tools')); from quiet import quiet, hidden
limit = int(sys.argv[1]) if len(sys.argv) > 1 else 60; b = sys.argv[2] if len(sys.argv) > 2 else '3ds'; N = os.environ.get('EMU', ''); emu = root / f'build/azahar-b3{N}' # EMU=2 – вторая копия рядом: журнал run2.txt, снимки play2.png
if not (emu / 'azahar.exe').exists(): shutil.copytree(root.parents[1] / 'Azahar', emu, ignore=shutil.ignore_patterns('user'))
cfg = emu / 'user/config/qt-config.ini'; pairs = lambda d: ''.join(f'{k}\\default=false\n{k}={v}\n' for k, v in d.items())
if not cfg.exists():
    cfg.parent.mkdir(parents=True)
    cfg.write_text('[System]\n' + pairs({'is_new_3ds': 'true'}) + '[Renderer]\n' + pairs({'use_vsync': 'false', 'frame_limit': '0'}) + '[Miscellaneous]\n' + pairs({'check_for_update_on_start': 'false', 'log_filter': '*:Error Debug.Emulated:Debug'}) + '[UI]\n' + pairs({'confirmClose': 'false', 'firstStart': 'false', 'enable_discord_presence': 'false'}), encoding='utf-8')
quiet(cfg); c = cfg.read_text(encoding='utf-8')
for k, v in (('use_vsync', 'false'), ('frame_limit', '0')): c = re.sub(rf'^{k}\\default=.*\n{k}=.*$', lambda m: f'{k}\\default=false\n{k}={v}', c, flags=re.M)
cfg.write_text(c, encoding='utf-8', newline='\n'); sd = emu / 'user/sdmc/3ds/burnout3'; sd.mkdir(parents=True, exist_ok=True); disc = here / os.environ.get('DATA', 'build/disc') # DATA=build/small – сжатые данные
for f in disc.iterdir(): # данные своего диска – ссылками, без копий
    d = sd / f.name
    if f.is_dir() and d.is_junction() and d.resolve() != f.resolve(): os.rmdir(d) # убирается только ссылка
    if f.is_dir() and not d.exists(): subprocess.run(['cmd', '/c', 'mklink', '/J', str(d), str(f)], check=True, stdout=subprocess.DEVNULL)
    elif f.name == 'default.xbe' and not d.exists(): shutil.copy2(f, d)
for f in [*sd.glob('*.on'), *sd.glob('*.txt'), *sd.glob('shot*.bmp')]: f.unlink()
for x in os.environ.get('FLAGS', '').split(): n, _, v = x.partition('='); (sd / n).write_text(v.replace('+', ' '), encoding='utf-8')
if os.environ.get('AUTO'): shutil.copy2(here / 'routes' / f"{os.environ['AUTO']}.txt", sd / 'auto.txt')
dsp = sd.parent / 'dspfirm.cdc'; dsp.exists() or dsp.write_bytes(bytes(1024)); az = emu / 'user/log/azahar_log.txt'; az.unlink(missing_ok=True); t = time.time(); stop = os.environ.get('STOP')
def log(): return az.read_text(encoding='utf-8', errors='replace') if az.exists() else ''
start = lambda: hidden([str(emu / 'azahar.exe'), str(here / 'build' / b / 'burnout3.cxi')], emu); p = start(); again = 0
while time.time() - t < limit and p.poll() is None: # после новой сборки эмулятор иногда застревает на первом же файле: тогда запуск заново
    time.sleep(1); s = log()
    if len(s) < 20000 and time.time() - t > 13 and again < 2: p.kill(); p.wait(8); again += 1; print('эмулятор застрял на старте, запускаю заново'); az.unlink(missing_ok=True); t = time.time(); p = start(); continue
    if len(s) > 60 << 20 or stop and stop in s: break
p.terminate()
try: p.wait(8)
except subprocess.TimeoutExpired: p.kill()
L = [re.sub(r'^\[\s*([\d.]+)\] ', r'\1 ', l) for l in log().splitlines()]; L = [re.sub(r'Debug\.Emulated <\w+> \S+?:[\w:~]+:\d+: ', '', l) for l in L]; (here / f'build/run{N}.txt').write_text('\n'.join(L), encoding='utf-8')
un = [l for l in L if 'nmapped' in l or '<Critical>' in l]; print(f'{time.time() - t:.0f} с, строк {len(L)}, ошибок памяти {len(un)}')
from PIL import Image
im = [Image.open(f).convert('RGB') for f in sorted(sd.glob('shot*.bmp'))]
if im:
    w = min(3, len(im)); W, H = im[0].width, im[0].height; sheet = Image.new('RGB', (W * w, H * ((len(im) + w - 1) // w))); [sheet.paste(x, (i % w * W, i // w * H)) for i, x in enumerate(im)]; sheet.save(here / f'build/play{N}.png'); print(f'build/play{N}.png', len(im), f'{W}x{H}')
