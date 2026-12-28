"""Условия уровня XXL 2 целиком: дерево «и / или», в листьях «предмет :: свойство = значение», за ним – что произойдёт.
    tools/_venv/Scripts/python ports/asterix-xxl2/check/triggers.py 1 "образец"
Триггер (12,142): корень дерева и список событий. (12,139): [сосед][вид][первый потомок]; (12,140): [сосед][вид][левое][правое]; (12,141) – чем сравниваем, имя «предмет :: свойство (путь)»."""
import re, struct, sys
from scenario import names, events, nm, F, ROOT
from kal import level
def load(n):
    d = (F / f'LVL{n:03d}/LVL{n:02d}.KWN').read_bytes(); L = level(d); nk = names(d); T = []
    def ob(r): g, l = L.objs[r & 63, r >> 6 & 0x7ff]; return (g + l)[r >> 17]
    def leaf(r): return re.sub(r' \(/.*', '', nk.get(r, nm(r)))
    def tree(r):
        s, e = ob(r); c = r >> 6 & 0x7ff
        if c == 140: _, k, a, b = struct.unpack_from('<4I', d, s); return ['=', leaf(a), leaf(b), k, re.sub(r' \(.*', '', nk.get(r, '')), r]
        _, k, q = struct.unpack_from('<3I', d, s); o = []
        while q != 0xffffffff: o.append(tree(q)); q, = struct.unpack_from('<I', d, ob(q)[0])
        return [re.sub(r' \(/.*', '', nk.get(r, '')), o, k, r]
    g, l = L.objs[12, 142]
    for i, (s, e) in enumerate(g + l):
        r = 12 | 142 << 6 | i << 17; root, = struct.unpack_from('<I', d, s)
        T.append((i, nk.get(r, ''), tree(root) if root != 0xffffffff else None, events(d, s, e, nk)))
    return T, nk, L, d
def show(t, p='   '):
    if t is None: return p + '–'
    if t[0] == '=': return f'{p}{t[1]} {"=" if t[4] == "Egal" else t[4]} {t[2]}'
    return f'{p}{t[0]}\n' + '\n'.join(show(x, p + '   ') for x in t[1])
if __name__ == '__main__':
    n = int(sys.argv[1]); q = re.compile(sys.argv[2] if len(sys.argv) > 2 else '.', re.I); T, *_ = load(n)
    for i, name, t, e in T:
        s = f'#{i} {name}\n{show(t)}\n      → ' + ('; '.join(e) if e else str(e))
        if q.search(s): print(s)
