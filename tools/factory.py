"""The porting factory: one job per game and target, its state in a file, gates that open only with evidence, and always one next action.
The method is in .claude/skills/port-factory/SKILL.md. A new session needs only:  python tools/factory.py next

  permissions [--init]                      what the factory may do without asking; --init writes factory/permissions.json to fill in once
  may NAME                                  exit 0 when it is allowed, 4 when not. Ask before every step outside this folder
  pick [--target T] [--start]               the job most worth doing: wishes from Port Radar, or a game with free code and data
  start GAME [--target T] [--from A,B --source URL] [--again WHY]   facts, catalogue, routes; the job begins. A port that is there already stops it
  next [JOB]                                the one next action, worked out from the file alone
  status [JOB]                              all jobs, or one in full
  facts JOB [--from a,b] [--year N] [--ram MB] [--disk GB] [--engine X] [--drop KEY] --source URL
  plan JOB                                  ask the catalogue again and compare the routes anew; after a failed route this is required
  use JOB ROUTE --why TEXT                  take another route than the best one
  part JOB URL [--licence X --verdict V --why TEXT]    licence and activity of outside code; GitHub is asked when nothing is given
  test JOB EXPERIMENT --pass|--fail --file LOG [--gap power=2,ram=1.5]    result of a cheap experiment
  prove JOB KEY --file F | --number N --file LOG | -- command ...         evidence for the gate; commands are run here
  gate JOB                                  opens the next stage, or says what is missing (exit 2)
  fail JOB --why TEXT --method TEXT         an attempt did not work; after the last one the route is ended
  cause JOB N --family F --file F --text PHRASE    the cause of attempt N, and where it was written down for the next port
  decide JOB --what TEXT --why TEXT         a decision a person would have been asked for
  confirm JOB --console MODEL --note TEXT   only after a person played it on a real console
  finish JOB [--why TEXT]                   ends a job that cannot go on, with the evidence
  repair JOB                                puts a damaged state back to its copy from before the last change
  report JOB                                the job as text for ports/<game>/README.md, without paths and names

Exit codes: 0 done, 1 wrong use or damaged state, 2 a gate stays shut, 3 the catalogue is silent, 4 not allowed."""
import argparse, json, os, re, sys, time
from datetime import datetime, timezone
from pathlib import Path
import evidence, strategy, target as packs
from chance import OUTCOMES, calibration, outcomes
from machines import DATA, MACHINES, ROOT, game_key, machine_key, machines_in, name, same_game
from radar import Radar, check, clean, link
from webget import Silent, put

JOBS = Path(os.environ.get('FACTORY_JOBS') or DATA / 'jobs')
MINE = Path(os.environ.get('FACTORY_PERMISSIONS') or DATA / 'permissions.json')
STAGES = {s['id']: s for s in strategy.STAGES}
ORDER, TABLE = list(STAGES), strategy.EXPERIMENTS['experiments']
ENDS = json.loads((DATA / 'stages.json').read_text(encoding='utf-8'))['end']
OPEN, SCHEMA = ('active', 'waiting_for_copy'), 1
WAITING = 3                                     # so many jobs may wait for a copy before no further wish without one is begun
NEVER = {'bypass_protection', 'find_game_files', 'publish_game_files'}       # no file can allow these
SHAM = {'true', ':', 'echo', 'exit', 'type', 'cat', 'printf', 'rem'}         # commands that prove nothing
VERDICTS = ('use', 'use_same_licence', 'ideas_only', 'gone')
now = lambda: datetime.now(timezone.utc).isoformat(timespec='seconds')


class Stop(Exception):
    def __init__(self, text, code=1): super().__init__(text); self.code = code


# --- what is allowed ------------------------------------------------------------------------------------------------------------

def permissions():
    """The defaults with what the person changed. A damaged file allows nothing: it stops the work."""
    base = json.loads((DATA / 'permissions.default.json').read_text(encoding='utf-8'))
    if not MINE.exists(): return base
    try: mine = json.loads(MINE.read_text(encoding='utf-8'))
    except (OSError, ValueError) as e: raise Stop(f'{MINE.name} cannot be read ({e}). Nothing is allowed until it is repaired; python tools/factory.py permissions --init shows how it looks', 4)
    if not isinstance(mine, dict): raise Stop(f'{MINE.name} must be an object', 4)
    if NEVER & set(mine): raise Stop(f'{MINE.name}: {", ".join(sorted(NEVER & set(mine)))} cannot be allowed by any file', 4)
    for k, v in mine.items():
        if k not in base: raise Stop(f'{MINE.name}: "{k}" is no permission. Known: {", ".join(base)}', 4)
        if type(v) is not type(base[k]): raise Stop(f'{MINE.name}: "{k}" must be {type(base[k]).__name__}', 4)
        if k == 'budget' and not all(b in base['budget'] and type(n) in (int, float) and n > 0 for b, n in v.items()): raise Stop(f'{MINE.name}: budget holds numbers above 0: {", ".join(base["budget"])}', 4)
        if k == 'copies' and not all(isinstance(c, dict) and isinstance(c.get('path'), str) for c in v.values()): raise Stop(MINE.name + ': copies looks like {"Name of the game": {"path": "folder or image", "edition": "ps2"}}', 4)
        base[k] = {**base[k], **v} if k == 'budget' else v
    return base


def copy_of(job, rules):
    """own: the person named a copy and it is there; free: the game needs none; none."""
    if job['copy']['state'] == 'free': return 'free'
    for title, c in rules['copies'].items():
        if (same_game(title, job['key']) or same_game(job['game'], game_key(title))) and Path(c['path']).expanduser().exists(): return 'own'
    return 'none'


# --- the state ------------------------------------------------------------------------------------------------------------------

def slug(text): return re.sub(r'[^a-z0-9]+', '-', text.lower()).strip('-')[:60] or 'game'
def folder(id): return JOBS / id


def check_job(j):
    """What is wrong with a state, as sentences: a file somebody edited by hand must not pass a gate."""
    out = []; say = out.append
    if not isinstance(j, dict): return ['not an object']
    shape = {'schema': int, 'rev': int, 'id': str, 'game': str, 'key': str, 'target': str, 'status': str, 'stage': str, 'facts': dict, 'copy': dict, 'routes': list, 'gates': list, 'evidence': dict, 'attempts': list, 'decisions': list, 'parts': dict, 'radar': dict, 'hours': (int, float), 'port': str}
    out += [f'{k} is missing or has the wrong type' for k, t in shape.items() if not isinstance(j.get(k), t)]
    if out: return out
    if j['schema'] != SCHEMA: return [f'schema {j["schema"]} is not {SCHEMA}: this file belongs to another version of the factory']
    if j['target'] not in MACHINES: say(f'unknown target {j["target"]}')
    if j['stage'] not in STAGES: return out + [f'unknown stage {j["stage"]}']
    if j['status'] not in (*OPEN, *ENDS): say(f'unknown status {j["status"]}')
    if j.get('scope') not in (None, 'whole', 'demo'): say(f'unknown scope {j.get("scope")}')
    ids = [r.get('id') for r in j['routes']]
    if j.get('active') and j['active'] not in ids: say(f'the route in use, {j["active"]}, is not in the list')
    way = path_of(j); gone = [s for s in way[:way.index(j['stage'])]] if j['stage'] in way else []
    opened = {g.get('stage'): g for g in j['gates'] if isinstance(g, dict)}
    for s in gone:
        if s not in opened: say(f'stage {j["stage"]} is reached, but the gate {s} was never opened'); continue
        for n in STAGES[s]['needs']:                     # not the additions of the pack: those may have grown since
            e = (opened[s].get('evidence') or {}).get(n['key'])
            if not isinstance(e, dict) or not ('seen' in e if n['kind'] == 'auto' else e.get('exit') == 0 and e.get('log') if n['kind'] == 'run' else e.get('sha256')): say(f'the gate {s} has no evidence for {n["key"]}')
    if j['status'] in ('released', 'demo_released') and not (j['stage'] == 'release' and 'release' in opened): say(f'{j["status"]}, but the release gate was never opened')
    return out


