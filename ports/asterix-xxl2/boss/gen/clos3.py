# Окончательное замыкание: корни – только 5 классов босса; пары из таблиц функций
from vtm import *
import clos2
VMAP={0x572ed0:0x5fc210,0x572f30:0x5fc318,0x572ff0:0x5fc1b8,0x574650:0x5fbfc0,0x574b90:0x5fc3c8,0x574cc0:0x5fa598,0x57b3c0:0x5fe428,0x5746b0:0x5fdfe8,0x57b330:0x6002b0,0x57b480:0x5ffe38,0x57b500:0x600038,0x57b610:0x5ffea8,0x57b420:0x601738,0x5775c0:0x600928}
OWN=[0x57b160,0x57b1c0,0x57b220,0x57b280,0x57b5b0]
M3=clos2.MAN
M3.update({0x177380:0x46fb50,0x1764d0:0x46f490,0x178c00:0x470e50,0x1319e0:0x42a3d0,0x131ba0:0x42a510,0x131910:0x42a340,0x1318d0:0x42a300,0x41e518:0x5455a0,0x1c8360:0x498d60,0x24d2b0:0x4b9640,0x24d320:0x4b9680,0x24d330:0x4b9690,0x29e280:0x4cb940,0x29d5b0:0x4caf90,0x1c9420:0x404970,0x1c9440:0x406050,0x1d72b0:0x4060d0})
SLOT={}
for u,v in VMAP.items():
    for a,b in zip(svtab(u),PV[v]):
        if a not in SLOT: SLOT[a]=b
def closure3(roots):
    todo=list(roots); F={}; ext={}; who=collections.defaultdict(set)
    while todo:
        a=todo.pop()
        if a in F or a in ext: continue
        f=F[a]=flow(a); ptr=[v for q in f[0] for v in PTR.get(q,())]
        for t in [t for _,t in f[2]]+f[4]+ptr:
            who[t].add(a)
            if t in F or t in ext: continue
            g=M3.get(t) or (SLOT.get(t) if t not in OWNS else None) or clos2.good(t)
            if g: ext[t]=g
            else: todo.append(t)
    return F,ext,who
OWNS={s for u in OWN for s in svtab(u)}
FAC=[0x32a550,0x32a580,0x32a5b0,0x330000]
# функции, на которые смотрят таблицы указателей (состояния) босса
PMF=[w(v+8) for v in range(0x4643c8,0x464440,16) ]+[w(0x464440),w(0x464450),w(0x464460),w(0x464470)]
JT=[]
def roots(): return [s for s in OWNS if LO<=s<HI+0x200]+[p for p in PMF if LO<=p<HI]
if __name__=='__main__':
    print([hex(x) for x in PMF]); R=roots(); F,ext,who=closure3(R)
    print('корней',len(R),'переводим',len(F),'команд',sum(len(f[0]) for f in F.values()),'из ПК',len(ext))
    print('вне босса:'); 
    for a in sorted(F):
        if not(0x326c00<=a<0x33b390 or 0x33f2e0<=a<0x33f590): print(hex(a),len(F[a][0]),[hex(z) for z in sorted(who[a])[:5]],hex(res.get(a,0)))
