// Медленные места игры, написанные заново обычным C. 1. Сгибание моделей по костям (RpSkin без видеочипа), 4 функции. Переведённый код гоняет каждое дробное число через память,
// и на толпе врагов это занимало до 40% кадра. Порядок действий как в игре, числа совпадают. n3ds.py подменяет ими f_ОБЪЕКТ; исходные остаются под именем x_ОБЪЕКТ
// и сверяются на ходу в сборке CC_EXTRA=-DSKINTEST
#ifdef __3DS__
#include "rt.h"
#include "gfx.h"
#include <string.h>
#define ONE 0x3f800000
typedef const float* F;
#define A(n) R32(c->r[4] + 4 * (n))
#define P(n) (A(n) ? M + A(n) : 0)
static inline __attribute__((always_inline)) void pt(F m, F s, float* o) { float x = s[0], y = s[1], z = s[2], a = x * m[0] + z * m[2] + y * m[1] + m[3], b = x * m[4] + z * m[6] + y * m[5] + m[7], d = y * m[9] + x * m[8] + z * m[10] + m[11]; o[0] = a; o[1] = b; o[2] = d; }
static inline __attribute__((always_inline)) void nr(F m, F s, float* o) { float x = s[0], y = s[1], z = s[2], a = y * m[1] + x * m[0] + z * m[2], b = z * m[6] + y * m[5] + x * m[4], d = y * m[9] + x * m[8] + z * m[10]; o[0] = a; o[1] = b; o[2] = d; }
#define RET() do { c->r[0] = c->r[1] = c->r[2] = 0; c->r[4] += 4; } while (0)
#ifdef SKINTEST
#include <stdio.h>
static float big_; static unsigned n_, bad_;
static void test(Ctx* c, void (*nat)(Ctx*), void (*old)(Ctx*), int dst, int dn, int st) {      // обе функции по очереди, выход сравнивается
  extern void plat_log(const char*, ...); u8* const M = c->mem; static float a[2][4096][3]; u32 r[8], n = A(1), s = A(st); memcpy(r, c->r, 32); u32 g[10]; memcpy(g, M + r[4], 40); u8 *d = P(dst), *e = P(dn); if (n > 4096) n = 4096;
  old(c); for (u32 i = 0; i < n; i++) { memcpy(a[0][i], d + i * s, 12); if (e) memcpy(a[1][i], e + i * s, 12); }
  u32 sp = c->r[4]; memcpy(c->r, r, 32); memcpy(M + r[4], g, 40); nat(c);      // старая портит аргументы на стеке
  if (c->r[4] != sp || c->r[3] != r[3] || c->r[5] != r[5] || c->r[6] != r[6] || c->r[7] != r[7]) bad_++;
  for (int k = 0; k < (e ? 2 : 1); k++) for (u32 i = 0; i < n; i++) { float* q = (float*)((k ? e : d) + i * s); for (int j = 0; j < 3; j++) { float w = q[j] - a[k][i][j]; if (w < 0) w = -w; if (!(w <= big_)) big_ = w; if (w > 1e-3f) bad_++; } }
  if (!(++n_ % 1000)) plat_log("сверка сгибания: вызовов %u, наибольшая разница %g, плохих %u", n_, big_, bad_); }