def read(id):
    if not re.fullmatch(r'[a-z0-9_-]{1,90}', id): raise Stop(f'"{id}" is no job name')
    p = folder(id) / 'job.json'
    if not p.exists(): raise Stop(f'no job {id}. Jobs: {", ".join(all_ids()) or "none yet"}')
    def load(q):
        try: j = json.loads(q.read_text(encoding='utf-8'))
        except (OSError, ValueError) as e: return None, [f'not readable: {e}']
        return j, check_job(j)
    j, bad = load(p)
    if not bad: return j
    old = p.with_suffix('.bak'); k, worse = load(old) if old.exists() else (None, ['there is none'])
    raise Stop(f'{id}: the state is damaged:\n  - ' + '\n  - '.join(bad[:8]) + (f'\nThe copy before the last change is whole (revision {k["rev"]}, {k["updated"]}). To go on from it: python tools/factory.py repair {id}' if not worse else f'\nIts copy cannot be used either ({worse[0]}). Begin the job anew; the evidence is still in {folder(id).name}/evidence'))


def save(j):
    """Written beside the old one and put in its place at once; what was there before stays as .bak. Two sessions on one job: the second is told."""
    p = folder(j['id']) / 'job.json'; p.parent.mkdir(parents=True, exist_ok=True)
    if p.exists():
        try: there = json.loads(p.read_text(encoding='utf-8')).get('rev')
        except (OSError, ValueError, AttributeError): there = None
        if there is not None and there != j['rev']: raise Stop(f'{j["id"]} was changed by another session (revision {there}, here {j["rev"]}). Read it again: python tools/factory.py next {j["id"]}')
    t = time.time(); j['hours'] = round(j['hours'] + min(max(0, t - j.get('seen', t)), 1800) / 3600, 3)      # a pause above half an hour is no work
    j.update(rev=j['rev'] + 1, updated=now(), seen=t)
    if bad := check_job(j): raise Stop('this would damage the state: ' + '; '.join(bad))
    if p.exists(): put(p.with_suffix('.bak'), p.read_text(encoding='utf-8'))
    put(p, json.dumps(j, ensure_ascii=False, indent=1) + '\n'); return j


def all_ids(): return sorted(d.name for d in JOBS.iterdir() if (d / 'job.json').exists() or (d / 'job.bak').exists()) if JOBS.exists() else []


def pick_one(id):
    if id: return read(id)
    alive = []
    for i in all_ids():
        try: alive.append(read(i))
        except Stop as e: print(f'{e}\n', file=sys.stderr)
    alive = [j for j in alive if j['status'] in OPEN]
    if not alive: raise Stop('no open job. Begin one: python tools/factory.py pick --start')
    return max(alive, key=lambda j: (j['status'] == 'active', j['updated']))


# --- what a job needs now -------------------------------------------------------------------------------------------------------

def path_of(j): return [s for s in ORDER if STAGES[s].get('scope') in (None, j.get('scope') or 'whole')]
def route(j): return next((r for r in j['routes'] if r['id'] == j.get('active')), None)
def pack(j): return packs.pack_for(j['target'])


def needs_of(j, stage):
    extra = ((pack(j) or {}).get('gates') or {}).get(stage, [])
    return STAGES[stage]['needs'] + extra


def outside(r):
    """{address: verdicts that are enough} for other people's code a route builds on. A closed port is only looked at, an example only read."""
    out = {r['source']: ('use', 'use_same_licence')} if r and r.get('source') else {}
    for s in r['steps'] if r else []:
        if s['by'].get('url') and s['by'].get('type') in ('tool', 'port') and s['action'] != 'done': out.setdefault(s['by']['url'], ('use', 'use_same_licence') + (('ideas_only',) if s['action'] == 'example' else ()))
    return out


def waits(j, n=None):
    """Does this stage, or this piece of its evidence, wait for the game's files? Open code is audited and built without them."""
    if not STAGES[j['stage']]['copy'] or j['copy']['state'] != 'none': return False
    r = route(j); return not (n and n.get('open') and r and r['steps'] and all(s['done'] or s['action'] in ('source', 'engine', 'graphics', 'assets', 'port') for s in r['steps']))


def settle(j):
    """Two experiments are answered by evidence the job already holds: licences by the verdicts, the toolchain by its gate."""
    r, changed = route(j), False
    if not r: return
    if r['results'].get('licence', {}).get('result') != 'pass' and all(j['parts'].get(u, {}).get('verdict') in ok for u, ok in outside(r).items()): r['results']['licence'] = {'result': 'pass', 'at': now(), 'file': 'the verdicts of this job'}; changed = True
    if 'toolchain' in r['experiments'] and r['results'].get('toolchain', {}).get('result') != 'pass' and any(g['stage'] == 'target' for g in j['gates']): r['results']['toolchain'] = {'result': 'pass', 'at': now(), 'file': 'the gate "target"'}; changed = True
    if changed: rescore(j)


def newest_source(j):
    d = ROOT / j['port']
    return max((f.stat().st_mtime for f in evidence.files_of(d) if f.suffix.lower() != '.md'), default=0) if d.exists() else 0


def auto(j, key):
    """Evidence the tool works out itself: (what it saw, '') or ('', what is missing)."""
    r = route(j)
    if key == 'facts':
        f = j['facts']
        return (f'{", ".join(f["platforms"])}; {f.get("year")}; {len(f["sources"])} sources', '') if f['platforms'] and f['sources'] else ('', 'machines the game came out for and a source: factory.py facts')
    if key == 'radar':
        return (f'{j["radar"]["state"]}, {j["radar"]["at"]}', '') if j['radar'].get('at') and not j['radar'].get('due') else ('', 'ask the catalogue: factory.py plan')
    if key == 'routes':
        n = len([x for x in j['routes'] if x['status'] != 'dead']); why = [d for d in j['decisions'] if 'single route' in d['what'].lower()]
        return (f'{n} routes, {j["active"]} in use: {r["title"]}', '') if r and (n > 1 or why) else ('', 'two routes to compare, or: factory.py decide --what "single route" --why ...')
    if key == 'scope': return (f'{j["scope"]}; fallback: ' + ('one place' if j['scope'] == 'whole' else 'the next route'), '') if j.get('scope') else ('', 'neither the whole game nor one place reaches the chance to begin: factory.py finish')
    if key == 'pack':
        p = pack(j); bad = packs.problems(p) if p else ['there is none: python tools/target.py new ' + j['target']]
        return (f'{p["id"]}, {p["status"]}', '') if not bad else ('', 'target pack: ' + '; '.join(bad[:6]))
    if key == 'licences':
        bad = [u for u, ok in outside(r).items() if j['parts'].get(u, {}).get('verdict') not in ok]
        return (f'{len(outside(r))} parts of others, all usable', '') if r and not bad else ('', 'no usable licence yet: ' + ', '.join(bad))
    if key == 'experiments':
        left = [e for e in r['experiments'] if r['results'].get(e, {}).get('result') != 'pass'] if r else ['a route']
        return (', '.join(r['experiments']), '') if not left else ('', 'experiments not passed: ' + ', '.join(left))
    if key == 'readme':
        p = ROOT / j['port'] / 'README.md'; text = p.read_text(encoding='utf-8').lower() if p.exists() else ''
        label = 'emulator only' if not j.get('console') else j['console']['model'].lower()
        miss = [w for w, ok in ((f'the words "{label}"', label in text), ('what does not work', re.search(r'does not work|missing|not tested|known problems|left out', text)), ('how to build it from your own copy or from free data', re.search(r'own (legal )?copy|free (game )?data|free assets', text)),
                                ('"one place" or "demo", since this is not the whole game', j['scope'] == 'whole' or re.search(r'demo|one place|first (place|level|location)', text))) if not ok]
        return (f'{j["port"]}/README.md, {label}', '') if text and not miss else ('', f'{j["port"]}/README.md must say ' + '; '.join(miss) if text else f'write {j["port"]}/README.md')
    if key == 'clean':
        d = ROOT / j['port']; bad = evidence.unclean(d) if d.exists() else [f'{j["port"]} does not exist']
        return ('no game files, keys, home folders or addresses', '') if not bad else ('', '; '.join(bad[:6]))
    if key == 'lessons':
        bad = [str(a['n']) for a in j['attempts'] if not a.get('written_to')]
        return (f'{len(j["attempts"])} failed attempts, every cause written down', '') if not bad else ('', f'cause of attempt {", ".join(bad)}: factory.py cause')
    raise Stop(f'no check for {key}')


