"""Routes from a game to a machine: what the catalogue and this repository know becomes a handful of ways, each with a chance, its
cheap experiments and a place in the queue. How to read and use the result: .claude/skills/port-factory/strategy.md

  python tools/strategy.py "The Witcher 3" --target new3ds             facts, catalogue, routes, the first experiment; writes nothing
  python tools/strategy.py "Star Fox 64" --target vita --json
  python tools/strategy.py "My Game" --target new3ds --from ps2 --year 2004 --offline

tools/factory.py keeps the same thing for a job and changes it with every gate."""
import argparse, json, math, sys
from chance import ROOM, calibration, chance_of, explain, is_heavy, outcomes, room_of
from machines import DATA, MACHINES, game_key, home, known, machine_key, machines_in, name, neighbours, runs_on, same_game, similarity
from target import pack_for
from webget import Silent

EXPERIMENTS = json.loads((DATA / 'experiments.json').read_text(encoding='utf-8'))
STAGES = json.loads((DATA / 'stages.json').read_text(encoding='utf-8'))['stages']
GO = {'whole': 25, 'demo': 20}        # below this a scope is not started
DEAD = 10                             # a route whose chance falls below this for its scope is ended
MOST = 6                              # routes kept
FAILED = -4                           # what one failed attempt takes from a route
MATURE = ('experimental', 'usable', 'mature')
GENERAL = ('sdk', 'graphics', 'audio', 'factory')
WORTH = lambda c: .6 * c['whole'] + .4 * (c['demo'] or 0)      # the whole game counts more, one place counts too


def own_tools(target):
    return [t for t in json.loads((DATA / 'own-tools.json').read_text(encoding='utf-8'))['tools'] if not t.get('only') or target in t['only']]


def collect(radar, game, origins, target):
    """What the catalogue says for this job. Each question may go unanswered: `silent` lists what is not known then."""
    out = {'game': None, 'ways': {}, 'tools': [], 'silent': []}
    def ask(what, f):
        try: return f()
        except Silent: out['silent'].append(what)
    out['game'] = ask('the game', lambda: radar.game(game, target))
    homes = list(dict.fromkeys(home(k) for k in origins))[:4]
    seen = {}
    for t in ask('tools for the target', lambda: radar.tools(target=target)) or []: seen[t['id']] = t
    for o in homes:
        out['ways'][o] = ask(f'games that went from {name(o)}', lambda: radar.ways(o, target)) or []
        for t in ask(f'tools for {name(o)}', lambda: radar.tools(origin=o, kind='recompiler,decompiler,wrapper,engine,factory')) or []: seen[t['id']] = t
    out['tools'] = list(seen.values()) + ((out['game'] or {}).get('tools') or [])
    return out


def facts_from_cards(report, facts):
    """When the encyclopedia is silent the cards of the catalogue still say where the game came from. Marked as such: a card may be wrong."""
    cards = report['here'] + report['close'] + report['elsewhere'] if report else []
    if facts['platforms'] or not cards: return facts
    made = [k for p in cards for k in p['from']] + [k for p in cards if p['kind'] == 'official' for k in p['on']] + [k for r in report['wishes'] for k in r['from']]
    year = next((p['year'] for p in cards if p.get('year')), None)
    if made: facts.update(platforms=list(dict.fromkeys(made)), year=facts['year'] or year, sources=facts['sources'] + [c['url'] for c in cards if c['url'] and c['from']][:3])
    return facts


def _rank(t):
    return (MATURE.index(t.get('maturity', 'experimental')) / 2 + min(1, math.log10(1 + (t.get('stars') or 0)) / 4) - (.5 if t.get('idle') else 0) + (.4 if t.get('type') == 'own' else 0))


def _by(t):
    return {k: t[k] for k in ('type', 'id', 'name', 'title', 'maturity', 'licence', 'url', 'path', 'idle') if t.get(k) not in (None, '')}


