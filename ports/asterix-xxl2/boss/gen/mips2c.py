# mips2c: функция PS2 (R5900) -> C. Регистры: g[32] (u64 lo, hi), f[32], ac, hi/lo; память – M + адрес.
from ps2ok import *
RN=R
def g(r): return '0' if r==0 else f'G({RN[r]})'
def gs(r): return '0' if r==0 else f'(s32)G({RN[r]})'
def setw(r,e): return '' if r==0 else f'G({RN[r]})=X({e});'      # 32 бита со знаком -> 64
def setd(r,e): return '' if r==0 else f'G({RN[r]})={e};'
DATA=lambda v:None
class Ctx: pass
def ins(p,x,env):
    op=x>>26; rs=x>>21&31; rt=x>>16&31; rd=x>>11&31; sa=x>>6&31; f=x&63; im=x&0xffff; si=sx(im)
    if x==0: return ''
    k=env.const.get(p)
    if op==0:
        if f==0: return setw(rd,f'(u32){g(rt)}<<{sa}')
        if f==2: return setw(rd,f'(u32){g(rt)}>>{sa}')
        if f==3: return setw(rd,f'{gs(rt)}>>{sa}')
        if f==4: return setw(rd,f'(u32){g(rt)}<<({g(rs)}&31)')
        if f==6: return setw(rd,f'(u32){g(rt)}>>({g(rs)}&31)')
        if f==7: return setw(rd,f'{gs(rt)}>>({g(rs)}&31)')
        if f==0xa: return f'if(!{g(rt)}){{{setd(rd,g(rs))}}}'
        if f==0xb: return f'if({g(rt)}){{{setd(rd,g(rs))}}}'
        if f==0x10: return setd(rd,'c_hi')
        if f==0x12: return setd(rd,'c_lo')
        if f==0x11: return f'c_hi={g(rs)};'
        if f==0x13: return f'c_lo={g(rs)};'
        if f==0x18: return f'{{s64 t=(s64){gs(rs)}*{gs(rt)};c_lo=X(t);c_hi=X(t>>32);{setd(rd,"c_lo")}}}'
        if f==0x19: return f'{{u64 t=(u64)(u32){g(rs)}*(u32){g(rt)};c_lo=X(t);c_hi=X(t>>32);{setd(rd,"c_lo")}}}'
        if f==0x1a: return f'{{s32 a={gs(rs)},b={gs(rt)};if(b){{c_lo=X(a/b);c_hi=X(a%b);}}}}'
        if f==0x1b: return f'{{u32 a={g(rs)},b={g(rt)};if(b){{c_lo=X(a/b);c_hi=X(a%b);}}}}'
        if f in(0x20,0x21): return setw(rd,f'(u32){g(rs)}+(u32){g(rt)}')
        if f in(0x22,0x23): return setw(rd,f'(u32){g(rs)}-(u32){g(rt)}')
        if f in(0x2c,0x2d): return setd(rd,g(rs) if rt==0 else f'{g(rs)}+{g(rt)}')
        if f in(0x2e,0x2f): return setd(rd,f'{g(rs)}-{g(rt)}')
        if f==0x24: return setd(rd,f'{g(rs)}&{g(rt)}')
        if f==0x25: return setd(rd,g(rs) if rt==0 else f'{g(rs)}|{g(rt)}')
        if f==0x26: return setd(rd,f'{g(rs)}^{g(rt)}')
        if f==0x27: return setd(rd,f'~({g(rs)}|{g(rt)})')
        if f==0x2a: return setd(rd,f'(s64){g(rs)}<(s64){g(rt)}')
        if f==0x2b: return setd(rd,f'(u64){g(rs)}<(u64){g(rt)}')
        if f==0x38: return setd(rd,f'(u64){g(rt)}<<{sa}')
        if f==0x3a: return setd(rd,f'(u64){g(rt)}>>{sa}')
        if f==0x3b: return setd(rd,f'(u64)((s64){g(rt)}>>{sa})')
        if f==0x3c: return setd(rd,f'(u64){g(rt)}<<{sa+32}')
        if f==0x3e: return setd(rd,f'(u64){g(rt)}>>{sa+32}')
        if f==0x3f: return setd(rd,f'(u64)((s64){g(rt)}>>{sa+32})')
        if f==0x0d: return 'BRK();'
        if f==0x0f: return ''
        raise Exception(f'{p:x} спец {f:x}')
    if op==0xf:
        return setw(rt,f'0x{im<<16:x}u') 
    if op in(8,9): 
        if k is not None: return setw(rt,k)
        return setw(rt,f'(u32){g(rs)}+{si}' if rs else str(si))
    if op in(0x18,0x19): 
        if k is not None: return setw(rt,k)
        return setd(rt,f'{g(rs)}+(s64){si}' if rs else f'(u64)(s64){si}')
    if op==0xa: return setd(rt,f'(s64){g(rs)}<{si}')
    if op==0xb: return setd(rt,f'(u64){g(rs)}<(u64)(s64){si}')
    if op==0xc: return setd(rt,f'{g(rs)}&0x{im:x}u')
    if op==0xd: 
        if k is not None: return setw(rt,k)
        return setd(rt,f'{g(rs)}|0x{im:x}u')
    if op==0xe: return setd(rt,f'{g(rs)}^0x{im:x}u')
    ad=env.addr(p,rs,si) if op in(0x20,0x21,0x23,0x24,0x25,0x27,0x37,0x1e,0x28,0x29,0x2b,0x3f,0x1f,0x31,0x39) else None
    if op==0x20: return setw(rt,f'(s8)R8({ad})')
    if op==0x21: return setw(rt,f'(s16)R16({ad})')
    if op==0x23: return setw(rt,f'R32({ad})')
    if op==0x24: return setd(rt,f'R8({ad})')
    if op==0x25: return setd(rt,f'R16({ad})')
    if op==0x27: return setd(rt,f'R32({ad})')
    if op==0x37: return setd(rt,f'RD({ad})')
    if op==0x1e: return f'LQ({rt},{ad});'
    if op==0x28: return f'R8({ad})={g(rt)};'
    if op==0x29: return f'R16({ad})={g(rt)};'
    if op==0x2b: return f'R32({ad})={g(rt)};'
    if op==0x3f: return f'WD({ad},{g(rt)});'
    if op==0x1f: return f'SQ({rt},{ad});'
    if op==0x31: return f'F({rt})=RF({ad});'
    if op==0x39: return f'WF({ad},F({rt}));'
    if op in(0x22,0x26,0x2a,0x2e,0x1a,0x1b,0x2c,0x2d):      # невыровненные: lwl/lwr swl/swr ldl/ldr sdl/sdr – всегда парами
        nm={0x22:'LWL',0x26:'LWR',0x2a:'SWL',0x2e:'SWR',0x1a:'LDL',0x1b:'LDR',0x2c:'SDL',0x2d:'SDR'}[op]
        return f'{nm}({rt},{env.addr(p,rs,si)});'
    if op==0x33: return ''
    if op==0x11:
        ft,fs,fd=rt,rd,sa
        if rs==0: return setw(rt,f'FI({fs})')
        if rs==4: return f'SFI({fs},(u32){g(rt)});'
        if rs==0x14 and f==0x20: return f'F({fd})=(float)(s32)FI({fs});'
        if rs==0x10:
            a,b=f'F({fs})',f'F({ft})'; d=f'F({fd})='
            q={0:f'{d}{a}+{b};',1:f'{d}{a}-{b};',2:f'{d}{a}*{b};',3:f'{d}FDIV({a},{b});',4:f'{d}FSQ({b});',5:f'{d}__builtin_fabsf({a});',6:f'{d}{a};',7:f'{d}-{a};',
               0x16:f'{d}FDIV({a},FSQ({b}));',0x18:f'c_ac={a}+{b};',0x19:f'c_ac={a}-{b};',0x1a:f'c_ac={a}*{b};',0x1c:f'{d}c_ac+{a}*{b};',0x1d:f'{d}c_ac-{a}*{b};',0x1e:f'c_ac+={a}*{b};',0x1f:f'c_ac-={a}*{b};',
               0x24:f'SFI({fd},FTOI({a}));',0x28:f'{d}{a}>{b}?{a}:{b};',0x29:f'{d}{a}<{b}?{a}:{b};',0x30:'c_c=0;',0x32:f'c_c={a}=={b};',0x34:f'c_c={a}<{b};',0x36:f'c_c={a}<={b};'}
            if f in q: return q[f]
        raise Exception(f'{p:x} FPU {rs:x} {f:x}')
    if op==0x1c:
        if f==0x18: return f'{{s64 t=(s64){gs(rs)}*{gs(rt)};{setd(rd,"X(t)")}}}'       # mult1
        if f==0x1a: return f'{{s32 a={gs(rs)},b={gs(rt)};if(b){{c_lo1=X(a/b);c_hi1=X(a%b);}}}}'
        if f==0x1b: return f'{{u32 a={g(rs)},b={g(rt)};if(b){{c_lo1=X(a/b);c_hi1=X(a%b);}}}}'
        if f==0x12: return setd(rd,'c_lo1')
        if f==0x10: return setd(rd,'c_hi1')
        if f==0: return f'{{s64 t=(s64){gs(rs)}*{gs(rt)}+(s64)((u64)(u32)c_hi<<32|(u32)c_lo);c_lo=X(t);c_hi=X(t>>32);{setd(rd,"c_lo")}}}'
        raise Exception(f'{p:x} MMI {f:x} {sa:x}')
    raise Exception(f'{p:x} команда {op:x}')
