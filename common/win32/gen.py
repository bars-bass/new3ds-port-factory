"""python gen.py ФАЙЛ_ИГРЫ ПАПКА — таблицы вызовов Windows: имя, число аргументов, обработчик из common/win32/*.c.
Число аргументов берётся из заголовков mingw внутри пакета ziglang, вручную ничего не считаем."""
import re, sys
sys.stdout.reconfigure(encoding='utf-8')
from pathlib import Path
here = Path(__file__).resolve().parent; sys.path.insert(0, str(here.parents[1] / 'tools/x86aot')); from image import Image
import ziglang; W = Path(ziglang.__file__).parent / 'lib/libc'
COM = {'d3d9.h': ['IDirect3D9', 'IDirect3DDevice9', 'IDirect3DTexture9', 'IDirect3DSurface9', 'IDirect3DVertexBuffer9', 'IDirect3DIndexBuffer9', 'IDirect3DVertexDeclaration9', 'IDirect3DVertexShader9', 'IDirect3DPixelShader9', 'IDirect3DStateBlock9', 'IDirect3DSwapChain9', 'IDirect3DQuery9', 'IDirect3DCubeTexture9'],
       'dinput.h': ['IDirectInput8A', 'IDirectInputDevice8A'], 'dsound.h': ['IDirectSound8', 'IDirectSoundBuffer8', 'IDirectSoundBuffer', 'IDirectSound3DListener', 'IDirectSound3DBuffer', 'IDirectSoundNotify', 'IKsPropertySet', 'IDirectSoundFXI3DL2Reverb']}
DMO = {'IMediaObject': [('QueryInterface', 3), ('AddRef', 1), ('Release', 1), ('GetStreamCount', 3), ('GetInputStreamInfo', 3), ('GetOutputStreamInfo', 3), ('GetInputType', 4), ('GetOutputType', 4), ('SetInputType', 4), ('SetOutputType', 4), ('GetInputCurrentType', 3), ('GetOutputCurrentType', 3), ('GetInputSizeInfo', 5), ('GetOutputSizeInfo', 4), ('GetInputMaxLatency', 3), ('SetInputMaxLatency', 4), ('Flush', 1), ('Discontinuity', 2), ('AllocateStreamingResources', 1), ('FreeStreamingResources', 1), ('GetInputStatus', 3), ('ProcessInput', 8), ('ProcessOutput', 5), ('Lock', 2)],
       'IMediaObjectInPlace': [('QueryInterface', 3), ('AddRef', 1), ('Release', 1), ('Process', 6), ('Clone', 2), ('GetLatency', 2)]}
def interfaces(h):
    t = re.sub(r'/\*.*?\*/|//[^\n]*', '', (W / 'include/any-windows-any' / h).read_text(encoding='latin1'), flags=re.S); t = re.sub(r'\\\n', ' ', t); out = {}
    for m in re.finditer(r'DECLARE_INTERFACE_(?:IID_)?\(\s*(\w+)\s*,\s*(\w+)[^)]*\)\s*\{(.*?)\n?\};?', t, re.S):
        ms = []
        for q in re.finditer(r'STDMETHOD(?:_\(\s*[^,]+,\s*(\w+)\s*\)|\(\s*(\w+)\s*\))\s*\(\s*(THIS_?)\s*(.*?)\)\s*PURE', m[3], re.S): ms.append((q[1] or q[2], 1 + (q[4].count(',') + 1 if q[3] == 'THIS_' else 0)))
        out.setdefault(m[1], ms)
    return out
def main(game, out):
    img = Image(game); defs = {}
    for f in ('kernel32', 'user32', 'gdi32', 'advapi32', 'ole32', 'winmm'):
        for m in re.finditer(r'^(\w+)@(\d+)', (W / f'mingw/lib32/{f}.def').read_text(), re.M): defs.setdefault(m[1], int(m[2]) // 4)
    defs.update(Direct3DCreate9=1, DirectInput8Create=5, DirectSoundCreate8=3)
    have = set(re.findall(r'^API\((\w+)\)', '\n'.join(p.read_text(encoding='utf-8') for p in here.glob('*.c')), re.M)); used = set()
    fn, slots = [], []
    def add(name, n):
        used.add(name); fn.append(f'{{"{name}",{n},{"h_" + name if name in have else 0}}}'); return len(fn) - 1
    idx = {}
    for s, (dll, n) in sorted(img.imports.items()):
        n = {'#11': 'DirectSoundCreate8'}.get(n, n); idx[n] = add(n, defs[n]); slots.append(f'{{0x{s:x},{idx[n]}}}')
    for n in ('GetActiveWindow', 'GetLastActivePopup', 'GetCursorPos'): idx[n] = add(n, defs[n])
    vt = []
    for h, names in COM.items():
        I = interfaces(h)
        for i in names:
            first = len(fn)
            for m, n in I[i]: add(f'{i}_{m}', n)
            vt.append(f'{{"{i}",{first},{len(I[i])}}}')
    for i, ms in DMO.items():
        first = len(fn)
        for m, n in ms: add(f'{i}_{m}', n)
        vt.append(f'{{"{i}",{first},{len(ms)}}}')
    first = len(fn)
    for m in re.findall(r'^API\((x_\w+)\)', '\n'.join(p.read_text(encoding='utf-8') for p in here.glob('*.c')), re.M): add(m, int(m.rsplit('_', 1)[1]))      # свои: x_имя_число
    text = '// создано gen.py\n#include "rt.h"\n' + ''.join(f'u32 h_{n}(Ctx*,u32);' for n in sorted(have)) + '\nconst HostFn host_fn[]={\n' + ',\n'.join(fn) + f'}};\nconst u32 host_fn_n={len(fn)};\nconst u32 host_slot[][2]={{{",".join(slots)}}};\nconst u32 host_slot_n={len(slots)};\nconst HostVt host_vt[]={{{",".join(vt)}}};\nconst u32 host_vt_n={len(vt)};\n'
    (Path(out) / 'winapi.c').write_text(text, encoding='utf-8', newline='\n')
    lost = have - used
    print(f'вызовов {len(fn)}, своих обработчиков {len(have)}, без пары: {sorted(lost)}')
if __name__ == '__main__': main(sys.argv[1], sys.argv[2])
