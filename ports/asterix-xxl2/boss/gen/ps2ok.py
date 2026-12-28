# Насколько пара похожа: обращения к полям (смещение, чтение/запись) по порядку + дробные и целые константы + число аргументов
from ps2sig import *
import difflib
SZ={0x20:1,0x24:1,0x28:1,0x21:2,0x25:2,0x29:2,0x23:4,0x2b:4,0x31:4,0x39:4}
def ops2(a):
    o=[]; 
    for p in sorted(flow(a)[0]):
        x=w(p); op=x>>26
        if op in SZ and rs_(x) not in(29,28): o.append((sx(x&0xffff),'w' if op in(0x28,0x29,0x2b,0x39) else 'r'))
    return o
def opsp(a):
    o=[]
    for i in pdis_(a):
        if i.mnemonic in('lea','nop','call','jmp') : continue
        for g in re.finditer(r'\[(e[a-ds][xi]|ebp)(?: \+ (e..)(?:\*\d)?)?(?: ([+-]) (0x[0-9a-f]+|\d+))?\]',i.op_str):
            k=int(g[4],0) if g[4] else 0; k=-k if g[3]=='-' else k
            if k>0x100000: continue
            wr=i.op_str.startswith(('dword','byte','word')) and (i.mnemonic in('mov','fstp','fst','and','or') )
            o.append((k,'w' if wr else 'r'))
    return o
def sim(a,b):
    x,y=ops2(a),opsp(b); 
    sx_,sy_=set(k for k,_ in x),set(k for k,_ in y)
    j=len(sx_&sy_)/max(1,len(sx_|sy_)); return j,len(sx_),len(sy_)
def sigok(a,b):
    i,f=psig(a); s_=pcsig(b); n=s_[0]
    if n is None: return False
    k=len(i)+len(f)
    if len(s_)>3 and n==0 and s_[3]: return max(s_[3])+1==k and not s_[4]
    return k-1==n or k==0 and n<=0
if __name__=='__main__':
    F,ext,who=closure(set(res)); hist=collections.Counter()
    for a in sorted(ext):
        b=res[a]; j,n,m_=sim(a,b); g=sigok(a,b); print(hex(a),hex(b),f'{j:.2f}',n,m_,'подпись' if g else '-------', '' if g and (j>=.6) else '<<<')
