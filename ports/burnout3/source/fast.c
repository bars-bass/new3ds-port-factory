// Самые дорогие по замеру функции игры, написанные под ARM11: у чипа нет NEON, деление – 15 тактов, сравнение дробных стоит дорого.
#define XB_EN_VITA // те же правила доступа к памяти игры, что у её функций
#define XB_ESTATICO
#define B3_SIN_ANILLO
#define B3_COLA_FUERA
#include <math.h>
#include <string.h>
#include "decomp/decomp.h"
#include "decomp/lift.h"
#include "decomp/sin_modulo/colision_rapida.h"
#define PT(a) ((const float *)(0x14000000u + ((a) & 0x03FFFFFFu)))
// 0x1B2790: восемь углов коробки против шести плоскостей камеры. Четыре плоскости лежат столбцами с +0x20, ещё две – строками с +0
static inline void plane(const float *pl, int k, float *n) { if (k < 4) { n[0] = pl[8 + k]; n[1] = pl[12 + k]; n[2] = pl[16 + k]; n[3] = pl[20 + k]; } else memcpy(n, pl + 4 * (k - 4), 16); }
static inline int inside(const float *p, const float *n) { return p[0] * n[0] + p[1] * n[1] + p[2] * n[2] < n[3]; }
uint32_t b3_vis(uint32_t planes, uint32_t pts) { // видно или нет: на плоскость хватает одной точки внутри, начинаем с той, что подошла прошлой плоскости
    const float *pl = PT(planes), *p = PT(pts); float n[4]; int at = 0;
    for (int k = 0; k < 6; k++) { plane(pl, k, n); int i = at; while (!inside(p + 4 * i, n)) if ((i = (i + 1) & 7) == at) return 0; at = i; }
    return 1;
}
uint32_t fn_001B2790(uint32_t planes, uint32_t pts) { // точный ответ: 0 – снаружи, 1 – частично, 2 – целиком внутри
    const float *pl = PT(planes), *p = PT(pts); float n[4]; uint32_t r = 2;
    for (int k = 0; k < 6; k++) {
        plane(pl, k, n); int i, in = inside(p, n);
        if (r == 1 && in) continue;
        for (i = 1; i < 8 && inside(p + 4 * i, n) == in; i++) ;
        if (i < 8) r = 1; else if (!in) return 0;
    }
    return r;
}
// 0x1B2CE0: шар против листа сетки столкновений. Вершины сжаты (три слова по 16 бит), номера вершин – байты; вершина распаковывается один раз на лист
extern const float D_003A2BC8, D_003B1BF0, D_003B1A8C;
typedef uint32_t (*cb_t)(uint32_t, uint32_t);
static struct { float v[256][4]; uint32_t gen[256]; uint8_t side[256]; uint32_t now; } VC[4];
typedef struct { const uint8_t *tab; float o[3], e[4], m, k; } leaf_t;
static uint32_t __attribute__((noinline)) unpack(int t, const leaf_t *l, uint32_t i) {
    const uint16_t *u = (const uint16_t *)(l->tab + i * 6); float *v = VC[t].v[i], x = u[0] * l->k + l->o[0], y = u[1] * l->k + l->o[1], z = u[2] * l->k + l->o[2], dx = x - l->e[0], dy = y - l->e[1], dz = z - l->e[2], m = l->m;
    v[0] = x; v[1] = y; v[2] = z; v[3] = 0; VC[t].gen[i] = VC[t].now;
    uint32_t c = 0; if (dx > m) c = 1; else if (dx < -m) c = 8; if (dy > m) c |= 2; else if (dy < -m) c |= 16; if (dz > m) c |= 4; else if (dz < -m) c |= 32; // с какой стороны от шара вершина
    return VC[t].side[i] = c;
}
#define SIDE(i) (VC[t].gen[i] == VC[t].now ? VC[t].side[i] : unpack(t, &l, i))
static void sphere(int t, leaf_t *l, uint32_t s) { memcpy(l->e, PT(s), 16); l->m = fabsf(l->e[3]) * 1.01f + .01f; if (!++VC[t].now) { memset(VC[t].gen, 0, sizeof VC[t].gen); VC[t].now = 1; } }
uint32_t fn_001B2CE0(uint32_t ball, uint32_t p, uint32_t cb, uint32_t arg) {
    static float scale; if (!scale) scale = D_003B1A8C / D_003B1BF0;
    uint32_t sp = xb_pila_sp, at = U32(p, 0), v4 = U32(p, 4), step = U8(p, 0xD), end = at + U8(p, 0xE) * step, f = 0, res = 0; int t = xb_ctx()->trabajador & 3; leaf_t l = { (const uint8_t *)PT(v4), {}, {}, 0, scale }; float n[4];
    for (int j = 0; j < 3; j++) l.o[j] = S8(p, 0xA + j) * D_003A2BC8;
    sphere(t, &l, ball);
    for (; at < end; at += step) {
        const uint8_t *h = (const uint8_t *)PT(at); uint32_t a = h[0], b = h[1], c = h[2];
        for (int half = 0; ; half++) { // четырёхугольник – два треугольника: 0 1 2 и 2 1 3
            if (!(SIDE(a) & SIDE(b) & SIDE(c)) && col_esfera_tri(VC[t].v[a], VC[t].v[b], VC[t].v[c], l.e, n)) {
                if (!f) f = xb_local(0x100);
                uint8_t *s = (uint8_t *)PT(f); memcpy(s + 0x20, n, 16); memcpy(s + 0x40, n, 16); memcpy(s + 0x50, VC[t].v[a], 16); memcpy(s + 0x60, VC[t].v[b], 16); memcpy(s + 0x70, VC[t].v[c], 16);
                U32(f, 0x90) = at; U32(f, 0x98) = v4; U32(f, 0x94) = 0;
                if (!(uint8_t)XFNV(cb_t, cb)(f + 0x30, arg)) { xb_local_fin(sp); return 0; }
                res = 1; sphere(t, &l, ball); // вызов мог сдвинуть шар
            }
            if (half || h[3] == 0xFF) break;
            a = c; c = h[3];
        }
    }
    xb_local_fin(sp); return res;
}