def routes(game, facts, target, data, repo=None, engine=''):
    """Every way worth comparing, unscored: {title, steps, tools, state, closed, examples, confidence}."""
    origins, key = [k for k in facts['platforms'] if k != target], game_key(game)
    homes = list(dict.fromkeys(home(k) for k in origins))
    tools = [t for t in {(t['type'], t['id']): t for t in own_tools(target) + data['tools']}.values()]
    mine = lambda t: any(same_game(g, key) or same_game(game, game_key(g)) for g in t.get('games') or [])
    general = lambda t: not (t.get('until') and (facts.get('year') or 0) > t['until']) and (not t.get('games') or (t['kind'] in GENERAL and len(t['games']) > 2))
    fits_engine = lambda t: not t.get('engine') or (engine and t['engine'].lower() in engine.lower())
    best = lambda pick: sorted(filter(pick, tools), key=_rank, reverse=True)
    pack, out = pack_for(target), []
    sdks = best(lambda t: t['kind'] == 'sdk' and runs_on(t['gives'], target) and general(t))
    kit = {'type': 'pack', 'id': pack['id'], 'name': pack['toolchain']['name'], 'maturity': 'mature' if pack.get('status') == 'proven' else 'usable', 'url': pack['toolchain']['url']} if pack else {**_by(sdks[0]), 'type': 'choice', 'name': 'the toolchain of a pack still to be made; the catalogue knows ' + ', '.join(t['name'] for t in sdks[:4])} if sdks else {'type': 'none', 'id': 0, 'name': 'no toolchain known yet', 'maturity': 'experimental'}
    room = room_of(target, origins, facts)
    gfx = lambda k: MACHINES[k]['gfx'] if known(k) else 3 if (facts.get('year') or 2005) >= 2004 else 1
    # A card game that reached the machine proves nothing for a big production, unless the machine has room for that one too.
    light = is_heavy(facts) is False or (room and room['points'] == ROOM)
    ways = {o: [p for p in data['ways'].get(o) or [] if light or p.get('heavy')] for o in homes}

    def step(a, b, action, by, done=False): return {'from': a, 'to': b, 'action': action, 'by': by, 'done': done}

    def finish(start):
        """From portable code to the machine: the graphics and the files are steps of their own when the machine asks for it."""
        way = []
        if known(target) and (gfx(start) if start in MACHINES else max(map(gfx, homes), default=0)) > MACHINES[target]['gfx']:
            g = best(lambda t: t['kind'] == 'graphics' and runs_on(t['gives'], target) and general(t))
            way.append(step('code', 'code', 'graphics', _by(g[0]) if g and not pack else kit))
        if room and room['ram'] > 2: way.append(step('code', 'code', 'assets', {'type': 'work', 'id': 0, 'name': 'our own converter'}))
        return way + [step('code', target, 'port', kit)]

    def add(title, steps, origin=None, others=(), **more):
        n = len({game_key(p['game']) for p in ways.get(home(origin) if origin else '', []) if not same_game(p['game'], key)}) if origin else max((len(w) for w in ways.values()), default=0)
        rated = [s['by']['maturity'] for s in steps if not s['done'] and s['by'].get('maturity')]
        weak = any(s['action'] in ('decompile', 'example') or s['by'].get('maturity') == 'experimental' for s in steps if not s['done']) or more.pop('weak', False)
        out.append({'title': title, 'steps': steps, 'tools': rated, 'examples': n, 'confidence': 'low' if weak else 'medium', 'state': 'complete', 'closed': False, 'others': [_by(t) for t in others][:3], **more})

    g = data['game'] or {'close': [], 'elsewhere': [], 'here': []}
    # 1. The game's own open code.
    if repo: add('build the game\'s own open code', finish('code'), origin=homes[0] if homes else None, source=repo)
    # 2. Ports that exist: one on a machine close by is carried on, open code from anywhere is code.
    for p in ([p for p in g['here'] if p['open'] and p['state'] not in ('playable', 'complete')][:2] + g['close'][:3] + [p for p in g['elsewhere'] if p['open']][:3]):
        frm = next((home(k) for k in p['from'] if home(k) in homes), homes[0] if homes else 'game'); by = {**_by(p), 'name': p['title'], 'on': p['on']}
        near = max((k for k in p['on'] if home(k) in neighbours(target) or k in neighbours(target)), key=lambda k: similarity(k, target), default=None)
        if p['open']: add(f'carry on the open port "{p["title"]}" ({", ".join(map(name, p["on"][:3]))}, {p["state"]})', [step(frm, 'code', 'source', by)] + finish(target if target in p['on'] else near or p['on'][0] if p['on'] else frm), origin=frm, state=p['state'], weak=p['state'] in ('started', 'planned') or not p['read'])
        elif near:
            read = best(lambda t: t['kind'] == 'recompiler' and near in t['takes'] and 'code' in t['gives'] and general(t) and fits_engine(t))
            if read: add(f'the edition for {name(near)} read back into code', [step(frm, near, 'done', by, True), step(near, 'code', 'recompile', _by(read[0]))] + finish(near), origin=frm, state=p['state'], closed=True, others=read[1:])
    # 3. A project about the code of this very game.
    for t in best(lambda t: t['kind'] in ('game', 'engine', 'recompiler', 'decompiler') and mine(t))[:2]:
        frm = next((home(k) for k in t['takes'] if home(k) in homes), homes[0] if homes else 'game')
        add(f'the code of this game from {t["name"]}', [step(frm, 'code', 'engine' if t['kind'] == 'engine' else 'source', _by(t))] + finish(frm), origin=frm, state={'mature': 'complete', 'usable': 'ingame'}.get(t['maturity'], 'started'))
    # 4. General tools, from every machine the game came out for.
    for o in homes:
        reads = lambda t: o in [home(k) for k in t['takes']] and general(t) and fits_engine(t)
        eng = best(lambda t: t['kind'] == 'engine' and t.get('engine') and not t.get('games') and reads(t))
        if eng: add(f'the open engine {eng[0]["name"]} with the files of the {name(o)} edition', [step(o, 'code', 'engine', _by(eng[0]))] + finish(o), origin=o, state='ingame', others=eng[1:])
        rec = best(lambda t: t['kind'] == 'recompiler' and reads(t) and ('code' in t['gives'] or runs_on(t['gives'], target)))
        if rec: add(f'recompile the {name(o)} program with {rec[0]["name"]}', [step(o, 'code', 'recompile', _by(rec[0]))] + finish(o), origin=o, others=rec[1:])
        wrap = best(lambda t: t['kind'] == 'wrapper' and reads(t) and runs_on(t['gives'], target))
        if wrap and not runs_on([o], target): add(f'run the {name(o)} edition in {wrap[0]["name"]}', [step(o, target, 'wrap', _by(wrap[0]))], origin=o, others=wrap[1:])
        shown = [p for p in ways[o] if p['open'] and not same_game(p['game'], key)]
        if shown: add(f'follow "{shown[0]["title"]}", which went from {name(o)} to {name(target)} with open code', [step(o, target, 'example', {**_by(shown[0]), 'name': shown[0]['title']})], origin=o, others=shown[1:])
        dec = best(lambda t: t['kind'] == 'decompiler' and 'recover' in t.get('helps', []) and reads(t) and known(o) and MACHINES[o]['ram'] < 128 and 'code' in t['gives'])
        if dec: add(f'recover the {name(o)} program by hand with {dec[0]["name"]}', [step(o, 'code', 'decompile', _by(dec[0]))] + finish(o), origin=o, others=dec[1:])
        if not rec and not wrap and data['silent'] and o in homes[:2]: add(f'recompile the {name(o)} program (no tool chosen: the catalogue is silent)', [step(o, 'code', 'recompile', {'type': 'none', 'id': 0, 'name': 'to be found', 'maturity': 'experimental'})] + finish(o), origin=o)
    # 5. Always there: one place made anew.
    out.append({'title': 'make one place anew in an open engine, from the person\'s own copy', 'steps': [], 'tools': [], 'examples': max((len(w) for w in ways.values()), default=0), 'confidence': 'low', 'state': 'planned', 'closed': False, 'others': []})
    return out


