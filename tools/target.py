"""Target packs: what the factory must know about a machine before it ports anything to it. One file per target, factory/targets/<id>.json,
plus a skill with its chapters. What each field means and how a new pack is made: .claude/skills/port-factory/targets.md

  python tools/target.py list
  python tools/target.py validate new3ds         what is missing or does not hold; exit 0 when the pack can be used
  python tools/target.py check new3ds            are the toolchain and the emulator installed
  python tools/target.py smoke new3ds            build the pack's test program and run it in the emulator
  python tools/target.py prove vita              validate, check and smoke one after another; all pass -> the pack becomes "proven"
  python tools/target.py new vita                draft of a pack: the machine's numbers, and the tools Port Radar knows, to be checked
  python tools/target.py audit vita ports/game   static audit by the pack's own rules (factory/targets/vita.rules.json)

A pack holds commands of this repository only. Nothing from the catalogue or from a web page ever becomes a command here."""
import argparse, json, os, re, shutil, subprocess, sys
from datetime import date
from pathlib import Path
from machines import DATA, MACHINES, ROOT, known, machine_key, name

PACKS = Path(os.environ.get('FACTORY_TARGETS') or DATA / 'targets')
BASIS = ('documented', 'measured', 'chosen', 'estimate')
NEEDED_LIMITS = ('ram_mb', 'frame_ms', 'package_bytes')
CODE = {'.c', '.cc', '.cpp', '.cxx', '.h', '.hpp', '.inc', '.s', '.asm', '.py', '.rs', '.go', '.lua', '.glsl', '.vert', '.frag', '.pica', '.cg', '.json', '.txt', '.cmake', ''}


def load(id_or_path):
    p = Path(id_or_path) if str(id_or_path).endswith('.json') else PACKS / f'{id_or_path}.json'
    try: d = json.loads(p.read_text(encoding='utf-8'))
    except OSError: raise SystemExit(f'no target pack {p.name}. Make one: python tools/target.py new {id_or_path}')
    except ValueError as e: raise SystemExit(f'{p.name} is not valid JSON: {e}')
    if not isinstance(d, dict): raise SystemExit(f'{p.name} is not a pack')
    return d


def packs():
    return [load(p) for p in sorted(PACKS.glob('*.json')) if not p.name.endswith('.rules.json')] if PACKS.exists() else []


def pack_for(machine):
    """The pack of a machine, or None. A 3DS pack is no New 3DS pack: the limits differ."""
    return next((p for p in packs() if machine in (p.get('machines') or [])), None)


def rules_of(pack):
    p = PACKS / f'{pack["id"]}.rules.json'
    return json.loads(p.read_text(encoding='utf-8'))['rules'] if p.exists() else []


