"""python tools/speech_text.py ПАПКА_ИГРЫ lines.json ВЫХОД.json — распознаёт оригинальные (английские) реплики, чтобы сверить порядок с субтитрами. Нужен tools/_venv_voice. Звук не проигрывается."""
import json, sys
from pathlib import Path
import numpy as np
from scipy.signal import resample_poly
from faster_whisper import WhisperModel
sys.path.insert(0, str(Path(__file__).parent)); from rws2wav import segments
g = Path(sys.argv[1]); L = json.loads(Path(sys.argv[2]).read_text(encoding='utf-8')); J = {}; out = {}
for o in L: J.setdefault(g / f"LVL{o['level']:03}/WINAS/SPEECH/0/0_WIN{o['talk']}.RWS", []).append(o)
m = WhisperModel('base.en', device='cpu', compute_type='int8', cpu_threads=6, download_root='build/voice/whisper'); seen = {}
for f, v in J.items():
    for o, (*_, x) in zip(v, segments(f)):
        k = x.tobytes()
        if k not in seen: seen[k] = ' '.join(s.text.strip() for s in m.transcribe(resample_poly(x / 32768, 160, 441).astype('f4'), beam_size=1, language='en', condition_on_previous_text=False)[0])
        out[o['id']] = seen[k]
Path(sys.argv[3]).write_text(json.dumps(out, ensure_ascii=False, indent=0), encoding='utf-8'); print(len(out), 'реплик,', len(seen), 'разных')
