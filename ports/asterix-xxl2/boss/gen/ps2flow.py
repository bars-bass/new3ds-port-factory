import sys; sys.path.insert(0,__import__('os').path.dirname(__file__))
from ps2pair import *
import pickle
res,vt_=pickle.load(open('build/boss/ps2_pairs.pkl','rb'))
BR={4,5,6,7,0x14,0x15,0x16,0x17,1}
def flow(a):
    """все команды функции с адреса a: (адреса, цели переходов, вызовы, jr через таблицу)"""
    seen=set(); st=[a]; lab={a}; call=[]; tab=[]; tail=[]
    while st:
        p=st.pop()
        while p not in seen:
            seen.add(p); x=w(p); op=x>>26
            if op in BR or op==0x11 and (x>>21&31)==8:
                t=p+4+(sx(x&0xffff)<<2); lab|={t,p+8}; seen.add(p+4); st.append(t)
                if op==4 and (x>>16&31)==(x>>21&31): break          # b
                p+=8; continue
            if op==2: t=(x&0x3ffffff)<<2; seen.add(p+4); 
            if op==2:
                if abs(t-a)<0x2000 and t not in SFS: lab.add(t); st.append(t)
                else: tail.append(t)
                break
            if op==3: call.append((p,(x&0x3ffffff)<<2))
            if op==0 and x&63==8:
                seen.add(p+4)
                if x>>21&31==31: break
                T=jtab(p); tab.append((p,T)); lab|=set(T); st+=T; break
            if x==0x0000000d: break
            p+=4
    return seen,lab,call,tab,tail
def jtab(p):
    r=[]; base=None
    for q in range(p-4,p-80,-4):
        x=w(q)
        if x>>26==9 and (0x42a180<=(v:=lo_at(q))<0x59c700): base=v; break
    n=None
    for q in range(p-4,p-100,-4):
        x=w(q)
        if x>>26==0xb: n=x&0xffff; break
    if base is None or n is None: return []
    return [w(base+4*i) for i in range(n)]
def lo_at(q):
    x=w(q); rs=x>>21&31
    for z in range(q-4,q-60,-4):
        y=w(z)
        if y>>26==0xf and (y>>16&31)==rs: return ((y&0xffff)<<16)+sx(x&0xffff)
    return 0
SFS=set(SF)
