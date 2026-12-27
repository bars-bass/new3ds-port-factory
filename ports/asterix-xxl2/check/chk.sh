# chk.sh – проверочная сборка для ноутбука: каждый прочитанный объект сверяется с указанным в файле концом
cd "$(dirname "$0")/../../.."; export PYTHONUTF8=1; C=build/xxl2chk; mkdir -p $C/pc; cp -pu build/xxl2/*.h $C/; for f in build/xxl2/*.c; do g=$C/$(basename $f); [ $f -nt $g ] || [ ! -e $C/traced ] && { case $f in */p[0-9]*) sed -E 's/^void f_([0-9a-f]{8})\(Ctx\*c\)\{/extern unsigned tr_[],trp_;\n&tr_[trp_++\&127]=0x\1;/' $f > $g;; *) cp -p $f $g;; esac; }; done; touch $C/traced
python - <<'P'
import re; from pathlib import Path
s=re.sub(r'(?m)^void f_([0-9a-f]{8})\(Ctx\*c\)\{',r'extern unsigned tr_[],trp_;\n\g<0>tr_[trp_++&127]=0x\1;',Path('build/xxl2/p000.c').read_text(encoding='utf-8')); L=s.split('\n')
for i,l in enumerate(L):
    for a,f in ((0x4099f8,'esi'),(0x409a8a,'esi'),(0x409b06,'ebp')):
        if f'R32(esp)={a:#x}u' in l and 'aot_call' in l: L[i]=l+f'\nesp=chk_b(c,{f},eax,ecx,edx,ebx,esp,ebp,esi,edi);'
    for a,f in ((0x409a17,'esi'),(0x409aa3,'esi'),(0x409b1f,'ebp')):
        if f'R32(esp)={a:#x}u' in l and 'aot_call' in l: L[i]=l+f'\nesp=chk_e(c,{f},ebx,eax,ecx,edx,ebx,esp,ebp,esi,edi);'
s='\n'.join(L); k=s.index('\nextern unsigned tr_')
s=s[:k]+r'''
unsigned tr_[128],trp_; __declspec(dllimport) void* __stdcall AddVectoredExceptionHandler(unsigned long, void*);
extern void plat_log(const char*, ...); static long __stdcall chk_x(void* e) { static int n; if (!n++) { char b[2048]; int k = 0; for (unsigned i = 48; i; i--) k += sprintf(b + k, "%x ", tr_[(trp_ - i) & 127]); plat_log("входы в функции: %s", b); } return 0; }
extern u32 rt_call(Ctx* c, u32 va, int n, ...); extern void plat_log(const char*, ...);
static u32 ce_[16], cn_, cbad_; 
#define KEEP u32 kk[8]; for (int i = 0; i < 8; i++) kk[i] = c->r[i]; c->r[4] = d;
#define BACK for (int i = 0; i < 8; i++) c->r[i] = kk[i]; return d;
static u32 chk_b(Ctx* c, u32 f, u32 a, u32 b, u32 dd, u32 cls, u32 d, u32 e, u32 g, u32 h) { u8*const M=c->mem; KEEP u32 vt = R32(f), t = d - 256; c->r[4] = d - 512; c->r[1] = f; rt_call(c, R32(vt + 0x18), 2, -4, 1); c->r[1] = f; rt_call(c, R32(vt + 0x10), 2, t, 4); ce_[cn_++ & 15] = R32(t); { u32 id = R32(cls + 8); static u32 last, once, hx; if (!hx) { hx = 1; AddVectoredExceptionHandler(1, chk_x); } if (!once && (id & 63) == 12 && (id >> 6 & 2047) == 175) { once = 1; u32 m = R32(R32(0x651074) + 0x30); for (u32 z = 4; z < 0x28; z += 4) { u32 ob = R32(m + z); if (ob > 0x400000) plat_log("служба +%x вид %x +4c %x", z, R32(ob), R32(R32(ob) + 0x4c)); } } if (id != last || (id & 63) == 13 && (id >> 6 & 2047) > 26) { last = id; plat_log("читаю (%d,%d) куча %u с %x до %x", id & 63, id >> 6 & 2047, R32(R32(0x64fd04) + 0x10), R32(f + 0x28), R32(t)); } } BACK }
static u32 chk_e(Ctx* c, u32 f, u32 cl, u32 a, u32 b, u32 dd, u32 cls, u32 d, u32 e, u32 g, u32 h) { u8*const M=c->mem; KEEP u32 vt = R32(f), E = ce_[--cn_ & 15], p = R32(f + 0x28), id = R32(cl + 8);
  if (p != E) { if (cbad_++ < 400) plat_log("НЕ СОШЛОСЬ (%d,%d): кончил на %x, надо %x, разница %d", id & 63, id >> 6 & 2047, p, E, (int)(p - E)); c->r[4] = d - 512; c->r[1] = f; rt_call(c, R32(vt + 0x18), 2, E, 0); } BACK }
'''+s[k:]
s='#include <stdio.h>\n'+s
Path('build/xxl2chk/p000.c').write_text(s,encoding='utf-8',newline='')
P
GAME=xxl2 tools/_venv/Scripts/python common/win32/pc.py $C 6 2>&1 | tail -20
