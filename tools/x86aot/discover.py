"""Поиск функций: рекурсивный обход от точки входа, вызовов, указателей в данных и констант в коде."""
import re, struct, sys, collections
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
HEX = re.compile(r'0x[0-9a-f]+')
TABLE = re.compile(r'dword ptr \[(?:e\w\w\*4 \+ )?(0x[0-9a-f]+)\]$')
PRO = re.compile(rb'\x55\x8b\xec|\x81\xec|\x83\xec|[\x51\x53\x55-\x57]\x8b|[\x53\x55-\x57]{2}|\x8b[\x44\x4c\x54\x74\x7c]\x24|\x6a\xff|\xb8.{4}\xe9|\x56\xff|\x64\xa1|\xa1.{2}[\x62-\x67]\x00|\x8b\x0d|\xd9[\x44\x41]|\x33\xc0\xc3|\xc2.\x00', re.S)
STOP = {'ret', 'retf', 'jmp', 'int3', 'hlt', 'ud2', 'iretd'}
class Discover:
    def __init__(s, img, extra=()):
        s.img, s.cs = img, Cs(CS_ARCH_X86, CS_MODE_32)
        s.ins = {}          # адрес -> (длина, мнемоника, операнды)
        s.funcs = {}        # начало -> множество адресов инструкций
        s.span = {}         # адрес jmp -> где лежит таблица
        s.tables = {}       # адрес jmp -> список целей
        s.why = {}; s.bad = set(); s.q = collections.deque()
        for a in list(extra) + list(getattr(img, 'extra_entries', ())): s.add(a, 'extra')
    def add(s, a, why):
        if a not in s.why and s.img.is_code(a): s.why[a] = why; s.q.append(a)
    def boundary(s, a):
        b = s.img.bytes(a - 16, 16)
        if a % 16 == 0 and b[-1] in (0x90, 0xCC, 0xC3): return True
        return b[-1] in (0xCC, 0xC3) or b[-3] == 0xC2 and b[-1] == 0 or b[-1] == 0x90
    def prologue(s, a):
        """похоже на начало функции: по первым байтам"""
        return PRO.match(s.img.bytes(a, 8)) is not None
    def decode(s, a):
        """прямой участок от a до конца блока"""
        out = []
        while a not in s.ins:
            got = False
            for ad, ln, mn, op in s.cs.disasm_lite(s.img.bytes(a, 400), a):
                got = True
                if ad in s.ins: return
                s.ins[ad] = (ln, mn, op); a = ad + ln
                if mn in STOP or mn[0] == 'j' or mn.startswith('loop'): return
            if not got: s.bad.add(a); return
            if not s.img.is_code(a): return
    def table(s, at, t, start):
        ok = lambda p: s.img.base <= p < s.img.base + s.img.size - 4 and s.img.is_code(v := s.img.u32(p)) and abs(v - at) <= 0x8000
        back = []
        if s.img.bytes(at - 2, 2)[0] == 0xF7 and s.img.bytes(at - 1, 1)[0] & 0xF8 == 0xD8 or not ok(t) and not ok(t + 4):       # отрицательный индекс: таблица лежит ДО базы (memcpy, memmove)
            p = t - 4
            while len(back) < 8 and ok(p): back.append(s.img.u32(p)); p -= 4
        lo = t - 4 * len(back)
        if not ok(t) and ok(t + 4): t += 4; lo = t                                                # индекс 0 не бывает: на его месте код
        out = []
        while len(out) < 1024:
            v = s.img.u32(t) if s.img.base <= t < s.img.base + s.img.size - 4 else 0
            if not s.img.is_code(v) or abs(v - at) > 0x8000 or t in s.ins or t in s.why and out: break
            out.append(v); t += 4
        s.span[at] = lo, t
        return back + out
    def walk(s, start):
        seen, todo = set(), [start]
        while todo:
            a = todo.pop()
            while a not in seen:
                if a != start and a in s.why and s.why[a] != 'gap': break      # дошли до другой функции: хвост
                if a not in s.ins: s.decode(a)
                if a not in s.ins: break
                seen.add(a); ln, mn, op = s.ins[a]; nx = a + ln
                if mn == 'call' and op.startswith('0x'): s.add(int(op, 16), 'call')
                if mn[0] == 'j' or mn.startswith('loop'):
                    if op.startswith('0x'):
                        t = int(op, 16)
                        if s.img.is_code(t): todo.append(t)
                    elif mn == 'jmp' and (m := TABLE.match(op)) and int(m[1], 16) not in s.img.imports:
                        if a not in s.tables: s.tables[a] = s.table(a, int(m[1], 16), start)
                        todo += s.tables[a]
                elif mn in ('push', 'mov') and '0x' in op:
                    v = int(HEX.findall(op)[-1], 16)
                    if s.img.is_code(v) and op.endswith(hex(v)) and (s.boundary(v) or v not in s.ins and s.prologue(v)): s.add(v, 'imm')
                if mn in STOP: break
                a = nx
        s.funcs[start] = seen
    def run(s):
        while s.q: s.walk(s.q.popleft())
    def data_pointers(s):
        ends = {a + i[0] for a, i in s.ins.items() if i[1] in ('jmp', 'ret')}      # сразу за концом предыдущей функции
        for nm in ('.rdata', '.data'):
            lo, hi = s.img.sections[nm]
            for a in range(lo & ~3, hi - 3, 4):
                v = s.img.u32(a)
                if s.img.is_code(v) and v not in s.why and (s.boundary(v) or v in ends or v % 16 == 0 and v not in s.ins): s.add(v, 'data')
    def gaps(s):
        """код, на который никто явно не ссылается: после выравнивания между функциями"""
        cov = bytearray(s.img.size)
        for a, (ln, _, _) in s.ins.items(): cov[a - s.img.base:a - s.img.base + ln] = b'\1' * ln
        for lo, hi in s.span.values(): cov[lo - s.img.base:hi - s.img.base] = b'\1' * (hi - lo)
        n = 0; left = 0
        for lo, hi in getattr(s.img, 'gap_code', s.img.code):
            a = lo
            while a < hi:
                if cov[a - s.img.base]: a += 1; continue
                b = a
                while b < hi and not cov[b - s.img.base]: b += 1
                x = a
                while x < b and s.img.mem[x - s.img.base] in (0x90, 0xCC, 0): x += 1
                if x < b and x % 16 == 0: s.add(x, 'gap'); n += 1
                elif x < b: left += b - x
                a = b
        return n, left
    def all(s):
        s.add(s.img.base + s.img.entry_rva, 'entry'); s.run(); s.data_pointers(); s.run()
        for _ in range(40):
            n, left = s.gaps()
            if not s.q: break
            s.run(); s.data_pointers(); s.run()
        # повторный обход: функции, найденные позже, режут чужие хвосты
        for f in list(s.funcs): s.walk(f)
        s.run(); s.left = left
        for f in [f for f, b in s.funcs.items() if f not in b or f not in s.ins]: del s.funcs[f]       # данные, похожие на указатель
        return s
if __name__ == '__main__':
    import time; from image import Image
    t = time.time(); img = Image(sys.argv[1]); d = Discover(img, [0x60ABCE]).all()
    print(f'{time.time()-t:.1f} c, функций {len(d.funcs)}, инструкций {len(d.ins)}, таблиц {len(d.tables)}, не распознано байт {d.left}, сбоев {len(d.bad)}')
    print(collections.Counter(d.why.values()))
    cov = sum(l for l, _, _ in d.ins.values()); print('код', cov, 'из', sum(b - a for a, b in img.code))
    c = collections.Counter(m for _, m, _ in d.ins.values()); print(len(c)); print(' '.join(f'{k}:{v}' for k, v in c.most_common()))
    print('прыжки через регистр:', collections.Counter(o for _, m, o in d.ins.values() if m == 'jmp' and not o.startswith('0x') and '*4' not in o).most_common(12))
    print('fs/gs:', sum('fs:' in o for _, _, o in d.ins.values()))
