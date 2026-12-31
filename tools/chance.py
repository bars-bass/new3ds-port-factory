"""The chance that a game gets to a machine, in percent: the whole game and one playable place of it (a demo) apart.
A sum of parts a reader can check, so it is an estimate for comparing routes, not a measured success rate.

  python tools/chance.py new3ds --from windows,ps4,xboxone,switch --year 2015 --ram 6144 --disk 50 --genres rpg --fame 54 \\
      --step pc:code:recompile --step code:new3ds:port --tool mature --examples 3
  python tools/chance.py --calibrate          how estimates of finished jobs compare with what happened (factory/outcomes.json)

The model is that of Port Radar (same author): the machines, the ways others went, the work that exists, the tools, the length of
the way, how sure it is. This copy adds three things a factory has and a catalogue has not: `measured` (a gap measured on the
game replaces the guess from the table), `evidence` (points earned or lost at gates) and `calibration` (from finished jobs).
Every step of a way costs, however long it is; there is no limit on how many steps a way has."""
import argparse, json, math, os, sys
from datetime import date
from pathlib import Path
from machines import DATA, DEVICES, MACHINES, home, machines_in, name, typical

START, SHIFT, ROOM, LEAST = 38, 15, 25, -90
OUTCOMES = Path(os.environ.get('FACTORY_OUTCOMES') or DATA / 'outcomes.json')
NO_WAY = {'start': 8, 'most': 40}                 # no route known: nothing to begin with, and no proof against the game either
HALF = {'power': 8, 'ram': 5}                     # what each halving of graphics and of memory takes
WALKED = [0, 8, 12, 15, 18, 20]                   # other games that went this very way
FADE = 40                                         # their proof fades on a machine without room for this game
TOOL = {'mature': 6, 'usable': 2, 'experimental': -5}
TRUST = {'high': 8, 'medium': 0, 'low': -10}
STEP, STAGE, BARE = 5, 3, 8                       # an open step after the first; one that only prepares the code; one that gives no code by itself
BY_HAND = ('decompile', 'example')
BEGUN = {'complete': 16, 'playable': 16, 'ingame': 12, 'boots': 9, 'started': 6, 'planned': 0}
CODE = 14
GUESS = 1 / 2                                     # a heavy game's PC edition asks for at least this part of what its weakest console has
SMALL = {'power': (1 / 32, 1 / 8), 'ram': (1 / 4, 1 / 2)}      # a game that is small on disk leaves most of a PC idle
DEMO = {'power': 1 / 16, 'ram': 1 / 8, 'start': 8}             # one place: smaller textures, simple light, nothing loaded that it does not show
REBUILT = {'start': 30, 'most': 60}                            # the place made anew in an open engine: more work, never a sure thing

# What a game for a computer, a phone or an arcade asked for, by its year: (until, power, MB). Estimates.
BY_YEAR = {'pc': [(1990, .0005, .64), (1994, .005, 4), (1997, .05, 16), (2000, 1, 32), (2003, 8, 128), (2006, 20, 256), (2012, 100, 1024), (2019, 1300, 4096), (9999, 2500, 8192)],
           'phone': [(2011, 1, 256), (2015, 10, 1024), (9999, 50, 2048)],
           'arcade': [(1985, .0002, .06), (1992, .001, .5), (1998, .1, 4), (2005, 5, 32), (9999, 100, 512)]}
SHELF = {**dict.fromkeys(('pc', 'windows', 'linux', 'macos', 'dos', 'web'), 'pc'), 'android': 'phone', 'ios': 'phone', 'arcade': 'arcade'}
BIG = [(1997, .2), (2000, .4), (2003, .5), (2006, 2.5), (2010, 5), (2013, 6), (2016, 15), (9999, 25)]      # GB on disk of a big production
LIGHT = {'puzzle', 'tabletop', 'novel', 'arcade', 'rhythm'}
FLAT = LIGHT | {'platformer', 'metroidvania', 'roguelike'}
BIG_CONSOLES = {'dreamcast', 'ps2', 'gamecube', 'xbox', 'wii', 'ps3', 'xbox360', 'wiiu', 'ps4', 'xboxone', 'switch', 'ps5', 'switch2'}
CALIBRATE = {'prior': 10, 'most': 10}             # finished jobs that weigh as much as the model itself; the most they may move it

