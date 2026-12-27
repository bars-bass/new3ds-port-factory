"""python sheet.py ВЫХОД.png КАРТИНКИ… – снимки одним листом, по три в ряд."""
import sys
from PIL import Image
W = [Image.open(f).convert('RGB') for f in sys.argv[2:]]; w, h = W[0].size; w, h = (400, h * 400 // w); n = len(W); o = Image.new('RGB', (w * 3, h * ((n + 2) // 3)))
for i, x in enumerate(W): o.paste(x.resize((w, h)), (i % 3 * w, i // 3 * h))
o.save(sys.argv[1])
