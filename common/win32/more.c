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
// Файл .vid от порта (ports/asterix-xxl2/vid.py): за заголовком один кадр RGB565, он и показывается всё время ролика; рядом .mpg – сюжетный ролик, его порт показывает сам, когда игра просит первый кадр
// Своё в структуре: +90 вид (1 – кадр, 2 – сюжет), +94 на паузе, +98 кадр в памяти, +9C длина, мс, +100 путь
int (*vid_show)(const char* mpg, int track); static int trk_ = 1;
// Рядом может лежать .txt: в ролике показаны кнопки чужой приставки, и нижний экран всё это время повторяет их кнопками 3DS. Строки: название, кнопки через пробел, кнопки «потом»
void (*vid_hint)(const char* s); static u32 hintb_;      // s = 0 – убрать; hintb_ – чей это ролик
static void hint(u32 b, const char* vid) { char n[300], p[600], t[200]; snprintf(n, sizeof n, "%s", vid); char* e = strrchr(n, '.'); if (!vid_hint || !e || e - n > 290) return; strcpy(e, ".txt"); FILE* f = k_path(p, n, 0) ? fopen(p, "rb") : 0; if (!f) return; t[fread(t, 1, sizeof t - 1, f)] = 0; fclose(f); hintb_ = b; vid_hint(t); LOG("ролик %s: кнопки 3DS на нижнем экране", vid); }
API(BinkOpen) {
  u32 h[9] = {0, 0, 1, 0, 0, 640, 480, 25, 1}, kind = 0, pic = 0; char p[600] = ""; if (!(A(1) & 0x04800000)) { FILE* f = k_path(p, S(A(0)), 0) ? fopen(p, "rb") : 0; if (!f) LOG("ролик %s: нет файла", S(A(0)));
#ifndef KAL_XXL2
    if (!f) return 0;
#endif
    // XXL 2 без файла ждёт его вечно на чёрном экране (второй рекламный ролик после простоя в меню): отдаём пустой в один кадр
    if (!f) h[2] = 1; else { if (fread(h, 4, 9, f) != 9 || (h[0] & 0xffffff) != 0x4b4942) h[2] = 1, h[5] = 640, h[6] = 480, h[7] = 25, h[8] = 1;
    else if (!h[1]) { u32 z = h[5] * h[6] * 2; fseek(f, 0, SEEK_END); if (ftell(f) == 36) kind = 2; else if (ftell(f) == 36 + z && (pic = galloc0(z))) { fseek(f, 36, SEEK_SET); fread(M + pic, 1, z, f); kind = 1; } } fclose(f); } LOG("ролик %s: %s, %u к, %ux%u, ключи %x", S(A(0)), kind == 2 ? "сюжет" : kind ? "один кадр" : "без картинки", h[2], h[5], h[6], A(1)); }
  u32 b = galloc0(0x400), fps = h[8] ? h[7] / h[8] : 25; if (!b) return 0; if (!fps) fps = 25; R32(b) = h[5]; R32(b + 4) = h[6]; R32(b + 8) = kind == 2 ? 2 : h[2] > fps ? fps : h[2]; R32(b + 12) = 1; R32(b + 20) = h[7]; R32(b + 24) = h[8] ? h[8] : 1;
  if (kind < 2) { u32 n = kind ? h[2] : R32(b + 8); R32(b + 8) = 3; R32(b + 20) = 2000; R32(b + 24) = (n ? n : 1) * 1000 / fps; }      // картинка стоит на месте: три кадра на всю длину (из двух нельзя: второй уже последний, и «Олимпийские игры» сразу открывали ролик заново), иначе игра зря перегоняет её каждый кадр (меню «Олимпийских игр» 800x600 – 4 кадра в секунду)
  R32(b + 0x90) = kind; R32(b + 0x98) = pic; if (kind == 2) { char n[300]; snprintf(n, sizeof n, "%s", S(A(0))); char* e = strrchr(n, '.'); if (e && e - n < 290) { strcpy(e, ".mpg"); if (!k_path((char*)M + b + 0x100, n, 0)) R32(b + 0x90) = 0; } } if (kind) hint(b, S(A(0))); return b; }