def stale(j, n, e):
    """Evidence about an older build proves nothing about this one."""
    return n['kind'] in ('run', 'shot', 'number', 'file') and n.get('pack') not in ('toolchain', 'emulator', 'smoke') and j['stage'] not in ('research', 'strategy', 'target') and e['time'] + 1 < newest_source(j)


def missing(j, stage=None):
    """(what is there, what is missing) for the gate."""
    have, miss = {}, []
    for n in needs_of(j, stage or j['stage']):
        if n['kind'] == 'auto':
            seen, why = auto(j, n['key'])
            if why: miss.append((n, why))
            else: have[n['key']] = {'seen': seen, 'at': now()}
            continue
        e = j['evidence'].get(n['key'])
        if not e: miss.append((n, n['what']))
        elif stale(j, n, e): miss.append((n, f'{n["what"]}: the code changed after this was made, do it again'))
        else: have[n['key']] = e
    return have, miss


def rescore(j):
    j['calibration'] = calibration(outcomes())
    for r in j['routes']: strategy.score(r, j['facts'], j['target'], j)


def choose(j):
    """The best route still alive becomes the one in use; its chance sets the scope."""
    alive = [r for r in j['routes'] if r['status'] != 'dead']
    alive.sort(key=lambda r: (-round(strategy.WORTH(r['chance'])), r['hours']))
    best = next((r for r in alive if strategy.scope_of(r['chance'])), None)
    for r in alive: r['status'] = 'waiting'
    if best: best['status'] = 'active'
    j['active'] = best and best['id']; j['scope'] = best and strategy.scope_of(best['chance'])
    return best


def end_route(j, why):
    r = route(j); r.update(status='dead', why_dead=why[:400], ended=now())
    j['radar']['due'] = True; j['evidence'] = {}
    # One playable place may be there already: then the job ships it instead of beginning again.
    if j['scope'] == 'whole' and any(g['stage'] == 'first_place' and g['route'] == r['id'] for g in j['gates']):
        r['status'] = 'active'; j['scope'] = 'demo'; j['stage'] = 'speed'; j['radar']['due'] = False
        j['decisions'].append({'at': now(), 'what': 'the scope is now one place', 'why': f'the whole game was ended: {why[:200]}; the first place is playable'}); return 'demo'
    j['gates'] = [g for g in j['gates'] if g['stage'] in ('research', 'target') or (g['stage'] == 'strategy')]
    j['measured'] = {}
    best = choose(j)
    j['stage'] = 'experiments' if best and all(any(g['stage'] == s for g in j['gates']) for s in ('research', 'strategy', 'target')) else j['stage'] if j['stage'] in ('research', 'strategy', 'target') else 'experiments'
    return 'route' if best else 'none'


def next_action(j, rules):
    """{do, why, read, run}: worked out from the state alone, so any session gives the same answer."""
    r, s = route(j), STAGES[j['stage']]; id = j['id']; tool = 'python tools/factory.py'
    act = lambda do, why, run=(), read=None: {'job': id, 'stage': j['stage'], 'route': j.get('active'), 'do': do, 'why': why, 'read': f'.claude/skills/port-factory/{read or s["chapter"]}', 'run': list(run)}
    if j['status'] in ENDS:
        extra = [f'{tool} confirm {id} --console MODEL --note "..."'] if j['status'] in ('released', 'demo_released') and not j.get('console') else [f'{tool} pick --start']
        return act(f'nothing: the job ended as {j["status"]}', j.get('end_why') or ENDS[j['status']], extra, 'release.md')
    if j['radar'].get('due'): return act('ask the catalogue again and compare the routes', 'a route has ended; new ports and tools may have come since', [f'{tool} plan {id}'], 'radar.md')
    if j['hours'] >= rules['budget']['hours']: return act('end the job: the hours are used up', f'{j["hours"]:.1f} of {rules["budget"]["hours"]} hours', [f'{tool} finish {id} --why "the budget is used up"'], 'strategy.md')
    dead = sum(x['status'] == 'dead' for x in j['routes'])
    if not r and j['stage'] not in ('research',) or dead >= rules['budget']['routes']: return act('end the job: no route is left', f'{dead} routes ended', [f'{tool} finish {id}'], 'strategy.md')
    have, miss = missing(j)
    if j['stage'] in ('target', 'experiments') and r:
        for u in outside(r):
            if u not in j['parts']: return act(f'check the licence of {u}', 'it costs minutes and can end the route', [f'{tool} part {id} {u}'], 'radar.md')
        left = [e for e in r['experiments'] if r['results'].get(e, {}).get('result') != 'pass']
        free = [e for e in left if (not TABLE[e]['copy'] or j['copy']['state'] != 'none') and (j['stage'] == 'experiments' or not TABLE[e]['machine'])]      # paper before toolchains
        if free: e = TABLE[free[0]]; return act(f'experiment "{free[0]}": {e["ask"]}', f'the cheapest one left that can end the route (about {e["hours"]} h). It ends it when: {e["kills"]}', [f'{tool} test {id} {free[0]} --pass --file LOG', f'{tool} test {id} {free[0]} --fail --file LOG'], 'strategy.md') | {'how': e['how']}
        if left and j['stage'] == 'experiments': return act('wait for the person\'s own copy of the game', f'all that needs no copy is done; next would be: {", ".join(left)}', ['put the path into factory/permissions.json, "copies"', f'{tool} pick --start'], 'autonomy.md')
    miss.sort(key=lambda m: waits(j, m[0]))
    if waits(j) and (not miss or waits(j, miss[0][0])): return act('wait for the person\'s own copy of the game', f'the stage "{s["title"]}" works on the game\'s files', ['put the path into factory/permissions.json, "copies"', f'{tool} pick --start'], 'autonomy.md')
    if not miss: return act('open the gate', f'every piece of evidence for "{s["title"]}" is there', [f'{tool} gate {id}'])
    n, why = miss[0]
    if n.get('pack') in ('toolchain', 'emulator') and not rules['download_toolchains']:
        code, _ = packs.check(pack(j), n['pack']) if pack(j) else (1, '')
        if code: return act(f'end the job as blocked: {pack(j)[n["pack"]]["name"]} is not installed and downloads are not allowed', 'permission download_toolchains is off', [f'{tool} finish {id} --why "needs {n["pack"]}: permission download_toolchains"', f'{tool} next {id}   (after it was installed or allowed)'], 'autonomy.md')
    auto_run = {'pack': f'python tools/target.py {"validate" if pack(j) else "new"} {j["target"]}', 'facts': f'{tool} facts {id} --from MACHINES --year N --source URL', 'radar': f'{tool} plan {id}', 'routes': f'{tool} decide {id} --what "single route" --why "..."', 'lessons': f'{tool} cause {id} N --family F --file problems.md --text "..."', 'clean': f'python tools/evidence.py {j["port"]}', 'readme': f'{tool} report {id}'}
    run = {'auto': auto_run.get(n['key'], f'{tool} status {id}'), 'notes': f'{tool} prove {id} {n["key"]} --file NOTES.md', 'run': f'{tool} prove {id} {n["key"]}' + ('' if n.get('pack') else ' -- COMMAND'), 'number': f'{tool} prove {id} {n["key"]} --number N --file LOG'}.get(n['kind'], f'{tool} prove {id} {n["key"]} --file FILE')
    return act(f'{s["title"]}: {n["what"]}', why if n['kind'] == 'auto' else f'still missing at this gate: {", ".join(m[0]["key"] for m in miss)}', [run])