def problems(pack):
    """Everything that keeps a pack from being used, as plain sentences."""
    out = []; say = out.append
    text = lambda d, *names: [f'{n} is empty' for n in names if not (isinstance(d.get(n), str) and d[n].strip())]
    commands = lambda v: isinstance(v, list) and v and all(isinstance(c, list) and c and all(isinstance(w, str) for w in c) for c in v)
    here = lambda p: isinstance(p, str) and p and (ROOT / p.split('#')[0]).exists()
    out += text(pack, 'id', 'skill', 'problems')
    if not re.fullmatch(r'[a-z0-9_]{2,30}', str(pack.get('id'))): say('id: small letters, digits and _ only')
    if not pack.get('machines') or any(m not in MACHINES for m in pack['machines']): say('machines: keys from factory/machines.json')
    if pack.get('status') not in ('draft', 'usable', 'proven'): say('status: draft, usable or proven')
    if pack.get('status') == 'draft': say('status is draft: fill the pack in, then set it to usable')
    if pack.get('status') == 'proven' and not pack.get('proof'): say('proven, but proof does not say by what')
    for f in ('skill', 'problems'):
        if pack.get(f) and not here(pack[f]): say(f'{f}: no such file {pack[f]}')
    limits = pack.get('limits') if isinstance(pack.get('limits'), dict) else {}
    for n in NEEDED_LIMITS:
        if n not in limits: say(f'limits.{n} is missing')
    for n, l in limits.items():
        if not isinstance(l, dict) or isinstance(l.get('value'), bool) or not isinstance(l.get('value'), (int, float)) or l['value'] <= 0: say(f'limits.{n}: value must be a number above 0'); continue
        if l.get('basis') not in BASIS: say(f'limits.{n}: basis must be one of {", ".join(BASIS)}')
        if not (str(l.get('source', '')).startswith('https://') or here(l.get('source'))): say(f'limits.{n}: source must be an https address or a file of this repository')
    tool, emu, fam = (pack.get(k) if isinstance(pack.get(k), dict) else {} for k in ('toolchain', 'emulator', 'families'))
    out += [f'toolchain.{x}' for x in text(tool, 'name', 'url', 'get')] + [f'emulator.{x}' for x in text(emu, 'name', 'url', 'get', 'headless')]
    if not commands(tool.get('check')): say('toolchain.check: a list of commands, each a list of words')
    if not (commands(emu.get('check')) or (isinstance(emu.get('paths'), list) and emu['paths'])): say('emulator: check (commands) or paths (files, one of which must exist)')
    for f in ('proves', 'does_not_prove'):
        if not emu.get(f): say(f'emulator.{f}: say what a run in it proves and what it does not')
    for f in ('smoke', 'audit'):
        if not commands(pack.get(f)): say(f'{f}: a list of commands, each a list of words')
    if commands(pack.get('audit')) and not any('{port}' in w for c in pack['audit'] for w in c): say('audit: one command must have {port}')
    if not (pack.get('package') or {}).get('formats'): say('package.formats is empty')
    body = (ROOT / fam['file']).read_text(encoding='utf-8') if here(fam.get('file')) else ''
    if not body: say('families.file: the chapter with the bug families of this machine')
    if not fam.get('ids'): say('families.ids is empty')
    for i in fam.get('ids') or []:
        if body and not re.search(rf'\b{re.escape(str(i))}\b', body): say(f'families: {i} is not in {fam["file"]}')
    if not isinstance(pack.get('decisions'), dict) or not pack['decisions']: say('decisions: what the port does when nobody can be asked (screens, buttons, 3D, first run on a console)')
    stages = {s['id'] for s in json.loads((DATA / 'stages.json').read_text(encoding='utf-8'))['stages']}
    for s, needs in (pack.get('gates') or {}).items():
        if s not in stages: say(f'gates: no stage {s}')
        for n in needs if isinstance(needs, list) else [{}]:
            if n.get('kind') not in ('run', 'file', 'shot', 'number', 'notes') or not n.get('key') or not n.get('what'): say(f'gates.{s}: key, kind and what are needed')
    try: rules = rules_of(pack)
    except (ValueError, KeyError, TypeError) as e: rules = []; say(f'rules file cannot be read: {e}')
    if any('tools/target.py' in c and 'audit' in c for c in pack.get('audit') or [] if isinstance(c, list)) and not rules: say('audit uses the rules of the pack, and there are none')
    for r in rules: out += rule_problems(r, fam.get('ids') or [])
    return out


def rule_problems(r, families):
    """A rule proves itself: it finds its `bad` example and leaves its `good` one alone."""
    who = f'rule {r.get("id")}'
    if any(not isinstance(r.get(k), str) or not r[k] for k in ('id', 'family', 'files', 'pattern', 'why', 'fix', 'bad', 'good')): return [f'{who}: id, family, files, pattern, why, fix, bad and good are needed']
    try: rx = re.compile(r['pattern'], re.M)
    except re.error as e: return [f'{who}: pattern: {e}']
    out = [] if r['family'] in families else [f'{who}: family {r["family"]} is not in families.ids']
    if not rx.search(r['bad']): out.append(f'{who} does not find its own bad example')
    if rx.search(r['good']): out.append(f'{who} complains about its own good example')
    return out


