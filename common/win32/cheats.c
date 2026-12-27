// Встроенные моды: меняют не файлы, а числа в памяти игры, раз в кадр, сразу после того как игра прочитала кнопки.
// Пока ни один не включён, игра идёт точно как в оригинале. Адреса и поля – из xxl-inspector (Adrian Geuss) и aoxxl_coop, обе программы под лицензией MIT.
#include "mods.h"
#include <math.h>
#define YP R32(0x6621F4)                                   // «жёлтые страницы»: +30 цикл игры, +44 загрузчик, +80 ролики, +8C хозяин игры
#define SLOT (0x623F38 + 4 * 20)                           // CKInput::update в таблице методов
#define UPDATE 0x436360u
#define this_ kal_call
static float gf(u32 a) { float f; u32 v = R32(a); memcpy(&f, &v, 4); return f; }
static void pf(u32 a, float f) { u32 v; memcpy(&v, &f, 4); R32(a) = v; }
enum { POTION, HEALTH, SHIELDS, SLOW, FAST, FASTER, CINE, HUD, HERO, MARK, RAIN, CN_ };
static const Mod own_[CN_] = {
  {"+potion", "Бесконечное зелье", "Волшебное зелье не кончается", ""},
  {"+health", "не убывает", "Удары не отнимают здоровье. Действует сразу", "Здоровье"}, {"+shields", "шесть щитов", "В начале уровня шесть щитов, а не три", "Здоровье"},
  {"+slow", "медленно", "Три четверти обычной скорости", "Скорость"}, {"+fast", "быстро", "В полтора раза быстрее", "Скорость"}, {"+faster", "очень быстро", "В два раза быстрее", "Скорость"},
  {"+cine", "Перемотка роликов", "Держите L во время ролика", ""},
  {"+hud", "Без значков на экране", "Прячет здоровье, шлемы и счётчики", ""},
  {"+hero", "Смена героя", "SELECT и Y. Иногда мешает сценарию уровня", ""},
  {"+mark", "Закладка", "SELECT и A – запомнить место, SELECT и B – вернуться", ""},
  {"+rain", "Дождь из бонусов", "Бонусы падают с неба", ""}};
#define OK_(a) ((a) >= 0x400000 && !((a) & 3) && (a) < 0x600000 + mem_total)
int game_info(int* v) {                                    // для нижнего экрана: уровень, здоровье, щиты, шлемы, сколько римлян осталось победить у закрытого прохода
  if (!g_mem) return 0; u32 yp = YP, gm = OK_(yp) ? R32(yp + 0x8C) : 0; if (!OK_(gm)) return 0; v[0] = R32(gm + 4); u32 cb = R32(gm + 0x40); if (v[0] <= 0 || !OK_(cb)) return 0; v[1] = R8(cb + 0x50); v[2] = R8(cb + 0x51); v[3] = R32(cb + 0x68); v[4] = R32(gm + 0x64); return 1; }
int pad_play(void) {                                       // хозяин игры: +4 уровень (0 – меню), +F4 окна; у окон +24 номер открытого: 9 – сама игра, 4 – пауза
  if (!g_mem) return 0; u32 yp = YP, gm = OK_(yp) ? R32(yp + 0x8C) : 0; if (!OK_(gm) || (s32)R32(gm + 4) <= 0) return 0; u32 w = R32(gm + 0xF4); return OK_(w) && R32(w + 0x24) == 9; }
void cheats_list(void) { for (int i = 0; i < CN_ && mod_n < MODS; i++) mod_[mod_n++] = own_[i]; }
static int on(int k) { for (int i = 0; i < mod_n; i++) if (mods_active(i) && !strcmp(mod_[i].id, own_[k].id)) return 1; return 0; }
u32 kal_obj(u32 grp, u32 id, u32 n) {                      // объект уровня по группе, классу и номеру; 0 – такого нет
  u32 yp = YP, lm = yp ? R32(yp + 0x44) : 0, k = lm ? R32(lm + 4) : 0, g = k ? R32(k + 12 * grp) : 0; if (!g) return 0;
  u32 c = g + 20 * id, o = R32(c); if (!o || n >= R16(c + 14)) return 0;
  return R8(c + 18) ? o + R16(c + 16) * n : R32(c + 4) >> 17 == 1 ? o : R32(o + 4 * n); }
