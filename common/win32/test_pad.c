// Проверка геймпада: его ищет и читает собственный код XXL (класс геймпада, таблица 623dc0), запуск игры не нужен.
#include "rt.h"
static int bad_, all_;
static void ok(const char* n, int got, int want) { all_++; int e = got != want; bad_ += e; LOG("%s %s: %d, надо %d", e ? "ОШИБКА" : "верно", n, got, want); }
static u32 meth(Ctx* c, u32 o, u32 a, int n) { c->r[1] = o; static u32 wnd; if (!wnd) { wnd = galloc0(64); R32(wnd) = 0x10001; } return n == 5 ? rt_call(c, a, 5, wnd, 0, 0, 0, 0) : rt_call(c, a, 1, wnd); }
static const char* const N[24] = {"вверх", "вниз", "влево", "вправо", "правый вверх", "правый вниз", "правый влево", "правый вправо", "кнопка 0", "кнопка 1", "кнопка 2", "кнопка 3", "кнопка 4", "кнопка 5", "кнопка 6", "кнопка 7", "кнопка 8", "кнопка 9", "кнопка 10", "кнопка 11", "крестовина вверх", "крестовина вниз", "крестовина влево", "крестовина вправо"};
static void state(Ctx* c, u32 o, Pad p, const char* what, u32 on, int val) {      // on – биты ячеек, где ждём val, в остальных ноль
  pad_fake = &p; meth(c, o, 0x432c40, 1); int wrong = -1; for (int i = 0; i < 24; i++) { int w = on >> i & 1 ? (i < 8 ? val : 255) : 0; if (R8(o + 6 + i) != w) { wrong = i; LOG("  %s: %u вместо %d", N[i], R8(o + 6 + i), w); } } ok(what, wrong, -1); }
void pad_test(void) {
  gil_take(); Ctx* c = rt_ctx_new(); u32 o = galloc0(256); R32(o) = 0x623dc0; Pad z = {0, 0, 0, 0, -1, 0}, p; pad_fake = &z;
  meth(c, o, 0x4327a0, 1); ok("игра подключила геймпад", meth(c, o, 0x432930, 5), 1); ok("устройство создано", R32(o + 0xbc) != 0, 1); ok("устройство готово", R8(o + 4), 1);
  state(c, o, z, "ничего не нажато", 0, 0); p = z; p.y = -1000; state(c, o, p, "стик вверх", 1, 255); p.y = 1000; state(c, o, p, "стик вниз", 2, 255); p = z; p.x = -1000; state(c, o, p, "стик влево", 4, 255); p.x = 500; state(c, o, p, "стик вправо наполовину", 8, 127);
  p = z; p.ry = -1000; state(c, o, p, "правый стик вверх", 1 << 4, 255); p = z; p.rx = 1000; state(c, o, p, "правый стик вправо", 1 << 7, 255);
  for (int i = 0; i < 12; i++) { p = z; p.b = 1u << i; state(c, o, p, N[8 + i], 1u << (8 + i), 0); }
  static const struct { int a; u32 s; } P[8] = {{0, 1}, {4500, 9}, {9000, 8}, {13500, 10}, {18000, 2}, {22500, 6}, {27000, 4}, {31500, 5}}; for (int i = 0; i < 8; i++) { char b[64]; snprintf(b, 64, "крестовина %d градусов", P[i].a / 100); p = z; p.pov = P[i].a; state(c, o, p, b, P[i].s << 20, 0); }
  pad_fake = 0; Pad live; if (plat_pad(&live)) { c->r[1] = o; meth(c, o, 0x432c40, 1); int s = 0; for (int i = 0; i < 24; i++) s += R8(o + 6 + i); ok("настоящие кнопки в покое", s, 0); }
  static u8 k[256]; key_fake = k; u32 m = galloc0(32), pk = rt_host("PeekMessageA"); static const u32 T[4][3] = {{0x1C, 13, 0x1C0001}, {0xC8, 38, 0x1480001}, {0x1E, 'A', 0x1E0001}, {0x39, 32, 0x390001}};
  for (int i = 0; i < 4; i++) { k[T[i][0]] = 0x80; int got = rt_call(c, pk, 5, m, 0, 0, 0, 1); ok("клавиша нажата", got && R32(m + 4) == 0x100 && R32(m + 8) == T[i][1] && R32(m + 12) == T[i][2], 1); ok("повторного сообщения нет", rt_call(c, pk, 5, m, 0, 0, 0, 1), 0); k[T[i][0]] = 0; got = rt_call(c, pk, 5, m, 0, 0, 0, 1); ok("клавиша отпущена", got && R32(m + 4) == 0x101 && R32(m + 8) == T[i][1], 1); }
  key_fake = 0; LOG("управление: проверок %d, ошибок %d", all_, bad_); gil_give(); }
