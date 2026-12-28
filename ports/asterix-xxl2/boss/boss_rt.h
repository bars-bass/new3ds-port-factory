// Среда для кода боссов, переведённого из программы PS2 (MIPS R5900): регистры – в R_, память игры – M.
#pragma once
#include "rt.h"
#include <stdarg.h>
enum { zero, at, v0, v1, a0, a1, a2, a3, t0, t1, t2, t3, t4, t5, t6, t7, s0, s1, s2, s3, s4, s5, s6, s7, t8, t9, k0, k1, gp, sp, fp, ra };
typedef union { float f; u32 u; } Fr;
static struct { u64 g[32], h[32]; Fr f[32]; float ac; u64 hi, lo, hi1, lo1; int c; } R_;
static Ctx* cx; static u32 DB, VT[5];                    // данные PS2 в памяти игры, таблицы функций пяти классов
#define G(r) R_.g[r]
#define F(i) R_.f[i].f
#define FI(i) R_.f[i].u
#define SFI(i, v) (R_.f[i].u = (v))
#define X(e) ((u64)(s64)(s32)(e))
#define c_ac R_.ac
#define c_c R_.c
#define c_hi R_.hi
#define c_lo R_.lo
#define c_hi1 R_.hi1
#define c_lo1 R_.lo1
static inline float rf_(u32 a) { Fr x; x.u = R32(a); return x.f; }
static inline void wf_(u32 a, float v) { Fr x; x.f = v; R32(a) = x.u; }
#define RF(a) rf_(a)
#define WF(a, v) wf_(a, v)
static inline u64 rd_(u32 a) { return R32(a) | (u64)R32(a + 4) << 32; }
static inline void wd_(u32 a, u64 v) { R32(a) = (u32)v; R32(a + 4) = (u32)(v >> 32); }
#define RD(a) rd_(a)
#define WD(a, v) wd_(a, v)
#define LQ(r, a) do { u32 a_ = (a) & ~15u; R_.g[r] = rd_(a_); R_.h[r] = rd_(a_ + 8); } while (0)
#define SQ(r, a) do { u32 a_ = (a) & ~15u; wd_(a_, R_.g[r]); wd_(a_ + 8, R_.h[r]); } while (0)
static inline float fdiv_(float a, float b) { if (b == 0) { Fr x, y; x.f = a; y.f = b; x.u = ((x.u ^ y.u) & 0x80000000u) | 0x7f7fffff; return x.f; } return a / b; }   // у PS2 нет бесконечности
#define FDIV(a, b) fdiv_(a, b)
#define FSQ(a) sqrtf(fabsf(a))
static inline u32 ftoi_(float v) { return v >= 2147483647.0f ? 0x7fffffffu : v <= -2147483648.0f ? 0x80000000u : (u32)(s32)v; }
#define FTOI(v) ftoi_(v)
#define BRK() rt_die(cx, "босс: останов в коде PS2")
#define BADJ(p, t) do { LOG("босс: переход %x -> %x", p, t); rt_die(cx, "босс: переход вне таблицы"); } while (0)
static void pc_(u32 va, int al, u32 n, const u32* a) {    // вызвать функцию программы ПК: this – a0, доводы – в стек
#ifdef KAL_TOUR
  extern u32 boss_dead_; static u32 w[200], wn; if (boss_dead_ && wn < 200) { u32 i = 0; while (i < wn && w[i] != va) i++; if (i == wn) { w[wn++] = va; LOG("после победы: %x(%x; %x %x)", va, (u32)G(a0), n ? a[0] : 0, n > 1 ? a[1] : 0); } }
#endif
  Ctx* c = cx; u32 s = c->r[4], k[4] = {c->r[3], c->r[5], c->r[6], c->r[7]}; s32 t = c->t;
  for (u32 i = n; i--;) { c->r[4] -= 4; R32(c->r[4]) = a[i]; }
  c->r[4] -= 4; R32(c->r[4]) = 0xDEAD0000; c->r[1] = (u32)G(a0); aot_call(c, va);
  cx = c; c->r[4] = s; c->r[3] = k[0]; c->r[5] = k[1]; c->r[6] = k[2]; c->r[7] = k[3];
  G(v0) = al ? c->r[0] & 255 : X(c->r[0]); if (c->t != t) { F(0) = (float)c->x[(c->t - 1) & (FXN - 1)]; c->t = t; } }
#define PC0(va, n, ...) pc_(va, 0, n, (const u32[]){__VA_ARGS__})
#define PC1(va, n, ...) pc_(va, 1, n, (const u32[]){__VA_ARGS__})
#define ARGS_ (const u32[]){(u32)G(a1), (u32)G(a2), (u32)G(a3), (u32)G(t0), (u32)G(t1), (u32)G(t2)}
#define PCI0(va) pc_(va, 0, 6, ARGS_)
#define PCI1(va) pc_(va, 1, 6, ARGS_)
static void vcall(u32 va);                               // вызов по адресу: своя функция или функция ПК
static void trap_state(void) {                           // CKHkA2BossTrap: в таблице состояний ПК по 4 байта на запись, а не по 12
  u32 tb = R32((u32)G(a0) + 208); vcall(R32(tb + ((u32)G(t9) - tb) / 12 * 4)); }
static void panel_(u32 off) {                            // анимация панели босса. PS2: HUD+528 -> панель, кнопка +off, 1dd070; ПК: HUD+5F8 (см. 4F2600, 4F2630), 434240
  u32 h = (u32)G(a0), o = R32(h + 0x5F8), b; if (!o || R32(o + 4) & 1 || !(b = R32(o + off))) { LOG1("босс: панель %x, анимации %u нет", o, off); return; } LOG1("босс: анимация панели есть"); G(a0) = X(b); pc_(0x434240, 0, 0, (const u32[]){0}); }
