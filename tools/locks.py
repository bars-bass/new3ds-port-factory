"""python tools/locks.py ФАЙЛ_ИГРЫ ПАПКА_СБОРКИ – где потоки игры могут запереть друг друга: какой замок берётся, пока держат другой, и какие пары берутся в обоих порядках.
Замок – семафор, событие или мьютекс из глобальной ячейки либо критическая секция. Код читается подряд, без ветвлений, вызовы по указателю под замком печатаются отдельно: их цель смотреть руками."""
import bisect, re, struct, sys
from collections import defaultdict
from pathlib import Path
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
sys.stdout.reconfigure(encoding='utf-8'); d = Path(sys.argv[1]).read_bytes(); pe = struct.unpack_from('<I', d, 60)[0]; ns, = struct.unpack_from('<H', d, pe + 6); oh, = struct.unpack_from('<H', d, pe + 20); base, = struct.unpack_from('<I', d, pe + 52)
SEC = [struct.unpack_from('<8s4I', d, pe + 24 + oh + 40 * i) for i in range(ns)]
def off(v): 
    v -= base
    for _, vs, va, rs, ro in SEC:
        if va <= v < va + max(vs, rs): return ro + v - va if v - va < rs else None
cs = lambda o: d[o:d.index(0, o)].decode('latin1'); IAT = {}; im = off(base + struct.unpack_from('<I', d, pe + 24 + 96 + 8)[0])
while im and struct.unpack_from('<5I', d, im)[3]:
    ol, _, _, nm, ft = struct.unpack_from('<5I', d, im); im += 20; k = 0; t = off(base + (ol or ft))
    while (v := struct.unpack_from('<I', d, t + 4 * k)[0]): IAT[base + ft + 4 * k] = cs(off(base + v) + 2) if not v >> 31 else f'#{v & 65535}'; k += 1
FN = sorted({int(x, 16) for x in re.findall(r'\bf_([0-9a-f]{8})\b', (Path(sys.argv[2]) / 'funcs.h').read_text())}); FS = set(FN); mx = Cs(CS_ARCH_X86, CS_MODE_32)
def end(a): j = bisect.bisect_right(FN, a); return FN[j] if j < len(FN) else a + 0x400
def fld(s): m = re.fullmatch(r'dword ptr \[e(?!sp|bp)[a-z]{2}(?: \+ (0x[0-9a-f]+|\d+))?\]', s); return ('f', int(m[1] or '0', 0)) if m else None
num = lambda s: int(s, 16) if re.fullmatch(r'0x[0-9a-f]+', s) else None
def mem(s): m = re.fullmatch(r'dword ptr \[(0x[0-9a-f]+)\]', s); return int(m[1], 16) if m else None
TAKE = {'WaitForSingleObject', 'EnterCriticalSection'}; GIVE = {'ReleaseSemaphore', 'ReleaseMutex', 'SetEvent', 'LeaveCriticalSection'}
ops = {}; ptr = []
for f in FN:
    o = off(f); R = {}; st = []; L = []
    if o is None: continue
    for i in mx.disasm(d[o:o + end(f) - f], f):
        m, s = i.mnemonic, i.op_str
        if m == 'mov':
            a, b = s.split(', ', 1); R[a] = ('g', mem(b)) if mem(b) else ('i', num(b)) if num(b) else fld(b) or R.get(b)
        elif m == 'push': st.append(('g', mem(s)) if mem(s) else ('i', num(s)) if num(s) else fld(s) or R.get(s))
        elif m == 'call':
            t = mem(s); v = R.get(s); api = IAT.get(t) if t else IAT.get(v[1]) if v and v[0] == 'g' else None; h = st[-1] if st else None
            if api in TAKE: L.append(('+', h, i.address, api))
            elif api in GIVE: L.append(('-', h, i.address, api))
            elif num(s) in FS: L.append(('c', num(s), i.address, h))
            elif not api: L.append(('?', s, i.address, None))
            for r in ('eax', 'ecx', 'edx'): R.pop(r, None)
        elif m == 'jmp' and num(s) in FS and num(s) != f and not f < num(s) < end(f): L.append(('c', num(s), i.address, None))
        elif s: R.pop(s.split(',')[0], None)
    ops[f] = L
name = lambda h: {'g': f'[{h[1]:x}]', 'i': f'{h[1]:x}', 'f': f'поле+{h[1]:x}'}[h[0]]
own = {f: {o[1] for o in L if o[0] == '+' and o[1]} for f, L in ops.items()}; un = sum(1 for L in ops.values() for o in L if o[0] == '+' and not o[1])
acq = {f: set(s) for f, s in own.items()}; ch = True
while ch:
    ch = False
    for f, L in ops.items():
        for o in L:
            if o[0] == 'c' and o[1] in acq and not acq[o[1]] <= acq[f]: acq[f] |= acq[o[1]]; ch = True
E = defaultdict(list); ind = defaultdict(list)
for f, L in ops.items():
    held = []
    for k, x, at, _ in L:
        if k == '+' and x:
            for h in held: E[h, x].append((f, at, None))
            if any(o[0] == '-' and o[1] == x for o in L): held.append(x)      # не отпускает сам – это ожидание сигнала, а не замок
        elif k == '-' and x in held: held = [h for h in held if h != x]
        elif k == 'c':
            for h in held:
                for y in acq.get(x, ()): E[h, y].append((f, at, x))
        elif k == '?':
            for h in held: ind[h].append((f, at, x))
print(f'{sys.argv[1]}: функций {len(ops)}, замков {len(set().union(*own.values()))}, мест захвата {sum(o[0] == "+" for L in ops.values() for o in L)}, из них замок не из ячейки: {un}')
show = lambda q: ', '.join(f'{f:x}@{a:x}' + (f'→{c:x}' if isinstance(c, int) else f' {c}' if c else '') for f, a, c in q[:5]) + (f' … всего {len(q)}' if len(q) > 5 else '')
for (a, b), q in sorted(E.items(), key=str): print(('ОБА ПОРЯДКА ' if (b, a) in E and a != b else 'ПОВТОРНО ' if a == b else '') + f'{name(a)} → {name(b)}: {show(q)}')
for h, q in sorted(ind.items(), key=str): print(f'вызов по указателю под {name(h)}: {show(q)}')
