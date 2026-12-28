// Комбинаторы Xbox (register combiners) -> 6 ступеней TEV.
#include <3ds.h>
#include <citro3d.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "comb.h"
#include "dirty.h"
#include "sys.h"
typedef struct { u32 ctl, stg, f0, f1, atest, fogon, ci[8], ai[8], co[8], ao[8], simple; } fsc_t;
#define N 200
static fsc_t c[N]; static int n = 1, cur = -1;
static char *in(char *o, u32 b, int a)
{
    static const char *rn[16] = { "0", "c0", "c1", "fog", "v0", "v1", "?", "?", "t0", "t1", "t2", "t3", "r0", "r1", "sum", "ef" }; static const char *f[8] = { "%s", "(1-%s)", "(2%s-1)", "(1-2%s)", "(%s-.5)", "(.5-%s)", "s%s", "-%s" };
    char x[12]; snprintf(x, sizeof x, "%s%s", rn[b & 15], (b & 16) ? ".a" : a ? ".b" : ""); return o + sprintf(o, f[b >> 5], x);
}
static void half(char **o, u32 i, u32 w, int a)
{
    static const char *rn[16] = { "", "", "", "fog", "v0", "v1", "", "", "t0", "t1", "t2", "t3", "r0", "r1", "", "" }, *sc[8] = { "", "-.5", "x2", "-.5x2", "x4", "", "/2", "" }; char *p = *o; if (!(w & 0xFFF)) { *o = p; return; }
    p += sprintf(p, a ? " A:" : " RGB:"); if (w >> 4 & 15) p += sprintf(p, "%s=ab ", rn[w >> 4 & 15]); if (w & 15) p += sprintf(p, "%s=cd ", rn[w & 15]); if (w >> 8 & 15) p += sprintf(p, "%s=%s ", rn[w >> 8 & 15], w & 0x4000 ? "mux" : "sum");
    p = in(p, i >> 24, a); p += sprintf(p, w & 0x2000 ? "." : "*"); p = in(p, i >> 16 & 255, a); p += sprintf(p, " + "); p = in(p, i >> 8 & 255, a); p += sprintf(p, w & 0x1000 ? "." : "*"); p = in(p, i & 255, a); p += sprintf(p, "%s", sc[w >> 15 & 7]); *o = p;
}
static void print(int id)
{
    const fsc_t *f = &c[id]; char b[900], *p = b; p += sprintf(p, "КОМБ %d: картинки %lu,%lu,%lu,%lu прозр %lX туман %lu", id, f->stg & 31, f->stg >> 5 & 31, f->stg >> 10 & 31, f->stg >> 15 & 31, f->atest, f->fogon);
    for (u32 i = 0; i < (f->ctl & 15) && i < 8; i++) { p += sprintf(p, " |%lu", i); half(&p, f->ci[i], f->co[i], 0); half(&p, f->ai[i], f->ao[i], 1); } if (f->f0 | f->f1) { p += sprintf(p, " |конец "); p = in(p, f->f0 & 255, 0); p += sprintf(p, " + mix("); p = in(p, f->f0 >> 8 & 255, 0); p += sprintf(p, ", "); p = in(p, f->f0 >> 16 & 255, 0); p += sprintf(p, ", "); p = in(p, f->f0 >> 24, 0); p += sprintf(p, ") ef="); p = in(p, f->f1 >> 24, 0); p += sprintf(p, "*"); p = in(p, f->f1 >> 16 & 255, 0); p += sprintf(p, " A="); p = in(p, f->f1 >> 8 & 255, 1); }
    int l = p - b; for (int o = 0; o < l; o += 400) b3_print("%s%.400s", o ? "КОМБ+ " : "", b + o);
}
// ---------- разбор: настройки -> дерево действий -> ступени TEV ----------
// Ссылка на число: постоянная ZERO..., лист (картинка, цвет вершины, цвет из регистра) или действие. ch: 0 – цвет, 1 – прозрачность, 2 – синий.
enum { LIT, TEX, VTX, CON, OP }; enum { COPY, MUL, ADD, SUB, MAD, LERP };
typedef struct { u8 k, i, ch, inv, neg; s8 v; } ref; typedef struct { u8 op, lane, scale; ref a, b, c; } op_t; // scale: 0, 1, 2 – умножить на 1, 2, 4
static op_t O[64]; static int on, over; static const ref zero = { LIT }, one = { LIT, 0, 0, 0, 0, 1 };
typedef struct { u8 n, second, upd[2]; struct { s8 rgb, a; u8 cr, ca, cch; } s[6]; op_t o[2][6]; } prog_t; static prog_t P[N];
static int op_new(int op, int lane, ref a, ref b, ref c) { if (on >= 63) { over = 1; return 0; } O[on] = (op_t){ op, lane, 0, a, b, c }; return on++; }
static ref op_ref(int n) { return (ref){ OP, n, O[n].lane, 0, 0, 0 }; }
static ref inv(ref a) { if (a.k == LIT) { a.v = 1 - a.v; return a; } a.inv ^= 1; return a; } static ref neg(ref a) { if (a.k == LIT) a.v = -a.v; else a.neg ^= 1; return a; }
static int same(ref a, ref b) { return a.k == b.k && a.i == b.i && a.ch == b.ch; } static int clash(ref a, ref b) { return a.k == CON && b.k == CON && !same(a, b); }
static ref solid(ref a, int lane) { return a.k == OP && O[a.i].lane == lane && !a.inv ? a : op_ref(op_new(COPY, lane, a, zero, zero)); }
static ref prod(ref a, ref b, int lane)
{
    int n = a.neg ^ b.neg; a.neg = b.neg = 0; if (a.k == LIT) { ref t = a; a = b; b = t; } if (b.k == LIT) { if (!b.v) return zero; ref r = a; r.neg = 0; if (b.v < 0) n ^= 1; if (n) r = neg(r); return r; }
    if (clash(a, b)) a = solid(a, lane); ref r = op_ref(op_new(MUL, lane, a, b, zero)); r.neg = n; return r;
}
static ref sum(ref p, ref q, int lane)
{
    if (p.k == LIT && !p.v) return q; if (q.k == LIT && !q.v) return p; if (p.neg && !q.neg) { ref t = p; p = q; q = t; } if (p.k == LIT && q.k == LIT) return p; // 1+1 – всё равно 1
    if (q.neg) { q.neg = 0; if (clash(p, q)) p = solid(p, lane); return op_ref(op_new(SUB, lane, p, q, zero)); }
    int pm = p.k == OP && !p.inv && O[p.i].op == MUL && O[p.i].lane == lane && !O[p.i].scale, qm = q.k == OP && !q.inv && O[q.i].op == MUL && O[q.i].lane == lane && !O[q.i].scale;
    if (pm && qm) for (int k = 0; k < 4; k++) { ref x = k & 1 ? O[p.i].b : O[p.i].a, t = k & 1 ? O[p.i].a : O[p.i].b, y = k & 2 ? O[q.i].b : O[q.i].a, u = k & 2 ? O[q.i].a : O[q.i].b; if (same(t, u) && t.inv != u.inv && !clash(x, y) && !clash(x, t) && !clash(y, t)) return op_ref(op_new(LERP, lane, x, y, t)); }
    if (!pm && qm) { ref t = p; p = q; q = t; pm = 1; } if (pm) { op_t *m = &O[p.i]; if (clash(m->a, q) || clash(m->b, q)) q = solid(q, lane); return op_ref(op_new(MAD, lane, O[p.i].a, O[p.i].b, q)); }
    if (clash(p, q)) p = solid(p, lane); return op_ref(op_new(ADD, lane, p, q, zero));
}
static ref scaled(ref r, u32 w, int lane) { int m = w >> 15 & 7, k = m == 2 || m == 3 ? 1 : m == 4 ? 2 : 0; if (!k || r.k == LIT) return r; int n = r.neg; r.neg = 0; int j; if (r.k == OP && O[r.i].lane == lane && !r.inv && !O[r.i].scale) { op_t t = O[r.i]; j = op_new(0, 0, zero, zero, zero); O[j] = t; } else j = op_new(COPY, lane, r, zero, zero); O[j].scale = k; r = op_ref(j); r.neg = n; return r; }
static ref R_[16][2]; // [регистр][0 – цвет, 1 – прозрачность]
static ref input(u32 b, int a)
{
    ref r = R_[b & 15][0]; if (b & 16) r = R_[b & 15][1]; else if (a) { if (r.k != LIT && !r.ch) r.ch = 2; } int lit = r.k == LIT;
    switch (b >> 5) { case 1: return inv(r); case 2: if (lit) r.v = 2 * r.v - 1; return r; case 3: if (lit) { r.v = 1 - 2 * r.v; return r; } return inv(r); case 7: return neg(r); default: return r; }
}
static void out(u32 w, int sh, int a, ref v) { int r = w >> sh & 15; if (r) R_[r][a] = v; }
static void build(const fsc_t *f, int full, ref *rgb, ref *al)
{
    on = over = 0; for (int i = 0; i < 16; i++) R_[i][0] = R_[i][1] = zero; for (int i = 0; i < 4; i++) { int m = f->stg >> (5 * i) & 31; if (m && m != 4) for (int k = 0; k < 2; k++) R_[8 + i][k] = (ref){ TEX, i, k }; } for (int k = 0; k < 2; k++) R_[4][k] = (ref){ VTX, 0, k }; R_[3][1] = one; R_[12][1] = R_[8][1];
    // t2, t3 без своего гнезда чипа: берём гнездо 1 (кубическая карта у машин стоит в ступени 1)
    for (u32 i = 0; i < (f->ctl & 15) && i < 8; i++)
    {
        for (int k = 0; k < 2; k++) R_[1][k] = (ref){ CON, i, k }, R_[2][k] = (ref){ CON, 8 + i, k }; ref v[2][3];
        for (int a = 0; a < 2; a++) { u32 c_ = a ? f->ai[i] : f->ci[i], w = a ? f->ao[i] : f->co[i]; v[a][0] = prod(input(c_ >> 24, a), input(c_ >> 16 & 255, a), a); v[a][1] = prod(input(c_ >> 8 & 255, a), input(c_ & 255, a), a); v[a][2] = w >> 8 & 15 ? sum(v[a][0], v[a][1], a) : zero; for (int k = 0; k < 3; k++) if (w >> (k == 2 ? 8 : k ? 0 : 4) & 15) v[a][k] = scaled(v[a][k], w, a); }
        for (int a = 0; a < 2; a++) { u32 w = a ? f->ao[i] : f->co[i]; out(w, 0, a, v[a][1]); out(w, 4, a, v[a][0]); out(w, 8, a, v[a][2]); }
    }
    *rgb = R_[12][0]; *al = R_[12][1];
    if (f->f0 | f->f1)
    {
        for (int k = 0; k < 2; k++) R_[1][k] = (ref){ CON, 16, k }, R_[2][k] = (ref){ CON, 17, k }; R_[14][0] = sum(R_[12][0], R_[5][0], 0); R_[15][0] = prod(input(f->f1 >> 24, 0), input(f->f1 >> 16 & 255, 0), 0);
        ref A = input(f->f0 >> 24, 0), B = input(f->f0 >> 16 & 255, 0), C = input(f->f0 >> 8 & 255, 0), D = input(f->f0 & 255, 0); ref m = sum(prod(A, B, 0), prod(inv(A), C, 0), 0); *rgb = full ? sum(m, D, 0) : D.k != LIT ? D : m; *al = input(f->f1 >> 8 & 255, 1);
    }
}
// ---------- раскладка по ступеням: перебор с возвратом; числа живут в «прошлой» ступени или в буфере ----------
static int need[64], order[2][32], cnt[2], root[2], limit; static long tries; static prog_t W;
static void mark(int n) { if (need[n]) return; op_t *o = &O[n]; ref *r = &o->a; for (int k = 0; k < 3; k++) if (r[k].k == OP) mark(r[k].i); need[n] = 1; order[o->lane][cnt[o->lane]++] = n; }
static int have(int n, const int *pv, const int *bf) { return pv[O[n].lane] == n || bf[O[n].lane] == n; }
static int ready(int n, const int *pv, const int *bf) { const ref *r = &O[n].a; for (int k = 0; k < 3; k++) if (r[k].k == OP && !have(r[k].i, pv, bf)) return 0; return 1; }
static int place(int s, u64 done, const int *pv, const int *bf, const int *nb)
{
    if (pv[0] == root[0] && pv[1] == root[1]) { W.n = s; return 1; } if (s >= limit || ++tries > 60000) return 0; int left[2] = { 0, 0 }; for (int l = 0; l < 2; l++) { for (int k = 0; k < cnt[l]; k++) left[l] += !(done >> order[l][k] & 1); if (left[l] > limit - s) return 0; }
    for (int x = 0; x <= cnt[0]; x++) { int a = x < cnt[0] ? order[0][x] : pv[0]; if (x < cnt[0] && (done >> a & 1 || !ready(a, pv, bf))) continue; if (x == cnt[0] && left[0] >= limit - s && left[0]) continue;
        for (int y = 0; y <= cnt[1]; y++) { int b = y < cnt[1] ? order[1][y] : pv[1]; if (y < cnt[1] && (done >> b & 1 || !ready(b, pv, bf))) continue; if (x == cnt[0] && y == cnt[1] && bf[0] == nb[0] && bf[1] == nb[1]) continue;
            for (int u = 0; u < (s < 4 ? 4 : 1); u++) { int np[2] = { a, b }, n2[2] = { u & 1 ? a : nb[0], u & 2 ? b : nb[1] }; if ((u & 1 && a < 0) || (u & 2 && b < 0)) continue; u64 d = done; if (x < cnt[0]) d |= 1ull << a; if (y < cnt[1]) d |= 1ull << b;
                if (place(s + 1, d, np, nb, n2)) { W.s[s].rgb = x < cnt[0] ? a : -1; W.s[s].a = y < cnt[1] ? b : -1; if (u & 1) W.upd[0] |= 1 << s; if (u & 2) W.upd[1] |= 1 << s;
                    for (int l = 0; l < 2; l++) { int q = l ? W.s[s].a : W.s[s].rgb; if (q < 0) continue; op_t t = O[q]; ref *r = &t.a; for (int k = 0; k < 3; k++) if (r[k].k == OP) r[k].v = pv[O[r[k].i].lane] == r[k].i ? 0 : 1; W.o[l][s] = t; for (int k = 0; k < 3; k++) if (r[k].k == TEX && r[k].i) W.second = 1; } return 1; } } } }
    return 0;
}
static void show(int id)
{
    static const char *on_[6] = { "=", "*", "+", "-", "*+", "mix" }, *ch[3] = { "", ".a", ".b" }; const prog_t *p = &P[id];
    for (int s = 0; s < p->n; s++) { char b[300]; int o = sprintf(b, "   %d:", s); for (int l = 0; l < 2; l++) { int q = l ? p->s[s].a : p->s[s].rgb; if (q < 0) { o += sprintf(b + o, l ? " A держим" : " RGB держим"); continue; } const op_t *t = &p->o[l][s]; const ref *r = &t->a; o += sprintf(b + o, l ? " A %s x%d(" : " RGB %s x%d(", on_[t->op], 1 << t->scale); for (int k = 0; k < (t->op == COPY ? 1 : t->op < MAD ? 2 : 3); k++) o += sprintf(b + o, " %s%s%d%s", r[k].inv ? "1-" : "", r[k].k == LIT ? "число" : r[k].k == TEX ? "t" : r[k].k == VTX ? "v" : r[k].k == CON ? "c" : r[k].v ? "буфер" : "пред", r[k].k == LIT ? r[k].v : r[k].i, ch[r[k].ch]); o += sprintf(b + o, ")%s", p->upd[l] >> s & 1 ? " в буфер" : ""); } b3_print("%s", b); }
}
static int compile(int id)
{
    for (int full = 1; full >= 0; full--)
    {
        ref r, a; build(&c[id], full, &r, &a); if (over) continue; r = solid(r, 0); a = solid(a, 1); if (over) continue; memset(need, 0, sizeof need); cnt[0] = cnt[1] = 0; root[0] = r.i; root[1] = a.i; mark(r.i); mark(a.i); if (cnt[0] > 6 || cnt[1] > 6) { b3_print("КОМБ %d: действий %d и %d%s", id, cnt[0], cnt[1], full ? ", упрощаю" : " – не влезает"); continue; }
        static const int no[2] = { -1, -1 }; for (limit = 1; limit <= 6; limit++) { memset(&W, 0, sizeof W); tries = 0; if (place(0, 0, no, no, no)) { P[id] = W; b3_print("КОМБ %d: ступеней %d%s", id, W.n, full ? "" : " (упрощён)"); if (W.n > 1) show(id); return 1; } } b3_print("КОМБ %d: не раскладывается (%d и %d действий)%s", id, cnt[0], cnt[1], full ? ", упрощаю" : "");
    }
    P[id].n = 0; return 0;
}
static u8 weak[N]; static int weak_kind(const fsc_t *f);
int b3comb_add(const void *q) { fsc_t f = *(const fsc_t *)q; f.simple = 0; for (int i = 1; i < n; i++) if (!memcmp(&c[i], &f, sizeof f)) return i; if (n == N) { b3_print("КОМБ: таблица полна"); return 1; } c[n] = f; print(n); weak[n] = weak_kind(&f); if (weak[n]) b3_print("КОМБ %d: отражение ослаблено, вид %d", n, weak[n]); compile(n); return n++; }
void b3comb_reset(void) { cur = -1; }
static C3D_TexEnv now[6]; static int now_ok; // что сейчас лежит в ступенях
static void rest(int k) { now_ok = 0; for (; k < 6; k++) { C3D_TexEnv *e = C3D_GetTexEnv(k); C3D_TexEnvInit(e); } C3D_TexEnvBufUpdate(C3D_Both, 0); }
void b3comb_flat(void) { if (cur == 1000) return; cur = 1000; C3D_TexEnv *e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_Both, GPU_PRIMARY_COLOR, 0, 0); rest(1); }
void b3comb_object(int own_alpha) { if (cur == 1001 + own_alpha) return; cur = 1001 + own_alpha; C3D_TexEnv *e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0); C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE); if (own_alpha) C3D_TexEnvFunc(e, C3D_Alpha, GPU_MODULATE); rest(1); }
static int src_of(ref r) { return r.k == TEX ? GPU_TEXTURE0 + (r.i > 1 ? 1 : r.i) : r.k == VTX ? GPU_PRIMARY_COLOR : r.k == OP ? (r.v ? GPU_PREVIOUS_BUFFER : GPU_PREVIOUS) : GPU_CONSTANT; }
// Отражение на машинах автор порта для Vita ослабляет: доля отражения x0,25, блеск из прозрачности карты x0,6. Здесь то же – через постоянные цвета.
// 1: доля умножается на c0.a ступени 2 (гонка), 2: доля целиком из постоянных ступени 0, порог блеска в ступени 1 (витрина)
static int weak_kind(const fsc_t *f) { if ((f->stg >> 5 & 31) != 3 || (f->ctl & 15) < 4) return 0; u32 a = f->ai[2]; int out0 = (f->ao[2] | f->ao[2] >> 4) & 15; return out0 == 12 && ((a >> 16 & 31) == 17 || (a >> 24 & 31) == 17) ? 1 : (f->ao[0] >> 8 & 15) == 12 ? 2 : 0; }
static u8 weak[N];
static float (*weaker(int kind, float (*ck)[4]))[4]
{
    static float k[18][4]; memcpy(k, ck, sizeof k); if (kind == 1) k[2][3] *= .25f, k[5][3] *= .6f; else { k[0][2] *= .25f; k[0][3] *= .25f; k[1][2] = k[1][2] / .6f > 1 ? 1 : k[1][2] / .6f; k[2][3] *= .6f; } return k;
}
// Ступени каждого набора готовятся один раз; на вызов остаётся подставить цвета из регистров, и только если они изменились.
static const u8 stage_fn[6] = { GPU_REPLACE, GPU_MODULATE, GPU_ADD, GPU_SUBTRACT, GPU_MULTIPLY_ADD, GPU_INTERPOLATE };
typedef struct { u8 s, lane, i, ch; } term; static struct { C3D_TexEnv e[6]; u32 lit[6]; term t[24]; u32 rows; u8 nt, ready; } *E[N]; static u32 was[6]; static float ck_was[18][4]; static int ck_id = -1;
static int prepare(int id)
{
    const prog_t *p = &P[id]; if (!E[id] && !(E[id] = calloc(1, sizeof **E))) return 0; typeof(*E) x = E[id];
    for (int s = 0; s < 6; s++)
    {
        C3D_TexEnv *e = &x->e[s]; C3D_TexEnvInit(e); if (s >= p->n) continue; u32 col = 0;
        for (int l = 0; l < 2; l++)
        {
            int q = l ? p->s[s].a : p->s[s].rgb; if (q < 0) continue; const op_t *o = &p->o[l][s]; const ref *r = &o->a; int S[3], V[3], any = 0, ka = o->op == COPY ? 1 : o->op < MAD ? 2 : 3; for (int j = 0; j < 3; j++) any |= r[j].k == CON;
            for (int k = 0; k < 3; k++)
            {
                if (k >= ka) { S[k] = V[k] = 0; continue; } S[k] = src_of(r[k]); V[k] = l ? (r[k].ch == 1 ? 0 : 6) + r[k].inv : (r[k].ch == 0 ? 0 : r[k].ch == 1 ? 2 : 12) + r[k].inv;
                if (r[k].k == LIT) { if (r[k].v > 0) S[k] = GPU_CONSTANT; if (!any) col |= l ? (r[k].v > 0 ? 0xFF000000u : 0) : (r[k].v > 0 ? 0xFFFFFFu : 0); V[k] = 0; }
                if (r[k].k == CON) { V[k] = r[k].inv; if (x->nt < 24) x->t[x->nt++] = (term){ s, l, r[k].i, r[k].ch }; x->rows |= 1u << r[k].i; }
            }
            int m = l ? C3D_Alpha : C3D_RGB; C3D_TexEnvSrc(e, m, S[0], S[1], S[2]); if (l) C3D_TexEnvOpAlpha(e, V[0], V[1], V[2]); else C3D_TexEnvOpRgb(e, V[0], V[1], V[2]); C3D_TexEnvFunc(e, m, stage_fn[o->op]); C3D_TexEnvScale(e, m, o->scale);
        }
        x->lit[s] = col;
    }
    return x->ready = 1;
}
static inline u32 b8(float f) { return (u32)(f * 255.f + .5f) & 255; }
void b3comb_use(int id, float (*ck)[4])
{
    const prog_t *p = &P[id]; int fresh = cur != id; if (!p->n || !((E[id] && E[id]->ready) || prepare(id))) { b3comb_object(1); return; } cur = id; typeof(*E) x = E[id];
    int same_ = ck_id == id; for (u32 m = x->rows; m && same_; m &= m - 1) { int r = __builtin_ctz(m); same_ = !memcmp(ck_was[r], ck[r], 16); } if (same_ && !fresh) return;
    u32 col[6]; if (same_) memcpy(col, was, sizeof col); else
    {
        for (u32 m = x->rows; m; m &= m - 1) { int r = __builtin_ctz(m); memcpy(ck_was[r], ck[r], 16); } ck_id = id; if (weak[id]) ck = weaker(weak[id], ck); memcpy(col, x->lit, sizeof col);
        for (int i = 0; i < x->nt; i++) { term t = x->t[i]; const float *f = ck[t.i]; col[t.s] |= t.lane ? b8(t.ch == 1 ? f[3] : f[2]) << 24 : t.ch ? b8(f[t.ch == 1 ? 3 : 2]) * 0x10101u : b8(f[0]) | b8(f[1]) << 8 | b8(f[2]) << 16; }
    }
    if (fresh) { for (int s = 0; s < 6; s++) { if (s < p->n) x->e[s].color = col[s]; if (!now_ok || memcmp(&now[s], &x->e[s], sizeof *now)) { now[s] = x->e[s]; C3D_SetTexEnv(s, &x->e[s]); } } now_ok = 1; C3D_TexEnvBufUpdate(C3D_RGB, p->upd[0]); C3D_TexEnvBufUpdate(C3D_Alpha, p->upd[1]); }
    else for (int s = 0; s < p->n; s++) if (col[s] != was[s]) C3D_TexEnvColor(C3D_GetTexEnv(s), col[s]), now[s].color = col[s];
    memcpy(was, col, sizeof col);
}
int b3comb_fogged(int id) { const fsc_t *f = &c[id]; return f->fogon && (f->f0 >> 24 & 15) == 3; } int b3comb_stages(int id) { return c[id].stg; } unsigned b3comb_atest(int id) { return c[id].atest; } int b3comb_unit(int id, int k) { return k; }
int b3comb_second(int id) { return P[id].second; } // нужна ли вторая картинка