static struct { int potion, speed, level, mark, was; float at[3]; u32 vec, tick; } st_;
u32 kal_call(Ctx* c, u32 self, u32 va, int n, u32 a, u32 b) { u32 r = c->r[1]; c->r[1] = self; u32 v = n == 2 ? rt_call(c, va, 2, a, b) : n ? rt_call(c, va, 1, a) : rt_call(c, va, 0); c->r[1] = r; return v; }
static void rain(Ctx* c) {                                 // два бонуса в секунду перед камерой; игра даёт их из своего запаса, лишних не создаёт
  u32 g = kal_obj(4, 48, 0), cam = kal_obj(1, 3, 0), now = plat_us() / 1000; if (!g || !cam || now - st_.tick < 500) return; st_.tick = now;
  if (!st_.vec && !(st_.vec = galloc0(24))) return; float x = gf(cam + 0xAC), z = gf(cam + 0xB4), a = rand() % 16, b = rand() % 16 - 8;
  pf(st_.vec, gf(cam + 0x88) + x * a - z * b); pf(st_.vec + 4, gf(cam + 0x8C) + 5); pf(st_.vec + 8, gf(cam + 0x90) + z * a + x * b); for (int i = 0; i < 3; i++) R32(st_.vec + 12 + 4 * i) = 0;
  for (int i = 0; i < 8; i++) { u32 h = this_(c, g, 0x54BE20, 2, (rand() & 7) + 1, st_.vec); if (h) { this_(c, h, 0x54DF10, 1, st_.vec + 12, 0); return; } } }
// Подписи в выборе языка. В этом издании все пять строк – «РУССКИЙ», и речь в них одинаковая. Подменяем указатели в списке строк игры (их пять подряд, номера 857..861); файлы не трогаем.
// Буквы «Акеллы»: русские записаны латинскими кодами
static void langs(void) {
  static const char* const T[5] = {"PYCCK<S, AHFV. F0V0C", "PYCCK<S, PYC. F0V0C", "-", "-", "-"}; static u32 t_[5]; static const u16 P[8] = {'P', 'Y', 'C', 'C', 'K', '<', 'S', 0}; enum { AT = 857 };
  if (!g_mem || !mods_voice()) return; u32 yp = YP, lm = OK_(yp) ? R32(yp + 0x94) : 0; if (!OK_(lm)) return;
  for (u32 f = 0; f < 0x40; f += 4) { u32 a = R32(lm + f); if (!OK_(a)) continue; a += 4 * AT; if (a + 20 >= 0x600000 + mem_total) continue; int n = 0; for (; n < 5; n++) { u32 q = R32(a + 4 * n); if (q < 0x400000 || q & 1 || q + 16 >= 0x600000 + mem_total || memcmp(M + q, P, 16)) break; } if (n < 5) continue;
    for (int i = 0; i < 5; i++) { if (!t_[i]) { int k = strlen(T[i]) + 1; t_[i] = galloc0(2 * k); if (!t_[i]) return; for (int j = 0; j < k; j++) R16(t_[i] + 2 * j) = T[i][j]; } R32(a + 4 * i) = t_[i]; } LOG("выбор языка подписан"); return; } }
#ifndef GOTO_AT
#define GOTO_AT 3                                         // -DGOTO_AT=45: сначала нажать кнопку на заставке, иначе на уровне джойстик не выбран и кнопки молчат
#endif
static int goto_ = -1;                                     // для проверок: mods/goto.txt с номером – сразу на уровень, минуя меню
void cheats_tick(Ctx* c) {
  u32 yp = YP, gm = yp ? R32(yp + 0x8C) : 0; if (!gm) return; int lv = R32(gm + 4), fresh = lv != st_.level; if (fresh) { st_.level = lv; st_.mark = st_.potion = 0; }
  u32 loop = R32(yp + 0x30), tm = loop ? R32(loop + 8) : 0, cs = R32(yp + 0x80), cine = cs && R32(cs) == 0x624F90 && R8(cs + 0xC) & 1;
  Pad p; memset(&p, 0, sizeof p); int pad = 1; if (pad_fake) p = *pad_fake; else pad = plat_pad(&p); u32 b = pad ? p.b : 0, hit = b & ~st_.was; st_.was = b; int in = lv > 0;                                       // -1 – ничего не загружено, 0 – меню
  if (goto_ && !lv && plat_us() > GOTO_AT * 1000000u && (int)R32(gm + 8) < 0) { LOG("проверка: уровень %d", goto_); R32(gm + 8) = goto_; goto_ = 0; }
#ifdef WALK
  { void walk_tick(Ctx*, int, u32); walk_tick(c, lv, gm); return; }      // проверка прохождения, test_walk.c
#endif
  float sp = !in ? 1 : cine ? (on(CINE) && b & 1 << 6 ? 4 : 1) : on(SLOW) ? .75f : on(FAST) ? 1.5f : on(FASTER) ? 2 : 1;
  if (tm && (sp != 1 || st_.speed)) { pf(tm + 0x10, sp); st_.speed = sp != 1; }                   // вернули 1 – и больше не трогаем
  dlc_tick(c, lv, gm); if (!in) langs(); if (!in) return;
  u32 sv = kal_obj(12, 100, 0); if (sv) { u32 t = R32(yp + 0x68); if (!t || !R32(t + 0x38)) R32(sv + 0x9C) = st_.potion = 0;      // первый кадр уровня: зелье берёт время отсюда, и с полной шкалой игра падает
    else if (on(POTION)) { if (st_.potion || !cine) { pf(sv + 0x9C, INFINITY); st_.potion = 1; } } else if (st_.potion) { R32(sv + 0x9C) = 0; st_.potion = 0; } }
  u32 cb = R32(gm + 0x40); if (cb) {                        // +50 очки здоровья, пять на щит, +51 щиты
    if (on(SHIELDS) && fresh && R8(cb + 0x51) < 6) { R8(cb + 0x51) = 6; R8(cb + 0x50) = 30; R32(gm + 0x5C) |= 0x4000; }
    if (on(HEALTH) && R8(cb + 0x50)) { int s = R8(cb + 0x51); if (s < 3) s = R8(cb + 0x51) = 3; if (R8(cb + 0x50) < 5 * s) { R8(cb + 0x50) = 5 * s; R32(gm + 0x5C) |= 0x4000; } } }
  u32 hud = kal_obj(2, 132, 0); if (on(HUD) && hud && R8(hud + 0x28) == 9) this_(c, hud, 0x515CB0, 0, 0, 0);      // то же условие, что у самой игры
  if (cine) return; u32 trio = kal_obj(4, 12, 0), sel = b & 1 << 8;
  if (trio && sel && hit & PB_Y && on(HERO)) this_(c, trio, R32(R32(trio) + 20), 2, 0x4800 | !!R8(trio + 0x2D), 0);
  u32 who = trio && R8(trio + 0x2C) < 3 ? R32(trio + 0x30 + 4 * R8(trio + 0x2C)) : 0;
  if (who && sel && on(MARK)) { if (hit & PB_A) { for (int i = 0; i < 3; i++) st_.at[i] = gf(who + 0x6C + 4 * i); st_.mark = 1; LOG("закладка: %.1f %.1f %.1f", st_.at[0], st_.at[1], st_.at[2]); }
    else if (hit & PB_B && st_.mark) for (int i = 0; i < 3; i++) pf(who + 0x6C + 4 * i, st_.at[i] + (i == 1 ? .5f : 0)); }
  if (on(RAIN)) rain(c); }
