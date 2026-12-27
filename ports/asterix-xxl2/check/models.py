# проверка всех моделей собранных уровней: размеры, номера вершин, номера материалов, полосы 0x50e
import sys; from pathlib import Path
import struct, numpy as np; from collections import Counter; U_=struct.unpack_from
def geos(d):
    q=0; tag=struct.pack('<I',0x1c020037)
    for t in (0x1c020037,0x1c020055):
        tag=struct.pack('<I',t); q=0
        while (i:=d.find(tag,q))>=0:
            q=i+4; p=i-8
            if d[p:p+4]==b'\x0f\0\0\0' and d[i+4:i+8]==b'\1\0\0\0': yield p
def check(d,p):
    n=U_('<I',d,p+4)[0]; s=p+24; sn=U_('<I',d,p+16)[0]; fl,nt,nv,nm=U_('<4I',d,s); q=s+16; er=[]
    if fl&0x1000000: return ['родная'],fl,nt,nv
    ts=fl>>16&255 or (2 if fl&0x80 else 1 if fl&4 else 0)
    if fl&8: q+=4*nv
    q+=8*nv*ts; t=np.frombuffer(d,'<u2',4*nt,q).reshape(-1,4); q+=8*nt
    if nt and max(t[:,0].max(),t[:,1].max(),t[:,3].max())>=nv: er.append('вершина')
    for _ in range(nm):
        a,b=U_('<2I',d,q+16); q+=24+12*nv*(bool(a)+bool(b))
    if nm and bool(b)!=bool(fl&0x10): er.append('нормали не по признаку')
    if q-s!=sn: er.append(f'размер {sn} вместо {q-s}')
    ml=s+sn; assert U_('<I',d,ml)[0]==8; k=U_('<I',d,ml+24)[0]
    if nt and t[:,2].max()>=k: er.append('материал')
    x=ml+12+U_('<I',d,ml+4)[0]; e=x+12+U_('<I',d,x+4)[0]; x+=12
    if e!=p+12+n: er.append('конец')
    while x<e:
        ty,sz=U_('<2I',d,x)
        if ty==0x50e:
            f,ns,tot=U_('<3I',d,x+12); y=x+24; c=0
            for _ in range(ns):
                m,mi=U_('<2I',d,y); y+=8; ix=np.frombuffer(d,'<u4',m,y); y+=4*m; c+=m
                if m and ix.max()>=nv: er.append('0x50e вершина')
                if mi>=k: er.append('0x50e материал')
            if c!=tot or y!=x+12+sz: er.append(f'0x50e размер {y-x-12} {sz} {c} {tot}')
        x+=12+sz
    return er,fl,nt,nv
if __name__=='__main__':
    for f in sorted(Path('gamedata/asterix-xxl2-full').glob('LVL*/*.KWN'))+sorted(Path('gamedata/asterix-xxl2-demo').glob('LVL001/*.KWN')):
        d=f.read_bytes(); C=Counter(); ex={}; big=0
        for p in geos(d):
            er,fl,nt,nv=check(d,p); C['моделей']+=1; big=max(big,nv)
            for z in er: C[z.split()[0] if 'размер' in z else z]+=1; ex.setdefault(z.split()[0],(hex(p),z,hex(fl),nt,nv))
            if nv==0 or nt==0: C['пустая']+=1
        if len(C)>1: print(f.parent.name,f.name,dict(C),big,list(ex.values())[:3])
