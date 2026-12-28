from exts import *
import re
s=open('build/genboss.py',encoding='utf8').read(); ORD=eval(re.search(r'ORD=(\{.*?\})',s)[1])
src=open('ports/asterix-xxl2/boss/boss.c',encoding='utf8').read()
L=src.split('\n')
import json; ext={int(k,16):int(v,16) for k,v in json.load(open('build/boss/ext.json')).items()}
for t in sorted(set(ext)):
    b=ext[t]; g=psig(t); p=pcsig(b); fl=g[1] if len(g)>1 else None
    use=[i for i,l in enumerate(L) if f'(0x{b:x}u' in l]
    near=any(re.search(r'(^|[;}])(F\(1[2-9]\)=|SFI\(1[2-9],)',x) for i in use for x in L[max(0,i-9):i+1])
    if (fl or near or b in ORD): print(hex(t),hex(b),'PS2',g[:3],'ПК n',p[0],p[1:],'ORD',ORD.get(b),'вызовов',len(use), 'рядом f12' if near else '')
