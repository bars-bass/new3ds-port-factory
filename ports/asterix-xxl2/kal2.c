// Вместо cheats.c и dlc.c первой части: там адреса и поля её кода, в других играх на Kal они другие.
#include <math.h>
#include "mods.h"
#include <stdio.h>
#define OK_(a) ((a) >= 0x400000 && !((a) & 3) && (a) < 0x600000 + mem_total)
int dlc_noted; char dlc_note[3][96]; void (*dlc_shot)(const char* n); int (*dlc_film)(int n);
int gfx_wide = 1;                                         // кадр на весь верхний экран, выключается в меню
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
  u32 v[3] = {R32(gm + 0x1A0), R32(gm + 0x1A4), R32(gm + 0x1A8)}; if (memcmp(v, w, 12)) { LOG("обход: уровень %d, следующий %d, участок %d", (int)v[0], (int)v[1], (int)v[2]); memcpy(w, v, 12); at_ = ms;
#ifdef MEM_LEAK
    { void mem_leak(void); if ((int)v[0] >= 0 && (int)v[1] == -1) mem_leak(); }
#endif
  }
  if (n < 0) { n = 0; FILE* f = fopen(GAME_DIR "/tour.txt", "r"); if (f) { fscanf(f, "%u", &dwell); while (n < 32 && fscanf(f, "%d", &L[n]) == 1) { S[n] = -2; if (fscanf(f, ":%d", &S[n]) < 0) { n++; break; } n++; } fclose(f); } LOG("обход: уровней %d по %u с", n, dwell); }
  static int seen; u32 k = R32(gm + 0x6C), a = OK_(k) ? R32(k + 0xC) : 0;      // k+C уровни (номер +1C, точки старта +3C, их число +44); точка: +1C участок; нынешняя точка – k+8, без неё герой висит в пустоте
  #define LEV(num) ({ u32 l_ = 0; for (u32 j = 0; OK_(a) && j < R32(k + 0x14); j++) if (R32(R32(a + 4 * j) + 0x1C) == (u32)(num)) l_ = R32(a + 4 * j); l_; })
  if (!seen && (int)v[0] >= 0) { u32 sa = R32(k + 0x18); LOG("обход: структура vt %X, сейчас точка %X, счёт %d %d", R32(k), R32(k + 8), (int)R32(k + 0x14), (int)R32(k + 0x20)); for (int q = 0; q < 30; q++) { u32 t = OK_(sa) ? R32(sa + 4 * q) : 0, o = OK_(t) ? R32(t + 0x1C) : 0, l = OK_(o) ? R32(o + 0x18) : 0; if (OK_(l)) LOG("обход: состояние %d: точка %X – уровень %d, участок %d, признаки %X", q, o, (int)R32(l + 0x1C), (int)R32(o + 0x1C), R32(o + 0x14)); } }
  if (!seen && (int)v[0] >= 0) { seen = 1; for (int q = 0; q < 12; q++) { u32 l = LEV(q); char b[200] = ""; int z = 0; for (u32 j = 0; l && j < R32(l + 0x44) && z < 180; j++) z += snprintf(b + z, 200 - z, " %d", (int)R32(R32(R32(l + 0x3C) + 4 * j) + 0x1C)); LOG("обход: уровень %d, участки точек старта:%s", q, b); } }
  { static u32 was = 1; if (R32(k + 8) != was) { u32 o = was = R32(k + 8), l = OK_(o) ? R32(o + 0x18) : 0; LOG("обход: нынешняя точка %X, уровень %d, участок %d", o, OK_(l) ? (int)R32(l + 0x1C) : -9, OK_(o) ? (int)R32(o + 0x1C) : -9); } }
  { static u32 h; u32 z = R8(gm + 0x146A) | R8(gm + 0x205) << 8 | R8(gm + 0x1391) << 16 | R8(gm + 0x208) << 24; if (z != h) { h = z; LOG("обход: состязание %d, вид %d, участник %d, состояние %d, признаки %X", z & 255, z >> 8 & 255, z >> 16 & 255, z >> 24, R32(gm + 0x500)); } }
  if (i < n && L[i] == 9998) return;      // 9998 – остаться здесь до конца прогона
  if (i < n && L[i] == 9999) { if (!v[0] || (int)v[0] < 0) return; i++; }      // 9999 – ждать, пока «Новая игра» не откроет уровень (кнопки в seq.txt): номер состязания и режим сюжета ставит она, из меню прыгать на уровень 11 нельзя
  if (!n || (int)v[1] != -1 || (int)v[0] < 0) return; if (ms - at_ < (i ? dwell * 1000 : 9000)) return;
  if (i == n) { LOG("обход закончен"); plat_exit(0); }
  if (L[i] >= 10000) { u32 q = L[i++] - 10000, t = q < R32(k + 0x20) ? R32(R32(k + 0x18) + 4 * q) : 0; if (!OK_(t)) { LOG("обход: состояния %d нет", q); return; }      // 10000 + состояние сюжета: те же вызовы, что у «Новой игры» (555962–555985), и геройский отряд, и события правильные
    u32 o = R32(t + 0x1C); { void k_objects(void); k_objects(); } LOG("обход: состояние %d, уровень %d, участок %d", q, OK_(o) ? (int)R32(R32(o + 0x18) + 0x1C) : -9, OK_(o) ? (int)R32(o + 0x1C) : -9); { static int sn; char nm[24]; snprintf(nm, sizeof nm, "tour_s%02d", sn++); void film_snap(const char*); film_snap(nm); }
    for (int e = 0; e < 9; e++) { u32 q_ = R32(gm + 0x1348 + 4 * e); LOG("обход: точка состязания %d: %X", e, q_); if (q_ == o && q != 15) { R8(gm + 0x730) = R8(gm + 0x146A) = e; LOG("обход: состязание %d", e); } }      // номер состязания игра ставит сама (557C42) по точке старта; с чужим номером она берёт неподготовленный объект и падает. 15 – гонка из сюжета, ей нужна «Новая игра»
    extern Ctx* rt_ctx; Ctx* c = rt_ctx; u32 r1 = c->r[1]; c->r[1] = t; rt_call(c, R32(R32(t) + 0x6C), 0); c->r[1] = t; rt_call(c, R32(R32(t) + 0x70), 0); R32(k + 8) = o; c->r[1] = gm; rt_call(c, R32(R32(gm) + 0x260), 0); c->r[1] = r1; return; }
  if (L[i] >= 100) { int num = L[i] / 100, t = L[i] % 100; u32 l = LEV(num), o = l && (u32)t < R32(l + 0x44) ? R32(R32(l + 0x3C) + 4 * t) : 0; i++; if (!OK_(o)) { LOG("обход: точки %d на уровне %d нет", t, num); return; }      // УРОВЕНЬ*100 + точка: как сама игра (525560)
    LOG("обход: иду на уровень %d, точка %d, участок %d", num, t, (int)R32(o + 0x1C)); { static int sn; char nm[24]; snprintf(nm, sizeof nm, "tour_%02d", sn++); void film_snap(const char*); film_snap(nm); } extern Ctx* rt_ctx; Ctx* c = rt_ctx; u32 r1 = c->r[1]; c->r[1] = gm; rt_call(c, 0x525560, 1, o); c->r[1] = r1; return; }
  LOG("обход: иду на уровень %d, участок %d", L[i], S[i]); if (S[i] != -2) R32(gm + 0x20C) = 1; R32(gm + 0x1A8) = S[i]; R32(gm + 0x1A4) = L[i++]; }
