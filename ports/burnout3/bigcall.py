"""Вызовы с десятками и тысячами аргументов подряд из стека игры (структуры по значению) -> b3_big (source/bigcall.S): то же соглашение о вызове, но без развёрнутого копирования."""
import re
ARG = re.compile(r'P_U32\(esp, (\d+)\)$')
def close(t, i): # t[i] == '(' -> место парной скобки
    n = 0
    for j in range(i, len(t)):
        n += (t[j] == '(') - (t[j] == ')')
        if not n: return j
    raise ValueError
def split(s):
    r = []; n = b = 0
    for i, c in enumerate(s):
        n += (c in '([{') - (c in ')]}')
        if c == ',' and not n: r.append(s[b:i].strip()); b = i + 1
    return r + [s[b:].strip()]
def line(l, least=16):
    i = 0; k = 0
    while (m := re.compile(r'\(\((lfs_\w+|uint(?:32|64)_t \(\*\)\((?:\w+, )*\w+\))\)\s*').search(l, i)):
        e = close(l, m.start()); fn = l[m.end():e]; i = m.end()
        if l[e + 1:e + 2] != '(': continue
        z = close(l, e + 1); a = split(l[e + 2:z]); p = next((q for q, x in enumerate(a) if x == 'P_U32(esp, 0)'), None)
        if p is None or p > 4 or len(a) - p < least: continue
        if any(not (h := ARG.match(x)) or int(h[1]) != 4 * q for q, x in enumerate(a[p:])): continue
        if any('fl' == x for x in a[:p]): continue
        ret = 'uint64_t' if '64' in m[1].split('_u')[0].split('(*)')[0] else 'uint32_t'; pre = f'(uint32_t[]){{{", ".join(a[:p])}}}' if p else '(uint32_t *)0'
        new = f'(({ret} (*)(void *, const uint32_t *, int, const void *, int))b3_big)((void *)({fn}), {pre}, {p}, (const void *)&P_U32(esp, 0), {len(a) - p})'; l = l[:m.start()] + new + l[z + 1:]; i = m.start() + len(new); k += 1
    return l, k
def text(t):
    if not any(len(l) > 300 for l in t.split('\n')): return t, 0
    n = 0; o = []
    for l in t.split('\n'):
        if len(l) > 300 and not l.startswith(('typedef', 'uint32_t fn_', 'uint64_t fn_', 'extern')): l, k = line(l); n += k
        o.append(l)
    t = '\n'.join(o)
    if n: # ненужные теперь типы с тысячами аргументов замедляют сборку
        used = set(re.findall(r'\blfs_\w+', '\n'.join(l for l in o if not l.startswith('typedef')))); t = '\n'.join(l for l in o if not (l.startswith('typedef') and (m := re.search(r'\(\*(lfs_\w+)\)', l)) and m[1] not in used)); i = t.index('#include'); t = t[:i] + 'extern unsigned b3_big();\n' + t[i:]
    return t, n
