"""What the outside world says about a game, with the address each fact came from: year, machines, genres, fame from Wikidata; the
memory and disk its PC edition asks for from its Steam page.
  python tools/gamefacts.py "The Witcher 3"            --json for a program
The chance needs these facts. What is not found is left out, never guessed: add it by hand with its source (tools/factory.py facts)."""
import json, re, sys
from urllib.parse import urlencode
from machines import game_key, machines_in, same_game
from radar import clean
from webget import Silent, get

WIKI, SHOP = 'https://www.wikidata.org/w/api.php?', 'https://store.steampowered.com/'
GAME = "Q7889"
GAP = 4                                           # Wikimedia asks strangers to be slow
GENRES = [('metroidvania', 'metroidvania'), ('roguelike', 'rogue-?lik|rogue-?lit|dungeon crawl'), ('horror', 'horror'), ('novel', 'visual novel|dating sim'), ('shooter', r'shoot|\bfps\b|shmup|run.and.gun'), ('platformer', 'platform'),
          ('rpg', r'role-?playing|\brpg\b'), ('strategy', r'strateg|tactic|tower defen[cs]e|\b4x\b|\bmoba\b'), ('puzzle', 'puzzle|hidden object|maze'), ('racing', 'racing|driving'), ('fighting', 'fighting|beat.?.?em|brawler'), ('rhythm', 'rhythm|music'),
          ('tabletop', r'\bcards?\b|\bboard\b|tabletop|chess|mahjong'), ('sports', 'sport|football|soccer|golf|tennis|basketball|hockey|skateboard'), ('simulation', 'simulat|management|sandbox'), ('arcade', 'arcade|pinball'), ('adventure', 'adventure'), ('action', 'action|hack.and.slash')]


def genres_of(names):
    all_ = [str(n).lower() for n in names if n]
    return [k for k, r in GENRES if any(re.search(r, n) for n in all_)][:3]


def needs_of(html):
    """{ram: MB, disk: GB} from the minimum requirements of a shop page, each only when it is told."""
    lines = re.sub(r'<[^>]+>', '', re.sub(r'(?i)</?(li|br|p|ul|h\d)\b[^>]*>', '\n', str(html or ''))).split('\n')
    def size(rule, unit):
        for l in lines:
            m = re.search(rule, l, re.I) and re.search(r'(\d+(?:[.,]\d+)?)\s*(?:(?:GB|SSD|HDD)\s+)?([GM])B', re.sub(r'(?i)\bV-?RAM\b.*', '', l), re.I)
            if m: return round(float(m[1].replace(',', '.')) * (1 if m[2].upper() == unit else 1024 if unit == 'M' else 1 / 1024), 3)
    out = {'ram': size(r'^(?!.*(?:video|graphics)).*\b(?:memory|ram)\b', 'M'), 'disk': size(r'storage|hard (?:drive|disk)|\bhdd\b|(?:free|available|disk) space', 'G')}
    return {k: v for k, v in out.items() if v}


def _values(e, p): return [v for v in ((c.get('mainsnak') or {}).get('datavalue', {}).get('value') for c in (e.get('claims') or {}).get(p, []) if c.get('rank') != 'deprecated') if v]
def _ids(e, p): return [v['id'] for v in _values(e, p) if isinstance(v, dict) and 'id' in v]


def wikidata(title, get=get):
    ask = lambda **q: get(WIKI + urlencode({'format': 'json', **q}), hours=24 * 30, gap=GAP)['body'] or {}
    found = [x['id'] for x in ask(action='wbsearchentities', search=title, language='en', type='item', limit=10).get('search', [])]
    if not found: return None
    got = ask(action='wbgetentities', ids='|'.join(found[:10]), props='claims|labels|sitelinks', languages='en|mul').get('entities', {})
    label = lambda e: next((e.get('labels', {})[k]['value'] for k in ('en', 'mul') if k in e.get('labels', {})), '')
    games = [got[i] for i in found if i in got and (GAME in _ids(got[i], 'P31') or _ids(got[i], 'P400'))]        # anything that has a platform is a program
    # The whole name before the name with a subtitle, the better known one before the other.
    e = min(games, key=lambda e: (game_key(label(e)) != game_key(title), not same_game(label(e), game_key(title)), -len(e.get('sitelinks') or {})), default=None)
    if not e or not (same_game(label(e), game_key(title)) or same_game(title, game_key(label(e)))): return None
    terms = list(dict.fromkeys(_ids(e, 'P136') + _ids(e, 'P400')))[:50]
    names = {k: label(v) for k, v in ask(action='wbgetentities', ids='|'.join(terms), props='labels', languages='en|mul').get('entities', {}).items()} if terms else {}
    years = [int(m[1]) for v in _values(e, 'P577') if (m := re.match(r'\+(\d{4})', str(v.get('time'))))]
    return {'title': clean(label(e), 100), 'year': min(years, default=None), 'platforms': list(dict.fromkeys(k for i in _ids(e, 'P400') for k in machines_in(names.get(i)))),
            'genres': genres_of(names.get(i) for i in _ids(e, 'P136')), 'fame': sum(k.endswith('wiki') and k != 'commonswiki' for k in e.get('sitelinks') or {}), 'source': 'https://www.wikidata.org/wiki/' + e['id']}


def steam(title, get=get):
    rows = (get(SHOP + 'api/storesearch/?' + urlencode({'term': title, 'l': 'english', 'cc': 'US'}), hours=24 * 30, gap=GAP)['body'] or {}).get('items', [])
    # The whole name only: "X: Remake" is another program, with other needs.
    hit = next((r for r in rows if game_key(r.get('name', '')) == game_key(title)), None)
    if not hit: return None
    page = (get(SHOP + 'api/appdetails?' + urlencode({'appids': int(hit['id']), 'filters': 'basic'}), hours=24 * 30, gap=GAP)['body'] or {}).get(str(hit['id'])) or {}
    asked = (page.get('data') or {}).get('pc_requirements')
    return {'needs': needs_of(asked.get('minimum') if isinstance(asked, dict) else ''), 'source': f'{SHOP}app/{int(hit["id"])}/'}


def facts_of(title, get=get):
    """{title, year, platforms, genres, fame, needs, sources, silent}: `silent` names the sites that did not answer."""
    out = {'title': title, 'year': None, 'platforms': [], 'genres': [], 'fame': 0, 'needs': None, 'sources': [], 'silent': []}
    try:
        if w := wikidata(title, get): out['sources'].append(w.pop('source')); out.update(w)
    except Silent: out['silent'].append('wikidata.org')
    if not out['platforms'] or any(k in ('pc', 'windows', 'linux', 'macos') for k in out['platforms']):
        try:
            if s := steam(out['title'], get):
                out['needs'] = s['needs']; out['sources'].append(s['source'])
        except Silent: out['silent'].append('store.steampowered.com')
    return out


def main():
    sys.stdout.reconfigure(encoding='utf-8'); words = [w for w in sys.argv[1:] if w != '--json']
    if not words: print(__doc__); return 1
    f = facts_of(' '.join(words))
    print(json.dumps(f, ensure_ascii=False, indent=1) if '--json' in sys.argv else '\n'.join(f'{k}: {v}' for k, v in f.items()))
    return 0 if f['platforms'] else 3


if __name__ == '__main__': sys.exit(main())
