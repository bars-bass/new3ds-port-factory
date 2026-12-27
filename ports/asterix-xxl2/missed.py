"""python missed.py ФАЙЛ_ИГРЫ ПАПКА_ПЕРЕВОДА – функции, на которые код и данные ссылаются, а перевод их не нашёл (перед ними таблица переходов, а не конец функции).
Печатает адреса через запятую: их дописывают после точки входа в build.py."""
import sys, pickle, struct, re
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools/x86aot'))
from image import Image
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
img = Image(sys.argv[1]); f, ins, tb = pickle.load(open(Path(sys.argv[2]) / 'program.pkl', 'rb')); md = Cs(CS_ARCH_X86, CS_MODE_32); B = img.base; mem = bytes(img.mem)
def good(v):                                              # с ровного адреса, до ret без мусора, обычными командами
    if v & 15 or v in f or v in ins or not img.is_code(v): return False
    for k, x in enumerate(md.disasm(mem[v - B:v - B + 400], v)):
        if x.mnemonic in ('ret', 'jmp'): return True
        if k > 60 or re.match(r'(in|out|ins|outs|hlt|cli|sti|les|lds|iret|aam|aad|daa|das|aaa|aas|arpl|bound|retf|lcall|ljmp|int|into|fisttp|xlatb|salc)\b', x.mnemonic): return False
    return False
R = {}
for m in re.finditer(rb'[\x68\xb8-\xbf]|\xc7[\x00-\x07\x40-\x47\x80-\x87]|\xc7\x44\x24.', mem):
    v = struct.unpack_from('<I', mem, m.end())[0] if m.end() + 4 <= len(mem) else 0
    if m.start() + B in ins and good(v): R.setdefault(v, 'код')
    if m[0][0] == 0xc7:
        for o in (1, 4):
            q = m.end() + o
            if m.start() + B in ins and q + 4 <= len(mem) and good(v := struct.unpack_from('<I', mem, q)[0]): R.setdefault(v, 'код')
for q in range(0, len(mem) - 4, 4):
    if img.is_code(q + B): continue
    v = struct.unpack_from('<I', mem, q)[0]
    near = [struct.unpack_from('<I', mem, w)[0] in f for w in (q - 4, q + 4) if 0 <= w <= len(mem) - 4]      # одиночное число из данных – не адрес; таблица методов – несколько адресов подряд
    if any(near) and img.is_code(v) and good(v): R.setdefault(v, 'данные')
print(len(R), {k: sum(x == k for x in R.values()) for k in ('код', 'данные')}, file=sys.stderr); print(','.join(f'{v:x}' for v in sorted(R)))