// ---- «адаптивное разрешение»: камера игры видит шире, высота обзора прежняя. Игра считает обзор для 4:3 и кладёт его в камеру (+68 ширина, +6C высота, +70 обратные), потом камера по нему строит пирамиду видимости.
// Подменяем у главной камеры эту вторую функцию (+10): правим ширину прямо перед ней, поэтому и отсечение предметов у игры идёт по новой ширине
extern Ctx* rt_ctx; int gfx_wide; enum { SYNC = 0x5ACE10, CAM = 0x662EB8, CAM2 = 0x662EBC, ENG = 0x66885C };
API(x_wide_0) { u32 k = A(0); float x = gf(k + 0x68), y = gf(k + 0x6C), r = y > 0 ? x / y : 0, w = fabsf(r - 4 / 3.f) < .01f || fabsf(r - 5 / 3.f) < .01f ? y * (gfx_wide ? 5 / 3.f : 4 / 3.f) : x; if (w != x) { pf(k + 0x68, w); pf(k + 0x70, 1 / w); } return rt_call(c, SYNC, 1, k); }
void wide_hook(void) {                                     // раз в кадр, между кадрами игры
  static int was; if (!g_mem || gfx_wide == was) return; u32 k = R32(CAM); if (!OK_(k)) return; if (R32(k + 0x10) == SYNC) { u32 h = rt_host("x_wide_0"); if (!h) return; R32(k + 0x10) = h; }
  was = gfx_wide; if (R32(k + 4)) rt_call(rt_ctx, 0x58DFF0, 1, R32(k + 4)); LOG("камера: %s", was ? "обзор на весь экран" : "обзор 4:3"); }      // 58DFF0 – пересчитать камеру, даже если она стоит
int cam_flip(void) { return 1; }                           // первая XXL: сама крутит наоборот только вбок, проверено на уровнях 3 и 5
int wide_2d(void) { if (!g_mem) return 0; u32 e = R32(ENG), k = R32(CAM2); return k && OK_(e) && R32(e) == k; }
API(x_input_1) { u32 self = c->r[1], a = A(0), r = this_(c, self, UPDATE, 1, a, 0); cheats_tick(c); return r; }
void cheats_hook(void) { langs();                                  // встаём в таблицу методов, только если в ней то, чего ждём, и только когда мод включён
  static int bad; static u32 h; if (bad || !g_mem || h && R32(SLOT) == h) return; if (goto_ < 0) { char p[300]; goto_ = 0; snprintf(p, sizeof p, "%s/goto.txt", rt_mods); FILE* f = fopen(p, "r"); if (f) { if (fscanf(f, "%d", &goto_) != 1 || goto_ < 0) goto_ = 0; fclose(f); } } int any = goto_ > 0 || *mods_camp;
#ifdef WALK
  any = 1;
#endif
  for (int i = 0; i < mod_n; i++) any |= mods_active(i) && *mod_[i].id == '+'; if (!any) return;
  if (R32(SLOT) != UPDATE) { bad = 1; LOG("встроенные моды: другая версия игры, не включены"); return; } h = rt_host("x_input_1"); if (h) { R32(SLOT) = h; LOG("встроенные моды подключены"); if (*mods_camp) dlc_init(); } }