#endif
#if defined KAL_TOUR && defined KAL_XXL2
// Проверка «вся игра подряд» (XXL 2, -DKAL_TOUR): tour.txt – сколько секунд стоять на месте и места УРОВЕНЬ:УЧАСТОК (участок -2 – любой).
// Точка появления (12,199): +120 её уровень (там +124 номер, +120 вся игра, у той +4 менеджер), +124 участок. Команда 203 (40FED0) просит менеджер перейти к ней
u64 plat_us(void); void plat_exit(int); extern Ctx* rt_ctx; extern u32 mem_total;
void film_snap(const char*);
static void tour2(void) {
  static int L[40], S[40], n = -1, i; static u32 dwell, t0, pt[128], np, mg; u32 ms = plat_us() / 1000;
  if (n < 0) { n = 0; FILE* f = fopen(GAME_DIR "/tour.txt", "r"); if (f) { if (fscanf(f, "%u", &dwell) == 1) while (n < 40 && fscanf(f, "%d:%d", &L[n], &S[n]) == 2) n++; fclose(f); } LOG("обход: мест %d, по %u с", n, dwell); }
  if (!n) return;
  if (!np) { for (u32 a = 0x650000; a < 0x600000 + mem_total - 0x140 && np < 128; a += 4) if (R32(a) == 0x5FF848) { u32 l = R32(a + 0x120), g = OK_(l) ? R32(l + 0x120) : 0, m = OK_(g) ? R32(g + 4) : 0; if (OK_(m) && R32(m) == 0x5FF8E8) { pt[np++] = a; mg = m; } } if (!np) return; LOG("обход: точек появления %u", np); }
  { static u32 ws; u32 v = R8(mg + 0x109) | (R32(mg + 0x50) & 0x3000000) >> 16 | R8(mg + 0xA3A) << 16; if (v != ws) { ws = v; LOG("игра: состояние %u, флаги %X, счётчик %.0f", v & 255, R32(mg + 0x50), *(float*)(M + mg + 0xA34)); } }      // +109 – состояние: 8 – на уровне, 9 – ?, 13 – конец демо
  static int was = -9; int lv = R32(mg + 0x6C); if (lv != was) { was = lv; t0 = ms; LOG("обход: уровень %d, участок %d", lv, (int)R32(mg + 0x74)); }
  if (i < n && L[i] == 98 && ms - t0 > dwell * 1000) { i++; R32(mg + 0x50) |= 0x2000000; LOG("обход: просим конец игры"); return; }      // 98:0 – «игра пройдена»
  if (i < n && L[i] == 99) return;      // 99:0 – остаться здесь до конца прогона
  if (lv <= 0 || (int)R32(mg + 0x70) != -1 || ms - t0 < dwell * 1000) return; if (i == n) { LOG("обход закончен"); plat_exit(0); }
  u32 p = 0; for (u32 k = 0; k < np && !p; k++) if ((int)R32(R32(pt[k] + 0x120) + 0x124) == L[i] && (S[i] == -2 || (int)R32(pt[k] + 0x124) == S[i])) p = pt[k];
  LOG("обход: иду на уровень %d, участок %d%s", L[i], S[i], p ? "" : " – такой точки нет"); i++; { static int k; char nm[24]; snprintf(nm, sizeof nm, "tour_%02d", k++); film_snap(nm); } t0 = ms; if (!p) return; Ctx* c = rt_ctx; u32 r1 = c->r[1]; c->r[1] = p; rt_call(c, 0x40FED0, 2, 0x203, 0); c->r[1] = r1; }
