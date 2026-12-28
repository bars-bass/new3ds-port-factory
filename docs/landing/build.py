"""python docs/landing/build.py — builds docs/index.html, a page per port in docs/games, sitemap.xml and llms.txt from ports.json and template.html.
With --check it writes nothing and verifies: the page is fresh, images and linked files/headings exist,
all three languages (en, uk, ru) are filled in, no 'Russian' inserts remain, and all .md files are in English."""
import json, re, sys
import pages
from html import escape
from pathlib import Path

sys.stdout.reconfigure(encoding='utf-8')
HERE = Path(__file__).resolve().parent
DOCS = HERE.parent
ROOT = DOCS.parent
D = json.loads((HERE / 'ports.json').read_text(encoding='utf-8'))
BLOB = D['repo'] + '/blob/main/'

STATUS = {
    'console': ('Runs on the console', 'Запускається на консолі', 'Запускается на консоли'),
    'emulator': ('Playable in the emulator', 'Працює в емуляторі', 'Играется в эмуляторе'),
    'work': ('In progress, playable in the emulator', 'У роботі, працює в емуляторі', 'В работе, играется в эмуляторе'),
    'plan': ('Planned', 'У планах', 'В планах'),
}
SHORT_STATUS = {
    'console': ('on console', 'на консолі', 'на консоли'),
    'emulator': ('in emulator', 'в емуляторі', 'в эмуляторе'),
    'work': ('in progress', 'у роботі', 'в работе'),
    'plan': ('planned', 'у планах', 'в планах'),
}
ROWS = (
    ('whole', 'Whole game?', 'Вся гра?', 'Вся игра?'),
    ('source', 'Comes from', 'Звідки', 'Откуда'),
    ('tested', 'Tested', 'Перевірено', 'Проверено'),
    ('missing', 'Missing', 'Чого немає', 'Чего нет'),
)
err = []


def t(en, uk, ru):
    return (
        f'<span class="en" lang="en">{en}</span>'
        f'<span class="uk" lang="uk">{uk}</span>'
        f'<span class="ru" lang="ru">{ru}</span>'
    )


def tr(p, key):
    v = p[key]
    for code in ('en', 'uk', 'ru'):
        if not v.get(code):
            err.append(f"{p['id']}: {key} missing '{code}'")
    return t(v.get('en', ''), v.get('uk', ''), v.get('ru', ''))


def link(p, key):
    path = p[key].split('#')[0]
    if not (ROOT / path).is_file():
        err.append(f"{p['id']}: missing file {path}")
    elif '#' in p[key]:
        heads = re.findall(r'(?m)^#+ (.+)$', (ROOT / path).read_text(encoding='utf-8'))
        slugs = [re.sub(r'[^\w\- ]', '', h.lower()).strip().replace(' ', '-') for h in heads]
        if p[key].split('#')[1] not in slugs:
            err.append(f"{p['id']}: missing section {p[key]}")
    return escape(BLOB + p[key])


def img(p, n):
    if not (DOCS / 'img' / f'{n}.webp').is_file():
        err.append(f"{p['id']}: missing image {n}.webp")
    return f'img/{n}.webp'


# Placeholder art for a planned game without port screenshots yet
MOON = (
    '<svg {a} viewBox="0 0 400 240" preserveAspectRatio="xMidYMid slice" role="img" aria-label="{alt}">'
    '<rect width="400" height="240" fill="#101a26"/>'
    '<circle cx="286" cy="78" r="38" fill="#e9e3c8"/>'
    '<path d="M0 150l46-22 38 14 52-34 44 30 58-20 50 26 60-18 52 22v92H0z" fill="#1b2b38"/>'
    '<path d="M0 188c60-14 120 8 190-2s140-12 210 4v50H0z" fill="#0b131b"/>'
    '<path d="M248 200h76M262 210h48M274 220h24" stroke="#e9e3c8" stroke-width="3" stroke-linecap="round" opacity=".5"/>'
    '<path d="M66 196V96m0 34L40 104m26 44l30-30m-30-6l14-20m-14 6L54 76" stroke="#0b131b" stroke-width="7" stroke-linecap="round" fill="none"/></svg>'
)

