"""python show.py ФАЙЛ_ИГРЫ адрес [сколько] — дизассемблер."""
import sys; from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent)); from image import Image; from capstone import *
i = Image(sys.argv[1]); a = int(sys.argv[2], 16); n = int(sys.argv[3]) if len(sys.argv) > 3 else 40
for x in list(Cs(CS_ARCH_X86, CS_MODE_32).disasm(i.bytes(a, n * 8), a))[:n]: print(f'{x.address:x} {x.bytes.hex():<16} {x.mnemonic} {x.op_str}')
