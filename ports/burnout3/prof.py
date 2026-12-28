"""python ports/burnout3/prof.py [СЕКУНД_ДО] [ЗАМЕРОВ] – где проводит время каждый поток: эмулятор с отладочным портом (127.0.0.1:24689), сотни остановок, счёт функций по адресам. Медленнее игры, доли – ориентир, не скорость консоли."""
import bisect, collections, os, re, socket, subprocess, sys, time
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; root = here.parents[1]; emu = root / 'build/azahar-b3'; cfg = emu / 'user/config/qt-config.ini'; sys.path.insert(0, str(root / 'tools')); from quiet import hidden
wait = float(sys.argv[1]) if len(sys.argv) > 1 else 45; N = int(sys.argv[2]) if len(sys.argv) > 2 else 400; nm = root.parents[1] / 'devkitPro/devkitARM/bin/arm-none-eabi-nm.exe'
S = sorted((int(l.split()[0], 16), l.split()[2]) for l in subprocess.run([str(nm), str(here / 'build/3ds/burnout3.elf')], capture_output=True, text=True).stdout.splitlines() if len(l.split()) == 3 and l.split()[1] in 'Tt' and not l.split()[2].startswith('$')); A = [a for a, _ in S]
def name(p): i = bisect.bisect_right(A, p) - 1; return S[i][1] if i >= 0 and p < 0x2000000 else f'{p:08X}'
def ini(on):
    t = cfg.read_text(encoding='utf-8'); t = re.sub(r'^(use_gdbstub|gdbstub_port)(\\default)?=.*\n', '', t, flags=re.M)
    if on: t = t.replace('[Debugging]\n', '[Debugging]\nuse_gdbstub\\default=false\nuse_gdbstub=true\ngdbstub_port\\default=false\ngdbstub_port=24689\n') if '[Debugging]' in t else t + '\n[Debugging]\nuse_gdbstub\\default=false\nuse_gdbstub=true\ngdbstub_port\\default=false\ngdbstub_port=24689\n'
    cfg.write_text(t, encoding='utf-8', newline='\n')
class Gdb:
    def __init__(s, port): s.k = socket.create_connection(('127.0.0.1', port), 5); s.k.settimeout(5); s.b = b''
    def send(s, c): s.k.sendall(b'$' + c.encode() + b'#%02x' % (sum(c.encode()) & 255))
    def recv(s):
        while True:
            m = re.search(rb'\$([^#]*)#..', s.b)
            if m: s.b = s.b[m.end():]; s.k.sendall(b'+'); return m[1].decode('latin-1')
            d = s.k.recv(65536)
            if not d: raise EOFError
            s.b += d
    def ask(s, c): s.send(c); return s.recv()
def main():
    sd = emu / 'user/sdmc/3ds/burnout3'
    for f in [*sd.glob('*.on'), *sd.glob('*.txt')]: f.unlink()
    if os.environ.get('TRACK'): (sd / 'track.txt').write_text(os.environ['TRACK']); (sd / 'piloto_ia.on').write_text('') # трасса, за рулём пилот игры
    (sd / 'video_falso.on').write_text(''); (sd / 'auto.txt').write_bytes((here / 'routes/race.txt').read_bytes()); ini(True); p = hidden([str(emu / 'azahar.exe'), str(here / 'build/3ds/burnout3.cxi')], emu); g = None
    try:
        for _ in range(40):
            time.sleep(.5)
            try: g = Gdb(24689); break
            except OSError: pass
        if not g: sys.exit('порт отладки не открылся')
        print('связь:', g.ask('?')[:80]); g.send('c'); time.sleep(wait); C = collections.defaultdict(collections.Counter); L = collections.defaultdict(collections.Counter); n = 0; t0 = time.time(); K = {}
        while n < N and time.time() - t0 < 60:
            g.k.sendall(b'\x03'); g.recv()
            if not n % 50: r = g.ask('qfThreadInfo'); K = [t for t in r[1:].split(',') if t]; r = g.ask('qsThreadInfo')
            for t in K:
                g.ask('Hg' + t); x = g.ask('g')
                if len(x) < 128: continue
                R = [int.from_bytes(bytes.fromhex(x[i * 8:i * 8 + 8]), 'little') for i in range(16)]; f = name(R[15]); C[t][f] += 1; L[t][f + ' < ' + name(R[14])] += 1
            n += 1; g.send('c'); time.sleep(.007)
        print('замеров', n, 'за', round(time.time() - t0), 'с')
        for t, c in sorted(C.items(), key=lambda q: -sum(q[1].values())):
            s = sum(c.values()); print(f'--- поток {t}: {s}'); print('  ' + ', '.join(f'{k} {v * 100 / s:.1f}' for k, v in c.most_common(45)))
            if len(c) > 12: print('  кто звал: ' + ', '.join(f'{k} {v * 100 / s:.1f}' for k, v in L[t].most_common(60)))
    finally: p.kill(); ini(False)
if __name__ == '__main__': main()
