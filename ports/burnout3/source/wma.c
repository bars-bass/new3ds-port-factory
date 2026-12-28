// Музыка, диджей, звук роликов: вместо разбора WMA на консоли – файлы .ima (IMA ADPCM), которые music.py сделал на ПК из банков .xwb. С SD читаем по 16 КБ.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <3ds.h>
#include "platform/xbox/xwma.h"
void b3_print(const char *, ...); FILE *b3_fopen(const char *, const char *);
#define BLK 1024
#define BUF (16 * BLK)
struct XWma { FILE *f; u32 start, left, frames, rate, ch, have, at; int n, pos; u8 buf[BUF]; s16 pcm[4100 * 2]; }; // pcm – отсчёты одного блока, всегда две стороны
XWma *b3_wma_open(const char *src, long pos)
{
    char p[256]; int n = snprintf(p, sizeof p, "%s", src); if (n < 4 || n > 250) return NULL; strcpy(p + n - 4, ".ima"); FILE *f = b3_fopen(p, "rb"); if (!f) { b3_print("МУЗЫКА: нет %s – нужен music.py", p); return NULL; } setvbuf(f, NULL, _IONBF, 0);
    static u32 h[2 + 6 * 64]; u32 got = fread(h, 1, sizeof h, f), c = got > 8 && h[0] == 0x33414D49 ? h[1] : 0, *e = 0; for (u32 i = 0; i < c && i < 64; i++) if (h[2 + 6 * i] == (u32)pos) e = h + 2 + 6 * i;
    XWma *w = e ? calloc(1, sizeof *w) : NULL; if (!w || !e[2]) { b3_print("МУЗЫКА: %s, место %ld: %s", p, pos, e ? "пусто или нет памяти" : "нет такой волны"); free(w); fclose(f); return NULL; }
    w->f = f; w->start = e[1]; w->left = e[2]; w->frames = e[3]; w->rate = e[4]; w->ch = e[5]; fseek(f, w->start, SEEK_SET); b3_print("МУЗЫКА: %s, место %ld: %lu отсчётов, %lu Гц, каналов %lu", p, pos, w->frames, w->rate, w->ch); return w;
}
static const s16 step[89] = { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };
static const s8 adj[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
static inline int next(int *p, int *k, int v) { int s = step[*k], d = s >> 3; if (v & 4) d += s; if (v & 2) d += s >> 1; if (v & 1) d += s >> 2; int x = v & 8 ? *p - d : *p + d; if (x > 32767) x = 32767; if (x < -32768) x = -32768; *p = x; int i = *k + adj[v & 7]; *k = i < 0 ? 0 : i > 88 ? 88 : i; return x; }
static int block(XWma *w) // следующий блок -> pcm; 0 – конец
{
    if (w->at >= w->have) { u32 n = w->left < BUF ? w->left : BUF; if (!n) return 0; n = fread(w->buf, 1, n, w->f) / BLK * BLK; if (!n) { w->left = 0; return 0; } w->left -= n; w->have = n; w->at = 0; }
    const u8 *b = w->buf + w->at; w->at += BLK; s16 *o = w->pcm;
    if (w->ch == 2)
    {
        for (int c = 0; c < 2; c++) { int p = (s16)(b[c * 4] | b[c * 4 + 1] << 8), k = b[c * 4 + 2] > 88 ? 88 : b[c * 4 + 2], t = 1; o[c] = p; for (const u8 *q = b + 8 + c * 4; q < b + BLK; q += 8) for (int i = 0; i < 4; i++) { o[t++ * 2 + c] = next(&p, &k, q[i] & 15); o[t++ * 2 + c] = next(&p, &k, q[i] >> 4); } } w->n = 1017;
    }
    else // моно 24 кГц -> две стороны 48 кГц: между отсчётами – среднее
    {
        int p = (s16)(b[0] | b[1] << 8), k = b[2] > 88 ? 88 : b[2], l = p, t = 0; w->n = 0; o[0] = o[1] = p; t = 1; for (const u8 *q = b + 4; q < b + BLK; q++) for (int i = 0; i < 2; i++) { int x = next(&p, &k, i ? *q >> 4 : *q & 15), m = (l + x) >> 1; l = x; o[t * 2] = o[t * 2 + 1] = m; t++; o[t * 2] = o[t * 2 + 1] = x; t++; } w->n = t;
    }
    w->pos = 0; return 1;
}
void xwma_info(const XWma *w, int *r, int *c) { *r = w->ch == 1 ? w->rate * 2 : w->rate; *c = 2; }
int xwma_read(XWma *w, int16_t *o, int f) { int n = 0; while (n < f) { if (w->pos >= w->n && !block(w)) break; int k = w->n - w->pos; if (k > f - n) k = f - n; memcpy(o + n * 2, w->pcm + w->pos * 2, k * 4); w->pos += k; n += k; } return n; }
int xwma_rewind(XWma *w) { return 0; } void xwma_close(XWma *w) { if (w) { fclose(w->f); free(w); } }
void xwma_prog_avail(XWma *w, size_t n) {} size_t xwma_prog_leido(const XWma *w) { return 0; } const char *xwma_error(void) { return "нет музыки"; }
// Части порта для Vita, которые на 3DS не нужны: заставка, трофеи, диагностика по сети и карте.
int b3_intro_video(void *a) { return 0; } void banco_sd(void) {} void depura_red_linea(const char *a, int n) {} void heapprof_tick(void) {} void trofeos_iniciar(void) {} void trofeos_tick(void) {}
