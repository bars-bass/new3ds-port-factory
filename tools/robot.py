"""Робот проходит всю игру без человека, без окон и без звука. Шаг описан в .claude/skills/port-3ds/robot.md.

  python tools/robot.py                      каждый уровень по 60 с, три эмулятора сразу: быстрая проверка после правки
  python tools/robot.py --full               каждый уровень до конца (предел 25 минут на уровень)
  python tools/robot.py --marathon           вся игра одним запуском на одном эмуляторе: ищет утечки, до 90 минут
  python tools/robot.py --levels 2,5         только эти уровни;  --mod ИМЯ – кампания или мод;  --no-build – не собирать
  python tools/robot.py --check ФАЙЛ...      только вердикт по готовым журналам, годится для любой игры

Итог: build/robot/report.md и код выхода 0, если нет FAIL и STALL."""
import argparse, os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from queue import Queue
sys.stdout.reconfigure(encoding='utf-8'); root = Path(__file__).resolve().parents[1]; res = root / 'build/robot'
AZ = [root / f'build/mods-in/az/{i}' for i in (1, 2, 3)]; LEVELS = range(1, 7)      # больше трёх эмуляторов ноутбук не тянет

PASS = r'УРОВЕНЬ \d+ ПРОЙДЕН|уровень \d+ засчитан'
def verdict(text, level=None):
    """DONE – игра засчитала уровень; TIME – время вышло, но робот двигался; STALL – кадры или робот встали; FAIL – сбой, остановка, пустой адрес, нет журнала."""
    L = [(float(m[1]), m[2]) for m in (re.match(r'\s*(\d+\.\d+) (.*)', l) for l in text.splitlines()) if m]; bad = [l.strip() for l in text.splitlines() if re.search('СБОЙ|СТОП|ОШИБ', l)]
    if bad: return 'FAIL', bad[0][:160]
    if len(L) < 5: return 'FAIL', 'журнал пустой: программа не запустилась'
    end = L[-1][0]; fr = [t for t, s in L if s.startswith(('кадр ', 'скорость'))]; go = [t for t, s in L if s.startswith(('проход', 'помощь')) or 'робот:' in s]
    ok = [s for _, s in L if re.search(PASS, s)]; help_ = sum(s.startswith('помощь') for _, s in L); tail = any(s == 'done' for _, s in L[-6:]) or text.rstrip().endswith('done')
    mem = [(t, int(m[1])) for t, s in L if (m := re.search(r'память игры (\d+) КБ', s))]; lin = [int(m[1]) for _, s in L if (m := re.search(r'linear свободно (\d+)', s))]
    note = f'{end:.0f} с, помощи {help_}, память игры до {max((v for _, v in mem), default=0) >> 10} МБ' + (f', linear свободно от {min(lin) >> 10} МБ' if lin else '')
    if ok and not tail: return 'DONE', ok[-1][:150] + '; ' + note      # прогон остановлен, как только игра засчитала уровень
    if not tail: return 'FAIL', 'программа не дошла до конца прогона: ' + note
    if fr and end - fr[-1] > 25: return 'STALL', f'кадров нет {end - fr[-1]:.0f} с: ' + note
    if ok: return 'DONE', ok[-1][:150] + '; ' + note
    if go and end - go[-1] > 90: return 'STALL', f'робот стоит {end - go[-1]:.0f} с: ' + note
    return 'TIME', (f'дошёл: {[s for _, s in L if s.startswith("проход")][-1][:70]}; ' if any(s.startswith('проход') for _, s in L) else 'робот ещё не начал; ') + note

def leak(text):
    """Память при каждом входе на один и тот же уровень: растёт – утечка."""
    lv, H = 0, {}
    for l in text.splitlines():
        if m := re.search(r'проход: уровень (\d+), участок 1 ', l): lv = int(m[1]); H.setdefault(lv, []).append([])
        elif lv and (m := re.search(r'память игры (\d+) КБ', l)): H[lv][-1].append(int(m[1]))
    H = {k: [x for x in v if x] for k, v in H.items()}
    return [f'уровень {k}: {min(v[0]) >> 10} -> {min(v[-1]) >> 10} МБ за {len(v)} входа' for k, v in H.items() if len(v) > 1 and min(v[-1]) > min(v[0]) + 1024]