def refresh(j, rules):
    """What may have changed outside since the last session: a copy came, a permission was given."""
    before = (j['copy']['state'], j['status'])
    j['copy']['state'] = copy_of(j, rules)
    if j['status'] in OPEN: settle(j)
    a = next_action(j, rules)
    if j['status'] in OPEN: j['status'] = 'waiting_for_copy' if a['do'].startswith('wait for the person') else 'active'
    return a, before != (j['copy']['state'], j['status'])


def print_action(a, j):
    print(f'JOB   {j["id"]}: {j["game"]} -> {name(j["target"])} | {j["status"]} | scope {j.get("scope")} | {j["hours"]:.1f} h used')
    if r := route(j): print(f'ROUTE {r["id"]} {r["title"]} | whole {r["chance"]["whole"]}%, one place {r["chance"]["demo"]}%')
    print(f'STAGE {j["stage"]} ({path_of(j).index(j["stage"]) + 1} of {len(path_of(j))})\nDO    {a["do"]}\nWHY   {a["why"]}')
    if a.get('how'): print(f'HOW   {a["how"]}')
    print(f'READ  {a["read"]}'); p = pack(j)
    if p and j['stage'] in ORDER[3:]: print(f'      {p["skill"]}' + (f', its stage {p["stages"][j["stage"]]}' if (p.get('stages') or {}).get(j['stage']) else ''))
    for c in a['run']: print(f'RUN   {c}')


# --- commands -------------------------------------------------------------------------------------------------------------------

def ask_radar(j, radar=None):
    """Facts from the cards when the encyclopedia is silent, routes from what the catalogue knows; ended routes stay ended."""
    r = radar or Radar(); data = strategy.collect(r, j['game'], j['facts']['platforms'], j['target'])
    if data['game'] and not j['facts']['platforms']:
        strategy.facts_from_cards(data['game'], j['facts'])
        if j['facts']['platforms']: data = strategy.collect(r, j['game'], j['facts']['platforms'], j['target'])
    here = (data['game'] or {}).get('here', [])
    j['radar'] = {'state': r.state if r.state != 'unused' else 'silent', 'at': now(), 'silent': data['silent'], 'due': False, 'here': [{k: p[k] for k in ('id', 'title', 'state', 'open', 'url')} for p in here][:5], 'chance': (data['game'] or {}).get('chance'), 'wishes': [w['id'] for w in (data['game'] or {}).get('wishes', [])][:5]}
    if not j['facts']['platforms']: return []
    fresh = strategy.plan(j['game'], j['facts'], j['target'], data, j.get('repo'), j.get('engine', ''))
    old = {x['title']: x for x in j['routes']}; used = [int(x['id'][1:]) for x in j['routes']]; n = max(used, default=0); keep = []
    for x in fresh:
        if o := old.pop(x['title'], None): x.update(id=o['id'], results=o['results'], status=o['status'], **{k: o[k] for k in ('why_dead', 'ended') if k in o})
        else: n += 1; x['id'] = f'R{n}'
        keep.append(x)
    j['routes'] = keep + [o for o in old.values() if o['status'] == 'dead' or o['id'] == j.get('active')]
    rescore(j)
    if ORDER.index(j['stage']) < ORDER.index('code') or not route(j) or route(j)['status'] == 'dead': choose(j)
    return here


def start(game, target, origins=None, facts=None, repo=None, free='', engine='', radar=None, find=None, again=''):
    from gamefacts import facts_of
    k = machine_key(target)
    if not k: raise Stop(f'"{target}" is no machine in factory/machines.json')
    f = facts or (find or facts_of)(game)
    if origins: f['platforms'] = origins
    if repo: f['living'] = True                                 # what the code asks for today counts, not what its first version did
    id = f'{slug(f["title"])}-{k}'
    old = read_quiet(id)
    if again and old and old['status'] in ENDS:                 # the finished job is kept beside the new one
        n = next(n for n in range(1, 99) if not folder(f'{id}_{n}').exists()); old['id'] = f'{id}_{n}'
        os.replace(folder(id), folder(old['id'])); put(folder(old['id']) / 'job.json', json.dumps(old, ensure_ascii=False, indent=1) + '\n')
    elif folder(id).exists(): raise Stop(f'the job {id} exists. Go on with it: python tools/factory.py next {id}' + ('. It has ended; to begin anew add --again "why"' if old and old['status'] in ENDS else ''))
    j = {'schema': SCHEMA, 'rev': 0, 'id': id, 'game': clean(f['title'], 100), 'key': game_key(f['title']), 'target': k, 'port': f'ports/{slug(f["title"])}' + ('' if k in ('new3ds',) else f'-{k}'), 'created': now(), 'updated': now(), 'seen': time.time(), 'hours': 0, 'status': 'active', 'stage': 'research', 'scope': None,
         'facts': f, 'engine': engine, 'repo': repo, 'copy': {'state': 'free' if free else 'none', 'why': free}, 'radar': {}, 'routes': [], 'active': None, 'gates': [], 'evidence': {}, 'attempts': [], 'decisions': [], 'parts': {}, 'measured': {}}
    here = ask_radar(j, radar); done = [p for p in here if p['state'] in ('playable', 'complete')]
    if done and not again: raise Stop('it is there already: ' + '; '.join(f'{p["title"]} ({p["state"]}) {p["url"]}' for p in done[:3]) + '\nNothing was begun. To make a second one all the same: --again "what it will do better"', 2)
    if done: j['decisions'].append({'at': now(), 'what': 'a second port beside ' + done[0]['title'], 'why': clean(again, 300)})
    j['first'] = {k: route(j)['chance'][k] for k in ('whole', 'demo')} if route(j) else {'whole': 0, 'demo': 0}
    j['first_at'] = now(); refresh(j, permissions()); save(j)
    return j, here


