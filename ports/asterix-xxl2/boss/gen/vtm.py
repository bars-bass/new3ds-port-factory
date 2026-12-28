# пара таблиц функций PS2 -> ПК по общим местам и похожести остальных
from best import *
from clos2 import MAN
pcfs=set(PCF)
IM={b:(set(k for k,_ in opsp(b)),len([i for i in pdis_(b) if i.mnemonic!='nop'])) for b in PCF if b<0x5ec000}
def svtab(u):
    r=[]; 
    while 0x100000<=w(u+8+4*len(r))<0x42a180: r.append(w(u+8+4*len(r)))
    return r
# все ссылки на таблицы в коде ПК: mov [reg], imm
VP=set()
for b in PCF:
    if b<0x5ec000:
        for i in pdis_(b):
            g=re.fullmatch(r'dword ptr \[e..(?: \+ 0x[0-9a-f]+)?\], (0x[56][0-9a-f]{5})',i.op_str)
            if g and i.mnemonic=='mov':
                v=int(g[1],16)
                if v%4==0 and v+4<pb+len(pm) and pw(v) in pcfs: VP.add(v)
def pvtab(v):
    r=[]
    while pw(v+4*len(r)) in pcfs and (not r or v+4*len(r) not in VP): r.append(pw(v+4*len(r)))
    return r
PV={v:pvtab(v) for v in VP}
def fsim(a,b):
    x=set(k for k,_ in ops2(a)); y,l=IM.get(b,(set(),0)); m_=len(flow(a)[0]); z=min(l,m_)/max(l,m_,1)
    j=len(x&y)/len(x|y) if x|y else .7
    return j*.7+z*.3
def match(u):
    s=svtab(u); r=[]
    for v,p in PV.items():
        if len(p)!=len(s): continue
        ok=bad=0; q=0; n=0
        for a,b in zip(s,p):
            g=MAN.get(a) or (res.get(a) if a<0x103000 or a in(0x1346a0,0x134710,0x134740,0x153af0,0x153c90,0x1c9510,0x193f20,0x157b60,0x157b70) else None)
            if g: ok+=g==b; bad+=g!=b
            else: q+=fsim(a,b); n+=1
        r.append((round((q+ok*.5-bad)/(n+ok*.5+.01),3),ok,bad,hex(v)))
    r.sort(reverse=True); return len(s),r[:4]
if __name__=='__main__':
    print(len(PV))
    for u in (0x56d980,0x56d9e0,0x56e7c0,0x56eb80,0x56f6c0,0x5721a0,0x572410,0x572d80,0x572ed0,0x572f30,0x572ff0,0x573050,0x574650,0x5746b0,0x574b90,0x574cc0,0x5775c0,0x57b330,0x57b3c0,0x57b420,0x57b480,0x57b500,0x57b610,0x57b280): print(hex(u),*match(u))
