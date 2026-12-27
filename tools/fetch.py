"""python tools/fetch.py [имя или тег ...] — скачивает исходники из manifest.json на закреплённую версию."""
import json, subprocess, sys
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
root = Path(__file__).resolve().parent; want = set(sys.argv[1:])
for name, t in json.loads((root / 'manifest.json').read_text(encoding='utf-8')).items():
    if name == '_' or (want and name not in want and not want & set(t['tags'])): continue
    d = root / '_src' / name
    git = lambda *a: subprocess.run(['git', '-C', str(d), *a], check=True, capture_output=True, text=True).stdout.strip()
    if not (d / '.git').exists():
        d.mkdir(parents=True, exist_ok=True); git('init', '-q'); git('remote', 'add', 'origin', t['repo'])
    has = subprocess.run(['git', '-C', str(d), 'rev-parse', '-q', '--verify', 'HEAD'], capture_output=True, text=True).stdout.strip()
    if has != t['commit']: git('fetch', '-q', '--depth', '1', '--filter=blob:none', 'origin', t['commit'])
    if 'sparse' in t: git('sparse-checkout', 'set', *t['sparse'])
    git('checkout', '-q', '-f', t['commit'])
    print(f'{name}: {t["commit"][:8]}  {t["what"]}')