def candidates(target=None, radar=None):
    """Jobs worth doing, the best first: (score, text, how to start it). A wish without a copy can only be begun, so it counts for less."""
    rules, r = permissions(), radar or Radar(); mine = [m for p in packs.packs() if not packs.problems(p) for m in p['machines']]; targets = [target] if target else mine
    have = {game_key(t) for t, c in rules['copies'].items() if Path(c['path']).expanduser().exists()}
    jobs = [j for j in map(read_quiet, all_ids()) if j]; crowd = sum(j['status'] == 'waiting_for_copy' for j in jobs) >= WAITING
    # One job was blocked because a machine is not ready: the next one for it would be blocked too.
    shut = {t for t in targets if not rules['download_toolchains'] and any(j['target'] == t and j['status'] == 'blocked' for j in jobs) and packs.pack_for(t) and any(packs.check(packs.pack_for(t), w)[0] for w in ('toolchain', 'emulator'))}
    for t in shut: print(f'{name(t)} is left out: its toolchain or emulator is not installed, and download_toolchains is off. python tools/target.py check {t} says what is missing')
    targets = [t for t in targets if t not in shut]
    free = json.loads((DATA / 'open-games.json').read_text(encoding='utf-8'))['games']; out, silent = [], False
    taken = {f'{j["key"]}|{j["target"]}' for j in jobs}
    def add(title, t, whole, demo, finish, votes, how, why):
        if f'{game_key(title)}|{t}' in taken or strategy.scope_of({'whole': whole, 'demo': demo}) is None: return
        out.append({'score': round((.6 * whole + .4 * (demo or 0)) * finish * (1 if t in mine else .5) + min(votes, 10) / 2, 1), 'game': title, 'target': t, 'whole': whole, 'demo': demo, 'why': why, **how})
    try:
        for w in [w for t in targets for w in r.requests(t)]:
            for p in w['paths']:
                if p['target'] in targets and p['chance'] and p['state'] != 'exists':
                    own = any(same_game(w['title'], k) for k in have)
                    if crowd and not own: continue
                    add(w['title'], p['target'], p['chance']['whole'], p['chance']['demo'], 1 if own else .3, w['votes'], {'kind': 'wish'}, f'wish R{w["id"]}, {w["votes"]} votes, ' + ('your copy is there' if own else 'waits for a copy: only the part that needs none can be done'))
    except Silent: silent = True
    for t in targets:
        for g in free:
            facts = {**{k: g.get(k) for k in ('platforms', 'year', 'genres', 'needs', 'sources')}, 'title': g['game'], 'fame': 0, 'living': True, 'silent': []}; note = ''
            try:
                here = r.game(g['game'], t)['here'] if not silent else []
                if any(p['state'] in ('boots', 'ingame', 'playable', 'complete') for p in here): continue
                if here: note = ', somebody has begun one: look at it first'
            except Silent: silent = True
            c = strategy.plan(g['game'], facts, t, {'game': None, 'ways': {}, 'tools': [], 'silent': []}, g['repo'])[0]['chance']
            add(g['game'], t, c['whole'], c['demo'], 1, 0, {'kind': 'free', 'facts': facts, 'repo': g['repo'], 'free': f'code {g["licence"]}, data {g["data_licence"]}: {g["data"]}'}, 'free code and data, no copy needed' + note + (' (the catalogue is silent: it may exist already)' if silent else ''))
    return sorted(out, key=lambda c: (-c['score'], c['game'])), silent


def read_quiet(id):
    try: return read(id)
    except Stop: return None


def prove(j, key, file=None, number=None, command=None):
    n = next((x for x in needs_of(j, j['stage']) if x['key'] == key), None)
    if not n: raise Stop(f'the gate "{j["stage"]}" does not ask for "{key}". It asks for: {", ".join(x["key"] for x in needs_of(j, j["stage"]))}')
    if n['kind'] == 'auto': raise Stop(f'"{key}" is worked out by the tool itself: {auto(j, key)[1] or "it is fine"}')
    if waits(j, n): raise Stop('this works on the game\'s files, and no copy is named in factory/permissions.json', 4)
    store = folder(j['id']) / 'evidence'; store.mkdir(parents=True, exist_ok=True); e = {'kind': n['kind'], 'at': now(), 'time': time.time()}
    if n['kind'] == 'run':
        if n.get('pack'):
            if command: raise Stop(f'"{key}" is run from the target pack, without a command of yours')
            p = pack(j)
            if not p: raise Stop(f'no target pack for {j["target"]}: python tools/target.py new {j["target"]}')
            code, said = packs.run_all(p[n['pack']], port=j['port']) if n['pack'] in ('smoke', 'audit') else packs.check(p, n['pack'])
            shown = f'pack {p["id"]}: {n["pack"]}'
        else:
            if not command: raise Stop(f'give the command: python tools/factory.py prove {j["id"]} {key} -- COMMAND ...')
            if Path(command[0]).stem.lower() in SHAM or command[:2] in (['cmd', '/c'], ['bash', '-c'], ['sh', '-c'], ['python', '-c']): raise Stop(f'"{" ".join(command[:3])}" proves nothing: give the program that does the check')
            code, said = packs.run_all([command], timeout=4 * 3600, port=j['port']); shown = ' '.join(command)
        log = store / f'{j["stage"]}-{key}.log'; log.write_text(said, encoding='utf-8')
        if code: raise Stop(f'{key}: exit code {code}, so it is no evidence\n{said.strip()[-1200:]}\nWhen this attempt is over: python tools/factory.py fail {j["id"]} --method ... --why ...', 2)
        e.update(command=shown[:300], exit=0, log=log.name)
    else:
        p = Path(file or '')
        if not file or not p.is_file(): raise Stop(f'{key} needs --file with a file that exists')
        size = p.stat().st_size; e['time'] = p.stat().st_mtime
        if size < n.get('bytes', 1): raise Stop(f'{p.name} has {size} bytes: too little to prove "{n["what"]}"', 2)
        cap = n.get('limit') if n['kind'] == 'file' else None
        limits = (pack(j) or {}).get('limits', {})
        if cap and cap in limits and size > limits[cap]['value']: raise Stop(f'{p.name} has {size} bytes, the limit of the target is {limits[cap]["value"]}', 2)
        if n['kind'] == 'notes' and evidence.links_in(p) < n['links']: raise Stop(f'{p.name} names {evidence.links_in(p)} https sources, {n["links"]} are needed', 2)
        if n['kind'] == 'shot':
            try: w, h, spread = evidence.shot(p)
            except ValueError as x: raise Stop(f'{p.name}: {x}', 2)
            if spread < 16 or w < 64 or h < 64: raise Stop(f'{p.name} is {w}x{h} with a spread of {spread} of 255: one flat colour is no picture of the game', 2)
            e['picture'] = f'{w}x{h}, spread {spread}'
        if n['kind'] == 'number':
            try: v = float(number)
            except (TypeError, ValueError): raise Stop(f'{key} needs --number and the log it stands in, --file')
            top = n.get('max', limits.get(n.get('limit'), {}).get('value'))
            if not evidence.number_in(p, number): raise Stop(f'{number} does not stand in {p.name}', 2)
            if v < 0 or v != v or (top is not None and v > top) or v < n.get('min', 0): raise Stop(f'{key} is {number}; allowed: at most {top}. Not enough for this gate', 2)
            e.update(number=v, limit=top)
        e.update(file=p.name, bytes=size, sha256=evidence.sha(p))
        if n.get('differs') and j['evidence'].get(n['differs'], {}).get('sha256') == e['sha256']: raise Stop(f'{key} is the same picture as {n["differs"]}', 2)
        if size < 20 << 20 and n['key'] != 'package': (store / f'{j["stage"]}-{key}{p.suffix}').write_bytes(p.read_bytes())
    j['evidence'][key] = e; return e


def gate(j):
    settle(j); have, miss = missing(j)
    if waits(j): raise Stop('this stage works on the game\'s files, and no copy is named in factory/permissions.json', 4)
    if miss: raise Stop(f'the gate "{j["stage"]}" stays shut. Missing:\n' + '\n'.join(f'  - {n["key"]} ({n["kind"]}): {why}' for n, why in miss), 2)
    stage, way = j['stage'], path_of(j); r = route(j)
    j['gates'] = [g for g in j['gates'] if g['stage'] != stage] + [{'stage': stage, 'at': now(), 'route': j.get('active'), 'evidence': have}]
    j['evidence'] = {}
    if stage == 'release': return close(j, 'released' if j['scope'] == 'whole' else 'demo_released', ENDS['released' if j['scope'] == 'whole' else 'demo_released'])
    j['stage'] = way[way.index(stage) + 1]; rescore(j)
    r['chance_after'] = {**r.get('chance_after', {}), stage: [r['chance']['whole'], r['chance']['demo']]}
    kill(j)


