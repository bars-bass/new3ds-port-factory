"""python docs/landing/build.py – собирает docs/index.html из ports.json и template.html.
С ключом --check ничего не пишет, а проверяет: страница свежая, картинки и файлы из ссылок на месте, оба языка заполнены."""
import json, re, sys
from html import escape
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
HERE = Path(__file__).resolve().parent; DOCS = HERE.parent; ROOT = DOCS.parent
D = json.loads((HERE / 'ports.json').read_text(encoding='utf-8')); BLOB = D['repo'] + '/blob/main/'
STATUS = {'console': ('Запускается на консоли', 'Runs on the console'), 'emulator': ('Играется в эмуляторе', 'Playable in the emulator'),
          'work': ('В работе, играется в эмуляторе', 'In progress, playable in the emulator'), 'plan': ('В планах', 'Planned')}
ROWS = (('whole', 'Вся игра?', 'Whole game?'), ('source', 'Откуда', 'Comes from'), ('tested', 'Проверено', 'Tested'), ('missing', 'Чего нет', 'Missing'))
err = []

def t(ru, en): return f'<span class="ru" lang="ru">{ru}</span><span class="en" lang="en">{en}</span>'
def both(p, key):
    v = p[key]
    if not (v.get('ru') and v.get('en')): err.append(f"{p['id']}: {key} не на двух языках")
    return t(v.get('ru', ''), v.get('en', ''))
def link(p, key):
    path = p[key].split('#')[0]
    if not (ROOT / path).is_file(): err.append(f"{p['id']}: нет файла {path}")
    elif '#' in p[key]:
        heads = re.findall(r'(?m)^#+ (.+)$', (ROOT / path).read_text(encoding='utf-8'))
        if p[key].split('#')[1] not in [re.sub(r'[^\w\- ]', '', h.lower()).strip().replace(' ', '-') for h in heads]: err.append(f"{p['id']}: нет раздела {p[key]}")
    return escape(BLOB + p[key])
def img(p, n):
    if not (DOCS / 'img' / f'{n}.webp').is_file(): err.append(f"{p['id']}: нет картинки {n}.webp")
    return f'img/{n}.webp'
# Своя картинка для игры, у которой ещё нет кадров порта
MOON = ('<svg {a} viewBox="0 0 400 240" preserveAspectRatio="xMidYMid slice" role="img" aria-label="{alt}"><rect width="400" height="240" fill="#101a26"/>'
        '<circle cx="286" cy="78" r="38" fill="#e9e3c8"/><path d="M0 150l46-22 38 14 52-34 44 30 58-20 50 26 60-18 52 22v92H0z" fill="#1b2b38"/>'
        '<path d="M0 188c60-14 120 8 190-2s140-12 210 4v50H0z" fill="#0b131b"/><path d="M248 200h76M262 210h48M274 220h24" stroke="#e9e3c8" stroke-width="3" stroke-linecap="round" opacity=".5"/>'
        '<path d="M66 196V96m0 34L40 104m26 44l30-30m-30-6l14-20m-14 6L54 76" stroke="#0b131b" stroke-width="7" stroke-linecap="round" fill="none"/></svg>')

top, low, cards = [], [], []
for i, p in enumerate(D['ports']):
    alt = escape(p['alt']['ru'] + ' / ' + p['alt']['en']); on = ' on' if i == 0 else ''; ru, en = STATUS[p['status']]
    if p['images']: top.append(f'<img class="s{on}" data-for="{p["id"]}" src="{img(p, p["images"][0])}" width="400" height="240" alt="{alt}">')
    else: top.append(MOON.format(a=f'class="s{on}" data-for="{p["id"]}"', alt=alt))
    word = {'console': ('на консоли', 'on console'), 'emulator': ('в эмуляторе', 'in emulator'), 'work': ('в работе', 'in progress'), 'plan': ('в планах', 'planned')}[p['status']]
    low.append(f'<button type="button" data-game="{p["id"]}" aria-pressed="{"true" if i == 0 else "false"}">{escape(p["short"])}<small>{t(*word)}</small></button>')
    pic = f'<img class="shot" src="{img(p, p["images"][0])}" width="400" height="240" alt="{alt}" loading="lazy">' if p['images'] else MOON.format(a='class="shot"', alt=alt)
    if len(p['images']) > 1:
        pic += '<div class="thumbs">' + ''.join(f'<button type="button" data-shot="{img(p, n)}" aria-pressed="{"true" if k == 0 else "false"}" aria-label="{escape(p["title"])}: {k + 1}">'
                                                f'<img src="{img(p, n)}" width="400" height="240" alt="" loading="lazy"></button>' for k, n in enumerate(p['images'])) + '</div>'
    rows = ''.join(f'<dt>{t(r, e)}</dt><dd>{"<b>" + both(p, k) + "</b>" if k == "whole" else both(p, k)}</dd>' for k, r, e in ROWS if p.get(k))
    links = f'<a href="{link(p, "guide")}">{both(p, "guide_label")}</a>' + (f'<a href="{link(p, "readme")}">{t("Всё о порте", "About the port (Russian)")}</a>' if p['readme'] else '')
    cards.append(f'<article class="card" id="{p["id"]}">{pic}<div class="body"><h3>{escape(p["title"])}</h3><p class="meta">{p["year"]} · {escape(p["platform"])} · {escape(p["studio"])}</p>'
                 f'<div class="st {p["status"]}">{t(ru, en)}</div><p>{both(p, "about")}</p><dl>{rows}</dl><div class="links">{links}</div></div></article>')
V = {'hero_top': ''.join(top), 'hero_low': ''.join(low), 'cards': '\n'.join(cards), 'updated': D['updated'], 'repo': D['repo'], 'blob': BLOB,
     'key': ''.join(f'<span class="st {k}">{t(*v)}</span>' for k, v in STATUS.items())}
s = (HERE / 'template.html').read_text(encoding='utf-8')
s = s.replace('{{updated}}', D['updated'])
s = re.sub(r'\{\{t:([^|{}]+)\|([^{}]+)\}\}', lambda m: t(m[1], m[2]), s)
s = re.sub(r'\{\{(\w+)\}\}', lambda m: V[m[1]], s)
if '{{' in s: err.append('в шаблоне осталась незаменённая вставка')
used = {n for p in D['ports'] for n in p['images']}
err += [f'лишняя картинка {f.name}' for f in (DOCS / 'img').glob('*.webp') if f.stem not in used]
err += [f'порт {d.name} есть в ports/, но его нет на странице' for d in (ROOT / 'ports').iterdir() if d.is_dir() and not any((p['readme'] or '').startswith(f'ports/{d.name}/') for p in D['ports'])]
out = DOCS / 'index.html'
if '--check' in sys.argv and (not out.is_file() or out.read_text(encoding='utf-8') != s): err.append('docs/index.html устарел: запусти python docs/landing/build.py')
if err: sys.exit('ОШИБКА:\n' + '\n'.join(err))
if '--check' not in sys.argv: out.write_text(s, encoding='utf-8', newline='\n')
print(f"готово: карточек {len(D['ports'])}, {len(s) >> 10} КБ")
