// Проверка подмены файлов: моды для неё создаются в отдельной папке и потом удаляются.
#include "mods.h"
#include <math.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <direct.h>
#define MKD(p) _mkdir(p)
#else
#define MKD(p) mkdir(p, 0777)
#endif
static void save_test(Ctx* c); static int bad_, all_; static char root_[256], keep_[256], keep2_[256], keepr_[256];
static void ok(const char* n, int got, int want) { all_++; int e = got != want; bad_ += e; LOG("%s %s: %d, надо %d", e ? "ОШИБКА" : "верно", n, got, want); }
static const char* const D[] = {"", "/a", "/a/files", "/b", "/b/files", "/b/files/LVL001", "/v1", "/v1/files", "/v2", "/v2/files", "/z", "/z/files"};
static const struct { const char *p, *t; } F[] = {
  {"/a/mod.txt", "\xEF\xBB\xBFname=Проверочный мод\r\nabout=Подменяет один файл\r\n"}, {"/a/files/GAME.KWN", "mod a"}, {"/b/files/GAME.KWN", "mod bb"}, {"/b/files/LVL001/new.bin", "new"},
  {"/open.txt", ""}, {"/v1/mod.txt", "name=русские\nabout=Субтитры не меняются\ngroup=Голоса\nalways=1\n"}, {"/v1/files/v.bin", "1"}, {"/v2/mod.txt", "name=другие\ngroup=Голоса\n"}, {"/v2/files/v.bin", "22"},
  {"/z/mod.txt", "name=Спор Цезаря\nabout=Девять испытаний после финала\ndlc=1\n"}, {"/z/files/GAME.KWN", "campaig"}, {"/z/files/dlc.bin", "dlc!"}};
#define N(a) ((int)(sizeof a / sizeof *a))
void mods_test_make(int make) {                           // 1 – создать, 0 – убрать за собой
  char p[400]; mods_own = !make; if (make) { strcpy(keep_, rt_mods); strcpy(keepr_, rt_mods_rom); *rt_mods_rom = 0; snprintf(root_, sizeof root_, "%s/modtest", rt_save); strcpy(rt_mods, root_); for (int i = 0; i < N(D); i++) { snprintf(p, sizeof p, "%s%s", root_, D[i]); MKD(p); } for (int i = 0; i < N(F); i++) { snprintf(p, sizeof p, "%s%s", root_, F[i].p); FILE* f = fopen(p, "wb"); if (f) { fputs(F[i].t, f); fclose(f); } } }
  else { snprintf(p, sizeof p, "%s/on.txt", root_); remove(p); for (int i = 0; i < N(F); i++) { snprintf(p, sizeof p, "%s%s", root_, F[i].p); remove(p); } for (int i = N(D) - 1; i >= 0; i--) { snprintf(p, sizeof p, "%s%s", root_, D[i]); rmdir(p); } strcpy(rt_mods, keep_); strcpy(rt_mods_rom, keepr_); }
  mods_load(); }
static int size(Ctx* c, const char* name) {              // размер файла так, как его видит игра; -1 – файла нет
  u32 s = gstr(name), h = rt_call(c, rt_host("CreateFileA"), 7, s, 0x80000000, 1, 0, 3, 0, 0); if (h == ~0u) return -1; int n = rt_call(c, rt_host("GetFileSize"), 2, h, 0); rt_call(c, rt_host("CloseHandle"), 1, h); return n; }
static void voice(Ctx* c) {                             // если поставлен мод русских голосов: строка языка 1 – русские реплики, остальные – английские
  int v = -1; for (int i = 0; i < mod_n; i++) if (!strcmp(mod_[i].id, "ru-voice")) v = i; if (v < 0) { LOG("мод ru-voice не поставлен, голоса не проверены"); return; }
  static const char* const n[2][3] = {{"LVL001\\WINAS\\SPEECH\\0\\0_WIN9.RWS", "LVL006\\WINAS\\SPEECH\\0\\0_WIN0.RWS", "LVL001\\00LLOC01.KWN"}, {"LVL001\\WINAS\\SPEECH\\1\\1_WIN9.RWS", "LVL006\\WINAS\\SPEECH\\1\\1_WIN0.RWS", "LVL001\\01LLOC01.KWN"}}; int o[3], m[3]; for (int i = 0; i < 3; i++) o[i] = size(c, n[0][i]), m[i] = size(c, n[1][i]);
  char p[600]; ok("русские реплики открываются из мода", m[0] > 0 && m[1] > 0 && m[0] != o[0] && m[1] != o[1], 1); ok("длительности строк из мода", mods_find(p, sizeof p, "LVL001/01LLOC01.KWN"), 1); ok("их размер прежний", m[2], o[2]);
  ok("вторая русская строка – английская речь", mods_find(p, sizeof p, "LVL001/WINAS/SPEECH/0/0_WIN9.RWS") + mods_find(p, sizeof p, "LVL001/00LLOC01.KWN"), 0); ok("в меню модов голосов нет", mods_cur(v), -1); }
