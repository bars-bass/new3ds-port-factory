"""python build.py ФАЙЛ_ИГРЫ ПАПКА [частей] — переводит всю программу в C. Результат получен из файла игры: в репозиторий не класть."""
import sys, time, pickle, collections
from pathlib import Path
from multiprocessing import Pool
sys.path.insert(0, str(Path(__file__).parent)); sys.stdout.reconfigure(encoding='utf-8')
from image import Image
from discover import Discover
from emit import Emitter, summary
E = None
def init(path, funcs, tables, summ):
    global E; E = Emitter(Image(path), funcs, tables, summ)
def job(part):
    n, starts, out = part; E.miss = {}; ef = []
    tx = ['#include "aot.h"\n#include "funcs.h"\n']
    for a in starts:
        tx.append(E.function(a))
        if E.entry_flags: ef.append((a, E.entry_flags))
    tx = ''.join(tx).encode()
    if not out.exists() or out.read_bytes() != tx: out.write_bytes(tx)          # не трогаем то, что не изменилось: сборка быстрее
    return E.miss, ef
if __name__ == '__main__':
    path, out, N = sys.argv[1], Path(sys.argv[2]), int(sys.argv[3]) if len(sys.argv) > 3 else 64
    extra = [int(x, 16) for x in sys.argv[4].split(',')] if len(sys.argv) > 4 else []
    img = Image(path); out.mkdir(parents=True, exist_ok=True); (out / 'entry.h').write_text(f'#define AOT_ENTRY 0x{extra[0] if extra else img.base + img.entry_rva:x}\n')      # откуда начинать игру
    t = time.time(); d = Discover(Image(path), extra).all(); print(f'функций {len(d.funcs)}, {time.time() - t:.1f} c')
    pickle.dump((d.funcs, d.ins, d.tables), open(out / 'program.pkl', 'wb'))
    summ = summary(d.funcs, d.ins, d.tables, None); print(f'сводка {time.time() - t:.1f} c')
    al = sorted(d.funcs); total = sum(len(d.funcs[a]) for a in al); parts, cur, w = [], [], 0
    for a in al:
        cur.append(a); w += len(d.funcs[a])
        if w >= total / N: parts.append(cur); cur, w = [], 0
    if cur: parts.append(cur)
    (out / 'funcs.h').write_text('#pragma once\n' + ''.join(f'void f_{a:08x}(Ctx*);' for a in al) + '\n')
    (out / 'table.c').write_text('#include "aot.h"\n#include "funcs.h"\nconst FnEntry aot_table[]={' + ','.join(f'{{0x{a:x}u,f_{a:08x}}}' for a in al) + f'}};\nconst u32 aot_count={len(al)};\n')
    for f in out.glob('p*.[co]'):                       # части от прошлой разбивки
        if f.stem[1:].isdigit() and int(f.stem[1:]) >= len(parts): f.unlink()
    miss = collections.Counter(); ef = []
    with Pool(8, init, (path, d.funcs, d.tables, summ)) as p:
        for m, e in p.imap_unordered(job, [(i, x, out / f'p{i:03}.c') for i, x in enumerate(parts)]): miss.update(m); ef += e
    print(f'переведено за {time.time() - t:.1f} c, частей {len(parts)}; без перевода инструкций {sum(miss.values())}:', dict(miss.most_common(60))); print('флаги на входе:', len(ef), [(hex(a), f) for a, f in ef[:12]])
