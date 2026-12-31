"""The machines of factory/machines.json: names in a text, what runs on what, how alike two of them are, and one key per game.
  python tools/machines.py new3ds             the row of a machine and the machines close to it
  python tools/machines.py new3ds ps2 vita    the same for several, side by side"""
import json, math, re, sys, unicodedata
from functools import lru_cache
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'factory'
_T = json.loads((DATA / 'machines.json').read_text(encoding='utf-8'))
MACHINES, DEVICES = _T['machines'], _T['devices']
DESKTOP = ('windows', 'linux', 'macos')
NEAR = 0.58                       # alike enough for a port to pass through
# What runs on a machine as it is: a New 3DS runs everything made for the 3DS.
RUNS = {'new3ds': ['3ds'], 'pc': DESKTOP, 'windows': ['pc'], 'linux': ['pc'], 'macos': ['pc'], 'gba': ['gb'], 'wii': ['gamecube'],
        'ps5': ['ps4'], 'switch2': ['switch'], 'sega32x': ['genesis'], 'megacd': ['genesis']}


def home(key):
    """A game for Windows, Linux or a Mac is a PC game."""
    return 'pc' if key in DESKTOP else key


def runs_as(target):
    return [target, *RUNS.get(target, [])]


def runs_on(made, target):
    return any(k in made for k in runs_as(target))


def name(key):
    return MACHINES.get(key, {}).get('name') or {'code': 'source code', 'game': 'the original game'}.get(key, key)


def known(key):
    """A machine whose processor is in the table: the only kind that can be compared."""
    return 'isa' in MACHINES.get(key, {})


_KEY = {w: k for k, m in MACHINES.items() for w in [*m['words'], k]}
_NAMES = re.compile(r'(?<![^\W_])(?:' + '|'.join(re.escape(w) for w in sorted(_KEY, key=len, reverse=True)) + r')(?![^\W_])', re.I)


def machines_in(text):
    """Machine keys a text names, where a machine is expected ("PC (Windows)", "Nintendo 64"); the longest name wins, each once."""
    return list(dict.fromkeys(_KEY[m[0].lower()] for m in _NAMES.finditer(str(text or ''))))


def machine_key(text):
    """One machine for what a person typed, or None."""
    low = str(text or '').strip().lower()
    return low if low in MACHINES else next(iter(machines_in(low)), None)


def similarity(a, b):
    """0 to 1: processor family, byte order, word size, graphics, memory, speed."""
    if not known(a) or not known(b): return 0.0
    if a == b: return 1.0
    x, y = MACHINES[a], MACHINES[b]
    near = lambda p, q: 1 - min(1, abs(math.log2(p / q)) / 5)
    return (0.3 * (x['isa'] == y['isa']) + 0.1 * (x['big'] == y['big']) + 0.05 * (x['bits'] == y['bits']) + 0.2 * (1 - abs(x['gfx'] - y['gfx']) / 3)
            + 0.2 * near(x['ram'], y['ram']) + 0.15 * near(x['mhz'] * math.sqrt(x['cores']), y['mhz'] * math.sqrt(y['cores'])))


@lru_cache(None)
def neighbours(target):
    return sorted((k for k in MACHINES if k != target and similarity(k, target) >= NEAR), key=lambda k: -similarity(k, target))


def typical(key):
    """The device a platform is judged by when it is no single machine (a phone, a PC); None for a console."""
    return next((d for d in DEVICES.get(key, []) if d.get('typical')), None)


_ROMAN = {'ii': '2', 'iii': '3', 'iv': '4', 'v': '5', 'vi': '6', 'vii': '7', 'viii': '8', 'ix': '9'}
_NOISE = set('the a an port ports homebrew native unofficial fan edition game hd remastered recomp decomp for to of and'.split())


def game_key(title):
    """"The Legend of Zelda: Ocarina of Time" and "Legend of Zelda - Ocarina Of Time" are one game."""
    s = ''.join(c for c in unicodedata.normalize('NFKD', str(title or '')) if not unicodedata.combining(c)).lower()
    words = [w for w in re.split(r'[\W_]+', re.sub("['’`]", '', s)) if w]
    kept = [w for w in words if w not in _NOISE]
    return ''.join(_ROMAN.get(w, w) if i else w for i, w in enumerate(kept or words))[:120]


def same_game(title, key):
    """By the whole name, or by the name before the subtitle ("The Witcher 3" of "The Witcher 3: Wild Hunt")."""
    return bool(key) and key in (game_key(title), game_key(re.split(r': | – | - ', str(title))[0]))


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    if len(sys.argv) < 2 or sys.argv[1] in ('-h', '--help'): print(__doc__); return 0
    for word in sys.argv[1:]:
        k = machine_key(word)
        if not k: print(f'{word}: not in factory/machines.json. Add a row with its source first: .claude/skills/port-factory/targets.md'); return 1
        m = MACHINES[k]
        print(f'{k}: {m["name"]}')
        for f in ('cpu', 'mhz', 'ram', 'ram_basis', 'app_ram', 'video', 'gpu', 'gfx', 'power', 'power_basis', 'api', 'screen', 'input', 'storage', 'note', 'source'):
            if f in m: print(f'  {f}: {m[f]}')
        for d in DEVICES.get(k, []): print(f'  device: {d["name"]}, {d["gpu"]}, {d["memory"]}' + (' (typical)' if d.get('typical') else ''))
        print('  close to: ' + (', '.join(f'{n} {similarity(k, n):.2f}' for n in neighbours(k)[:8]) or 'nothing in the table'))
    return 0


if __name__ == '__main__': sys.exit(main())
