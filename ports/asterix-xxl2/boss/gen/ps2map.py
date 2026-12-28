import sys; sys.path.insert(0,__import__('os').path.dirname(__file__))
from ps2cls import *
import tm
PX='gamedata/asterix-xxl2-demo/Gamemodule.elb'; pb,pm=tm.load(PX)
mx=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
def pw(a): return struct.unpack_from('<I',pm,a-pb)[0]
def pdis(a,n=0x200):
    o=[]
    for i in mx.disasm(pm[a-pb:a-pb+n],a):
        if i.mnemonic in('nop','int3'): break
        o.append(i)
    return o
def pc_classes():
    r={}
    for k in re.finditer(rb'\xe8',pm[:0x210000]):
        a=pb+k.start(); 
        if a+5+struct.unpack_from('<i',pm,a-pb+1)[0]!=0x496f10: continue
        s_=pm[a-pb-39-5:a-pb-5+0]  # до mov ecx
        q=[]; 
        st=a-5-0x26
        for off in range(0x30,0x18,-1):
            ins=list(mx.disasm(pm[a-off-pb:a-pb],a-off))
            if ins and ins[0].mnemonic=='push' and sum(i.size for i in ins)==off and sum(i.mnemonic=='push' for i in ins)==8: q=[int(i.op_str,16) for i in ins if i.mnemonic=='push' and i.op_str.startswith('0x') or i.mnemonic=='push' and i.op_str.isdigit()]; break
        if len(q)==8:
            nm=pm[q[0]-pb:pm.index(b'\0',q[0]-pb)].decode('latin1'); r[(q[7],q[6])]=dict(name=nm,f=[q[4],q[3],q[2],q[1]],cnt=q[5])
    return r