#endif
#if defined KAL_TOUR && defined KAL_XXL2
// проба: сообщения менеджеру игры (4F17A0) и местам появления (40FED0: 202 – запомнить точку, 203 – перейти к ней)
extern void x_f_004f17a0(Ctx*), x_f_0040fed0(Ctx*);
void f_004f17a0(Ctx* c) { static u32 w[64], n; u32 m = R32(c->r[4] + 4) & 0xFFFF; u32 i = 0; while (i < n && w[i] != m) i++; if (i == n && n < 64 || m >> 8 == 0x26) { if (i == n && n < 64) w[n++] = m; LOG("сообщение игре: %x", m); } x_f_004f17a0(c); }
void f_0040fed0(Ctx* c) { u32 p = c->r[1], m = R32(c->r[4] + 4) & 0xFFFF; if (m == 0x202 || m == 0x203) LOG("место: %s %d:%d", m == 0x203 ? "перейти" : "запомнить", (int)R32(R32(p + 0x120) + 0x124), (int)R32(p + 0x124)); x_f_0040fed0(c); }
#endif
#if defined KAL_WALK && defined KAL_XXL2
#include "walk2.c"
#endif
#ifdef KAL_SAVE
int save_ask;      // проверка: 404E40 смотрит отметки менеджера игры +50: 2 – сохранить игру, 4 – загрузить, 8 – сохранить настройки
#endif
int kal_play;                                             // герой на уровне; меню, пауза, заставка – 0
static int play_(void) {
  if (!g_mem) return 0; u32 y = R32(YP2); if (!OK_(y)) return 0;
#ifdef KAL_SAVE
  if (save_ask) { save_ask = 0; extern u32 mem_total; u32 m = 0; for (u32 a = 0x650000; a < 0x600000 + mem_total - 0x140 && !m; a += 4) if (R32(a) == 0x5FF848) { u32 l = R32(a + 0x120), g = OK_(l) ? R32(l + 0x120) : 0, q = OK_(g) ? R32(g + 4) : 0; if (OK_(q) && R32(q) == 0x5FF8E8) m = q; }
    if (m) { u32 k = R32(m + 0x5C); R32(m + 0x80) = R32(k + 8); R32(m + 0x50) |= 2; LOG("просим сохранить: уровень %d, точка %X, время пробы %.0f с", (int)R32(m + 0x6C), R32(k + 8), *(float*)(M + m + 0xA34)); } }   // +80 – точка, как у карты (4F5C90)
#endif
#if defined KAL_TOUR && defined KAL_XXL2
  tour2();
#endif
#ifdef KAL_VARS
  void vars(void); vars();
#endif
#if defined KAL_TOUR && !defined KAL_XXL2
  tour(y);
#endif
#ifdef KAL_XXL2
  int r = at(at(at(y, 8), 0x70), 0x64) == 1;               // окно: 1 – игра, 3 – меню и пауза
#else
  // менеджер игры (+8C): +208 состояние, 6 – герой на уровне; часы игры +48 > +4 > +30 – пауза. Прежние поля (+4 > +198 > +24) годились только для данных демо: на уровнях с диска там всегда 0
  u32 g = at(YP2, 0x8C); int r = OK_(g) && (R32(g + 0x208) & 255) == 6 && !at(at(at(YP2, 0x48), 4), 0x30);
#ifdef LIMIT_TEST
  { static int wr = -1; int ol = at(at(at(y, 4), 0x198), 0x24) != 0 && !at(at(at(y, 8), 0xC4), 0x10), q = r | ol << 1 | (OK_(g) ? R32(g + 0x208) & 255 : 0) << 2 | (at(at(at(YP2, 0x48), 4), 0x30) != 0) << 10; if (q != wr) { wr = q; LOG("игра %d, прежний способ %d, состояние %d, пауза %d", r, ol, q >> 2 & 255, q >> 10); } }
#endif
#endif
#ifdef KAL_PROBE
  static int was = -1; if (r != was) { was = r; LOG("проба: %s", r ? "игра" : "меню"); }
#ifndef KAL_XXL2
  static u32 w2; u32 v = at(at(at(y, 4), 0x198), 0x24); if (v != w2) { w2 = v; LOG("проба +4>198>24 = %x", v); }
#endif
#endif
#if defined KAL_WALK && defined KAL_XXL2
  walk2(r);
#endif
  return r; }
