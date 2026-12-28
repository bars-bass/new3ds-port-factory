# Собрать boss.c: код боссов XXL 2 из программы PS2 поверх функций программы ПК
from exts import *
from vsites import sites,reach
from mips2c import body,Env,RN
OUT=sys.argv[1] if len(sys.argv)>1 else 'ports/asterix-xxl2/boss/boss.c'
STUB={0x2ace60:60,0x2aceb0:64,0x2acf00:68}                # анимации панели босса: panel_ в boss_rt.h
CD={0x4015a0:1,0x4015e0:1,0x403ee0:1,0x553d80:1,0x564530:3,0x5455a0:3}
ORD={0x427ef0:'iiff',0x427fd0:'iifff',0x4280a0:'if',0x42a3d0:'if',0x42a430:'i',0x447350:'f',0x447b70:'f',0x498d60:'f',0x4cb860:'iiiif',0x46fb50:'iif',0x445130:'iiiiif'}
CLS=[('CKA2BossGrid',12,215,3,908,0x327160,0x57b1c0),('CKA2BossCell',12,216,2,24,0x326cd0,0x57b160),('CKA2BossSequence',12,218,6,108,0x329b30,0x57b220),('CKHkA2Boss',2,254,56,1828,0x32a620,0x57b280),('CKA2BossGroundPatch',12,246,1,44,0x33f2e0,0x57b5b0)]
gp=0x5845f0
SEG=[(0x464260,0x464480),(0x5585a0,0x558600),(0x556500,0x556c00),(0x560000,0x561100),(0x57c600,0x57cd00)]; BSS=[(0x58bd10,0x58bd20),(0x58c010,0x58c030),(0x593a10,0x593b20)]
off={}; n=0
for a,b in SEG+BSS: off[(a,b)]=n; n+=b-a
DSZ=n
def dat(v):
    for (a,b),o in off.items():
        if a<=v<b: return o+v-a
OV={u:i for i,(_,_,_,_,_,_,u) in enumerate(CLS)}
warn=[]
def addr(v,p,k):
    """текст адреса ПК для адреса данных PS2"""
    if v==0x57d7a4: return '0x651074u'
    o=dat(v)
    if o is not None: return f'(DB+{o})'
    if v in OV: return f'VT[{OV[v]}]'
    if v in VMAP: return f'0x{VMAP[v]:x}u'
    if 0x56d800<=v<0x57b800 and v%16==0: return '0x5f65c4u'
    if B<=v<0x42a180: return f'0x{v:x}u'
    warn.append((hex(p),hex(v),k)); return None
