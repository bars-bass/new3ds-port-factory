# Замыкание: что переводим из программы PS2, что берём из программы ПК
import sys; sys.path.insert(0,__import__('os').path.dirname(__file__))
from ps2flow import *
LO,HI=0x326c00,0x33f500
H=pickle.load(open('build/boss/ps2_h.pkl','rb'))
def closure(pc_ok, extra=()):
    roots={x for x in W[(0x42a180-B)//4:] if LO<=x<HI and x%8==0}|{v for a,v,k in H if k=='a' and LO<=v<HI and v%8==0}|set(extra)
    todo=sorted(roots); F={}; ext=collections.Counter(); who=collections.defaultdict(set)
    while todo:
        a=todo.pop()
        if a in F: continue
        f=F[a]=flow(a)
        ptr=[v for q in f[0] for v in PTR.get(q,())]
        for t in [t for _,t in f[2]]+f[4]+ptr:
            if t in pc_ok: ext[t]+=1; who[t].add(a)
            elif t not in F: todo.append(t); who[t].add(a)
    return F,ext,who
PTR=collections.defaultdict(list)
for a,v,k in H:
    if k=='a' and B<=v<0x42a180 and v%8==0: PTR[a].append(v)
