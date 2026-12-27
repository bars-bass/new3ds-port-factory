"""python ports/gt4/compare.py ЭТАЛОН ДРУГОЙ – сравнивает два следа гонки (gt4head race … ФАЙЛ): когда и насколько разошлись машины."""
import struct, sys
from array import array
sys.stdout.reconfigure(encoding='utf-8')
def load(p):
    b = open(p, 'rb').read(); n = struct.unpack_from('<I', b)[0]; f = array('f', b[4:]); l = array('i', b[4:]); return n, f, l
n, a, la = load(sys.argv[1]); m, b, lb = load(sys.argv[2]); assert n == m
S = 6 * n; steps = min(len(a), len(b)) // S
print(f'машин {n}, общих шагов {steps} ({steps / 60:.1f} с)')
for c in range(n):
    d = []; first = None
    for s in range(steps):
        o = s * S + c * 6
        if first is None and a[o:o + 5] != b[o:o + 5]: first = s
        d.append(sum((a[o + k] - b[o + k]) ** 2 for k in range(3)) ** .5)
    at = lambda sec: f'{d[min(steps - 1, sec * 60)]:.3f}'
    dv = max(abs(a[s * S + c * 6 + 3] - b[s * S + c * 6 + 3]) for s in range(steps)) * 3.6
    print(f'  машина {c}: первое отличие на шаге {first}; расстояние через 1/5/20/60 с: {at(1)} / {at(5)} / {at(20)} / {at(60)} м; наибольшее {max(d):.2f} м; скорость до {dv:.1f} км/ч')
