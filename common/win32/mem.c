// Куча игры внутри блока памяти гостя: списки свободных блоков по размерам, склейка соседей.
#include "rt.h"
typedef struct { u32 size, prev, req, tag; } Hd;        // size кратен 16, младший бит = занят; prev – размер предыдущего
#define H(a) ((Hd*)(M + (a)))
#define NX(a) (*(u32*)(M + (a) + 16))
#define PV(a) (*(u32*)(M + (a) + 20))
static u32 bin[32], lo_, hi_; u32 mem_used, mem_peak, mem_total; void (*mem_low)(void);
static int cls(u32 n) { return 31 - __builtin_clz(n); }
static void put(u32 a) { u32* b = &bin[cls(H(a)->size)]; NX(a) = *b; PV(a) = 0; if (*b) PV(*b) = a; *b = a; }
static void cut(u32 a) { if (PV(a)) NX(PV(a)) = NX(a); else bin[cls(H(a)->size)] = NX(a); if (NX(a)) PV(NX(a)) = PV(a); }
static u32 try_(u32 n);
#ifdef NOT_XXL1
// Запас под ролики: ролику посреди уровня нужен сплошной кусок 512 КБ, а куча к этому времени раздроблена (в XXL 2 было свободно 12 МБ, но сплошных 512 КБ не нашлось). Кусок берётся первым, в самом низу кучи, и после ролика возвращается
#define RSV (1280u << 10)
static u32 rsv_;
#endif
void mem_init(u32 lo, u32 hi) {
  lo_ = (lo + 15) & ~15u; hi_ = (hi & ~15u) - 16; mem_total = hi_ - lo_; Hd* h = H(lo_); h->size = hi_ - lo_; h->prev = 0; h->tag = 0; H(hi_)->size = 1; H(hi_)->prev = h->size; put(lo_);
#ifdef NOT_XXL1
  rsv_ = try_(RSV);
#endif
}
static u32 try_(u32 n) {
  if (n > mem_total) return 0;
  u32 z = (n + 31) & ~15u; if (z < 32) z = 32;
  for (int k = cls(z); k < 32; k++) for (u32 a = bin[k]; a; a = NX(a)) if (H(a)->size >= z) {
    cut(a); u32 s = H(a)->size;
    if (s - z >= 48) { u32 b = a + z; H(b)->size = s - z; H(b)->prev = z; H(b)->tag = 0; H(b + s - z)->prev = s - z; put(b); s = z; }
    H(a)->size = s | 1; H(a)->req = n; H(a)->tag = 0x4B4F4C42; mem_used += s; if (mem_used > mem_peak) mem_peak = mem_used; return a + 16; }
  return 0; }
u32 galloc(u32 n) {
  static int in; u32 p = try_(n);
  if (!p && mem_low && !in && n <= mem_total) { in = 1; u32 was = mem_used; mem_low(); in = 0; LOG("память: освобождено %u КБ", (was - mem_used) >> 10); p = try_(n); }
#ifdef NOT_XXL1
  if (!p && rsv_ && n >= 128u << 10 && n <= RSV) { u32 r = rsv_; rsv_ = 1; gfree(r); rsv_ = 0; p = try_(n); LOG("память: %u КБ из запаса", n >> 10); }
#endif
  if (!p) LOG("память: нет %u байт, занято %u из %u", n, mem_used, mem_total); return p; }
u32 galloc0(u32 n) { u32 p = galloc(n); if (p) memset(M + p, 0, n); return p; }
void gfree(u32 p) {
  if (!p) return;
  u32 a = p - 16; if (p < lo_ || p >= hi_ || H(a)->tag != 0x4B4F4C42) { LOG("память: чужой указатель %x", p); return; }
  u32 s = H(a)->size & ~1u; mem_used -= s; H(a)->tag = 0;
  if (!(H(a + s)->size & 1)) { cut(a + s); s += H(a + s)->size; }
  if (H(a)->prev && !(H(a - H(a)->prev)->size & 1)) { u32 q = H(a)->prev; a -= q; cut(a); s += q; }
  H(a)->size = s; H(a + s)->prev = s; put(a);
#ifdef NOT_XXL1
  if (!rsv_ && s >= RSV) rsv_ = try_(RSV);
#endif
}
int gowned(u32 p) { return p >= lo_ && p < hi_ && H(p - 16)->tag == 0x4B4F4C42; }
u32 gsize(u32 p) { return H(p - 16)->req; }
u32 galign(u32 n, u32 al) {                              // большие выровненные куски (VirtualAlloc) не возвращаются по частям
  u32 p = galloc(n + al); return p ? (p + al - 1) & ~(al - 1) : 0; }
u32 gstr(const char* s) { u32 p = galloc((u32)strlen(s) + 1); strcpy(S(p), s); return p; }
