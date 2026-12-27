// Среда для кода, переведённого из x86. Регистры гостя – в Ctx, память гостя – один блок c->mem.
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
#ifndef AOT_REAL
#ifdef __arm__
#define AOT_REAL float
#else
#define AOT_REAL double
#endif
#endif
typedef AOT_REAL real;                 // регистр x87: double – как 53-битный режим, float – как 24-битный (его включает Direct3D)
#define FXN 32
typedef struct Ctx { u8* mem; u32 r[8]; u32 fs, cw, sw, df; s32 t; u32 eip, stop; real x[FXN]; } Ctx;
typedef void (*Fn)(Ctx*);
typedef struct { u32 va; Fn fn; } FnEntry;
// Тип намеренно не packed: иначе gcc для ARMv6 собирает слово из четырёх байтов. ARM11 читает невыровненные слова сам,
// но LDM/STM и LDRD – нет, поэтому сборка идёт с -fno-peephole2 (без склейки соседних обращений).
#define PK(T) struct __attribute__((may_alias)) { T v; }
typedef PK(u8) P8; typedef PK(u16) P16; typedef PK(u32) P32; typedef PK(u64) P64; typedef PK(float) PF; typedef PK(double) PD;
#define R8(a) (((P8*)(M + (u32)(a)))->v)
#define R16(a) (((P16*)(M + (u32)(a)))->v)
#define R32(a) (((P32*)(M + (u32)(a)))->v)
#define R64(a) (((P64*)(M + (u32)(a)))->v)
#define AI static inline __attribute__((always_inline))
AI float ldf(const u8* p) { u32 v = ((const P32*)p)->v; float f; memcpy(&f, &v, 4); return f; }
AI void stf(u8* p, float f) { u32 v; memcpy(&v, &f, 4); ((P32*)p)->v = v; }
AI double ldd(const u8* p) { u32 v[2] = {((const P32*)p)->v, ((const P32*)(p + 4))->v}; double f; memcpy(&f, v, 8); return f; }
AI void std_(u8* p, double f) { u32 v[2]; memcpy(v, &f, 8); ((P32*)p)->v = v[0]; ((P32*)(p + 4))->v = v[1]; }
void aot_call(Ctx*, u32 va);           // вызов по адресу: функция игры или замена импорта
void aot_import(Ctx*, u32 slot);       // вызов через ячейку IAT
void aot_trap(Ctx*, u32 va, const char* what);
void aot_cpuid(Ctx*, u32* a, u32* b, u32* c_, u32* d);
u64 aot_rdtsc(Ctx*);
extern int aot_mp_lvl;
int aot_mp_try(Ctx*, u32 file, u32 mgr, u32 esp);
u32 aot_ck_alloc(u32 sz);
u32 aot_ck_realloc(u32 p, u32 sz);
void aot_ck_free(u32 p);
u32 aot_rw_resample(u32 dst, u32 src);
double aot_ld80(const u8*); void aot_st80(u8*, double);
AI void aot_fnsave(Ctx* c, u8* p, s32* tp, u32* swp) {
  s32 t = *tp; memset(p, 0, 108);
  ((P16*)p)->v = (u16)c->cw; ((P16*)(p + 4))->v = (u16)(*swp | ((8 - t & 7) << 11)); ((P32*)(p + 24))->v = (u32)t;
  for (int i = 0; i < 8; i++) aot_st80(p + 28 + 10 * i, t - 1 - i >= 0 && t - 1 - i < FXN ? c->x[t - 1 - i] : 0.0);
  c->cw = 0x37f; *swp = 0; *tp = 8; }
AI void aot_frstor(Ctx* c, const u8* p, s32* tp, u32* swp) {
  c->cw = ((const P16*)p)->v; *swp = ((const P16*)(p + 4))->v & ~0x3800u; s32 t = (s32)((const P32*)(p + 24))->v;
  if (t < 0 || t > FXN) t = 8; *tp = t;
  for (int i = 0; i < 8; i++) if (t - 1 - i >= 0 && t - 1 - i < FXN) c->x[t - 1 - i] = (real)aot_ld80(p + 28 + 10 * i); }
AI u32 PAR(u32 x) { x ^= x >> 4; return (0x9669u >> (x & 15)) & 1; }
AI u32 FCMP(real a, real b) { return a > b ? 0 : a < b ? 0x100 : a == b ? 0x4000 : 0x4500; }
AI double aot_rint(u32 cw, double v) {
  switch (cw >> 10 & 3) { case 0: return nearbyint(v); case 1: return floor(v); case 2: return ceil(v); default: return trunc(v); } }
AI u32 FIST32(u32 cw, real v) {
  if (!(v > (real)-2147483649.0 && v < (real)2147483648.0)) return 0x80000000u;
  if ((cw >> 10 & 3) == 3) return (u32)(s32)v;
  return (u32)(s32)aot_rint(cw, v); }
AI u16 FIST16(u32 cw, real v) { s32 i = (s32)FIST32(cw, v); return i < -32768 || i > 32767 ? 0x8000 : (u16)i; }
#define FXBIG(v) (!(fabs(v) < 9223372036854775808.0))      // fsin/fcos: такой угол x87 не берёт, ставит C2
AI u64 FIST64(u32 cw, real v) {
  if (!(v >= (real)-9223372036854775808.0 && v < (real)9223372036854775808.0)) return 0x8000000000000000ull;
  return (u64)(s64)aot_rint(cw, v); }
AI u32 DIVU(Ctx* c, u32 va, u32 hi, u32 lo, u32 d, u32* rem) {
  if (__builtin_expect(d <= hi, 0)) { aot_trap(c, va, "div"); return 0; }
  if (!hi) { *rem = lo % d; return lo / d; }
  u64 n = (u64)hi << 32 | lo; *rem = (u32)(n % d); return (u32)(n / d); }
AI u32 DIVS(Ctx* c, u32 va, u32 hi, u32 lo, u32 d, u32* rem) {
  if (__builtin_expect(!d, 0)) { aot_trap(c, va, "idiv"); return 0; }
  if ((s32)hi == (s32)lo >> 31 && !(lo == 0x80000000u && d == ~0u)) { *rem = (u32)((s32)lo % (s32)d); return (u32)((s32)lo / (s32)d); }
  s64 n = (s64)((u64)hi << 32 | lo); *rem = (u32)(n % (s32)d); return (u32)(n / (s32)d); }
AI void rep_movs(u8* M, u32* si, u32* di, u32* cx, u32 sz, u32 df) {
  u32 n = *cx, s = *si, d = *di; if (!n) return;
  if (!df && (d - s >= n * sz)) { memcpy(M + d, M + s, n * sz); s += n * sz; d += n * sz; }
  else { u32 st = df ? 0u - sz : sz; while (n--) { if (sz == 4) R32(d) = R32(s); else if (sz == 2) R16(d) = R16(s); else R8(d) = R8(s); s += st; d += st; } }
  *si = s; *di = d; *cx = 0; }
AI void rep_stos(u8* M, u32* di, u32* cx, u32 a, u32 sz, u32 df) {
  u32 n = *cx, d = *di;
  if (!df && (sz == 1 || (a & 255) * 0x01010101u == a)) { memset(M + d, a & 255, n * sz); d += n * sz; }
  else { u32 st = df ? 0u - sz : sz; while (n--) { if (sz == 4) R32(d) = a; else if (sz == 2) R16(d) = a; else R8(d) = a; d += st; } }
  *di = d; *cx = 0; }