static void word(const char* f, const char* t) { char p[400]; snprintf(p, sizeof p, "%s/%s", root_, f); if (!t) { remove(p); return; } FILE* q = fopen(p, "w"); if (q) { fputs(t, q); fclose(q); } }
static int lines(const char* f) { char p[400], l[80]; int n = 0; snprintf(p, sizeof p, "%s/%s", root_, f); FILE* q = fopen(p, "r"); if (!q) return -1; while (fgets(l, sizeof l, q)) n++; fclose(q); return n; }
// Замок и кампания. Проверочные моды: a и b обычные, v1 – голоса с always=1, z – кампания с dlc=1.
static void dlc(Ctx* c, int orig) {
  int r[MODS]; char p[600]; struct stat st; ok("кампании нет среди строк меню", mods_rows(r), 3); ok("кампания не выбрана: файл игры оригинальный", size(c, "GAME.KWN"), orig); ok("её новых файлов не видно", size(c, "dlc.bin"), -1);
  mods_next(0); word("open.txt", 0); mods_load(); ok("замок закрыт", mods_open, 0); ok("включённое раньше не действует", size(c, "GAME.KWN"), orig); ok("в меню одни голоса", mods_rows(r), 1); ok("закрыто замком", mods_locked(), 4); ok("кампаний не предлагаем", mods_camps(r), 0); ok("закрытую кампанию не выбрать", mods_campaign("z"), 0);
  mods_next(r[0] = 2); ok("голоса под замком работают", size(c, "v.bin"), 1); ok("прежний выбор не стёрт", lines("on.txt"), 2); mods_next(2); ok("голоса: опять оригинал", size(c, "v.bin"), -1); mods_reset(); ok("сброс закрытое не трогает", lines("on.txt"), 1);
  u32 y0 = R32(0x6621F4), yp = galloc0(0x100), gm = galloc0(0x600), sb = galloc0(6 * 0x100); R32(0x6621F4) = yp; mods_watch(); R32(yp + 0x8C) = gm; mods_watch(); R32(gm) = 0x627F6C; R16(gm + 0x6A) = 0x100; mods_watch(); ok("пока игра грузится, не мешаем", mods_open, 0); R32(gm + 0x40) = sb;
#define END(n) (c->r[1] = sb, rt_call(c, 0x4FEF40, 2, (n) - 1, 3))      // настоящая функция игры, которой «End level» отмечает уровень пройденным
  R32(gm + 4) = 8; size(c, "GAME.KWN"); ok("переход прямо на уровень 8 – не прохождение", mods_open, 0); END(6); size(c, "GAME.KWN"); ok("пройден один последний уровень – не прохождение", mods_open, 0);
  for (int i = 1; i < 6; i++) { size(c, "GAME.KWN"); ok("уровней ещё не хватает", mods_open, 0); END(i); } ok("слово состояния", R32(sb + 0x14), 0x7FF8); R32(gm + 0x408) = 0x24011980; size(c, "GAME.KWN"); ok("код разработчиков – не прохождение", mods_open, 0); R32(gm + 0x408) = 0;
  R32(sb + 0x300 + 0x14) = 0x7FF8; R32(sb + 0x14) = 0; size(c, "GAME.KWN"); ok("пустое место в памяти не считается", mods_open, 0); R8(sb + 0x308) = 1; ok("открывает и записанная игра; старый выбор снова действует", size(c, "GAME.KWN"), 5); ok("замок открыт", mods_open, 1); R32(0x6621F4) = y0; mods_load(); ok("признак записан", mods_open, 1); ok("закрытого нет", mods_locked(), 0);
  mods_next(0); ok("мод выключили", size(c, "GAME.KWN"), orig); snprintf(keep2_, sizeof keep2_, "%s", rt_save); ok("кампаний", mods_camps(r), 1); ok("чужого имени нет", mods_campaign("a"), 0); ok("кампания выбрана", mods_campaign("z"), 1); mods_save(); snprintf(p, sizeof p, "%s/SAVE/AOXXL.sav", rt_save); ok("место для сохранений кампании готово", !stat(p, &st) && !st.st_size, 1); { FILE* f = fopen(p, "wb"); if (f) { fputs("sav", f); fclose(f); } } mods_save(); ok("готовое сохранение не затёрто", !stat(p, &st) && st.st_size == 3, 1); remove(p);
  ok("файл кампании", size(c, "GAME.KWN"), 7); ok("новый файл кампании", size(c, "dlc.bin"), 4); mods_next(0); ok("кампания важнее обычного мода", size(c, "GAME.KWN"), 7); mods_next(0); ok("остальное из игры", size(c, "LVL000\\LVL00.KWN") > 100000, 1);
  u32 h = rt_call(c, rt_host("CreateFileA"), 7, gstr("SAVE\\DLCTEST.sav"), 0x40000000, 0, 0, 2, 0, 0); rt_call(c, rt_host("WriteFile"), 5, h, gstr("abc"), 3, 0, 0); rt_call(c, rt_host("CloseHandle"), 1, h); ok("у кампании своя папка", strcmp(keep2_, rt_save) != 0, 1);
  snprintf(p, sizeof p, "%s/SAVE/DLCTEST.sav", rt_save); ok("сохранение кампании в ней", !stat(p, &st) && st.st_size == 3, 1); remove(p); save_test(c); snprintf(p, sizeof p, "%s/SAVE", rt_save); rmdir(p); rmdir(rt_save); snprintf(p, sizeof p, "%s/SAVE/DLCTEST.sav", keep2_); ok("в обычной папке его нет", stat(p, &st) != 0, 1); strcpy(rt_save, keep2_); *mods_camp = 0; mods_reset(); ok("с кампанией код дополнения подключён", R32(0x623F38 + 80), rt_host("x_input_1")); R32(0x623F38 + 80) = 0x436360; }
