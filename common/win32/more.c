// Вызовы Windows и Bink, которых нет у первой части, но просит XXL 2. Первой части этот файл не мешает: она их не вызывает.
#include "rt.h"
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
int k_path(char* out, const char* in, int write); u32 h_CreateDirectoryA(Ctx*, u32); extern char rt_save[];
// XXL 2 узнаёт, есть ли папка сохранений, так: создаёт её и сразу удаляет. Папка есть, а файла в ней нет – окно «Loading…» висит вечно.
// Поэтому удаление здесь настоящее (в kernel.c это пустышка, первой части хватает), а пустая папка от прошлого раза убирается один раз, до первой проверки
API(RemoveDirectoryA2) { char p[600]; return k_path(p, S(A(0)), 1) && !rmdir(p); }
API(CreateDirectoryA2) { static int once; if (!once++) { char p[600]; struct stat st; snprintf(p, 600, "%s/SAVE/AOXXL.sav", rt_save); if (!stat(p, &st) && !st.st_size) remove(p); snprintf(p, 600, "%s/SAVE", rt_save); if (!rmdir(p)) LOG("пустая папка сохранений убрана"); }
  return h_CreateDirectoryA(c, sp); }
API(GetDiskFreeSpaceA) {                                  // путь, секторов в кластере, байт в секторе, свободно, всего. Ноль свободных игра понимает как «сохраниться некуда» и ждёт
  if (A(1)) R32(A(1)) = 8; if (A(2)) R32(A(2)) = 512; if (A(3)) R32(A(3)) = 0x10000; if (A(4)) R32(A(4)) = 0x40000; return 1; }
API(SetErrorMode) { return 0; }
API(DuplicateHandle) { if (A(3)) R32(A(3)) = A(1); return 1; }
API(GetLogicalDriveStringsA) { return 0; }                // дисков с роликами нет
// Bink: пока без показа. Размер, частота и счёт кадров настоящие, из заголовка файла, картинка чёрная, длина не больше секунды: сюжет идёт дальше сам.
// Совсем пустой ролик не годится: фоновое видео меню «Олимпийских игр» открывалось бы заново каждый кадр и съело бы всю память.
// Поля, которые игра читает сама: ширина, высота, кадров, текущий (с единицы), прошлый, частота и её делитель. +80 – когда показан текущий кадр, мкс
u64 plat_us(void);
API(BinkOpen) {
  u32 h[9] = {0, 0, 1, 0, 0, 640, 480, 25, 1}; if (!(A(1) & 0x04800000)) { char p[600]; FILE* f = k_path(p, S(A(0)), 0) ? fopen(p, "rb") : 0; LOG("ролик %s: %s", S(A(0)), f ? "без картинки" : "нет файла"); if (!f) return 0; if (fread(h, 4, 9, f) != 9 || (h[0] & 0xffffff) != 0x4b4942) h[2] = 1, h[5] = 640, h[6] = 480, h[7] = 25, h[8] = 1; fclose(f); }
  u32 b = galloc0(0x400), fps = h[8] ? h[7] / h[8] : 25; if (!b) return 0; if (!fps) fps = 25; R32(b) = h[5]; R32(b + 4) = h[6]; R32(b + 8) = h[2] > fps ? fps : h[2]; R32(b + 12) = 1; R32(b + 20) = h[7]; R32(b + 24) = h[8] ? h[8] : 1; *(u64*)(M + b + 0x80) = plat_us(); return b; }
API(BinkClose) { if (A(0)) gfree(A(0)); return 0; }
API(BinkDoFrame) { return 0; }
API(BinkNextFrame) { u32 b = A(0); if (!b) return 0; R32(b + 16) = R32(b + 12); R32(b + 12) = R32(b + 12) >= R32(b + 8) ? 1 : R32(b + 12) + 1; *(u64*)(M + b + 0x80) = plat_us(); return 0; }
API(BinkWait) { u32 b = A(0); return b && plat_us() - *(u64*)(M + b + 0x80) < 1000000ull * R32(b + 24) / (R32(b + 20) ? R32(b + 20) : 25); }
API(BinkPause) { return A(1); }
API(BinkShouldSkip) { return 0; }
API(BinkCopyToBufferRect) { return 0; }
API(BinkSetVolume) { return 0; }
API(BinkSetSoundTrack) { return 1; }
API(BinkSetSoundSystem) { return 1; }
API(BinkOpenDirectSound) { return 0; }
API(BinkSetMemory) { return 0; }
API(BinkGoto) { if (A(0)) R32(A(0) + 12) = A(1) ? A(1) : 1; return 0; }
API(BinkGetKeyFrame) { return A(1); }
// ---- ещё для «Олимпийских игр»
API(ScreenToClient) { return 1; }
API(ClipCursor) { return 1; }
API(PtInRect) { int x = (int)A(1), y = (int)A(2); return x >= (int)R32(A(0)) && x < (int)R32(A(0) + 8) && y >= (int)R32(A(0) + 4) && y < (int)R32(A(0) + 12); }
API(SendMessageA) { return 0; }
API(GetSystemMetrics) { return A(0) == 0 ? 640 : A(0) == 1 ? 480 : 0; }
API(LoadStringA) { if (A(2) && A(3)) *S(A(2)) = 0; return 0; }
API(SetThreadAffinityMask) { return 1; }
API(ExpandEnvironmentStringsA) { const char* s = S(A(0)); u32 n = (u32)strlen(s) + 1; if (A(1) && A(2) >= n) memcpy(S(A(1)), s, n); return n; }
API(SysAllocString) { if (!A(0)) return 0; u32 n = 0; while (*(u16*)(M + A(0) + n * 2)) n++; u32 b = galloc0(4 + n * 2 + 2); R32(b) = n * 2; memcpy(M + b + 4, M + A(0), n * 2); return b + 4; }
API(SysFreeString) { if (A(0)) gfree(A(0) - 4); return 0; }
API(CoSetProxyBlanket) { return 0; }
API(XInputGetState) { return 1167; }                      // геймпада Xbox нет: кнопки консоли идут через DirectInput
API(XInputSetState) { return 1167; }
API(XInputEnable) { return 0; }
API(BinkGetError) { static u32 s; return s ? s : (s = galloc0(4)); }
API(SHGetSpecialFolderPathA) { strcpy(S(A(1)), "C:\\XXL"); return 1; }
API(ShellExecuteA) { LOG("игра хотела открыть %s", A(2) ? S(A(2)) : "?"); return 33; }
// Фоновое чтение: игра ждёт «ещё не готово» и забирает результат позже. Готовый сразу ответ зовёт её же обработчик внутри её же замка, и она ждёт сама себя
u32 h_ReadFile(Ctx*, u32); u32 h_SetLastError(Ctx*, u32);
API(ReadFile2) { u32 r = h_ReadFile(c, sp); if (!r || !A(4)) return r; u32 q = c->r[4] - 64; R32(q + 4) = 997; h_SetLastError(c, q); return 0; }
