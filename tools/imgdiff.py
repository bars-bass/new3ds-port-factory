"""python tools/imgdiff.py А.png Б.png ВЫХОД.png – сравнивает верхние экраны 400x240: рядом А, Б и разница, усиленная в 4 раза."""
import sys
import numpy as np
from PIL import Image
sys.stdout.reconfigure(encoding='utf-8'); a, b = (Image.open(p).convert('RGB').crop((0, 0, 400, 240)) for p in sys.argv[1:3])
d = np.abs(np.asarray(a, int) - np.asarray(b, int)).max(2); print(f'разница: средняя {d.mean():.2f}, точек больше 16: {(d > 16).mean() * 100:.2f} %')
w = Image.new('RGB', (1200, 240)); w.paste(a, (0, 0)); w.paste(b, (400, 0)); w.paste(Image.fromarray(np.clip(d * 4, 0, 255).astype('u1')), (800, 0)); w.save(sys.argv[3])
