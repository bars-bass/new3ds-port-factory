"""python ports/gt4/cia.py [--full] [КАРТИНКА] – build/gt4.cia: только программа, данные игры – в sdmc:/3ds/gt4.
--full – build/gt4-full.cia, данные своего диска внутри (сжатые squeeze.py, 0,7 ГБ): только для себя и закрытого репозитория.
Обычный режим памяти, 124 МБ. Упаковка – та же, что у других портов (common/win32/cia.py)."""
import shutil, struct, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; root = here.parents[1]; sys.path.insert(0, str(root / 'common/win32'))
import cia
assert 0xFB3A4 not in cia.UID.values(); cia.GAME = 'gt4'; cia.UID['gt4'] = 0xFB3A4; cia.CODE['gt4'] = 'CTR-P-GTFR'; title = 'Gran Turismo 4'
elf = here / 'build/3ds-hw/gt4.elf'; d = here / 'build/cia'; full = '--full' in sys.argv; luma_out = None
if '--luma' in sys.argv:
    idx = sys.argv.index('--luma'); luma_out = Path(sys.argv[idx + 1]).resolve()
rom = here / 'build/small/gt4' if full else None; dst = here / f'build/gt4{"-full" if full else ""}.cia'; shutil.rmtree(d, ignore_errors=True); d.mkdir(parents=True)
if full and (here / 'build/full/gt4').exists() and len([*rom.rglob('*.*')]) != len([*(here / 'build/full/gt4').rglob('*.*')]): sys.exit('сначала python ports/gt4/squeeze.py')
args = [a for i, a in enumerate(sys.argv[1:], 1) if a not in ('--full', '--luma') and sys.argv[i - 1] != '--luma']; own = Path(args[0]) if args else here / 'build/art.png' # 400x200, середина идёт на значок
if not own.exists():
    from PIL import Image, ImageDraw, ImageFont
    im = Image.new('RGB', (400, 200), (12, 20, 32)); g = ImageDraw.Draw(im); g.rectangle((0, 150, 400, 156), fill=(192, 112, 40)); g.text((200, 85), 'GT4', fill='white', anchor='mm', font=ImageFont.load_default(90)); im.save(own)
cia.art(d, d, title, own); (d / 'app.rsf').write_text(cia.rsf(rom), encoding='utf-8', newline='\n')
if luma_out:
    t = (d / 'app.rsf').read_text(encoding='utf-8').replace('EnableCompress: true', 'EnableCompress: false'); (d / 'app.rsf').write_text(t, encoding='utf-8', newline='\n')
    cia.run(cia.get('makerom'), '-f', 'cxi', '-o', d / 'l.cxi', '-rsf', d / 'app.rsf', '-elf', elf, '-icon', d / 'icon.icn', '-banner', d / 'banner.bnr', '-target', 't', '-exefslogo')
    cia.luma(d / 'l.cxi', luma_out); shutil.rmtree(d, ignore_errors=True); sys.exit(0)
for kind, to in (('cxi', dst.with_suffix('.cxi')), ('cia', dst)): # cxi – для проверки в эмуляторе
    cia.run(cia.get('makerom'), '-f', kind, '-o', to, '-rsf', d / 'app.rsf', '-elf', elf, '-icon', d / 'icon.icn', '-banner', d / 'banner.bnr', '-target', 't', '-exefslogo')
# makerom однажды молча бросил файл на 200 МБ из 1645: сверяем размер с заголовком
h = struct.unpack('<IHHIIIIQ', dst.open('rb').read(32)); need = sum((x + 63) & ~63 for x in (h[0], h[3], h[4], h[5], h[7])) + h[6]
if dst.stat().st_size != need: sys.exit(f'CIA обрезана: {dst.stat().st_size} байт вместо {need}')
print(f'готово: {dst}, {dst.stat().st_size / 2**20:.1f} МБ')
