// Ролики: .etv с готовыми кадрами ETC1 (films.py). Поток читает с SD на несколько кадров вперёд, игра берёт кадр по часам через тот же SceAvPlayer, что и на Vita.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <3ds.h>
#include <psp2/all.h>
#include "film.h"
#define SLOTS 5
void b3_print(const char *, ...); FILE *b3_fopen(const char *, const char *);
static struct { FILE *f; u16 w, h, sw, sh, tw, th; u32 n, mfps, at, loops, base; int loop, started; volatile int stop, end; u64 t0; u8 *shadow, *buf; Thread t; LightEvent wake; b3film_t s[SLOTS]; volatile int state[SLOTS]; u32 no[SLOTS]; int show, prev; } p; // state: 0 – свободно, 1 – готов, 2 – показан
static void close_(void)
{
    if (p.t) { p.stop = 1; LightEvent_Signal(&p.wake); threadJoin(p.t, U64_MAX); threadFree(p.t); } if (p.f) fclose(p.f); free(p.shadow); free(p.buf);
    for (int i = 0; i < SLOTS; i++) if (p.s[i].data) b3_film_drop(p.s[i].data); memset(&p, 0, sizeof p); p.show = p.prev = -1;
}
static int step(int i) // следующий кадр файла -> место i
{
    if (p.at == p.n) { if (!p.loop) return 0; fseek(p.f, 20, SEEK_SET); p.at = 0; p.base += p.n; }
    u32 z, m = (p.tw * p.th + 31) / 32 * 4; if (fread(&z, 4, 1, p.f) != 1 || z < m || z > m + p.tw * p.th * 32u || fread(p.buf, 1, z, p.f) != z) { b3_print("РОЛИК: файл кончился на кадре %lu", p.at); return 0; }
    const u32 *q = (u32 *)(p.buf + m); for (int k = 0; k < p.tw * p.th; k++) if (p.buf[k >> 3] >> (k & 7) & 1) { memcpy(p.shadow + k * 32, q, 32); q += 8; }
    for (int y = 0; y < p.th; y++) memcpy((u8 *)p.s[i].data + y * p.s[i].W * 4, p.shadow + y * p.tw * 32, p.tw * 32);
    svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)p.s[i].data, p.s[i].W * p.s[i].H / 2); p.no[i] = p.base + p.at++; return 1;
}
static void reader(void *a) { while (!p.stop) { int i; for (i = 0; i < SLOTS && p.state[i]; i++); if (i == SLOTS || p.end) { LightEvent_WaitTimeout(&p.wake, 20000000); continue; } if (step(i)) { __dsb(); p.state[i] = 1; } else p.end = 1; } }
SceAvPlayerHandle sceAvPlayerInit(SceAvPlayerInitData *d) { close_(); return 1; }
int sceAvPlayerSetLooping(int h, int l) { p.loop = l; return 0; }
int sceAvPlayerAddSource(int h, const char *path)
{
    char b[300]; snprintf(b, sizeof b, "%s", path); size_t l = strlen(b); if (l < 5) return -1; strcpy(b + l - 4, ".etv"); int loop = p.loop; close_(); p.loop = loop; u32 e[2]; char g[4];
    p.f = b3_fopen(b, "rb"); if (!p.f || fread(g, 1, 4, p.f) != 4 || memcmp(g, "ETV1", 4) || fread(&p.w, 2, 4, p.f) != 4 || fread(e, 4, 2, p.f) != 2 || !e[0] || !e[1] || p.w > 512 || p.h > 512) { b3_print("РОЛИК: нет %s – нужен films.py", b); close_(); return -1; }
    p.n = e[0]; p.mfps = e[1]; p.tw = p.w / 8; p.th = p.h / 8; u16 W = 8, H = 8; while (W < p.w) W *= 2; while (H <= p.h) H *= 2; p.shadow = calloc(p.tw * p.th, 32); p.buf = malloc(p.tw * p.th * 33 + 64); int ok = p.shadow && p.buf;
    for (int i = 0; i < SLOTS && ok; i++) { p.s[i] = (b3film_t){ linearAlloc(W * H / 2), W, H, p.w, p.h, p.sw, p.sh }; if (!p.s[i].data) ok = 0; else memset(p.s[i].data, 0, W * H / 2), svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)p.s[i].data, W * H / 2); }
    if (ok) { LightEvent_Init(&p.wake, RESET_ONESHOT); p.t = threadCreate(reader, 0, 0x4000, 0x1A, 1, false); if (!p.t) p.t = threadCreate(reader, 0, 0x4000, 0x30, 2, false); } if (!p.t) { b3_print("РОЛИК: %s – мало памяти", b); close_(); return -1; }
    b3_print("РОЛИК: %s, %dx%d, кадров %lu, %lu.%03lu к/с%s", b, p.w, p.h, p.n, p.mfps / 1000, p.mfps % 1000, p.loop ? ", по кругу" : ""); return 0;
}
int sceAvPlayerStop(int h) { return 0; } int sceAvPlayerClose(int h) { close_(); return 0; } int sceAvPlayerStart(int h) { return 0; } int sceAvPlayerGetAudioData(int h, SceAvPlayerFrameInfo *f) { return 0; }
int sceAvPlayerIsActive(int h) { if (!p.t) return 0; if (!p.end) return 1; for (int i = 0; i < SLOTS; i++) if (p.state[i] == 1) return 1; return 0; }
int sceAvPlayerJumpToTime(int h, uint64_t t) { char b[1]; (void)b; if (!p.f) return -1; int loop = p.loop; p.stop = 1; LightEvent_Signal(&p.wake); threadJoin(p.t, U64_MAX); threadFree(p.t); fseek(p.f, 20, SEEK_SET); p.at = p.base = 0; p.end = p.started = p.stop = 0; p.loop = loop; for (int i = 0; i < SLOTS; i++) if (p.state[i] == 1) p.state[i] = 0; p.t = threadCreate(reader, 0, 0x4000, 0x1A, 1, false); return p.t ? 0 : -1; }
uint64_t sceAvPlayerCurrentTime(int h) { return p.started ? (svcGetSystemTick() - p.t0) / 268111 : 0; }
int sceAvPlayerGetVideoData(int h, SceAvPlayerFrameInfo *f) // самый свежий кадр, которому пора; пропущенные отдаём читателю
{
    if (!p.t) return 0; int best = -1, any = 0; u64 now = svcGetSystemTick(); u32 due = p.started ? (u32)((now - p.t0) * p.mfps / 268111856000ull) : 0;
    for (int i = 0; i < SLOTS; i++) if (p.state[i] == 1) { any = 1; if (p.no[i] <= due && (best < 0 || p.no[i] > p.no[best])) best = i; }
    if (best < 0) return 0; if (!p.started) p.started = 1, p.t0 = now; for (int i = 0; i < SLOTS; i++) if (i != best && p.state[i] == 1 && p.no[i] < p.no[best]) p.state[i] = 0;
    if (p.prev >= 0) p.state[p.prev] = 0; p.prev = p.show; p.show = best; p.state[best] = 2; LightEvent_Signal(&p.wake); // кадр до показанного ещё может читать видеочип
    memset(f, 0, sizeof *f); f->pData = (void *)&p.s[best]; f->timeStamp = (u64)p.no[best] * 1000000 / p.mfps; f->details.video.width = p.sw; f->details.video.height = p.sh; (void)any; return 1;
}