#define SKIN(f, dst, dn, st) void x_##f(Ctx*); static void n_##f(Ctx*); __attribute__((used)) void s_##f(Ctx* c) { test(c, n_##f, x_##f, dst, dn, st); } static void n_##f(Ctx* c)
#else
#ifdef PROF
u32 skin_n, skin_v;                                       // моделей и точек с прошлого замера
#define SKIN(f, dst, dn, st) static void n_##f(Ctx*); __attribute__((used)) void s_##f(Ctx* c) { u8* const M = c->mem; skin_n++; skin_v += A(1); n_##f(c); } static void n_##f(Ctx* c)
#else
#define SKIN(f, dst, dn, st) __attribute__((used)) void s_##f(Ctx* c)
#endif
#endif
// Переходник сохраняет все регистры: компилятор видел прежнюю функцию рядом с вызывающей и мог рассчитывать, что часть из них она не трогает
#define JUMP(f) __attribute__((naked)) void f(Ctx* c) { __asm__("push {r0-r3, r12, lr}\n vpush {d0-d7}\n bl s_" #f "\n vpop {d0-d7}\n pop {r0-r3, r12, pc}"); }
// (сколько, номера костей, матрицы, куда, откуда, нормали куда, нормали откуда, шаг) – у точки одна кость
SKIN(f_00560bc0, 4, 6, 8) {
  u8* const M = c->mem; u32 n = A(1), t = A(8); const u32* id = (const u32*)P(2); const u8 *m = P(3), *d = P(4), *e = P(6); F s = (F)P(5), sn = (F)P(7);
  do { __builtin_prefetch(s + 16); F b = (F)(m + ((*id++ & 255) << 6)); pt(b, s, (float*)d); s += 3; d += t; if (e) { nr(b, sn, (float*)e); sn += 3; e += t; } } while (--n); RET(); }
// (сколько, матрица, куда, откуда, нормали куда, нормали откуда, шаг) – вся модель на одной кости
SKIN(f_00560cb0, 3, 5, 7) {
  u8* const M = c->mem; u32 n = A(1), t = A(7); F b = (F)P(2), s = (F)P(4), sn = (F)P(6); const u8 *d = P(3), *e = P(5);
  do { __builtin_prefetch(s + 16); pt(b, s, (float*)d); s += 3; d += t; if (e) { nr(b, sn, (float*)e); sn += 3; e += t; } } while (--n); RET(); }
// (сколько, веса, номера, матрицы, куда, откуда, нормали куда, нормали откуда, шаг) – до двух и до четырёх костей
static inline __attribute__((always_inline)) void mix(Ctx* c, int four) {
  u8* const M = c->mem; s32 n = A(1); u32 t = A(9); F w = (F)P(2), s = (F)P(6), sn = (F)P(8); const u32* id = (const u32*)P(3); const u8 *m = P(4), *d = P(5), *e = P(7);
  for (; n > 0; n--, w += 4, s += 3, d += t) { u32 k = *id++; const s32* wi = (const s32*)w; float a[3], b[3], *o = (float*)d, *q = (float*)e; F m0 = (F)(m + ((k & 255) << 6)); __builtin_prefetch(s + 16); pt(m0, s, a);
    if (wi[0] >= ONE) { o[0] = a[0]; o[1] = a[1]; o[2] = a[2]; if (e) { nr(m0, sn, q); sn += 3; e += t; } continue; }
    F m1 = (F)(m + ((k >> 8 & 255) << 6)); int l = !four || wi[2] <= 0 ? 2 : wi[3] <= 0 ? 3 : 4; F m2 = (F)(m + ((k >> 16 & 255) << 6)), m3 = (F)(m + (k >> 24 << 6)); float w0 = w[0], w1 = w[1], x, y, z;
    pt(m1, s, b); x = b[0] * w1 + a[0] * w0; y = b[1] * w1 + a[1] * w0; z = b[2] * w1 + a[2] * w0;
    if (l > 2) { pt(m2, s, b); x += b[0] * w[2]; y += b[1] * w[2]; z += b[2] * w[2]; if (l > 3) { pt(m3, s, b); x += b[0] * w[3]; y += b[1] * w[3]; z += b[2] * w[3]; } }
    o[0] = x; o[1] = y; o[2] = z; if (!e) continue;
    nr(m0, sn, a); nr(m1, sn, b); x = b[0] * w1 + a[0] * w0; y = b[1] * w1 + a[1] * w0; z = b[2] * w1 + a[2] * w0;
    if (l > 2) { nr(m2, sn, b); x += b[0] * w[2]; y += b[1] * w[2]; z += b[2] * w[2]; if (l > 3) { nr(m3, sn, b); x += b[0] * w[3]; y += b[1] * w[3]; z += b[2] * w[3]; } }
    q[0] = x; q[1] = y; q[2] = z; sn += 3; e += t; }
  RET(); }
