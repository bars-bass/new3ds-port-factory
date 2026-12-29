"""python ports/burnout3/cia.py [СБОРКА] [--full] [--178] [--cia] – CXI для эмулятора (или CIA) из build/<СБОРКА>/burnout3.elf (3ds или 3ds-ea).
--full – упаковать сжатые данные игры (build/small, 2,9 ГБ) внутрь RomFS (burnout3-full.cia, без отдельной папки на SD).
--178 – расширенная память, запасной вариант. Внутри чужой код и данные вашей игры: только для себя, никуда не выкладывать."""
import shutil, struct, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; root = here.parents[1]; sys.path.insert(0, str(root / 'common/win32'))
import cia
assert 0xFB3A5 not in cia.UID.values(); cia.GAME = 'burnout3'; cia.UID['burnout3'] = 0xFB3A5; cia.CODE['burnout3'] = 'CTR-P-BRNT'
luma_out = Path(sys.argv[sys.argv.index('--luma') + 1]).resolve() if '--luma' in sys.argv else None
a = [x for i, x in enumerate(sys.argv[1:], 1) if x[:2] != '--' and sys.argv[i - 1] != '--luma']; b = here / 'build' / (a[0] if a else '3ds')
full = '--full' in sys.argv; src_rom = here / 'build/small' if full else None
if full and not (src_rom / 'default.xbe').exists(): sys.exit('сначала python ports/burnout3/squeeze.py')
d = b / 'cia'; d.mkdir(parents=True, exist_ok=True); own = here / 'build/art.png'
rom = None
if full:
    rom = d / 'romfs'; shutil.rmtree(rom, ignore_errors=True); rom.mkdir(parents=True)
    for f in sorted(src_rom.rglob('*')):
        if f.is_file(): cia.link(f, rom / f.relative_to(src_rom).as_posix().upper()) # RomFS различает регистр, Xbox – нет: все имена ЗАГЛАВНЫМИ через жёсткие ссылки (0 лишних байт)
if not own.exists() and not own.with_name('banner.png').exists():
    from PIL import Image, ImageDraw, ImageFont
    im = Image.new('RGB', (400, 200), (20, 10, 8)); g = ImageDraw.Draw(im); g.rectangle((0, 150, 400, 158), fill=(230, 110, 20)); g.text((200, 85), 'B3', fill=(255, 180, 60), anchor='mm', font=ImageFont.load_default(100)); im.save(own)
cia.art(d, d, 'Burnout 3: Takedown', own)
r = cia.rsf(rom).replace('EnableCompress: true', f'EnableCompress: {"true" if ("--cia" in sys.argv or full) else "false"}').replace('StackSize: 0x40000', 'StackSize: 0x10000')
if '--178' in sys.argv: r = r.replace('SystemModeExt: 124MB', 'SystemModeExt: 178MB')
(d / 'app.rsf').write_text(r, encoding='utf-8', newline='\n')
if luma_out:
    (d / 'app.rsf').write_text(r.replace('EnableCompress: true', 'EnableCompress: false'), encoding='utf-8', newline='\n')
    cia.run(cia.get('makerom'), '-f', 'cxi', '-o', d / 'l.cxi', '-rsf', d / 'app.rsf', '-elf', b / 'burnout3.elf', '-icon', d / 'icon.icn', '-banner', d / 'banner.bnr', '-target', 't', '-exefslogo')
    cia.luma(d / 'l.cxi', luma_out); shutil.rmtree(d, ignore_errors=True); sys.exit(0)
kinds = ['cia'] if (full and '--cxi' not in sys.argv) else ['cxi'] + ['cia'] * ('--cia' in sys.argv or full)
for k in kinds:
    o = b / f'burnout3{"-full" if full else ""}.{k}'; cia.run(cia.get('makerom'), '-f', k, '-o', o, '-rsf', d / 'app.rsf', '-elf', b / 'burnout3.elf', '-icon', d / 'icon.icn', '-banner', d / 'banner.bnr', '-target', 't', '-exefslogo')
    if k == 'cia':
        h = struct.unpack('<IHHIIIIQ', o.open('rb').read(32)); need = sum((x + 63) & ~63 for x in (h[0], h[3], h[4], h[5], h[7])) + h[6]
        if o.stat().st_size != need: sys.exit(f'CIA обрезана: {o.stat().st_size} байт вместо {need}')
    print(f'готово: {o}, {o.stat().st_size / 2**20:.1f} МБ')
if rom: shutil.rmtree(rom, ignore_errors=True)