def kill(j):
    """The kill rule on the chance: evidence that brings a route below DEAD for its scope ends it."""
    r = route(j)
    if not r: return
    c = r['chance']['whole' if j['scope'] == 'whole' else 'demo'] or 0
    if c < strategy.DEAD and j['scope'] == 'whole' and (r['chance']['demo'] or 0) >= strategy.GO['demo']: j['scope'] = 'demo'; j['decisions'].append({'at': now(), 'what': 'the scope is now one place', 'why': f'the chance of the whole game fell to {c}%'})
    elif c < strategy.DEAD: end_route(j, f'its chance fell to {c}%, below {strategy.DEAD}%')


def close(j, status, why):
    j.update(status=status, end_why=why[:600], ended=now())
    reached = {'whole': status == 'released', 'demo': status in ('released', 'demo_released')}
    row = {'game': j['game'], 'from': (route(j) or {'steps': []})['steps'][0]['from'] if (route(j) or {'steps': []})['steps'] else (j['facts']['platforms'] or ['?'])[0], 'target': j['target'], 'way': [s['action'] for s in (route(j) or {'steps': []})['steps']] or ['rebuild'], 'before': True, 'predicted': j['first'], 'reached': reached,
           'status': status, 'hours': round(j['hours'], 1), 'attempts': len(j['attempts']), 'families': sorted({a['family'] for a in j['attempts'] if a.get('family')}), 'ended': j['ended'][:10]}
    # A job that waits for a permission says nothing about the estimate.
    if status == 'blocked': row['reached'] = {'whole': None, 'demo': None}
    d = json.loads(OUTCOMES.read_text(encoding='utf-8')) if OUTCOMES.exists() else {'about': '', 'jobs': []}
    d['jobs'] = [o for o in d['jobs'] if (o['game'], o['target']) != (row['game'], row['target'])] + [row]
    put(OUTCOMES, '{\n  "about": ' + json.dumps(d['about'], ensure_ascii=False) + ',\n  "jobs": [\n' + ',\n'.join('    ' + json.dumps(o, ensure_ascii=False) for o in d['jobs']) + '\n  ]\n}\n')


def finish(j, why, rules):
    """blocked when something outside is missing, not_feasible when the routes were ended by evidence."""
    dead = [r for r in j['routes'] if r['status'] == 'dead']; alive = [r for r in j['routes'] if r['status'] != 'dead' and strategy.scope_of(r['chance'])]
    if not alive and j['radar'].get('due'): raise Stop(f'first ask the catalogue once more: python tools/factory.py plan {j["id"]}', 2)
    if not alive and j['routes']: return close(j, 'not_feasible', why or ('; '.join(f'{r["id"]}: {r["why_dead"]}' for r in dead) if dead else f'no route reaches the chance to begin (whole {strategy.GO["whole"]}%, one place {strategy.GO["demo"]}%)'))
    if len(dead) >= rules['budget']['routes']: return close(j, 'not_feasible', why or '; '.join(f'{r["id"]}: {r["why_dead"]}' for r in dead))
    if not why: raise Stop('a route is still alive. Say what stops the job from outside: --why "needs ..."', 2)
    close(j, 'blocked', why)


# A path of this computer in a command or a note. An address of a web page is none.
LOCAL = re.compile(r'(?<![\w.:/])(?:[A-Za-z]:[\\/](?!/)|/(?:mnt|media|tmp|var|srv|opt|root|run|Volumes)/)[^\s"\'|;,]*')


def report(j):
    cell = lambda t: str(t).replace('|', '/').replace('\n', ' ')
    r = route(j) or next((x for x in j['routes'] if x['status'] == 'dead'), None); L = [f'## Factory record', '', f'{j["game"]} for {name(j["target"])}: **{j["status"].replace("_", " ")}**' + (f' ({"the whole game" if j["scope"] == "whole" else "one place"})' if j.get('scope') else '') + '. ' + (f'Played by a person on {j["console"]["model"]}, {j["console"]["at"][:10]}.' if j.get('console') else 'Tested: emulator only.' if any(g['stage'] == 'picture' for g in j['gates']) else 'Nothing has run yet.'), '']
    if j.get('end_why'): L += [j['end_why'], '']
    L += [f'Chance before the work: whole game {j["first"]["whole"]}%, one place {j["first"]["demo"]}%. Hours: {j["hours"]:.1f}.', '', '| Route | Whole | One place | State |', '|---|---|---|---|']
    L += [f'| {x["title"]} | {x["chance"]["whole"]}% | {x["chance"]["demo"]}% | {cell(x.get("why_dead") or ("in use" if x is r and x["status"] == "active" else "not tried"))} |' for x in j['routes']]
    L += ['', '| Gate | Date | Evidence |', '|---|---|---|'] + [f'| {STAGES[g["stage"]]["title"]} | {g["at"][:10]} | {"; ".join(k + ": " + str(e.get("seen") or e.get("command") or e.get("picture") or e.get("number") if not isinstance(e.get("number"), float) else e["number"]) if not e.get("file") or e.get("picture") or "number" in e else k + ": " + e["file"] for k, e in g["evidence"].items())} |' for g in j['gates']]
    if j['attempts']: L += ['', '| Attempt | Stage | Method | What happened | Cause |', '|---|---|---|---|---|'] + [f'| {a["n"]} | {a["stage"]} | {cell(a["method"])} | {cell(a["why"])} | {a.get("family", "not found")} |' for a in j['attempts']]
    if j['decisions']: L += ['', 'Decisions made without asking:', ''] + [f'- {d["what"]}: {d["why"]}' for d in j['decisions']]
    if j['parts']: L += ['', 'Code of others:', ''] + [f'- {u}: {p.get("licence")}, {p["verdict"].replace("_", " ")}' for u, p in j['parts'].items()]
    text = '\n'.join(L)
    ours = [(c['path'], 'the own copy') for c in permissions()['copies'].values()] + [(str(JOBS), 'the job'), (str(ROOT), 'this repository')]
    if Path(j.get('port') or '').is_absolute(): ours.insert(0, (j['port'], 'the port'))           # a port outside the repository: its folder is nobody's business
    for path, word in ours:
        for p in {path, path.replace('\\', '/'), clean(path, 400)}: text = text.replace(p, word)
    return LOCAL.sub('a local path', evidence.redact(text))