// Сохранения: на каждом шаге записи «садится батарея», после запуска должен остаться целый старый или целый новый файл
static void put_(Ctx* c, const char* n, const char* a, const char* b) { u32 h = rt_call(c, rt_host("CreateFileA"), 7, gstr(n), 0x40000000, 0, 0, 2, 0, 0); rt_call(c, rt_host("WriteFile"), 5, h, gstr(a), (u32)strlen(a), 0, 0); rt_call(c, rt_host("WriteFile"), 5, h, gstr(b), (u32)strlen(b), 0, 0); rt_call(c, rt_host("CloseHandle"), 1, h); }
static int is_(const char* p, const char* w) { char b[64] = ""; FILE* f = fopen(p, "rb"); if (!f) return !w; b[fread(b, 1, 63, f)] = 0; fclose(f); return w && !strcmp(b, w); }
static void save_test(Ctx* c) {
  static const char N[] = "SAVE\\CUT.sav"; char p[400], b[410], t[410]; snprintf(p, sizeof p, "%s/SAVE/CUT.sav", rt_save); snprintf(b, sizeof b, "%s.bak", p); snprintf(t, sizeof t, "%s.tmp", p); remove(p); remove(b); remove(t);
  put_(c, N, "old-", "one"); ok("первое сохранение на месте", is_(p, "old-one"), 1); put_(c, N, "new-", "two"); ok("второе на месте", is_(p, "new-two"), 1); ok("прошлое лежит копией", is_(b, "old-one"), 1); ok("временного файла нет", is_(t, 0), 1);
  for (int k = 1; k < 5; k++) { save_cut = 0; remove(p); remove(b); remove(t); put_(c, N, "old-", "one"); save_cut = k; put_(c, N, "new-", "two"); save_cut = 0; save_fix(); LOG("обрыв на шаге %d", k); ok("сохранение целое", is_(p, k < 4 ? "old-one" : "new-two"), 1); ok("временного файла нет", is_(t, 0), 1); put_(c, N, "3", "3"); ok("и снова пишется", is_(p, "33"), 1); }
  for (int k = 1; k < 5; k += 3) { remove(p); remove(b); remove(t); { FILE* f = fopen(p, "wb"); if (f) fclose(f); } save_cut = k; put_(c, N, "new-", "two"); save_cut = 0; save_fix(); ok("обрыв самого первого", is_(p, k < 4 ? "" : "new-two"), 1); }
  remove(b); put_(c, N, "old-", "one"); put_(c, N, "new-", "two"); { FILE* f = fopen(p, "wb"); if (f) fclose(f); } save_fix(); ok("пустой файл взят из копии", is_(p, "old-one"), 1); { FILE* f = fopen(b, "wb"); if (f) fclose(f); } save_fix(); ok("пустая копия убрана", is_(b, 0) && is_(p, "old-one"), 1);
  u32 h = rt_call(c, rt_host("CreateFileA"), 7, gstr(N), 0xC0000000, 0, 0, 3, 0, 0); rt_call(c, rt_host("SetFilePointer"), 4, h, 4, 0, 0); rt_call(c, rt_host("WriteFile"), 5, h, gstr("TWO"), 3, 0, 0); ok("пока файл открыт, на карте прежний", is_(p, "old-one"), 1); rt_call(c, rt_host("CloseHandle"), 1, h); ok("правка середины не теряет начало", is_(p, "old-TWO"), 1);
  h = rt_call(c, rt_host("CreateFileA"), 7, gstr(N), 0xC0000000, 0, 0, 3, 0, 0); rt_call(c, rt_host("CloseHandle"), 1, h); ok("открыли и не писали: файл прежний", is_(p, "old-TWO"), 1); remove(p); remove(b); remove(t); }
