"""Тишина в тестовой копии Azahar: звук выводится в никуда, громкость 0. Обычный Azahar пользователя не трогаем."""
import re
def quiet(cfg):
    t = cfg.read_text(encoding='utf-8') if cfg.exists() else ''
    want = {'volume': '0', 'output_type': '1'}; m = re.search(r'^\[Audio\]\n(.*?)(?=^\[|\Z)', t, re.M | re.S); body = m[1] if m else ''
    for k in want: body = re.sub(rf'^{k}(\\default)?=.*\n?', '', body, flags=re.M)
    sec = '[Audio]\n' + ''.join(f'{k}\\default=false\n{k}={v}\n' for k, v in want.items()) + body
    cfg.write_text(t[:m.start()] + sec + t[m.end():] if m else t + '\n' + sec, encoding='utf-8', newline='\n')
class hidden:
    """Программа без окон на экране: в Windows запускается на отдельном невидимом рабочем столе, фокус у пользователя не забирает. Вызовы – как у subprocess.Popen."""
    def __new__(cls, args, cwd):
        import subprocess, sys
        if sys.platform != 'win32': return subprocess.Popen(args, cwd=cwd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return super().__new__(cls)
    def __init__(s, args, cwd):
        import ctypes as C, subprocess
        from ctypes import wintypes as W
        class SI(C.Structure): _fields_ = [('cb', W.DWORD), ('r', W.LPWSTR), ('desk', W.LPWSTR), ('title', W.LPWSTR), *[(k, W.DWORD) for k in ('x', 'y', 'w', 'h', 'cx', 'cy', 'fill', 'flags')], ('show', W.WORD), ('cr2', W.WORD), ('r2', C.c_void_p), ('i', W.HANDLE), ('o', W.HANDLE), ('e', W.HANDLE)]
        class PI(C.Structure): _fields_ = [('p', W.HANDLE), ('t', W.HANDLE), ('pid', W.DWORD), ('tid', W.DWORD)]
        s.k = k = C.WinDLL('kernel32', use_last_error=True); u = C.WinDLL('user32', use_last_error=True); s.C, s.W = C, W
        u.CreateDesktopW.restype = W.HANDLE; u.CreateDesktopW.argtypes = [W.LPCWSTR, C.c_void_p, C.c_void_p, W.DWORD, W.DWORD, C.c_void_p]
        k.CreateProcessW.argtypes = [W.LPCWSTR, W.LPWSTR, C.c_void_p, C.c_void_p, W.BOOL, W.DWORD, C.c_void_p, W.LPCWSTR, C.c_void_p, C.c_void_p]
        k.WaitForSingleObject.argtypes = [W.HANDLE, W.DWORD]; k.TerminateProcess.argtypes = [W.HANDLE, W.UINT]; k.GetExitCodeProcess.argtypes = [W.HANDLE, C.c_void_p]
        s.desk = u.CreateDesktopW('port-tests', None, None, 0, 0x10000000, None)
        if not s.desk: raise C.WinError(C.get_last_error())      # лучше не запустить, чем показать окно поверх чужого фильма
        si, pi = SI(), PI(); si.cb = C.sizeof(si); si.desk = 'port-tests'
        if not k.CreateProcessW(None, C.create_unicode_buffer(subprocess.list2cmdline([str(a) for a in args])), None, None, False, 0x08000000 | 0x4000, None, str(cwd), C.byref(si), C.byref(pi)): raise C.WinError(C.get_last_error())      # без консоли, приоритет ниже обычного
        s.h, s.pid = pi.p, pi.pid
    def poll(s):
        if s.k.WaitForSingleObject(s.h, 0): return None
        c = s.W.DWORD(); s.k.GetExitCodeProcess(s.h, s.C.byref(c)); return c.value
    def terminate(s): s.k.TerminateProcess(s.h, 1)
    kill = terminate
    def wait(s, t=None):
        import subprocess
        if s.k.WaitForSingleObject(s.h, 0xFFFFFFFF if t is None else int(t * 1000)): raise subprocess.TimeoutExpired('hidden', t)
        return s.poll()
