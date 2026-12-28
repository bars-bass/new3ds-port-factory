from clos2 import *
NOFN={0x33f590,0x33f5c0,0x33f5f0,0x33f650,0x33f660,0x33f6c0}
def defs(a):      # достигающие определения внутри функции: для каждого jalr найти, откуда регистр
    f=flow(a); S=f[0]; pred=collections.defaultdict(set); T=dict(f[3])
    for p in S:
        x=w(p); op=x>>26
        def e(q,t):
            if t in S: pred[t].add(q)
        if p-4 in S and (lambda y: y>>26 in BR or y>>26==0x11 and rs_(y)==8 or y>>26 in(2,3) or y>>26==0 and y&63 in(8,9))(w(p-4)) and p not in f[1]: 
            y=w(p-4); oy=y>>26; pp=p-4
            if oy in(3,) or oy==0 and y&63==9: e(p,p+4)
            elif oy==2: e(p,(y&0x3ffffff)<<2)
            elif oy==0: [e(p,t) for t in T.get(pp,[])]
            else:
                e(p,pp+4+(sx(y&0xffff)<<2)); 
                if not(oy==4 and rs_(y)==rt_(y)): e(p,p+4)
            continue
        e(p,p+4) 
        if op in(0x14,0x15,0x16,0x17) or op==0x11 and rs_(x)==8 and rt_(x) in(2,3) or op==1 and rt_(x) in(2,3): e(p,p+8)
    return f,pred
def reach(pred,p,r,lim=4000):      # множество команд, определивших r к моменту p
    out=set(); st=list(pred[p]); seen=set()
    while st:
        q=st.pop()
        if q in seen: continue
        seen.add(q)
        x=w(q); u=du(x)
        if r in u[1]: out.add(q); continue
        z=w(q-4) if q-4>=B else 0
        # вызов затирает временные
        st+=pred[q]
        if len(seen)>lim: break
    return out
def sites(a):
    f,pred=defs(a); o=[]
    for p in sorted(f[0]):
        x=w(p)
        if x>>26==0 and x&63==9:
            r=rs_(x); D=reach(pred,p,r); o.append((p,r,D))
    return f,pred,o
if __name__=='__main__':
    F,ext,who=closure2(); cnt=collections.Counter(); odd=[]
    for a in sorted(F):
        if a in NOFN: continue
        f,pred,o=sites(a)
        for p,r,D in o:
            for q in D:
                x=w(q); ok=False
                if x>>26==0x23:
                    b=rs_(x); D2=reach(pred,q,b)
                    ok=bool(D2) and all(w(z)>>26==0x23 and w(z)&0xffff==0 for z in D2)
                    if ok: cnt[(x&0xffff)]+=1; continue
                odd.append((hex(a),hex(p),hex(q),hex(x),[hex(z) for z in (D2 if x>>26==0x23 else [])]))
    print('виртуальных',sum(cnt.values()),{hex(k):v for k,v in sorted(cnt.items())}); print('прочие',len(odd)); 
    for q in odd: print(q)