SKIN(f_00560d90, 5, 7, 9) { mix(c, 0); }
SKIN(f_00560720, 5, 7, 9) { mix(c, 1); }
#ifndef NOT_XXL1      // у других игр на этом движке земля и соседи устроены иначе
// 2. На каком треугольнике земли стоит точка (this: +4 точки, +8 тройки номеров, +26 сколько; 444c00 – неподвижная земля, аргументы: пределы высоты, ответ, точка; 446360 – подвижная, аргументы: ответ, точка, предел, у неё матрица в +34.
// Игра перебирает все треугольники участка для каждого врага. Здесь быстрый просмотр с запасом находит первый возможный, и с него продолжает сама игра: ответ тот же
void x_f_00446360(Ctx*); void x_f_00444c00(Ctx*);
#ifdef PROF
u32 land_n, land_t;
#endif
static int land(Ctx* c, u32 o, float px, float pz) {
  u8* const M = c->mem; const u8* v = M + R32(o + 4); const u16* k = (const u16*)(M + R32(o + 8)); int n = R16(o + 0x26);
  for (int i = 0; i < n; i++, k += 3) { F a = (F)(v + k[0] * 12), b = (F)(v + k[1] * 12); float ax = a[0], az = a[2], dx = b[0] - ax, dz = b[2] - az, s = (pz - az) * dx, t = (px - ax) * dz;
#define OUT(s, t, dx, dz) (s - t > .02f * (__builtin_fabsf(dx) + __builtin_fabsf(dz)) + 1e-4f * (__builtin_fabsf(s) + __builtin_fabsf(t)))
    if (OUT(s, t, dx, dz)) continue; F e = (F)(v + k[2] * 12); float ex = e[0], ez = e[2], bx = b[0], bz = b[2]; dx = ex - bx; dz = ez - bz; s = (pz - bz) * dx; t = (px - bx) * dz; if (OUT(s, t, dx, dz)) continue;
    dx = ax - ex; dz = az - ez; s = (pz - ez) * dx; t = (px - ex) * dz; if (OUT(s, t, dx, dz)) continue; return i; }
  return -1; }
static void find(Ctx* c, void (*old)(Ctx*), int moves) {
  u8* const M = c->mem; u32 o = c->r[1], n = R16(o + 0x26), k = R32(o + 8); F q = (F)(M + A(moves ? 2 : 3)); int i = 0;
  if (!moves) i = land(c, o, q[0], q[2]); else if (R32(o + 0x34)) { F m = (F)(M + R32(o + 0x34)); i = land(c, o, q[0] * m[0] + q[1] * m[4] + q[2] * m[8] + m[12], q[0] * m[2] + q[1] * m[6] + q[2] * m[10] + m[14]); }
#ifdef PROF
  land_n++; land_t += n;
#endif
#ifdef SKINTEST
  { extern void plat_log(const char*, ...); static u32 z, y, w; u32 r[8], g[4]; memcpy(r, c->r, 32); memcpy(g, M + r[4], 16); old(c); int al = c->r[0] & 255; u32 hit = al ? (R32(R32(r[4] + (moves ? 4 : 8)) + 4) - k) / 6 : 0; z++; y += al; if (al && (i < 0 || (u32)i > hit)) w++; if (z % 2000 == 0) plat_log("сверка земли: вызовов %u, найдено %u, пропущено %u", z, y, w);
    memcpy(c->r, r, 32); memcpy(M + r[4], g, 16); }
#endif
  if (i < 0) { c->r[0] = 0; c->r[4] += 16; return; }
  R32(o + 8) = k + 6 * i; R16(o + 0x26) = n - i; old(c); R32(o + 8) = k; R16(o + 0x26) = n; }
