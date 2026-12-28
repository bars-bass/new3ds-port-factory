// Сжатые файлы игры (tools/squeeze.py): блоки по 64 КБ, каждый – LZ4 или как есть. Игра разницы не видит: имя, размер и место чтения прежние.
// Файл: 'B3Z1', настоящий размер, число блоков, 0; затем концы блоков в файле (u32). Приём и формат – из порта Burnout 3.
#ifdef __3DS__
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"
#include "lz4.h"
#define BLK 65536u
typedef struct { FILE* f; u32 size, n, pos, cur, at, *end; u8 *in, *out; } Pk;
static int may_(const char* p) { const char* e = strrchr(p, '.'); return e && (!strcasecmp(e, ".kwn") || !strcasecmp(e, ".rws")); }
u32 pk_size(const char* p) { u32 h[4]; if (!may_(p)) return 0; FILE* f = fopen(p, "rb"); if (!f) return 0; int ok = fread(h, 1, 16, f) == 16 && h[0] == 0x315A3342; fclose(f); return ok ? h[1] : 0; }
static int block_(Pk* k, u32 b, u8* o) { u32 a = k->end[b], z = k->end[b + 1] - a, n = b + 1 < k->n ? BLK : k->size - b * BLK; if (z > n) return 0; if (k->at != a && fseek(k->f, a, SEEK_SET)) return 0; u8* to = z == n ? o : k->in;
  if (fread(to, 1, z, k->f) != z) { k->at = ~0u; return 0; } k->at = a + z; int ok = z == n || LZ4_decompress_safe((char*)to, (char*)o, z, n) == (int)n; if (!ok) LOG("сжатый файл: блок %u испорчен", b); return ok; }
static int rd_(void* v, char* p, _READ_WRITE_BUFSIZE_TYPE n0) { Pk* k = v; u32 n = n0, got = 0; if (k->pos >= k->size) return 0; if (n > k->size - k->pos) n = k->size - k->pos;
  while (n) { u32 b = k->pos / BLK, o = k->pos % BLK, l = b + 1 < k->n ? BLK : k->size - b * BLK, m = l - o < n ? l - o : n;
    if (b != k->cur && m == l) { if (!block_(k, b, (u8*)p)) break; } else { if (b != k->cur) { k->cur = ~0u; if (!block_(k, b, k->out)) break; k->cur = b; } memcpy(p, k->out + o, m); }
    p += m; n -= m; got += m; k->pos += m; }
  return got ? (int)got : -1; }
static fpos_t sk_(void* v, fpos_t o, int w) { Pk* k = v; long q = w == SEEK_SET ? o : w == SEEK_CUR ? (long)k->pos + o : (long)k->size + o; if (q < 0) return -1; return k->pos = q; }
static int cl_(void* v) { Pk* k = v; fclose(k->f); free(k->end); free(k->in); free(k->out); free(k); return 0; }
int pk_last;      // последний открытый файл сжат: свой буфер в 64 КБ у него уже есть
FILE* pk_open(const char* p) { pk_last = 0; FILE* f = fopen(p, "rb"); u32 h[4]; if (!f || !may_(p)) return f; if (fread(h, 1, 16, f) != 16 || h[0] != 0x315A3342 || h[2] != (h[1] + BLK - 1) / BLK) { rewind(f); return f; }
  Pk* k = calloc(1, sizeof *k); if (k) { k->end = malloc((h[2] + 1) * 4); k->in = malloc(BLK); k->out = malloc(BLK); } if (!k || !k->end || !k->in || !k->out || fread(k->end + 1, 4, h[2], f) != h[2]) { LOG("сжатый файл не открылся: %s", p); fclose(f); if (k) { free(k->end); free(k->in); free(k->out); free(k); } return 0; }
  k->end[0] = 16 + h[2] * 4; k->at = k->end[0]; k->f = f; k->size = h[1]; k->n = h[2]; k->cur = ~0u; setvbuf(f, 0, _IONBF, 0); FILE* g = funopen(k, rd_, 0, sk_, cl_); if (!g) { cl_(k); return 0; }
  setvbuf(g, 0, _IONBF, 0); pk_last = 1; return g; }      // без буфера stdio: на таком файле каждый fseek его выбрасывает, и блок распаковывался заново на каждые несколько байт (загрузка меню – 60 с вместо 2)
#else
#include <stdio.h>
int pk_last; FILE* pk_open(const char* p) { return fopen(p, "rb"); }
unsigned pk_size(const char* p) { return 0; }
#endif
