"""python ports/burnout3/calls.py ЖУРНАЛ… – сверка косвенных вызовов (журнал сборки IND=1) с объявлениями функций: число и вид аргументов.
Лишний или пропущенный регистр сдвигает аргументы: функция получает мусор вместо объекта и пишет в чужую память."""
import re, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; S = here / 'build/tree/src'; src = {}
for f in S.rglob('*.c'):
    if re.search(r'reempl|pendientes', str(f)): continue
    src[f] = f.read_text(encoding='utf-8', errors='replace')
D = {}; adapt = set()
for f, t in src.items():
    if f.name == 'boot_adapt_this.c': adapt = {int(x, 16) for x in re.findall(r'\{ 0x([0-9A-F]+)u, \(void \*\)ad_', t)}
    for m in re.finditer(r'^(?:static |__attribute__\S+ )*([a-z]\w*(?: \*)?)\s+(fn_[0-9A-F]{8})(_nat|_elev)?\(([^)]*)\)\s*\{', t, re.M): D.setdefault(m[2], []).append((f.parent.name, m[1], [a.split()[0] + ' ' + a.split()[-1] for a in m[4].split(',') if a.strip() not in ('', 'void')]))
low = {0x21E50, 0x21E60, 0x227D0, 0x22AE0, 0x243D0, 0x27300, 0x5AE20}; seen = set()
W = {}
for f, t in src.items():
    for x in {f.stem, *re.findall(r'^\w[\w *]*?\b(\w+)\([^;]*?\)\s*\{', t, re.M)}: W.setdefault(x, []).append(t)
def ty(who, T):
    for t in W.get(who.removesuffix('_nat').removesuffix('_elev'), []) + W.get(who, []):
        if (m := re.search(rf'typedef\s+(\w+(?: \*)?)\s*\(\*\s*{re.escape(T)}\)\(([^)]*)\)', t)): return m[1], [a.split()[0] for a in m[2].split(',') if a.strip() not in ('', 'void')]
for a in sys.argv[1:]:
    for m in re.finditer(r'ИНД (\w+) (\d) (\w+) (.+)', Path(a).read_text(encoding='utf-8', errors='replace')):
        k = (m[1], m[3], m[4].strip())
        if k in seen: continue
        seen.add(k); n = f'fn_{int(m[1], 16):08X}'; T = ty(m[3], k[2])
        if not T:
            q = re.match(r'(\w+) \(\*\)\((.*)\)$', k[2]); T = (q[1], [x.split()[0] for x in q[2].split(',') if x.strip() not in ('', 'void')]) if q else None
        for g, r, p in D.get(n, []):
            if not T: print('тип неизвестен', *k); continue
            fl = lambda x: ['f' if y.startswith('float') else 'u' for y in x]; c, d = fl(T[1]), fl(p); bad = []
            regs = [x.split()[1] for x in p]
            if int(m[1], 16) in adapt and m[2] == '1' and (int(m[1], 16) >= 0x60000 or int(m[1], 16) in low): d = ['u'] + d; regs = ['this'] + regs
            if len(c) < len(d): bad.append('мало')
            if len(c) > len(d): bad.append('много')
            if c[:len(d)] != d[:len(c)]: bad.append('вид')
            if regs and regs[0] in ('eax', 'edx', 'ebx', 'esi', 'edi', 'ebp') and len(regs) > 1: bad.append('первый ' + regs[0])
            if r == 'float' != T[0] or T[0] == 'float' != r: bad.append(f'итог {T[0]}/{r}')
            if bad: print(n, g, regs, '<-', m[3], 'V' if m[2] == '1' else '-', T, ', '.join(bad))
print('пар', len(seen))
