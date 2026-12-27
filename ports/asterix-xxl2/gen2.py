"""python gen2.py ФАЙЛ_ИГРЫ ПАПКА – таблица вызовов Windows для XXL 2. То же, что common/win32/gen.py, плюс вызовы Bink:
число аргументов стоит в самом имени (_BinkOpen@8). Общий gen.py не меняется."""
import re, sys
from pathlib import Path
W = Path(__file__).resolve().parents[2] / 'common/win32'; sys.path[:0] = [str(W), str(W.parents[1] / 'tools/x86aot')]
import gen
from image import Image
# «Олимпийские игры» зовут часть вызовов по номеру, а номера в разных библиотеках совпадают: имя и число аргументов даём по библиотеке
NUM = {('oleaut32.dll', '#2'): ('SysAllocString', 1), ('oleaut32.dll', '#6'): ('SysFreeString', 1), ('xinput1_3.dll', '#2'): ('XInputGetState', 2), ('xinput1_3.dll', '#3'): ('XInputSetState', 2), ('xinput1_3.dll', '#5'): ('XInputEnable', 1)}
class Img(Image):
    def __init__(s, p):
        super().__init__(p); s.bink = {}
        for a, (dll, n) in s.imports.items():
            if (dll.lower(), n) in NUM: s.imports[a] = (dll, NUM[dll.lower(), n][0]); gen.BINK[NUM[dll.lower(), n][0]] = NUM[dll.lower(), n][1]
            if m := re.fullmatch(r'_(\w+)@(\d+)', n): s.imports[a] = (dll, m[1]); gen.BINK[m[1]] = int(m[2]) // 4
gen.BINK = {}; gen.Image = Img; t = (W / 'gen.py').read_text(encoding='utf-8'); q = 'DirectSoundCreate8=3)'; assert t.count(q) == 1
i = t.index('def main('); exec(compile(t[i:t.index("if __name__")].replace(q, 'DirectSoundCreate8=3); defs.update(BINK, wsprintfA=0, CoSetProxyBlanket=8, SHGetSpecialFolderPathA=4, ShellExecuteA=6)'), 'gen.main', 'exec'), gen.__dict__)
gen.main(sys.argv[1], sys.argv[2])
f = Path(sys.argv[2]) / 'winapi.c'; t = f.read_text(encoding='utf-8')
for n in ('CreateDirectoryA', 'RemoveDirectoryA'): t = t.replace('h_' + n, 'h_' + n + '2')      # свои варианты из more.c
if 'XInputGetState' in t: t = t.replace('h_ReadFile(', 'h_ReadFile2(').replace('h_ReadFile}', 'h_ReadFile2}')      # «Олимпийские игры»
f.write_text(t, encoding='utf-8', newline='')