int game_info(int* v) { return 0; }
#ifdef KAL_XXL2
// ---- язык текста. На диске русского нет: ru.py кладёт рядом 03GLOC.KWN, а игра думает, что читает английский 01GLOC.KWN. Меняется при запуске игры
#include <sys/stat.h>
#ifdef GAME_DIR
#define LANG GAME_DIR "/lang.txt"
#else
#define LANG "lang.txt"
#endif
int kal_lang = 1; static int lv_; int k_path(char* out, const char* in, int write);
void kal_lang_set(int v) { kal_lang = v; FILE* f = fopen(LANG, "w"); if (!f) { LOG("не записан %s", LANG); return; } fprintf(f, "%d\n", v); fclose(f); }
int kal_open(char* out, int n, const char* r) {
  static int once; if (!once) { once = 1; FILE* f = fopen(LANG, "r"); if (f) { if (fscanf(f, "%d", &kal_lang) != 1) kal_lang = 1; fclose(f); } }
  size_t z = strlen(r); if (z == 16 && !strncasecmp(r, "LVL", 3) && !strncasecmp(r + 7, "LVL", 3)) lv_ = atoi(r + 3);
  if (!kal_lang || strcasecmp(r, "01GLOC.KWN")) return 0; char p[600]; struct stat st; if (!k_path(p, "03GLOC.KWN", 0) || stat(p, &st)) { LOG("русского текста нет: %s", p); return 0; }
  snprintf(out, n, "%s", p); LOG("текст игры: русский"); return 1; }