__attribute__((used)) void s_f_00446360(Ctx* c) { find(c, x_f_00446360, 1); }
__attribute__((used)) void s_f_00444c00(Ctx* c) { find(c, x_f_00444c00, 0); }
#endif
// 5. Умножение матриц RenderWare 6212a0 (куда, a, b; регистры не меняет; его игра ставит сама в 592632, 58e850 – запасной и не вызывается) и перебор тел рядом: 449520 – на чём стоит точка (участок, кто, ответ, точка), 4499f0 – кто задевает шар. Виртуальные вызовы те же и в том же порядке
void x_f_006212a0(Ctx*); u32 rt_call(Ctx*, u32 va, int n, ...);
#define FL(a) (*(const float*)(M + (a)))
static void mul(Ctx* c) {
  u8* const M = c->mem; float* o = (float*)(M + A(1)); F a = (F)(M + A(2)), b = (F)(M + A(3));
  for (int i = 0; i < 4; i++, a += 4, o += 4) { float x = a[0], y = a[1], z = a[2], p = x * b[0] + y * b[4] + z * b[8], q = x * b[1] + y * b[5] + z * b[9], s = x * b[2] + y * b[6] + z * b[10]; if (i == 3) p += b[12], q += b[13], s += b[14]; o[0] = p; o[1] = q; o[2] = s; }
  c->r[4] += 4; }
#ifndef NOT_XXL1
void x_f_00449520(Ctx*); void x_f_004499f0(Ctx*);
static u32 under(Ctx* c, u32 cell, u32 who, u32 res, u32 pt) {
  u8* const M = c->mem; int all = R8(who + 8); float x = FL(pt), y = FL(pt + 4), z = FL(pt + 8), h = FL(who + 4);
  for (; cell; cell = R32(cell + 4)) {
    if (!(x >= FL(cell + 0x14) && x <= FL(cell + 8) && z >= FL(cell + 0x1C) && z <= FL(cell + 0x10) && FL(cell + 0x18) - h <= y)) continue;
    u32 a = R32(cell + 0x24); for (u32 n = R16(cell + 0x34); n; n--, a += 4) { u32 b = R32(a), k = R8(b + 0x2C); if (!all && k & 8) continue;
      if (!(x >= FL(b + 0x18) && x <= FL(b + 0xC) && z >= FL(b + 0x20) && z <= FL(b + 0x14) && FL(b + 0x1C) - h <= y) || !(k & 1)) continue;
      if (b == R32(res)) { c->r[1] = b; if (rt_call(c, R32(R32(b) + 0x40), 3, who, res, pt) & 255) return 1; }
      c->r[1] = b; if (rt_call(c, R32(R32(b) + 0x44), 3, who, res, pt) & 255) return 1; x = FL(pt); y = FL(pt + 4); z = FL(pt + 8); h = FL(who + 4); } }
  return 0; }
