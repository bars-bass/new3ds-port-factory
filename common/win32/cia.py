"""python cia.py ПАПКА ИГРА ФАЙЛ_ИГРЫ ВЫХОД.cia [--sd] [--open] [--on МОД ...] [--mods ПАПКА_МОДА ...] [--pics КАРТИНКИ] [--update N] — упаковывает собранный порт в CIA.
Обычно вся игра кладётся внутрь (RomFS), с --sd внутри только программа, а файлы игры лежат на SD.
--mods добавляет моды и кампании внутрь romfs:/mods/ (имена в files/ заглавными, повторы из игры пропускаются).
--open открывает дополнения сразу, без прохождения основной игры; --on включает указанные моды по умолчанию.
--pics кладёт картинки верхнего экрана (tools/mods_art.py). --update N собирает вместо игры маленькое обновление номер N: программа и картинки,
ставится поверх установленной игры и берёт из неё файлы, моды и сохранения. Имя файла – с номером: xxl_patch001.cia.
Значок и баннер рисуются из картинок твоей копии игры. Результат содержит файлы игры: не публиковать."""
import hashlib, os, shutil, subprocess, sys, wave
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8'); here = Path(__file__).resolve().parent; sys.path.insert(0, str(here.parents[1] / 'tools')); from getbin import get; sys.path.insert(0, str(here)); from games import UID, NAME, CODE; GAME = os.environ.get('GAME', 'xxl')      # xxl, xxl2, olympic – отдельные игры
SKIP = {'.exe', '.dll', '.cab', '.hdr', '.ini', '.inx', '.shl', '.bin', '.ico', '.bmp', '.pal', '.txt'}      # установщик и программы Windows, порту не нужны
def link(a, b):
    b.parent.mkdir(parents=True, exist_ok=True)
    try: os.link(a, b)
    except OSError: shutil.copyfile(a, b)
def romfs(game, elb, d):
    """имена заглавными (RomFS различает регистр, Windows нет), одинаковые файлы один раз"""
    link(elb, d / 'GameModule.elb'); seen, alias, names, size = {}, [], set(), 0
    for f in sorted(game.rglob('*')):
        r = f.relative_to(game)
        if not f.is_file() or f.resolve() == elb or r.parts[0].upper() == 'SAVE' or (len(r.parts) == 1 and f.suffix.lower() in SKIP): continue
        n = r.as_posix().upper(); assert n.isascii() and n not in names, n; names.add(n); k = hashlib.sha256(f.read_bytes()).digest()
        if k in seen: alias.append((n, seen[k])); continue
        seen[k] = n; size += f.stat().st_size; link(f, d / 'game' / n)
    (d / 'alias.txt').write_bytes(''.join(f'{a}\t{b}\n' for a, b in sorted(alias)).encode()); print(f'внутри файлов {len(seen)}, {size >> 20} МБ; повторов убрано {len(alias)}')
def romfs_mods(game, mods, d, open_all, on_list):
    md = d / 'mods'; md.mkdir(parents=True, exist_ok=True)
    if open_all: (md / 'open.txt').write_text('Дополнения открыты сразу\n', encoding='utf-8')
    if on_list: (md / 'on.txt').write_text('\n'.join(on_list) + '\n', encoding='utf-8')
    tot_n, tot_sz, skipped = 0, 0, 0
    for mp in mods:
        src = Path(mp).resolve(); dst = md / src.name; dst.mkdir(parents=True, exist_ok=True)
        for f in sorted(src.rglob('*')):
            if not f.is_file(): continue
            rel = f.relative_to(src)
            if rel.parts[0].lower() == 'files':
                sub = Path(*rel.parts[1:])
                gf = game / sub
                if not gf.exists():
                    cand = game / Path(*[x.upper() for x in sub.parts])
                    if cand.exists(): gf = cand
                if gf.exists() and gf.stat().st_size == f.stat().st_size and gf.read_bytes() == f.read_bytes():
                    skipped += 1; continue
                out = dst / 'files' / sub.as_posix().upper()
            else:
                out = dst / rel
            link(f, out); tot_n += 1; tot_sz += f.stat().st_size
    print(f'внутри модов {len(mods)}: файлов {tot_n}, {tot_sz >> 20} МБ (совпало с игрой и пропущено {skipped})')