def about(route, facts, target, job=None):
    """What chance_of needs. A job adds what it has shown: passed experiments replace guesses, gates and failed attempts give and take points."""
    job = job or {}
    passed = [EXPERIMENTS['experiments'][k] for k, v in route.get('results', {}).items() if v['result'] == 'pass']
    settled, left = {x['settles'] for x in passed}, [k for k in route.get('experiments', []) if route.get('results', {}).get(k, {}).get('result') != 'pass']
    level = route['confidence']
    if route.get('results') and not left: level = 'high'
    elif 'sure' in settled and level == 'low': level = 'medium'
    tools = ['mature'] if 'tools' in settled and route['tools'] else route['tools']
    ids = [s['id'] for s in STAGES]; at = ids.index(job['stage']) if job.get('stage') in ids and route.get('id') == job.get('active') else 0
    done = STAGES[:at]; failed = sum(1 for a in job.get('attempts', []) if a['route'] == route.get('id'))
    steps = [{**s, 'done': s['done']} for s in route['steps']]
    base = {'target': target, 'origins': [k for k in facts['platforms'] if k != target], 'facts': facts, 'steps': steps or None, 'tools': tools, 'state': route['state'], 'closed': route['closed'], 'examples': route['examples'],
            'confidence': level, 'measured': job.get('measured') or None, 'calibration': job.get('calibration') if job else None}
    return base, [sum(s['worth'][i] for s in done) + FAILED * failed for i in (0, 1)]


