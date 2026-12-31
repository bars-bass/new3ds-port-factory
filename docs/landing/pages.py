"""Separate pages for every port (docs/games, in en, uk, ru), sitemap.xml, llms.txt and page metadata.
Search engines and assistants read these: one page answers one question, "is there a 3DS port of this game?".
Everything comes from ports.json, so the pages never promise more than the cards. Called from build.py."""
import json, re
from html import escape

SITE = 'https://bars-bass.github.io/new3ds-port-factory/'
SLUG = {
    'xxl': 'asterix-obelix-xxl-3ds', 'xxl2': 'asterix-obelix-xxl-2-3ds', 'olympic': 'asterix-olympic-games-3ds',
    'gt4': 'gran-turismo-4-3ds', 'burnout3': 'burnout-3-takedown-3ds',
}
HUB = 'asterix-3ds-ports'
ASTERIX = ('xxl', 'xxl2', 'olympic')
LANGS = {'en': 'English', 'uk': 'Українська', 'ru': 'Русский'}
# Names people type in Cyrillic
LOCAL = {
    'uk': {'xxl': 'Астерікс та Обелікс XXL', 'xxl2': 'Астерікс та Обелікс XXL 2', 'olympic': 'Астерікс на Олімпійських іграх'},
    'ru': {'xxl': 'Астерикс и Обеликс XXL', 'xxl2': 'Астерикс и Обеликс XXL 2', 'olympic': 'Астерикс на Олимпийских играх'},
}
T = {
    'en': dict(title='{g} on Nintendo 3DS: fan port for New 3DS', h1='{g}: port for New Nintendo 3DS',
        q1='Is there a 3DS port of {g}?', a1='Yes, an unofficial fan port for the New Nintendo 3DS from the New 3DS Port Factory project. Status: {s}.',
        q2='Can I download a CIA?', a2='No. The project publishes code and instructions only, without game files. You build the CIA from your own legal copy of the game.', a2x='No. The project publishes only its own 3DS layer, without game files and without the game code from the Vita port: that code has no licence. So the CIA cannot be built from this repository yet.',
        q3='Does it run on an old 3DS or 2DS?', a3='It is made for the New Nintendo 3DS and New 2DS family: the older models have a slower processor and less memory.',
        whole='Whole game?', source='Comes from', tested='Tested', missing='Missing', qa='Questions', guide='How to build', readme='About the port', code='Source code on GitHub', all='All ports', upd='Updated',
        hub='Asterix games on Nintendo 3DS: XXL, XXL 2, Olympic Games', hubh='Asterix ports for New Nintendo 3DS',
        hubd='Unofficial fan ports of three Asterix games for the New Nintendo 3DS: Asterix & Obelix XXL, XXL 2: Mission Las Vegum and Asterix at the Olympic Games. Status, screenshots and how to build them.',
        note='Unofficial fan project, not affiliated with the rights holders or Nintendo.'),
    'uk': dict(title='{g} на Nintendo 3DS: фанатський порт для New 3DS', h1='{g}: порт для New Nintendo 3DS',
        q1='Чи є порт {g} на 3DS?', a1='Так, це неофіційний фанатський порт для New Nintendo 3DS із проєкту New 3DS Port Factory. Стан: {s}.',
        q2='Чи можна завантажити CIA?', a2='Ні. Проєкт публікує лише код та інструкції, без файлів гри. CIA ви збираєте зі своєї законної копії гри.', a2x='Ні. Проєкт публікує лише власний шар для 3DS, без файлів гри та без коду гри з порту для Vita: він не має ліцензії. Тому зібрати CIA з цього репозиторію поки не можна.',
        q3='Чи працює на старій 3DS або 2DS?', a3='Порт зроблено для New Nintendo 3DS та New 2DS: у старих моделей повільніший процесор і менше пам’яті.',
        whole='Вся гра?', source='Звідки', tested='Перевірено', missing='Чого немає', qa='Запитання', guide='Як зібрати', readme='Усе про порт', code='Код на GitHub', all='Усі порти', upd='Оновлено',
        hub='Ігри про Астерікса на Nintendo 3DS: XXL, XXL 2, Олімпійські ігри', hubh='Порти Астерікса на New Nintendo 3DS',
        hubd='Неофіційні фанатські порти трьох ігор про Астерікса для New Nintendo 3DS: Asterix & Obelix XXL, XXL 2: Mission Las Vegum та Asterix at the Olympic Games. Стан, знімки та збирання.',
        note='Неофіційний фанатський проєкт, не пов’язаний із правовласниками чи Nintendo.'),
    'ru': dict(title='{g} на Nintendo 3DS: фанатский порт для New 3DS', h1='{g}: порт для New Nintendo 3DS',
        q1='Есть ли порт {g} на 3DS?', a1='Да, это неофициальный фанатский порт для New Nintendo 3DS из проекта New 3DS Port Factory. Состояние: {s}.',
        q2='Можно ли скачать CIA?', a2='Нет. Проект публикует только код и инструкции, без файлов игры. CIA вы собираете из своей законной копии игры.', a2x='Нет. Проект публикует только свой слой для 3DS, без файлов игры и без кода игры из порта для Vita: у него нет лицензии. Поэтому собрать CIA из этого репозитория пока нельзя.',
        q3='Работает ли на старой 3DS или 2DS?', a3='Порт сделан для New Nintendo 3DS и New 2DS: у старых моделей процессор медленнее и меньше памяти.',
        whole='Вся игра?', source='Откуда', tested='Проверено', missing='Чего нет', qa='Вопросы', guide='Как собрать', readme='Всё о порте', code='Код на GitHub', all='Все порты', upd='Обновлено',
        hub='Игры про Астерикса на Nintendo 3DS: XXL, XXL 2, Олимпийские игры', hubh='Порты Астерикса на New Nintendo 3DS',
        hubd='Неофициальные фанатские порты трёх игр про Астерикса для New Nintendo 3DS: Asterix & Obelix XXL, XXL 2: Mission Las Vegum и Asterix at the Olympic Games. Состояние, снимки и сборка.',
        note='Неофициальный фанатский проект, не связан с правообладателями и Nintendo.'),
}
CSS = '''@font-face{font-family:Rounded;font-weight:400;font-display:swap;src:url(R/fonts/rounded-Medium.woff2) format("woff2")}
@font-face{font-family:Rounded;font-weight:800;font-display:swap;src:url(R/fonts/rounded-ExtraBold.woff2) format("woff2")}
:root{--bg:#eceef2;--card:#fff;--ink:#1b1d24;--soft:#565b69;--line:#d5d9e1;--link:#1f4fc4;color-scheme:light dark}
@media (prefers-color-scheme:dark){:root{--bg:#15161b;--card:#20222a;--ink:#eef0f5;--soft:#a9afbf;--line:#343845;--link:#8fb2ff}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:400 17px/1.6 Rounded,"Segoe UI",system-ui,sans-serif}
main,nav,footer{max-width:860px;margin:0 auto;padding:0 20px}nav{display:flex;flex-wrap:wrap;gap:8px 18px;padding-top:20px}nav a:first-child{margin-right:auto}
a{color:var(--link);text-underline-offset:3px}h1,h2,h3{font-weight:800;line-height:1.2;text-wrap:balance}h1{font-size:clamp(28px,5vw,42px);margin:28px 0 8px}h2{font-size:25px;margin:36px 0 8px}h3{font-size:19px;margin:20px 0 2px}
p{margin:0 0 12px}.soft,footer{color:var(--soft)}.st{font-weight:800}.shots{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:12px;margin:20px 0}.shots img{width:100%;height:auto;border-radius:10px;display:block}
dl{display:grid;grid-template-columns:minmax(110px,160px) 1fr;gap:8px 16px;background:var(--card);border:1px solid var(--line);border-radius:14px;padding:18px;margin:20px 0}dt{color:var(--soft)}dd{margin:0}
.links{display:flex;flex-wrap:wrap;gap:8px 20px}footer{padding-top:28px;padding-bottom:40px;font-size:15px}@media(max-width:520px){dl{grid-template-columns:1fr;gap:2px}dd{margin-bottom:10px}}'''