static void n_449520(Ctx* c) { u8* const M = c->mem; u32 v = under(c, A(1), A(2), A(3), A(4)); c->r[0] = v; c->r[4] += 20; }
static void n_4499f0(Ctx* c) {
  u8* const M = c->mem; u32 o = c->r[1], sp = c->r[4], L = sp - 0x2C, who = A(1), rad = A(2), a4 = A(4); float R = FL(sp + 8), U = FL(sp + 12); c->r[4] = L;
#define CALL1(self, ...) (c->r[1] = (self), rt_call(c, __VA_ARGS__))
  CALL1(L + 0x14, 0x47A880, 0); u32 st = R16(o + 0x10); if (st < 0xFFFE) R16(o + 0x10) = st + 1; else { R16(o + 0x10) = 1; CALL1(o, 0x448430, 0); } R8(o + 0x18) = 0; st = R16(o + 0x10);
  float lo[3]; for (int i = 0; i < 3; i++) { CALL1(who, 0x4499B0, 2, i, L + 0x14 + 4 * i); lo[i] = c->x[--c->t]; }
  float* q = (float*)(M + L + 0x14); q[0] += R; q[1] += U; q[2] += R; q[3] = lo[0] - R; q[4] = lo[1]; q[5] = lo[2] - R; float x1 = q[0], y1 = q[1], z1 = q[2], x0 = q[3], z0 = q[5];
  u32 g = R32(R32(0x6621F4) + 0x90), T = R32(g + 4), cur = 0;
  for (;;) { if (!cur) { u32 i = R32(g + 0x24); cur = i && R8(R32(T + 4 * i) + 6) & 1 ? R32(T + 4 * i) : R32(T); } else if (!R16(cur + 4)) break; else cur = R32(T);
    if (!cur) break; if (!(x1 > FL(cur + 0x24) && x0 < FL(cur + 0x18) && z1 > FL(cur + 0x2C) && z0 < FL(cur + 0x20) && y1 > FL(cur + 0x28))) continue;
    for (u32 cell = R32(cur + 0x30); cell; cell = R32(cell + 4)) { if (!(x1 > FL(cell + 0x14) && x0 < FL(cell + 8) && z1 > FL(cell + 0x1C) && z0 < FL(cell + 0x10) && y1 > FL(cell + 0x18))) continue;
      u32 a = R32(cell + 0x24); for (u32 n = R16(cell + 0x34); n; n--, a += 4) { u32 b = R32(a); if (R16(b + 0x28) == st) continue;
        if (!(x1 >= FL(b + 0x18) && x0 <= FL(b + 0xC) && z1 >= FL(b + 0x20) && z0 <= FL(b + 0x14) && FL(b + 0x30) + FL(b + 0x1C) <= y1) || !(R8(b + 0x2C) & 1)) continue;
        if (R8(o + 0x18) >= 0x28) goto end; R16(b + 0x28) = st; CALL1(b, R32(R32(b) + 0x48), 6, R32(o + 0x14), o + 0x18, who, L + 0x14, rad, a4); } } }
end: c->r[4] = sp + 20; }
#endif
#ifdef SKINTEST
extern void plat_log(const char*, ...);
__attribute__((used)) void s_f_006212a0(Ctx* c) { static u32 n, bad; static float big; u8* const M = c->mem; u32 r[8]; memcpy(r, c->r, 32); float w[16], *o = (float*)(M + A(1)); x_f_006212a0(c); memcpy(w, o, 64); u32 sp = c->r[4]; memcpy(c->r, r, 32); mul(c); if (sp != c->r[4] || memcmp(r, c->r, 16) || memcmp(r + 5, c->r + 5, 12)) bad++;
  for (int i = 0; i < 16; i++) if (i % 4 < 3) { float d = __builtin_fabsf(w[i] - o[i]), m = __builtin_fabsf(w[i]); if (m > 1) d /= m; if (d > big) big = d; if (!(d < 1e-3f)) bad++; } if (++n % 100000 == 0) plat_log("сверка матриц: вызовов %u, наибольшая разница %g, плохих %u", n, big, bad); }
#ifndef NOT_XXL1
__attribute__((used)) void s_f_00449520(Ctx* c) { static u32 n, hit, bad; u8* const M = c->mem; u32 r[8], g[5], res = A(3); u8 s[64], w[64]; memcpy(r, c->r, 32); memcpy(g, M + r[4], 20); memcpy(s, M + res, 48); x_f_00449520(c); u32 v = c->r[0] & 255, e[8]; memcpy(e, c->r, 32); memcpy(w, M + res, 48); memcpy(c->r, r, 32); memcpy(M + r[4], g, 20); memcpy(M + res, s, 48); n_449520(c);
  hit += v; if ((c->r[0] & 255) != v || memcmp(w, M + res, 48) || c->r[4] != e[4] || c->r[3] != e[3] || c->r[5] != e[5] || c->r[6] != e[6] || c->r[7] != e[7]) bad++; if (++n % 2000 == 0) plat_log("сверка опоры: вызовов %u, да %u, плохих %u", n, hit, bad); }
__attribute__((used)) void s_f_004499f0(Ctx* c) { static u32 n, sum, bad; u8* const M = c->mem; static u8 w[1024]; u32 r[8], g[5], o = c->r[1], buf = R32(o + 0x14); s32 t = c->t; memcpy(r, c->r, 32); memcpy(g, M + r[4], 20); x_f_004499f0(c); u32 k = R8(o + 0x18), e[8]; memcpy(e, c->r, 32); memcpy(w, M + buf, 1024); memcpy(c->r, r, 32); memcpy(M + r[4], g, 20); n_4499f0(c);
  sum += k; if (R8(o + 0x18) != k || memcmp(w, M + buf, 1024) || c->t != t || c->r[4] != e[4] || c->r[3] != e[3] || c->r[5] != e[5] || c->r[6] != e[6] || c->r[7] != e[7]) bad++; if (++n % 2000 == 0) plat_log("сверка соседей: вызовов %u, найдено %u, плохих %u", n, sum, bad); }