def cond(x):
    op=x>>26; rs=rs_(x); rt=rt_(x)
    if op in(4,0x14): return f'{g(rs)}=={g(rt)}' if rs!=rt else '1'
    if op in(5,0x15): return f'{g(rs)}!={g(rt)}'
    if op in(6,0x16): return f'(s64){g(rs)}<=0'
    if op in(7,0x17): return f'(s64){g(rs)}>0'
    if op==1: return f'(s64){g(rs)}<0' if rt&1==0 else f'(s64){g(rs)}>=0'
    if op==0x11: return 'c_c' if rt&1 else '!c_c'
def lik(x): op=x>>26; return op in(0x14,0x15,0x16,0x17) or op==1 and rt_(x) in(2,3) or op==0x11 and rt_(x) in(2,3)
class Env:
    def __init__(s,a): s.a=a; s.const={}; s.vt={}
    def addr(s,p,rs,si):
        if p in s.vt: return s.vt[p]
        return f'(u32){g(rs)}+{si}' if rs else f'{si}'
def body(a,env,call,callr,tailc):
    """текст функции; call(p,цель) -> текст вызова"""
    f=flow(a); ps=sorted(f[0]); lab=f[1]|{t for _,T in f[3] for t in T}; T=dict(f[3]); o=[]; S=set(ps); slot=set()
    for p in ps:
        x=w(p); op=x>>26
        if op in BR or op==0x11 and rs_(x)==8 or op in(2,3) or op==0 and x&63 in(8,9): slot.add(p+4)
    prev=None; tg=set()
    def goto(t): tg.add(t); return f'goto L{t:x};'
    L=[]
    for p in ps:
        if p in slot and p not in lab: continue
        x=w(p); op=x>>26; d=(lambda: ins(p+4,w(p+4),env)); cur=p
        if op in BR or op==0x11 and rs_(x)==8:
            t=p+4+(sx(x&0xffff)<<2); c=cond(x)
            if lik(x): tx=f'if({c}){{{d()}{goto(t)}}}'
            elif c=='1': tx=f'{d()}{goto(t)}'
            else: tx=f'{{int q={c};{d()}if(q){goto(t)}}}'
            nx=None if c=='1' else p+8
        elif op==3: tx=d()+call(p,(x&0x3ffffff)<<2); nx=p+8
        elif op==0 and x&63==9: tx=f'{{u32 t_={g(rs_(x))};{d()}{callr(p,x)}}}'; nx=p+8
        elif op==2:
            t=(x&0x3ffffff)<<2
            if t in S: tx=d()+goto(t)
            else: tx=d()+tailc(p,t)+'return;'
            nx=None
        elif op==0 and x&63==8:
            if rs_(x)==31: tx=d()+'return;'
            elif T.get(p): 
                k=T[p]; base,n=env.jt(p); tx=f'{{u32 t_={g(rs_(x))};{d()}switch(t_){{'+''.join(f'case 0x{v:x}u:{goto(v)}' for v in sorted(set(k)))+f'default:BADJ(0x{p:x}u,t_);}}}}'
            else: tx=d()+f'{{u32 t_={g(rs_(x))};{callr(p,x)}}}return;'
            nx=None
        else: tx=ins(p,x,env); nx=p+4
        L.append([p,tx,nx])
    P_=[q[0] for q in L]
    for i,q in enumerate(L):
        if q[2] is not None and (i+1>=len(L) or L[i+1][0]!=q[2]): q[1]+=goto(q[2])
    return ''.join((f'L{p:x}:;' if p in tg else '')+tx+'\n' for p,tx,_ in L if tx or p in tg)
if __name__=='__main__':
    for q in sys.argv[1:]:
        a=int(q,16); e=Env(a); e.jt=lambda p:(0,0); n=lambda t: f'[ПК {good_(t):x}]' if good_(t) else f'p_{t:x}'
        from clos2 import good as good_
        print(f'== {a:x} {[RN[i] for i in sorted(psig(a)[0])]} f{sorted(psig(a)[1])}'); print(body(a,e,lambda p,t:f' {n(t)}();',lambda p,x:' (*t_)();',lambda p,t:f' {n(t)}();').replace('G(','(').replace('(s32)','').replace('(u32)',''))