rnd = lambda x: math.floor(x + .5)
between = lambda n, lo, hi: min(hi, max(lo, n))
times = lambda a, b: max(0, math.log2(a / b)) if a > 0 and b > 0 else 0


def measured_machine(key):
    """What a console has is known; what a game asked of a computer or a phone is a guess by its year."""
    return key not in SHELF and key not in ('winmobile', 'symbian', 'j2me')


def need_of(key, year, minimum=None, living=False):
    """What one edition of the game needed: {key, power, ram}, or None when it cannot be told."""
    kind = 'pc' if key == 'amiga' and (year or 0) >= 1993 else 'phone' if key == 'winmobile' and (year or 0) >= 2010 else SHELF.get(key)
    if kind is None:
        m = MACHINES.get(key, {})
        return {'key': key, 'power': m['power'], 'ram': m['ram']} if m.get('power') and m.get('ram') else None
    if not year: return None
    _, power, ram = next(r for r in BY_YEAR[kind] if year <= r[0])
    # A minimum far above its year's belongs to a later edition, unless that one is what we port: open code still worked on (`living`).
    return {'key': key, 'power': power, 'ram': minimum if kind == 'pc' and minimum and (living or minimum <= 4 * ram) else ram}


def share_of(facts):
    """How much of the disk a game takes beside a big production of its year; None when nobody told."""
    disk, year = (facts.get('needs') or {}).get('disk'), facts.get('year')
    return disk / next(gb for until, gb in BIG if year <= until) if disk and year else None


def is_heavy(facts):
    """A technically heavy game: True or False; None when only its shop page could tell and nobody has read it."""
    share, year = share_of(facts), facts.get('year')
    if share is not None and share >= 1: return True
    if facts.get('needs') is None: return None
    if share and share < 1 / 4: return False
    genres, platforms = set(facts.get('genres') or []), facts.get('platforms') or []
    big = [k for k in platforms if k in BIG_CONSOLES]
    if (facts.get('fame') or 0) < 25 or not big or not year: return False
    if len(big) == len(platforms) and not facts['needs'].get('disk'): return not (genres and genres <= LIGHT)
    return 1998 <= year <= 2009 and bool(genres) and not genres <= FLAT


def room_of(target, origins, facts=None, part=None, device=None, measured=None):
    """How the lightest edition fits the machine: {points, from, power, ram}, both as "times too weak"; None when a machine is not known."""
    if measured:
        gap = {k: max(1, measured.get(k, 1)) for k in HALF}
        return {'points': rnd(between(ROOM - sum(HALF[k] * math.log2(gap[k]) for k in HALF), LEAST, ROOM)), 'from': 'measured', **{k: round(v, 1) for k, v in gap.items()}}
    facts = facts or None
    have = device or typical(target) or need_of(target, date.today().year)
    asked = [n for n in (need_of(k, (facts or {}).get('year'), ((facts or {}).get('needs') or {}).get('ram'), bool((facts or {}).get('living'))) for k in origins) if n]
    if not have or not asked: return None
    heavy = is_heavy(facts) if facts else None
    share = share_of(facts) if heavy is False else None
    small = {'power': between(share, *SMALL['power']), 'ram': between(share * 4, *SMALL['ram'])} if share else {'power': 1, 'ram': 1}
    consoles = [n for n in asked if measured_machine(n['key'])] if heavy else []

    def real(n, what):
        floor = min(o[what] for o in consoles) * GUESS if consoles and not measured_machine(n['key']) else 0
        return max(n[what], floor) * small[what] * (part or {}).get(what, 1)
    needs = [{'from': n['key'], **{w: times(real(n, w), have[w]) for w in HALF}} for n in asked]
    cost = lambda n: sum(HALF[w] * n[w] for w in HALF)
    least = min(needs, key=cost)
    return {'points': rnd(between(ROOM - cost(least), LEAST, ROOM)), 'from': least['from'], **{w: rnd(2 ** least[w] * 10) / 10 for w in HALF}}


