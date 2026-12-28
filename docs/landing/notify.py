"""python docs/landing/notify.py — tells search engines (IndexNow: Bing, Yandex and others) that the pages changed.
Run it after a push, when the pages are already live. The key is public by design: it only proves that we own the site."""
import json, re, sys, urllib.request
from pathlib import Path

DOCS = Path(__file__).resolve().parent.parent
KEY = '20b3eba5ce889bc46e24556b1715dfa8'
SITE = 'https://bars-bass.github.io/new3ds-port-factory/'
urls = re.findall(r'<loc>([^<]+)</loc>', (DOCS / 'sitemap.xml').read_text(encoding='utf-8'))
for u in [SITE + KEY + '.txt', *urls]:
    if urllib.request.urlopen(u, timeout=20).status != 200:
        sys.exit('not live yet: ' + u)
body = json.dumps({'host': 'bars-bass.github.io', 'key': KEY, 'keyLocation': SITE + KEY + '.txt', 'urlList': urls}).encode()
r = urllib.request.urlopen(urllib.request.Request('https://api.indexnow.org/indexnow', body, {'Content-Type': 'application/json; charset=utf-8'}), timeout=30)
print(f'{len(urls)} pages sent, answer {r.status}')
