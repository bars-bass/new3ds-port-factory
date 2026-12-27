"""Берёт программы с официальных страниц выпусков, проверяет SHA-256 и кладёт в build/tools-dl: для Windows готовые, для Linux и macOS собирает из исходников. Сами программы в репозиторий не входят."""
import hashlib, io, os, platform, subprocess, sys, tarfile, tempfile, urllib.request, zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); R = 'https://github.com/'; C = '3DSGuy/Project_CTR/releases/download/makerom-v0.19.0/makerom-v0.19.0-'; B = 'carstene1ns/3ds-bannertool/releases/download/1.2.3/bannertool-1.2.3-'
SRC = {'makerom': (C + 'win_x86_64.zip', '88df4455e60556374e202d507f54ee03fac7493ec9554ab853157524b6d69db0'), 'bannertool': (B + 'windows.zip', 'd0f277bd875e2ad411844378155d27afe124780fcccbd81d9a594e886e2dd3c4')}
# Готовые программы для Linux требуют glibc 2.38 (Debian 13, Ubuntu 24.04), поэтому на Linux и macOS обе собираются из исходников компилятором ziglang, он уже есть в tools/_venv
CODE = {'makerom': ('3DSGuy/Project_CTR/archive/refs/tags/makerom-v0.19.0.tar.gz', '446bd23919b7e9fa10540a784202d388a0b93ef4d7165f3990481edd2aa2f946', 'makerom', ('src', 'deps/libblz/src', 'deps/libmbedtls/src', 'deps/libyaml/src'),
                    ('-D_GNU_SOURCE', '-Ideps/libblz/include', '-Ideps/libmbedtls/include', '-Ideps/libyaml/include')),
        'bannertool': ('carstene1ns/3ds-bannertool/archive/refs/tags/1.2.3.tar.gz', 'f3d0a83e9691bf425c0ff8a55d633df420c35b70e0309a11a877ad234b238a31', '', ('source',),
                       ('-DVERSION="1.2.3"', '-DSTBI_ONLY_PNG', '-DSTBI_NO_LINEAR', '-DSTBI_NO_STDIO', '-DSTB_VORBIS_NO_PUSHDATA_API', '-DSTB_VORBIS_NO_STDIO', '-DDR_WAV_NO_STDIO', '-Isource', '-Isource/pc'))}
root = Path(__file__).resolve().parents[1]
def load(u, h, name):
    print(f'скачиваю {R + u}', flush=True)
    for i in range(3):
        try: d = urllib.request.urlopen(R + u, timeout=60).read(); break
        except OSError as e:
            if i == 2: sys.exit(f'{name}: не скачалось, {e}')
    if hashlib.sha256(d).hexdigest() != h: sys.exit(f'{name}: контрольная сумма не сошлась, файл не использую')
    return io.BytesIO(d)
def make(name, t, target=None):
    """собрать из исходников; target – для проверки сборки под другую систему"""
    u, h, sub, dirs, fl = CODE[name]; py = root / 'tools/_venv' / ('Scripts/python.exe' if sys.platform == 'win32' else 'bin/python'); target = target or (f'{platform.machine()}-linux-musl' if sys.platform == 'linux' else None)
    if not py.exists(): sys.exit('Сначала запусти ports/asterix-xxl/build.py --check: он ставит компилятор ziglang')
    with tempfile.TemporaryDirectory() as tmp:
        with tarfile.open(fileobj=load(u, h, name)) as z: z.extractall(tmp, **({'filter': 'data'} if hasattr(tarfile, 'data_filter') else {}))      # в 3.11.2 фильтра ещё нет; архив уже сверен по SHA-256
        d = next(Path(tmp).iterdir()) / sub; en = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=tmp + '/zig', ZIG_LOCAL_CACHE_DIR=tmp + '/zig'); opt = ['-O2', '-w', '-fno-sanitize=undefined', *(['-target', target] if target else []), *fl]; print(f'собираю {name}', flush=True)
        for f in d.rglob('lz11.cpp'): f.write_text(f.read_text().replace('u8 pad[padLength] = {0};', 'u8 pad[4] = {0};'))      # массив переменной длины clang так не принимает
        for f in d.rglob('bn_mul.h'): f.write_text(f.read_text().replace('#if defined(MBEDTLS_HAVE_ASM)', '#if 0', 1))      # ассемблер в этой mbedtls не говорит компилятору, что пишет в память: с clang -O2 подпись RSA выходит неверной. Берём запасной вариант на C
        src = [f for x in dirs for f in sorted((d / x).rglob('*')) if f.suffix in ('.c', '.cpp')]
        def one(f): o = f.with_suffix(f.suffix + '.o'); c = f.suffix == '.c'; return o, subprocess.run([py, '-m', 'ziglang', 'cc' if c else 'c++', '-std=c11' if c else '-std=c++17', *opt, '-c', f, '-o', o], cwd=d, env=en, capture_output=True, text=True, encoding='utf-8', errors='replace')
        with ThreadPoolExecutor(4) as p: r = list(p.map(one, src))
        r.append((0, subprocess.run([py, '-m', 'ziglang', 'c++', *opt, *(o for o, _ in r), '-o', t], cwd=d, env=en, capture_output=True, text=True, encoding='utf-8', errors='replace'))) if not any(x.returncode for _, x in r) else 0
        bad = [x.stderr for _, x in r if x.returncode]
        if bad: sys.exit(f'{name}: не собрался\n' + bad[0][:2000])
def get(name):
    exe = name + ('.exe' if sys.platform == 'win32' else ''); t = root / 'build/tools-dl' / exe
    if t.exists(): return t
    t.parent.mkdir(parents=True, exist_ok=True)
    if sys.platform != 'win32': make(name, t); t.chmod(0o755); return t
    z = zipfile.ZipFile(load(*SRC[name], name)); t.write_bytes(z.read(next(n for n in z.namelist() if n.split('/')[-1] == exe))); return t
def model(t):                                             # голоса Silero, лицензия MIT
    h = 'ba41b18f6a707ad93605a162998865e7c087153d2e010a26dd02229dab0e672a'; u = 'https://models.silero.ai/models/tts/ru/v5_cis_base.pt'
    if t.exists() and hashlib.sha256(t.read_bytes()).hexdigest() == h: return
    print(f'скачиваю {u}, 90 МБ', flush=True); d = urllib.request.urlopen(u, timeout=60).read()
    if hashlib.sha256(d).hexdigest() != h: sys.exit('модель голосов: контрольная сумма не сошлась')
    t.write_bytes(d)
if __name__ == '__main__': [print(get(n)) for n in sys.argv[1:] or SRC]