def _sum(about, part=None, none=NO_WAY):
    steps, way = about.get('steps') or [], bool(about.get('steps'))
    parts = [{'key': 'start', 'points': START + (part or {}).get('start', 0) if way else none['start']}]

    def add(key, points, always=False, **more):
        if rnd(points) or always: parts.append({'key': key, 'points': rnd(points), **more})
    origins, start = list(about.get('origins') or []), steps[0]['from'] if way else None
    # The edition the route starts from is one more to weigh: a lighter one shows how small the game can be made.
    if start and start not in ('code', 'game') and start not in [home(k) for k in origins]: origins.append(start)
    measured = (about.get('measured') or {}).get('demo' if part else 'whole')
    machine = room_of(about['target'], origins, about.get('facts'), part, about.get('device'), measured)
    if machine: add('machine', machine['points'], True, **{k: machine[k] for k in ('from', 'power', 'ram')})
    worth = between((machine['points'] + FADE) / (ROOM + FADE), 0, 1) if machine else 1
    examples = about.get('examples') or 0
    add('walked', worth * WALKED[between(examples, 0, len(WALKED) - 1)], True, count=examples, less=worth < .9)
    if way:
        still = [s for s in steps if not s.get('done')]
        come = BEGUN.get(about.get('state', 'complete'), BEGUN['started'])
        code = start == 'code' or steps[0].get('action') in ('source', 'engine')
        done = steps[0].get('done')
        add('begun', worth * ((come / 3 if about.get('closed') else come) if done else min(CODE, come) if code else 0), by='port' if done and come > BEGUN['started'] else 'code')
        rated = [t for t in about.get('tools') or [] if t in TOOL]
        if rated: add('tools', sum(TOOL[t] for t in rated) / len(rated), True, list=rated)
        each = [(-BARE if s.get('action') in BY_HAND and not s.get('done') else 0) - (0 if s.get('done') or s is still[0] else STAGE if s['from'] == s['to'] else STEP) for s in steps]
        add('way', sum(each), True, steps=len(still), each=each)
        add('sure', TRUST.get(about.get('confidence', 'medium'), 0), True, level=about.get('confidence', 'medium'))
    # A judgement of the game itself moves the sum a little, and never for what the other parts have counted already.
    said, counted = between(about.get('shift') or 0, -SHIFT, SHIFT), {p['key']: p['points'] for p in parts}
    taken = (ROOM - machine['points'] if machine else 0) if way else SHIFT
    add('judgement', min(0, said + taken) if said < 0 else max(0, said - counted.get('begun', 0)))
    add('evidence', about.get('evidence') or 0)
    add('calibration', (about.get('calibration') or {}).get('demo' if part else 'whole', 0))
    most = 95 if way else none['most']
    low = 0 if machine and machine['points'] == LEAST else 1
    return {'percent': rnd(between(sum(p['points'] for p in parts), low, most)), 'most': most, 'parts': parts}


def chance_of(about):
    """{percent, most, parts, demo}. `about`: target, origins, facts {year, genres, platforms, fame, needs {ram MB, disk GB}},
    steps [{from, to, action, done}] or None, tools [maturity], examples, state and closed (of the port the route starts from),
    confidence, shift, device, and measured {whole|demo: {power, ram}}, evidence, calibration.
    `demo` runs along the route, or is `rebuilt` in an open engine when that is likelier or there is no route."""
    whole = _sum(about)
    # What speaks against the whole game (its size, its closed code) does not speak against one place of it.
    along = _sum({**about, 'shift': max(0, about.get('shift') or 0)}, DEMO) if about.get('steps') else None
    anew = _sum({**about, 'steps': None, 'shift': 0}, DEMO, REBUILT)
    rebuilt = any(p['key'] == 'machine' for p in anew['parts']) and not (along and along['percent'] >= anew['percent'])
    demo = {**anew, 'rebuilt': True} if rebuilt else along
    return {**whole, 'demo': demo and {**demo, 'percent': max(demo['percent'], whole['percent'])}}


def devices_of(about):
    """The same for a weak, a typical and a strong device of a platform that is no single machine."""
    out = []
    for d in DEVICES.get(about['target'], []):
        c = chance_of({**about, 'device': d})
        out.append({'name': d['name'], 'percent': c['percent'], 'demo': c['demo'] and c['demo']['percent'], 'typical': bool(d.get('typical'))})
    return out