API(BinkClose) { if (A(0)) { if (A(0) == hintb_) { hintb_ = 0; vid_hint(0); } if (R32(A(0) + 0x98)) gfree(R32(A(0) + 0x98)); gfree(A(0)); } return 0; }
API(BinkDoFrame) { u32 b = A(0); if (!b || R32(b + 0x90) != 2 || R32(b + 0x94)) return 0; R32(b + 0x90) = 3; char* p = (char*)M + b + 0x100; if (vid_show) vid_show(p, trk_); else LOG("ролик %s: показа нет", p); *(u64*)(M + b + 0x80) = 0; return 0; }
API(BinkNextFrame) { u32 b = A(0); if (!b) return 0; R32(b + 16) = R32(b + 12); R32(b + 12) = R32(b + 12) >= R32(b + 8) ? 1 : R32(b + 12) + 1; *(u64*)(M + b + 0x80) = plat_us(); return 0; }
API(BinkWait) { u32 b = A(0); if (!b || R32(b + 0x90) == 3 || !*(u64*)(M + b + 0x80)) return 0; return plat_us() - *(u64*)(M + b + 0x80) < 1000000ull * R32(b + 24) / (R32(b + 20) ? R32(b + 20) : 25); }
API(BinkPause) { if (A(0)) R32(A(0) + 0x94) = A(1); return A(1); }
API(BinkShouldSkip) { return 0; }
// ролик, место, шаг, высота, x, y в месте, x, y, ширина, высота в ролике, вид точки: 1, 2 – 24 бита, 3–6 – 32, 7 – 4444, 8 – 5551, 9 – 555, 10 – 565
API(BinkCopyToBufferRect) {
  u32 b = A(0), k = A(10) & 15, W, H, pic; if (!b || !A(1)) return 0; W = R32(b); H = R32(b + 4); pic = R32(b + 0x98); int bp = k < 3 ? 3 : k < 7 ? 4 : 2;
  for (u32 y = 0; y < A(9) && A(7) + y < H && A(5) + y < A(3); y++) { u8* d = M + A(1) + (A(5) + y) * A(2) + A(4) * bp; const u16* s = pic ? (u16*)(M + pic) + (A(7) + y) * W + A(6) : 0;
    for (u32 x = 0; x < A(8) && A(6) + x < W; x++, d += bp) { u32 c = s ? s[x] : 0, r = c >> 11 << 3 | c >> 13, g = (c >> 5 & 63) << 2 | (c >> 9 & 3), l = (c & 31) << 3 | (c >> 2 & 7);
      if (bp == 2) *(u16*)d = k == 10 ? c : k == 7 ? 0xf000 | r >> 4 << 8 | g >> 4 << 4 | l >> 4 : (k == 8 ? 0x8000 : 0) | r >> 3 << 10 | g >> 3 << 5 | l >> 3; else { int R = k == 2 || k == 4 || k == 6; d[0] = R ? r : l; d[1] = g; d[2] = R ? l : r; if (bp == 4) d[3] = 255; } } }
  return 0; }
API(BinkSetVolume) { return 0; }
API(BinkSetSoundTrack) { if (A(0) > 1 && A(1)) trk_ = (int)R32(A(1) + 4) - 1; return 1; }      // просит две дорожки: 0 – фон, 1 + язык – речь; в .mpg они уже смешаны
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
// На каждое такое чтение библиотека игры берёт новое событие (61D7A0) и никогда его не отдаёт: Windows это терпит, а у нас мест 511 – после десятка уровней игра вставала. Чтение уже закончено, ждать нечего – закрываем сами
u32 k_free_event(u32 h);
API(ReadFile2) { u32 r = h_ReadFile(c, sp); if (A(4) && R32(A(4) + 16)) { k_free_event(R32(A(4) + 16) & ~1u); R32(A(4) + 16) = 0; } if (!r || !A(4)) return r; u32 q = c->r[4] - 64; R32(q + 4) = 997; h_SetLastError(c, q); return 0; }
