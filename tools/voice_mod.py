"""Мод с озвучкой: python tools/voice_mod.py ПАПКА_ИГРЫ lines.json ПАПКА_С_WAV ВЫХОД. Файлы игры не меняются: в моде новые копии реплик и длительностей строк."""
import json, sys, wave
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).parent)); from speech_pack import pack, lloc, encode
def load(f): w = wave.open(str(f)); assert (w.getframerate(), w.getnchannels(), w.getsampwidth()) == (44100, 1, 2); x = np.frombuffer(w.readframes(w.getnframes()), '<i2'); return f.name, len(x) / 44100, encode(x)
def main():
    g, lines, src, out = map(Path, sys.argv[1:5]); L = json.loads(lines.read_text(encoding='utf-8')); I = json.loads((src / 'index.json').read_text(encoding='utf-8')); talk = {}; sec = {}
    with ProcessPoolExecutor(4) as p: W = {n: (t, e) for n, t, e in p.map(load, sorted({src / v['wav'] for v in I.values()}), chunksize=8)}
    for o in L: talk.setdefault((o['level'], o['talk']), {})[o['seg']] = I[o['id']]
    for (l, k), s in talk.items():
        clips = []
        for j in range(len(s)):
            t, e = W[s[j]['wav']]; clips.append(e); sec.setdefault(l, {})[k, j] = t
        r = f'LVL{l:03}/WINAS/SPEECH/0/0_WIN{k}.RWS'; pack(g / r, clips, out / 'files' / r)
    n = 0
    for l, s in sec.items():
        for f in sorted((g / f'LVL{l:03}').glob('*LLOC*.KWN')): lloc(f, s, out / 'files' / f.relative_to(g)); n += 1
    (out / 'mod.txt').write_text('name=Русские голоса\nabout=Новая озвучка реплик\ngroup=Голоса\nalways=1\n', encoding='utf-8', newline='\n')
    print(len(talk), 'разговоров,', sum(map(len, talk.values())), 'реплик,', n, 'файлов длительностей,', sum(f.stat().st_size for f in out.rglob('*') if f.is_file()) >> 20, 'МБ')
if __name__ == '__main__': main()
