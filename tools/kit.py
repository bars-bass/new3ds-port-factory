"""Где лежит devkitPro и как называются его программы на этой системе."""
import os, sys
from pathlib import Path
EXE = '.exe' if sys.platform == 'win32' else ''
def find():
    e = os.environ.get('DEVKITPRO', '')
    for p in ([Path(e)] if e else []) + [Path(__file__).resolve().parents[3] / 'devkitPro', Path('C:/devkitPro'), Path('/opt/devkitpro')]:      # /opt/devkitpro из установщика Windows – путь внутри msys, его там нет
        if (p / 'libctru/lib/libctru.a').exists() and (p / f'devkitARM/bin/arm-none-eabi-gcc{EXE}').exists(): return p.resolve()
    sys.exit('Не найден devkitPro с набором 3ds-dev. Поставь его по https://devkitpro.org/wiki/Getting_Started (в Windows отметь «3DS Development») и, если папка необычная, укажи её в переменной DEVKITPRO.')
if __name__ == '__main__': print(find())