// Встроенные моды проверяются на поддельном уровне: объекты с теми же полями, что у игры, лежат в её памяти.
static u32 ev_[2], evn_;
API(x_test_event_2) { ev_[0] = c->r[1]; ev_[1] = A(0); evn_++; return 1; }
static int f1000(u32 a) { float f; u32 v = R32(a); memcpy(&f, &v, 4); return isinf(f) ? 999999 : (int)(f * 1000); }
static void sw(const char* id, int v) { for (int i = 0; i < mod_n; i++) if (!strcmp(mod_[i].id, id)) mod_[i].on = v; }
static u32 cls(u32 k, int g, int id, u32 obj) { u32 a = R32(k + 12 * g); if (!a) a = R32(k + 12 * g) = galloc0(20 * 200); R32(a + 20 * id) = obj; R32(a + 20 * id + 4) = 1 << 17; R16(a + 20 * id + 14) = 1; return obj; }
static void own(Ctx* c) {
  int n0 = mod_n; Mod* save = malloc(sizeof mod_); memcpy(save, mod_, sizeof mod_); mod_n = 0; cheats_list(); for (int i = 0; i < mod_n; i++) ok("встроенный выключен сразу", mod_[i].on, 0); ok("названия влезли", mod_[0].id[0] == '+' && *mod_[mod_n - 1].name, 1);
  u32 y0 = R32(0x6621F4), slot = 0x623F38 + 80, s0 = R32(slot); ok("в таблице игры то, чего ждём", s0, 0x436360); cheats_hook(); ok("без включённых модов игра не тронута", R32(slot), s0);
  u32 yp = galloc0(0x100), gm = galloc0(0x100), lm = galloc0(16), k = galloc0(12 * 15), loop = galloc0(16), tm = galloc0(0x20), cs = galloc0(0x20), cb = galloc0(0x100), sv = galloc0(0x100), trio = galloc0(0x40), tv = galloc0(0x40), her = galloc0(0x100), hud = galloc0(0x40);
  R32(0x6621F4) = yp; R32(yp + 0x30) = loop; R32(yp + 0x44) = lm; R32(yp + 0x80) = cs; R32(yp + 0x8C) = gm; R32(lm + 4) = k; R32(loop + 8) = tm; R32(tm + 0x10) = 0x3f800000; R32(gm + 0x40) = cb; R32(cs) = 0x624F90;
  cls(k, 12, 100, sv); cls(k, 4, 12, trio); cls(k, 2, 132, hud); R32(trio) = tv; R32(tv + 20) = rt_host("x_test_event_2"); R32(trio + 0x34) = her; R8(trio + 0x2C) = 1; R8(trio + 0x2D) = 0; R8(cb + 0x50) = 7; R8(cb + 0x51) = 3;
  static Pad p; Pad* f0 = pad_fake; pad_fake = &p; memset(&p, 0, sizeof p); R32(gm + 4) = -1; sw("+fast", 1); sw("+potion", 1); cheats_tick(c); ok("в меню скорость обычная", f1000(tm + 0x10), 1000); ok("в меню зелье не трогаем", R32(sv + 0x9C), 0);
  R32(gm + 4) = 1; sw("+shields", 1); cheats_tick(c); ok("зелье ждёт часов уровня", R32(sv + 0x9C), 0); u32 ck = galloc0(0x40); R32(yp + 0x68) = ck; R32(sv + 0x9C) = 0x7F800000; cheats_tick(c); ok("перенесённая шкала сброшена", R32(sv + 0x9C), 0); R32(ck + 0x38) = ck; R8(cs + 0xC) = 1; cheats_tick(c); ok("и конца ролика", R32(sv + 0x9C), 0); R8(cs + 0xC) = 0; cheats_tick(c); ok("скорость", f1000(tm + 0x10), 1500); mods_open = 0; cheats_tick(c); ok("под замком мелкие моды молчат", f1000(tm + 0x10), 1000); mods_open = 1; cheats_tick(c); ok("замок сняли – снова действуют", f1000(tm + 0x10), 1500); ok("зелье", f1000(sv + 0x9C), 999999); ok("шесть щитов", R8(cb + 0x51), 6); ok("здоровье к ним", R8(cb + 0x50), 30); R8(cb + 0x51) = 5; R8(cb + 0x50) = 21; cheats_tick(c); ok("щиты только в начале уровня", R8(cb + 0x51), 5);
  sw("+health", 1); cheats_tick(c); ok("здоровье не убывает", R8(cb + 0x50), 25); R8(cb + 0x50) = 0; cheats_tick(c); ok("погибшего не оживляем", R8(cb + 0x50), 0);
  sw("+cine", 1); R8(cs + 0xC) = 1; cheats_tick(c); ok("ролик идёт обычно", f1000(tm + 0x10), 1000); p.b = 1 << 6; cheats_tick(c); ok("ролик с L", f1000(tm + 0x10), 4000); R8(cs + 0xC) = 0; p.b = 0; cheats_tick(c); ok("после ролика", f1000(tm + 0x10), 1500);
  sw("+fast", 0); cheats_tick(c); ok("скорость вернулась", f1000(tm + 0x10), 1000); R32(tm + 0x10) = 0x3f000000; cheats_tick(c); ok("выключенный мод чужое не меняет", f1000(tm + 0x10), 500); sw("+potion", 0); cheats_tick(c); ok("зелье кончилось", R32(sv + 0x9C), 0);
  p.b = 1 << 8 | PB_Y; cheats_tick(c); ok("смена героя выключена", evn_, 0); sw("+hero", 1); cheats_tick(c); ok("удержание не считается", evn_, 0); p.b = 1 << 8; cheats_tick(c); p.b |= PB_Y; cheats_tick(c); cheats_tick(c); ok("одно событие", evn_, 1); ok("оно герою номер 0", ev_[1], 0x4800); ok("получатель", ev_[0], trio);
  sw("+mark", 1); R32(her + 0x6C) = 0x41200000; R32(her + 0x70) = 0x40000000; p.b = 1 << 8 | PB_A; cheats_tick(c); R32(her + 0x6C) = 0; p.b = 1 << 8; cheats_tick(c); p.b |= PB_B; cheats_tick(c); ok("закладка вернула на место", f1000(her + 0x6C), 10000); ok("чуть выше пола", f1000(her + 0x70), 2500);
  R32(her + 0x6C) = 0; R32(gm + 4) = 2; p.b = 1 << 8; cheats_tick(c); p.b |= PB_B; cheats_tick(c); ok("на другом уровне закладки нет", f1000(her + 0x6C), 0); u32 sp = c->r[4]; ok("стек на месте", c->r[4], sp);
  u32 bon = cls(k, 4, 48, galloc0(0x20)), cam = cls(k, 1, 3, galloc0(0x100)); sw("+rain", 1); sw("+hud", 1); R8(hud + 0x28) = 3; cheats_tick(c); ok("пустой запас бонусов не мешает", bon && cam && c->r[4] == sp, 1);
  cheats_hook(); u32 h = R32(slot); ok("включён – встали в таблицу", h, rt_host("x_input_1")); u32 inp = galloc0(0x100), q = galloc0(0x20); R32(yp + 0x7C) = q; R32(q + 8) = 1; R16(q + 0x10) = 0x101; R8(inp + 0x68) = 1; c->r[1] = inp; R32(tm + 0x10) = 0x3f800000; sw("+slow", 1); rt_call(c, h, 1, 0); ok("настоящий опрос кнопок отработал, мод тоже", f1000(tm + 0x10), 750); ok("стек цел", c->r[4], sp);
  R32(0x6621F4) = y0; R32(slot) = s0; pad_fake = f0; mod_n = n0; memcpy(mod_, save, sizeof mod_); free(save); }
