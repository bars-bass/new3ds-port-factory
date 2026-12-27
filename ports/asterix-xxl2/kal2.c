// Вместо cheats.c и dlc.c первой части: там адреса и поля её кода, в других играх на Kal они другие.
#include "mods.h"
#include <stdio.h>
#define OK_(a) ((a) >= 0x400000 && !((a) & 3) && (a) < 0x600000 + mem_total)
int dlc_noted; char dlc_note[3][96]; void (*dlc_shot)(const char* n); int (*dlc_film)(int n);
int gfx_wide;
#ifdef KAL_PROBE
// Поиск полей (сборка ПК с -DKAL_PROBE): обходит объекты от главного указателя на два шага и пишет малые числа, которые сменились. Так видно, что меняется при паузе и в меню
extern u32 mem_total; static void probe(u32 yp) {
  static struct { u32 k, v; } h[1 << 18]; static u32 t0; u32 t = plat_us() / 1000; if (t - t0 < 400) return; t0 = t;
  for (u32 i = 0; i < 0x100; i += 4) { u32 a = R32(yp + i); if (!OK_(a)) continue;
    for (u32 j = 0; j < 0x200; j += 4) { u32 b = R32(a + j); for (u32 k = 0; k < 0x80; k += 4) { u32 v = k ? OK_(b) ? R32(b + k - 4) : ~0u : b; if (k && !OK_(b)) break; if (v > 255) v = ~0u;
      u32 key = 1u << 31 | i << 18 | j << 7 | k, s = key * 2654435761u >> 14; while (h[s].k && h[s].k != key) s = (s + 1) & 0x3FFFF; if (h[s].k && h[s].v != v) LOG("проба +%X>%X>%s%X: %d -> %d", i, j, k ? "" : "-", k ? k - 4 : 0, (int)h[s].v, (int)v); h[s].k = key; h[s].v = v; } } } }
