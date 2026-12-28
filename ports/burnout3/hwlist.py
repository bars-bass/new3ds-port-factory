"""python ports/burnout3/hwlist.py – кто трогает железо Xbox: по журналу проверочной сборки (EA=1, build/run.txt) и по адресам 0xFD…/0xFE… в коде.
Пополняет ea_full.txt: этим функциям быстрая сборка оставляет полную проверку адреса, остальным – одну команду маски (промах не выйдет за 64 МБ)."""
import re, subprocess, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; a2l = here.parents[3] / 'devkitPro/devkitARM/bin/arm-none-eabi-addr2line.exe'; out = here / 'ea_full.txt'
old = set(out.read_text().split()) if out.exists() else set(); log = (here / 'build/run.txt').read_text(encoding='utf-8', errors='replace')
pc = sorted(set(re.findall(r'ЖЕЛЕЗО ([0-9A-F]{8})', log))); n = subprocess.run([str(a2l), '-f', '-e', str(here / 'build/3ds-ea/burnout3.elf')], input='\n'.join('0x' + x for x in pc), capture_output=True, text=True).stdout.splitlines()[::2]
run = {m[1] for x in n if (m := re.match(r'(?:fn|xb)_([0-9A-F]{8})', x))}; other = {x for x in n if not re.match(r'fn_[0-9A-F]{8}', x)}
S = here / 'build/tree/src'; code = {f.stem[3:11] for d in ('platform/vita/boot_lift', 'platform/vita/caliente', 'decomp/sin_modulo', 'decomp/d3d_nat') for f in (S / d).glob('fn_*.c') if re.search(rb'0x[Ff][DdEe][0-9A-Fa-f]{6}\b', f.read_bytes())}
new = old | run | code; out.write_text('\n'.join(sorted(new)) + '\n', newline='\n'); print(f'по журналу {len(run)}, по коду {len(code)}, всего {len(new)} (было {len(old)}); не функции игры: {sorted(other)}')
