import struct,re,bisect,capstone
d=open('gamedata/asterix-xxl2-ps2/SLES_530.60','rb').read(); B=0x100000; m=d[0x80:0x80+0x47d680]
W=struct.unpack(f'<{len(m)//4}I',m[:len(m)//4*4])
def w(a): return W[(a-B)//4]
def s(a): i=a-B; return m[i:m.index(b'\0',i)].decode('latin1')
def refs_word(v): return [B+4*i for i,x in enumerate(W) if x==v]
R='zero at v0 v1 a0 a1 a2 a3 t0 t1 t2 t3 t4 t5 t6 t7 s0 s1 s2 s3 s4 s5 s6 s7 t8 t9 k0 k1 gp sp fp ra'.split()
md=capstone.Cs(capstone.CS_ARCH_MIPS,capstone.CS_MODE_MIPS64+capstone.CS_MODE_LITTLE_ENDIAN); md.skipdata=True
TEXT_END=None
def sx(x): return x-0x10000 if x&0x8000 else x
def hilo(lo=B,hi=B+4*len(W)):      # пары lui+addiu/lw: (адрес команды, значение, вид)
    reg={}; out=[]
    for i in range((lo-B)//4,(hi-B)//4):
        x=W[i]; op=x>>26; rs=x>>21&31; rt=x>>16&31; im=x&0xffff
        if op==0xf: reg[rt]=(im<<16,i)
        elif rs in reg and i-reg[rs][1]<40 and op in(9,0x19): v=(reg[rs][0]+sx(im))&0xffffffff; out.append((B+4*i,v,'a')); 
        elif rs in reg and i-reg[rs][1]<40 and op in(0x20,0x21,0x23,0x24,0x25,0x28,0x29,0x2b,0x31,0x39): out.append((B+4*i,(reg[rs][0]+sx(im))&0xffffffff,{0x2b:'w',0x39:'w',0x28:'w',0x29:'w'}.get(op,'r')))
        if op in(9,0x19,0x23,0x24,0x25,0x20,0x21,0xd) and rt in reg and not(op==9 and rt==rs and 0): 
            reg.pop(rt,None)
    return out
def dis(a,n=40):
    for k in range(n):
        x=w(a+4*k); q=list(md.disasm(struct.pack('<I',x),a+4*k)); i=q[0]; print(f'{a+4*k:x} {x:08x} {i.mnemonic} {i.op_str}')
def calls_in(a,e): return [((W[i]&0x3ffffff)<<2) for i in range((a-B)//4,(e-B)//4) if W[i]>>26==3]
