"""python tools/mods_pack.py [МОДЫ] [РУССКИЙ] [КУДА] [RU_VOICE] – собирает готовые русские кампании (dlc=1):
Unfair XXL 2.0, Cesar's Challenge и Beta Rome, совместимые с русской озвучкой ru-voice.
Исходные файлы авторов только читаются; лишние языки речи и папки SAVE пропускаются."""
import os, shutil, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MODS = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'build/mods-in'
RU = Path(sys.argv[2]) if len(sys.argv) > 2 else MODS / 'ru'
OUT = Path(sys.argv[3]) if len(sys.argv) > 3 else ROOT / 'build/modkit/mod'
RUV = Path(sys.argv[4]) if len(sys.argv) > 4 else ROOT / 'build/azahar/user/sdmc/3ds/xxl/mods/ru-voice/files'
if not RUV.exists():
    alt = ROOT / 'build/voice/mod/ru-voice/files'
    if alt.exists(): RUV = alt

CAMPS = [
    ('cesar-challenge', 'Вызов Цезаря', 'Один огромный уровень, 14 новых врагов, 24 лавра', 'cesar', False),
    ('unfair-xxl', 'Unfair XXL 2.0', 'Новая история, сложные бои и боссы на всю игру', 'unfair', True),
    ('beta-rome', 'Бета-Рим', 'Основная игра + 3 вырезанных бета-сектора Рима', 'beta-rome', False),
]

def put(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    if dst.exists(): dst.unlink()
    try: os.link(src, dst)
    except OSError: shutil.copyfile(src, dst)

def is_speech_or_lloc(rel):
    parts = [p.upper() for p in rel.parts]
    if 'SPEECH' in parts: return True
    if 'LLOC' in parts[-1]: return True
    return False

for cid, name, about, key, ksx in CAMPS:
    src, ru = MODS / key / 'files', RU / key / 'files'
    if not src.exists():
        print(f'пропуск {cid}: нет {src}'); continue
    dst = OUT / cid
    if dst.exists(): shutil.rmtree(dst)
    fdir = dst / 'files'; fdir.mkdir(parents=True)
    (dst / 'mod.txt').write_text(f'name={name}\nabout={about}\ndlc=1\n', encoding='utf-8', newline='\n')
    n = 0
    for f in sorted(src.rglob('*')):
        if not f.is_file(): continue
        rel = f.relative_to(src)
        p0 = rel.parts[0].upper()
        if p0 in ('SAVE', 'TOOLS') or rel.suffix.lower() in ('.txt', '.url', '.exe', '.dll', '.elb', '.ini'): continue
        # В архиве Just Rome уровни 1-5 заменены 5-байтовыми заглушками: пропускаем их, чтобы брались из основной игры
        if cid == 'beta-rome' and f.stat().st_size < 32 and rel.suffix.upper() == '.KWN': continue
        # Пропускаем чужую многоязычную речь и LLOC из европейских архивов, чтобы не перекрывать ru-voice
        if is_speech_or_lloc(rel): continue
        if ksx and rel.suffix.upper() == '.KSX': rel = rel.with_suffix('.KWN')
        # Пропускаем файлы, байт-в-байт совпадающие с оригинальной игрой (экономит >300 МБ на Unfair XXL)
        gf = ROOT / 'gamedata/asterix-xxl/game' / rel
        if not gf.exists():
            cand = ROOT / 'gamedata/asterix-xxl/game' / Path(*[x.upper() for x in rel.parts])
            if cand.exists(): gf = cand
        if gf.exists() and gf.stat().st_size == f.stat().st_size and gf.read_bytes() == f.read_bytes(): continue
        put(f, fdir / rel); n += 1
    # Cesar's Challenge использует на 1-м уровне реплики торговца из 5-го уровня оригинала: берём их из ru-voice
    if cid == 'cesar-challenge':
        vsrc = RUV if (RUV / 'LVL005/WINAS/SPEECH/0').exists() else ROOT / 'gamedata/asterix-xxl/game'
        for rws in sorted((vsrc / 'LVL005/WINAS/SPEECH/0').glob('0_WIN*.RWS')):
            put(rws, fdir / 'LVL001/WINAS/SPEECH/0' / rws.name); n += 1
        for ll in sorted((vsrc / 'LVL005').glob('*LLOC05.KWN')):
            put(ll, fdir / 'LVL001' / ll.name.replace('LLOC05', 'LLOC01')); n += 1
    # Накладываем русский перевод и русскую озвучку новых реплик
    if ru.exists():
        for f in sorted(ru.rglob('*')):
            if not f.is_file(): continue
            rel = f.relative_to(ru)
            if ksx and rel.suffix.upper() == '.KSX': rel = rel.with_suffix('.KWN')
            put(f, fdir / rel); n += 1
    g1 = fdir / '01GLOC.KWN'
    if g1.exists():
        for i in (0, 2, 3, 4): put(g1, fdir / f'0{i}GLOC.KWN')
    mb = sum(f.stat().st_size for f in fdir.rglob('*') if f.is_file()) / (1 << 20)
    print(f'готово {cid}: {n} файлов, {mb:.1f} МБ -> {dst}')
    # Полный Cesar's Challenge в память New 3DS не помещается: рядом кладётся облегчённая копия (mem=96 – бережливый режим порта)
    if cid == 'cesar-challenge':
        small = OUT.parent / (OUT.name + '-3ds') / cid
        for f in dst.rglob('*'):
            if f.is_file(): put(f, small / f.relative_to(dst))
        (small / 'mod.txt').unlink(); (small / 'mod.txt').write_text(f'name={name}\nabout={about}\ndlc=1\nmem=96\n', encoding='utf-8', newline='\n')
        L = [str(f.relative_to(fdir)) for f in (fdir / 'LVL001').glob('*.KWN') if 'LLOC' not in f.name]; L.sort(key=lambda n: -(fdir / n).stat().st_size)
        P = [subprocess.Popen([sys.executable, str(ROOT / 'tools/mods_slim.py'), str(fdir), str(small / 'files'), *L[i::3]], env={**os.environ, 'OPT': '0', 'KEEP': '.35', 'ERR': '.01'}) for i in range(3)]
        if any([q.wait() for q in P]): sys.exit("облегчить Cesar's Challenge не удалось")
        print(f'готово для консоли -> {small}')