#endif
#else
__attribute__((used)) void s_f_006212a0(Ctx* c) { mul(c); }
#endif
JUMP(f_006212a0)
#ifndef NOT_XXL1
#ifndef SKINTEST
__attribute__((used)) void s_f_00449520(Ctx* c) { n_449520(c); }
__attribute__((used)) void s_f_004499f0(Ctx* c) { n_4499f0(c); }
#endif
JUMP(f_00449520) JUMP(f_004499f0)
// 3. Толпа (только бережливый режим): шар модели против краёв кадра (камера, шар) -> 0 не виден. Мод ставит на виду сотни врагов, поэтому дальним отвечаем «не виден»:
// предел расстояния подбирается сам, чтобы на экране было около CROWD фигур; пока он подстраивается (камера повернулась к толпе), лишние в этом кадре просто не рисуются. Дальше всё делает игра – невидимых врагов она и так не рисует
#ifndef CROWD
#define CROWD 24
#endif
void x_f_0058fe70(Ctx*); extern int gfx_lean; u32 crowd_cut, crowd_pose, crowd_ai; static u32 eye_; static float dist_, far = 1e9f; static u8 hid_;
__attribute__((used)) void s_f_0058fe70(Ctx* c) {
  u8* const M = c->mem; u32 from = R32(c->r[4]), cam = A(1), s = A(2); x_f_0058fe70(c); if (!gfx_lean || (from != 0x41d2c0 && from != 0x41e080)) return;
  static float top; static u32 frame, seen; hid_ = !c->r[0]; eye_ = R32(cam + 4) + 0x80; if (d3.frame != frame) { frame = d3.frame; if (seen > CROWD) { if (far > top) far = top; far *= seen > CROWD * 5 / 4 ? .6f : .8f; if (far < 16) far = 16; } else if (seen < CROWD * 3 / 4 && far < 1e9f) far *= 1.1f; seen = 0; top = 0; }
  F p = (F)(M + R32(cam + 4) + 0x80), q = (F)(M + s); float x = q[0] - p[0], y = q[1] - p[1], z = q[2] - p[2], d = x * x + y * y + z * z; dist_ = d; if (hid_) return; if (d > top) top = d; if (d > far || (seen >= CROWD * 3 / 2 && d > 64)) { c->r[0] = 0; hid_ = 1; crowd_cut++; return; } seen++; }
// Позу невидимой фигуры вдали считаем раз в 16 кадров: игра сама догоняет время анимации, потому что хранит его отдельно от позы. Смена анимации идёт сразу.
// Новое (в прошлом кадре его не было) пропускать нельзя: у него ещё не выставлены поза и ход.
// Врагов бывает больше тысячи (Cesar's Challenge, участок 3 – 1175), поэтому таблица с запасом и поиском соседнего места: в тесной две трети врагов каждый кадр казались новыми
static struct Seen { u32 a, f; float t; } seen_[8192];
static struct Seen* old(u32 a) {
  u32 i = a * 2654435761u >> 19, n; struct Seen* s = 0; for (n = 0; n < 16; n++) { struct Seen* e = &seen_[(i + n) & 8191]; if (e->a == a) { s = e; break; } if (!s && d3.frame - e->f > 1) s = e; }
  if (!s) return 0; int ok = s->a == a && d3.frame - s->f <= 1; if (!ok) { s->a = a; s->t = 0; } s->f = d3.frame; return ok ? s : 0; }
static float near_ = 200;
void x_f_0041da70(Ctx*);
__attribute__((used)) void s_f_0041da70(Ctx* c) {
  u8* const M = c->mem; u32 o = c->r[1], from = R32(c->r[4]); int h = hid_; hid_ = 0;
  if (gfx_lean && h && from == 0x41d311 && old(o) && dist_ > (near_ < 144 ? near_ : 144) && R32(o + 0x38) == R32(o + 0x3C) && !(R16(o + 0x10) & 0x180) && ((d3.frame + (o >> 5)) & 15)) { crowd_pose++; c->r[4] += 12; return; } x_f_0041da70(c); }