def art(game, d, title, own):
    from PIL import Image, ImageDraw
    def fit(im, tw, th):
        w, h = im.size
        if w * th > h * tw: k = h * tw // th; im = im.crop(((w - k) // 2, 0, (w - k) // 2 + k, h))
        elif w * th < h * tw: k = w * th // tw; im = im.crop((0, (h - k) // 2, w, (h - k) // 2 + k))
        return im.resize((tw, th), Image.LANCZOS)
    p, bp, ip = game / 'fond.bmp', own.with_name('banner.png'), own.with_name('icon.png')      # отдельные banner.png (256x128) и icon.png (48x48) рядом с art.png
    ban = fit(Image.open(bp).convert('RGB'), 256, 128) if bp.exists() else None
    ico = fit(Image.open(ip).convert('RGB'), 48, 48) if ip.exists() else None
    if not (ban and ico):
        if own.exists(): i = Image.open(own).convert('RGB').resize((400, 200), Image.LANCZOS); ban = ban or i.resize((256, 128), Image.LANCZOS); ico = ico or i.crop((100, 0, 300, 200)).resize((48, 48), Image.LANCZOS)
        elif p.exists(): i = Image.open(p).convert('RGB'); ban = ban or i.crop((60, 25, 640, 315)).resize((256, 128), Image.LANCZOS); ico = ico or i.crop((132, 118, 252, 238)).resize((48, 48), Image.LANCZOS)
        else:
            fb = Image.new('RGB', (256, 128), (70, 130, 190)); fi = fb.resize((48, 48))
            for im, xy in ((fb, (110, 58)), (fi, (12, 18))): ImageDraw.Draw(im).text(xy, 'XXL', fill='white')
            ban = ban or fb; ico = ico or fi
    ban.convert('RGBA').save(d / 'banner.png'); ico.convert('RGBA').save(d / 'icon.png')
    w = wave.open(str(d / 'silence.wav'), 'wb'); w.setparams((2, 2, 32000, 0, 'NONE', '')); w.writeframes(bytes(4 * 16000)); w.close()
    b = get('bannertool'); run(b, 'makebanner', '-i', d / 'banner.png', '-a', d / 'silence.wav', '-o', d / 'banner.bnr')
    run(b, 'makesmdh', '-s', title, '-l', title, '-p', 'New 3DS Port Factory', '-i', d / 'icon.png', '-o', d / 'icon.icn', '-f', 'visible,allow3d,recordusage,new3ds')
def run(*a):
    r = subprocess.run([str(x) for x in a], capture_output=True, text=True, errors='replace')
    if r.returncode: sys.exit(f'{Path(a[0]).name}: код {r.returncode}\n{(r.stdout + r.stderr)[-2500:]}')