def main(argv=None):
    sys.stdout.reconfigure(encoding='utf-8'); argv = list(sys.argv[1:] if argv is None else argv); command = argv[argv.index('--') + 1:] if '--' in argv else None
    if '--' in argv: argv = argv[:argv.index('--')]
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('do', choices=['permissions', 'may', 'pick', 'start', 'next', 'status', 'facts', 'plan', 'use', 'part', 'test', 'prove', 'gate', 'fail', 'cause', 'decide', 'confirm', 'finish', 'report', 'repair']); a.add_argument('a', nargs='?'); a.add_argument('b', nargs='?')
    for x in ('target', 'source', 'engine', 'drop', 'repo', 'free', 'licence', 'verdict', 'why', 'what', 'method', 'family', 'file', 'text', 'console', 'note', 'gap', 'number', 'genres', 'again'): a.add_argument('--' + x)
    a.add_argument('--from', dest='origins'); a.add_argument('--year', type=int); a.add_argument('--ram', type=float); a.add_argument('--disk', type=float); a.add_argument('--fame', type=int)
    for x in ('init', 'start', 'pass', 'fail', 'json'): a.add_argument('--' + x, action='store_true')
    a = a.parse_args(argv)
    def need(*names):
        for n in names:
            if not getattr(a, n): raise Stop(f'{a.do} needs --{n}')

    rules = permissions()
    if a.do == 'permissions':
        if a.init:
            if MINE.exists(): raise Stop(f'{MINE.name} is there already')
            MINE.write_text((DATA / 'permissions.default.json').read_text(encoding='utf-8'), encoding='utf-8', newline='\n'); print(f'written: factory/{MINE.name}. Fill it in once; git ignores it. What each line allows: .claude/skills/port-factory/autonomy.md')
        print(('from factory/permissions.json' if MINE.exists() else 'defaults, no factory/permissions.json') + '\n' + '\n'.join(f'  {k}: {v if k != "copies" else ", ".join(v) or "none named"}' for k, v in rules.items())); return 0
    if a.do == 'may':
        if a.a in NEVER or not isinstance(rules.get(a.a), bool): raise Stop(f'"{a.a}" is no permission that can be given', 4)
        print(f'{a.a}: ' + ('allowed' if rules[a.a] else 'NOT allowed. Do not look for a way round: take the other branch in .claude/skills/port-factory/autonomy.md')); return 0 if rules[a.a] else 4
    if a.do == 'pick':
        t = machine_key(a.target) if a.target else None
        if a.target and not t: raise Stop(f'"{a.target}" is no machine in factory/machines.json')
        got, silent = candidates(t)
        if silent: print('Port Radar is silent: no wishes, only games with free code and data')
        for c in got[:8]: print(f'{c["score"]:5}  {c["game"]} -> {name(c["target"])} | whole {c["whole"]}%, one place {c["demo"]}% | {c["why"]}')
        if not got: raise Stop('nothing can be begun now. What would change that: a copy named in factory/permissions.json, a toolchain, or a machine given with --target', 2)
        if not a.start: print('\nTo begin the first one: add --start'); return 0
        c = got[0]; j, _ = start(c['game'], c['target'], facts=c.get('facts'), repo=c.get('repo'), free=c.get('free', '')); print(); print_action(next_action(j, rules), j); return 0
    if a.do == 'start':
        if not a.a: raise Stop('name the game')
        given = None
        if not a.target:
            a.target = next((m for p in packs.packs() if not packs.problems(p) for m in p['machines']), None); need('target'); print(f'no machine was named: {name(a.target)}, it has a target pack\n')
        if a.origins and a.source: given = {'title': a.a, 'year': a.year, 'platforms': machines_in(a.origins), 'genres': (a.genres or '').split(',') if a.genres else [], 'fame': a.fame or 0, 'needs': {k: v for k, v in (('ram', a.ram), ('disk', a.disk)) if v} or None, 'sources': [a.source], 'silent': []}
        if a.free and not link(a.free): raise Stop('--free: the https address where the licence of the game\'s data stands')
        j, here = start(a.a, a.target, origins=machines_in(a.origins) if a.origins else None, facts=given, repo=link(a.repo) if a.repo else None, free=a.free or '', engine=a.engine or '', again=a.again or '')
        if here: print('BEGUN BY OTHERS: ' + '; '.join(f'{p["title"]} ({p["state"]}) {p["url"]}' for p in here[:3]) + '\n')
        print(f'Port Radar: {j["radar"]["state"]}'); [print(strategy.show(r)) for r in j['routes']]; print(); print_action(next_action(j, rules), j); return 0
    if a.do == 'repair':
        p = folder(a.a or '') / 'job.json'; b = p.with_suffix('.bak')
        try: bad = check_job(json.loads(b.read_text(encoding='utf-8')))
        except (OSError, ValueError) as e: bad = [str(e)]
        if bad: raise Stop(f'the copy cannot be used: {bad[0]}')
        if p.exists(): p.with_suffix('.damaged').write_bytes(p.read_bytes())
        put(p, b.read_text(encoding='utf-8')); print(f'{a.a}: back at the state before the last change; the damaged file is kept as job.damaged'); return 0
    if a.do == 'status' and not a.a:
        for i in all_ids():
            j = read_quiet(i); print(f'{i}: ' + (f'{j["status"]} | {j["stage"]} | {j.get("scope")} | {j["hours"]:.1f} h' if j else 'DAMAGED, see: python tools/factory.py next ' + i))
        if not all_ids(): print('no jobs yet')
        return 0
    j = pick_one(a.a)
    if a.do in ('next', 'status'):
        # A blocked job comes back by itself when what it lacked is there.
        if j['status'] == 'blocked' and a.do == 'next':
            t = {**j, 'status': 'active'}
            if not next_action(t, rules)['do'].startswith(('end the job',)) and 'budget' not in j.get('end_why', ''): j['status'] = 'active'; j.pop('end_why', None); j['decisions'].append({'at': now(), 'what': 'the job goes on', 'why': 'what it was blocked by is no longer missing'})
        act, changed = refresh(j, rules)
        if changed or j['status'] == 'active' and a.do == 'next': save(j)
        if a.json: print(json.dumps(act if a.do == 'next' else j, ensure_ascii=False, indent=1)); return 0
        print_action(act, j)
        if a.do == 'status':
            print(f'\nfacts: {", ".join(map(name, j["facts"]["platforms"]))}, {j["facts"].get("year")}, needs {j["facts"].get("needs")}; copy: {j["copy"]["state"]}; Port Radar: {j["radar"].get("state")} {j["radar"].get("at")}'); [print(strategy.show(r, True)) for r in j['routes']]
            have, miss = missing(j); print(f'\ngate "{j["stage"]}"'); [print(f'  have    {k}: {e.get("seen") or e.get("command") or e.get("file")}') for k, e in have.items()]; [print(f'  missing {n["key"]}: {why}') for n, why in miss]
            for x in j['attempts']: print(f'  attempt {x["n"]} at {x["stage"]} on {x["route"]}: {x["method"]} - {x["why"]} | cause: {x.get("family", "not written down")}')
        return 0
    if a.do == 'report': print(report(j)); return 0
    if j['status'] in ENDS and a.do not in ('confirm', 'cause'): raise Stop(f'{j["id"]} has ended: {j["status"]}')
    if a.do == 'facts':
        need('source'); f = j['facts']
        if not link(a.source): raise Stop('--source must be an https address')
        if a.origins: f['platforms'] = list(dict.fromkeys(f['platforms'] + machines_in(a.origins)))
        if a.drop: f['platforms'] = [k for k in f['platforms'] if k != a.drop]
        for k, v in (('year', a.year), ('fame', a.fame)): f[k] = v if v else f.get(k)
        if a.genres: f['genres'] = a.genres.split(',')
        if a.ram or a.disk: f['needs'] = {**(f.get('needs') or {}), **{k: v for k, v in (('ram', a.ram), ('disk', a.disk)) if v}}
        if a.engine: j['engine'] = a.engine
        if a.repo: j['repo'] = link(a.repo) or None
        f['sources'] = list(dict.fromkeys(f['sources'] + [a.source])); j['radar']['due'] = True; print('kept. Compare the routes anew: python tools/factory.py plan ' + j['id'])
    elif a.do == 'plan':
        for p in [p for p in ask_radar(j) if p['state'] in ('playable', 'complete')][:3]: print(f'ON THIS MACHINE ALREADY: {p["title"]} ({p["state"]}) {p["url"]}. If ours would do nothing better: python tools/factory.py finish {j["id"]} --why "it exists: ..."')
        print(f'Port Radar: {j["radar"]["state"]}' + (f'; no answer about {", ".join(j["radar"]["silent"])}' if j['radar']['silent'] else '')); [print(strategy.show(r)) for r in j['routes']]
        if j['stage'] == 'research' and route(j): j['first'] = {k: route(j)['chance'][k] for k in ('whole', 'demo')}
    elif a.do == 'use':
        need('why'); r = next((x for x in j['routes'] if x['id'] == a.b and x['status'] != 'dead'), None)
        if not r or not strategy.scope_of(r['chance']): raise Stop(f'{a.b} is no route that can be taken')
        if ORDER.index(j['stage']) > ORDER.index('experiments'): raise Stop('work on the present route has begun: end it with fail first')
        if o := route(j): o['status'] = 'waiting'
        r['status'] = 'active'; j.update(active=r['id'], scope=strategy.scope_of(r['chance'])); j['decisions'].append({'at': now(), 'what': f'route {r["id"]}: {r["title"]}', 'why': clean(a.why, 300)})
    elif a.do == 'part':
        if not link(a.b): raise Stop('the address of the code, https')
        if a.verdict:
            need('licence', 'why')
            if a.verdict not in VERDICTS: raise Stop(f'--verdict: {", ".join(VERDICTS)}')
            v = {'licence': clean(a.licence, 60), 'verdict': a.verdict, 'why': clean(a.why, 300)}
        else: v = check(a.b)
        j['parts'][a.b] = {**{k: v.get(k) for k in ('licence', 'verdict', 'why', 'changed', 'idle')}, 'at': now()}; print(json.dumps(v, ensure_ascii=False))
        if v['verdict'] == 'by_hand': j['parts'].pop(a.b); print(f'Read the licence yourself, then: python tools/factory.py part {j["id"]} {a.b} --licence NAME --verdict use --why "where it stands"')
        elif v['verdict'] not in outside(route(j)).get(a.b, VERDICTS):
            was = route(j)['title']; end_route(j, f'{a.b}: {v["why"]}'); print(f'The route "{was}" is ended: its outside code cannot be used.')
    elif a.do == 'test':
        r = route(j); e = a.b
        if not r or e not in r['experiments']: raise Stop(f'the route has no experiment "{e}": {", ".join(r["experiments"]) if r else "no route"}')
        if j['stage'] not in ('strategy', 'target', 'experiments'): raise Stop(f'experiments belong to the first stages, the job is at {j["stage"]}')
        if getattr(a, 'pass') == a.fail: raise Stop('--pass or --fail')
        if TABLE[e]['copy'] and j['copy']['state'] == 'none': raise Stop(f'"{e}" needs the game\'s files, and no copy is named in factory/permissions.json', 4)
        p = Path(a.file or '')
        if not a.file or not p.is_file() or p.stat().st_size < 40: raise Stop('--file: the log or notes of the experiment, at least 40 bytes', 2)
        gap = {}
        for x in (a.gap or '').split(',') if a.gap else []:
            k, _, v = x.partition('=')
            if k not in ('power', 'ram') or not re.fullmatch(r'\d+(\.\d+)?', v) or not evidence.number_in(p, v): raise Stop(f'--gap power=N,ram=N: how many times too weak the machine is for this scope, after the reductions; both numbers must stand in {p.name}', 2)
            gap[k] = float(v)
        if gap: j['measured'][j['scope']] = {**j['measured'].get(j['scope'], {}), **gap}
        store = folder(j['id']) / 'evidence'; store.mkdir(parents=True, exist_ok=True); (store / f'{r["id"]}-{e}{p.suffix}').write_bytes(p.read_bytes())
        r['results'][e] = {'result': 'pass' if getattr(a, 'pass') else 'fail', 'at': now(), 'file': p.name, 'sha256': evidence.sha(p)}; before = dict(r['chance']); rescore(j)
        print(f'{r["id"]}: whole {before["whole"]}% -> {r["chance"]["whole"]}%, one place {before["demo"]}% -> {r["chance"]["demo"]}%')
        if a.fail: end_route(j, f'experiment "{e}" failed: {TABLE[e]["kills"]}'); print(f'The route is ended. In use now: {(route(j) or {}).get("title", "none")}')
        else: kill(j)
    elif a.do == 'prove': e = prove(j, a.b, a.file, a.number, command); print(f'kept: {a.b} ' + json.dumps({k: v for k, v in e.items() if k not in ('time', 'kind')}, ensure_ascii=False))
    elif a.do == 'gate':
        was = j['stage']; gate(j); print(f'the gate "{was}" is open' + (f', now: {j["stage"]}' if j['status'] in OPEN else f'. The job ended: {j["status"]}'))
    elif a.do == 'fail':
        need('why', 'method'); r = route(j)
        if not r: raise Stop('no route in use')
        same = [x for x in j['attempts'] if x['route'] == r['id'] and x['stage'] == j['stage']]
        if any(x['method'].strip().lower() == clean(a.method, 200).strip().lower() for x in same): raise Stop('this method was tried at this stage already: a second attempt must change the method', 2)
        j['attempts'].append({'n': len(j['attempts']) + 1, 'stage': j['stage'], 'route': r['id'], 'at': now(), 'method': clean(a.method, 200), 'why': clean(a.why, 300)}); rescore(j); left = int(rules['budget']['attempts']) - len(same) - 1
        print(f'attempt {len(same) + 1} of {int(rules["budget"]["attempts"])} at this stage; {r["id"]} now whole {r["chance"]["whole"]}%, one place {r["chance"]["demo"]}%')
        if left <= 0: got = end_route(j, f'{len(same) + 1} different attempts at "{STAGES[r and j["stage"]]["title"]}" failed; the last: {clean(a.why, 160)}'); print({'demo': 'The whole game is given up; the playable first place goes on to a release.', 'route': f'The route is ended. In use now: {(route(j) or {}).get("title")}', 'none': 'The route is ended and no other is left.'}[got])
        else: kill(j)
    elif a.do == 'cause':
        need('family', 'file', 'text'); x = next((x for x in j['attempts'] if str(x['n']) == str(a.b)), None); p = ROOT / a.file; known = ((pack(j) or {}).get('families') or {}).get('ids', [])
        if not x: raise Stop(f'no attempt {a.b}')
        if a.family not in known: raise Stop(f'{a.family} is no family of this target: {", ".join(known)}. A new kind of cause gets a new family in the chapter and in the pack')
        if len(a.text) < 15 or not p.is_file() or p.suffix != '.md' or not p.resolve().is_relative_to(ROOT.resolve()) or a.text not in p.read_text(encoding='utf-8'): raise Stop(f'the phrase (15 letters or more) does not stand in {a.file}: write the cause down there first', 2)
        x.update(family=a.family, written_to=Path(a.file).as_posix(), cause=clean(a.text, 200)); print(f'attempt {x["n"]}: {a.family}, {a.file}')
    elif a.do == 'decide': need('what', 'why'); j['decisions'].append({'at': now(), 'what': clean(a.what, 200), 'why': clean(a.why, 400)}); print('kept')
    elif a.do == 'confirm':
        need('console', 'note')
        if j['status'] not in ('released', 'demo_released'): raise Stop('only a finished release can be confirmed')
        j['console'] = {'model': clean(a.console, 60), 'note': clean(a.note, 300), 'at': now()}; print('kept. Change "emulator only" in the README of the port')
    elif a.do == 'finish': finish(j, clean(a.why, 500) if a.why else '', rules); print(f'{j["id"]}: {j["status"]} - {j["end_why"]}')
    act, _ = refresh(j, rules); save(j)
    if a.do not in ('decide', 'cause', 'confirm'): print(); print_action(act, j)
    return 0


if __name__ == '__main__':
    try: sys.exit(main())
    except Stop as e: print(e); sys.exit(e.code)
    except Silent as e: print(f'{e}. Go on without it.'); sys.exit(3)
