// Запуск переведённой программы: загрузка файла, вызовы по адресам, потоки игры.
#include "rt.h"
#include <stdarg.h>
u8* g_mem; int rt_verbose; char rt_root[256], rt_save[256];
static u32 base_, end_, top_; static u32 vt_[32];
static struct { u32 va; Fn fn; } hash_[32768];
static u32 mix(u32 v) { return (v ^ v >> 13) & 32767; }
static Fn find(u32 va) { u32 k = mix(va); while (hash_[k].va) { if (hash_[k].va == va) return hash_[k].fn; k = (k + 1) & 32767; } return 0; }
void rt_init(u32 bytes) {                                // память игры: [base .. top)
  for (u32 i = 0; i < aot_count; i++) { u32 k = mix(aot_table[i].va); while (hash_[k].va) k = (k + 1) & 32767; hash_[k].va = aot_table[i].va; hash_[k].fn = aot_table[i].fn; }
  base_ = 0x400000; u8* p = plat_guest(bytes); if (!p) { LOG("нет %u байт под память игры", bytes); plat_exit(1); }
  g_mem = p - base_; top_ = base_ + bytes; }
void rt_load(const char* path) {
  FILE* f = fopen(path, "rb"); if (!f) { LOG("нет файла игры: %s", path); plat_exit(1); }
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); u8* d = malloc(n); if (!d || fread(d, 1, n, f) != (size_t)n) { LOG("не читается %s", path); plat_exit(1); } fclose(f);
  u32 o; memcpy(&o, d + 60, 4); u16 ns, op; memcpy(&ns, d + o + 6, 2); memcpy(&op, d + o + 20, 2); u32 b, sz, hs; memcpy(&b, d + o + 52, 4); memcpy(&sz, d + o + 80, 4); memcpy(&hs, d + o + 84, 4);
  if (b != base_) { LOG("файл с базой %x", b); plat_exit(1); }
  memcpy(M + base_, d, hs);
  for (int i = 0; i < ns; i++) { u32 s[4]; memcpy(s, d + o + 24 + op + 40 * i + 8, 16); memcpy(M + base_ + s[1], d + s[3], s[2] < s[0] ? s[2] : s[0]); }
  free(d); end_ = base_ + sz;
  for (u32 i = 0; i < host_slot_n; i++) R32(host_slot[i][0]) = HOSTVA + 4 * host_slot[i][1];
  mem_init(end_ + 0x1000, top_);
  for (u32 i = 0; i < host_vt_n; i++) { vt_[i] = galloc(4 * host_vt[i].n); for (u32 k = 0; k < host_vt[i].n; k++) R32(vt_[i] + 4 * k) = HOSTVA + 4 * (host_vt[i].first + k); } }
u32 rt_vt(const char* n) { for (u32 i = 0; i < host_vt_n; i++) if (!strcmp(host_vt[i].name, n)) return vt_[i]; LOG("нет таблицы %s", n); return 0; }
u32 rt_host(const char* n) { for (u32 i = 0; i < host_fn_n; i++) if (!strcmp(host_fn[i].name, n)) return HOSTVA + 4 * i; return 0; }
static u8 seen_[4096];
static void host(Ctx* c, u32 i) {
  if (i >= host_fn_n) rt_die(c, "вызов за таблицей Windows");
  const HostFn* f = &host_fn[i]; u32 sp = c->r[4], r = 0;
  if (rt_verbose > 1) LOG("[%u] %s(%x,%x,%x,%x) из %x", TH->id, f->name, A(0), A(1), A(2), A(3), R32(sp));
  if (f->fn) r = f->fn(c, sp);
  else if (!seen_[i]) { seen_[i] = 1; LOG("НЕТ ОБРАБОТЧИКА %s(%x,%x,%x,%x) из %x -> 0", f->name, A(0), A(1), A(2), A(3), R32(sp)); }
  c->r[0] = r; c->r[4] = sp + 4 + 4 * f->args; }
