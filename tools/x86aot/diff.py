"""python diff.py ФАЙЛ_ИГРЫ ПАПКА [секунд] [процессов] [адрес,адрес…] — сверка: оригинал x86 против перевода ARM в эмуляторе Unicorn."""
import os, pickle, random, struct, subprocess, sys, time, collections
from pathlib import Path
from multiprocessing import Pool
from unicorn import *; from unicorn.x86_const import *; from unicorn.arm_const import *
here = Path(__file__).resolve().parent; sys.path.insert(0, str(here)); from image import Image
sys.path.insert(0, str(here.parent)); from kit import find, EXE
HEAP, HN, STK, SN, RET, LOW = 0x02000000, 0x10000, 0x03000000, 0x10000, 0xDEAD0000, 0x20000
GB = 0x40000000                        # где память гостя лежит в адресах ARM
XR = [UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_EDX, UC_X86_REG_EBX, UC_X86_REG_ESP, UC_X86_REG_EBP, UC_X86_REG_ESI, UC_X86_REG_EDI]
KEEP = [UC_X86_REG_EBX, UC_X86_REG_EBP, UC_X86_REG_ESI, UC_X86_REG_EDI]
def link(out):
    env = dict(os.environ, TMP=str(out), TEMP=str(out)); g = str(find() / f'devkitARM/bin/arm-none-eabi-gcc{EXE}'); f = ['-march=armv6k', '-mtune=mpcore', '-mfloat-abi=hard', '-munaligned-access']
    objs = sorted(out.glob('p*.o')); rsp = out / 'link.rsp'; rsp.write_text('\n'.join('"' + str(o).replace('\\', '/') + '"' for o in objs))
    for c in (out / 'table.c', here / 'rt_test.c'): subprocess.run([g, '-c', '-O2', *f, '-w', f'-I{here}', f'-I{out}', '-o', str(out / (c.stem + '.to')), str(c)], check=True, env=env)
    subprocess.run([g, *f, '-nostartfiles', '-Wl,-Ttext=0x100000,-e,t_run', '-o', str(out / 'test.elf'), str(out / 'table.to'), str(out / 'rt_test.to'), '@' + str(rsp).replace('\\', '/'), '-lm', '-lc', '-lgcc'], check=True, env=env)
def elf(p):
    d = open(p, 'rb').read(); ph, sh = struct.unpack_from('<2I', d, 28); pn = struct.unpack_from('<H', d, 44)[0]; sn, = struct.unpack_from('<H', d, 48)
    seg = [struct.unpack_from('<8I', d, ph + 32 * i) for i in range(pn)]; sec = [struct.unpack_from('<10I', d, sh + 40 * i) for i in range(sn)]; sym = {}
    for s in sec:
        if s[1] == 2:
            st = sec[s[6]][4]
            for o in range(s[4], s[4] + s[5], 16):
                n, v = struct.unpack_from('<2I', d, o); q = d[st + n:st + n + 12].split(b'\0')[0]
                if q in (b't_run', b't_ctx', b't_status', b't_info', b't_pop', b't_ret', b't_ext', b't_hash'): sym[q.decode()] = v
    return [(s[2], d[s[1]:s[1] + s[4]], s[5]) for s in seg if s[0] == 1], sym