def score(route, facts, target, job=None):
    base, (whole, demo) = about(route, facts, target, job)
    w, d = chance_of({**base, 'evidence': whole}), chance_of({**base, 'evidence': demo})['demo']
    route['chance'] = {'whole': w['percent'], 'demo': max(d['percent'], w['percent']) if d else None, 'rebuilt': bool(d and d.get('rebuilt')) or not route['steps'], 'parts': w['parts'], 'demo_parts': d['parts'] if d else []}
    if not route['steps']: route['chance']['whole'] = 0                    # one place made anew brings the whole game no closer
    return route


def experiments_of(route):
    """The cheap experiments of a route in the order to run them: those that need no copy first, then by hours."""
    table = EXPERIMENTS['experiments']; ids = list(EXPERIMENTS['always'])
    for s in route['steps'] or [{'action': 'rebuild'}]: ids += EXPERIMENTS['steps'].get(s['action'], [])
    return sorted(dict.fromkeys(ids), key=lambda k: (table[k]['copy'], table[k]['hours']))


def plan(game, facts, target, data, repo=None, engine=''):
    """Scored routes, the best first; one of each shape, at most MOST; the place made anew always stays as the last resort."""
    found, seen = [], {}
    for r in routes(game, facts, target, data, repo, engine):
        r['experiments'], r['results'], r['status'] = experiments_of(r), {}, 'waiting'
        r['hours'] = round(sum(EXPERIMENTS['experiments'][k]['hours'] for k in r['experiments']), 1)
        found.append(score(r, facts, target, {'calibration': calibration(outcomes())}))
    found.sort(key=lambda r: (-round(WORTH(r['chance'])), r['hours']))
    out = []
    for r in found:
        shape = '>'.join([s['from'] + s['action'] for s in r['steps'] if s['from'] != s['to']]) or 'anew'
        seen[shape] = seen.get(shape, 0) + 1
        if seen[shape] <= 2 and (len(out) < MOST - 1 or shape == 'anew'): out.append(r)
    for i, r in enumerate(out): r['id'] = f'R{i + 1}'
    return out