// ---- сведения для нижнего экрана. Игра сама держит таблицу «имя – число» для вставок %ИМЯ% в тексте: [главный+88], +C4 пары {число, сумма имени}, +CC сколько пар.
// Сумма имени – исключающее ИЛИ его букв по четыре (404010)
static int var(const char* s) { u32 h = 0, m = at(YP2, 0x88), t = at(m, 0xC4), n = at(m, 0xCC); for (int i = 0; s[i]; i++) h ^= (u32)(u8)s[i] << (i & 3) * 8; if (!OK_(t) || n > 4096) return -1; for (u32 i = 0; i < n; i++) if (R32(t + 8 * i + 4) == h) return R32(t + 8 * i); return -1; }
int kal_lines(char (*l)[96]) {                            // строки 0..3; 0 – игра ещё не готова
  static const char* const N[] = {"", "Лютеция", "Венеция", "Арена", "Луксор", "", "Остров пиратов", "Дворец Цезаря", "Босс Венеции", "Босс Луксора", "Босс пиратов", "Последний босс"};
  if (!g_mem || !OK_(R32(YP2)) || lv_ < 1 || lv_ > 11) return 0; snprintf(l[0], 96, "%s", N[lv_]); int a = var("A2_NB_CASQUES"), d = var("A2_CASQUESDIAMANTS_COURANT"), t = var("A2_CASQUESDIAMANTS_TOTAL"), k = var("A2_NB_ENEMY_KILLED");
  if (a >= 0) snprintf(l[1], 96, "Шлемы: %d", a); if (d >= 0 && t > 0) snprintf(l[2], 96, "Алмазные шлемы: %d из %d", d, t); if (k > 0) snprintf(l[3], 96, "Побито врагов: %d", k); return 1; }
#ifdef KAL_VARS
void vars(void) {                                  // проверка: какие числа меняются
  static const char* const N[] = {"A2_NB_CASQUES", "A2_CASQUES_COURANT", "A2_CASQUESDIAMANTS_COURANT", "A2_CASQUESDIAMANTS_TOTAL", "A2_NB_ENEMY_KILLED", "A2_PROGRESS_PERCENTAGE", "A2_PLAYTIME_H", "A2_PLAYTIME_M", "A2_PLAYTIME_S", "A2_NB_MULTIPLIER", "A2_CONTEXTUAL_ACTION"}; enum { K = sizeof N / sizeof *N };
  static int w[K], once; char b[400]; int n = 0, c = !once; once = 1; for (int i = 0; i < K; i++) { int v = var(N[i]); c |= v != w[i]; w[i] = v; n += snprintf(b + n, sizeof b - n, " %s=%d", N[i] + 3, v); } if (c) LOG("числа:%s", b); }
#endif
#endif
// пределы времени программы демо снимает limits.c; файла нет – остаются как были
#if __has_include("limits.c")
#include "limits.c"
#else
static void limits(void) {}
#endif
int pad_play(void) { if (g_mem) limits(); kal_play = play_();
#ifdef LIMIT_TEST
  if (g_mem && OK_(R32(YP2))) limit_test(kal_play);
#endif
  return kal_play; }
