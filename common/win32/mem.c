// Куча игры внутри блока памяти гостя: списки свободных блоков по размерам, склейка соседей.
#include "rt.h"
#ifdef MEM_LEAK
typedef struct { u32 size, prev, req, tag, gen, who[11]; } Hd;      // проверка на утечки: когда и откуда взят кусок
#else
typedef struct { u32 size, prev, req, tag; } Hd;        // size кратен 16, младший бит = занят; prev – размер предыдущего
#endif
#define HS ((u32)sizeof(Hd))
#define H(a) ((Hd*)(M + (a)))
#define NX(a) (*(u32*)(M + (a) + HS))
#define PV(a) (*(u32*)(M + (a) + HS + 4))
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
  lo_ = (lo + 15) & ~15u; hi_ = (hi & ~15u) - HS; mem_total = hi_ - lo_; Hd* h = H(lo_); h->size = hi_ - lo_; h->prev = 0; h->tag = 0; H(hi_)->size = 1; H(hi_)->prev = h->size; put(lo_);
#ifdef NOT_XXL1
  rsv_ = try_(RSV);
#endif
}
#ifdef MEM_LEAK
// mem_leak(): куски, взятые между двумя прошлыми вызовами и живые до сих пор – по местам программы. Звать после загрузки каждого уровня: всё это осталось от уровня, которого уже нет
static u32 gen_ = 1; extern Ctx* rt_ctx;
static void who_(u32 a) { u32 n = 0, sp = rt_ctx ? rt_ctx->r[4] : 0; H(a)->gen = gen_; memset(H(a)->who, 0, 44); if (sp < 0x1000 || sp > mem_total) return; for (u32 i = 0; i < 200 && n < 11; i++) { u32 v = R32(sp + 4 * i); if (v > 0x403000 && v < 0x6A0000 && (M[v - 5] == 0xE8 || M[v - 2] == 0xFF || M[v - 3] == 0xFF || M[v - 6] == 0xFF)) H(a)->who[n++] = v; } }
#define WHO_(a) who_(a)
void mem_leak(void) {
  static struct { u32 w[11], n, b, z, p; } t[1024]; int n = 0; u32 sum = 0, all = 0; for (u32 a = lo_; a < hi_; a += H(a)->size & ~1u) { if (!(H(a)->size & 1) || H(a)->gen != gen_ - 1) continue; all++; sum += H(a)->size; int i = 0; while (i < n && memcmp(t[i].w, H(a)->who, 44)) i++; if (i == 1024) continue; if (i == n) { memcpy(t[n].w, H(a)->who, 44); t[n].n = t[n].b = 0; n++; } t[i].n++; t[i].b += H(a)->size; t[i].z = H(a)->req; t[i].p = a + HS; }
  LOG("утечка: осталось кусков %u, %u КБ, мест %d, занято %u КБ", all, sum >> 10, n, mem_used >> 10); for (int k = 0; k < 24; k++) { int b = -1; for (int i = 0; i < n; i++) if (t[i].b && (b < 0 || t[i].b > t[b].b)) b = i; if (b < 0) break; u32* q = &R32(t[b].p); LOG("  %u КБ, штук %u, по %u, откуда %X %X %X %X %X %X %X %X %X %X %X, внутри %X %X %X %X", t[b].b >> 10, t[b].n, t[b].z, t[b].w[0], t[b].w[1], t[b].w[2], t[b].w[3], t[b].w[4], t[b].w[5], t[b].w[6], t[b].w[7], t[b].w[8], t[b].w[9], t[b].w[10], q[0], q[1], q[2], q[3]); t[b].b = 0; } gen_++; }
#else
#define WHO_(a)
#endif
static u32 try_(u32 n) {
  if (n > mem_total) return 0;
  u32 z = (n + HS + 15) & ~15u; if (z < HS + 16) z = HS + 16;
  for (int k = cls(z); k < 32; k++) for (u32 a = bin[k]; a; a = NX(a)) if (H(a)->size >= z) {
    cut(a); u32 s = H(a)->size;
    if (s - z >= HS + 32) { u32 b = a + z; H(b)->size = s - z; H(b)->prev = z; H(b)->tag = 0; H(b + s - z)->prev = s - z; put(b); s = z; }
    H(a)->size = s | 1; H(a)->req = n; H(a)->tag = 0x4B4F4C42; mem_used += s; if (mem_used > mem_peak) mem_peak = mem_used; WHO_(a); return a + HS; }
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
  u32 a = p - HS; if (p < lo_ || p >= hi_ || H(a)->tag != 0x4B4F4C42) { LOG("память: чужой указатель %x", p); return; }
  u32 s = H(a)->size & ~1u; mem_used -= s; H(a)->tag = 0;
  if (!(H(a + s)->size & 1)) { cut(a + s); s += H(a + s)->size; }
  if (H(a)->prev && !(H(a - H(a)->prev)->size & 1)) { u32 q = H(a)->prev; a -= q; cut(a); s += q; }
  H(a)->size = s; H(a + s)->prev = s; put(a);
#ifdef NOT_XXL1
  if (!rsv_ && s >= RSV) rsv_ = try_(RSV);
#endif
}
int gowned(u32 p) { return p >= lo_ && p < hi_ && H(p - HS)->tag == 0x4B4F4C42; }
u32 gsize(u32 p) { return H(p - HS)->req; }
u32 galign(u32 n, u32 al) {                              // большие выровненные куски (VirtualAlloc) не возвращаются по частям
  u32 p = galloc(n + al); return p ? (p + al - 1) & ~(al - 1) : 0; }
u32 gstr(const char* s) { u32 p = galloc((u32)strlen(s) + 1); strcpy(S(p), s); return p; }