#ifdef RT_RING
static u32 ring_[256], rp_;
#endif
void aot_call(Ctx* c, u32 va) {
  if (va >= HOSTVA) { host(c, (va - HOSTVA) >> 2); return; }
  Fn f = find(va);
#ifdef RT_RING
  ring_[rp_++ & 255] = va;
#endif
  if (!f) { LOG("вызов неизвестного адреса %x", va); rt_die(c, "нет такой функции"); }
  f(c); }
void aot_import(Ctx* c, u32 slot) { aot_call(c, R32(slot)); }
void aot_trap(Ctx* c, u32 va, const char* w) { LOG("ловушка %s в %x", w, va); rt_die(c, "непереведённая инструкция"); }
void aot_cpuid(Ctx* c, u32* a, u32* b, u32* d, u32* e) {  // порядок: eax ebx ecx edx
  u32 f = *a; *b = *d = *e = 0; if (f == 0) { *a = 1; *b = 0x756e6547; *e = 0x49656e69; *d = 0x6c65746e; } else if (f == 1) { *a = 0x611; *e = 0x8111; } else *a = 0; }
u64 aot_rdtsc(Ctx* c) { return plat_us() * 800; }
double aot_ld80(const u8* p) { u64 m; u16 e; memcpy(&m, p, 8); memcpy(&e, p + 8, 2); if (!m) return 0; double v = ldexp((double)m, (e & 0x7fff) - 16383 - 63); return e >> 15 ? -v : v; }
void aot_st80(u8* p, double v) { int e = 0; u64 m = 0; u16 x = signbit(v) ? 0x8000 : 0; if (v != 0) { double f = frexp(fabs(v), &e); m = (u64)ldexp(f, 64); x |= e + 16382; } memcpy(p, &m, 8); memcpy(p + 8, &x, 2); }
u32 rt_call(Ctx* c, u32 va, int n, ...) {
  va_list ap; va_start(ap, n); u32 v[12]; for (int i = 0; i < n; i++) v[i] = va_arg(ap, u32); va_end(ap);
  u32 s0 = c->r[4], keep[4] = {c->r[3], c->r[5], c->r[6], c->r[7]};
  for (int i = n; i--;) { c->r[4] -= 4; R32(c->r[4]) = v[i]; }
  c->r[4] -= 4; R32(c->r[4]) = 0xDEAD0000; aot_call(c, va); c->r[4] = s0; c->r[3] = keep[0]; c->r[5] = keep[1]; c->r[6] = keep[2]; c->r[7] = keep[3]; return c->r[0]; }
int aot_mp_lvl;
int aot_mp_try(Ctx* c, u32 file, u32 mgr, u32 esp) {      // формат модов XXL-Editor: заголовок "Asterix " + открытые данные уровня
  u32 vt = R32(file), rd = R32(vt + 0x14), sk = R32(vt + 0x1c), buf = galloc(8);
  c->r[1] = file; rt_call(c, rd, 2, buf, 8);
  if (memcmp(M + buf, "Asterix ", 8)) { aot_mp_lvl = 0; c->r[1] = file; rt_call(c, sk, 2, 0, 0); gfree(buf); return 0; }
  aot_mp_lvl = 1; R32(0x645a0c) = 0;
  c->r[1] = file; rt_call(c, rd, 2, mgr + 0xc, 4);
  c->r[1] = mgr; rt_call(c, 0x40d050, 1, file);
  c->r[1] = file; rt_call(c, rd, 2, esp + 0x6c, 4);
  c->r[1] = file; rt_call(c, rd, 2, esp + 0x70, 4);
  gfree(buf); LOG("уровень в формате XXL-Editor"); return 1; }
u32 aot_ck_alloc(u32 sz) { return galloc(sz ? sz : 1); }
u32 aot_ck_realloc(u32 p, u32 sz) {
  if (!p || !gowned(p)) return galloc(sz ? sz : 1);
  u32 o = gsize(p); if (o == sz) return p;
  u32 q = galloc(sz ? sz : 1); if (q) memcpy(M + q, M + p, o < sz ? o : sz);
  gfree(p); return q; }
