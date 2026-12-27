#!/usr/bin/env python3
"""Asterix & Obelix XXL для New 3DS: от твоего диска до готового CIA одной командой.

    python ports/asterix-xxl/build.py ОБРАЗ.iso          образ диска, буква дисковода (D:/) или папка с файлами диска
    python ports/asterix-xxl/build.py                    повторная сборка, игра уже распакована

    --sd            маленький CIA: внутри программа, файлы игры лежат на SD (папка sd рядом с CIA)
    --voice         ещё и мод «Русские голоса» (скачает около 2 ГБ инструментов речи)
    --jobs N        сколько файлов собирать одновременно
    --check         только проверить, что всё нужное есть

Готовое лежит в build/release. Там код и файлы твоей копии игры: не выкладывай."""
import argparse, hashlib, os, shutil, subprocess, sys, time, venv
from pathlib import Path
for s in (sys.stdout, sys.stderr): s.reconfigure(encoding='utf-8', line_buffering=True)
if sys.version_info < (3, 11): sys.exit('Нужен Python 3.11 или новее')
root = Path(__file__).resolve().parents[2]; sys.path.insert(0, str(root / 'tools')); import kit, getbin
data = root / 'gamedata/asterix-xxl'; out = root / 'build/xxl'; rel = root / 'build/release'; T0 = time.time()
# Проверенные издания: SHA-256 файла GameModule.elb -> (название, откуда начинается код игры, доходит ли до меню)
ED = {
    '12bb22fd35cc6005de2c7528e746028cf0ea14b970d8dabf1a7c79ead5f31007': ('русское издание «Акеллы»', '60abce', False),
    'd0f26eb9e13835a4c5da3c57c00d78bbe8ec667c1284860c5e01d565914103d8': ('русское издание «Акеллы» (рабочий GameModule.elb)', '', True),
}
def step(n, s): print(f'\n[{n}/7] {s}  ({time.time() - T0:.0f} с)', flush=True)
def run(*a, quiet=False):
    r = subprocess.run([str(x) for x in a], cwd=root, env=dict(os.environ, PYTHONUTF8='1', PYTHONWARNINGS='ignore'), stdout=subprocess.PIPE if quiet else None, stderr=subprocess.STDOUT if quiet else None, text=True, encoding='utf-8', errors='replace')
    if r.returncode: sys.exit((r.stdout or '')[-3000:] + f'\nОстановились на: {"установка пакетов Python (pip)" if a[1] == "-m" else Path(str(a[1])).name}, код {r.returncode}. Исправь и запусти снова, готовые шаги повторятся быстро.')
    return r.stdout
def env(name, req):
    """отдельная папка с пакетами Python, систему не трогаем"""
    d = root / 'tools' / name; py = d / ('Scripts/python.exe' if sys.platform == 'win32' else 'bin/python'); mark = d / 'ready.txt'; want = hashlib.sha256(req.read_bytes()).hexdigest()
    if not py.exists():
        try: import ensurepip      # noqa: F401 – в Debian и Ubuntu это отдельный пакет
        except ImportError: sys.exit('В этом Python нет модуля venv. В Debian и Ubuntu поставь его: sudo apt install python3-venv')
        venv.create(d, with_pip=True)
    if not mark.exists() or mark.read_text() != want:
        print('ставлю пакеты Python, это несколько минут', flush=True)
        pip = [str(py), '-m', 'pip', 'install', '-q', '--disable-pip-version-check', '--timeout', '60', '--retries', '5', '-r', str(req)]
        for i in range(2):      # старый pip не повторяет загрузку, оборвавшуюся на середине; уже скачанное он помнит
            if not subprocess.run(pip, cwd=root, stdout=subprocess.PIPE, stderr=subprocess.STDOUT).returncode: break
            print(f'пакеты не скачались, пробую ещё раз ({i + 2} из 3)')
        else: run(*pip)
        mark.write_text(want)
    return py
def disc(src, py):
    """с диска нужны только установщик и папка DATA; сам установщик не запускается"""
    tmp = root / 'build/unpack'; shutil.rmtree(tmp, ignore_errors=True); d = src
    if src.is_file():
        with open(src, 'rb') as f: f.seek(16 * 2048 + 1); ok = f.read(5) == b'CD001'
        if not ok: sys.exit('Это не образ ISO. Образы BIN/CUE, MDF и NRG сначала сохрани как ISO или подключи как дисковод и укажи его букву.')
        run(py, root / 'tools/iso.py', src, tmp / 'disc', 'SETUP/', 'DATA/', quiet=True); d = tmp / 'disc'
    low = {p.relative_to(d).as_posix().lower(): p for p in d.rglob('*') if p.is_file()}; hdr, elb = (next((p for k, p in low.items() if k.endswith(n)), None) for n in ('data1.hdr', 'gamemodule.elb'))
    if elb is None: sys.exit('На диске нет GameModule.elb. Это не ПК-версия Asterix & Obelix XXL 2003 года или другое издание.')
    if hdr is None: sys.exit('На диске нет установщика data1.hdr. Такое издание скрипт пока не распаковывает.')
    log = run(py, root / 'tools/iscab.py', hdr, tmp / 'game', quiet=True); bad = [x.split('!! не сошлось', 1)[1].strip() for x in log.splitlines() if '!! не сошлось' in x]; game = [x for x in bad if x.lower().endswith(('.kwn', '.rws', '.png', '.sav'))]
    if game: sys.exit('Файлы игры повреждены, контрольная сумма не сошлась: ' + ', '.join(game[:10]) + '. Сними образ с диска заново.')
    print('файлы игры распакованы, контрольные суммы сошлись' + (f' (не сошлись {len(bad)} файла самого установщика, порту они не нужны)' if bad else ''))
    if len(list((tmp / 'game').rglob('*.[Kk][Ww][Nn]'))) < 50: sys.exit('Файлы игры распаковались не полностью: проверь, что образ снят без ошибок.')
    if data.exists(): sys.exit(f'Папка {data} уже есть, но неполная. Убери её сам и запусти снова.')
    data.mkdir(parents=True); shutil.move(tmp / 'game', data / 'game'); (data / 'disc').mkdir(); shutil.copyfile(elb, data / 'disc/GameModule.elb'); shutil.rmtree(tmp)      # copyfile: на диске файлы «только для чтения», эта пометка мешает потом убирать временные папки