// ---------- фото постоянных видеочипа ----------
// Поток игры кладёт в кольцо только блоки (по 4 постоянных), которые изменились; видеопоток складывает их по порядку. Если кольцо обогнало видеопоток, b3_k_ok это видит.
extern uint32_t (*nat_shk)[192 * 4]; uint32_t b3_k_now[192 * 4]; static uint32_t k_pos[2048]; static volatile uint32_t k_total; extern unsigned b3_k_lost; unsigned b3_k_lost; void b3_print(const char *, ...);
#define K_WORDS (512u << 10)
void b3_k_put(uint32_t g, uint64_t m)
{
    m &= 0xFFFFFFFFFFFFull; uint32_t n = __builtin_popcountll(m) * 16, p = k_total; if (p % K_WORDS + n > K_WORDS) p += K_WORDS - p % K_WORDS; k_total = p + n; __sync_synchronize(); uint32_t *d = (uint32_t *)nat_shk + p % K_WORDS;
    while (m) { unsigned b = __builtin_ctzll(m); m &= m - 1; memcpy(d, b3_k_now + b * 16, 64); d += 16; } k_pos[g % 2048] = p; __sync_synchronize();
}
int b3_k_ok(uint32_t g) { if (k_total - k_pos[g % 2048] <= K_WORDS) return 1; if (b3_k_lost++ < 5) b3_print("ФОТО: кольцо постоянных обогнало видеопоток"); return 0; }
const uint32_t *b3_k_get(uint32_t g) { return (const uint32_t *)nat_shk + k_pos[g % 2048] % K_WORDS; }
