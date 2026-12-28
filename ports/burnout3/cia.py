"""python ports/burnout3/cia.py [СБОРКА] [--178] [--cia] – CXI для эмулятора (или CIA) из build/<СБОРКА>/burnout3.elf (3ds или 3ds-ea). Данные игры – на SD в /3ds/burnout3.
--178 – расширенная память, запасной вариант. Внутри чужой код и данные вашей игры: только для себя, никуда не выкладывать."""
import shutil, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; root = here.parents[1]; sys.path.insert(0, str(root / 'common/win32'))
import cia
assert 0xFB3A5 not in cia.UID.values(); cia.GAME = 'burnout3'; cia.UID['burnout3'] = 0xFB3A5; cia.CODE['burnout3'] = 'CTR-P-BRNT'; a = [x for x in sys.argv[1:] if x[:2] != '--']; b = here / 'build' / (a[0] if a else '3ds')
d = b / 'cia'; d.mkdir(parents=True, exist_ok=True); own = here / 'build/art.png'
if not own.exists():
    from PIL import Image, ImageDraw, ImageFont
    im = Image.new('RGB', (400, 200), (20, 10, 8)); g = ImageDraw.Draw(im); g.rectangle((0, 150, 400, 158), fill=(230, 110, 20)); g.text((200, 85), 'B3', fill=(255, 180, 60), anchor='mm', font=ImageFont.load_default(100)); im.save(own)
if not (d / 'icon.icn').exists(): cia.art(d, d, 'Burnout 3: Takedown', own)
r = cia.rsf(None).replace('EnableCompress: true', f'EnableCompress: {"true" if "--cia" in sys.argv else "false"}').replace('StackSize: 0x40000', 'StackSize: 0x10000')
if '--178' in sys.argv: r = r.replace('SystemModeExt: 124MB', 'SystemModeExt: 178MB')
(d / 'app.rsf').write_text(r, encoding='utf-8', newline='\n')
for k in ['cxi'] + ['cia'] * ('--cia' in sys.argv):
    o = b / f'burnout3.{k}'; cia.run(cia.get('makerom'), '-f', k, '-o', o, '-rsf', d / 'app.rsf', '-elf', b / 'burnout3.elf', '-icon', d / 'icon.icn', '-banner', d / 'banner.bnr', '-target', 't', '-exefslogo'); print(f'готово: {o}, {o.stat().st_size / 2**20:.1f} МБ')
