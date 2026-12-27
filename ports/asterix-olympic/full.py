"""python ports/asterix-olympic/full.py ПАПКА_С_ДИСКА КУДА – файлы полной игры под программу из демо.
Уровни диска записаны на неделю раньше программы демо (10 и 17 октября 2007), и у менеджера игры (12, 335) в них нет одного поля:
ссылки на надпись после строк с кнопками. Программа читает объекты подряд, без проверки границ, поэтому без этого поля всё дальше сбивается.
Здесь вставляется пустая ссылка (как в меню демо) и правятся все смещения. Остальные файлы не меняются (ставятся ссылками).
Своя копия игры остаётся как была. Готовые файлы содержат игру: не публиковать."""
import os, shutil, struct, sys
from pathlib import Path
U = struct.unpack_from; ORDER = [9, 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14]; GM = (12, 335); GS = (12, 341); MARK = b'\x0e\0ico_perso_ax=a'
def table(d):
    """заголовок: u32 конец таблицы, u8 участков, метка 16, u32 типов; 15 категорий: u16 число, записи u16 всего, u16 создать, u16 меток, u8, u8 признак, метки по 16"""
    q = 25; T = {}; C = []
    for c in range(15):
        n = U('<H', d, q)[0]; q += 2; C.append(n)
        for k in range(n):
            a, b, g, x, f = U('<HHHBB', d, q); q += 8 + 16 * (g + (a if g else 0))
            if b or g: T[c, k] = (b, g, f)
    assert q == U('<I', d, 0)[0] and sum(C) == U('<I', d, 21)[0]; return T, C, q + 8
def walk(d):
    """-> места всех смещений в файле, {(категория, класс): [(начало, конец)]}, конец объектов. Любое расхождение – ошибка"""
    T, C, q = table(d); off = []; R = {}
    for c in ORDER:
        off.append(q + 2); nx = U('<I', d, q + 2)[0]; q += 6
        for k in range(C[c]):
            if (c, k) not in T: continue
            b, g, f = T[c, k]; off.append(q); nc = U('<I', d, q)[0]; q += 4; r = []
            for part in ('общие', 'свои'):
                m = b
                if part == 'общие':
                    if f < 1: continue
                    m = U('<H', d, q)[0]; q += 2
                elif f >= 1: q += 2
                for _ in range(m): e = U('<I', d, q)[0]; assert q < e <= nc, (c, k); off.append(q); r.append((q + 4, e)); q = e
            assert q == nc, (c, k); R[c, k] = r
        assert q == nx, c
    for a, e in R.get(GS, ()):      # состояния игры: внутри списки «ссылка, смещение следующей записи, 0 или 1 байт»; смещение всегда на 4 или 5 байт дальше себя
        p = a
        while p + 4 <= e:
            v = U('<I', d, p)[0]
            if v == 0xFFFFFFFD: p += 20      # ссылка по метке: 16 байт метки пропускаем, в них бывает что угодно
            elif p + 4 <= v <= p + 5 and v <= e: off.append(p); p += 4
            else: assert not p < v <= e; p += 1
    assert U('<I', d, q)[0] == q + 4; off.append(q); return off, R, q      # после объектов ещё одно смещение: на следующие за ним данные
def convert(d):
    off, R, _ = walk(d); (a, e), = R[GM]; i = d.rfind(MARK, a, e); assert i > 0; at = i + len(MARK); b = bytearray(d[:at] + b'\xff' * 4 + d[at:])
    if d[at] & 63 == 13 or d[at:at + 4] == b'\xff' * 4: raise SystemExit('поле уже есть')
    for o in off:
        v = U('<I', d, o)[0]; struct.pack_into('<I', b, o + 4 * (o >= at), v + 4 * (v >= at))
    b = bytes(b); off2, R2, _ = walk(b); assert len(off2) == len(off) and all([y - x for x, y in R[k]] == [y - x - 4 * (k == GM) for x, y in R2[k]] for k in R); return b
if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8'); src, dst = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(); assert src != dst; shutil.rmtree(dst, ignore_errors=True); n = 0
    for f in sorted(src.rglob('*')):
        if not f.is_file(): continue
        t = dst / f.relative_to(src); t.parent.mkdir(parents=True, exist_ok=True)
        if f.parent.name[:3] == 'LVL' and f.name == f'LVL{f.parent.name[4:]}.KWN': t.write_bytes(convert(f.read_bytes())); n += 1
        else: os.link(f, t)
    print(f'{dst.name}: уровней переделано {n}, остальное ссылками')
