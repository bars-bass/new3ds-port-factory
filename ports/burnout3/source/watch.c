// Сторож отладочной сборки: если кадр не меняется 3 с, пишет, в каком системном вызове стоит каждый поток и адреса с его стека (tools: addr2line).
#ifdef B3_WATCH
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <3ds.h>
#include "sys.h"
typedef struct { const char *in; u32 lr, a, b; u32 *sp; } st_t; static st_t st[41]; extern const char *b3_thread_name(int); extern unsigned gl_frames; extern char __start__[], __exidx_start[];
#define ME st[*(u32 *)((u8 *)getThreadLocalStorage() + 0x34) % 41]
#define W(ret, n, sig, call, x, y) ret __real_##n sig; ret __wrap_##n sig { st_t *s = &ME; s->lr = (u32)__builtin_return_address(0); s->a = (u32)(x); s->b = (u32)(y); s->sp = __builtin_frame_address(0); s->in = #n; ret r = __real_##n call; s->in = 0; return r; }
W(Result, svcSendSyncRequest, (Handle h), (h), h, getThreadCommandBuffer()[0])
W(Result, svcWaitSynchronization, (Handle h, s64 t), (h, t), h, t >> 20)
W(Result, svcArbitrateAddress, (Handle h, u32 a, ArbitrationType y, s32 v, s64 t), (h, a, y, v, t), a, y)
W(Result, svcArbitrateAddressNoTimeout, (Handle h, u32 a, ArbitrationType y, s32 v), (h, a, y, v), a, y)
void __real_svcSleepThread(s64); void __wrap_svcSleepThread(s64 n) { st_t *s = &ME; s->lr = (u32)__builtin_return_address(0); s->a = n; s->sp = __builtin_frame_address(0); s->in = "sleep"; __real_svcSleepThread(n); s->in = 0; }
static void watch(void *x)
{
    unsigned f = 0; int n = 0;
    for (;;) {
        __real_svcSleepThread(1000000000); if (gl_frames != f) { f = gl_frames; n = 0; continue; } if (++n != 3 && n != (f ? 6 : 15)) continue;
        b3_print("СТОРОЖ: кадр %u стоит %d с", f, n); extern volatile int xk_fich_ocup[128]; extern int b3_ocup_who[128], b3_ocup_n[128];
        for (int i = 0; i < 128; i++) if (xk_fich_ocup[i]) b3_print("  файл %d занят: %x, поток %x, чтение %d", i, xk_fich_ocup[i], b3_ocup_who[i], b3_ocup_n[i]);
        for (int i = 0; i < 41; i++) if (st[i].sp) {
            char b[400]; int o = 0; st_t s = st[i]; u32 end = (u32)s.sp + 0x1800; MemInfo m; PageInfo p; if (R_FAILED(svcQueryMemory(&m, &p, (u32)s.sp))) continue; if (end > m.base_addr + m.size) end = m.base_addr + m.size; b[0] = 0;
            for (u32 *q = s.sp; (u32)q < end && o < 330; q++) if (*q > 0x100000 && *q < (u32)__exidx_start && !(*q & 3) && (((u32 *)*q)[-1] & 0x0F000000) == 0x0B000000) o += snprintf(b + o, sizeof b - o, " %lx", *q);
            b3_print("  %s: %s lr=%lx a=%lx b=%lx |%s", b3_thread_name(i), s.in ? s.in : "РАБОТАЕТ, последний вызов", s.lr, s.a, s.b, b);
        }
        for (int i = 0; i < 150; i++) b3_print("%-90s.", "СТОРОЖ: набивка, чтобы эмулятор записал журнал на диск");
    }
}
void b3_watch_start(void) { threadCreate(watch, 0, 0x4000, 0x18, 1, true); }
// ---------- кто занял кучу: сумма по месту вызова ----------
static struct { u32 lr; int n, bytes; } mh[512]; static LightLock mh_l = 1; void *__real_malloc(size_t); void *__real_calloc(size_t, size_t); void *__real_realloc(void *, size_t); void __real_free(void *); size_t malloc_usable_size(void *); static struct { void *p; u32 lr; } mp[8192];
static void mh_add(u32 lr, int b) { for (u32 h = lr / 4 % 512, i = 0; i < 512; i++, h = (h + 1) % 512) if (mh[h].lr == lr || !mh[h].lr) { mh[h].lr = lr; mh[h].n += b > 0 ? 1 : -1; mh[h].bytes += b; return; } }
static void mh_in(void *p, u32 lr) { if (!p) { char b[80]; int n = snprintf(b, 80, "КУЧА: отказ, вызов из %08lX", lr); svcOutputDebugString(b, n); return; } size_t k = malloc_usable_size(p); if (k < 256) return; LightLock_Lock(&mh_l); for (u32 h = (u32)p / 16 % 8192, i = 0; i < 8192; i++, h = (h + 1) % 8192) if (!mp[h].p || mp[h].p == (void *)1) { mp[h].p = p; mp[h].lr = lr; mh_add(lr, k); break; } LightLock_Unlock(&mh_l); }
static void mh_out(void *p) { if (!p) return; size_t k = malloc_usable_size(p); if (k < 256) return; LightLock_Lock(&mh_l); for (u32 h = (u32)p / 16 % 8192, i = 0; i < 8192 && mp[h].p; i++, h = (h + 1) % 8192) if (mp[h].p == p) { mp[h].p = (void *)1; mh_add(mp[h].lr, -(int)k); break; } LightLock_Unlock(&mh_l); }
void *__wrap_malloc(size_t n) { void *p = __real_malloc(n); mh_in(p, (u32)__builtin_return_address(0)); return p; }
void *__wrap_calloc(size_t a, size_t b) { void *p = __real_calloc(a, b); mh_in(p, (u32)__builtin_return_address(0)); return p; }
void *__wrap_realloc(void *o, size_t n) { mh_out(o); void *p = __real_realloc(o, n); mh_in(p, (u32)__builtin_return_address(0)); return p; }
void *__real_memalign(size_t, size_t); void *__wrap_memalign(size_t a, size_t n) { void *p = __real_memalign(a, n); mh_in(p, (u32)__builtin_return_address(0)); return p; }
void __wrap_free(void *p) { mh_out(p); __real_free(p); }
void b3_heap_top(void) { for (int k = 0; k < 14; k++) { static u32 done[14]; int b = -1; for (int i = 0; i < 512; i++) { int z = 0; for (int j = 0; j < k; j++) z |= done[j] == mh[i].lr; if (!z && mh[i].lr && mh[i].bytes > 65536 && (b < 0 || mh[i].bytes > mh[b].bytes)) b = i; } if (b < 0) return; done[k] = mh[b].lr; b3_print("КУЧА %08lX: %d КБ в %d кусках", mh[b].lr, mh[b].bytes >> 10, mh[b].n); } }
#else
void b3_watch_start(void) {}

#endif
