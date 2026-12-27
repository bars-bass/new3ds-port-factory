"""python tools/mods_art.py ИГРА МОДЫ СНИМКИ КУДА – картинки для верхнего экрана: load (экран загрузки самой игры), main и по одной на кампанию.
Всё берётся из файлов игрока: картинка «chargement» из LVL00.KWN, fond.bmp, рисунки авторов модов и снимки эмулятора (СНИМКИ/ИМЯ.png). В репозиторий результат не кладём.
Формат .pic – 400x240 точек BGR в порядке экрана 3DS, его читает common/win32/plat_3ds_ui.c."""
import struct, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter
sys.path.insert(0, str(Path(__file__).resolve().parent)); from kwn import image, Rd
sys.stdout.reconfigure(encoding='utf-8'); W, H = 400, 240
def tex(path, name):
    """текстура по имени: имя[32], три числа, картинка RenderWare"""
    d = Path(path).read_bytes(); p = 0; key = name.encode() + b'\0'
    while (p := d.find(key, p)) >= 0:
        if d[p + 44:p + 48] == b'\x18\0\0\0' and struct.unpack_from('<I', d, p + 56)[0] == 1: return Image.fromarray(image(Rd(d, p + 44))).convert('RGBA')
        p += 1
def fill(i, box=None, at=.5):
    """вырезать кусок 5:3 и растянуть на весь экран; at – какую часть высоты оставить"""
    i = i.convert('RGB').crop(box) if box else i.convert('RGB'); w, h = i.size
    if w * H > h * W: k = h * W // H; i = i.crop(((w - k) // 2, 0, (w - k) // 2 + k, h))
    else: k = w * H // W; y = int((h - k) * at); i = i.crop((0, y, w, y + k))
    return i.resize((W, H), Image.LANCZOS)
def put(bg, i, w, x, y):
    i = i.resize((w, round(i.height * w / i.width)), Image.LANCZOS); s = Image.new('RGBA', bg.size); s.paste((0, 0, 0, 170), (x + 3, y + 4), i.getchannel('A')); bg = bg.convert('RGBA'); bg.alpha_composite(s.filter(ImageFilter.GaussianBlur(3))); bg.alpha_composite(i, (x, y)); return bg.convert('RGB')
def save(i, d, name):
    assert i.size == (W, H); i = i.convert('RGB'); i.save(d / f'{name}.png'); r, g, b = i.split(); (d / f'{name}.pic').write_bytes(Image.merge('RGB', (b, g, r)).transpose(Image.ROTATE_270).tobytes()); print('картинка', name)
def main():
    game, mods, shots, out = map(Path, sys.argv[1:5]); out.mkdir(parents=True, exist_ok=True)
    i = tex(game / 'LVL000/LVL00.KWN', 'chargement'); l = Image.new('RGB', (W, H)); l.paste(i.convert('RGB').resize((320, 240), Image.LANCZOS), (40, 0)); save(l, out, 'load')      # как рисует игра: 4:3, по бокам чёрное
    save(fill(Image.open(game / 'fond.bmp'), at=0) if (game / 'fond.bmp').exists() else l, out, 'main')
    shot = lambda n: Image.open(shots / f'{n}.png').convert('RGB')
    if (shots / 'unfair-xxl.png').exists(): save(put(fill(shot('unfair-xxl')), tex(mods / 'unfair-xxl/files/LVL001/LVL01.KWN', 'unfairxxl'), 128, 262, 8), out, 'unfair-xxl')
    for n in ('beta-rome', 'caesar-bet'):
        if (shots / f'{n}.png').exists(): save(fill(shot(n)), out, n)
    t = tex(mods / 'roman-turtle-red/files/LVL001/LVL01.KWN', 'spec1_tortue1')
    if t and (shots / 'roman-turtle-red.png').exists():      # стена щитов: в текстуре лежит верхняя половина щита, нижняя – её отражение
        h = t.convert('RGB').crop((2, 0, 126, 31)); z = Image.new('RGB', (124, 62)); z.paste(h, (0, 0)); z.paste(h.transpose(Image.FLIP_TOP_BOTTOM), (0, 31)); z = z.rotate(90, expand=True).resize((76, 146), Image.LANCZOS); bg = fill(shot('roman-turtle-red')).filter(ImageFilter.GaussianBlur(1))
        for y, x0, n in ((30, 48, 4), (96, 10, 5)):
            for k in range(n): bg = put(bg, z.convert('RGBA'), 76, x0 + k * 76, y)
        save(bg, out, 'roman-turtle-red')
if __name__ == '__main__': main()
