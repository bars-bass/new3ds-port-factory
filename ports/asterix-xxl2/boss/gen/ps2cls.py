import sys; sys.path.insert(0,__import__('os').path.dirname(__file__))
from ps2 import *
import pickle
H=pickle.load(open('build/boss/ps2_h.pkl','rb'))
def sim(a,e):      # простое исполнение констант до jal 15f170
    r={0:0,28:'gp'}; sp={}; i=a
    while i<e+4:
        x=w(i); op=x>>26; rs=x>>21&31; rt=x>>16&31; im=x&0xffff; rd=x>>11&31; f=x&63
        if op==0xf: r[rt]=im<<16
        elif op in(9,0x19): r[rt]=(r[rs]+sx(im))&0xffffffff if isinstance(r.get(rs),int) else (r.get(rs),sx(im))
        elif op==0xd: r[rt]=(r.get(rs) or 0)|im if isinstance(r.get(rs),int) else None
        elif op==0 and f in(0x21,0x2d,0x25) and (x>>16&31)==0: r[rd]=r.get(rs)
        elif op in(0x3f,0x2b) and rs==29: sp[sx(im)]=r.get(rt)
        i+=4
    return r,sp
C=[]
for i,x in enumerate(W):
    if x==0x0c057c5c:
        a=B+4*i; b=a
        while w(b)!=0x03e00008 and b>a-0x80: b-=4
        r,sp=sim(b+8,a); C.append(dict(name=s(sp.get(0)) if isinstance(sp.get(0),int) else sp.get(0),id=r.get(5),a2=r.get(6),a3=r.get(7),f=[r.get(k) for k in(8,9,10,11)]))
if __name__=='__main__':
    print(len(C))
    for c in C:
        if len(sys.argv)<2 or re.search(sys.argv[1],str(c['name'])): print(c['name'],c['id'],c['a2'],c['a3'],[hex(v) if isinstance(v,int) else v for v in c['f']])
