// Замер по функциям (сборка PROF=1): каждая функция отмечает вход, поток на свободном ядре каждые 0,6 мс смотрит, где сейчас игра и видеопоток. Раз в 300 кадров – таблица в журнал.
#ifdef B3_PROF
#include <string.h>
#include <3ds.h>
#include "sys.h"
#define DEEP 127
typedef struct { volatile int n; struct { void *f; u32 sp; } volatile c[DEEP]; } pt_t; pt_t b3_pt[41]; extern unsigned gl_frames; extern const char *b3_thread_name(int);
// Вызывается первой командой каждой функции (-pg). Выходов нет: функция считается законченной, когда стек поднялся выше её места. Регистры не меняются – код игры местами на это полагается.
__attribute__((naked)) void __gnu_mcount_nc(void)
{
    __asm__("push {r0-r5, lr}\n mrc p15, 0, r0, c13, c0, 3\n ldr r1, [r0, #0x34]\n cmp r1, #41\n bhs 3f\n ldr r0, =b3_pt\n mov r2, %0\n mla r0, r1, r2, r0\n add r3, sp, #28\n ldr r1, [r0]\n"
            "1: cmp r1, #0\n beq 2f\n add r2, r0, r1, lsl #3\n ldr r4, [r2]\n cmp r4, r3\n bhi 2f\n sub r1, r1, #1\n b 1b\n"
            "2: cmp r1, %1\n bhs 3f\n add r2, r0, r1, lsl #3\n str lr, [r2, #4]\n str r3, [r2, #8]\n add r1, r1, #1\n str r1, [r0]\n"
            "3: pop {r0-r5, ip}\n pop {lr}\n bx ip\n .ltorg" :: "i"(sizeof(pt_t)), "i"(DEEP));
}
#define H 4096
static struct { void *f; u32 self, all, seen; } h[2][H]; static u32 total[2];
static int slot(int k, void *f) { u32 i = (u32)f / 4 % H; for (int n = 0; n < H; n++, i = (i + 1) % H) if (h[k][i].f == f || !h[k][i].f) { h[k][i].f = f; return i; } return 0; }
static int who[2] = { 1, -1 };
static void sampler(void *a)
{
    u32 tick = 0; unsigned next = 1530;
    for (;;)
    {
        if (gl_frames < 1530) { svcSleepThread(20000000); continue; } svcSleepThread(610000); tick++; if (who[1] < 0) for (int i = 2; i < 40; i++) if (!strcmp(b3_thread_name(i), "xb_gpu")) who[1] = i;
        for (int k = 0; k < 2; k++) { if (who[k] < 0) continue; pt_t *p = &b3_pt[who[k]]; int n = p->n; total[k]++; if (n <= 0) continue; if (n > DEEP) n = DEEP; for (int i = n - 1; i >= 0; i--) { int j = slot(k, p->c[i].f); if (i == n - 1) h[k][j].self++; if (h[k][j].seen != tick) h[k][j].seen = tick, h[k][j].all++; } }
        if (gl_frames < next + 100) continue; next = gl_frames;
        for (int k = 0; k < 2; k++) for (int m = 0; m < 2; m++) { static u8 done[H]; memset(done, 0, H); for (int r = 0; r < 45; r++) { int b = -1; for (int i = 0; i < H; i++) if (!done[i] && h[k][i].f && (b < 0 || (m ? h[k][i].all > h[k][b].all : h[k][i].self > h[k][b].self))) b = i; if (b < 0) break; done[b] = 1; b3_print("ЗАМЕР %d %d %08lX %lu %lu %lu", k, m, (u32)h[k][b].f, h[k][b].self, h[k][b].all, total[k]); } }
        memset(h, 0, sizeof h); memset(total, 0, sizeof total); b3_print("ЗАМЕР конец %u", gl_frames);
    }
}
void b3_prof_start(void) { threadCreate(sampler, 0, 0x4000, 0x18, 1, true); }
#else
void b3_prof_start(void) {}
#endif