// ---- кадр на весь экран 400x240. Камера RenderWare: +14 вид (1 – перспектива), +60 картинка (ширина +C), +68/+6C половина обзора, +70/+74 обратные к ним.
// Функция, которая считает обзор (_rwCameraSync), общая для всех камер: перед ней раздвигаем обзор 4:3 до 5:3. Надписи рисует другая камера – её оставляем 4:3 посередине
#ifdef KAL_XXL2
#define SYNC_(x) x##f_00576eb0
enum { ENG = 0x655290 };                                  // RwGlobals: +0 нынешняя камера
#else
#define SYNC_(x) x##f_0065b690
enum { ENG = 0x7F60C8 };
#endif
static float gf(u32 a) { float f; memcpy(&f, &R32(a), 4); return f; }
static void pf(u32 a, float f) { memcpy(&R32(a), &f, 4); }
void SYNC_(x_)(Ctx* c); void SYNC_()(Ctx* c) {
  u32 k = R32(c->r[4] + 4); float x = gf(k + 0x68), y = gf(k + 0x6C), r = y > 0 ? x / y : 0;
#ifdef WIDE_LOG
  { static u32 K[64]; static float X[64]; static int n; int i = 0; while (i < n && (K[i] != k || X[i] != x)) i++; if (i == n && n < 64) { K[n] = k; X[n++] = x; u32 f = R32(k + 0x60); LOG("камера %X: вид %d, обзор %d x %d, картинка %d x %d", k, (int)R32(k + 0x14), (int)(x * 1000), (int)(y * 1000), OK_(f) ? (int)R32(f + 0xC) : 0, OK_(f) ? (int)R32(f + 0x10) : 0); } }
#endif
  if (R32(k + 0x14) == 1 && (fabsf(r - 4 / 3.f) < .01f || fabsf(r - 5 / 3.f) < .01f)) { float w = y * (gfx_wide ? 5 / 3.f : 4 / 3.f); if (w != x) { pf(k + 0x68, w); pf(k + 0x70, 1 / w); } }
#if defined KAL_WALK && defined KAL_XXL2
  if (R32(k + 0x14) == 1 && fabsf(gf(k + 0x68) / gf(k + 0x6C) - 5 / 3.f) < .02f) walk_cam = k;
#endif
  SYNC_(x_)(c); }
extern int kal_play;
int wide_2d(void) { if (!g_mem || !kal_play) return 0; u32 e = R32(ENG), k = OK_(e) ? R32(e) : 0; return OK_(k) && fabsf(gf(k + 0x68) / gf(k + 0x6C) - 1) < .01f; }      // у камеры надписей обзор 1:1. В меню и на заставке надписи тянем вместе с фоном, иначе по бокам полосы
void wide_hook(void) {}
// Какие оси второго джойстика игра крутит наоборот – проверено снимками. XXL 2: обе, но в виде из глаз (ZR) ни одной; «Олимпийские игры»: только вбок.
// Главный указатель +64 – менеджер камер, у него +324 нынешняя камера; 5FA700 – таблица функций вида из глаз, 5FA5F0 – обычной
int cam_flip(void) {
#ifdef KAL_XXL2
  return g_mem && at(at(at(YP2, 0x64), 0x324), 0) == 0x5FA700 ? 0 : 3;
#else
  return 1;
#endif
}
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
#ifdef KAL_TRAP
// проверка: кто просит переход (собирать с LD_EXTRA=-Wl,--wrap=aot_call): 525590 – уровень и участок, 5255C0 – к нынешней точке, 5255D0 – в меню
void __real_aot_call(Ctx* c, u32 va); void __wrap_aot_call(Ctx* c, u32 va) {
  if (va == 0x525590 || va == 0x5255C0 || va == 0x5255D0 || va == 0x536E80) { char b[300]; int z = 0; u32 sp = c->r[4]; for (int i = 0, n = 0; i < 260 && n < 14; i++) { u32 v = R32(sp + 4 * i); if (v > 0x401000 && v < 0x6E0000) { z += snprintf(b + z, 300 - z, " %X", v); n++; } } LOG("ловушка %X (%X %X):%s", va, R32(sp + 4), R32(sp + 8), b); }
#ifdef KAL_XXL2
  static u32 cur, nxt; static u32 gm; if (va == 0x4EB800) gm = c->r[1];
  if (gm) { u32 k = R32(gm + 0x5C), q = k ? R32(k + 8) : 0; if (q != cur || R32(gm + 0x70) != nxt) { cur = q; nxt = R32(gm + 0x70); LOG("состояние %X (вид %X, точка %X %X), уровень %d, следующий %d, из %X", cur, cur ? R32(cur) : 0, cur ? R32(cur + 0x18) : 0, cur ? R32(cur + 0x1C) : 0, (int)R32(gm + 0x6C), (int)nxt, va); } }
  if (R32(c->r[4] + 4) == 0x203) { u32 o = c->r[1]; LOG("команда 203: %X (вид %X), вызов %X из %X; поля %X %X %X %X", o, R32(o), va, R32(c->r[4]), R32(o + 0x18), R32(o + 0x1C), R32(o + 0x20), R32(o + 0x24)); }
#endif
  __real_aot_call(c, va); }