void aot_ck_free(u32 p) { if (gowned(p)) gfree(p); }
u32 aot_rw_resample(u32 dst, u32 src) {                   // быстрое сжатие RwImageResample (в модах слайды 960x540 -> 512x512)
  R32(dst) |= R32(src) & 2;
  u32 dw = R32(dst + 4), dh = R32(dst + 8), dp = R32(dst + 0x10), da = R32(dst + 0x14);
  u32 sw = R32(src + 4), sh = R32(src + 8), sp = R32(src + 0x10), sa = R32(src + 0x14);
  if (!dw || !dh || !sw || !sh || !da || !sa) return dst;
  for (u32 y = 0; y < dh; y++) {
    u32 y0 = y * sh / dh, y1 = (y + 1) * sh / dh; if (y1 <= y0) y1 = y0 + 1; if (y1 > sh) y1 = sh;
    u8* o = M + da + y * dp;
    for (u32 x = 0; x < dw; x++) {
      u32 x0 = x * sw / dw, x1 = (x + 1) * sw / dw; if (x1 <= x0) x1 = x0 + 1; if (x1 > sw) x1 = sw;
      u32 r = 0, g = 0, b = 0, a = 0, n = (y1 - y0) * (x1 - x0);
      for (u32 sy = y0; sy < y1; sy++) {
        const u8* s = M + sa + sy * sp + x0 * 4;
        for (u32 sx = x0; sx < x1; sx++, s += 4) { r += s[0]; g += s[1]; b += s[2]; a += s[3]; }
      }
      o[4 * x] = (u8)(r / n); o[4 * x + 1] = (u8)(g / n); o[4 * x + 2] = (u8)(b / n); o[4 * x + 3] = (u8)(a / n);
    }
  }
  return dst; }
static u32 tid_ = 100;
static Th* newth(u32 stack) {
  Th* t = calloc(1, sizeof *t); t->c.mem = M; t->c.cw = 0x27f; t->c.t = 8; t->id = tid_ += 4; t->stkn = stack; t->stk = galloc(stack); t->teb = galloc0(0x200); t->c.fs = t->teb;
  R32(t->teb) = ~0u; R32(t->teb + 4) = t->stk + stack; R32(t->teb + 8) = t->stk; R32(t->teb + 0x18) = t->teb; R32(t->teb + 0x30) = t->teb + 0x100; t->c.r[4] = t->stk + stack - 64; return t; }
static void body(void* p) {
  Th* t = p; gil_take(); while (t->wake) gil_wait(~0u);  // создан приостановленным
  u32 r = rt_call(&t->c, t->start, 1, t->arg); k_thread_done(t, r); gil_give(); }
Th* rt_thread(u32 start, u32 arg, u32 stack) { Th* t = newth(stack < 0x10000 ? 0x10000 : stack); t->start = start; t->arg = arg; t->wake = 1; plat_thread(body, t); return t; }
void rt_trace(Ctx* c) {
  LOG("поток %u eax %x ecx %x edx %x ebx %x esp %x ebp %x esi %x edi %x", TH->id, c->r[0], c->r[1], c->r[2], c->r[3], c->r[4], c->r[5], c->r[6], c->r[7]);
  char b[900]; int n = 0; u32 e = TH->stk + TH->stkn; for (u32 a = c->r[4] & ~3u; a < e && n < 800; a += 4) { u32 v = R32(a); if (v > base_ + 0x1000 && v < base_ + 0x310000) n += snprintf(b + n, sizeof b - n, " %x", v); } LOG("стек:%s", b);
#ifdef RT_RING
  n = 0; for (int i = 24; i; i--) n += snprintf(b + n, sizeof b - n, " %x", ring_[(rp_ - i) & 255]); LOG("последние косвенные вызовы:%s", b);
#endif
}
void rt_die(Ctx* c, const char* why) { LOG("СТОП: %s", why); rt_trace(c); plat_exit(3); }
void rt_exit(u32 code) { LOG("пик памяти %u КБ", mem_peak >> 10); LOG("игра завершилась, код %u", code); plat_exit(code); }
Ctx* rt_ctx;
Ctx* rt_ctx_new(void) { rt_ctx = &newth(0x40000)->c; return rt_ctx; }
int rt_main(u32 entry) { gil_take(); Th* t = newth(0x100000); rt_ctx = &t->c; aot_call(&t->c, entry); return 0; }
