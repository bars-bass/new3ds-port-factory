# адреса функций PS2, которые код боссов кладёт в данные или передаёт как доводы
import re,sys
s=open('ports/asterix-xxl2/boss/boss.c',encoding='utf8').read().split('\n'); own=set(re.findall(r'\{0x([0-9a-f]+),b_',s[-60] if 0 else '\n'.join(l for l in s if 'own_[]=' in l)))
f=''
for i,l in enumerate(s):
    m=re.match(r'static void b_([0-9a-f]+)\(void\)\{',l)
    if m: f=m[1]
    for v in re.findall(r'=X\(0x([0-9a-f]{6})u\)|=X\(\(0x([0-9a-f]{6})u\)\)',l):
        v=v[0] or v[1]
        if 0x100000<int(v,16)<0x42a180 and not v.endswith('0000'): print(f,v,'есть' if v in own else 'НЕТ',l[:70])