plain = lambda s: re.sub(r'<[^>]+>', '', s)
path = lambda lang, slug: ('' if lang == 'en' else lang + '/') + f'games/{slug}.html'
ld = lambda o: '<script type="application/ld+json">' + json.dumps(o, ensure_ascii=False).replace('</', '<\\/') + '</script>'


def head(lang, slug, title, desc, image, data):
    up = '..' if lang == 'en' else '../..'
    alt = ''.join(f'<link rel="alternate" hreflang="{l}" href="{SITE}{path(l, slug)}">\n' for l in LANGS)
    nav = f'<nav><a href="{up}/index.html">New 3DS Port Factory</a>' + ''.join(
        f'<b lang="{l}">{n}</b>' if l == lang else f'<a href="{up}/{path(l, slug)}" hreflang="{l}" lang="{l}">{n}</a>' for l, n in LANGS.items()) + '</nav>'
    return f'''<!doctype html>
<html lang="{lang}">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>{escape(title)}</title>
<meta name="description" content="{escape(desc)}">
<link rel="canonical" href="{SITE}{path(lang, slug)}">
{alt}<link rel="alternate" hreflang="x-default" href="{SITE}{path('en', slug)}">
<meta property="og:type" content="article">
<meta property="og:title" content="{escape(title)}">
<meta property="og:description" content="{escape(desc)}">
<meta property="og:url" content="{SITE}{path(lang, slug)}">
<meta property="og:image" content="{SITE}img/{image}.webp">
{ld(data)}
<!-- Generated by docs/landing/build.py from ports.json -->
<style>
{CSS.replace('R/', up + '/')}
</style>
</head>
<body>
{nav}
<main>
'''


