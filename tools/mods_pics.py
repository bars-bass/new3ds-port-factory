"""python tools/mods_pics.py > СЛАЙДЫ/list.txt – вынимает большие картинки из уровней модов (build/mods-in) в build/mods-in/slides. Первый шаг перевода, дальше slides_ru.py и mods_ru.py."""
import sys,struct; sys.path.insert(0,'tools'); sys.stdout.reconfigure(encoding='utf-8')
from pathlib import Path
from kwn import image,Rd
from PIL import Image
out=Path('build/mods-in/slides'); pat=struct.pack('<I',0x18); R=[]
def scan(p,tag,big=300):
    d=Path(p).read_bytes(); i=0
    while (i:=d.find(pat,i))>=0:
        if i+40<len(d):
            t,n,v,s0,s1,s2=struct.unpack_from('<6I',d,i)
            if s0==1 and s1==16 and v==s2 and n<8e6:
                w,h=struct.unpack_from('<2I',d,i+24)
                if w>=big or h>=big:
                    im=Image.fromarray(image(Rd(d,i))).convert('RGBA'); f=out/f'{tag}_{i:08x}.png'; im.save(f); R.append((f.name,w,h,n))
                i+=n; continue
        i+=1
for n in range(9):
    for m,e in(('unfair','KSX'),('cesar','KWN')):
        p=Path(f'build/mods-in/{m}/files/LVL00{n}/LVL0{n}.{e}')
        if p.exists(): scan(p,f'{m}_{n}')
for r in R: print(*r)