def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); p.add_argument('disc', nargs='?', type=Path); p.add_argument('--sd', action='store_true'); p.add_argument('--voice', action='store_true'); p.add_argument('--check', action='store_true'); p.add_argument('--jobs', type=int, default=max(1, (os.cpu_count() or 4) // 2)); a = p.parse_args()
    elb = data / 'disc/GameModule.elb'; have = elb.exists() and (data / 'game/GAME.KWN').exists()
    step(1, 'Проверяю инструменты'); k = kit.find(); print('devkitPro:', k)
    if not (k / 'libctru/lib/libcitro3d.a').exists(): sys.exit('В devkitPro нет citro3d. Поставь набор 3ds-dev.')
    free = shutil.disk_usage(root).free >> 30
    if free < (3 if have else 6): sys.exit(f'Свободно {free} ГБ, нужно хотя бы {3 if have else 6} ГБ.')
    if not have and not a.disc and not a.check: sys.exit('Укажи свой диск с игрой: python ports/asterix-xxl/build.py ОБРАЗ.iso')
    if a.voice and sys.version_info < (3, 12): sys.exit('Для --voice нужен Python 3.12 или новее. Без этого ключа хватает 3.11.')
    if a.disc and not a.disc.exists(): sys.exit(f'Нет такого файла или папки: {a.disc}')
    py = env('_venv', root / 'tools/requirements.txt'); print('makerom, bannertool:', *(getbin.get(n).name for n in ('makerom', 'bannertool')))
    if a.check: print('\nВсё нужное есть.' + ('' if have or a.disc else ' Осталось указать свой диск с игрой.')); return
    step(2, 'Файлы игры'); print('уже распакованы' if have else 'распаковываю, это несколько минут', flush=True)
    if not have: disc(a.disc.resolve(), py)
    h = hashlib.sha256(elb.read_bytes()).hexdigest(); name, start, full = ED.get(h, (None, '', None))
    if name: print('издание:', name)
    else: print(f'ВНИМАНИЕ: это издание не проверялось (SHA-256 {h}). Собираю с обычной точки входа, результат может не запуститься.')
    step(3, 'Перевожу код игры с x86 в C'); run(py, root / 'tools/x86aot/build.py', elb, out, 64, *([start] if start else [])); run(py, root / 'common/win32/gen.py', elb, out)
    step(4, 'Собираю код игры под New 3DS, самый долгий шаг'); run(py, root / 'tools/x86aot/cc.py', out, a.jobs)
    step(5, 'Собираю остальное и связываю'); run(py, root / 'common/win32/n3ds.py', out, a.jobs)
    step(6, 'Упаковываю CIA'); cia = rel / ('xxl-sd.cia' if a.sd else 'xxl.cia'); run(py, root / 'common/win32/cia.py', out, data / 'game', elb, cia, *(['--sd'] if a.sd else [])); sd = rel / 'sd/3ds/xxl'
    if a.sd: shutil.copytree(data / 'game', sd / 'game', dirs_exist_ok=True); shutil.copyfile(elb, sd / 'GameModule.elb')
    step(7, 'Русские голоса' if a.voice else 'Русские голоса: пропущено, добавить можно ключом --voice')
    if a.voice:
        vp = env('_venv_voice', root / 'tools/requirements-voice.txt'); b = root / 'build/voice'; b.mkdir(exist_ok=True); t = root / 'tools'; getbin.model(b / 'v5_cis_base.pt')
        run(vp, t / 'speech_map.py', data / 'game', b / 'lines.json', quiet=True); run(vp, t / 'voice.py', data / 'game', b / 'lines.json', root / 'ports/asterix-xxl/voice-cast.json', b / 'ru'); run(vp, t / 'voice_mod.py', data / 'game', b / 'lines.json', b / 'ru', sd / 'mods/ru-voice')
    print(f'\nГотово за {(time.time() - T0) / 60:.1f} мин: {cia}\nУстанови его через FBI на New 3DS с Luma3DS.' + (f'\nПапку {rel / "sd"} скопируй в корень SD-карты.' if a.sd or a.voice else ''))
    if full is False: print('\nЭто издание защищено от копирования. Порт запускается и останавливается на проверке диска («Module 50279»), до меню не доходит. Защиту мы не обходим: нужно издание без неё.')
    print('Внутри код и файлы твоей копии игры. Не выкладывай CIA и папку build.')
if __name__ == '__main__': main()
