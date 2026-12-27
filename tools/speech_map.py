"""python tools/speech_map.py ПАПКА_ИГРЫ ВЫХОД.json — какая реплика какой русской строке соответствует.
Тексты – 00GLOC.KWN, разговоры – объекты CKSekens в LVLxx.KWN (ищем по виду записи, искажённые защитой числа заголовков не нужны), звук – SPEECH/0/0_WINn.RWS."""
import json, struct, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).parent)); from akella_text import ru
U = struct.unpack_from
def texts(g):
    """-> {номер: строка} нумерованные и список обычных строк"""
    d = (g / '00GLOC.KWN').read_bytes(); k = (g / 'GAME.KWN').read_bytes(); p = d.index(b'\x05\0' + b'\x59\x03\0\0') ; n = U('<H', d, p)[0]; p += 2 + 8 * n
    def block(p, ids):
        tot = U('<I', d, p)[0]; p += 4; acc = 0; L = []
        while acc < tot:
            i = None
            if ids: i = U('<I', d, p)[0]; p += 4
            m = U('<I', d, p)[0]; p += 4; assert m < 5000, (hex(p), m); L.append((i, d[p:p + 2 * m].decode('utf-16-le').rstrip('\0'))); p += 2 * m; acc += m
        assert acc == tot; return p, L
    p, T = block(p, True)
    while U('<I', d, p + 4)[0] == 0: p += 8                      # пустые нумерованные строки в хвосте
    p, S = block(p, False); return dict(T), [s for _, s in S]
def talks(b, ns):
    """объекты CKSekens в файле уровня -> [[(номер строки или -1, пауза), ...], ...] по порядку. Каждый начинается с адреса своего конца"""
    q = b.find(struct.pack('<2I', 13 | 16 << 6, 0xC0)) - 4; H = []
    while q >= 0 and q + 16 < len(b):
        e, n = U('<I', b, q)[0], U('<I', b, q + 12)[0]
        if e - q != 21 + 12 * n or n > 200: break
        H.append([(i, round(x, 3)) for i, x, _ in (U('<iff', b, q + 16 + 12 * k) for k in range(n))]); assert all(-1 <= i < ns for i, _ in H[-1]); q = e
    return H
def durations(d):
    """00LLOCxx.KWN, CKSrvSekensor -> [(число записей, [длина каждой строки, 0 – без звука])]"""
    p = d.index(struct.pack('<2I', 1, 10)[:4] + b'\x0a\0\0\0'); end = U('<I', d, p + 8)[0]; p += 12; R = []
    while p < end:
        n, v = d[p + 4], d[p + 5]; R.append((v, list(U(f'<{n}f', d, p + 6)))); p += 6 + 4 * n
    assert p == end; return R
if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).parent)); from rws2wav import segments
    g = Path(sys.argv[1]); T, S = texts(g); out = []; mute = []; bad = 0
    for l in range(1, 9):
        d = g / f'LVL{l:03}'; H = talks((d / f'LVL{l:02}.KWN').read_bytes(), len(S)); D = durations((d / f'00LLOC{l:02}.KWN').read_bytes()) if (d / f'00LLOC{l:02}.KWN').exists() else []
        assert [len(h) for h in H] == [len(x[1]) for x in D], l      # разговоры и записи о длине идут в одном порядке
        for k, (h, (v, du)) in enumerate(zip(H, D)):
            f = d / f'WINAS/SPEECH/0/0_WIN{k}.RWS'; sg = [len(x) / r for r, c, u, a, x in segments(f)] if f.exists() else []; on = [i for i, t in enumerate(du) if t > 0]
            if not len(sg) == v == len(on): bad += 1; print('не сошлось', l, k, v, len(sg), len(on)); continue
            mute += [S[i] for (i, _), t in zip(h, du) if i >= 0 and not t]
            for j, i in enumerate(on): out.append({'id': f'{l}-{k:02}-{j:02}', 'level': l, 'talk': k, 'seg': j, 'line': i, 'text_id': h[i][0], 'sec': round(sg[j], 2), 'old_sec': round(du[i], 2), 'ru': ru(S[h[i][0]]) if h[i][0] >= 0 else ''})
    Path(sys.argv[2]).write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding='utf-8')
    print(f'реплик {len(out)}, разных строк {len({o["text_id"] for o in out})}, без текста {sum(o["text_id"] < 0 for o in out)}, минут без повторов {sum({o["text_id"]: o["sec"] for o in out}.values()) / 60:.1f}, не сошлось файлов {bad}, строк только текстом {len(set(mute))}')