SVC = '''SetHeapSize 1 SetMemoryPermission 2 QueryMemory 2 ExitProcess 3 GetProcessAffinityMask 4 SetProcessAffinityMask 5 GetProcessIdealProcessor 6 SetProcessIdealProcessor 7 CreateThread 8 ExitThread 9 SleepThread 10 GetThreadPriority 11 SetThreadPriority 12 GetThreadAffinityMask 13 SetThreadAffinityMask 14 GetThreadIdealProcessor 15 SetThreadIdealProcessor 16 GetCurrentProcessorNumber 17 Run 18 CreateMutex 19 ReleaseMutex 20 CreateSemaphore 21 ReleaseSemaphore 22 CreateEvent 23 SignalEvent 24 ClearEvent 25 CreateTimer 26 SetTimer 27 CancelTimer 28 ClearTimer 29 CreateMemoryBlock 30 MapMemoryBlock 31 UnmapMemoryBlock 32 CreateAddressArbiter 33 ArbitrateAddress 34 CloseHandle 35 WaitSynchronization1 36 WaitSynchronizationN 37 SignalAndWait 38 DuplicateHandle 39 GetSystemTick 40 GetHandleInfo 41 GetSystemInfo 42 GetProcessInfo 43 GetThreadInfo 44 ConnectToPort 45 SendSyncRequest 50 OpenProcess 51 OpenThread 52 GetProcessId 53 GetProcessIdOfThread 54 GetThreadId 55 GetResourceLimit 56 GetResourceLimitLimitValues 57 GetResourceLimitCurrentValues 58 GetThreadContext 59 Break 60 OutputDebugString 61 FlushProcessDataCache 84'''.replace('SetHeapSize 1 SetMemoryPermission 2', 'ControlMemory 1').split()
DEP = 'ac 24 act 38 am 15 boss 34 camera 16 cecd 26 cfg 17 codec 18 csnd 27 dlp 28 dsp 1a friends 32 gpio 1b gsp 1c hid 1d http 29 i2c 1e ir 33 mcu 1f mic 20 ndm 2b news 35 nim 25 nwm 2d pdn 21 ps 31 ptm 22 qtm 0202 ro 37 socket 2e spi 23 ssl 2f'.split()
SRV = 'APT:U ac:u am:net boss:U cam:u cecd:u cfg:u dlp:FKCL dlp:SRVR dsp::DSP frd:u fs:USER gsp::Gpu gsp::Lcd hid:USER http:C ir:USER ir:rst ldr:ro mic:u ndm:u news:s nwm::UDS ptm:sysm ptm:u soc:U ssl:C'.split()
def cxi_base(p):
    """В обновлении права доступа выписаны на номер самой игры (0004000), номер обновления (000400E) остаётся в остальных местах. Так устроены обновления Nintendo.
    makerom пишет везде номер обновления – такое консоль молча не запускает и берёт старую программу, а эмулятор прощает"""
    b = bytearray(p.read_bytes()); assert b[0x100:0x104] == b'NCCH' and b[0x18f] & 4
    for o in (0x400, 0x800): assert b[o + 4:o + 8] == b'\x0e\0\4\0'; b[o + 4] = 0
    b[0x160:0x180] = hashlib.sha256(b[0x200:0x600]).digest(); p.write_bytes(b)
def luma(cxi, dst):
    """Подмена программы через Luma (нужна галочка «Enable game patching»): code.bin и exheader.bin кладут в /luma/titles/000400000FB3A100/, сама игра не меняется.
    code.bin – несжатая программа: код, константы и данные подряд, каждая часть с начала страницы"""
    b = cxi.read_bytes(); assert b[0x100:0x104] == b'NCCH' and not b[0x20d] & 1; u = lambda o: int.from_bytes(b[o:o + 4], 'little'); e = u(0x1a0) * 512; assert b[e:e + 5] == b'.code'
    c = b[e + 512 + u(e + 8):][:u(e + 12)]; pages = sum(u(0x200 + o) for o in (0x14, 0x24, 0x34)) << 12; assert len(c) <= pages, (len(c), pages); dst.mkdir(parents=True, exist_ok=True)
    (dst / 'code.bin').write_bytes(c); (dst / 'exheader.bin').write_bytes(b[0x200:0xa00]); print(f'готово: {dst}, {len(c)} байт из {pages}')
def rsf(rom, upd=0):
    q = lambda k, v: f'    {k}: {v}\n'
    return (f'BasicInfo:\n  Title: {GAME.upper()}\n  ProductCode: {CODE[GAME]}\n  Logo: Homebrew\n' + (f'RomFs:\n  RootPath: "{rom.as_posix()}"\n' if rom else '') +
        f'TitleInfo:\n  Category: {"Patch" if upd else "Application"}\n' f'  UniqueId: 0x{UID[GAME]:X}\n' 'Option:\n  UseOnSD: true\n  FreeProductCode: true\n  MediaFootPadding: false\n  EnableCrypt: false\n  EnableCompress: true\n'
        'AccessControlInfo:\n  CoreVersion: 2\n  DescVersion: 2\n  ReleaseKernelMajor: "02"\n  ReleaseKernelMinor: "33"\n  UseExtSaveData: false\n  FileSystemAccess:\n   - DirectSdmc\n'
        '  MemoryType: Application\n  SystemMode: 64MB\n  SystemModeExt: 124MB\n  CpuSpeed: 804MHz\n  EnableL2Cache: true\n  CanAccessCore2: true\n  IdealProcessor: 0\n  AffinityMask: 1\n  Priority: 16\n  MaxCpu: 0x9E\n  HandleTableSize: 0x200\n'
        '  DisableDebug: false\n  EnableForceDebug: false\n  CanWriteSharedPage: true\n  CanUsePrivilegedPriority: false\n  CanUseNonAlphabetAndNumber: true\n  PermitMainFunctionArgument: true\n  CanShareDeviceMemory: true\n  RunnableOnSleep: false\n  SpecialMemoryArrange: true\n'
        '  MemoryMapping:\n   - 0x1f000000-0x1f5fffff\n  IORegisterMapping:\n   - 0x1ff00000-0x1ff7ffff\n'      # видеопамять с записью (без этого процессор до неё не достаёт) и память DSP
        '  SystemCallAccess:\n' + ''.join(q(SVC[i], SVC[i + 1]) for i in range(0, len(SVC), 2)) + '  ServiceAccessControl:\n' + ''.join(f'   - {s}\n' for s in SRV) +
        'SystemControlInfo:\n  SaveDataSize: 0KB\n  RemasterVersion: %d\n  StackSize: 0x40000\n  Dependency:\n' % upd + ''.join(q(DEP[i], f'0x00040130{int(DEP[i + 1], 16) << 8 | 2:08x}L') for i in range(0, len(DEP), 2)))
