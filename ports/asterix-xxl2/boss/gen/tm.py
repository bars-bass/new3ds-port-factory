import sys,re; sys.path.insert(0,'tools/x86aot')
import capstone, struct
def load(p):
    d=open(p,'rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]; n=struct.unpack_from('<H',d,pe+6)[0]; os=struct.unpack_from('<H',d,pe+20)[0]; b=struct.unpack_from('<I',d,pe+52)[0]; sz=struct.unpack_from('<I',d,pe+80)[0]; m=bytearray(sz)
    for i in range(n):
        s=pe+24+os+40*i; vs,va,rs,ro=struct.unpack_from('<4I',d,s+8); c=min(rs,vs or rs); m[va:va+c]=d[ro:ro+c]
    return b,bytes(m[:sz])
def dis(p,a,n):
    b,m=load(p); md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
    for i in md.disasm(m[a-b:a-b+n],a):
        s=f'{i.address:x} {i.mnemonic} {i.op_str}'
        for h in re.findall(r'\[0x([0-9a-f]{6})\]',i.op_str):
            v=int(h,16)-b
            if 0<v<len(m)-4: s+=f'   ; f={struct.unpack("<f",m[v:v+4])[0]:.5g}'
        print(s)
def refs(p,vals):
    b,m=load(p)
    for v in vals:
        pat=struct.pack('<I',v); i=m.find(pat); o=[]
        while i>=0: o.append(hex(b+i)); i=m.find(pat,i+1)
        print('refs',hex(v),o[:30])
def calls(p,t,lo=0x401000,hi=0x6e0000):
    b,m=load(p); o=[]; hi=min(hi,b+len(m)-5); i=lo-b
    while i<hi-b:
        i=min([x for x in (m.find(b'\xe8',i),m.find(b'\xe9',i)) if x>=0] or [hi])
        if i>=hi-b: break
        if (b+i+5+struct.unpack_from('<i',m,i+1)[0])==t: o.append(hex(b+i))
        i+=1
    return o
def field(p,off,hi):
    """команды с [рег+off], которые пишут"""
    b,m=load(p); md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); pat=struct.pack('<I',off); i=m.find(pat,0x1000)
    while i>=0 and i<hi-b:
        for k in (2,3):
            r=list(md.disasm(m[i-k:i-k+12],b+i-k))[:1]
            if r and f'+ 0x{off:x}]' in r[0].op_str: print(f'{r[0].address:x} {r[0].mnemonic} {r[0].op_str}'); break
        i=m.find(pat,i+1)
