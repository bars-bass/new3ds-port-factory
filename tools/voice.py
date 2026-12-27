"""Русская озвучка XXL новыми голосами (Silero v5_cis_base, лицензия MIT). Голоса актёров не копируются.
tools/_venv_voice/Scripts/python tools/voice.py ПАПКА_ИГРЫ lines.json ports/asterix-xxl/voice-cast.json ВЫХОД [начало номера ...] — WAV 44100 Гц. Ничего не проигрывает."""
import json, re, sys, wave
from pathlib import Path
import numpy as np
sys.path.insert(0, str(Path(__file__).parent))
NUM = {'2': 'два', '3': 'три', '5': 'пять', '7': 'семь', '10': 'десять', '30': 'тридцать'}
KEY = {'\ue000': 'действия', '\ue001': 'Догматикса', '\ue002': 'прыжка'}
def spoken(s, over, cast):
    """текст субтитра -> как это произнести"""
    if over: return over
    for a, b in cast['fix']: s = s.replace(a, b)
    for k, v in KEY.items(): s = s.replace(k, v)
    s = re.sub(r'\d+', lambda m: NUM[m[0]], s); s = re.sub(r'\s+', ' ', s.replace('"', '').replace('/', ' ')).strip()
    out = []; new = True                                    # обычный регистр: по нему модель ставит паузы и ударения
    for w in re.findall(r'\S+|\s+', s):
        t = w.lower(); out.append(t[:1].upper() + t[1:] if new and t.strip() else t); new = w[-1:] in '.!?' if w.strip() else new
    s = ''.join(out)
    for n in ('Астерикс', 'Обеликс', 'Догматикс', 'Починикс', 'Цезар', 'Рим', 'Галли', 'Панаце', 'Гериатрикс'): s = re.sub(rf'\b{n.lower()}', n, s)
    return s
def wav(p, x, r=44100):
    w = wave.open(str(p), 'wb'); w.setparams((1, 2, r, 0, 'NONE', '')); w.writeframes(np.asarray(x, '<i2').tobytes()); w.close()
def trim(x, r):
    e = np.sqrt(np.convolve(x ** 2, np.ones(r // 100) / (r // 100), 'same')); k = np.flatnonzero(e > .012 * max(e.max(), 1e-6) + 1e-4); return x[max(0, k[0] - r // 50):k[-1] + r // 12] if len(k) else x
class Voice:
    def __init__(s, model):
        import torch
        from silero_stress import load_accentor
        torch.set_num_threads(4); s.t = torch; s.m = torch.package.PackageImporter(str(model)).load_pickle('tts_models', 'model'); s.m.to(torch.device('cpu')); s.a = load_accentor()
    def say(s, text, spk, tone, stress=None, rate='medium'):
        """tone – во сколько раз поднять голос вместе с тембром (темп меняется так же); rate – темп речи самой модели"""
        from scipy.signal import resample_poly
        from fractions import Fraction
        from xml.sax.saxutils import escape
        t = s.a(text)
        for k, v in (stress or {}).items(): t = re.sub(k, v, t, flags=re.I)
        x = s.m.apply_tts(ssml_text=f'<speak><prosody rate="{rate}">{escape(t)}</prosody></speak>', speaker=spk, sample_rate=48000).numpy().astype('f8'); f = Fraction(44100 / 48000 / tone).limit_denominator(400); x = trim(resample_poly(x, f.numerator, f.denominator), 44100)
        return x, t
def level(x, ref):
    """громкость как у оригинальной реплики, без перегруза"""
    a = np.sqrt((x[abs(x) > .02 * abs(x).max()] ** 2).mean()); r = np.sqrt((ref[abs(ref) > .02 * abs(ref).max()] ** 2).mean()); y = x * r / a; k = abs(y).max() / 30000
    return np.tanh(y / 30000) * 30000 if k > 1 else y
def cast_of(o, cast):
    c = cast['lines'].get(f"{o['level']}-{o['talk']:02}"); return c and cast['heroes'][c if len(c) == 1 else c[o['seg']]]
def main():
    """делает WAV на каждую разную пару «строка + герой» и длительности; готовое не пересчитывает"""
    from rws2wav import segments
    G, lines, castf, out = map(Path, sys.argv[1:5]); only = sys.argv[5:]; L = json.loads(lines.read_text(encoding='utf-8')); cast = json.loads(castf.read_text(encoding='utf-8')); out.mkdir(parents=True, exist_ok=True)
    v = None; orig = {}; info = {}; first = {}
    for o in L: first.setdefault(o['text_id'], o)
    for o in L:
        if only and not any(o['id'].startswith(p) for p in only): continue
        a = first[o['text_id']]; h = cast_of(o, cast) or cast_of(a, cast) or cast['heroes'][cast['default']]; text = spoken(o['ru'], cast['say'].get(a['id']), cast); assert '%' not in text and not re.search(r'[0-9A-Za-z]', text), (o['id'], text); key = f"{o['text_id']}-{h['name']}"; f = out / f'{key}.wav'; js = out / f'{key}.json'; sig = json.dumps([text, h, cast['stress']], ensure_ascii=False)
        if not (f.exists() and js.exists() and json.loads(js.read_text(encoding='utf-8'))['sig'] == sig):
            v = v or Voice(cast['model']); k = (o['level'], o['talk']); orig.setdefault(k, None)
            if orig[k] is None: orig[k] = [x for *_, x in segments(G / f"LVL{k[0]:03}/WINAS/SPEECH/0/0_WIN{k[1]}.RWS")]
            for rate in (h.get('rate', 'medium'), 'fast', 'x-fast'):           # не длиннее оригинала больше чем на 15 % (короткие возгласы не трогаем)
                x, t = v.say(text, h['voice'], h['tone'], stress=cast['stress'], rate=rate)
                if len(x) / 44100 < max(1.6, 1.15 * o['sec']): break
            y = level(x, orig[k][o['seg']].astype(float)); wav(f, y); js.write_text(json.dumps({'sig': sig, 'sec': len(y) / 44100, 'said': t}, ensure_ascii=False), encoding='utf-8')
        info[o['id']] = {'wav': f.name, 'sec': json.loads(js.read_text(encoding='utf-8'))['sec'], 'hero': h['name'], 'text': text}
    (out / 'index.json').write_text(json.dumps(info, ensure_ascii=False, indent=0), encoding='utf-8')
    a = np.array([[i['sec'], o['sec']] for o in L if (i := info.get(o['id']))]); print(len(info), 'реплик,', len({i['wav'] for i in info.values()}), f'записей; длина к оригиналу {a[:, 0].sum() / a[:, 1].sum():.2f}, самая длинная {(a[:, 0] / a[:, 1]).max():.2f}')
if __name__ == '__main__': main()
