from clos3 import *
R_=roots()+[0x32a620,0x326cd0,0x327160,0x329b30,0x33f2e0]; F,ext,who=closure3(R_)
if __name__=='__main__':
    print(len(F),len(ext))
    for a in sorted(ext):
        b=ext[a]; i,f=psig(a); s=pcsig(b); n=s[0]; ok=(len(i)+len(f)-1==n) and (not f or s[1])
        print(hex(a),hex(b),'PS2',''.join(R[x] for x in sorted(i)),sorted(f),'ПК',n,sorted(s[1]),s[2],'ecx' if s[4] else '','' if ok else '<<<',len(who[a]))