def words(command, **values):
    """One command of a pack as this system runs it."""
    out = list(command)
    for k, v in values.items(): out = [w.replace('{' + k + '}', str(v)) for w in out]        # braces of the command itself stay as they are
    if out[0] == 'python': return [sys.executable, *out[1:]]
    # In Windows the plain name may find the bash of WSL, which does not see this folder.
    git = [Path(os.environ.get('ProgramFiles', 'C:/Program Files')) / 'Git/bin/bash.exe'] if out[0] == 'bash' and os.name == 'nt' else []
    return [next((str(g) for g in git if g.exists()), None) or shutil.which(out[0]) or out[0], *out[1:]]


def run_all(commands, timeout=1800, **values):
    """(exit code, what was printed): stops at the first command that fails."""
    said = ''
    for c in commands:
        line = words(c, **values)
        try: r = subprocess.run(line, cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=timeout, env={**os.environ, 'PYTHONUTF8': '1'}, stdin=subprocess.DEVNULL)
        except (OSError, subprocess.TimeoutExpired) as e: return 127, said + f'$ {" ".join(c)}\n{type(e).__name__}: {e}\n'
        said += f'$ {" ".join(c)}\n{r.stdout}{r.stderr}\n'
        if r.returncode: return r.returncode, said
    return 0, said


def check(pack, what):
    part = pack[what]
    if part.get('paths'):
        hit = next((p for p in part['paths'] if (ROOT / p).exists()), None)
        if not hit: return 1, f'{part["name"]} was not found at any of: {", ".join(part["paths"])}\n{part["get"]}'
        if not part.get('check'): return 0, f'{part["name"]}: found {hit}'
    code, said = run_all(part['check'], 120)
    return code, said + ('' if not code else f'{part["name"]} is not ready. {part["get"]}')


def new(machine, out=None):
    """A draft with everything the table and the catalogue know. It does not pass validate until its empty fields are filled."""
    from radar import Radar, line
    from webget import Silent
    m = MACHINES[machine]; cards, said = [], 'Port Radar was silent: look for the toolchain and the emulator yourself'
    try:
        cards = [t for t in Radar().tools(target=machine, kind='sdk,graphics,audio,factory') if not t['idle']][:12]; said = 'candidates from Port Radar, written by strangers: check licence, activity and documentation before use'
    except Silent: pass
    limits = {'ram_mb': {'value': m.get('app_ram') or m.get('ram'), 'basis': 'estimate', 'source': m.get('source', ''), 'note': 'memory of the whole system: replace it with what a program gets, from the documentation of the toolchain'}} if m.get('ram') else {}
    pack = {'id': machine, 'machines': [machine], 'status': 'draft', 'proof': '', 'skill': f'.claude/skills/port-{machine}/SKILL.md', 'limits': limits, 'toolchain': {'name': '', 'url': '', 'check': [], 'get': ''},
            'emulator': {'name': '', 'url': '', 'check': [], 'get': '', 'headless': '', 'proves': [], 'does_not_prove': []}, 'smoke': [], 'audit': [['python', 'tools/target.py', 'audit', machine, '{port}']], 'package': {'formats': [], 'how': ''},
            'families': {'file': f'.claude/skills/port-{machine}/families.md', 'ids': []}, 'problems': f'.claude/skills/port-{machine}/problems.md', 'decisions': {}, 'gates': {},
            'machine': {k: m[k] for k in ('cpu', 'isa', 'bits', 'big', 'mhz', 'cores', 'ram', 'video', 'gpu', 'gfx', 'api', 'screen', 'input', 'storage', 'note') if k in m}, 'candidates': {'about': said, 'tools': [line(t) for t in cards]}}
    p = Path(out) if out else PACKS / f'{machine}.json'
    if p.exists(): raise SystemExit(f'{p} is there already')
    p.parent.mkdir(parents=True, exist_ok=True); p.write_text(json.dumps(pack, ensure_ascii=False, indent=2) + '\n', encoding='utf-8', newline='\n')
    return p, pack


