"""JSON over HTTPS for the factory's tools: a cache on disk, a pause between questions, a timeout, and a plain answer when a site is
silent. Only reads, only public addresses, no keys. Used by radar.py and gamefacts.py; not a command of its own."""
import hashlib, json, os, time, urllib.error, urllib.request
from pathlib import Path
from urllib.parse import urlsplit

CACHE = Path(os.environ.get('FACTORY_CACHE') or Path(__file__).resolve().parents[1] / 'build/factory-cache')
AGENT = 'port-factory/1'
TIMEOUT, MOST, REST = 15, 8_000_000, 300          # seconds, bytes, seconds a silent site is left alone


class Silent(Exception):
    """The site did not answer and nothing about the question is kept on disk."""


def put(path, text):
    """The whole file or the old one, never half. Windows holds a fresh file for a moment (virus scanner, index): try again for two seconds."""
    path.parent.mkdir(parents=True, exist_ok=True); new = path.with_suffix(f'.{os.getpid()}.tmp')
    for turn in range(20):
        try: new.write_text(text, encoding='utf-8', newline='\n'); os.replace(new, path); return
        except PermissionError:
            if turn == 19: raise
            time.sleep(.1)


def _write(path, value):
    try: put(path, json.dumps(value))
    except OSError: pass                                           # a cache that cannot be written is no reason to stop


def _read(path):
    try: return json.loads(path.read_text(encoding='utf-8'))
    except (OSError, ValueError): return None                        # a damaged file of the cache is no answer, nothing more


def get(url, hours=6, gap=.6, opener=urllib.request.urlopen, sleep=time.sleep):
    """{'body', 'age': seconds, 'from': 'site' | 'cache' | 'old cache'}; body is None when the site says there is no such thing (404).
    An answer older than `hours` is asked for again; when the site is silent the old one is given and says so."""
    host = urlsplit(url).netloc
    if urlsplit(url).scheme != 'https' and not host.startswith(('127.0.0.1', 'localhost')): raise ValueError(f'only https is read: {url[:80]}')
    kept_at, down_at, last_at = CACHE / (hashlib.sha256(url.encode()).hexdigest()[:32] + '.json'), CACHE / f'down-{host.replace(":", "_")}.json', CACHE / f'last-{host.replace(":", "_")}.json'
    kept, now = _read(kept_at), time.time()
    if not (isinstance(kept, dict) and isinstance(kept.get('at'), (int, float)) and 'body' in kept): kept = None
    age = now - kept['at'] if kept else None
    if kept and age < hours * 3600: return {'body': kept['body'], 'age': int(age), 'from': 'cache'}
    why, down = 'it was silent a moment ago', _read(down_at)
    if not (isinstance(down, dict) and now < down.get('until', 0)):
        for turn in range(3):
            last = _read(last_at)
            if isinstance(last, dict): sleep(between(last.get('at', 0) + gap - time.time(), gap))
            _write(last_at, {'at': time.time()})
            try:
                with opener(urllib.request.Request(url, headers={'User-Agent': AGENT, 'Accept': 'application/json'}), timeout=TIMEOUT) as r: raw = r.read(MOST + 1)
                if len(raw) > MOST: raise ValueError('the answer is too large')
                body = json.loads(raw)
                if isinstance(body, dict) and body.get('error'): raise ValueError('it answered with an error')      # "too busy" with code 200 must not be kept as an answer
                _write(kept_at, {'at': time.time(), 'url': url, 'body': body})
                return {'body': body, 'age': 0, 'from': 'site'}
            except urllib.error.HTTPError as e:
                if e.code in (404, 410):
                    _write(kept_at, {'at': time.time(), 'url': url, 'body': None})
                    return {'body': None, 'age': 0, 'from': 'site'}
                why, wait = f'it answered {e.code}', e.headers.get('Retry-After', '') if e.headers else ''
                # It asks for a pause: two short pauses are worth it, a long one is not.
                if e.code == 429 and turn < 2 and wait.isdigit() and int(wait) <= 30: sleep(int(wait) + 1); continue
                rest = int(wait) if wait.isdigit() else REST
            except (OSError, ValueError) as e: why, rest = str(getattr(e, 'reason', e))[:120] or type(e).__name__, REST
            _write(down_at, {'until': time.time() + min(rest, 3600), 'why': why})
            break
    if kept: return {'body': kept['body'], 'age': int(age), 'from': 'old cache'}
    raise Silent(f'{host} does not answer ({why})')


def between(n, most): return max(0, min(n, most))
