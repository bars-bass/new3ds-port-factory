"""python tools/akella_text.py ФАЙЛ.KWN — русский текст издания «Акеллы» (буквы записаны латинскими кодами, рисунки подменены в шрифте)."""
import re, sys
sys.stdout.reconfigure(encoding='utf-8')
MAP = dict(zip('ABCDEFGHJKLMPRSTUVWYZ03<&XNOQ…ù', 'АВСДЕГШНЬКЫМРЯЙТПЛЖУБОЗИЦХЮЩФЧЭ'))
def strings(d):
    for o in (0, 1):
        u = d[o:o + (len(d) - o) // 2 * 2].decode('utf-16-le', 'replace')
        for m in re.finditer(r'[ -~\u00a0-\u04ff\u2010-\u2030\n\r]{4,}', u): yield m.start() * 2 + o, m.group()
def ru(s): return ''.join(p if i % 2 else ''.join(MAP.get(c, c) for c in p) for i, p in enumerate(re.split(r'(%\w+%)', s)))  # %переменные% не трогаем
if __name__ == '__main__':
    for off, s in sorted(strings(open(sys.argv[1], 'rb').read())): print(f'{off:#x}\t{ru(s)!r}')
