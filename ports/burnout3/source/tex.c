// Картинки: DXT Xbox -> ETC1 / ETC1A4 (в 4–8 раз меньше памяти и быстрее чтение), остальное -> 565 / RGBA8. Строки лежат сверху вниз, поэтому v = 1 - v игры.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "tex.h"
#include "sys.h"
int b3_tex_room(void);
int b3_tex_max = 256; // крупнее на экране 400x240 не видно
static u8 mort[64]; static const u8 big[8] = { 8, 17, 29, 42, 60, 80, 106, 183 }, lil[8] = { 2, 5, 9, 13, 18, 24, 33, 47 };
void b3tex_init(void) { for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) mort[y * 8 + x] = (x & 1) | (y & 1) << 1 | (x & 2) << 1 | (y & 2) << 2 | (x & 4) << 2 | (y & 4) << 3; }
static inline int cl(int v, int m) { return v < 0 ? 0 : v > m ? m : v; }

// ---------- блок 4x4 -> ETC1 ----------
static u64 etc1(const u8 (*p)[4])
{
    int q[4][3]; for (int k = 0; k < 4; k++) { const u8 (*a)[4] = p + (k & 1) * 2 + (k >> 1) * 8; for (int i = 0; i < 3; i++) q[k][i] = a[0][i] + a[1][i] + a[4][i] + a[5][i]; }
    int dv = 0, dh = 0; for (int i = 0; i < 3; i++) { int a = q[0][i] + q[2][i] - q[1][i] - q[3][i], b = q[0][i] + q[1][i] - q[2][i] - q[3][i]; dv += a < 0 ? -a : a; dh += b < 0 ? -b : b; }
    int flip = dh > dv, c[2][3], base[2][3], diff = 1; for (int i = 0; i < 3; i++) { int a = q[0][i] + q[flip ? 1 : 2][i], b = q[flip ? 2 : 1][i] + q[3][i]; c[0][i] = (a * 31 + 1020) / 2040; c[1][i] = (b * 31 + 1020) / 2040; int d = c[1][i] - c[0][i]; if (d < -4 || d > 3) diff = 0; }
    u32 hi, lo = 0; if (diff) { hi = 2; for (int i = 0; i < 3; i++) { hi |= (u32)(c[0][i] << 3 | ((c[1][i] - c[0][i]) & 7)) << (24 - 8 * i); for (int s = 0; s < 2; s++) base[s][i] = c[s][i] << 3 | c[s][i] >> 2; } }
    else { hi = 0; for (int i = 0; i < 3; i++) { int a = q[0][i] + q[flip ? 1 : 2][i], b = q[flip ? 2 : 1][i] + q[3][i], e = (a * 15 + 1020) / 2040, f = (b * 15 + 1020) / 2040; hi |= (u32)(e << 4 | f) << (24 - 8 * i); base[0][i] = e * 17; base[1][i] = f * 17; } }
    int d[16], m[2] = { 0, 0 }; for (int k = 0; k < 16; k++) { int s = flip ? k >> 3 : (k >> 1) & 1; int v = (2 * (p[k][0] - base[s][0]) + 5 * (p[k][1] - base[s][1]) + (p[k][2] - base[s][2])) >> 3; d[k] = v; if (v < 0) v = -v; if (v > m[s]) m[s] = v; }
    int cw[2], mid[2]; for (int s = 0; s < 2; s++) { int t = 0; while (t < 7 && m[s] > (big[t] + big[t + 1]) / 2) t++; cw[s] = t; mid[s] = (big[t] + lil[t]) / 2; } hi |= cw[0] << 5 | cw[1] << 2 | flip;
    for (int k = 0; k < 16; k++) { int s = flip ? k >> 3 : (k >> 1) & 1, v = d[k], b = (k & 3) * 4 + (k >> 2); if (v < 0) { lo |= 0x10000u << b; v = -v; } if (v > mid[s]) lo |= 1u << b; }
    return (u64)hi << 32 | lo;
}
// ---------- DXT ----------
static void dxt_block(const u8 *b, int type, u8 (*o)[4])
{
    const u8 *c = type == 1 ? b : b + 8; int a = c[0] | c[1] << 8, d = c[2] | c[3] << 8; u8 p[4][4]; for (int k = 0; k < 2; k++) { int v = k ? d : a; p[k][0] = (v >> 11) * 527 + 23 >> 6; p[k][1] = (v >> 5 & 63) * 259 + 33 >> 6; p[k][2] = (v & 31) * 527 + 23 >> 6; p[k][3] = 255; }
    if (type != 1 || a > d) { for (int i = 0; i < 3; i++) p[2][i] = (2 * p[0][i] + p[1][i]) / 3, p[3][i] = (p[0][i] + 2 * p[1][i]) / 3; p[2][3] = p[3][3] = 255; } else { for (int i = 0; i < 3; i++) p[2][i] = (p[0][i] + p[1][i]) / 2, p[3][i] = p[2][i]; p[2][3] = 255; p[3][3] = 0; }
    u32 x; memcpy(&x, c + 4, 4); for (int k = 0; k < 16; k++, x >>= 2) memcpy(o[k], p[x & 3], 4);
    if (type == 3) for (int k = 0; k < 16; k++) o[k][3] = (b[k >> 1] >> ((k & 1) * 4) & 15) * 17;
    if (type == 5) { int e = b[0], f = b[1], t[8] = { e, f }; if (e > f) for (int i = 1; i < 7; i++) t[i + 1] = ((7 - i) * e + i * f) / 7; else { for (int i = 1; i < 5; i++) t[i + 1] = ((5 - i) * e + i * f) / 5; t[6] = 0; t[7] = 255; } u64 y = 0; memcpy(&y, b + 2, 6); for (int k = 0; k < 16; k++, y >>= 3) o[k][3] = t[y & 7]; }
}
static void block_at(const u8 *s, int type, int bw, int bh, int bx, int by, int half, u8 (*o)[4]) // half – берём вдвое меньше: среднее из 2x2
{
    int bs = type == 1 ? 8 : 16; if (!half) { dxt_block(s + (by * bw + bx) * bs, type, o); return; }
    u8 t[16][4]; for (int k = 0; k < 4; k++) { int X = bx * 2 + (k & 1), Y = by * 2 + (k >> 1); if (X >= bw) X = bw - 1; if (Y >= bh) Y = bh - 1; dxt_block(s + (Y * bw + X) * bs, type, t);
        for (int y = 0; y < 2; y++) for (int x = 0; x < 2; x++) { u8 *q = o[(y + (k >> 1) * 2) * 4 + x + (k & 1) * 2]; const u8 (*a)[4] = t + y * 8 + x * 2; for (int i = 0; i < 4; i++) q[i] = (a[0][i] + a[1][i] + a[4][i] + a[5][i] + 2) >> 2; } }
}
unsigned b3_tex_us, b3_tex_n;
// Большая картинка переводится до 70 мс, и кадр всё это время стоял. Поэтому сразу делаем только мелкие размеры, а крупные доделывает поток на ядре 1: картинка станет чётче через несколько кадров.
enum { FREE, WAIT, WORK, DONE, STOP }; typedef struct { b3tex_t *t; u8 *src; u64 *data; int type, w, h, ow, oh, lv, alpha, half, more, upto; u32 size, no; volatile int st; } job_t;
#define JOBS 48
static job_t jobs[JOBS]; static LightLock jl = 1; static LightEvent je; static Thread jt; static u32 job_no, job_mem;
static int levels(const job_t *j, int from, int to) // размеры from..to; 0 – задание отменили
{
    int bs = j->type == 1 ? 8 : 16, lw = j->w, lh = j->h, dw = j->ow, dh = j->oh; const u8 *l = j->src; u64 *o = j->data;
    for (int k = 0; k <= to; k++)
    {
        int W = lw / 4, H = lh / 4, small = j->half || (j->more && k), alpha = j->alpha; if (j->more && k) l = j->src, W = j->w / 4, H = j->h / 4;
        if (k < from) o += dw / 4 * (dh / 4) * (1 + alpha); else for (int ty = 0; ty < dh / 4; ty += 2) { if (j->st == STOP) return 0; for (int tx = 0; tx < dw / 4; tx += 2) for (int b = 0; b < 4; b++) {
            u8 px[16][4]; block_at(l, j->type, W, H, tx + (b & 1), ty + (b >> 1), small, px); if (alpha) { u64 a = 0; for (int i = 0; i < 16; i++) a |= (u64)(px[i][3] >> 4) << (((i & 3) * 4 + (i >> 2)) * 4); *o++ = a; } *o++ = etc1(px); } }
        l += W * H * bs; lw /= 2; lh /= 2; dw /= 2; dh /= 2;
    }
    return 1;
}
static void worker(void *a)
{
    for (;;)
    {
        job_t *j = 0; LightLock_Lock(&jl); for (int i = 0; i < JOBS; i++) if (jobs[i].st == WAIT && (!j || (int)(jobs[i].no - j->no) < 0)) j = &jobs[i]; if (j) j->st = WORK; LightLock_Unlock(&jl);
        if (!j) { LightEvent_Wait(&je); continue; } if (levels(j, 0, j->upto)) svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)j->data, j->size); LightLock_Lock(&jl); j->st = DONE; LightLock_Unlock(&jl);
    }
}
static void job_free(job_t *j) { free(j->src); j->src = 0; job_mem -= j->size; j->st = FREE; }
void b3tex_cancel(b3tex_t *t) // картинку сейчас удалят: поток больше не должен в неё писать
{
    for (int i = 0; i < JOBS; i++) { job_t *j = &jobs[i]; if (j->st == FREE || j->t != t) continue; LightLock_Lock(&jl); int wait = j->st == WORK; if (wait) j->st = STOP; else j->st = DONE; LightLock_Unlock(&jl); while (j->st != DONE) svcSleepThread(50000); job_free(j); }
}
int b3tex_pump(void) { int n = 0; for (int i = 0; i < JOBS; i++) if (jobs[i].st == DONE) { jobs[i].t->tex.minLevel = 0; job_free(&jobs[i]); n++; } return n; } // раз в кадр: готовые картинки показываем целиком
static int later(const job_t *now, const void *src, u32 bytes, int from) // отложить размеры 0..from-1
{
    job_t *j = 0; for (int i = 0; i < JOBS && !j; i++) if (jobs[i].st == FREE) j = &jobs[i]; if (!j || job_mem + now->size > 1024 << 10) return 0;
    if (!jt) { LightEvent_Init(&je, RESET_ONESHOT); jt = threadCreate(worker, 0, 0x2000, 0x3F, 1, true); if (!jt) return 0; }
    u8 *c = malloc(bytes); if (!c) return 0; memcpy(c, src, bytes); LightLock_Lock(&jl); *j = *now; j->src = c; j->upto = from - 1; j->no = job_no++; job_mem += j->size; __dsb(); j->st = WAIT; LightLock_Unlock(&jl); LightEvent_Signal(&je); return 1;
}
void b3tex_dxt(b3tex_t *t, int type, int w, int h, const void *src)
{
    u64 t0 = svcGetSystemTick(); int nv = type >> 8 & 255, bs, half = 0; const u8 *s = src; type &= 255; bs = type == 1 ? 8 : 16; if (nv < 1) nv = 1; t->us = t->vs = 1; t->ok = 0;
    while ((w > b3_tex_max || h > b3_tex_max) && nv > 1 && w >= 16 && h >= 16) { s += (w / 4) * (h / 4) * bs; w /= 2; h /= 2; nv--; } int bw = w / 4 ? w / 4 : 1, bh = h / 4 ? h / 4 : 1, ow = w, oh = h; if ((w > b3_tex_max || h > b3_tex_max) && w >= 16 && h >= 16) half = 1, ow /= 2, oh /= 2, nv = 1;
    if (ow < 8 || oh < 8) { static u8 big_[64 * 1024]; if (w * h * 4 > (int)sizeof big_) return; for (int y = 0; y < bh; y++) for (int x = 0; x < bw; x++) { u8 b[16][4]; dxt_block(s + (y * bw + x) * bs, type, b); for (int k = 0; k < 16; k++) { int X = x * 4 + (k & 3), Y = y * 4 + (k >> 2); if (X < w && Y < h) memcpy(big_ + (Y * w + X) * 4, b[k], 4); } } int W = t->w, H = t->h; b3tex_rgba(t, w, h, big_, 0); t->w = W; t->h = H; return; }
    int alpha = type != 1; if (!alpha) for (int i = 0; i < bw * bh && !alpha; i++) { const u8 *b = s + i * 8; if ((b[0] | b[1] << 8) <= (b[2] | b[3] << 8)) { u32 x; memcpy(&x, b + 4, 4); if (x & x >> 1 & 0x55555555) alpha = 1; } }
    int lv = 0; while (lv + 1 < nv && ow >> (lv + 1) >= 8 && oh >> (lv + 1) >= 8) lv++;
    int more = !lv && !half && type != 1 && ow >= 64 && oh >= 64; lv += more; // шрифты и значки меню: игра хранит один размер, а на экране они вдвое меньше – делаем половинный сами
    C3D_TexInitParams tp = { ow, oh, lv, alpha ? GPU_ETC1A4 : GPU_ETC1, GPU_TEX_2D, false }; if (!C3D_TexInitWithParams(&t->tex, NULL, tp) && !(b3_tex_room() && C3D_TexInitWithParams(&t->tex, NULL, tp))) { b3_print("картинка %dx%d: нет памяти", ow, oh); return; }
    job_t now = { .t = t, .src = (u8 *)s, .data = t->tex.data, .type = type, .w = w, .h = h, .ow = ow, .oh = oh, .lv = lv, .alpha = alpha, .half = half, .more = more, .size = t->tex.size }; int from = 0; while (from < lv && (ow >> from) * (oh >> from) > 32 * 32) from++;
    u32 bytes = 0; for (int k = 0, a = w / 4, b = h / 4; k < (more ? 1 : lv + 1); k++, a /= 2, b /= 2) bytes += a * b * bs; levels(&now, from, lv); if (from) { svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)t->tex.data, C3D_TexCalcTotalSize(t->tex.size, t->tex.maxLevel)); if (later(&now, s, bytes, from)) t->tex.minLevel = from; else levels(&now, 0, from - 1); }
    svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)t->tex.data, C3D_TexCalcTotalSize(t->tex.size, t->tex.maxLevel)); t->pw = ow; t->ph = oh; t->ok = 1; b3_tex_us += (unsigned)((svcGetSystemTick() - t0) / 268); b3_tex_n++;
}
void b3tex_rgba(b3tex_t *t, int w, int h, const void *src, int bgra)
{
    const u8 *s = src; int pw = w, ph = h, W = 8, H = 8, pot = !(w & (w - 1)) && !(h & (h - 1)); t->ok = 0; if (w < 1 || h < 1) return;
    if (!pot && w >= 512 && h >= 300) pw = 400, ph = 240; while (pw > b3_tex_max * 2) pw /= 2; while (ph > b3_tex_max * 2) ph /= 2; if (pot) { if (pw < 8) pw = 8; if (ph < 8) ph = 8; } while (W < pw) W *= 2; while (H < ph) H *= 2;
    int alpha = 0; for (int i = 0; i < w * h && !alpha; i++) alpha = s[i * 4 + 3] < 250; int small = alpha || pw * ph <= 64 * 64;
    int etc = alpha && pw * ph >= 128 * 64, r = bgra ? 2 : 0, b = 2 - r, by = H - ph, box = pw * 2 <= w && ph * 2 <= h; // большие с прозрачностью – ETC1A4: вчетверо меньше RGBA8
    int fm = etc ? GPU_ETC1A4 : small ? GPU_RGBA8 : GPU_RGB565; if (!C3D_TexInit(&t->tex, W, H, fm) && !(b3_tex_room() && C3D_TexInit(&t->tex, W, H, fm))) { b3_print("картинка %dx%d: нет памяти", W, H); return; } memset(t->tex.data, 0, t->tex.size); u64 *e = t->tex.data;
    #define PIX(c, x, y) do { const u8 *a = s + ((y) * h / ph * w + (x) * w / pw) * 4, *d = a + w * 4; if (box) for (int i = 0; i < 4; i++) c[i] = (a[i] + a[i + 4] + d[i] + d[i + 4] + 2) >> 2; else for (int i = 0; i < 4; i++) c[i] = a[i]; } while (0)
    if (etc) for (int ty = 0; ty < H; ty += 8) for (int tx = 0; tx < W; tx += 8) for (int k = 0; k < 4; k++) {
        u8 px[16][4]; u64 a = 0; for (int i = 0; i < 16; i++) { int x = tx + (k & 1) * 4 + (i & 3), y = ty + (k >> 1) * 4 + (i >> 2) - by, c[4]; if (y < 0) y = 0; if (x >= pw) x = pw - 1; PIX(c, x, y); px[i][0] = c[r]; px[i][1] = c[1]; px[i][2] = c[b]; px[i][3] = c[3]; a |= (u64)(c[3] >> 4) << (((i & 3) * 4 + (i >> 2)) * 4); }
        *e++ = a; *e++ = etc1(px); }
    else for (int y = 0; y < ph; y++) for (int x = 0; x < pw; x++) {
        int c[4]; PIX(c, x, y); int Y = y + by, at = (Y >> 3) * (W >> 3) * 64 + (x >> 3) * 64 + mort[(Y & 7) * 8 + (x & 7)];
        if (small) ((u32 *)t->tex.data)[at] = (u32)c[r] << 24 | c[1] << 16 | c[b] << 8 | c[3]; else ((u16 *)t->tex.data)[at] = (c[r] >> 3) << 11 | (c[1] >> 2) << 5 | c[b] >> 3;
    }
    svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)t->tex.data, t->tex.size); t->pw = pw; t->ph = ph; t->us = (float)pw / W; t->vs = (float)ph / H; t->ok = 1;
}
// ---------- снимки для проверки без окна: shots.txt = «каждые N кадров, сколько, с какого кадра» ----------
extern unsigned gl_frames; FILE *b3_fopen(const char *, const char *);
void b3_shot(void)
{
    static int every = -1, left, from, n; if (every < 0) { every = 0; FILE *f = b3_fopen("shots.txt", "r"); if (f) { if (fscanf(f, "%d %d %d", &every, &left, &from) < 1) every = 0; fclose(f); } }
    if (!every || !left || (int)gl_frames < from || gl_frames % every) return; left--; gspWaitForVBlank(); gspWaitForVBlank(); static u8 o[54 + 800 * 240 * 3]; u16 h, w; u8 *fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &h, &w); if (!fb || !w || !h || w > 800 || h > 240) return;
    u32 sz = (u32)w * h * 3, v; memset(o, 0, 54); o[0] = 'B'; o[1] = 'M'; v = 54 + sz; memcpy(o + 2, &v, 4); o[10] = 54; o[14] = 40; v = w; memcpy(o + 18, &v, 4); v = h; memcpy(o + 22, &v, 4); o[26] = 1; o[28] = 24;
    GSPGPU_InvalidateDataCache(fb, sz); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) memcpy(o + 54 + (y * w + x) * 3, fb + (x * h + y) * 3, 3);
    char b[40]; snprintf(b, sizeof b, "shot%03d.bmp", n++); FILE *f = b3_fopen(b, "wb"); if (f) { fwrite(o, 1, 54 + sz, f); fclose(f); b3_print("СНИМОК %s: кадр %u (%ux%u)", b, gl_frames, w, h); }
}
