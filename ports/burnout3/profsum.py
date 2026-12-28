"""python ports/burnout3/profsum.py [ТАБЛИЦА] – таблицы замера (сборка PROF=1) с именами функций; доли в процентах времени потока. По умолчанию последняя полная таблица."""
import bisect, re, subprocess, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent
S = sorted((int(a, 16), n) for a, t, n in (l.split() for l in subprocess.run([str(here.parents[3] / 'devkitPro/devkitARM/bin/arm-none-eabi-nm.exe'), str(here / 'build/3ds-prof/burnout3.elf')], capture_output=True, text=True).stdout.splitlines() if len(l.split()) == 3) if t in 'tT'); A = [a for a, n in S]
T = [[]]
for l in (here / 'build/run.txt').read_text(encoding='utf-8', errors='replace').splitlines():
    if 'ЗАМЕР конец' in l: T.append([])
    elif m := re.search(r'ЗАМЕР (\d) (\d) (\w+) (\d+) (\d+) (\d+)', l): T[-1].append(m.groups())
n = int(sys.argv[1]) if len(sys.argv) > 1 else -2; print('таблиц', len(T) - 1)
for k, kn in (('0', 'игра'), ('1', 'видеопоток')):
    for m, mn in (('0', 'сама функция'), ('1', 'вместе с вызванными')):
        r = [(S[bisect.bisect_right(A, int(f, 16)) - 1][1], int(s), int(a), int(t)) for K, M, f, s, a, t in T[n] if (K, M) == (k, m)]
        print(f'--- {kn}, {mn}:', ', '.join(f'{f} {(a if m == "1" else s) * 100 / t:.1f}' for f, s, a, t in r))