def scope_of(chance):
    """`whole`, `demo`, or None when neither is worth beginning."""
    return 'whole' if chance['whole'] >= GO['whole'] else 'demo' if (chance['demo'] or 0) >= GO['demo'] else None


def show(route, long=False):
    c = route['chance']; way = ' > '.join([route['steps'][0]['from'], *(f'{s["action"]}:{s["to"]}' for s in route['steps'])]) if route['steps'] else 'an open engine'
    text = f'{route.get("id", "")} whole {c["whole"]}% | one place {c["demo"]}%{" (made anew)" if c["rebuilt"] else ""} | {route["title"]}\n     {way} | cheap experiments {route["hours"]} h: {", ".join(route["experiments"])}'
    if route.get('status') == 'dead': text += f'\n     ended: {route.get("why_dead")}'
    if long: text += '\n     ' + '; '.join(f'{s["action"]} by {s["by"].get("name") or s["by"].get("title")} [{s["by"].get("maturity", "-")}] {s["by"].get("url") or s["by"].get("path") or ""}' for s in route['steps']) + (f'\n     instead of the first tool: {", ".join(str(o.get("name") or o.get("title")) for o in route["others"])}' if route['others'] else '')
    return text


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    from gamefacts import facts_of
    from radar import Radar
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); a.add_argument('game'); a.add_argument('--target', required=True); a.add_argument('--from', dest='origins'); a.add_argument('--year', type=int); a.add_argument('--repo'); a.add_argument('--engine', default='')
    a.add_argument('--offline', action='store_true'); a.add_argument('--json', action='store_true'); a = a.parse_args()
    target = machine_key(a.target)
    if not target: print(f'"{a.target}" is no machine in factory/machines.json'); return 1
    facts = {'title': a.game, 'year': None, 'platforms': [], 'genres': [], 'fame': 0, 'needs': None, 'sources': [], 'silent': ['everything: --offline']} if a.offline else facts_of(a.game)
    if a.origins: facts['platforms'] = machines_in(a.origins)
    if a.year: facts['year'] = a.year
    r = Radar(); data = {'game': None, 'ways': {}, 'tools': [], 'silent': ['everything: --offline']} if a.offline else None
    if not facts['platforms'] and not a.offline:
        try: facts_from_cards(r.game(a.game, target), facts)
        except Silent: pass
    if not facts['platforms']: print('Nobody said which machines the game came out for: add --from'); return 3
    data = data or collect(r, facts['title'], facts['platforms'], target)
    got = plan(facts['title'], facts, target, data, a.repo, a.engine); scope = scope_of(got[0]['chance'])
    if a.json: print(json.dumps({'facts': facts, 'radar': r.state, 'silent': data['silent'], 'here': [p['title'] for p in (data['game'] or {}).get('here', [])], 'scope': scope, 'routes': got}, ensure_ascii=False, indent=1)); return 0
    print(f'{facts["title"]} -> {name(target)} | came out for {", ".join(map(name, facts["platforms"]))} | {facts["year"]}\nPort Radar: {r.state}' + (f'; no answer about {", ".join(data["silent"])}' if data['silent'] else ''))
    for p in (data['game'] or {}).get('here', [])[:3]: print(f'  ON THIS MACHINE ALREADY: {p["title"]}, {p["state"]}, {p["url"]}')
    for x in got: print(show(x, x is got[0]))
    print(f'\nscope: {scope or "neither the whole game nor one place is worth beginning"}; first experiment: {got[0]["experiments"][0]} - {EXPERIMENTS["experiments"][got[0]["experiments"][0]]["ask"]}\n\n{got[0]["id"]}, how the numbers come about\n' + explain({'percent': got[0]['chance']['whole'], 'parts': got[0]['chance']['parts'], 'demo': {'percent': got[0]['chance']['demo'], 'parts': got[0]['chance']['demo_parts'], 'rebuilt': got[0]['chance']['rebuilt']}}))
    return 0


if __name__ == '__main__': sys.exit(main())
