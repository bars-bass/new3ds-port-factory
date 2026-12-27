// Рисующая часть для ПК без видеокарты и окна: простая программная отрисовка в картинку. Нужна, чтобы отличать ошибку игры от ошибки gfx_pica.c.
// Сборка: GFX=gfx_soft python pc.py ПАПКА. Запуск: XXL_SHOT=ПАПКА XXL_EVERY=секунд – кадры soft_NN.bmp и список вызовов soft_NN.txt.
// Есть: одна картинка на треугольник, цвет вершин, глубина, прозрачность, отсечение краёв, буфер вершин. Нет: света (цвет материала), второго слоя, тумана, целей-текстур
#include "gfx.h"
#include <stdio.h>
#include <math.h>
#include <float.h>
enum { W = 640, H = 480 }; static u32 px_[W * H]; static float zb_[W * H]; static u16 id_[W * H]; static FILE* list_; static int shot_, on_; static u64 next_;
typedef struct { u32 off, type, stream; int on; } El; typedef struct { float x, y, z, w, u, v, c[4]; } Vt;
void gfx_init(u32 w, u32 h) { } void gfx_free(u32 o) { } void gfx_restore(u32 o) { } void gfx_take(u32 o) { } void gfx_blit(u32 s, const s32* a, u32 d, const s32* b, int l) { } void gfx_fill(u32 d, const s32* r, u32 c) { } void gfx_read(u32 o, u32 a, u32 p, u32 f) { }
void gfx_clear(u32 f, u32 col, float z, u32 s) { if (list_) fprintf(list_, "очистка %u до %.3f после вызова %u, цель %s, окно %u %u %u %u\n", f, z, d3.draws, d3.rt == d3.back ? "кадр" : "другая", d3.vp[0], d3.vp[1], d3.vp[2], d3.vp[3]); if (!on_ || d3.rt != d3.back) return; for (int i = 0; i < W * H; i++) { if (f & 1) px_[i] = col; if (f & 2) zb_[i] = z; } }
static int layout(El e[5]) {
  memset(e, 0, 5 * sizeof(El)); int rhw = 0, c0 = d3.tss[0][11] & 7;
  if (d3.decl) { for (u32 p = F(d3.decl, O_DATA), n = F(d3.decl, O_SIZE); n--; p += 8) { u32 us = R8(p + 6), ix = R8(p + 7), k = 9; if ((us == 0 || us == 9) && !ix) { k = 0; rhw = us == 9; } else if (us == 3 && !ix) k = 1; else if (us == 10 && !ix) k = 2; else if (us == 5 && (int)ix == c0) k = 3; if (k < 9) e[k] = (El){R16(p + 2), R8(p + 4), R16(p), 1}; } return rhw; }
  u32 f = d3.fvf, o; static const u8 p[16] = {0, 0, 12, 0, 16, 0, 16, 0, 20, 0, 24, 0, 28, 0, 32, 0}; rhw = (f & 14) == 4; e[0] = (El){0, rhw ? 3 : 2, 0, 1}; o = p[f & 14];
  if (f & 0x10) { e[1] = (El){o, 2, 0, 1}; o += 12; } if (f & 0x20) o += 4; if (f & 0x40) { e[2] = (El){o, 4, 0, 1}; o += 4; } if (f & 0x80) o += 4;
  for (int i = 0; i < (int)(f >> 8 & 15); i++) { static const u8 z[4] = {1, 2, 3, 0}; u32 t = z[f >> (16 + 2 * i) & 3]; if (i == c0) e[3] = (El){o, t, 0, 1}; o += 4 * (t + 1); } return rhw; }
static void mul(float* o, const float* a, const float* b) { for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { float s = 0; for (int k = 0; k < 4; k++) s += a[i * 4 + k] * b[k * 4 + j]; o[i * 4 + j] = s; } }
static u32 texel(u32 t, float u, float v) {
  int w = F(t, O_W), h = F(t, O_H), x = (int)floorf(u * w), y = (int)floorf(v * h); x = ((x % w) + w) % w; y = ((y % h) + h) % h; const u8* d = M + F(t, O_DATA); u32 f = F(t, O_FMT);
  if (f == 21 || f == 22) { u32 q = ((u32*)d)[y * w + x]; return f == 22 ? q | 0xff000000 : q; } return 0xffff00ff; }