// Ход дальнего врага – раз в 3 кадра, а скрытого пределом толпы – раз в 6 (если врагов больше сотни – ещё реже, до 24: за кадр ходит около 30 дальних), зато за пропущенное время сразу (но не больше четверти секунды, чтобы не проскочил стену). Рядом с камерой, то есть в драке, каждый кадр; если рядом больше CROWD врагов, круг сужается.
void x_f_004ca2f0(Ctx*);
__attribute__((used)) void s_f_004ca2f0(Ctx* c) {
  u8* const M = c->mem; u32 e = R32(c->r[1] + 0x10), t = A(1); if (!gfx_lean || !eye_) { x_f_004ca2f0(c); return; }
  F p = (F)(M + eye_), q = (F)(M + e + 0x2C); float x = q[0] - p[0], y = q[1] - p[1], z = q[2] - p[2], d = x * x + y * y + z * z; u32 k; static u32 fr, full, all, slow = 3; if (d3.frame != fr) { fr = d3.frame; slow = all / 30; if (slow < 3) slow = 3; if (slow > 24) slow = 24; all = 0; if (full > CROWD) { near_ *= .85f; if (near_ < 6) near_ = 6; } else if (full < CROWD * 3 / 4 && near_ < 200) near_ *= 1.1f; full = 0; }
  all++; if (d < near_) k = 1, full++; else k = d > 900 || d > far * 1.3f ? slow < 6 ? 6 : slow : slow; struct Seen* s = old(e); float *dt = (float*)(M + t + 0xC), was = *dt;
  if (s && k > 1 && R8(e + 0x21) != 0xFF && !(R8(e + 0x24) & 0x10) && (d3.frame + (e >> 6)) % k) { s->t += was; crowd_ai++; c->r[4] += 8; return; }
  if (s) { float n = was + s->t; s->t = 0; if (n > .25f) n = was > .25f ? was : .25f; *dt = n; } x_f_004ca2f0(c); *dt = was; }
JUMP(f_0041da70) JUMP(f_004ca2f0) JUMP(f_0058fe70) JUMP(f_00444c00) JUMP(f_00446360)
#else
#ifdef PROF
u32 land_n, land_t, crowd_cut, crowd_pose, crowd_ai;
#endif
// 6. Список тел, которые расталкивают друг друга: 50 мест (+0C), а игра границу не проверяет – 51-е тело затирает счётчик (+D4). То же, что __wrap_f_004600a0 в plat_3ds.c для первой части
#ifdef KAL_OLYMPIC
#define PUSH 0xC, 0x7636E4      // толчок в записи тела и нулевой вектор игры
#else
#define PUSH 8, 0x64FDC8
#endif
void x_f_004600a0(Ctx*); static void nopush(u8* M, u32 b, u32 at, u32 zero) { memcpy(M + b + at, M + zero, 12); R32(b + at + 12) = 0; }
__attribute__((used)) void s_f_004600a0(Ctx* c) { u8* const M = c->mem; if (R32(c->r[1] + 0xD4) < 50) { x_f_004600a0(c); return; } LOG1("в списке столкновений уже 50 тел, лишние не расталкиваются"); nopush(M, A(1), PUSH); c->r[4] += 8; }
JUMP(f_004600a0)
#endif
// 4. Ошибка самой игры: перевод частиц из действующих (+30, +34) в ждущие. Если запас ждущих (+3C) пуст, действующая запись попадает ещё и в список свободных (+2C),
// позже встаёт в список второй раз, он замыкается сам на себя, и игра висит в 470a70. Места нет – пусть остаётся действующей
void x_f_00471160(Ctx*);
__attribute__((used)) void s_f_00471160(Ctx* c) { u8* const M = c->mem; if (!R32(c->r[1] + 0x3C)) { LOG1("частиц больше, чем рассчитано в игре: лишние не откладываются"); c->r[4] += 12; return; } x_f_00471160(c); }
JUMP(f_00471160) JUMP(f_00560bc0) JUMP(f_00560cb0) JUMP(f_00560d90) JUMP(f_00560720)
#endif