#endif
// Идёт ли сама игра (тогда B прыжок, A удар) или открыто меню (A подтвердить, B назад). Поля найдены пробой: сменялись ровно при паузе и при входе на уровень
static u32 at(u32 a, u32 o) { return OK_(a) ? R32(a + o) : 0; }
#if defined KAL_TOUR && !defined KAL_XXL2
// Проверка «все уровни подряд» («Олимпийские игры», -DKAL_TOUR): файл GAME_DIR/tour.txt – сколько секунд играть на каждом уровне и номера уровней.
// Менеджера игры CKA3GameManager узнаём по таблице функций 6EE110; +1A0 нынешний уровень, +1A4 следующий (-1 – никакой), +1A8 участок (-2 – начальный), так их ставит сама игра (405880)
u64 plat_us(void); void plat_exit(int);
static void tour(u32 y) {
  static int L[32], S[32], n = -1, i; static u32 dwell, at_, w[3] = {~7u, ~7u, ~7u}; static u32 gm; u32 ms = plat_us() / 1000;
  if (!gm) for (u32 i = 0; i < 0x200 && !gm; i += 4) { u32 a = R32(y + i); if (!OK_(a)) continue;
    for (int j = -4; j < 0x200 && !gm; j += 4) { u32 q = j < 0 ? a : R32(a + j), t = OK_(q) ? R32(q) : 0; if (t == 0x6EE110) { gm = q; LOG("обход: менеджер игры – главный указатель +%X, %d", i, j); } } } if (!gm) return;
  u32 v[3] = {R32(gm + 0x1A0), R32(gm + 0x1A4), R32(gm + 0x1A8)}; if (memcmp(v, w, 12)) { LOG("обход: уровень %d, следующий %d, участок %d", (int)v[0], (int)v[1], (int)v[2]); memcpy(w, v, 12); at_ = ms; }
  if (n < 0) { n = 0; FILE* f = fopen(GAME_DIR "/tour.txt", "r"); if (f) { fscanf(f, "%u", &dwell); while (n < 32 && fscanf(f, "%d", &L[n]) == 1) { S[n] = -2; if (fscanf(f, ":%d", &S[n]) < 0) { n++; break; } n++; } fclose(f); } LOG("обход: уровней %d по %u с", n, dwell); }
  static int seen; u32 k = R32(gm + 0x6C), a = OK_(k) ? R32(k + 0xC) : 0;      // k+C уровни (номер +1C, точки старта +3C, их число +44); точка: +1C участок; нынешняя точка – k+8, без неё герой висит в пустоте
  #define LEV(num) ({ u32 l_ = 0; for (u32 j = 0; OK_(a) && j < R32(k + 0x14); j++) if (R32(R32(a + 4 * j) + 0x1C) == (u32)(num)) l_ = R32(a + 4 * j); l_; })
  if (!seen && (int)v[0] >= 0) { seen = 1; for (int q = 0; q < 12; q++) { u32 l = LEV(q); char b[200] = ""; int z = 0; for (u32 j = 0; l && j < R32(l + 0x44) && z < 180; j++) z += snprintf(b + z, 200 - z, " %d", (int)R32(R32(R32(l + 0x3C) + 4 * j) + 0x1C)); LOG("обход: уровень %d, участки точек старта:%s", q, b); } }
  if (!n || (int)v[1] != -1 || (int)v[0] < 0) return; if (ms - at_ < (i ? dwell * 1000 : 9000)) return;
  if (i == n) { LOG("обход закончен"); plat_exit(0); }
  if (L[i] >= 100) { int num = L[i] / 100, t = L[i] % 100; u32 l = LEV(num), o = l && (u32)t < R32(l + 0x44) ? R32(R32(l + 0x3C) + 4 * t) : 0; i++; if (!OK_(o)) { LOG("обход: точки %d на уровне %d нет", t, num); return; }      // УРОВЕНЬ*100 + точка: как сама игра (525560)
    LOG("обход: иду на уровень %d, точка %d, участок %d", num, t, (int)R32(o + 0x1C)); R32(k + 8) = o; R32(gm + 0x20C) = 1; R32(gm + 0x1A8) = R32(o + 0x1C); R32(gm + 0x1A4) = num; return; }
  LOG("обход: иду на уровень %d, участок %d", L[i], S[i]); if (S[i] != -2) R32(gm + 0x20C) = 1; R32(gm + 0x1A8) = S[i]; R32(gm + 0x1A4) = L[i++]; }
#endif
int pad_play(void) {
  if (!g_mem) return 0; u32 y = R32(YP2); if (!OK_(y)) return 0;
#if defined KAL_TOUR && !defined KAL_XXL2
  tour(y);
#endif
#ifdef KAL_XXL2
  int r = at(at(at(y, 8), 0x70), 0x64) == 1;               // окно: 1 – игра, 3 – меню и пауза
#else
  int r = at(at(at(y, 4), 0x198), 0x24) != 0 && !at(at(at(y, 8), 0xC4), 0x10);      // герой в игре и нет паузы
#endif
#ifdef KAL_PROBE
  static int was = -1; if (r != was) { was = r; LOG("проба: %s", r ? "игра" : "меню"); }
#ifndef KAL_XXL2
  static u32 w2; u32 v = at(at(at(y, 4), 0x198), 0x24); if (v != w2) { w2 = v; LOG("проба +4>198>24 = %x", v); }
#endif
#endif
  return r; }
int game_info(int* v) { return 0; }
int wide_2d(void) { return 0; }
void wide_hook(void) {}
void cheats_list(void) {}
void cheats_hook(void) {}
void cheats_tick(Ctx* c) {}
void dlc_init(void) {}
void dlc_tick(Ctx* c, int lv, u32 gm) {}
void mods_watch(void) {}
void dlc_test(Ctx* c) {}
u32 kal_obj(u32 grp, u32 id, u32 n) { return 0; }
u32 kal_call(Ctx* c, u32 self, u32 va, int n, u32 a, u32 b) { return 0; }
API(x_wide_0) { return 0; }
API(x_input_1) { return 0; }
