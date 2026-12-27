"""x86 -> C, одна функция игры = одна функция C. Флаги вычисляются только там, где их читают."""
import re
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from capstone.x86 import X86_OP_REG, X86_OP_IMM, X86_OP_MEM
R = 'eax ecx edx ebx esp ebp esi edi'.split()
SUB = {}
for i, r in enumerate(R):
    SUB[r] = (r, 4, 0); SUB[r[1:]] = (r, 2, 0)
    if i < 4: SUB[r[1] + 'l'] = (r, 1, 0); SUB[r[1] + 'h'] = (r, 1, 8)
CC = {'o': 'O', 'no': 'O', 'b': 'C', 'ae': 'C', 'e': 'Z', 'ne': 'Z', 'be': 'CZ', 'a': 'CZ', 's': 'S', 'ns': 'S', 'p': 'P', 'np': 'P', 'l': 'SO', 'ge': 'SO', 'le': 'ZSO', 'g': 'ZSO'}
NEG = {'no': 'o', 'ae': 'b', 'ne': 'e', 'a': 'be', 'ns': 's', 'np': 'p', 'ge': 'l', 'g': 'le'}
ALL = 'CZSOP'
ARITH = {'add', 'sub', 'cmp', 'neg', 'and', 'or', 'xor', 'test', 'adc', 'sbb', 'xadd', 'cmpxchg'}
SHIFT = {'shl', 'sal', 'shr', 'sar', 'shld', 'shrd'}; ROT = {'rol', 'ror', 'rcl', 'rcr'}
MASK = {1: '0xffu', 2: '0xffffu', 4: '0xffffffffu'}; S = {1: 's8', 2: 's16', 4: 's32'}; U = {1: 'u8', 2: 'u16', 4: 'u32'}
class Unsupported(Exception): pass
def h(v): return f'0x{v & 0xffffffff:x}u'
class Ins:
    __slots__ = 'a ln mn ops rep raw w r cond kind sz'.split()
def flags(i):
    """какие флаги пишет, читает; cond – пишет не всегда"""
    m, ops = i.mn, i.ops; i.cond = False; i.w = i.r = ''
    if m in ARITH: i.w = ALL; i.r = 'C' if m in ('adc', 'sbb') else ''
    elif m in ('inc', 'dec'): i.w = 'ZSOP'
    elif m in SHIFT or m in ROT:
        i.w = ALL if m in SHIFT else 'CO'; i.r = 'C' if m in ('rcl', 'rcr') else ''
        n = ops[-1]
        if n[0] != 'i' or n[1] & 31 == 0: i.cond = True; i.r = ALL
    elif m in ('mul', 'imul'): i.w = 'CO'
    elif m in ('bt', 'bts', 'btr', 'btc'): i.w = 'C'
    elif m in ('bsf', 'bsr'): i.w = 'Z'
    elif m == 'sahf': i.w = 'CZSP'
    elif m in ('popf', 'popfd'): i.w = ALL
    elif m in ('pushf', 'pushfd', 'lahf'): i.r = ALL
    elif m in ('clc', 'stc', 'cmc'): i.w = 'C'; i.r = 'C' if m == 'cmc' else ''
    elif m[:4] in ('cmps', 'scas'): i.w = ALL; i.cond = bool(i.rep); i.r = ALL if i.rep else ''
    elif m[0] == 'j' and m[1:] in CC: i.r = CC[m[1:]]
    elif m[:3] == 'set' and m[3:] in CC: i.r = CC[m[3:]]
    elif m[:4] == 'cmov' and m[4:] in CC: i.r = CC[m[4:]]
    elif m in ('loope', 'loopne'): i.r = 'Z'
    elif m in ('fcomi', 'fcomip', 'fucomi', 'fucomip', 'fcompi', 'fucompi'): i.w = ALL
REG = re.compile(r'\b(?:e?(?:ax|cx|dx|bx|sp|bp|si|di)|[abcd][lh])\b')
IMPL = {'cdq': ('eax', 'edx'), 'cwd': ('eax', 'edx'), 'cwde': ('eax', 'eax'), 'cbw': ('eax', 'eax'), 'leave': ('ebp', 'ebp'), 'fnstsw': ('', 'eax'), 'sahf': ('eax', ''), 'xlatb': ('eax ebx', 'eax'), 'cpuid': ('eax', 'eax ebx ecx edx'), 'rdtsc': ('', 'eax edx'), 'div': ('eax edx', 'eax edx'), 'idiv': ('eax edx', 'eax edx'), 'mul': ('eax', 'eax edx'), 'cmpxchg': ('eax', 'eax'), 'loop': ('ecx', 'ecx'), 'jecxz': ('ecx', '')}
def summary(funcs, ins, tables, imports):
    """для каждой функции: какие регистры читает (вместе с вызываемыми) и какие может изменить к возврату"""
    rd, md, callees, known = {}, {}, {}, {}
    for f, body in funcs.items():
        r, w, cs, push, pop = set(), set(), set(), set(), set(); ind = False
        for a in body:
            ln, mn, op = ins[a]; g = {SUB[x][0] for x in REG.findall(op)}
            r |= g
            if mn in ('pushal', 'pushad'): r |= set(R); push |= set(R)
            elif mn in ('popal', 'popad'): pop |= set(R); w |= set(R) - {'esp'}
            elif mn == 'push': push |= g
            elif mn == 'pop': pop |= g; w |= g
            elif mn not in ('cmp', 'test', 'call', 'jmp') and mn[0] not in 'jf' and g: 
                d = op.split(',')[0]
                if '[' not in d: w |= {SUB[x][0] for x in REG.findall(d)}
                if mn in ('xchg', 'xadd'): w |= g
            i = IMPL.get(mn)
            if mn == 'imul' and ',' not in op: i = ('eax', 'eax edx')
            if i: r |= set(i[0].split()); w |= set(i[1].split())
            if 'leave' == mn: pop.add('ebp')
            q = mn.split()[-1][:4]
            if q in ('movs', 'stos', 'lods', 'cmps', 'scas') and '[' in op: r |= {'esi', 'edi', 'ecx', 'eax'}; w |= {'esi', 'edi', 'ecx'} | ({'eax'} if q == 'lods' else set())
            t = int(op, 16) if op.startswith('0x') and mn in ('call', 'jmp') else None
            if mn == 'call' and t is None or mn == 'jmp' and t is None and a not in tables: ind = True
            if t is not None and t not in body: cs.add(t)
            if mn[0] == 'j' and op.startswith('0x') and int(op, 16) not in body: cs.add(int(op, 16))
            if mn not in ('jmp', 'ret', 'int3') and a + ln not in body: cs.add(a + ln)
        w = {x for x in w if x in ('eax', 'ecx', 'edx', 'esp') or not (x in push and x in pop)}
        if ind or any(c not in funcs for c in cs): r |= set(R); w |= {'eax', 'ecx', 'edx'}
        rd[f], md[f], callees[f] = r | w | {'esp'}, w | {'esp'}, [c for c in cs if c in funcs]
        known[f] = push & pop
    ch = True
    while ch:
        ch = False
        for f, cs in callees.items():
            r, w = set(rd[f]), set(md[f])
            for c in cs: r |= rd[c]; w |= {x for x in md[c] if x in ('eax', 'ecx', 'edx', 'esp') or x not in known[f]}
            if len(r) != len(rd[f]) or len(w) != len(md[f]): rd[f], md[f] = r, w; ch = True
    return rd, md