def audit(pack, dirs):
    """Findings of the pack's rules in the port's own code. `audit: ok RULE - reason` on the line keeps one quiet."""
    out = []
    for d in map(Path, dirs):
        for f in sorted(d.rglob('*') if d.is_dir() else [d]):
            if not f.is_file() or f.suffix.lower() not in CODE or f.stat().st_size > 768 << 10 or set(f.parts) & {'build', '.git', 'third_party', '__pycache__'}: continue
            text = f.read_text(encoding='utf-8', errors='replace'); lines = text.splitlines()
            for r in rules_of(pack):
                if not re.search(r['files'], f.name): continue
                for m in re.finditer(r['pattern'], text, re.M):
                    n = text.count('\n', 0, m.start()); at = lines[n] if n < len(lines) else ''
                    if f'audit: ok {r["id"]}' not in at: out.append({'level': r.get('level', 'error'), 'rule': r['id'], 'family': r['family'], 'at': f'{f.as_posix()}:{n + 1}', 'why': r['why'], 'fix': r['fix']})
    return out


def main():
    sys.stdout.reconfigure(encoding='utf-8')
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); a.add_argument('what', choices=['list', 'validate', 'check', 'smoke', 'prove', 'new', 'audit']); a.add_argument('id', nargs='?'); a.add_argument('dirs', nargs='*'); a.add_argument('--out')
    a = a.parse_args()
    if a.what == 'list':
        for p in packs(): bad = problems(p); print(f'{p.get("id")}: {", ".join(name(m) for m in p.get("machines", []))} | {p.get("status")} | ' + ('ready to use' if not bad else f'{len(bad)} things missing'))
        return 0
    if not a.id: print(__doc__); return 1
    if a.what == 'new':
        k = machine_key(a.id)
        if not k or not known(k): print(f'"{a.id}" has no row with a processor in factory/machines.json. Add it with its source first.'); return 1
        p, pack = new(k, a.out); bad = problems(pack)
        print(f'draft: {p}\n{pack["candidates"]["about"]}'); [print('  ' + t) for t in pack['candidates']['tools']]; print(f'still to fill in ({len(bad)}), in the order of .claude/skills/port-factory/targets.md:'); [print('  - ' + b) for b in bad]
        return 0
    pack = load(a.id)
    if a.what == 'audit':
        found = audit(pack, a.dirs); bad = [f for f in found if f['level'] == 'error']
        for f in found: print(f'[{f["level"].upper()}] {f["rule"]} ({f["family"]}) {f["at"]}\n  {f["why"]}\n  Fix: {f["fix"]}')
        print(f'{len(bad)} errors, {len(found) - len(bad)} warnings by {len(rules_of(pack))} rules'); return bool(bad) or not a.dirs
    bad = problems(pack)
    if a.what in ('validate', 'prove'):
        print(f'{pack["id"]}: ' + ('the pack is complete' if not bad else f'{len(bad)} things missing')); [print('  - ' + b) for b in bad]
        if bad: return 1
        if a.what == 'validate': return 0
    for what in {'check': ['toolchain', 'emulator'], 'smoke': ['smoke'], 'prove': ['toolchain', 'emulator', 'smoke']}[a.what]:
        code, said = run_all(pack['smoke']) if what == 'smoke' else check(pack, what)
        print(f'{what}: ' + ('ok' if not code else f'FAILED ({code})') + f'\n{said.strip()[-1500:]}')
        if code: return 1
    if a.what == 'prove':
        pack.update(status='proven', proof=pack.get('proof') or f'test program built and run in {pack["emulator"]["name"]} on {date.today()}')
        (PACKS / f'{pack["id"]}.json').write_text(json.dumps(pack, ensure_ascii=False, indent=2) + '\n', encoding='utf-8', newline='\n'); print('proven')
    return 0


if __name__ == '__main__': sys.exit(main())
