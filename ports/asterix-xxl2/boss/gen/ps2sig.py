# Подписи функций: PS2 – живые на входе регистры, ПК – ret N, дробные места стека, вид ответа
from bossclose import *
def du(x):
    """(читает целые, пишет целые, читает дробные, пишет дробные) одной команды"""
    op=x>>26; rs=x>>21&31; rt=x>>16&31; rd=x>>11&31; sa=x>>6&31; f=x&63
    if op==0:
        if f in(8,): return {rs},set(),set(),set()
        if f==9: return {rs},{rd},set(),set()
        if f in(0x10,0x12): return set(),{rd},set(),set()
        if f in(0x11,0x13): return {rs},set(),set(),set()
        if f<4 or f>=0x38: return {rt},{rd},set(),set()
        return {rs,rt},{rd},set(),set()
    if op==1: return {rs},set(),set(),set()
    if op in(4,5,0x14,0x15): return {rs,rt},set(),set(),set()
    if op in(6,7,0x16,0x17): return {rs},set(),set(),set()
    if op in(2,3): return set(),set(),set(),set()
    if op==0xf: return set(),{rt},set(),set()
    if 8<=op<=0xe or op in(0x18,0x19): return {rs},{rt},set(),set()
    if op in(0x20,0x21,0x23,0x24,0x25,0x27,0x37,0x1e): return {rs},{rt},set(),set()
    if op in(0x22,0x26,0x1a,0x1b): return {rs,rt},{rt},set(),set()
    if op in(0x28,0x29,0x2b,0x3f,0x1f,0x2a,0x2e,0x2c,0x2d): return {rs,rt},set(),set(),set()
    if op==0x31: return {rs},set(),set(),{rt}
    if op==0x39: return {rs},set(),{rt},set()
    if op==0x1c: return {rs,rt},{rd},set(),set()
    if op==0x11:
        if rs==0: return set(),{rt},{rd},set()
        if rs==4: return {rt},set(),set(),{rd}
        if rs==8: return set(),set(),set(),set()
        if rs==0x14: return set(),set(),{rd},{sa}
        if f in(5,6,7,0x24): return set(),set(),{rd},{sa}
        if f==4: return set(),set(),{rt},{sa}
        if f in(0x30,0x32,0x34,0x36,0x18,0x19,0x1a,0x1e,0x1f): return set(),set(),{rd,rt},set()
        return set(),set(),{rd,rt},{sa}
    return set(),set(),set(),set()
AR=[4,5,6,7,8,9,10,11]; FA=[12,13,14,15,16,17,18,19]
def live(a,sig=None):
    f=flow(a); I={}; 
    for p in f[0]:
        x=w(p); op=x>>26; r=du(x); 
        I[p]=[set(r[0]),set(r[1]),set(r[2]),set(r[3])]
    def isb(x): op=x>>26; return op in BR or op==0x11 and (x>>21&31)==8 or op in(2,3) or op==0 and x&63 in(8,9)
    # шаг = команда; переход вместе со своим местом задержки
    succ={}; use={}; T=dict(f[3])
    for p in f[0]:
        x=w(p); op=x>>26
        if isb(x):
            y=w(p+4); a_,b_=du(x),du(y); u=set(a_[0]); k=set(a_[1]); uf=set(a_[2]); kf=set(a_[3])
            likely=op in(0x14,0x15,0x16,0x17) or op==1 and rt_(x) in(2,3,18,19) or op==0x11 and rt_(x) in(2,3)
            u|=b_[0]-k; uf|=b_[2]-kf
            if not likely: k|=b_[1]; kf|=b_[3]
            if op==3 or op==0 and x&63==9:      # вызов
                s_=sig((x&0x3ffffff)<<2) if op==3 and sig else None
                if s_: u|=s_[0]-k; uf|=s_[1]-kf
                k|={1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,24,25,31}; kf|=set(range(20)); S=[p+8]
            elif op==0: S=T.get(p,[]) 
            elif op==2:
                t=(x&0x3ffffff)<<2; S=[t] if t in f[0] else []
                if not S and sig: s_=sig(t); 
                if not S and sig and s_: u|=s_[0]-k; uf|=s_[1]-kf
            else: t=p+4+(sx(x&0xffff)<<2); S=[t] if op==4 and rs_(x)==rt_(x) else [t,p+8]
            use[p]=(u,k,uf,kf); succ[p]=S
        else: r=I[p]; use[p]=(r[0],r[1],r[2],r[3]); succ[p]=[p+4]
    L={p:(set(),set()) for p in use}; ch=1; O=sorted(use,reverse=True)
    while ch:
        ch=0
        for p in O:
            u,k,uf,kf=use[p]; o=set(); of=set()
            for t in succ[p]:
                if t in L: o|=L[t][0]; of|=L[t][1]
            n=(u|(o-k),uf|(of-kf))
            if n!=L[p]: L[p]=n; ch=1
    return L[a][0]&set(AR),L[a][1]&set(FA)