class Emitter:
    def __init__(s, img, funcs, tables, summ=None):
        s.img, s.funcs, s.tables, s.summ = img, funcs, tables, summ or ({f: set(R) for f in funcs}, {f: set(R) for f in funcs})
        s.cs = Cs(CS_ARCH_X86, CS_MODE_32); s.cs.detail = True; s.miss = {}
    def decode(s, a):
        c = next(s.cs.disasm(s.img.bytes(a, 16), a, 1), None); i = Ins(); i.a = a; i.kind = None
        if c is None: i.ln, i.mn, i.ops, i.rep, i.raw = 1, '(bad)', [], '', b''; flags(i); return i
        i.ln = c.size; i.raw = bytes(c.bytes); p = c.mnemonic.split(); i.rep = ''
        if p[0] in ('rep', 'repe', 'repne', 'lock'): i.rep = p[0] if p[0] != 'lock' else ''; p = p[1:]
        i.mn = p[0]; i.ops = []; i.sz = 4
        for o in c.operands:
            if o.type == X86_OP_REG:
                n = c.reg_name(o.reg); i.ops.append(('r', n, o.size))
            elif o.type == X86_OP_IMM: i.ops.append(('i', o.imm & 0xffffffff, o.size))
            else:
                m = o.mem; t = []
                if m.segment and c.reg_name(m.segment) in ('fs', 'gs'): t.append('c->fs')
                if m.base: t.append(c.reg_name(m.base))
                if m.index: t.append(c.reg_name(m.index) + (f'*{m.scale}u' if m.scale > 1 else ''))
                if m.disp or not t: t.append(h(m.disp))
                i.ops.append(('m', '+'.join(t), o.size, m.disp & 0xffffffff if not m.base and not m.index else None))
        flags(i); return i
    # --- операнды
    def rd(s, o):
        if o[0] == 'i': return f'({h(o[1])}&{MASK[o[2]]})' if o[2] < 4 else h(o[1])
        if o[0] == 'm': return f'(u32)R{8 * o[2]}({o[1]})'
        if o[1] not in SUB: raise Unsupported('reg ' + o[1])
        r, z, sh = SUB[o[1]]; s.used.add(r)
        return r if z == 4 else f'({r}>>8&0xffu)' if sh else f'({r}&{MASK[z]})'
    def wr(s, o, e):
        if o[0] == 'm': return f'R{8 * o[2]}({o[1]})={e};'
        if o[1] not in SUB: raise Unsupported('reg ' + o[1])
        r, z, sh = SUB[o[1]]; s.used.add(r)
        if z == 4: return f'{r}={e};'
        if sh: return f'{r}=({r}&0xffff00ffu)|((u32)({e})&0xffu)<<8;'
        return f'{r}=({r}&{"0xffffff00u" if z == 1 else "0xffff0000u"})|((u32)({e})&{MASK[z]});'
    # --- флаги
    def flag(s, k, f):
        """выражение флага f от инструкции-источника k"""
        i = s.L[k]; z = i.sz; K = i.kind
        if K is None: s.miss['флаги:' + i.mn] = s.miss.get('флаги:' + i.mn, 0) + 1; return '0u'
        a, b, r = f'a{k}', f'b{k}', f'r{k}'; top = 8 * z - 1
        if f == 'Z': return f'({r}==0)'
        if f == 'S': return f'({r}>>{top}&1)'
        if f == 'P': return f'PAR({r}&0xffu)'
        if K == 'logic': return '0u'
        if f == 'C': return {'sub': f'({a}<{b})', 'add': f'({r}<{a})', 'c': f'c{k}'}[K]
        return {'sub': f'((({a}^{b})&({a}^{r}))>>{top}&1)', 'add': f'(((~({a}^{b}))&({a}^{r}))>>{top}&1)', 'c': f'o{k}', 'inc': f'({r}=={h(1 << top)})', 'dec': f'({r}=={h((1 << top) - 1)})'}[K]
    def cond(s, cc, src):
        """условие cc; src: флаг -> источник (None – переменные)"""
        if cc in NEG: return '!' + s.cond(NEG[cc], src)
        ks = {src.get(f) for f in CC[cc]}
        if len(ks) == 1 and None not in ks:
            k = ks.pop(); i = s.L[k]; a, b, r = f'a{k}', f'b{k}', f'r{k}'; T = S[i.sz]
            if i.kind == 'sub':
                if cc == 'e': return f'({a}=={b})'
                if cc == 'be': return f'({a}<={b})'
                if cc == 'l': return f'(({T}){a}<({T}){b})'
                if cc == 'le': return f'(({T}){a}<=({T}){b})'
            if i.kind == 'logic':
                if cc == 'be': return f'({r}==0)'
                if cc == 'l': return f'(({T}){r}<0)'
                if cc == 'le': return f'(({T}){r}<=0)'
        g = lambda f: s.flag(src[f], f) if src.get(f) is not None else 'f' + f
        return {'o': lambda: g('O'), 'b': lambda: g('C'), 'e': lambda: g('Z'), 'be': lambda: f'({g("C")}|{g("Z")})', 's': lambda: g('S'), 'p': lambda: g('P'),
                'l': lambda: f'({g("S")}!={g("O")})', 'le': lambda: f'({g("Z")}|({g("S")}!={g("O")}))'}[cc]()
    # --- тело
    def out(s): return 'SAVE;'
    def goto(s, t):
        if t in s.body: s.lab.add(t); return f'goto L_{t:x};'
        if t in s.funcs: return f'{{SAVE;f_{t:08x}(c);return;}}'      # хвост: вернёмся сразу к своему вызывающему, поэтому пишем всё изменённое
        return f'{{SAVE;c->eip={h(t)};aot_call(c,{h(t)});return;}}'
    def function(s, start):
        body = s.body = s.funcs[start]; order = sorted(body); s.L = L = [s.decode(a) for a in order]; idx = {a: k for k, a in enumerate(order)}
        s.used = {'esp'}; s.fpu = False; s.lab = set(); succ = []; lead = {start}
        for k, i in enumerate(L):
            n = i.a + i.ln; t = []
            if i.mn[0] == 'j' or i.mn[:4] == 'loop':
                if i.ops and i.ops[0][0] == 'i': t.append(i.ops[0][1])
                elif i.a in s.tables: t += s.tables[i.a]
                if i.mn != 'jmp': t.append(n)
                lead.update(t); lead.add(n)
            elif i.mn not in ('ret', 'retf', 'int3', 'hlt', 'ud2', '(bad)', 'iretd'): t.append(n)
            if i.a == 0x40c1eb and 0x40ced2 in idx and s.img.bytes(0x40c1eb, 6) == b'\x8b\x55\x00\x8d\x43\x0c': t.append(0x40ced2); lead.add(0x40ced2)
            elif i.a == 0x5018c9 and 0x5018e8 in idx and s.img.bytes(0x5018c9, 6) == b'\x8b\x0d\x74\x2b\x66\x00': t.append(0x5018e8); lead.add(0x5018e8)
            elif i.a == 0x470780 and 0x4707e3 in idx and s.img.bytes(0x470780, 8) == b'\x8b\x45\x00\xc6\x44\x24\x18\x00': t = [0x4707e3]; lead.add(0x4707e3)
            elif i.a == 0x470835 and 0x47087e in idx and s.img.bytes(0x470835, 7) == b'\x8b\x46\x10\x32\xd2\x3b\xc3': t = [0x47087e]; lead.add(0x47087e)
            succ.append([idx[x] for x in t if x in idx])
        # живость флагов назад по инструкциям
        live = [set() for _ in L]; ch = True
        while ch:
            ch = False
            for k in range(len(L) - 1, -1, -1):
                i = L[k]; o = set()
                if i.mn != 'call':
                    for q in succ[k]: o |= live[q]
                n = (o if i.cond else o - set(i.w)) | (set(i.r) if not i.cond or (o & set(i.w)) else set())
                if n != live[k]: live[k] = n; ch = True
        s.entry_flags = ''.join(sorted(live[idx[start]]))
        # источники флагов внутри блока
        src = []; last = {}; need = [set() for _ in L]
        for k, i in enumerate(L):
            if i.a in lead or k and order[k - 1] + L[k - 1].ln != i.a: last = {}
            src.append(dict(last))
            direct = i.mn[0] == 'j' and i.mn[1:] in CC or i.mn[:3] == 'set' or i.mn[:4] == 'cmov' or i.mn in ('adc', 'sbb')
            if not direct:
                for f in i.r:
                    if last.get(f) is not None: need[last[f]].add(f)
            if i.mn == 'call': last = {}
            else:
                for f in i.w: last[f] = None if i.cond or i.mn in ('sahf', 'popf', 'popfd', 'cmc', 'clc', 'stc') or i.mn[0] == 'f' else k
            endb = k + 1 == len(L) or order[k + 1] in lead or order[k + 1] != i.a + i.ln
            if endb:
                o = set()
                for q in succ[k]: o |= live[q]
                for f in o:
                    if last.get(f) is not None: need[last[f]].add(f)
        s.src, s.need, s.liveout = src, need, None
        txt = []
        for k, i in enumerate(L):
            s.k = k; lv = set()
            for q in succ[k]: lv |= live[q]
            s.lv = lv
            try: e = s.ins(i, k)
            except Unsupported as x:
                s.miss[i.mn] = s.miss.get(i.mn, 0) + 1; e = f'SAVE;aot_trap(c,{h(i.a)},"{i.mn}");return;'
            if i.a == 0x40c1eb and 0x40ced2 in idx and s.img.bytes(0x40c1eb, 6) == b'\x8b\x55\x00\x8d\x43\x0c':
                s.lab.add(0x40ced2); s.used |= {'ebp', 'ebx', 'esp'}; e = '{SAVE;int _mp=aot_mp_try(c,ebp,ebx,esp);LOAD<abi>;if(_mp)goto L_40ced2;}' + e
            elif i.a == 0x5018c9 and 0x5018e8 in idx and s.img.bytes(0x5018c9, 6) == b'\x8b\x0d\x74\x2b\x66\x00':
                s.lab.add(0x5018e8); e = 'if(aot_mp_lvl)goto L_5018e8;' + e
            elif i.a in (0x40def0, 0x40df50, 0x40dfb0, 0x40e010) and s.img.bytes(i.a, 5) == b'\xa1\x0c\x5a\x64\x00':
                e = 'if(aot_mp_lvl)R32(0x645a0c)=0;' + e
            elif i.a == 0x4010c0 and s.img.bytes(0x4010c0, 7) == b'\x53\x56\x57\x8b\x7c\x24\x10':
                s.used |= {'ecx', 'esp'}; e = '{R8(ecx+0x1c)=1;R32(ecx+0xc)=R32(esp+4);R32(ecx+0x10)=0;R32(ecx+0x14)=0;esp+=8;SAVE;return;}'
            elif i.a == 0x401090 and s.img.bytes(0x401090, 7) == b'\x56\x8b\xf1\x80\x7e\x1c\x01':
                s.used |= {'ecx', 'esp'}; e = '{R8(ecx+0x1c)=0;esp+=4;SAVE;return;}'
            elif i.a == 0x401130 and s.img.bytes(0x401130, 7) == b'\x51\x53\x55\x8b\x6c\x24\x10':
                s.used |= {'eax', 'esp'}; e = '{eax=aot_ck_alloc(R32(esp+4));esp+=8;SAVE;return;}'
            elif i.a == 0x4011d0 and s.img.bytes(0x4011d0, 7) == b'\x51\x55\x8b\x6c\x24\x0c':
                s.used |= {'eax', 'esp'}; e = '{eax=aot_ck_realloc(R32(esp+4),R32(esp+8));esp+=12;SAVE;return;}'
            elif i.a == 0x401250 and s.img.bytes(0x401250, 7) == b'\x8b\x44\x24\x04\x56\x8d\x70':
                s.used |= {'eax', 'esp'}; e = '{aot_ck_free(R32(esp+4));eax=1;esp+=8;SAVE;return;}'
            elif i.a == 0x470780 and 0x4707e3 in idx and s.img.bytes(0x470780, 8) == b'\x8b\x45\x00\xc6\x44\x24\x18\x00':
                s.lab.add(0x4707e3); s.used |= {'ebp', 'esi', 'ebx'}; e = '{u32 _n=R32(ebp);for(u32 _i=0;_i<_n;_i++){u32 _p=R32(esi+0x28)+_i*20;R32(_p+16)=ebx;R32(_p+8)=ebx;R32(_p+12)=ebx;R32(_p+4)=R32(esi+0x24)+_i*80;R32(_p)=R32(esi+0x2c);R32(esi+0x2c)=_p;}goto L_4707e3;}'
            elif i.a == 0x470835 and 0x47087e in idx and s.img.bytes(0x470835, 7) == b'\x8b\x46\x10\x32\xd2\x3b\xc3':
                s.lab.add(0x47087e); s.used |= {'ebp', 'esi', 'ebx'}; e = '{R32(esi+0x38)=ebp;u32 _n=R32(esi+0x10);for(u32 _i=0;_i<_n;_i++){u32 _p=R32(esi+0x38)+_i*16;R32(_p+8)=ebx;R32(_p+4)=ebx;R32(_p+12)=ebx;R32(_p)=R32(esi+0x3c);R32(esi+0x3c)=_p;}goto L_47087e;}'
            elif i.a == 0x5a2670 and s.img.bytes(0x5a2670, 11) == b'\x83\xec\x70\x8b\x44\x24\x78\x8b\x4c\x24\x74':
                s.used |= {'eax', 'esp'}; e = '{eax=aot_rw_resample(R32(esp+4),R32(esp+8));esp+=4;SAVE;return;}'
            m = ''.join(f'f{f}={s.flag(k, f)};' for f in ALL if f in need[k])
            txt.append((i.a, e + m))
            n = i.a + i.ln
            if i.mn not in ('jmp', 'ret', 'retf', 'int3', 'hlt', 'ud2', '(bad)', 'iretd') and (k + 1 == len(L) or order[k + 1] != n): txt.append((None, s.goto(n)))
        used = [r for r in R if r in s.used]
        out = [f'void f_{start:08x}(Ctx*c){{u8*const M=c->mem;u32 ' + ','.join(f'{r}=c->r[{R.index(r)}]' for r in used) + ';']
        fl = sorted({f for n in need for f in n} | {f for l in live for f in l})
        if fl: out.append('u32 ' + ','.join(f'f{f}=0' for f in fl) + ';')
        sv = ''.join(f'c->r[{R.index(r)}]={r};' for r in used); ld = ''.join(f'{r}=c->r[{R.index(r)}];' for r in used)
        if s.fpu: out.append('real*const X=c->x;s32 t=c->t;u32 sw=c->sw;'); sv += 'c->t=t;c->sw=sw;'; ld += 't=c->t;sw=c->sw;'
        if order[0] != start: s.lab.add(start); out.append(f'goto L_{start:x};')
        out.append('\x01'); s.ix = idx
        return s.place('\n'.join(out), used, order, succ, txt, sv, ld) + '\n}\n'
    WR = re.compile(r'(?<![\w>.])(e(?:ax|cx|dx|bx|sp|bp|si|di))(?:=(?!=)|[-+]=)|&(e(?:ax|cx|dx|bx|si|di))\b(?! *[0-9(])|--(ecx)|(ecx)--')
    def place(s, text, used, order, succ, txt, sv, ld):
        """SAVE/LOAD: пишем в Ctx только изменённые регистры, нужные адресату; читаем только те, что он мог изменить"""
        rd, md = s.summ; tok = re.compile(r'(SAVE|LOAD)(?:<(\w+)>)?;|' + s.WR.pattern); used = set(used)
        ev = []                                             # по строкам: список событий
        lines = [t for _, t in txt]; adr = [a for a, _ in txt]
        for t in lines:
            e = []
            for m in tok.finditer(t):
                if m[1]: e.append((m[1], m[2], m.start(), m.end()))
                else: e.append(('W', next(g for g in m.groups()[2:] if g), 0, 0))
            ev.append(e)
        pos = {a: k for k, a in enumerate(adr) if a is not None}; n = len(lines); inn = [set() for _ in range(n)]
        nxt = []
        for k, a in enumerate(adr):
            if a is None: nxt.append([pos[int(x, 16)] for x in re.findall(r'goto L_(\w+)', lines[k])]); continue
            q = [pos[order[j]] for j in succ[s.ix[a]]]
            if k + 1 < n and adr[k + 1] is None: q.append(k + 1)
            nxt.append(q)
        def run(k, d, emit=False):
            d = set(d); o = []; mid = set(); br = 'goto ' in lines[k] or 'return;' in lines[k]
            for kind, x, _, _ in ev[k]:
                mid |= d
                if kind == 'W': d.add(x)
                elif kind == 'SAVE':
                    want = rd[int(x, 16)] if x else set(R)
                    o.append(''.join(f'c->r[{R.index(r)}]={r};' for r in R if r in d and r in want)); d -= want
                else:
                    ch = {'eax', 'ecx', 'edx', 'esp'} if x in ('abi', None) else md[int(x, 16)]
                    o.append(''.join(f'{r}=c->r[{R.index(r)}];' for r in R if r in ch and r in used)); d -= ch
            return (d | mid if br else d, o)            # из строки с ветвлением можно выйти и до SAVE
        todo = list(range(n))[::-1]; seen = set()
        while todo:
            k = todo.pop(); d, _ = run(k, inn[k]); 
            for q in nxt[k]:
                if q not in seen or not d <= inn[q]: seen.add(q); inn[q] |= d; todo.append(q)
        fs, fl = ('c->t=t;c->sw=sw;', 't=c->t;sw=c->sw;') if s.fpu else ('', '')
        res = []
        for k, t in enumerate(lines):
            _, o = run(k, inn[k]); o = iter(o); res.append(re.sub(r'(SAVE|LOAD)(?:<\w+>)?;', lambda m: next(o) + (fs if m[1] == 'SAVE' else fl), t))
        head = text[:text.index('\x01')]
        return head + '\n'.join((f'L_{a:x}:;' if a in s.lab else '') + e for a, e in zip(adr, res))
    def ins(s, i, k):
        m, o = i.mn, i.ops; rd, wr = s.rd, s.wr
        if i.raw and (0xD8 <= i.raw[0] <= 0xDF or m == 'wait'): return s.x87(i)
        if m[0] == 'f': raise Unsupported(m)
        for x in o:
            if x[0] == 'm':
                for r in R:
                    if r in x[1]: s.used.add(r)
                    elif re.search(rf'\b{r[1:]}\b', x[1]): raise Unsupported('addr16')
            elif x[0] == 'r' and x[1] not in SUB: raise Unsupported(x[1])
        if o: i.sz = o[0][2]
        z = i.sz
        if m == 'mov': return wr(o[0], rd(o[1]))
        if m == 'lea':
            return wr(o[0], o[1][1])
        if m == 'push': return f'{{u32 v={rd(o[0]) if o[0][0] != "i" else h(o[0][1])};esp-=4;R32(esp)=v;}}' if o[0][2] == 4 or o[0][0] == 'i' else s.no(m)
        if m == 'pop':
            if o[0][2] != 4: s.no(m)
            return f'{{u32 v=R32(esp);esp+=4;{wr(o[0], "v")}}}'
        if m == 'movzx': return wr(o[0], rd(o[1]))
        if m == 'movsx': return wr(o[0], f'(u32)(s32)({S[o[1][2]]}){rd(o[1])}')
        if m == 'nop' or m in ('cld', 'std'):
            return '' if m == 'nop' else f'c->df={int(m == "std")};'
        if m == 'xchg': return f'{{u32 v={rd(o[0])},w={rd(o[1])};{wr(o[0], "w")}{wr(o[1], "v")}}}'
        A = f'u32 a{k}={rd(o[0])}' if o else ''
        if m in ('add', 'sub', 'cmp', 'and', 'or', 'xor', 'test'):
            i.kind = {'add': 'add', 'sub': 'sub', 'cmp': 'sub'}.get(m, 'logic'); op = {'add': '+', 'sub': '-', 'cmp': '-', 'and': '&', 'test': '&', 'or': '|', 'xor': '^'}[m]
            if m in ('xor', 'sub') and o[0] == o[1] and o[0][0] == 'r': return f'u32 a{k}=0,b{k}=0,r{k}=0;' + wr(o[0], '0u')
            e = f'a{k}{op}b{k}'; e = f'({e})&{MASK[z]}' if z < 4 and m in ('add', 'sub', 'cmp') else e
            return f'{A},b{k}={rd(o[1])},r{k}={e};' + ('' if m in ('cmp', 'test') else wr(o[0], f'r{k}'))
        if m in ('inc', 'dec'):
            i.kind = m; e = f'a{k}{"+" if m == "inc" else "-"}1u'
            return f'{A},r{k}={"(" + e + ")&" + MASK[z] if z < 4 else e};' + wr(o[0], f'r{k}')
        if m == 'neg':
            i.kind = 'sub'; return f'u32 a{k}=0,b{k}={rd(o[0])},r{k}=(0u-b{k})&{MASK[z]};' + wr(o[0], f'r{k}')
        if m == 'not': return wr(o[0], f'~{rd(o[0])}')
        if m in ('adc', 'sbb'):
            i.kind = 'c'; cf = s.cond('b', s.src[k]); t = 8 * z
            if m == 'sbb' and o[0] == o[1]: return f'u32 r{k}=(0u-(u32){cf})&{MASK[z]},c{k}=r{k}&1,o{k}=0;' + wr(o[0], f'r{k}')
            if m == 'adc': return f'{A},b{k}={rd(o[1])};u64 w{k}=(u64)a{k}+b{k}+(u32){cf};u32 r{k}=(u32)w{k}&{MASK[z]},c{k}=(u32)(w{k}>>{t})&1,o{k}=((~(a{k}^b{k}))&(a{k}^r{k}))>>{t - 1}&1;' + wr(o[0], f'r{k}')
            return f'{A},b{k}={rd(o[1])};u64 w{k}=(u64)a{k}-b{k}-(u32){cf};u32 r{k}=(u32)w{k}&{MASK[z]},c{k}=(u32)(w{k}>>{t})&1,o{k}=((a{k}^b{k})&(a{k}^r{k}))>>{t - 1}&1;' + wr(o[0], f'r{k}')
        if m in ('shl', 'sal', 'shr', 'sar', 'shld', 'shrd'):
            i.kind = 'c'; t = 8 * z; n = o[-1]
            if n[0] == 'i': n1 = n[1] & 31
            if m in ('shld', 'shrd'):
                if z != 4: s.no(m)
                body = (f'r=n?a<<n|b>>(32-n):a,cf=n?a>>(32-n)&1:0' if m == 'shld' else 'r=n?a>>n|b<<(32-n):a,cf=n?a>>(n-1)&1:0') + ',of=(a^r)>>31;'
                pre = f'u32 a={rd(o[0])},b={rd(o[1])},n={rd(n)}&31,'
            else:
                v = {'shl': f'(a<<n)&{MASK[z]}', 'sal': f'(a<<n)&{MASK[z]}', 'shr': 'a>>n', 'sar': f'(u32)((s32)({S[z]})a>>n)&{MASK[z]}'}[m]
                cf = {'shr': 'n?a>>(n-1)&1:0', 'sar': f'n?(u32)((s32)({S[z]})a>>(n-1))&1:0'}.get(m, f'n&&n<={t}?a>>({t}-n)&1:0')
                of = {'shr': f'a>>{t - 1}&1', 'sar': '0'}.get(m, f'(r>>{t - 1}^cf)&1')
                pre = f'u32 a={rd(o[0])},n={rd(n)}&31,'; body = f'r={v},cf={cf},of={of};'
            if n[0] == 'i' and n1:
                pre = pre.replace(f'n={rd(n)}&31', f'n={n1}')
                return f'u32 r{k},c{k},o{k};{{{pre}{body}(void)cf;(void)of;r{k}=r;c{k}=cf;o{k}=of;}}' + wr(o[0], f'r{k}')
            up = ''.join(f'f{f}={e};' for f, e in (('C', 'cf'), ('Z', 'r==0'), ('S', f'r>>{t - 1}&1'), ('O', 'of'), ('P', 'PAR(r&0xffu)')) if f in s.lv)
            return f'{{{pre}{body}(void)cf;(void)of;{wr(o[0], "r")}' + (f'if(n){{{up}}}' if up else '') + '}'
        if m in ROT:
            t = 8 * z; n = o[-1]; cf = 'fC'
            if m in ('rcl', 'rcr'):
                s.need_c = True; cin = s.cond('b', s.src[k]) if not i.cond else 'fC'
                if n[0] != 'i' or n[1] & 31 != 1: s.no(m)
                i.kind = 'c'
                e = f'(a>>1|(u32){cin}<<{t - 1}),c{k}_=a&1' if m == 'rcr' else f'((a<<1|(u32){cin})&{MASK[z]}),c{k}_=a>>{t - 1}&1'
                return f'u32 r{k},c{k},o{k}=0;{{u32 a={rd(o[0])},r={e};r{k}=r;c{k}=c{k}_;}}' + wr(o[0], f'r{k}')
            e = f'n?((a<<n|a>>({t}-n))&{MASK[z]}):a' if m == 'rol' else f'n?((a>>n|a<<({t}-n))&{MASK[z]}):a'; c_ = 'r&1' if m == 'rol' else f'r>>{t - 1}&1'
            if i.cond: return f'{{u32 a={rd(o[0])},n={rd(n)}&{t - 1},r={e};{wr(o[0], "r")}' + (f'if(n)fC={c_};' if 'C' in s.lv else '') + '}'
            i.kind = 'c'; return f'u32 r{k},c{k},o{k}=0;{{u32 a={rd(o[0])},n={rd(n)}&{t - 1},r={e};r{k}=r;c{k}={c_};}}' + wr(o[0], f'r{k}')
        if m in ('mul', 'imul') and len(o) == 1:
            s.used |= {'eax', 'edx'}; i.kind = 'c'; T = ('u64', '') if m == 'mul' else ('s64', '(s32)')
            if z == 4: return f'u32 r{k}=0,c{k},o{k};{{{T[0]} p=({T[0]}){T[1]}eax*({T[0]}){T[1]}{rd(o[0])};eax=(u32)p;edx=(u32)((u64)p>>32);c{k}=o{k}=' + ('edx!=0' if m == 'mul' else '(s64)(s32)eax!=p') + ';}'
            if z == 1: q = 'u8' if m == 'mul' else 's8'; return f'u32 r{k}=0,c{k}=0,o{k}=0;{{u32 p=(u32)((s32)({q})eax*(s32)({q}){rd(o[0])});eax=(eax&0xffff0000u)|(p&0xffffu);}}'
            s.no(m)
        if m == 'imul':
            i.kind = 'c'; x, y = (o[0], o[1]) if len(o) == 2 else (o[1], o[2]); y = f'(s32)({S[z]}){rd(y)}'
            if z == 4 and not (set('CO') & (s.need[k] | s.lv)): return f'u32 r{k}=(u32)((u32){rd(x)}*(u32){y}),c{k}=0,o{k}=0;' + wr(o[0], f'r{k}')
            return f's64 p{k}=(s64)(s32)({S[z]}){rd(x)}*{y};u32 r{k}=(u32)p{k}&{MASK[z]},c{k}=(s64)({S[z]})r{k}!=p{k},o{k}=c{k};' + wr(o[0], f'r{k}')
        if m in ('div', 'idiv'):
            s.used |= {'eax', 'edx'}; f = 'DIVU' if m == 'div' else 'DIVS'
            if z == 4: return f'{{u32 q,rm=0,d={rd(o[0])};q={f}(c,{h(i.a)},edx,eax,d,&rm);eax=q;edx=rm;}}'
            if z == 2 and m == 'div': return f'{{u32 d={rd(o[0])},n=(edx&0xffffu)<<16|(eax&0xffffu);if(!d||n/d>0xffffu)aot_trap(c,{h(i.a)},"div16");else{{eax=(eax&0xffff0000u)|n/d;edx=(edx&0xffff0000u)|n%d;}}}}'
            if z == 1 and m == 'div': return f'{{u32 d={rd(o[0])},n=eax&0xffffu;if(!d||n/d>0xffu)aot_trap(c,{h(i.a)},"div8");else eax=(eax&0xffff0000u)|n/d|(n%d)<<8;}}'
            s.no(m)
        if m == 'cdq': s.used |= {'eax', 'edx'}; return 'edx=(u32)((s32)eax>>31);'
        if m == 'cwde': s.used.add('eax'); return 'eax=(u32)(s32)(s16)eax;'
        if m == 'cbw': s.used.add('eax'); return 'eax=(eax&0xffff0000u)|(u16)(s16)(s8)eax;'
        if m == 'cwd': s.used |= {'eax', 'edx'}; return 'edx=(edx&0xffff0000u)|(u16)((s16)eax>>15);'
        if m == 'bswap': return wr(o[0], f'__builtin_bswap32({rd(o[0])})')
        if m in ('bt', 'bts', 'btr', 'btc'):
            i.kind = 'c'; bop = {'bts': '|=', 'btr': '&=~', 'btc': '^='}.get(m); op2 = {'bts': '|', 'btr': '&~', 'btc': '^'}.get(m)
            if o[0][0] == 'm' and o[1][0] != 'i':
                return f'u32 r{k}=0,o{k}=0,c{k};{{s32 bi_=(s32)({S[z]}){rd(o[1])};u32 b_=(u32)bi_&{8 * z - 1},ba_=({o[0][1]})+(u32)((bi_-(s32)b_)>>3);c{k}=(R{8 * z}(ba_)>>b_)&1;' + (f'R{8 * z}(ba_){bop}(1u<<b_);' if bop else '') + '}'
            e = f'u32 r{k}=0,o{k}=0,c{k}={rd(o[0])}>>({rd(o[1])}&{8 * z - 1})&1;'
            return e + ('' if not op2 else wr(o[0], f'{rd(o[0])}{op2}(1u<<({rd(o[1])}&{8 * z - 1}))'))
        if m == 'xadd': i.kind = 'add'; return f'{A},b{k}={rd(o[1])},r{k}=(a{k}+b{k})&{MASK[z]};{wr(o[1], f"a{k}")}{wr(o[0], f"r{k}")}'
        if m == 'cmpxchg':
            i.kind = 'sub'; ac = ('r', {4: 'eax', 2: 'ax', 1: 'al'}[z], z)
            return f'u32 a{k}={rd(ac)},b{k}={rd(o[0])},r{k}=(a{k}-b{k})&{MASK[z]};if(!r{k}){{{wr(o[0], rd(o[1]))}}}else{{{wr(ac, f"b{k}")}}}'
        if m[:3] == 'set': return wr(o[0], f'(u32){s.cond(m[3:], s.src[k])}')
        if m[:4] == 'cmov': return f'if({s.cond(m[4:], s.src[k])}){{{wr(o[0], rd(o[1]))}}}'
        if m == 'jmp':
            if o[0][0] == 'i': return s.goto(o[0][1])
            if o[0][0] == 'm' and o[0][3] in s.img.imports: return f'SAVE;aot_import(c,{h(o[0][3])});return;'
            if i.a in s.tables:
                ts = sorted(set(s.tables[i.a])); return f'{{u32 v={rd(o[0])};switch(v){{' + ''.join(f'case {h(t)}:{s.goto(t)}' for t in ts) + '}SAVE;aot_call(c,v);return;}'
            return f'{{u32 v={rd(o[0])};SAVE;aot_call(c,v);return;}}'
        if m in ('jecxz', 'loop'): s.used.add('ecx'); return ('if(!ecx)' if m == 'jecxz' else 'if(--ecx)') + s.goto(o[0][1])
        if m[0] == 'j': return f'if({s.cond(m[1:], s.src[k])}){s.goto(o[0][1])}'
        if m == 'call':
            n = h(i.a + i.ln)
            if o[0][0] == 'i':
                t = o[0][1]; f = f'f_{t:08x}(c);' if t in s.funcs else f'aot_call(c,{h(t)});'
                q = f'<{t:x}>' if t in s.funcs else ''; return f'esp-=4;R32(esp)={n};SAVE{q};{f}LOAD{q or "<abi>"};'
            if o[0][0] == 'm' and o[0][3] in s.img.imports: return f'esp-=4;R32(esp)={n};SAVE;aot_import(c,{h(o[0][3])});LOAD<abi>;'
            return f'{{u32 v={rd(o[0])};esp-=4;R32(esp)={n};SAVE;aot_call(c,v);LOAD<abi>;}}'
        if m == 'ret': return f'esp+={4 + (o[0][1] if o else 0)}u;SAVE;return;'
        if m == 'leave': s.used |= {'ebp'}; return 'esp=ebp;ebp=R32(esp);esp+=4;'
        if m[:4] in ('movs', 'stos', 'lods', 'cmps', 'scas') and len(m) == 5:
            w = {'b': 1, 'w': 2, 'd': 4}[m[4]]; b = m[:4]; s.used |= {'esi', 'edi', 'ecx', 'eax'}; st = f'(c->df?-{w}u:{w}u)'; ac = {1: '(eax&0xffu)', 2: '(eax&0xffffu)', 4: 'eax'}[w]; X = f'R{8 * w}'
            if b == 'movs': return f'rep_movs(M,&esi,&edi,&ecx,{w},c->df);' if i.rep else f'{X}(edi)={X}(esi);esi+={st};edi+={st};'
            if b == 'stos': return f'rep_stos(M,&edi,&ecx,{ac},{w},c->df);' if i.rep else f'{X}(edi)={ac};edi+={st};'
            if b == 'lods': return s.no(m) if i.rep else wr(('r', {1: 'al', 2: 'ax', 4: 'eax'}[w], w), f'(u32){X}(esi)') + f'esi+={st};'
            i.sz = w; i.kind = 'sub'; one = f'a={X}(esi),b={X}(edi);esi+={st};edi+={st};' if b == 'cmps' else f'a={ac},b={X}(edi);edi+={st};'
            if not i.rep: return f'u32 a{k},b{k},r{k};{{u32 {one}a{k}=a;b{k}=b;r{k}=(a-b)&{MASK[w]};}}'
            up = ''.join(f'f{f}={e};' for f, e in (('C', 'a<b'), ('Z', 'a==b'), ('S', f'r>>{8 * w - 1}&1'), ('O', f'((a^b)&(a^r))>>{8 * w - 1}&1'), ('P', 'PAR(r&0xffu)')) if f in s.lv)
            return f'if(ecx){{u32 a,b,r;do{{u32 {one.replace("a=", "a_=", 1).replace(",b=", ",b_=", 1)}a=a_;b=b_;ecx--;}}while(ecx&&{"a==b" if i.rep in ("repe", "rep") else "a!=b"});r=(a-b)&{MASK[w]};(void)r;{up}}}'
        if m == 'xlatb': s.used |= {'eax', 'ebx'}; return 'eax=(eax&0xffffff00u)|R8(ebx+(eax&0xffu));'
        if m == 'sahf': s.used.add('eax'); return ''.join(f'f{f}=eax>>{8 + b}&1;' for f, b in (('C', 0), ('P', 2), ('Z', 6), ('S', 7)) if f in s.lv)
        if m in ('pushal', 'pushad'): s.used |= set(R); return '{u32 t_=esp;esp-=32;R32(esp+28)=eax;R32(esp+24)=ecx;R32(esp+20)=edx;R32(esp+16)=ebx;R32(esp+12)=t_;R32(esp+8)=ebp;R32(esp+4)=esi;R32(esp)=edi;}'
        if m in ('popal', 'popad'): s.used |= set(R); return '{edi=R32(esp);esi=R32(esp+4);ebp=R32(esp+8);ebx=R32(esp+16);edx=R32(esp+20);ecx=R32(esp+24);eax=R32(esp+28);esp+=32;}'
        if m in ('pushf', 'pushfd'): return 'esp-=4;R32(esp)=0x202u|fC|fP<<2|fZ<<6|fS<<7|fO<<11;'
        if m in ('popf', 'popfd'): return '{u32 v=R32(esp);esp+=4;' + ''.join(f'f{f}=v>>{b}&1;' for f, b in (('C', 0), ('P', 2), ('Z', 6), ('S', 7), ('O', 11)) if f in s.lv) + '(void)v;}'
        if m == 'cpuid': s.used |= set(R[:4]); return 'aot_cpuid(c,&eax,&ebx,&ecx,&edx);'
        if m == 'rdtsc': s.used |= {'eax', 'edx'}; return '{u64 v=aot_rdtsc(c);eax=(u32)v;edx=(u32)(v>>32);}'
        if m == 'int3': return f'SAVE;aot_trap(c,{h(i.a)},"int3");return;'
        s.no(m)
    def no(s, m): raise Unsupported(m)
    def x87(s, i):
        b = i.raw
        if i.mn == 'wait': return ''
        s.fpu = True; op, md = b[0], b[1]; r = md >> 3 & 7; n = md & 7; ST = lambda j: f'X[t-{j + 1}]'
        AR = lambda q, x, y: {0: f'{x}+{y}', 1: f'{x}*{y}', 4: f'{x}-{y}', 5: f'{y}-{x}', 6: f'{x}/{y}', 7: f'{y}/{x}'}[q]
        if md < 0xC0:
            mem = next((o for o in i.ops if o[0] == 'm'), None)
            if mem is None: s.no(i.mn)
            for q in R:
                if q in mem[1]: s.used.add(q)
            a = f'({mem[1]})'; P = f'M+(u32){a}'
            if op in (0xD8, 0xDC, 0xDA, 0xDE):
                v = {0xD8: f'(real)ldf({P})', 0xDC: f'(real)ldd({P})', 0xDA: f'(real)(s32)R32({a})', 0xDE: f'(real)(s16)R16({a})'}[op]
                if r in (2, 3): return f'sw=FCMP({ST(0)},{v});' + ('t--;' if r == 3 else '')
                return f'{{real v={v};{ST(0)}={AR(r, ST(0), "v")};}}'
            if op == 0xD9:
                if r == 0: return f'X[t]=ldf({P});t++;'
                if r in (2, 3): return f'stf({P},(float){ST(0)});' + ('t--;' if r == 3 else '')
                if r == 5: return f'c->cw=R16({a});'
                if r == 7: return f'R16({a})=c->cw;'
            if op == 0xDB:
                if r == 0: return f'X[t]=(real)(s32)R32({a});t++;'
                if r in (2, 3): return f'R32({a})=FIST32(c->cw,{ST(0)});' + ('t--;' if r == 3 else '')
                if r == 1: return f'R32({a})=FIST32(0xc00,{ST(0)});t--;'
                if r == 5: return f'X[t]=(real)aot_ld80({P});t++;'
                if r == 7: return f'aot_st80({P},{ST(0)});t--;'
            if op == 0xDD:
                if r == 0: return f'X[t]=(real)ldd({P});t++;'
                if r in (2, 3): return f'std_({P},{ST(0)});' + ('t--;' if r == 3 else '')
                if r == 4: return f'aot_frstor(c,{P},&t,&sw);'
                if r == 6: return f'aot_fnsave(c,{P},&t,&sw);'
                if r == 7: return f'R16({a})=sw|(u32)(8-t&7)<<11;'
                if r == 1: return f'R64({a})=FIST64(0xc00,{ST(0)});t--;'
            if op == 0xDF:
                if r == 0: return f'X[t]=(real)(s16)R16({a});t++;'
                if r in (2, 3): return f'R16({a})=FIST16(c->cw,{ST(0)});' + ('t--;' if r == 3 else '')
                if r == 5: return f'X[t]=(real)(s64)R64({a});t++;'
                if r == 7: return f'R64({a})=FIST64(c->cw,{ST(0)});t--;'
            s.no(i.mn)
        if op == 0xD8: return f'sw=FCMP({ST(0)},{ST(n)});' + ('t--;' if r == 3 else '') if r in (2, 3) else f'{ST(0)}={AR(r, ST(0), ST(n))};'
        if op in (0xDC, 0xDE):
            if op == 0xDE and md == 0xD9: return f'sw=FCMP({ST(0)},{ST(1)});t-=2;'
            if r in (2, 3): s.no(i.mn)
            q = {0: 0, 1: 1, 4: 5, 5: 4, 6: 7, 7: 6}[r]           # у DC/DE «r»-формы переставлены: DC E0 = fsubr
            return f'{ST(n)}={AR(q, ST(n), ST(0))};' + ('t--;' if op == 0xDE else '')
        if op == 0xD9:
            if r == 0: return f'X[t]={ST(n)};t++;'
            if r == 1: return f'{{real v={ST(0)};{ST(0)}={ST(n)};{ST(n)}=v;}}'
            f1 = {0xD0: '', 0xE0: f'{ST(0)}=-{ST(0)};', 0xE1: f'{ST(0)}=__builtin_fabs({ST(0)});', 0xE4: f'sw=FCMP({ST(0)},0);',
                  0xE5: f'{{real v={ST(0)};sw=(signbit(v)?0x200:0)|(v!=v?0x100:isinf(v)?0x500:v==0?0x4000:0x400);}}',
                  0xE8: 'X[t]=1;t++;', 0xE9: 'X[t]=3.321928094887362348;t++;', 0xEA: 'X[t]=1.4426950408889634074;t++;', 0xEB: 'X[t]=3.14159265358979323846;t++;',
                  0xEC: 'X[t]=0.30102999566398119521;t++;', 0xED: 'X[t]=0.69314718055994530942;t++;', 0xEE: 'X[t]=0;t++;',
                  0xF0: f'{ST(0)}=expm1({ST(0)}*0.69314718055994530942);', 0xF1: f'{ST(1)}={ST(1)}*log2({ST(0)});t--;', 0xF2: f'{ST(0)}=tan({ST(0)});X[t]=1;t++;sw=0;',
                  0xF3: f'{ST(1)}=atan2({ST(1)},{ST(0)});t--;', 0xF8: f'{ST(0)}=fmod({ST(0)},{ST(1)});sw=0;', 0xF5: f'{ST(0)}=remainder({ST(0)},{ST(1)});sw=0;',
                  0xF6: 't++;', 0xF7: 't--;', 0xFA: f'{ST(0)}=sqrt({ST(0)});', 0xFB: f'{{real v={ST(0)};if(FXBIG(v))sw=0x400;else{{{ST(0)}=sin(v);X[t]=cos(v);t++;sw=0;}}}}',
                  0xFC: f'{ST(0)}=aot_rint(c->cw,{ST(0)});', 0xFD: f'{ST(0)}=ldexp({ST(0)},(int){ST(1)});', 0xFE: f'if(FXBIG({ST(0)}))sw=0x400;else{{{ST(0)}=sin({ST(0)});sw=0;}}', 0xFF: f'if(FXBIG({ST(0)}))sw=0x400;else{{{ST(0)}=cos({ST(0)});sw=0;}}'}
            if md in f1: return f1[md]
        if op == 0xDA and md == 0xE9: return f'sw=FCMP({ST(0)},{ST(1)});t-=2;'
        if op == 0xDB and md == 0xE2: return 'sw=0;'
        if op == 0xDB and md == 0xE3: return 'c->cw=0x37f;sw=0;t=0;'
        if op == 0xDD:
            if r == 0: return ''
            if r in (2, 3): return f'{ST(n)}={ST(0)};' + ('t--;' if r == 3 else '')
            if r in (4, 5): return f'sw=FCMP({ST(0)},{ST(n)});' + ('t--;' if r == 5 else '')
        if op == 0xDF:
            if md == 0xE0: s.used.add('eax'); return 'eax=(eax&0xffff0000u)|sw|(u32)(8-t&7)<<11;'
        if op in (0xDB, 0xDF) and r in (5, 6):
            up = ''.join(f'f{f}={e};' for f, e in (('C', 'v&1'), ('P', 'v>>2&1'), ('Z', 'v>>6&1'), ('S', '0'), ('O', '0')) if f in s.lv)
            return f'{{u32 v=FCMP({ST(0)},{ST(n)})>>8;(void)v;{up}}}' + ('t--;' if op == 0xDF else '')
        s.no(i.mn)