top, low, cards = [], [], []
for i, p in enumerate(D['ports']):
    for code in ('en', 'uk', 'ru'):
        if not p['alt'].get(code):
            err.append(f"{p['id']}: alt missing '{code}'")
    alt = escape(p['alt'].get('en', ''))
    on = ' on' if i == 0 else ''
    st_en, st_uk, st_ru = STATUS[p['status']]
    if p['images']:
        top.append(f'<img class="s{on}" data-for="{p["id"]}" src="{img(p, p["images"][0])}" width="400" height="240" alt="{alt}">')
    else:
        top.append(MOON.format(a=f'class="s{on}" data-for="{p["id"]}"', alt=alt))
    word = SHORT_STATUS[p['status']]
    low.append(
        f'<button type="button" data-game="{p["id"]}" aria-pressed="{"true" if i == 0 else "false"}">'
        f'{escape(p["short"])}<small>{t(*word)}</small></button>'
    )
    pic = (
        f'<img class="shot" src="{img(p, p["images"][0])}" width="400" height="240" alt="{alt}" loading="lazy">'
        if p['images']
        else MOON.format(a='class="shot"', alt=alt)
    )
    if len(p['images']) > 1:
        pic += '<div class="thumbs">' + ''.join(
            f'<button type="button" data-shot="{img(p, n)}" aria-pressed="{"true" if k == 0 else "false"}" aria-label="{escape(p["title"])}: {k + 1}">'
            f'<img src="{img(p, n)}" width="400" height="240" alt="" loading="lazy"></button>'
            for k, n in enumerate(p['images'])
        ) + '</div>'
    rows = ''.join(
        f'<dt>{t(e, u, r)}</dt><dd>{"<b>" + tr(p, k) + "</b>" if k == "whole" else tr(p, k)}</dd>'
        for k, e, u, r in ROWS
        if p.get(k)
    )
    links = f'<a href="{link(p, "guide")}">{tr(p, "guide_label")}</a>' + (
        f'<a href="{link(p, "readme")}">{t("About the port", "Усе про порт", "Всё о порте")}</a>'
        if p['readme']
        else ''
    )
    if p['id'] in pages.SLUG:
        links += ''.join(f'<a class="{l}" lang="{l}" href="{pages.path(l, pages.SLUG[p["id"]])}">{w}</a>' for l, w in (('en', 'Port page'), ('uk', 'Сторінка порту'), ('ru', 'Страница порта')))
    cards.append(
        f'<article class="card" id="{p["id"]}">{pic}<div class="body"><h3>{escape(p["title"])}</h3>'
        f'<p class="meta">{p["year"]} · {escape(p["platform"])} · {escape(p["studio"])}</p>'
        f'<div class="st {p["status"]}">{t(st_en, st_uk, st_ru)}</div>'
        f'<p>{tr(p, "about")}</p><dl>{rows}</dl><div class="links">{links}</div></div></article>'
    )

V = {
    'hero_top': ''.join(top),
    'hero_low': ''.join(low),
    'cards': '\n'.join(cards),
    'updated': D['updated'],
    'seo': pages.index_head(D),
    'repo': D['repo'],
    'blob': BLOB,
    'key': ''.join(f'<span class="st {k}">{t(*v)}</span>' for k, v in STATUS.items()),
}
s = (HERE / 'template.html').read_text(encoding='utf-8')
s = s.replace('{{updated}}', D['updated'])
s = re.sub(r'\{\{t:([^|{}]+)\|([^|{}]+)\|([^{}]+)\}\}', lambda m: t(m[1], m[2], m[3]), s)
s = re.sub(r'\{\{(\w+)\}\}', lambda m: V[m[1]], s)
if '{{' in s:
    err.append('unreplaced placeholder left in template')
if re.search(r'\bRussian\b', s, re.I):
    err.append('docs/index.html must not contain "Russian"')
used = {n for p in D['ports'] for n in p['images']}
err += [f'unused image {f.name}' for f in (DOCS / 'img').glob('*.webp') if f.stem not in used]
err += [
    f'port {d.name} exists in ports/ but is missing from the page'
    for d in (ROOT / 'ports').iterdir()
    if d.is_dir() and not any((p['readme'] or '').startswith(f'ports/{d.name}/') for p in D['ports'])
]

# Verify README anchor referenced in template
readme_heads = re.findall(r'(?m)^#+ (.+)$', (ROOT / 'README.md').read_text(encoding='utf-8'))
readme_slugs = [re.sub(r'[^\w\- ]', '', h.lower()).strip().replace(' ', '-') for h in readme_heads]
for m in re.finditer(re.escape(D['repo']) + r'#([\w\-]+)', s):
    if m[1] not in readme_slugs:
        err.append(f'missing README section #{m[1]}')

# Verify all repository .md files (excluding third_party submodules) contain no Cyrillic
cyr = re.compile(r'[А-Яа-яЁёІіЇїЄєҐґ]')
for md in sorted(ROOT.rglob('*.md')):
    rel = md.relative_to(ROOT)
    if rel.parts[0] in ('third_party', '.git', 'build'):
        continue
    if cyr.search(md.read_text(encoding='utf-8')):
        err.append(f'markdown file contains Cyrillic: {rel.as_posix()}')

out = {'index.html': s, **pages.build(D, STATUS)}
for n, x in out.items():
    if re.search(r'\bRussian\b', x, re.I):
        err.append(f'docs/{n} must not contain "Russian"')
    for h in re.findall(r'(?:href|src)="(?!https?:|#|data:)([^"#]+)', x):
        f = ((DOCS / n).parent / h).resolve()
        if not f.is_file() and f.relative_to(DOCS.resolve()).as_posix() not in out:
            err.append(f'docs/{n}: broken link {h}')
    if '--check' in sys.argv and (not (DOCS / n).is_file() or (DOCS / n).read_text(encoding='utf-8') != x):
        err.append(f'docs/{n} is stale: run python docs/landing/build.py')
if err:
    sys.exit('ERROR:\n' + '\n'.join(err))
if '--check' not in sys.argv:
    for n, x in out.items():
        (DOCS / n).parent.mkdir(parents=True, exist_ok=True)
        (DOCS / n).write_text(x, encoding='utf-8', newline='\n')
print(f"ok: {len(D['ports'])} cards, {len(s) >> 10} KB, {len(out) - 3} port pages")
