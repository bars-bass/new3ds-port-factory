// Среда для сверки перевода с оригиналом (diff.py). На консоли не используется.
#include "aot.h"
extern const FnEntry aot_table[]; extern const u32 aot_count;
volatile u32 t_status, t_info; static u32 depth; static void* jb[5];
Ctx t_ctx;
u32 t_pop[8], t_ret[8]; volatile u32 t_ext, t_hash;      // «чужие» функции: что возвращают и сколько аргументов снимают, задаёт diff.py
__attribute__((noinline,noreturn)) static void quit(u32 s, u32 i) { t_status = s; t_info = i; __builtin_longjmp(jb, 1); }
static void external(Ctx* c, u32 va) {
  u32 k = t_ext++; if (k >= 200) quit(7, va);
  t_hash = t_hash * 31 + va; c->r[0] = t_ret[k & 7]; c->r[1] = 0x11111111; c->r[2] = 0x22222222; c->r[4] += 4 + t_pop[k & 7]; }
void aot_call(Ctx* c, u32 va) {
  if (va == 0xDEAD0000u) return;
  u32 lo = 0, hi = aot_count; while (lo < hi) { u32 m = (lo + hi) / 2; if (aot_table[m].va < va) lo = m + 1; else hi = m; }
  if (lo == aot_count || aot_table[lo].va != va) { if (va >= aot_table[0].va && va <= aot_table[aot_count - 1].va) quit(3, va); external(c, va); return; }
  aot_table[lo].fn(c); }
void aot_import(Ctx* c, u32 slot) { external(c, *(u32*)(c->mem + slot)); }
void aot_trap(Ctx* c, u32 va, const char* w) { quit(5, va); }
void aot_cpuid(Ctx* c, u32* a, u32* b, u32* d, u32* e) { quit(6, 0); }
u64 aot_rdtsc(Ctx* c) { quit(6, 1); }
double aot_ld80(const u8* p) { quit(6, 2); } void aot_st80(u8* p, double d) { quit(6, 3); }
void t_run(u32 va) { t_status = 0; t_ext = t_hash = 0; if (__builtin_setjmp(jb)) return; aot_call(&t_ctx, va); t_status = 1; }
void _exit(int c) { for (;;); } void* _sbrk(int n) { return (void*)-1; }