void mods_test(void) {
  gil_take(); Ctx* c = rt_ctx_new(); voice(c); int orig = size(c, "GAME.KWN"), r[MODS]; mods_test_make(1);
  ok("файл игры на месте", orig > 100, 1); ok("модов", mod_n, 5); ok("строк в меню", mods_rows(r), 3); ok("имя прочитано", !strcmp(mod_[0].name, "Проверочный мод"), 1); ok("без mod.txt имя – папка", !strcmp(mod_[1].name, "b"), 1);
  for (int i = 0; i < 4; i++) ok("выключен сразу", mod_[i].on, 0); ok("оригинал без модов", size(c, "GAME.KWN"), orig); ok("нового файла не видно", size(c, "LVL001\\new.bin"), -1);
  mods_next(0); ok("файл мода", size(c, "C:\\XXL\\GAME.KWN"), 5); mods_next(1); ok("нижний мод важнее", size(c, "GAME.KWN"), 6); ok("новый файл виден", size(c, "LVL001\\new.bin"), 3); mods_next(1); ok("снова первый мод", size(c, "GAME.KWN"), 5);
  ok("голоса: оригинал", mods_cur(2), -1); mods_next(2); ok("голоса: первые", size(c, "v.bin"), 1); mods_next(2); ok("голоса: вторые", size(c, "v.bin"), 2); ok("первые выключились", mod_[2].on, 0);
  mods_load(); ok("выбор сохранён", mod_[0].on * 8 + mod_[1].on * 4 + mod_[2].on * 2 + mod_[3].on, 9); mods_next(2); ok("голоса: опять оригинал", mods_cur(2), -1); ok("файла голосов нет", size(c, "v.bin"), -1);
  mods_reset(); mods_load(); ok("всё выключено", mods_cur(0) + mods_cur(1) + mods_cur(2), -3); ok("оригинал вернулся", size(c, "GAME.KWN"), orig);
  // игра на каждую подгрузку участка заводит поток: память и место в таблице должны возвращаться (так кончалась память после 400 подгрузок)
#if defined __3DS__ && !defined WALK
  { u32 bad = 0; for (u32 a = 0; a < 0x4000; a += 4) bad |= R32(a); ok("пустой указатель читается как нули", !bad, 1); void plat_null(void); R32(0x34) = 5; plat_null(); ok("запись через пустой указатель стирается", R32(0x34), 0); }
#endif
  { u32 use = 0, h0 = 0, h1 = 0; for (int i = 0; i < 40; i++) { u32 h = rt_call(c, rt_host("CreateThread"), 6, 0, 0x10000, rt_host("Sleep"), 1, 0, 0); if (i % 2) rt_call(c, rt_host("CloseHandle"), 1, h), rt_call(c, rt_host("Sleep"), 1, 30); else rt_call(c, rt_host("WaitForSingleObject"), 2, h, 2000), rt_call(c, rt_host("CloseHandle"), 1, h); if (i == 3) use = mem_used, h0 = h; h1 = h; } ok("40 потоков: память вернулась", (int)(mem_used - use), 0); ok("номера не копятся", h1 > h0, 0); }
  dlc(c, orig); int was = mods_open; mods_open = 1; own(c); mods_open = was; void dlc_test(Ctx*, void (*)(const char*, int, int)); dlc_test(c, ok); mods_test_make(0); struct stat st; ok("за собой убрано", stat(root_, &st) != 0, 1); LOG("моды: проверок %d, ошибок %d", all_, bad_); gil_give(); }
