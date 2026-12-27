"""python tools/slides_ru.py СЛАЙДЫ ПЕРЕВОД.json ПАПКА – русские подписи на слайдах мода Unfair XXL.
СЛАЙДЫ – папка с list.txt и картинками, вынутыми из файлов уровней. Картинка сдвигается под подпись, буквы рассчитаны на экран 400x240."""
import json, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
src, tr, out = Path(sys.argv[1]), json.load(open(sys.argv[2], encoding='utf-8')), Path(sys.argv[3]); out.mkdir(parents=True, exist_ok=True)
W, H, F = 800, 450, Path('C:/Windows/Fonts'); COL = {'red': (255, 104, 92), 'cyan': (90, 235, 235), None: (255, 255, 255)}
font = lambda n, s: ImageFont.truetype(str(F / n), s)
def wrap(t, f, w):
    L = ['']
    for x in t.split():
        if f.getlength((L[-1] + ' ' + x).strip()) <= w: L[-1] = (L[-1] + ' ' + x).strip()
        else: L.append(x)
    return L
def bar(im):                                              # где начинается чёрная полоса с текстом
    g = im.convert('L'); w, h = g.size; y = h - 1
    while y > h // 2 and sum(g.crop((x, y, x + 1, y + 1)).getpixel((0, 0)) < 12 for x in (1, w - 2)) == 2: y -= 1
    return y + 1 if y < h - 40 else int(h * .84)
def caption(im, s):
    pic = im.crop((0, 0, im.width, min(bar(im), int(im.height * .842)))); pic = pic.resize((W, round(pic.height * W / im.width)), Image.LANCZOS)
    for z in (28, 26, 24, 23, 22):
        f = font('comicbd.ttf', z); L = wrap(s['text'], f, W - 24); n = wrap(s['note'], font('comicbd.ttf', 20), W - 24) if 'note' in s else []; lh = round(z * 1.2); h = lh * len(L) + 24 * len(n) + 14
        if h <= H - pic.height: break
        if z <= 24 and h <= H * .36: break
    r = Image.new('RGB', (W, H)); top = H - h; cut = max(0, pic.height - top); r.paste(pic.crop((0, cut // 3, W, cut // 3 + min(top, pic.height))), (0, max(0, (top - pic.height) // 2))); d = ImageDraw.Draw(r); y = top + 5
    for l in L: d.text((W / 2, y), l, font=f, fill=COL[s.get('color')], anchor='ma'); y += lh
    for l in n: d.text((W / 2, y + 2), l, font=font('comicbd.ttf', 20), fill=(255, 214, 90), anchor='ma'); y += 24
    return r, z, h
def title(im, s):
    if s.get('style') == 'script': r = Image.new('RGB', (W, H)); ImageDraw.Draw(r).text((W / 2, H / 2), s['title'], font=font('segoescb.ttf', 68), fill='white', anchor='mm'); return r
    r = im.resize((W, H), Image.LANCZOS); a = Image.new('RGBA', r.size); d = ImageDraw.Draw(a); f = font('comicbd.ttf', 104); w = f.getlength(s['title']); y = round(H * s.get('y', .57))
    d.rounded_rectangle((W / 2 - max(w / 2 + 34, 330), y - 88, W / 2 + max(w / 2 + 34, 330), y + 88), 26, fill=(14, 14, 20, 255)); d.text((W / 2 + 5, y + 5), s['title'], font=f, fill=(0, 0, 0, 255), anchor='mm'); d.text((W / 2, y), s['title'], font=f, fill=s['color'], anchor='mm')
    return Image.alpha_composite(r.convert('RGBA'), a).convert('RGB')
names = [r[0] for r in (l.split() for l in open(src / 'list.txt', encoding='utf-8')) if r[1:3] == ['960', '540']]; assert len(names) == len(tr['slides']), (len(names), len(tr['slides']))
for i, n in enumerate(names):
    s = tr['slides'][str(i)]; im = Image.open(src / n).convert('RGB')
    if 'title' in s: r = title(im, s)
    else: r, z, h = caption(im, s); print(i, 'буквы', z, 'полоса', f'{h / H:.0%}') if h > H * .4 else 0
    r.save(out / n)
D = tr['disclaimer']; r = Image.new('RGB', (512, 512)); d = ImageDraw.Draw(r); d.text((256, 8), D[0], font=font('comicbd.ttf', 60), fill=(255, 40, 40), anchor='ma'); d.line((70, 88, 442, 88), fill='white', width=5); y = 104
for k, (t, z, c) in enumerate(zip(D[1:], (29, 20, 28, 28, 29), ('white', 'white', (0, 235, 235), (0, 235, 235), 'white'))):
    for l in wrap(t, font('comicbd.ttf', z), 490): d.text((256, y), l, font=font('comicbd.ttf', z), fill=c, anchor='ma'); y += round(z * 1.25)
    y += 8
print('предупреждение, низ', y); r.save(out / 'disclaimer.png'); print('слайдов', len(names))