def build(D, STATUS):
    """-> {path inside docs: text}"""
    out, P = {}, {p['id']: p for p in D['ports']}
    repo, blob = D['repo'], D['repo'] + '/blob/main/'
    day = '-'.join(reversed(D['updated'].split('.')))
    for n, lang in enumerate(LANGS):
        W = T[lang]
        up = '..' if lang == 'en' else '../..'
        low = lambda s: s[0].lower() + s[1:]
        foot = lambda: f'</main>\n<footer><p>{W["note"]}</p><p>{W["upd"]}: <time datetime="{day}">{D["updated"]}</time></p></footer>\n</body>\n</html>\n'
        shots = lambda p, k=9: '<div class="shots">' + ''.join(f'<img src="{up}/img/{i}.webp" width="800" height="480" alt="{escape(p["title"])}, New 3DS: {escape(p["alt"][lang])}">' for i in p['images'][:k]) + '</div>'
        for i, slug in SLUG.items():
            p = P[i]
            st = STATUS[p['status']][n]
            local = LOCAL.get(lang, {}).get(i)
            g = p['title'] + (f' ({local})' if local else '')
            desc = W['a1'].format(s=low(st)) + ' ' + plain(p['about'][lang]).split('. ')[0].rstrip('.') + '.'
            faq = [(W['q1'].format(g=p['title']), W['a1'].format(s=low(st)) + ' ' + plain(p['tested'][lang]).rstrip('.') + '.'), (W['q2'], W['a2x' if i == 'burnout3' else 'a2']), (W['q3'], W['a3'])]
            data = [
                {'@context': 'https://schema.org', '@type': 'SoftwareSourceCode', 'name': f'{p["title"]} port for New Nintendo 3DS', 'description': desc, 'codeRepository': repo, 'url': SITE + path(lang, slug),
                 'runtimePlatform': 'New Nintendo 3DS', 'inLanguage': lang, 'dateModified': day, 'image': f'{SITE}img/{p["images"][0]}.webp',
                 'about': {'@type': 'VideoGame', 'name': p['title'], 'datePublished': p['year'], 'gamePlatform': p['platform'].split(' + '), 'author': {'@type': 'Organization', 'name': p['studio']}}},
                {'@context': 'https://schema.org', '@type': 'FAQPage', 'mainEntity': [{'@type': 'Question', 'name': q, 'acceptedAnswer': {'@type': 'Answer', 'text': a}} for q, a in faq]},
            ]
            rows = ''.join(f'<dt>{W[k]}</dt><dd>{p[k][lang]}</dd>' for k in ('whole', 'source', 'tested', 'missing') if p.get(k))
            more = f'<a href="{HUB}.html">{W["hubh"]}</a>' if i in ASTERIX else ''
            out[path(lang, slug)] = head(lang, slug, W['title'].format(g=p['title']), desc, p['images'][0], data) + (
                f'<h1>{escape(W["h1"].format(g=g))}</h1>\n<p class="soft">{p["year"]} · {escape(p["platform"])} · {escape(p["studio"])}</p>\n<p class="st">{st}</p>\n<p>{p["about"][lang]}</p>\n{shots(p)}\n<dl>{rows}</dl>\n'
                f'<div class="links"><a href="{escape(blob + p["guide"])}">{p["guide_label"][lang]}</a><a href="{escape(blob + p["readme"])}">{W["readme"]}</a><a href="{repo}">{W["code"]}</a>{more}<a href="{up}/index.html#{i}">{W["all"]}</a></div>\n'
                f'<h2>{W["qa"]}</h2>\n' + ''.join(f'<h3>{escape(q)}</h3><p>{escape(a)}</p>\n' for q, a in faq)) + foot()
        L = [P[i] for i in ASTERIX]
        data = {'@context': 'https://schema.org', '@type': 'ItemList', 'name': W['hub'], 'itemListElement': [{'@type': 'ListItem', 'position': k + 1, 'name': p['title'], 'url': SITE + path(lang, SLUG[p['id']])} for k, p in enumerate(L)]}
        body = f'<h1>{W["hubh"]}</h1>\n<p>{escape(W["hubd"])}</p>\n'
        for p in L:
            local = LOCAL.get(lang, {}).get(p['id'])
            body += f'<h2><a href="{SLUG[p["id"]]}.html">{escape(p["title"])}{f" ({local})" if local else ""}</a></h2>\n<p class="st">{STATUS[p["status"]][n]}</p>\n<p>{p["about"][lang]}</p>\n<p>{W["tested"]}: {p["tested"][lang]}. {W["missing"]}: {p["missing"][lang]}.</p>\n{shots(p, 3)}\n'
        body += f'<h2>{W["qa"]}</h2>\n<h3>{W["q2"]}</h3><p>{W["a2"]}</p>\n<h3>{W["q3"]}</h3><p>{W["a3"]}</p>\n<div class="links"><a href="{repo}">{W["code"]}</a><a href="{up}/index.html">{W["all"]}</a></div>\n'
        out[path(lang, HUB)] = head(lang, HUB, W['hub'], W['hubd'], 'xxl-1', data) + body + foot()
    urls = [''] + sorted(out)
    out['sitemap.xml'] = '<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n' + ''.join(f'<url><loc>{SITE}{u}</loc><lastmod>{day}</lastmod></url>\n' for u in urls) + '</urlset>\n'
    out['llms.txt'] = f'''# New 3DS Port Factory

> Unofficial fan ports of games to the New Nintendo 3DS, made with AI agents. Code and build guides only: no CIA, ROM or game files. Updated {D["updated"]}.

## Ports

''' + ''.join(f'- [{p["title"]} for New Nintendo 3DS]({SITE}{path("en", SLUG[i])}): {STATUS[p["status"]][0]}. Whole game: {plain(p["whole"]["en"])}. Tested: {plain(p["tested"]["en"])}. Missing: {plain(p["missing"]["en"])}.\n' for i, p in P.items() if i in SLUG) + f'''
## The factory

- [port-factory skill]({repo}/blob/main/.claude/skills/port-factory/SKILL.md): how an AI agent takes a game from research to a tested package for any target machine: Port Radar lookup, estimated chances, compared routes, gates with evidence, one permission file, no questions on the way. No game has gone through it from start to release yet.
- [port-3ds skill]({repo}/blob/main/.claude/skills/port-3ds/SKILL.md): the target pack for the New 3DS, with which the ports above were made.
- [Tools]({repo}/blob/main/docs/tools.md): commands. Begin with `python tools/factory.py next`.

## More

- [All three Asterix ports]({SITE}{path("en", HUB)})
- [Source code]({repo})
'''
    return out


def index_head(D):
    return f'<link rel="canonical" href="{SITE}">\n<meta property="og:url" content="{SITE}">\n<meta property="og:type" content="website">\n' + ld({
        '@context': 'https://schema.org', '@type': 'ItemList', 'name': 'Game ports for New Nintendo 3DS', 'itemListElement': [
            {'@type': 'ListItem', 'position': k + 1, 'name': f'{p["title"]} port for New Nintendo 3DS', 'url': SITE + path('en', SLUG[p['id']])} for k, p in enumerate(x for x in D['ports'] if x['id'] in SLUG)]})