NATIVE={0x105cb8:'{u32 d=(u32)G(a0),n=(u32)G(a2);memset(M+d,(u8)G(a1),n);G(v0)=G(a0);}'}   # memset
for _ in range(6):                                          # состояния, на которые смотрят таблицы
    ins_=set().union(*[f[0] for f in F.values()]); S_=[v for a,b in SEG for v in W[(a-B)//4:(b-B)//4] if v in SFS and 0x326c00<=v<0x33f700 and v not in ins_ and v not in F]
    if not S_: break
    for v in S_: R_.append(v)
    G2,e2,_w=closure3(S_); F.update(G2); ext.update(e2)
S_=[0x202b60,0x20bea0,0x1c6e80,0x1c69e0]                    # уборка вложенных объектов: их адреса только передаются как доводы
R_+=S_; G2,e2,_w=closure3(S_); F.update(G2); ext.update(e2)
print('после таблиц:',len(F),len(ext))
need=set(); todo=[a for a in R_]                                   # заново, без заглушек
while todo:
    a=todo.pop()
    if a in need or a in STUB: continue
    need.add(a)
    if a in(0x22c220,): continue
    f=F[a]; todo+=[t for t in [t for _,t in f[2]]+f[4]+[v for q in f[0] for v in PTR.get(q,())] if t not in ext and t in F]
F={a:F[a] for a in need}
HD=collections.defaultdict(list)
for a,v,k in H: HD[a].append((v,k))
def emit(a):
    if a in NATIVE: return f'static void b_{a:x}(void){{{NATIVE[a]}}}\n'
    f=F[a]; e=Env(a); s=sites(a)
    for p in f[0]:
        x=w(p); op=x>>26; im=sx(x&0xffff)
        if op in(0,2,3,0xf,0x11,0x1c) or op in BR: continue
        q=[(v,k) for v,k in HD.get(p,())]
        if rs_(x)==28: q=[((gp+im)&0xffffffff,'a' if op in(8,9,0x18,0x19) else 'r')]
        for v,k in q:
            if v<0x100000 or v>=0x5a0000: continue
            if rs_(x)!=28:                                   # основание адреса и вправду постоянная?
                D=reach(s[1],p,rs_(x))
                if not D or not all(w(z)>>26==0xf and (w(z)&0xffff)<<16==(v-(im if op!=0xd else x&0xffff))&0xffff0000 for z in D):
                    if any(w(z)>>26==0xf for z in D): print('смешанное основание',hex(p),hex(v),[hex(z) for z in D])
                    else: print('ложная ссылка',hex(p),hex(v),k)
                    continue
            t=addr(v,p,k)
            if t is None: continue
            if k=='a' and op in(8,9,0xd,0x18,0x19): e.const[p]=t
            elif k!='a': e.vt[p]=t
    for p,r,D in s[2]:
        for q in D:
            x=w(q)
            if x>>26==0x23 and a!=0x22c220: e.vt[q]=f'(u32)G({RN[rs_(x)]})+{(x&0xffff)-8}'
    for p in f[0]:                                       # 64- и 128-битные и прочие чтения, которых нет в списке ссылок
        x=w(p); op=x>>26; b=rs_(x)
        if p in e.vt or b in(28,29) or op not in(0x20,0x21,0x23,0x24,0x25,0x27,0x37,0x1e,0x28,0x29,0x2b,0x3f,0x1f,0x31,0x39,0x22,0x26,0x2a,0x2e,0x1a,0x1b,0x2c,0x2d): continue
        D=reach(s[1],p,b); L={(w(z)&0xffff)<<16 for z in D if w(z)>>26==0xf}
        if L:
            if len(L)>1 or not all(w(z)>>26==0xf for z in D): print('не решено',hex(p),[hex(z) for z in D]); continue
            v=(L.pop()+sx(x&0xffff))&0xffffffff; t=addr(v,p,'r') if 0x100000<=v<0x5a0000 else None
            print('добавлено',hex(p),hex(v),t)
            if t: e.vt[p]=t
    if a in(0x32cf40,0x3393d0):      # узел списка столкновений: на PS2 +0 next, +4 vtable; на ПК наоборот (+0 vtable, +4 next)
        for p in(0x32cf8c,0x32d22c,0x32d3c8): e.vt[p]='(u32)G(s2)+4'
        for p in(0x32cf94,0x32cfb4,0x32d00c,0x32d284): e.vt[p]='(u32)G(s2)+0'
        e.vt[0x3393e4]='(u32)G(a2)+0'; e.vt[0x3393fc]=e.vt[0x339400]='(u32)G(s0)+0'
    T=dict(f[3]); e.jt=lambda p:(0,0)
    def call(p,t):
        if t in STUB: return f'panel_({STUB[t]});'
        if t==0x22c220 and a==0x2fd1c0: return 'trap_state();'
        if t==0x24dd20: return 'PC1(0x4b9d40u,2,(u32)G(a1),R32((u32)G(a2)+8));'      # указатель на метод героя: на PS2 структура 12 байт (адрес в +8), на ПК просто адрес (0)
        if t in ext:
            b=ext[t]; n_=CD.get(b); r=pcsig(b)[2]; B_='1' if r=='b' else '0'
            if n_ is not None: args=[f'(u32)G({RN[4+i]})' for i in range(n_)]; return f'PC{B_}(0x{b:x}u,{n_},{",".join(args)});'
            o=ORD.get(b)
            if o is None: return f'PCI{B_}(0x{b:x}u);'
            i=5; g=12; args=[]
            for c in o:
                if c=='i': args.append(f'(u32)G({RN[i]})'); i+=1
                else: args.append(f'FI({g})'); g+=1
            return f'PC{B_}(0x{b:x}u,{len(o)},{",".join(args)});'
        return f'b_{t:x}();'
    vc=(lambda p,x:'pc_(t_,0,6,(const u32[]){(u32)G(a1),(u32)G(a2),FI(12),(u32)G(a3),(u32)G(t0),FI(13)});') if a==0x338ba0 else (lambda p,x:'vcall(t_);')      # выпуск снаряда (слот +100): на PS2 два float в f12/f13, на ПК все 6 доводов подряд в стеке
    return f'static void b_{a:x}(void){{\n{body(a,e,call,vc,call)}}}\n'
seg=bytearray()
for a,b in SEG:
    z=bytearray(struct.pack(f'<{(b-a)//4}I',*W[(a-B)//4:(b-B)//4]))
    if a==0x5585a0:      # оси X, Y, Z, (1,1,1), (0,0,0), (-1,0,0): в образе ELF нули, их ставит пусковая функция 5644b0; без них босс крутится вокруг (0,0,0) и замирает на месте
        z[0:96]=struct.pack('<24f',1,0,0,0, 0,1,0,0, 0,0,1,0, 1,1,1,0, 0,0,0,0, -1,0,0,0)
    seg+=z
for a,b in BSS:
    z=bytearray(b-a)
    if a==0x593a10:
        for k in range(21): z[12*k:12*k+12]=struct.pack('<3I',*[w(0x464278+16*k+4*j) for j in range(3)])
    seg+=z
# указатели на функции в таблицах состояний – тоже корни
ptrs={v for v in struct.unpack(f'<{len(seg)//4}I',seg) if v in SFS and 0x326c00<=v<0x33f700}-set(F)-set().union(*[f[0] for f in F.values()])
print('функций по таблицам нет в наборе:',[hex(x) for x in ptrs])
code=[emit(a) for a in sorted(F)]
REFV={0x57b280:0x5ffea8}; NSL={}
def slotn(u,i):
    c=[PV[v][i] for v in (([0x5ffea8,0x600038,0x5fd6a8,0x5fff48]) if u==0x57b280 else [v for v,p in PV.items() if len(p)==19][:40])]
    q=collections.Counter(pcsig(b)[0] for b in c if pcsig(b)[0] is not None); return q.most_common(3), any(pcsig(b)[2]=='f' for b in c)
W_={}; vt=[]
for name,_,_,_,_,_,u in CLS:
    s=svtab(u); row=[]
    for i,a in enumerate(s):
        if i==0: row.append(f'0x{0x1000+OV[u]*16:x}u'); continue
        g=(M3.get(a) or res.get(a)) if a not in F else None
        if a in F:
            q,fl=slotn(u,i); W_.setdefault(a,set()).add((q[0][0],fl)); row.append(f'0x{a:x}u'); print(name,i,hex(a),'PS2',sorted(psig(a)[0]),'ПК',q,'дробный' if fl else '') if len(q)>1 or q[0][0]!=max([4]+list(psig(a)[0]))-4 else 0
        else: assert g,(name,i,hex(a)); row.append(f'0x{g:x}u')
    vt.append(row)
for a,s in W_.items():
    if len(s)>1: print('разные подписи',hex(a),s)
bl=sorted({b for p in PV.values() for b in p if pcsig(b)[2]=='b'})
o=['#include "boss_rt.h"\n',''.join(f'static void b_{a:x}(void);' for a in sorted(F)),'\n',f'static const u32 seg_[{len(seg)//4}]={{'+','.join(f'0x{x:x}' for x in struct.unpack(f'<{len(seg)//4}I',seg))+'};\n',f'static const u32 bool_[]={{'+','.join(hex(b) for b in bl)+'};\n']
o+=code
o.append('static const struct{u32 va;void(*f)(void);}own_[]={'+','.join(f'{{0x{a:x},b_{a:x}}}' for a in sorted(F))+'};\n')
for i,r in enumerate(vt): o.append(f'static const u32 vt{i}_[]={{{",".join(r)}}};\n')
o.append('static const struct{const char*n;u32 k,id,cnt,size,ctor,dtor;const u32*vt;u32 m;}cls_[]={'+','.join(f'{{"{n}",{k},{i},{c},{z},0x{ct:x},0x{svtab(u)[0]:x},vt{j}_,{len(vt[j])}}}' for j,(n,k,i,c,z,ct,u) in enumerate(CLS))+'};\n#define NCLS 5\n#include "boss_run.h"\n')
for a,s in sorted(W_.items()): n_,fl=next(iter(s)); o.append(f'void w_{a:x}(Ctx*c){{WRAP(c,{"desc_" if a==0x32e2d0 else "b_"+format(a,"x")},{n_},{int(fl)});}}\n')
for i in range(5): o.append(f'void d_{i}(Ctx*c){{boss_dtor(c,{i});}}void n_{i}(Ctx*c){{boss_new(c,{i});}}void m_{i}(Ctx*c){{boss_many(c,{i});}}\n')
GET=[0x3323a0,0x3323b0,0x332430,0x332510,0x332520,0x332530,0x332540,0x32e4f0]      # чтение свойств 100..107: программа ПК зовёт их сама
for g in GET: assert g in F; W_[g]={(1,False)}; o.append(f'void w_{g:x}(Ctx*c){{WRAP(c,b_{g:x},1,0);SEEN({100+GET.index(g)},c->r[0]);}}\n')
T2=[(a,f'w_{a:x}') for a in sorted(W_)]+[(0x1000+16*i+4*j,f'{x}_{i}') for i in range(5) for j,x in enumerate('dnm')]
Path_=__import__('pathlib').Path(OUT); Path_.parent.mkdir(exist_ok=True); Path_.write_text(''.join(o),'utf8'); (Path_.parent/'boss_table.txt').write_text(''.join(f'{a:x} {n}\n' for a,n in T2))
print('функций',len(F),'обёрток',len(W_),'данных',DSZ,'байт; без адреса:',warn)

__import__('json').dump({hex(k):hex(v) for k,v in ext.items()},open('build/boss/ext.json','w'))