def main():
    a = argparse.ArgumentParser(); a.add_argument('--full', action='store_true'); a.add_argument('--marathon', action='store_true'); a.add_argument('--levels'); a.add_argument('--mod', default=''); a.add_argument('--sec', type=int); a.add_argument('--no-build', action='store_true'); a.add_argument('--out', default='build/xxl-w'); a.add_argument('--check', nargs='+'); a = a.parse_args()
    if a.check:
        R = [(f, *verdict(Path(f).read_text(encoding='utf-8', errors='replace'))) for f in a.check]
        for r in R: print(f'{r[1]:5} {r[0]}: {r[2]}')
        return any(r[1] in ('FAIL', 'STALL') for r in R)
    out = root / a.out; res.mkdir(parents=True, exist_ok=True)
    if not a.no_build:
        r = subprocess.run([sys.executable, '-X', 'utf8', str(root / 'common/win32/n3ds.py'), str(out), '4'], env={**os.environ, 'CC_EXTRA': '-DWALK', 'GAME': 'xxl'}, capture_output=True, text=True, encoding='utf-8', errors='replace')
        if r.returncode: print(r.stdout[-1500:], r.stderr[-1500:]); return 1
    lv = [int(x) for x in a.levels.split(',')] if a.levels else [1] if a.marathon else list(LEVELS); sec = a.sec or (5400 if a.marathon else 1500 if a.full else 60); free = Queue(); [free.put(z) for z in AZ if (z / 'azahar.exe').exists()]
    if free.empty(): print('нет копий эмулятора в build/mods-in/az'); return 1
    def one(n):
        z = free.get(); g = z / 'user/sdmc/3ds/xxl/mods/goto.txt'; was = g.read_bytes() if g.exists() else None; d = res / f'L{n}'      # goto.txt потом вернуть как был
        try:
            g.parent.mkdir(parents=True, exist_ok=True); g.write_text(f'{n}\n'); d.mkdir(exist_ok=True); (d / 'run.txt').unlink(missing_ok=True)
            subprocess.run([sys.executable, '-X', 'utf8', str(root / 'common/win32/emu.py'), str(out), str(sec), '0', ('play ' + a.mod).strip()], env={**os.environ, 'GAME': 'xxl', 'AZAHAR': str(z), 'RES': str(d), **({} if a.marathon else {'STOP': PASS})}, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=sec + 120)
        except subprocess.TimeoutExpired: pass
        finally: g.unlink(missing_ok=True) if was is None else g.write_bytes(was); free.put(z)
        t = (d / 'run.txt').read_text(encoding='utf-8', errors='replace') if (d / 'run.txt').exists() else ''; v = (n, *verdict(t, n), leak(t)); print(f'уровень {n}: {v[1]} – {v[2]}' + ''.join('; УТЕЧКА ' + x for x in v[3]), flush=True); return v
    t0 = time.time()
    with ThreadPoolExecutor(free.qsize()) as p: R = list(p.map(one, lv))
    bad = [r for r in R if r[1] in ('FAIL', 'STALL') or r[3]]
    (res / 'report.md').write_text(f'# Робот, {time.strftime("%d.%m.%Y %H:%M")}\n\n{"Вся игра подряд" if a.marathon else "До конца" if a.full else f"По {sec} с"}{", " + a.mod if a.mod else ""}; {time.time() - t0:.0f} с. Журналы и снимки: `build/robot/L*/`.\n\n| Уровень | Итог | Подробности |\n|---|---|---|\n' + ''.join(f'| {n} | {v} | {s}{"; УТЕЧКА " + "; ".join(k) if k else ""} |\n' for n, v, s, k in R), encoding='utf-8')
    print(f'за {time.time() - t0:.0f} с: ' + ('всё чисто' if not bad else f'плохих {len(bad)}') + ', отчёт build/robot/report.md'); return bool(bad)
if __name__ == '__main__': sys.exit(main())
