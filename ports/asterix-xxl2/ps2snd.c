// Звук PS2 -> ПК: раскодировка PS-ADPCM и запись IMA ADPCM блоками RenderWare Audio (36 байт на канал, 64 отсчёта).
#include <stdint.h>
#include <stdlib.h>
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
static const int F0[5] = {0, 60, 115, 98, 122}, F1[5] = {0, 0, -52, -55, -60};
static inline int c16(int v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }
API void vag(const uint8_t *s, int frames, int16_t *o) {
  int a = 0, b = 0;
  for (int f = 0; f < frames; f++, s += 16) {
    int sh = s[0] & 15, k = s[0] >> 4; if (k > 4) k = 0; if (sh > 12) sh = 9;
    for (int i = 0; i < 28; i++) { int n = s[2 + i / 2] >> (i & 1 ? 4 : 0) & 15; int v = c16(((int16_t)(n << 12) >> sh) + ((a * F0[k] + b * F1[k] + 32) >> 6)); b = a; a = v; *o++ = v; }
  }
}
static int ST[89]; static const int IX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
static void init(void) { static const short t[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767}; for (int i = 0; i < 89; i++) ST[i] = t[i]; }
static int64_t blk(const int16_t *x, int ch, int i, uint8_t *n, int *end) {     // шаг как в игре: s*(2q+1)>>3
  int p = x[0]; int64_t e = 0;
  for (int k = 0; k < 64; k++) {
    int s = ST[i], t = k < 63 ? x[(k + 1) * ch] : p, d = t - p, sg = d < 0; if (sg) d = -d;
    int q = d * 4 / s; if (q > 7) q = 7; int v = s * (2 * q + 1) >> 3; p = c16(sg ? p - v : p + v); i += IX[q]; i = i < 0 ? 0 : i > 88 ? 88 : i; n[k] = q | sg << 3; if (k < 63) e += (int64_t)(t - p) * (t - p);
  }
  *end = i; return e;
}
API void ima(const int16_t *x, int blocks, int ch, uint8_t *o) {                // x: отсчёты каналов вперемежку, o: blocks*36*ch
  init(); int last[2] = {0, 0};
  for (int b = 0; b < blocks; b++, x += 64 * ch, o += 36 * ch) for (int c = 0; c < ch; c++) {
    uint8_t n[64], m[64]; int64_t best = INT64_MAX; int bi = 0, be = 0;
    for (int t = -8; t <= 8; t += 2) { int i = last[c] + t, e; if (!b) i = (t + 8) * 5; if (i < 0 || i > 88) continue; int64_t r = blk(x + c, ch, i, m, &e); if (r < best) { best = r; bi = i; be = e; __builtin_memcpy(n, m, 64); } }
    last[c] = be; uint8_t *h = o + 4 * c; h[0] = x[c]; h[1] = x[c] >> 8; h[2] = bi; h[3] = 0;
    for (int w = 0; w < 8; w++) for (int j = 0; j < 4; j++) o[4 * ch * (w + 1) + 4 * c + j] = n[w * 8 + j * 2] | n[w * 8 + j * 2 + 1] << 4;
  }
}