#endif
#ifdef KAL_OLYMPIC
// Утечка самой программы: картинки заставок и роликов (растр «не выделять память», 4191D0) она удаляет вместе с растром, а текстуру Direct3D под ним не отпускает – 1,4–2,4 МБ на каждую загрузку уровня.
// На ПК незаметно, у нас через два десятка загрузок память кончалась. 418800 удаляет картинки: +130 список растров, +134 сколько; текстура – первое слово добавки растра, её сдвиг в [7FDDD0]
void x_f_00418800(Ctx* c); void f_00418800(Ctx* c) {
  u32 o = c->r[1], l = R32(o + 0x130), n = l && !(R32(o + 4) & 0x200) ? R32(o + 0x134) : 0, d = R32(0x7FDDD0), t[64], k = 0;
  for (u32 i = 0; i < n && k < 64; i++) { u32 r = R32(l + 4 * i), x = r ? R32(r + d) : 0; if (x) { rt_call(c, R32(R32(x) + 4), 1, x); t[k++] = x; } }
  c->r[1] = o; x_f_00418800(c); u32 v = c->r[0];
  for (u32 i = 0; i < k; i++) { u32 z = R32(R32(t[i]) + 8); if (rt_call(c, z, 1, t[i])) rt_call(c, z, 1, t[i]); }      // осталась ещё одна ссылка – значит, игра её забыла
  c->r[0] = v; }
#endif
#ifdef KAL_OLYMPIC
// «Новая игра». Программа берёт начало из данных кнопки (+2C0): в демо там храм (уровень 2, участок 3), а в меню с диска поле пустое, и игра возвращалась в меню.
// Настоящее начало игра к этому времени уже выбрала сама (нынешняя точка: уровень 1, участок 1), с неё и начинаем – теми же вызовами, что и программа (555962–555985)
void x_f_00555880(Ctx* c); void f_00555880(Ctx* c) {
  u32 m = c->r[1], sp = c->r[4], b = 0, l = 0;
  if ((u8)R32(sp + 4) == 0 && (u8)R32(sp + 8) == 4 && R32(sp + 12) == 1 && R32(m + 0x8C)) { b = R32(R32(m + 0x84)); l = R32(b + 0x2C0);
    if (!l || !R32(l)) { u32 gm = R32(m + 8), k = R32(gm + 0x6C), at = R32(k + 8), st = 0; for (u32 i = 0, t = R32(k + 0x18); at && i < R32(k + 0x20); i++) if (R32(R32(t + 4 * i) + 0x1C) == at) st = R32(t + 4 * i);
      if (st) { LOG("новая игра: с первой точки, выбранной самой игрой"); c->r[1] = m; rt_call(c, 0x555660, 0); c->r[1] = st; rt_call(c, R32(R32(st) + 0x6C), 0); c->r[1] = st; rt_call(c, R32(R32(st) + 0x70), 0); c->r[1] = gm; rt_call(c, R32(R32(gm) + 0x260), 0); c->r[4] = sp + 16; return; } } }
  x_f_00555880(c); }
#endif