static void tri(const Vt* a, const Vt* b, const Vt* c, u32 t) {
  const Vt* q[3] = {a, b, c}; float X[3], Y[3], Z[3], I[3]; for (int i = 0; i < 3; i++) { I[i] = 1 / q[i]->w; X[i] = q[i]->x; Y[i] = q[i]->y; Z[i] = q[i]->z; }
  float ar = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]); if (fabsf(ar) < 1e-6f) return; u32 cull = d3.rs[22]; if (cull == 2 && ar > 0 || cull == 3 && ar < 0) return;
  int x0 = (int)fmaxf(0, floorf(fminf(X[0], fminf(X[1], X[2])))), x1 = (int)fminf(W - 1, ceilf(fmaxf(X[0], fmaxf(X[1], X[2])))), y0 = (int)fmaxf(0, floorf(fminf(Y[0], fminf(Y[1], Y[2])))), y1 = (int)fminf(H - 1, ceilf(fmaxf(Y[0], fmaxf(Y[1], Y[2]))));
  for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
    float fx = x + .5f, fy = y + .5f, w0 = ((X[1] - fx) * (Y[2] - fy) - (X[2] - fx) * (Y[1] - fy)) / ar, w1 = ((X[2] - fx) * (Y[0] - fy) - (X[0] - fx) * (Y[2] - fy)) / ar, w2 = 1 - w0 - w1; if (w0 < 0 || w1 < 0 || w2 < 0) continue;
    float z = w0 * Z[0] + w1 * Z[1] + w2 * Z[2]; int at = y * W + x; if (z < 0 || z > 1 || d3.rs[7] && (d3.rs[23] == 4 ? z > zb_[at] : d3.rs[23] == 8 ? 0 : z > zb_[at])) continue;
    float k0 = w0 * I[0], k1 = w1 * I[1], k2 = w2 * I[2], s = 1 / (k0 + k1 + k2), C[4]; for (int i = 0; i < 4; i++) C[i] = (k0 * a->c[i] + k1 * b->c[i] + k2 * c->c[i]) * s;
    if (t) { u32 q = texel(t, (k0 * a->u + k1 * b->u + k2 * c->u) * s, (k0 * a->v + k1 * b->v + k2 * c->v) * s); C[0] *= (q >> 16 & 255) / 255.f; C[1] *= (q >> 8 & 255) / 255.f; C[2] *= (q & 255) / 255.f; C[3] *= (q >> 24) / 255.f; }
    if (d3.rs[15] && C[3] * 255 < d3.rs[24]) continue; if (d3.rs[7] && d3.rs[14]) zb_[at] = z;
    u32 o = px_[at], r = 0; float A_ = d3.rs[27] ? fminf(C[3], 1) : 1, B_ = d3.rs[27] ? (d3.rs[20] == 2 ? 1 : 1 - A_) : 0; if (d3.rs[27] && d3.rs[19] == 2) A_ = 1; for (int i = 0; i < 3; i++) { float v = C[i] * 255 * A_ + (o >> (16 - 8 * i) & 255) * B_; r = r << 8 | (u32)(v > 255 ? 255 : v < 0 ? 0 : v); } px_[at] = r | 0xff000000; if (d3.rs[14]) id_[at] = d3.draws; } }
