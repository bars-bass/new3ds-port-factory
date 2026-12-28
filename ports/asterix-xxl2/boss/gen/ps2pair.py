# Пары функций PS2 -> ПК: классы -> таблицы функций -> порядок вызовов
import sys; sys.path.insert(0,__import__('os').path.dirname(__file__))
from ps2map import *
import collections
PCF=sorted({int(x,16) for x in re.findall(r'\bf_([0-9a-f]{8})\b',open('build/xxl2/table.c').read())}); PCS=set(PCF)
jal={(x&0x3ffffff)<<2 for x in W if x>>26==3}; TE=0x4fffff
def pend(a): j=bisect.bisect_right(PCF,a); return PCF[j] if j<len(PCF) else a+0x400
SF=sorted({j for j in jal if B<=j<0x42a180 and j%8==0}|{v for c in C for v in c['f'] if isinstance(v,int)}|{x for x in W[(0x42a180-B)//4:] if B<x<0x42a180 and x%8==0})
def send_(a): j=bisect.bisect_right(SF,a); return SF[j] if j<len(SF) else a+0x400
_pc={}
def pcalls(a):
    if a not in _pc:
        o=[]
        for i in mx.disasm(pm[a-pb:pend(a)-pb],a):
            if i.mnemonic=='call' and i.op_str.startswith('0x'): o.append(int(i.op_str,16))
            elif i.mnemonic=='jmp' and i.op_str.startswith('0x') and int(i.op_str,16) in PCS and not a<=int(i.op_str,16)<pend(a): o.append(int(i.op_str,16))
        _pc[a]=o
    return _pc[a]
def scalls(a):
    o=[]; e=send_(a)
    for i in range((a-B)//4,(e-B)//4):
        x=W[i]
        if x>>26==3: o.append((x&0x3ffffff)<<2)
        elif x>>26==2 and not a<=((x&0x3ffffff)<<2)<e: o.append((x&0x3ffffff)<<2)
    return o
def svt(ct):      # последняя таблица, которую пишет конструктор в 0(this)
    r={}; v=None; this={4}
    for i in range((ct-B)//4,(send_(ct)-B)//4):
        x=W[i]; op=x>>26; rs=x>>21&31; rt=x>>16&31; im=x&0xffff; rd=x>>11&31
        if op==0xf: r[rt]=im<<16
        elif op==9: 
            if rs in r: r[rt]=(r[rs]+sx(im))&0xffffffff
        elif op==0 and x&63 in(0x2d,0x21,0x25) and rt==0 and rs in this: this.add(rd)
        elif op==0x2b and rs in this and im==0 and rt in r and 0x560000<r[rt]<0x590000: v=r[rt]
    return v
def pvt(ct,n=0x600):
    v=None
    for i in mx.disasm(pm[ct-pb:pend(ct)-pb],ct):
        g=re.fullmatch(r'dword ptr \[e(si|di|cx|ax|bx|bp|dx)\], (0x[0-9a-f]+)',i.op_str)
        if i.mnemonic=='mov' and g and pb+0x1e0000<int(g[2],16)<pb+0x280000: v=int(g[2],16)
    return v
pair={}; votes=collections.defaultdict(collections.Counter)
def add(a,b,why,wt=1):
    if B<=a<0x57d680 and b in PCS: votes[a][b]+=wt
def build():
    P=pc_classes(); S={(c['id'],c['a2']):c for c in C if isinstance(c['name'],str)}; vts=[]
    for k in set(P)&set(S):
        fp,fs=P[k]['f'],S[k]['f']
        for x,y in zip(fs,fp):
            if isinstance(x,int): add(x,y,'фабрика',5)
        if not isinstance(fs[0],int): continue
        a,b=scalls(fs[0]),pcalls(fp[0])
        cs=[z for z in a if z!=0x100970]; cp=[z for z in b if z not in(pcalls(P[(2,0xda)]['f'][0])[0],)]
        if cs and cp:
            add(cs[-1],cp[-1],'конструктор',5); u,v=svt(cs[-1]),pvt(cp[-1])
            if u and v: vts.append((P[k]['name'],u,v))
    return P,S,vts
import difflib
def solve(rounds=12,verbose=1):
    P,S,vts=build()
    for n,u,v in vts:
        for i in range(260):
            if u+4*(i+2)>=B+len(m) or v+4*i>=pb+len(pm)-4: break
            x,y=w(u+4*(i+2)),pw(v+4*i)
            if y not in PCS or not B<=x<0x540000 or x%4: break
            add(x,y,n,3)
    res={}; done=set()
    for r in range(rounds):
        new={}
        for a,c in votes.items():
            q=c.most_common(2)
            if len(q)==1 or q[0][1]>q[1][1]*1.5: new[a]=q[0][0]
        res=new; ch=0
        for a,b in list(res.items()):
            if (a,b) in done: continue
            done.add((a,b)); ch+=1; u,v=scalls(a),pcalls(b)
            if not u or not v: continue
            if len(u)==len(v): 
                for x,y in zip(u,v): add(x,y,'порядок',2 if len(u)>1 else 1)
            else:       # выравнивание по уже известным
                t=[res.get(x,-x) for x in u]; sm=difflib.SequenceMatcher(None,t,v,False); last=(0,0)
                for i,j,k in sm.get_matching_blocks():
                    if i-last[0]==j-last[1]>0:
                        for q in range(i-last[0]): add(u[last[0]+q],v[last[1]+q],'между',1)
                    last=(i+k,j+k)
        if verbose: print('круг',r,'пар',len(res),'новых',ch)
        if not ch: break
    return res,P,S,vts
