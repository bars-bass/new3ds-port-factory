"""Shared by the tests: everything a tool writes goes to a temporary folder, and the catalogue is a stand-in. No test uses the network."""
import atexit, json, os, shutil, struct, sys, tempfile, zlib
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

ROOT = Path(__file__).resolve().parents[1]
TMP = Path(tempfile.mkdtemp(prefix='port-factory-')); atexit.register(shutil.rmtree, TMP, True)
os.environ.update(FACTORY_CACHE=str(TMP / 'cache'), FACTORY_JOBS=str(TMP / 'jobs'), FACTORY_PERMISSIONS=str(TMP / 'permissions.json'), FACTORY_OUTCOMES=str(TMP / 'outcomes.json'),
                  FACTORY_TARGETS=str(TMP / 'targets'), PORT_RADAR_API='http://127.0.0.1:9/api', PYTHONUTF8='1')
sys.path.insert(0, str(ROOT / 'tools'))
(TMP / 'targets').mkdir()
# The pack of the tests is the real one with commands that run anywhere.
PACK = json.loads((ROOT / 'factory/targets/new3ds.json').read_text(encoding='utf-8'))
PACK['toolchain']['check'] = PACK['smoke'] = [['python', '--version']]
PACK['emulator'] = {**PACK['emulator'], 'paths': [], 'check': [['python', '--version']]}
PACK['audit'] = [['python', 'tools/evidence.py', '{port}']]
(TMP / 'targets/new3ds.json').write_text(json.dumps(PACK), encoding='utf-8')
from webget import Silent


def port(id, title, on, **more):
    return {'id': id, 'title': title, 'game': title, 'kind': 'port', 'originalPlatform': 'PC (Windows)', 'consoles': on, 'status': 'playable', 'tested': 'hardware', 'sourceUrl': f'https://github.com/someone/port{id}', 'repo': f'someone/port{id}', 'stars': 10, 'wonder': {'year': 2005}, 'summary': '', **more}


def tool(id, name, kind, takes, gives, **more):
    return {'id': id, 'name': name, 'kind': kind, 'inputs': takes, 'outputs': gives, 'helps': [], 'maturity': 'usable', 'license': 'MIT', 'stars': 100, 'sourceUrl': f'https://github.com/someone/tool{id}', **more}


class Site:
    """Answers like the public API: `down` makes it silent; `asked` keeps the addresses."""
    def __init__(self, ports=(), tools=(), requests=(), repos=None): self.rows, self.repos, self.down, self.asked = {'ports': list(ports), 'tools': list(tools), 'requests': list(requests)}, repos or {}, False, []

    def __call__(self, url, hours=6, gap=.6):
        self.asked.append(url)
        if self.down: raise Silent('the site does not answer')
        u = urlsplit(url); q = {k: v[0] for k, v in parse_qs(u.query).items()}; path = u.path.split('/api/')[-1] if '/api/' in u.path else u.path
        if u.netloc == 'api.github.com': return {'body': self.repos.get(u.path[7:], {'license': {'spdx_id': 'MIT'}, 'pushed_at': '2026-12-01T00:00:00Z'}), 'age': 0, 'from': 'site'}
        if '/' in path: kind, id = path.split('/'); return {'body': next((r for r in self.rows[kind] if r['id'] == int(id)), None), 'age': 0, 'from': 'site'}
        want = set(q.get('console', '').split(',')) - {''}
        def fits(r):
            has = set(r.get('consoles') or []) | set(r.get('inputs') or []) | set(r.get('outputs') or [])
            words = json.dumps(r).lower()
            return (not want or want & has) and (not q.get('kind') or r.get('kind') in q['kind'].split(',') or path == 'requests') and (not q.get('q') or q['q'].lower() in words) and (not q.get('status') or r.get('status') in q['status'].split(','))
        rows = [r for r in self.rows.get(path, []) if fits(r)]; at = int(q.get('offset') or 0)
        return {'body': {'items': rows[at:at + int(q.get('limit') or 60)], 'total': len(rows)}, 'age': 0, 'from': 'site'}


def png(path, w=80, h=70, flat=False, seed=0):
    """A small picture: a slope of grey, or one colour."""
    rows = b''.join(b'\0' + bytes(b for x in range(w) for b in ((30,) * 3 if flat else ((x * 3 + y + seed) % 256,) * 3)) for y in range(h))
    part = lambda k, d: struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d))
    Path(path).write_bytes(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + part(b'IDAT', zlib.compress(rows)) + part(b'IEND', b'')); return str(path)