void gfx_draw(const Draw* d) {
  if (!on_ || !d->count || d3.rt != d3.back) return; if (d->prim < 4) return; El e[5]; int rhw = layout(e); if (!e[0].on) return; u32 n = d->prim == 4 ? d->count * 3 : d->count + 2; float a[16], m[16]; mul(a, d3.world[0], d3.view); mul(m, a, d3.proj);
  u32 fi = d->up_i ? d->up_ifmt : d3.ib ? F(d3.ib, O_FMT) : 101; const u8* ix = d->indexed ? M + (d->up_i ? d->up_i : F(d3.ib, O_DATA) + d->start * (fi == 102 ? 4 : 2)) : 0; Vt* V = malloc(n * sizeof(Vt)); float bx[6] = {1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f}; int bad = 0;
  for (u32 i = 0; i < n; i++) {
    u32 k = !d->indexed ? i + (d->up_v ? 0 : d->start) : (fi == 102 ? ((u32*)ix)[i] : ((u16*)ix)[i]) + (d->up_v ? 0 : d->base); const u8* p[5];
    for (int j = 0; j < 5; j++) p[j] = !e[j].on ? 0 : d->up_v ? M + d->up_v + k * d->stride + e[j].off : M + F(d3.vb[e[j].stream], O_DATA) + d3.vboff[e[j].stream] + k * d3.vbstride[e[j].stream] + e[j].off;
    const float* q = (const float*)p[0]; Vt* v = V + i; if (rhw) *v = (Vt){q[0], q[1], q[2], 1 / q[3]}; else { float o[4]; for (int j = 0; j < 4; j++) o[j] = q[0] * m[j] + q[1] * m[4 + j] + q[2] * m[8 + j] + m[12 + j]; for (int j = 0; j < 3; j++) { if (!isfinite(q[j])) bad++; if (q[j] < bx[j]) bx[j] = q[j]; if (q[j] > bx[3 + j]) bx[3 + j] = q[j]; } v->w = o[3]; v->x = d3.vp[0] + (o[0] / o[3] + 1) / 2 * d3.vp[2]; v->y = d3.vp[1] + (1 - o[1] / o[3]) / 2 * d3.vp[3]; v->z = o[2] / o[3]; }
    v->u = v->v = 0; if (p[3]) { v->u = ((float*)p[3])[0]; v->v = ((float*)p[3])[1]; if (d3.tss[0][24]) { float* t = d3.texm[0]; float u = v->u, w = v->v; v->u = u * t[0] + w * t[4] + t[8]; v->v = u * t[1] + w * t[5] + t[9]; } }
    for (int j = 0; j < 4; j++) v->c[j] = 1; if (p[2] && (rhw || !d3.rs[137])) { u32 q = *(u32*)p[2]; v->c[0] = (q >> 16 & 255) / 255.f; v->c[1] = (q >> 8 & 255) / 255.f; v->c[2] = (q & 255) / 255.f; v->c[3] = (q >> 24) / 255.f; } else if (d3.rs[137]) v->c[3] = d3.mtl[3]; }
  if (list_) { u32 t = d3.tex[0]; fprintf(list_, "%3u: тип %u, вершин %u, шаг %u, картинка %ux%u, свет %u, смешивание %u/%u/%u, порог %u/%u, отсечение %u, глубина %u/%u, вершины %x+%x стиль %x буфер %x индексы %x fvf %x min %u nv %u base %d start %u, место %.1f %.1f %.1f, размер %.2f..%.2f %.2f..%.2f %.2f..%.2f%s, прозрачность %.2f, окно %u %u %u %u %.4f..%.4f, проекция %.5f %.5f %.2f %.2f, смещение %.5f\n", d3.draws, d->prim, n, d->up_v ? d->stride : d3.vbstride[0], t ? F(t, O_W) : 0, t ? F(t, O_H) : 0, d3.rs[137], d3.rs[27], d3.rs[19], d3.rs[20], d3.rs[15], d3.rs[24], d3.rs[22], d3.rs[7], d3.rs[14], d3.vboff[0], d3.decl ? 1 : 0, d->up_v ? 1 : 0, d3.vb[0] ? F(d3.vb[0], O_USAGE) : 0, d3.ib ? F(d3.ib, O_USAGE) << 8 | F(d3.ib, O_FMT) : 0, d3.fvf, d->min, d->nv, d->base, d->start, d3.world[0][12], d3.world[0][13], d3.world[0][14], bx[0], bx[3], bx[1], bx[4], bx[2], bx[5], bad ? " ПЛОХИЕ ЧИСЛА" : "", d3.mtl[3], d3.vp[0], d3.vp[1], d3.vp[2], d3.vp[3], *(float*)&d3.vp[4], *(float*)&d3.vp[5], d3.proj[10], d3.proj[14], d3.proj[11], d3.proj[15], *(float*)&d3.rs[195]); }
  for (u32 i = 0; i + 2 < n; i += d->prim == 4 ? 3 : 1) { Vt *x = V + i, *y = V + i + 1, *z = V + i + 2; if (d->prim == 6) x = V; else if (d->prim == 5 && i & 1) { Vt* t = y; y = z; z = t; } if (x->w > .01f && y->w > .01f && z->w > .01f) tri(x, y, z, d3.tex[0]); } free(V); }
void gfx_present(void) {
  static double ev; if (!next_) { ev = getenv("XXL_EVERY") ? atof(getenv("XXL_EVERY")) : 5; next_ = (u64)(ev * 1e6); }
  if (on_) { char p[400]; snprintf(p, 400, "%s/soft_%02d.bmp", getenv("XXL_SHOT"), shot_++); FILE* f = fopen(p, "wb"); if (f) { u8 h[54] = {'B', 'M'}; *(u32*)(h + 2) = 54 + sizeof px_; *(u32*)(h + 10) = 54; *(u32*)(h + 14) = 40; *(s32*)(h + 18) = W; *(s32*)(h + 22) = -H; h[26] = 1; h[28] = 32; fwrite(h, 1, 54, f); fwrite(px_, 1, sizeof px_, f); fclose(f); } if (list_) { static u32 n[65536]; memset(n, 0, sizeof n); for (int i = 0; i < W * H; i++) n[id_[i]]++; fprintf(list_, "видно точек:"); for (int i = 0; i < 65536; i++) if (n[i] > 300) fprintf(list_, " %d=%u", i, n[i]); fprintf(list_, "\n"); fclose(list_); } list_ = 0; on_ = 0; LOG("снимок %d", shot_ - 1); }
  else if (getenv("XXL_SHOT") && plat_us() >= next_) { char p[400]; next_ += (u64)(ev * 1e6); on_ = 1; snprintf(p, 400, "%s/soft_%02d.txt", getenv("XXL_SHOT"), shot_); list_ = fopen(p, "w"); }
  if (d3.frame % 600 == 0) LOG("кадр %u: вызовов %u, треугольников %u, память игры %u КБ (пик %u)", d3.frame, d3.draws, d3.prims, mem_used >> 10, mem_peak >> 10); }
