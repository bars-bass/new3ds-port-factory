// Сжатые файлы игры (squeeze.py): блоки по 64 КБ, каждый – LZ4, как есть или пустой (то, что порт не читает: звук в .xwb, кадры в .xmv).
// Файл: 'B3Z1', настоящий размер, число блоков, вырезано байт; затем концы блоков в файле (u32). Имя то же, игра разницы не видит.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <3ds.h>
#include "lz4.h"
#include "pack.h"
#define BLK 65536u
void b3_print(const char *, ...);
struct pk { int fd, told; u32 size, n, pos, cur, at, *end; u8 *in, *out; char name[40]; };
u32 pk_stat[4]; // байт с карты, байт игре, микросекунд чтения и распаковки
int pk_may(const char *p) { const char *e = strrchr(p, '.'); static const char *x[] = { ".dat", ".xwb", ".xmv", ".etv", ".bgd", ".bgv", ".btv", ".txd", ".bin" }; if (e) for (int i = 0; i < 9; i++) if (!strcasecmp(e, x[i])) return 1; return 0; }
static int head(const char *p, u32 *h) { if (!pk_may(p)) return -1; int d = open(p, O_RDONLY); if (d < 0) return -1; if (read(d, h, 16) == 16 && h[0] == 0x315A3342) return d; close(d); return -1; }
long pk_size(const char *p) { u32 h[4]; int d = head(p, h); if (d < 0) return -1; close(d); return h[1]; }
pk_t *pk_open(const char *p)
{
    u32 h[4]; int d = head(p, h); if (d < 0) return NULL; pk_t *k = calloc(1, sizeof *k); if (k && h[2] == (h[1] + BLK - 1) / BLK) k->end = malloc((h[2] + 1) * 4);
    if (!k || !k->end || read(d, k->end + 1, h[2] * 4) != (int)(h[2] * 4)) { b3_print("СЖАТЫЙ ФАЙЛ: %s не открылся", p); close(d); if (k) free(k->end); free(k); return NULL; }
    k->end[0] = 16 + h[2] * 4; k->at = k->end[0]; k->fd = d; k->size = h[1]; k->n = h[2]; k->cur = ~0u; size_t l = strlen(p); snprintf(k->name, sizeof k->name, "%s", l > 39 ? p + l - 39 : p); return k;
}
static int block(pk_t *k, u32 b, u8 *o) // блок b -> o (целиком)
{
    u32 a = k->end[b], z = k->end[b + 1] - a, n = b + 1 < k->n ? BLK : k->size - b * BLK; if (!z) { memset(o, 0, n); if (!k->told++) b3_print("СЖАТЫЙ ФАЙЛ: %s, прочитано вырезанное место, блок %lu из %lu", k->name, b, k->n); return 1; }
    if (z > n || !k->in && !(k->in = malloc(BLK))) return 0; u64 t0 = svcGetSystemTick(); if (k->at != a && lseek(k->fd, a, SEEK_SET) != (off_t)a) return 0; u8 *to = z == n ? o : k->in;
    if (read(k->fd, to, z) != (int)z) { k->at = ~0u; return 0; } k->at = a + z; u64 t1 = svcGetSystemTick(); int ok = z == n || LZ4_decompress_safe((char *)to, (char *)o, z, n) == (int)n; u64 t2 = svcGetSystemTick();
    pk_stat[0] += z; pk_stat[1] += n; pk_stat[2] += (t1 - t0) / 268; pk_stat[3] += (t2 - t1) / 268; if (!ok) b3_print("СЖАТЫЙ ФАЙЛ: %s, блок %lu испорчен", k->name, b); return ok;
}
int pk_read(void *v, char *p, int n)
{
    pk_t *k = v; int got = 0; if (k->pos >= k->size) return 0; if ((u32)n > k->size - k->pos) n = k->size - k->pos;
    while (n > 0)
    {
        u32 b = k->pos / BLK, o = k->pos % BLK, l = b + 1 < k->n ? BLK : k->size - b * BLK, m = l - o < (u32)n ? l - o : (u32)n;
        if (b != k->cur && m == l) { if (!block(k, b, (u8 *)p)) break; } // блок нужен весь: сразу на место
        else { if (b != k->cur) { if (!k->out && !(k->out = malloc(BLK))) break; k->cur = ~0u; if (!block(k, b, k->out)) break; k->cur = b; } memcpy(p, k->out + o, m); }
        p += m; n -= m; got += m; k->pos += m;
    }
    return got ? got : -1;
}
fpos_t pk_seek(void *v, fpos_t o, int w) { pk_t *k = v; long q = w == SEEK_SET ? o : w == SEEK_CUR ? (long)k->pos + o : (long)k->size + o; if (q < 0) return -1; return k->pos = q; }
int pk_close(void *v) { pk_t *k = v; close(k->fd); free(k->end); free(k->in); free(k->out); free(k); return 0; }
static int rd(void *k, char *p, _READ_WRITE_BUFSIZE_TYPE n) { return pk_read(k, p, (int)n); }
FILE *pk_file(const char *p) { pk_t *k = pk_open(p); if (!k) return NULL; FILE *f = funopen(k, rd, NULL, pk_seek, pk_close); if (!f) { pk_close(k); return NULL; } setvbuf(f, NULL, _IONBF, 0); return f; }