def rs_(x): return x>>21&31
def rt_(x): return x>>16&31
SIG={}
def psig(a,st=()):
    if a in SIG: return SIG[a]
    if a in st or not 0x100000<=a<0x42a180: return (set(),set())
    r=live(a,lambda t:psig(t,st+(a,)))
    if not st: SIG[a]=r
    elif len(st)<30: SIG[a]=r
    return r
# ---- ПК
def ptail(a):      # короткие переходники jmp
    q=pdis_(a)
    return q
def pdis_(a):
    e=pend(a); return list(mx.disasm(pm[a-pb:e-pb],a))
_ps={}
def pcsig(a,dep=0):
    """(N слов стека или None, дробные места, вид ответа 'f'/'b'/'i', cdecl?)"""
    if a in _ps: return _ps[a]
    if dep>6: return (None,set(),'?')
    N=None; fl=set(); rd=set(); esp=0; ret='?'; last='i'; q=pdis_(a); ebp=None; ecx=False
    dep_at={a:0}; st=0; fst=0; tail=None; w8=set(); wrote=set()
    for i in q:
        st=dep_at.get(i.address,st); m_,o_=i.mnemonic,i.op_str
        if 'ecx' in o_ or 'cl' in o_.replace('cle',''):
            if 'ecx' not in wrote:
                if m_=='mov' and o_.startswith('ecx,'): wrote.add('ecx')
                elif m_=='xor' and o_=='ecx, ecx': wrote.add('ecx')
                elif m_!='push': ecx=True; wrote.add('ecx')
        g=re.search(r'\[esp(?: \+ (0x[0-9a-f]+|\d+))?\]',o_)
        if g and st is not None:
            k=int(g[1],0) if g[1] else 0; k=(k-st)
            if k>=4 and k%4==0 and k<0x40:
                k=k//4-1; rd.add(k)
                if m_[0]=='f' and 'dword' in o_ and not m_ in('fild','fist','fistp'): fl.add(k)
        if m_=='push': st+=4
        elif m_=='pop': st-=4
        elif m_=='sub' and re.match(r'esp, (0x)?[0-9a-f]+$',o_): st+=int(o_[5:],0)
        elif m_=='add' and re.match(r'esp, (0x)?[0-9a-f]+$',o_): st-=int(o_[5:],0)
        elif m_=='call':
            t=int(o_,16) if o_.startswith('0x') else None
            if t and t in PCS:
                s_=pcsig(t,dep+1); st-=4*(s_[0] or 0); last=s_[2]
            elif t is None: st=None if 0 else st; last='v'; 
        elif m_ in('ret',):
            n=int(o_,0)//4 if o_ else 0; N=max(N or 0,n); ret=last if ret in('?','i','v') or last=='f' else ret
        elif m_[0]=='j':
            if o_.startswith('0x'):
                t=int(o_,16)
                if t in PCS and not a<=t<pend(a) and m_=='jmp': tail=t
                else: dep_at.setdefault(t,st)
        if m_[0]=='f' and m_ not in('fnstsw',) : last='f' if not(m_.startswith('fstp') or m_.startswith('fcom')) else last if last!='f' else 'i'
        if m_ in('mov','xor','movzx','movsx','add','lea','sub','and','or','neg','sbb','inc','dec') or m_.startswith('set'):
            d_=o_.split(',')[0]
            if d_=='eax': last='i'
            elif d_=='al': last='b'
    if tail and N is None: r=pcsig(tail,dep+1); _ps[a]=r; return r
    if tail: 
        r=pcsig(tail,dep+1)
        if not N: N=r[0]
    _ps[a]=(N,fl,ret,rd,ecx); return _ps[a]
