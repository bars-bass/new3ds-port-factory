"""python split_fix.py НОВЫЙ_ПЕРЕВОД ПАПКА_СБОРКИ АДРЕС… – берёт из нового перевода (ports/asterix-xxl2/build2.py) исправленные функции и кладёт в ПАПКА/fix.c, n3ds.py ставит их вместо прежних.
Нужно, когда переводчик разрезал функцию посередине и потерял флаги процессора, а переводить и проверять всю игру заново не хочется."""
import re, sys
from pathlib import Path
new, out = Path(sys.argv[1]), Path(sys.argv[2]); A = [f'f_{int(a, 16):08x}' for a in sys.argv[3:]]; got = {}; head = ''
for p in sorted(new.glob('p[0-9]*.c')):
    t = p.read_text(encoding='utf-8'); S = [m.start() for m in re.finditer(r'^void f_[0-9a-f]{8}\(Ctx\*c\)\{', t, re.M)] + [len(t)]
    for a, b in zip(S, S[1:]):
        n = t[a + 5:a + 15]
        if n in A: got[n] = t[a:b].rstrip(); head = head or t[:S[0]]
if set(A) - set(got): sys.exit(f'не найдены: {set(A) - set(got)}')
(out / 'fix.c').write_text(head + '\n'.join(got[n] for n in A) + '\n', encoding='utf-8', newline='\n'); print('исправлено функций:', len(got), [(n, got[n].count(chr(10))) for n in A])
