"""python ports/gt4/fetch.py – исходник GT4 Revisited (MIT) на закреплённом коммите в tools/_src и наши патчи поверх.
Патчи: patches/gt3r.patch – для подмодуля engine/gt3r, patches/gt4r.patch – для самого GT4 Revisited (если есть)."""
import subprocess, sys
from pathlib import Path
here = Path(__file__).resolve().parent; s = here.parents[1] / 'tools/_src/GT4-revisited'
import urllib.request
font = here.parents[1] / 'tools/_src/font'; font.mkdir(parents=True, exist_ok=True) # Russo One, лицензия OFL
for n in ('RussoOne-Regular.ttf', 'OFL.txt'):
    if not (font / n).exists(): urllib.request.urlretrieve(f'https://github.com/google/fonts/raw/main/ofl/russoone/{n}', font / n)
lz = here.parents[1] / 'tools/_src/lz4'; lz.mkdir(parents=True, exist_ok=True) # распаковка данных игры: LZ4 1.10.0, лицензия BSD-2
for n in ('lz4.c', 'lz4.h', 'LICENSE'):
    if not (lz / n).exists(): urllib.request.urlretrieve(f'https://raw.githubusercontent.com/lz4/lz4/v1.10.0/lib/{n}', lz / n)
URL, REV, SUB = 'https://github.com/matt-pulsipher/GT4-revisited', '2be85efd214ff5063f8c48e46422cd320e8766e4', '919050598d483c60267a29f873cc86664db73e6b'
def git(*a, d=s): return subprocess.run(['git', '-C', str(d), *a], check=True, capture_output=True, text=True).stdout.strip()
if (s / 'CMakeLists.txt').exists(): sys.exit(f'{s} уже есть, не трогаю')
s.mkdir(parents=True, exist_ok=True)
git('init', '-q'); git('config', 'core.longpaths', 'true'); git('config', 'core.autocrlf', 'false'); git('remote', 'add', 'origin', URL)
git('fetch', '-q', '--depth', '1', 'origin', REV); git('checkout', '-q', 'FETCH_HEAD'); git('submodule', 'update', '--init', '--depth', '1', 'engine/gt3r')
assert git('rev-parse', 'HEAD') == REV and git('rev-parse', 'HEAD', d=s / 'engine/gt3r') == SUB
for f, d in (('gt3r', s / 'engine/gt3r'), ('gt4r', s)):
    p = here / f'patches/{f}.patch'
    if p.exists() and p.stat().st_size: git('apply', '--whitespace=nowarn', str(p), d=d); print('наложен', p.name)
