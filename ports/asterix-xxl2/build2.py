"""python build2.py ФАЙЛ_ИГРЫ ПАПКА ЧАСТЕЙ ВХОД[,АДРЕСА] – tools/x86aot/build.py без ложных функций.
Число из данных (0x6c0000 – это 108 в формате 16.16) похоже на адрес кода, и build.py начинает там функцию посреди настоящей. Флаги процессора через такой разрез не передаются:
«Олимпийские игры» из-за этого падали на первом кадре уровня. Настоящая функция флаги на входе не читает, поэтому первый проход находит ложные, второй переводит без них."""
import sys
from pathlib import Path
X = Path(__file__).resolve().parents[2] / 'tools/x86aot'; sys.path.insert(0, str(X)); sys.stdout.reconfigure(encoding='utf-8')
import build, discover
SKIP = set(); WHY = {}
def add(s, a, why):
    if a in SKIP and why != 'call': return
    old(s, a, why); WHY.setdefault(a, why)
if __name__ == '__main__':
    old = discover.Discover.add; discover.Discover.add = add; t = (X / 'build.py').read_text(encoding='utf-8'); i = t.index("if __name__ == '__main__':"); code = compile('if True:' + t[i:].split(':', 1)[1], 'build.main', 'exec')
    for n in range(4):
        WHY.clear(); exec(code, build.__dict__); bad = {a for a, _ in build.ef if WHY.get(a) != 'call'} - SKIP
        print('ложных функций:', len(bad), [f'{a:x} {WHY.get(a)}' for a in sorted(bad)], '| остались по вызову:', [f'{a:x}' for a, _ in build.ef if WHY.get(a) == 'call'])
        if not bad: break
        SKIP |= bad