def main():
    args, sd, open_all, on_list, mods, pics, upd, lm = [], False, False, [], [], None, 0, False
    i = 1
    while i < len(sys.argv):
        a = sys.argv[i]
        if a == '--sd': sd = True
        elif a in ('--pics', '--update'):
            i += 1
            if a == '--pics': pics = Path(sys.argv[i]).resolve()
            else: upd = int(sys.argv[i])
        elif a == '--open': open_all = True
        elif a == '--luma': lm = sd = True
        elif a == '--on':
            i += 1
            while i < len(sys.argv) and not sys.argv[i].startswith('--'): on_list.append(sys.argv[i]); i += 1
            continue
        elif a == '--mods':
            i += 1
            while i < len(sys.argv) and not sys.argv[i].startswith('--'): mods.append(sys.argv[i]); i += 1
            continue
        else: args.append(a)
        i += 1
    out, game, elb, dst = (Path(x).resolve() for x in args[:4]); d = out / 'cia'; shutil.rmtree(d, ignore_errors=True); d.mkdir(parents=True); dst.parent.mkdir(parents=True, exist_ok=True)
    if upd: (d / 'romfs').mkdir(); (d / 'romfs/version.txt').write_text(f'{upd:03}\n', encoding='utf-8')
    elif not sd:
        romfs(game, elb, d / 'romfs')
        if mods or open_all or on_list: romfs_mods(game, mods, d / 'romfs', open_all, on_list)
    if pics and not sd:
        for f in sorted(pics.glob('*.pic')): link(f, d / 'romfs/pic' / f.name)
    art(game, d, NAME[GAME], out / 'art.png'); (d / 'app.rsf').write_text(rsf(None if sd and not upd else d / 'romfs', upd), encoding='utf-8', newline='\n')
    if lm:
        t = (d / 'app.rsf').read_text(encoding='utf-8').replace('EnableCompress: true', 'EnableCompress: false'); (d / 'app.rsf').write_text(t, encoding='utf-8', newline='\n')
        run(get('makerom'), '-f', 'cxi', '-o', d / 'l.cxi', '-rsf', d / 'app.rsf', '-elf', out / 'n3ds/xxl.elf', '-icon', d / 'icon.icn', '-banner', d / 'banner.bnr', '-target', 't', '-exefslogo'); luma(d / 'l.cxi', dst); shutil.rmtree(d); return
    run(get('makerom'), '-f', 'cxi' if upd else 'cia', '-o', out / 'upd.cxi' if upd else dst, '-rsf', d / 'app.rsf', '-elf', out / 'n3ds/xxl.elf', '-icon', d / 'icon.icn', '-banner', d / 'banner.bnr', '-target', 't', '-exefslogo', *(['-ver', upd] if upd else []))
    if upd: cxi_base(out / 'upd.cxi'); run(get('makerom'), '-f', 'cia', '-o', dst, '-content', f"{out / 'upd.cxi'}:0:0", '-ver', upd, '-ignoresign')
    shutil.rmtree(d); print(f'готово: {dst}, {dst.stat().st_size / 1048576:.0f} МБ')
if __name__ == '__main__': main()