def calibration(outcomes):
    """How far finished jobs move the model: the mean of (what happened - what was said), shrunk towards zero while there are few.
    `hits`: Brier score, 0 is perfect, 0.25 is a coin. Only jobs whose estimate was made before the work count."""
    out = {}
    for scope in ('whole', 'demo'):
        rows = [o for o in outcomes if o.get('before') and o.get('predicted', {}).get(scope) is not None and o.get('reached', {}).get(scope) is not None]
        miss = [100 * bool(o['reached'][scope]) - o['predicted'][scope] for o in rows]
        out[scope] = rnd(between(sum(miss) / (len(miss) + CALIBRATE['prior']), -CALIBRATE['most'], CALIBRATE['most'])) if miss else 0
        out[scope + '_jobs'] = len(rows)
        out[scope + '_brier'] = round(sum((m / 100) ** 2 for m in miss) / len(miss), 3) if miss else None
    return out


def outcomes():
    return json.loads(OUTCOMES.read_text(encoding='utf-8'))['jobs'] if OUTCOMES.exists() else []


WORDS = {'start': 'the start', 'machine': 'the machine', 'walked': 'others went this way', 'begun': 'work that exists', 'tools': 'the tools', 'way': 'the length of the way', 'sure': 'how sure the route is',
         'judgement': 'the game itself', 'evidence': 'what the gates showed', 'calibration': 'finished jobs'}


def explain(c, indent='  '):
    def part(p):
        k, more = p['key'], ''
        if k == 'machine': more = f' ({name(p["from"])}: graphics {p["power"]}x, memory {p["ram"]}x too weak)' if max(p['power'], p['ram']) > 1 else f' ({name(p["from"])}: it has all the game asks for)'
        if k == 'walked': more = f' ({p["count"]} other games' + (', counted less: the machine lacks room)' if p['less'] else ')')
        if k == 'way': more = f' ({p["steps"]} open steps: {p["each"]})'
        if k == 'tools': more = f' ({", ".join(p["list"])})'
        return f'{indent}{p["points"]:+4d}  {WORDS[k]}{more}'
    lines = [f'whole game: {c["percent"]}%', *map(part, c['parts'])]
    if c['demo']: lines += [f'one playable place: {c["demo"]["percent"]}%' + (', made anew in an open engine' if c['demo'].get('rebuilt') else ', along the same route'), *map(part, c['demo']['parts'])]
    return '\n'.join(lines)


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('target', nargs='?'); a.add_argument('--from', dest='origins', default='', help='machines the game came out for, with commas')
    a.add_argument('--year', type=int); a.add_argument('--ram', type=float, help='MB the PC edition asks for'); a.add_argument('--disk', type=float, help='GB the PC edition takes')
    a.add_argument('--genres', default=''); a.add_argument('--fame', type=int, default=0, help='in how many languages Wikipedia has it')
    a.add_argument('--step', action='append', default=[], help='from:to:action[:done], in order'); a.add_argument('--tool', action='append', default=[], choices=list(TOOL))
    a.add_argument('--examples', type=int, default=0); a.add_argument('--confidence', default='medium', choices=list(TRUST)); a.add_argument('--state', default='complete', choices=list(BEGUN))
    a.add_argument('--shift', type=int, default=0); a.add_argument('--json', action='store_true'); a.add_argument('--calibrate', action='store_true')
    a = a.parse_args(); cal = calibration(outcomes())
    if a.calibrate: print(json.dumps(cal, indent=2)); return 0
    if not a.target: print('name a target, for example new3ds'); return 1
    origins = list(dict.fromkeys(k for w in a.origins.split(',') for k in ([w] if w in MACHINES else machines_in(w))))
    steps = [dict(zip(('from', 'to', 'action', 'done'), s.split(':'))) for s in a.step]
    facts = {'year': a.year, 'platforms': origins, 'genres': [g for g in a.genres.split(',') if g], 'fame': a.fame, 'needs': {k: v for k, v in (('ram', a.ram), ('disk', a.disk)) if v} or None}
    about = {'target': a.target, 'origins': origins, 'facts': facts, 'steps': steps or None, 'tools': a.tool, 'examples': a.examples, 'confidence': a.confidence, 'state': a.state, 'shift': a.shift, 'calibration': cal}
    c = chance_of(about)
    print(json.dumps(c, indent=2) if a.json else explain(c))
    for d in [] if a.json else devices_of(about): print(f'  on {d["name"]}: {d["percent"]}%, one place {d["demo"]}%')
    return 0


if __name__ == '__main__': sys.exit(main())