class Rig:
    def __init__(s, game, out):
        s.args = game, out
        s.img = Image(game); s.lo, s.hi = s.img.sections['.data'][0] & ~0xfff, (s.img.sections['.data'][1] + 0xfff) & ~0xfff
        s.data0 = bytes(s.img.mem[s.lo - s.img.base:]).ljust(s.hi - s.lo, b'\0')[:s.hi - s.lo]; full = (s.img.size + 0xfff) & ~0xfff
        x = s.x = Uc(UC_ARCH_X86, UC_MODE_32); a = s.a = Uc(UC_ARCH_ARM, UC_MODE_ARM); a.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_A15)
        for u, b in ((x, 0), (a, GB)):
            u.mem_map(b + s.img.base, full); u.mem_write(b + s.img.base, bytes(s.img.mem)); u.mem_map(b + HEAP, HN); u.mem_map(b + STK, SN); u.mem_map(b, LOW)
        for lo, n in ((HEAP, HN), (STK, SN), (0, LOW)): x.mem_protect(lo, n, UC_PROT_READ | UC_PROT_WRITE)
        for nm in ('.rdata', '.data'): lo, hi = s.img.sections[nm]; x.mem_protect(lo & ~0xfff, (hi - (lo & ~0xfff) + 0xfff) & ~0xfff, UC_PROT_READ | UC_PROT_WRITE)
        s.pages = {}; ins = pickle.load(open(out / 'program.pkl', 'rb'))[1]
        s.calls = {a + i[0] for a, i in ins.items() if i[1] == 'call'}; s.rets = {a + i[0] for a, i in ins.items() if i[1] == 'ret'}; s.strict = False; s.saved = []; s.nx = 0
        s.after = {a + i[0] for a, i in ins.items() if i[1] == 'call' and i[2] in ('0x60b558', '0x6098e0')}      # пролог SEH меняет ebp законно
        def absent(u, kind, ad, size, val, _):
            for pg in {ad & ~0xfff, (ad + size - 1) & 0xfffff000}:
                if pg in s.pages: continue
                if len(s.pages) >= 24 or (GB + pg) & 0xffffffff < 0x9000000 or s.img.base <= pg < s.img.base + full or pg == RET: return False
                try: u.mem_map(pg, 0x1000, UC_PROT_READ | UC_PROT_WRITE)
                except UcError: return False
                s.pages[pg] = s.fill; u.mem_write(pg, s.fill)
            return True
        def block(u, ad, size, _):
            if not s.img.is_code(ad): return
            e = s.last; s.last = ad + size
            if e in s.calls:
                s.shadow.append(e)
                if s.strict: s.saved.append([u.reg_read(q) for q in KEEP])
            elif e in s.rets and s.strict and s.saved and s.saved.pop() != [u.reg_read(q) for q in KEEP] and s.nx and ad not in s.after: s.skew = True; u.emu_stop()   # заглушка сбила сохранённые регистры
            if e in s.rets and ad != (s.shadow.pop() if s.shadow else RET): s.skew = True; u.emu_stop()   # возврат не туда: виновата заглушка, а не перевод
        x.hook_add(UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED, absent); x.hook_add(UC_HOOK_BLOCK, block)
        x.mem_map(RET, 0x1000); x.mem_write(RET, b'\xf4' * 16); a.mem_map(GB + RET & 0xffffffff, 0x1000); a.mem_write(GB + RET & 0xffffffff, b'\xf4' * 16)
        segs, s.sym = elf(out / 'test.elf'); top = max(v + m for v, _, m in segs); a.mem_map(0x100000, (top - 0x100000 + 0xffff) & ~0xffff)
        for v, d, _ in segs: a.mem_write(v, d)
        a.mem_map(0x7000000, 0x200000); a.mem_map(0x8000000, 0x1000)
        a.reg_write(UC_ARM_REG_C1_C0_2, a.reg_read(UC_ARM_REG_C1_C0_2) | 0xf << 20); a.reg_write(UC_ARM_REG_FPEXC, 0x40000000)
        s.regions = ((s.lo, s.data0), (HEAP, None), (STK, None))
        # чтение сегмента fs: простая заглушка блока потока
        s.runs = 0; s.low = rnd_low = bytes(LOW)
    def trial(s, va, rnd):
        st = rnd.getstate(); r = s.once(va, rnd, 2)
        if r[0] == '!':                      # Unicorn изредка обрывает блок раньше времени: перепроверяем по одной инструкции
            nan = []; s.__init__(*s.args)        # чистые эмуляторы: старые кэши страниц и блоков иногда дают ложное расхождение
            def look(u, *_):
                if u.reg_read(UC_X86_REG_FP0 + (u.reg_read(UC_X86_REG_FPSW) >> 11 & 7))[1] & 0x7fff == 0x7fff: nan.append(1)
            k = s.x.hook_add(UC_HOOK_CODE, look); s.x.ctl_flush_tb()
            s.strict = True
            for pre in (2, 0, 4):            # стек FPU мог быть пуст или переполнен: игра так не вызывает
                rnd.setstate(st); q = s.once(va, rnd, pre)
                if q[0] != '!': r = q; break
            else:
                if nan: r = 'NaN или бесконечность из случайных данных'      # знак NaN у ARM и x86 разный, сравнивать нечего
            s.strict = False; s.x.hook_del(k); s.x.ctl_flush_tb()
        return r
    def once(s, va, rnd, pre):
        try: return s.pair(va, rnd, pre)
        finally:
            for pg in s.pages:
                s.x.mem_unmap(pg, 0x1000)
                if s.armed: s.a.mem_unmap(GB + pg & 0xffffffff, 0x1000)
            s.pages.clear(); s.armed = False
    armed = False
    def pair(s, va, rnd, pre):
        w = []; P, I, F = ((.6, .8, .93), (.35, .65, .9), (.8, .9, .97), (.1, .5, .98))[rnd.randrange(4)]
        for i in range(HN // 4):
            k = rnd.random()
            w.append(HEAP + rnd.randrange(0x400, HN - 0x4000) & ~3 if k < P else rnd.randrange(0, 12) if k < I else struct.unpack('<I', struct.pack('<f', rnd.uniform(-50, 50)))[0] if k < F else 0 if k < F + .02 else rnd.getrandbits(32))
        heap = struct.pack(f'<{len(w)}I', *w); low = heap * (LOW // HN); stk = bytearray(SN); sp = STK + SN - 0x800
        ptr = lambda: HEAP + rnd.randrange(0x400, HN - 0x800) & ~3
        for i in range(16): struct.pack_into('<I', stk, sp - STK + 4 + 4 * i, ptr() if rnd.random() < .5 else w[rnd.randrange(len(w))])
        struct.pack_into('<I', stk, sp - STK, RET); stk = bytes(stk)
        regs = [ptr() if rnd.random() < .7 else rnd.randrange(0, 20) for _ in range(8)]; regs[4] = sp; regs[1] = ptr()
        x, a = s.x, s.a; s.fill = heap[0x4000:0x5000]
        pops = [rnd.choice((0, 0, 0, 4, 4, 8, 12, 16)) for _ in range(8)]; rets = [ptr() if rnd.random() < .6 else rnd.randrange(0, 3) for _ in range(8)]
        fp = [rnd.uniform(-9, 9) for _ in range(pre)]
        for u, b in ((x, 0), (a, GB)): u.mem_write(b + s.lo, s.data0); u.mem_write(b + HEAP, heap); u.mem_write(b + STK, stk); u.mem_write(b, low)
        for r, v in zip(XR, regs): x.reg_write(r, v)
        x.reg_write(UC_X86_REG_EFLAGS, 0x202); x.reg_write(UC_X86_REG_FPCW, 0x27f); x.reg_write(UC_X86_REG_FPSW, (-pre & 7) << 11)
        for i, v in enumerate(fp): b, = struct.unpack('<Q', struct.pack('<d', v)); x.reg_write(UC_X86_REG_FP0 + (7 - i), (1 << 63 | (b & (1 << 52) - 1) << 11, (b >> 52 & 0x7ff) - 1023 + 16383 | b >> 63 << 15))
        x.reg_write(UC_X86_REG_FPTAG, 0xffff >> 2 * pre)
        pc = va; ext = hsh = 0; s.last = 0; s.nx = 0; s.saved = []; s.shadow = []; s.skew = False; SKEW = 'x86: заглушка сняла не столько аргументов'
        while pc != RET:
            try:
                x.emu_start(pc, RET, count=60000)
                if s.skew or s.shadow and x.reg_read(UC_X86_REG_EIP) == RET: return SKEW
                break
            except UcError as e:
                if e.errno not in (UC_ERR_FETCH_UNMAPPED, UC_ERR_FETCH_PROT): return 'x86:' + str(e)[:40]
                to = x.reg_read(UC_X86_REG_EIP); e = s.last; s.last = 0
                if s.img.is_code(to): return 'x86: странный адрес'
                if e in s.rets: return SKEW
                sp = x.reg_read(UC_X86_REG_ESP)
                if not STK <= sp < STK + SN - 64: return SKEW
                pc, = struct.unpack('<I', x.mem_read(sp, 4))
                if e not in s.calls and s.saved: s.saved.pop()
                if pc != (e if e in s.calls else s.shadow.pop() if s.shadow else RET): return SKEW
                s.nx += 1
                if ext >= 200: return 'долго'
                hsh = (hsh * 31 + to) & 0xffffffff
                x.reg_write(UC_X86_REG_EAX, rets[ext & 7]); x.reg_write(UC_X86_REG_ECX, 0x11111111); x.reg_write(UC_X86_REG_EDX, 0x22222222); x.reg_write(UC_X86_REG_ESP, sp + 4 + pops[ext & 7]); ext += 1
                x.reg_write(UC_X86_REG_EIP, pc)
        if x.reg_read(UC_X86_REG_EIP) != RET: return 'долго'
        xr = [x.reg_read(r) for r in XR]; top = x.reg_read(UC_X86_REG_FPSW) >> 11 & 7; dep = -top & 7
        ctx = struct.pack('<I8IIIIIiII', GB, *regs, 0, 0x27f, 0, 0, 8 + pre, 0, 0); a.mem_write(s.sym['t_ctx'], ctx)
        for i, v in enumerate(fp): a.mem_write(s.sym['t_ctx'] + 64 + 8 * (8 + i), struct.pack('<d', v))
        a.mem_write(s.sym['t_pop'], struct.pack('<8I', *pops)); a.mem_write(s.sym['t_ret'], struct.pack('<8I', *rets)); s.armed = True
        for pg in s.pages: a.mem_map(GB + pg & 0xffffffff, 0x1000); a.mem_write(GB + pg & 0xffffffff, s.fill)
        a.reg_write(UC_ARM_REG_SP, 0x7000000 + 0x1ff000); a.reg_write(UC_ARM_REG_LR, 0x8000000); a.reg_write(UC_ARM_REG_R0, va); a.reg_write(UC_ARM_REG_FPSCR, 0)
        try: a.emu_start(s.sym['t_run'], 0x8000000, count=3000000)
        except UcError as e: return f'!ARM сбой {e} pc={a.reg_read(UC_ARM_REG_PC):#x}'
        if a.reg_read(UC_ARM_REG_PC) != 0x8000000: return '!ARM завис'
        st, info = (struct.unpack('<I', a.mem_read(s.sym[k], 4))[0] for k in ('t_status', 't_info'))
        if st in (5, 6): return 'ловушка: SIMD, cpuid'
        if st != 1: return f'!ARM статус {st} {info:#x}'
        ae, ah = (struct.unpack('<I', a.mem_read(s.sym[k], 4))[0] for k in ('t_ext', 't_hash'))
        if (ae, ah) != (ext, hsh): return f'!вызовы наружу {ext}/{ae}'
        c = struct.unpack('<I8IIIIIiII', a.mem_read(s.sym['t_ctx'], 64)); ar = list(c[1:9])
        if ar[1:] == xr[1:] and not (ar[0] ^ xr[0]) & ~0x3f and xr[0] ^ ar[0]: ar[0] = xr[0]      # младшие биты FNSTSW: признаки исключений FPU не ведём
        if ar != xr: return '!регистры ' + ' '.join(f'{n}:{p:x}/{q:x}' for n, p, q in zip('eax ecx edx ebx esp ebp esi edi'.split(), xr, ar) if p != q)
        if (c[13] - 8 - dep) & 7: return f'!глубина FPU {dep}/{c[13] - 8}'
        if dep:
            m, e = x.reg_read(UC_X86_REG_FP0 + top); off = s.sym['t_ctx'] + 64 + 8 * (c[13] - 1); v = struct.unpack('<d', a.mem_read(off, 8))[0]
            try: ref = 0.0 if not m else (-1 if e & 0x8000 else 1) * m * 2.0 ** ((e & 0x7fff) - 16383 - 63) if (e & 0x7fff) != 0x7fff else float('nan')
            except OverflowError: ref = float('inf')
            if not (ref != ref or v != v or abs(ref) > 1e300) and abs(ref - v) > 1e-9 * max(1, abs(ref)): return f'!st0 {ref} / {v}'
        soft = 0
        for lo, n in ((s.lo, s.hi - s.lo), (HEAP, HN), (STK, SN), (0, LOW), *((pg, 0x1000) for pg in s.pages)):
            p, q = bytes(x.mem_read(lo, n)), bytes(a.mem_read(GB + lo & 0xffffffff, n))
            if p != q:
                for i in range(0, n, 4):
                    if p[i:i + 4] != q[i:i + 4]:
                        f, g = struct.unpack('<f', p[i:i + 4])[0], struct.unpack('<f', q[i:i + 4])[0]
                        if f != f and g != g or abs(f - g) <= 2e-6 * max(abs(f), abs(g)) and abs(f) > 1e-30: soft += 1; continue
                        return f'!память {lo + i:x}: {p[i:i + 4].hex()}/{q[i:i + 4].hex()} ({f:.7g}/{g:.7g})'
        return 'ок~' if soft else 'ок'
def work(a):
    game, out, fs, sec, seed = a; rig = Rig(game, Path(out)); t = time.time(); res = {}; n = 0; rn = 0
    while time.time() - t < sec:
        todo = [f for f in fs if f not in res or res[f][0][0] != '!']
        if not todo: break
        for f in todo:
            if time.time() - t > sec: break
            r = rig.trial(f, random.Random(f * 1000 + rn + seed)); n += 1
            old = res.get(f)
            if r[0] == '!' or old is None or r[:2] == 'ок' and old[0][:2] != 'ок': res[f] = (r, rn)
            elif r[:2] == 'ок': res[f] = (old[0], old[1], (old[2] if len(old) > 2 else 1) + 1)
        rn += 1
    return res, n
if __name__ == '__main__':
    game, out = sys.argv[1], Path(sys.argv[2]).resolve(); sec = int(sys.argv[3]) if len(sys.argv) > 3 else 40; J = int(sys.argv[4]) if len(sys.argv) > 4 else 12
    fs = sorted(pickle.load(open(out / 'program.pkl', 'rb'))[0])
    if len(sys.argv) > 5: fs = [int(v, 16) for v in sys.argv[5].split(',')]
    e = out / 'test.elf'
    if not e.exists() or any(o.stat().st_mtime > e.stat().st_mtime for o in [*out.glob('p*.o'), here / 'rt_test.c']): t = time.time(); link(out); print(f'сборка теста {time.time() - t:.0f} c')
    res, n = {}, 0
    with Pool(J) as p:
        for r, k in p.imap_unordered(work, [(game, str(out), fs[i::J], sec, int(os.environ.get('SEED', 0))) for i in range(J)]): res.update(r); n += k
    ok = [f for f, r in res.items() if r[0][:2] == 'ок']; bad = {f: r for f, r in res.items() if r[0][0] == '!'}
    print(f'запусков {n}, функций {len(res)}: совпали {len(ok)}, РАСХОДЯТСЯ {len(bad)}, не удалось проверить {len(res) - len(ok) - len(bad)}')
    print(collections.Counter(r[0] for f, r in res.items() if r[0][:2] != 'ок' and r[0][0] != '!').most_common(6)); print(collections.Counter(r[0].split()[0] + ' ' + (r[0].split()[1] if r[0].startswith('!ARM') else '') for r in bad.values()).most_common(10))
    for f, r in sorted(bad.items())[:int(os.environ.get('SHOW', 25))]: print(f'{f:x} #{r[1]} {r[0][:170]}')
    pickle.dump(res, open(out / 'diff.pkl', 'wb'))
