// Графика: функции b3gl.h (то немногое из OpenGL, что зовёт порт для Vita) на citro3d.
// Вершины и индексы игры видеочип читает прямо из памяти Xbox: она лежит в линейной памяти. Матрицу, окно и поворот экрана складывает процессор, шейдеры – source/shaders.pica.
// Глубина – расстояние w / дальняя граница (w-буфер): точности PICA хватает на всю трассу, и туман берётся из неё же.
#include <malloc.h>
#include <3ds.h>
#include <citro3d.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "b3gl.h"
#include "sys.h"
#include "tex.h"
extern unsigned b3_clocks;
#include "film.h"
#include "comb.h"
#include "dirty.h"
int c3d_dirty = 1;
#include "shaders.h"
unsigned gl_draws, gl_verts, gl_frames; const void *b3_comb; int b3_far = 3000;
static u32 ids = 2; // буфер 1 – сама память Xbox (patch.py: vbc_obtener)
#define N_TEX 640
#define N_FBO 40
#define N_PROG 300
#define IS_LINEAR(p) ((u32)(p) >= 0x14000000u && (u32)(p) < 0x1C000000u)

// ---------- состояние ----------
static struct { int blend, eq, sf, df, dt, df_, dm, cull, cm, ff, mask, st, sfn, sref, smsk, swm, sop[3], sc, scr[4], vp[4]; } S = { .eq = GL_FUNC_ADD, .sf = GL_ONE, .df_ = GL_LESS, .dm = 1, .cm = GL_BACK, .ff = GL_CCW, .mask = 15, .sfn = GL_ALWAYS, .smsk = 255, .swm = 255, .sop = { GL_KEEP, GL_KEEP, GL_KEEP } };
static float cc[4]; static int inited, in_frame, fb_drawn; volatile int b3_gpu_stage; static C3D_RenderTarget *screen; static u32 cur_fbo; static C3D_RenderTarget *cur_rt; static int unit; static u32 bound[4], ab, eb;

// ---------- текстуры ----------
typedef struct { b3tex_t t; u8 used, rt, ws, wt, near, film; C3D_RenderTarget *target; } tx_t; static tx_t tx[N_TEX]; unsigned tx_seen[N_TEX];
static struct { void *p; u32 f; C3D_Tex t; int is_tex; } dead[512]; static int dead_n;
static struct { void *p; u32 f; } films[24]; static int films_n; static LightLock films_l = 1;
void b3_film_drop(void *p) { LightLock_Lock(&films_l); if (films_n < 24) films[films_n].p = p, films[films_n++].f = gl_frames; else b3_print("РОЛИК: очередь удаления полна"); LightLock_Unlock(&films_l); } // зовёт поток игры
static void bury(void) { int k = 0; LightLock_Lock(&films_l); for (int i = 0; i < films_n; i++) if (gl_frames - films[i].f > 3) linearFree(films[i].p); else films[k++] = films[i]; films_n = k; LightLock_Unlock(&films_l); k = 0; for (int i = 0; i < dead_n; i++) if (gl_frames - dead[i].f > 2) { if (dead[i].is_tex) C3D_TexDelete(&dead[i].t); else linearFree(dead[i].p); } else dead[k++] = dead[i]; dead_n = k; }
static int tex_moved; static void kill_tex(tx_t *x) { tex_moved = 1; b3tex_cancel(&x->t); if (x->film) { x->film = 0; x->t.ok = 0; return; } if (!x->t.ok || x->rt) return; if (dead_n == 512) { b3_print("GL: очередь удаления полна"); return; } dead[dead_n].is_tex = 1; dead[dead_n].t = x->t.tex; dead[dead_n++].f = gl_frames; x->t.ok = 0; }
void glGenTextures(GLsizei n, GLuint *p) { for (int i = 1; n && i < N_TEX; i++) if (!tx[i].used) { memset(&tx[i], 0, sizeof *tx); tx[i].used = 1; *p++ = i; n--; } if (n) { b3_print("GL: текстуры кончились"); while (n--) *p++ = 0; } }
int b3_tex_room(void) { int k = 0, n = 0; for (int i = 0; i < dead_n; i++) if (dead[i].is_tex) C3D_TexDelete(&dead[i].t), n++; else dead[k++] = dead[i]; dead_n = k; return n; } // памяти нет прямо сейчас: выброшенные картинки освобождаем сразу, не дожидаясь трёх кадров
static unsigned evicted; int b3_tex_tight(void) { u32 f = linearSpaceFree(); for (int i = 0; i < dead_n; i++) if (dead[i].is_tex) f += dead[i].t.size; if (f >= 2560 << 10) return 0; evicted++; return 1; } // мало памяти: автор порта выбросит самую старую картинку, понадобится – сделает снова
void glDeleteTextures(GLsizei n, const GLuint *p) { for (; n--; p++) if (*p && *p < N_TEX) { kill_tex(&tx[*p]); tx[*p].used = 0; for (int u = 0; u < 4; u++) if (bound[u] == *p) bound[u] = 0; } }
void glActiveTexture(GLenum u) { unit = (u - GL_TEXTURE0) & 3; } void glBindTexture(GLenum t, GLuint i) { bound[unit] = i < N_TEX ? i : 0; }
void glTexParameteri(GLenum t, GLenum p, GLint v)
{
    tx_t *x = &tx[bound[unit]]; int w = v == GL_REPEAT ? GPU_REPEAT : v == GL_MIRRORED_REPEAT ? GPU_MIRRORED_REPEAT : GPU_CLAMP_TO_EDGE;
    if (p == GL_TEXTURE_WRAP_S) x->ws = w; else if (p == GL_TEXTURE_WRAP_T) x->wt = w; else if (p == GL_TEXTURE_MAG_FILTER) x->near = v == GL_NEAREST;
    tex_moved = 1; if (x->t.ok) { C3D_TexSetWrap(&x->t.tex, x->ws, x->wt); C3D_TexSetFilter(&x->t.tex, x->near ? GPU_NEAREST : GPU_LINEAR, x->near ? GPU_NEAREST : GPU_LINEAR); if (x->t.tex.maxLevel) { C3D_TexSetFilterMipmap(&x->t.tex, GPU_NEAREST); C3D_TexSetLodBias(&x->t.tex, -.35f); } }
}
static void tex_ready(tx_t *x) { tex_moved = 1; if (!x->t.ok) return; C3D_TexSetWrap(&x->t.tex, x->ws, x->wt); C3D_TexSetFilter(&x->t.tex, x->near ? GPU_NEAREST : GPU_LINEAR, x->near ? GPU_NEAREST : GPU_LINEAR); if (x->t.tex.maxLevel) { C3D_TexSetFilterMipmap(&x->t.tex, GPU_NEAREST); C3D_TexSetLodBias(&x->t.tex, -.35f); } }
void b3_film_bind(GLuint id, const void *frame, int w, int h) // кадр ролика вместо картинки игры w×h; ниже кадра – чёрное: край квадрата тянется дальше
{
    if (!id || id >= N_TEX) return; const b3film_t *f = frame; tx_t *x = &tx[id]; if (!x->film) kill_tex(x); C3D_Tex *t = &x->t.tex; memset(t, 0, sizeof *t); t->data = f->data; t->fmt = GPU_ETC1; t->size = f->W * f->H / 2; t->width = f->W; t->height = f->H; t->param = GPU_TEXTURE_MODE(GPU_TEX_2D) | GPU_TEXTURE_ETC1_PARAM;
    t->border = 0; x->film = 1; x->rt = 0; x->t.ok = 1; x->t.w = w; x->t.h = h; x->t.pw = f->w; x->t.ph = f->h; x->t.us = (float)f->w / f->W; x->t.vs = (float)h / f->sh * f->h / f->H; x->ws = x->wt = GPU_CLAMP_TO_EDGE; x->near = 0; tex_ready(x);
}
void glTexImage2D(GLenum t, GLint l, GLint fi, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum y, const void *p)
{
    tx_t *x = &tx[bound[unit]]; if (!bound[unit]) return; kill_tex(x);
    if (p) { x->t.w = w; x->t.h = h; b3tex_rgba(&x->t, w, h, p, f == GL_BGRA); tex_ready(x); return; }
    int pw = w, ph = h; if (w >= 640) pw = 512, ph = 240; int TW = 8, TH = 8; while (TW < pw) TW *= 2; while (TH < ph) TH *= 2; // 512x240 помещается в VRAM вместе с широким 800x240 экраном и глубиной
    x->t.w = w; x->t.h = h; x->t.us = (float)pw / TW; x->t.vs = (float)ph / TH; x->rt = 1; x->t.pw = pw; x->t.ph = ph; x->ws = x->wt = GPU_CLAMP_TO_EDGE;
    x->t.ok = C3D_TexInitVRAM(&x->t.tex, TW, TH, GPU_RGBA8) || C3D_TexInit(&x->t.tex, TW, TH, GPU_RGBA8); b3_print("GL: холст %d: %dx%d -> %dx%d%s, видеопамяти %lu КБ", (int)bound[unit], w, h, pw, ph, x->t.ok ? "" : " – НЕТ ПАМЯТИ", vramSpaceFree() >> 10); tex_ready(x);
}
void b3g_tex_dxt(int t, GLsizei w, GLsizei h, const void *b) { tx_t *x = &tx[bound[unit]]; if (!bound[unit]) return; kill_tex(x); x->t.w = w; x->t.h = h; b3tex_dxt(&x->t, t, w, h, b); tex_ready(x); }
void b3g_video_ligar(const void *p, int w, int h) {}

// ---------- буферы ----------
static struct { u32 id; const u8 *p; u8 own; } bf[64];
static int bf_at(u32 id) { for (int i = 0; i < 64; i++) if (bf[i].id == id) return i; return -1; }
void glGenBuffers(GLsizei n, GLuint *p) { while (n--) *p++ = ids++; } void glBindBuffer(GLenum t, GLuint i) { *(t == GL_ARRAY_BUFFER ? &ab : &eb) = i; }
void glDeleteBuffers(GLsizei n, const GLuint *p) { for (; n--; p++) { int i = bf_at(*p); if (i >= 0) { if (bf[i].own && dead_n < 512) { dead[dead_n].is_tex = 0; dead[dead_n].p = (void *)bf[i].p; dead[dead_n++].f = gl_frames; } bf[i].id = 0; } } }
void glBufferData(GLenum t, GLsizeiptr n, const void *d, GLenum u)
{
    u32 id = t == GL_ARRAY_BUFFER ? ab : eb; int i = bf_at(id); if (i >= 0) glDeleteBuffers(1, (GLuint *)&id); if ((i = bf_at(0)) < 0) { b3_print("GL: буферы кончились"); return; }
    u8 *m = linearAlloc(n); if (!m) return; memcpy(m, d, n); svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)m, n); bf[i].id = id; bf[i].p = m; bf[i].own = 1;
}
static const u8 *buf_ptr(u32 id) { if (id == 1) return (const u8 *)0x14000000; int i = bf_at(id); return i < 0 ? 0 : bf[i].p; }
#define RING (3u << 19)
static u8 *ring[2]; static u32 ring_at; // вершины, которые игра собирает на ходу: по куску на кадр
static u8 *ring_room(u32 n) { n = (n + 15) & ~15u; if (ring_at + n > RING) { static int once; if (once++ < 5) b3_print("GL: кольцо вершин полно (%lu)", n); return 0; } u8 *d = ring[gl_frames & 1] + ring_at; ring_at += n; return d; }
static void *ring_copy(const void *p, u32 n) { u8 *d = ring_room(n); if (d) memcpy(d, p, n); return d; }

// ---------- холсты ----------
static struct { u32 tex; } fb[N_FBO];
void glGenFramebuffers(GLsizei n, GLuint *p) { static u32 k = 1; while (n--) *p++ = k < N_FBO ? k++ : 0; } void glGenRenderbuffers(GLsizei n, GLuint *p) { while (n--) *p++ = ids++; }
void glBindFramebuffer(GLenum t, GLuint i) { cur_fbo = i; } void glBindRenderbuffer(GLenum t, GLuint i) {} void glRenderbufferStorage(GLenum t, GLenum f, GLsizei w, GLsizei h) {} void glFramebufferRenderbuffer(GLenum t, GLenum a, GLenum r, GLuint b) {}
void glFramebufferTexture2D(GLenum t, GLenum a, GLenum b, GLuint x, GLint l)
{
    if (!cur_fbo || x >= N_TEX) return; fb[cur_fbo].tex = x; tx_t *q = &tx[x]; if (q->target || !q->t.ok) return;
    q->target = C3D_RenderTargetCreateFromTex(&q->t.tex, GPU_TEXFACE_2D, 0, GPU_RB_DEPTH24_STENCIL8); if (!q->target) q->target = C3D_RenderTargetCreateFromTex(&q->t.tex, GPU_TEXFACE_2D, 0, -1), b3_print("GL: холст %u без глубины", x);
}
GLenum glCheckFramebufferStatus(GLenum t) { return tx[fb[cur_fbo].tex].target ? GL_FRAMEBUFFER_COMPLETE : GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT; } void glReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum t, void *p) {}
void glGetIntegerv(GLenum p, GLint *v) { if (p == GL_VIEWPORT) memcpy(v, S.vp, 16); else *v = cur_fbo; }

// ---------- состояние: вызовы ----------
static void cap(GLenum c, int v) { if (c == GL_BLEND) S.blend = v; else if (c == GL_DEPTH_TEST) S.dt = v; else if (c == GL_CULL_FACE) S.cull = v; else if (c == GL_SCISSOR_TEST) S.sc = v; else if (c == GL_STENCIL_TEST) S.st = v; }
void glEnable(GLenum c) { cap(c, 1); } void glDisable(GLenum c) { cap(c, 0); } void glDepthMask(GLboolean f) { S.dm = f; } void glDepthFunc(GLenum f) { S.df_ = f; } void glCullFace(GLenum m) { S.cm = m; } void glFrontFace(GLenum m) { S.ff = m; }
void glBlendFunc(GLenum s, GLenum d) { S.sf = s; S.df = d; } void glBlendEquation(GLenum e) { S.eq = e; } void glColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a) { S.mask = r | g << 1 | b << 2 | a << 3; }
void glStencilFunc(GLenum f, GLint r, GLuint m) { S.sfn = f; S.sref = r; S.smsk = m; } void glStencilOp(GLenum a, GLenum b, GLenum c) { S.sop[0] = a; S.sop[1] = b; S.sop[2] = c; } void glStencilMask(GLuint m) { S.swm = m; }
void glViewport(GLint x, GLint y, GLsizei w, GLsizei h) { S.vp[0] = x; S.vp[1] = y; S.vp[2] = w; S.vp[3] = h; } void glScissor(GLint x, GLint y, GLsizei w, GLsizei h) { S.scr[0] = x; S.scr[1] = y; S.scr[2] = w; S.scr[3] = h; }
void glClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a) { cc[0] = r; cc[1] = g; cc[2] = b; cc[3] = a; } void glClearStencil(GLint s) {} void glPixelStorei(GLenum p, GLint v) {} void glFinish(void) {}
void b3g_stencil(const uint32_t *e) { u32 m = e[0]; S.mask = !!(m & 0x10000) | !!(m & 0x100) << 1 | !!(m & 1) << 2 | !!(m & 0x1000000) << 3; S.st = e[1] & 1; if (S.st) { S.swm = e[2]; S.sfn = e[3]; S.sref = e[4]; S.smsk = e[5]; S.sop[0] = e[6]; S.sop[1] = e[7]; S.sop[2] = e[8]; } } void b3g_clear_stencil(unsigned v) {}
void glMatrixMode(GLenum m) {} void glLoadIdentity(void) {} void glPushMatrix(void) {} void glPopMatrix(void) {} void glOrthof(GLfloat l, GLfloat r, GLfloat b, GLfloat t, GLfloat n, GLfloat f) {}

// ---------- программы ----------
enum { U_K = 0, U_CK = 15, U_TS = 33, U_FG = 37, U_FP, U_SC, U_ZP, U_M, U_FZ = 45, U_V58, U_V59, U_COL, U_AREF };
static const struct { const char *n; u8 at, len; } uname[] = { { "K", 0, 15 }, { "CK", 15, 18 }, { "TS", 33, 4 }, { "FG", 37, 1 }, { "FP", 38, 1 }, { "SC", 39, 1 }, { "ZP", 40, 1 }, { "uM0", 41, 1 }, { "uM1", 42, 1 }, { "uM2", 43, 1 }, { "uM3", 44, 1 }, { "uFZ", 45, 1 }, { "uV58", 46, 1 }, { "uV59", 47, 1 }, { "uCol", 48, 1 }, { "uFC", 37, 1 }, { "uFP", 38, 1 }, { "uSC", 39, 1 }, { "uZP", 40, 1 }, { "uAref", 49, 1 } };
typedef struct { short var; short comb; float (*u)[4]; } pr_t; static pr_t pr[N_PROG]; static int pr_n = 1, pr_cur; static float skinK[320][4];
typedef struct { short var, comb; u8 frag; } sh_t; static sh_t sh[N_PROG * 2]; static int sh_n = 1; static const char *sh_src;
// номера вариантов вершинных программ – как в nat_var порта для Vita; 30 – копии предметов, 31 – их общий набор
static const u32 var_hash[] = {
#include "vars.h"
};
static int var_of(const char *s) { u32 h = 2166136261u; for (; *s; s++) h = (h ^ (u8)*s) * 16777619u; for (unsigned i = 0; i < sizeof var_hash / 8; i++) if (var_hash[i * 2] == h) return var_hash[i * 2 + 1]; b3_print("GL: незнакомый шейдер %08lX", h); return -1; }
GLuint glCreateShader(GLenum t) { if (sh_n >= N_PROG * 2) return 0; sh[sh_n] = (sh_t){ -1, 0, t == GL_FRAGMENT_SHADER || t == GL_CG_FRAGMENT_SHADER_EXT }; return sh_n++; }
void glShaderSource(GLuint s, GLsizei n, const GLchar *const *c, const GLint *l) { sh_src = *c; if (sh[s].frag) { sh[s].comb = **c || !b3_comb ? 0 : b3comb_add(b3_comb); b3_comb = 0; } else sh[s].var = var_of(sh_src); }
void glCompileShader(GLuint s) {} void glGetShaderiv(GLuint s, GLenum p, GLint *v) { *v = 1; } void glGetShaderInfoLog(GLuint s, GLsizei m, GLsizei *l, GLchar *b) { if (m) *b = 0; } void glDeleteShader(GLuint s) {}
GLuint glCreateProgram(void) { if (pr_n >= N_PROG) { b3_print("GL: программы кончились"); return 0; } pr[pr_n].u = calloc(50, 16); return pr_n++; } void glAttachShader(GLuint p, GLuint s) { if (sh[s].frag) pr[p].comb = sh[s].comb; else pr[p].var = sh[s].var; } void glBindAttribLocation(GLuint p, GLuint i, const GLchar *n) {}
void glLinkProgram(GLuint p) {} void glGetProgramiv(GLuint p, GLenum n, GLint *v) { *v = 1; } void glGetProgramInfoLog(GLuint p, GLsizei m, GLsizei *l, GLchar *b) { if (m) *b = 0; } void glUseProgram(GLuint p) { pr_cur = p; }
GLint glGetUniformLocation(GLuint p, const GLchar *n) { for (unsigned i = 0; i < sizeof uname / sizeof *uname; i++) if (!strcmp(uname[i].n, n)) return uname[i].at; return -1; }
void glUniform1i(GLint l, GLint v) {} void glUniform1f(GLint l, GLfloat v) { if (l >= 0) pr[pr_cur].u[l][0] = v; }
void glUniform4fv(GLint l, GLsizei n, const GLfloat *v) { if (l < 0) return; if (n > 18) { memcpy(skinK, v, n > 320 ? 5120 : n * 16); return; } if (l + n > 50) n = 50 - l; memcpy(pr[pr_cur].u[l], v, n * 16); } void b3g_uniform_arl(GLint l, const float *k, int r) {}

// ---------- вершины ----------
static struct { u8 on; u8 size; u16 type; int stride; const u8 *p; u32 buf; float v[4]; } at[16];
void glEnableVertexAttribArray(GLuint i) { at[i].on = 1; } void glDisableVertexAttribArray(GLuint i) { at[i].on = 0; }
void glVertexAttribPointer(GLuint i, GLint s, GLenum t, GLboolean n, GLsizei st, const void *p) { at[i].size = s; at[i].type = t; at[i].stride = st; at[i].p = p; at[i].buf = ab; }
void glVertexAttrib4f(GLuint i, GLfloat x, GLfloat y, GLfloat z, GLfloat w) { at[i].v[0] = x; at[i].v[1] = y; at[i].v[2] = z; at[i].v[3] = w; } void glVertexAttrib4fv(GLuint i, const GLfloat *v) { memcpy(at[i].v, v, 16); }
void glEnableClientState(GLenum a) {} void glDisableClientState(GLenum a) {} void glVertexPointer(GLint s, GLenum t, GLsizei st, const void *p) {} void glColorPointer(GLint s, GLenum t, GLsizei st, const void *p) {} void glTexCoordPointer(GLint s, GLenum t, GLsizei st, const void *p) {}

// ---------- кадр ----------
static DVLB_s *dvlb; static shaderProgram_s prog[S_COUNT]; static int prog_cur = -1, uM, uCM, uCA, uT0, uT1, uX;
static int gpu_fn(int f) { static const u8 m[8] = { GPU_NEVER, GPU_LESS, GPU_EQUAL, GPU_LEQUAL, GPU_GREATER, GPU_NOTEQUAL, GPU_GEQUAL, GPU_ALWAYS }; return m[f & 7]; }
static int gpu_bf(int f) { switch (f) { case 0: return GPU_ZERO; case 1: return GPU_ONE; case 0x300: return GPU_SRC_COLOR; case 0x301: return GPU_ONE_MINUS_SRC_COLOR; case 0x302: return GPU_SRC_ALPHA; case 0x303: return GPU_ONE_MINUS_SRC_ALPHA; case 0x304: return GPU_DST_ALPHA; case 0x305: return GPU_ONE_MINUS_DST_ALPHA; case 0x306: return GPU_DST_COLOR; case 0x307: return GPU_ONE_MINUS_DST_COLOR; case 0x308: return GPU_SRC_ALPHA_SATURATE; case 0x8001: return GPU_CONSTANT_COLOR; case 0x8002: return GPU_ONE_MINUS_CONSTANT_COLOR; case 0x8003: return GPU_CONSTANT_ALPHA; default: return GPU_ONE_MINUS_CONSTANT_ALPHA; } }
static int gpu_eq(int e) { return e == GL_FUNC_SUBTRACT ? GPU_BLEND_SUBTRACT : e == GL_FUNC_REVERSE_SUBTRACT ? GPU_BLEND_REVERSE_SUBTRACT : e == GL_MIN ? GPU_BLEND_MIN : e == GL_MAX ? GPU_BLEND_MAX : GPU_BLEND_ADD; }
static int gpu_op(int o) { return o == GL_REPLACE ? GPU_STENCIL_REPLACE : o == GL_INCR ? GPU_STENCIL_INCR : o == GL_DECR ? GPU_STENCIL_DECR : o == GL_INVERT ? GPU_STENCIL_INVERT : o == GL_INCR_WRAP ? GPU_STENCIL_INCR_WRAP : o == GL_DECR_WRAP ? GPU_STENCIL_DECR_WRAP : o == 0 ? GPU_STENCIL_ZERO : GPU_STENCIL_KEEP; }
int b3g_iniciar(void)
{
    if (inited) return 1; inited = 1; if (!C3D_Init(0x100000)) return 0; b3tex_init();
    screen = C3D_RenderTargetCreate(240, 800, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8); C3D_RenderTargetSetOutput(screen, GFX_TOP, GFX_LEFT, GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));
    dvlb = DVLB_ParseFile((u32 *)shaders_bin, sizeof shaders_bin); for (int i = 0; i < S_COUNT; i++) { shaderProgramInit(&prog[i]); shaderProgramSetVsh(&prog[i], &dvlb->DVLE[i]); }
#define L(n) shaderInstanceGetUniformLocation(prog[S_mesh].vertexShader, #n)
    uM = L(M); uCM = 4; uCA = 5; uT0 = 6; uT1 = 7; uX = 8; for (int i = 0; i < 12; i++) C3D_FixedAttribSet(i, 0, 0, 0, 1); for (int i = 0; i < 2; i++) { ring[i] = linearAlloc(RING); if (ring[i]) memset(ring[i], 0, RING), svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)ring[i], RING); } b3_print("GL: citro3d готов, линейной памяти %lu КБ", linearSpaceFree() >> 10); return 1;
}
static void forget(void);
static void fb_flush(void) { if (!fb_drawn) return; GPUCMD_AddWrite(GPUREG_FRAMEBUFFER_FLUSH, 1); GPUCMD_AddWrite(GPUREG_FRAMEBUFFER_INVALIDATE, 1); GPUCMD_AddWrite(GPUREG_EARLYDEPTH_CLEAR, 1); fb_drawn = 0; }
extern u64 gl_us[4]; static void frame(void) { if (in_frame) return; b3_gpu_stage = 1; u64 t = svcGetSystemTick(); C3D_FrameBegin(0); gl_us[3] += svcGetSystemTick() - t; b3_gpu_stage = 2; in_frame = 1; fb_drawn = 0; ring_at = 0; prog_cur = -1; cur_rt = 0; b3comb_reset(); forget(); }
static void wipe(GLbitfield m); static C3D_RenderTarget *target(void) { frame(); C3D_RenderTarget *t = cur_fbo ? tx[fb[cur_fbo].tex].target : screen; if (t && t != cur_rt) { fb_flush(); C3D_FrameDrawOn(t); cur_rt = t; wipe(GL_DEPTH_BUFFER_BIT); } return t; } // как на Vita: глубина при смене холста начинается заново, цвет остаётся
static void rows_box(float *x, float *y) { if (cur_fbo) { tx_t *t = &tx[fb[cur_fbo].tex]; *x = (float)t->t.pw / t->t.w; *y = (float)t->t.ph / t->t.h; } else { *x = 800.f / 960; *y = 240.f / 544; } }
static void window_(void) // окно и обрезка: на экране картинка повёрнута
{
    float kx, ky; rows_box(&kx, &ky); int x = S.vp[0] * kx + .5f, y = S.vp[1] * ky + .5f, w = S.vp[2] * kx + .5f, h = S.vp[3] * ky + .5f, X = 0, Y = 0, W = w, H = h;
    if (S.sc) { X = S.scr[0] * kx + .5f; Y = S.scr[1] * ky + .5f; W = S.scr[2] * kx + .5f; H = S.scr[3] * ky + .5f; if (X < 0) W += X, X = 0; if (Y < 0) H += Y, Y = 0; }
    if (cur_fbo) { C3D_SetViewport(x, y, w, h); C3D_SetScissor(S.sc ? GPU_SCISSOR_NORMAL : GPU_SCISSOR_DISABLE, X, Y, X + W, Y + H); }
    else { C3D_SetViewport(0, 0, 240, 800); if (X + W > 800) W = 800 - X; if (Y + H > 240) H = 240 - Y; C3D_SetScissor(S.sc ? GPU_SCISSOR_NORMAL : GPU_SCISSOR_DISABLE, Y, 800 - X - W, Y + H, 800 - X); }
}
static void window(void);
// ---------- прямая отправка: citro3d при каждом вызове повторяет всё состояние (26 мкс), здесь идёт только изменившееся ----------
void C3Di_UpdateContext(void); // то, чем по-прежнему ведает citro3d: холст, программа, картинки, ступени, туман
static float U[20][4], Us[20][4]; static struct { u32 e[4]; int w[10]; C3D_Tex *t[2]; u32 fog; } K; // что уже лежит в чипе
static void forget(void) { memset(Us, 255, sizeof Us); memset(&K, 255, sizeof K); }
static inline u32 *cw(u32 *p, u32 reg, u32 mask, u32 v) { p[0] = v; p[1] = reg | mask << 16; return p + 2; }
static u32 *send_u(u32 *p, int r, int n) // n рядов шейдера подряд; у чипа порядок w z y x
{
    p = cw(p, GPUREG_VSH_FLOATUNIFORM_CONFIG, 15, 0x80000000u | (uM + r)); const u32 *f = (const u32 *)U[r]; memcpy(Us[r], U[r], n * 16); u32 k = n * 4; p[0] = f[3]; p[1] = GPUREG_VSH_FLOATUNIFORM_DATA | 15 << 16 | (k - 1) << 20; p[2] = f[2]; p[3] = f[1]; p[4] = f[0]; p += 5; f += 4;
    for (int i = 1; i < n; i++, f += 4, p += 4) p[0] = f[3], p[1] = f[2], p[2] = f[1], p[3] = f[0]; if (k & 1 ^ 1) *p++ = 0; return p;
}
static void flush_u(int nx) { u32 *p = gpuCmdBuf + gpuCmdBufOffset; if (memcmp(U, Us, 128)) p = send_u(p, 0, 8); if (nx && memcmp(U + 8, Us + 8, nx * 16)) p = send_u(p, 8, nx); gpuCmdBufOffset = p - gpuCmdBuf; }
static void window(void) { int w[10] = { S.vp[0], S.vp[1], S.vp[2], S.vp[3], S.sc, S.scr[0], S.scr[1], S.scr[2], S.scr[3], (int)cur_fbo }; if (!S.sc) w[5] = w[6] = w[7] = w[8] = 0; if (memcmp(w, K.w, sizeof w)) { memcpy(K.w, w, sizeof w); window_(); } }
static void use(int s) { if (prog_cur != s) { C3D_BindProgram(&prog[s]); prog_cur = s; } }
#define UF(r, a, b, c, d) do { float *u_ = U[r]; u_[0] = a; u_[1] = b; u_[2] = c; u_[3] = d; } while (0)
#include "draw.inc"
static void wipe(GLbitfield m)
{
    draw_init();
    if (dump_on) b3_print("ВЫЗОВ очистка %x холст %d, маска %x, рез %d %d %d %d %d, окно %d %d %d %d, цвет %g %g %g", m, cur_fbo ? fb[cur_fbo].tex : 0, S.mask, S.sc, S.scr[0], S.scr[1], S.scr[2], S.scr[3], S.vp[0], S.vp[1], S.vp[2], S.vp[3], cc[0], cc[1], cc[2]);
    int vp[4]; memcpy(vp, S.vp, 16); S.vp[0] = S.vp[1] = 0; if (cur_fbo) S.vp[2] = tx[fb[cur_fbo].tex].t.w, S.vp[3] = tx[fb[cur_fbo].tex].t.h; else S.vp[2] = 960, S.vp[3] = 544; int sc = S.sc; if (m == GL_DEPTH_BUFFER_BIT) S.sc = 0; window(); S.sc = sc; memcpy(S.vp, vp, 16); // очистка не зависит от окна, только от обрезки
    use(S_mesh); UF(0, 1, 0, 0, 0); UF(1, 0, 1, 0, 0); UF(2, 0, 0, 0, -.5f); UF(3, 0, 0, 0, 1); UF(uCM, 0, 0, 0, 0); UF(uCA, cc[0], cc[1], cc[2], cc[3]); UF(uT0, 0, 0, 0, 0);
    C3D_DepthMap(true, 0, 1); C3D_CullFace(GPU_CULL_NONE); C3D_AlphaTest(false, GPU_ALWAYS, 0); C3D_StencilTest(false, GPU_ALWAYS, 0, 255, 255); C3D_ColorLogicOp(GPU_LOGICOP_COPY);
    C3D_DepthTest(true, GPU_ALWAYS, (m & GL_COLOR_BUFFER_BIT ? 15 : 0) | (m & GL_DEPTH_BUFFER_BIT ? GPU_WRITE_DEPTH : 0)); C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false); b3comb_flat();
    C3D_AttrInfo *ai = C3D_GetAttrInfo(); C3D_BufInfo *bi = C3D_GetBufInfo(); AttrInfo_Init(ai); BufInfo_Init(bi); AttrInfo_AddLoader(ai, 0, GPU_FLOAT, 4); AttrInfo_AddFixed(ai, 1); AttrInfo_AddFixed(ai, 2); AttrInfo_AddFixed(ai, 3); BufInfo_Add(bi, quad, 16, 1, 0); C3Di_UpdateContext(); flush_u(0); C3D_DrawArrays(GPU_TRIANGLE_STRIP, 0, 4); fb_drawn = 1; c3d_dirty = 1; memset(&K, 255, sizeof K); fog_cur = -1;
}
void glClear(GLbitfield m) { m &= GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT; if (m && target()) wipe(m); }
static void mem_report(void) // куда ушла память
{
    static unsigned last[N_TEX]; extern unsigned tx_seen[]; unsigned sz[16] = { 0 }, cnt[16] = { 0 }, old = 0, all = 0, big[4] = { 0 }, vr = 0; (void)last;
    for (int i = 1; i < N_TEX; i++) { tx_t *x = &tx[i]; if (!x->t.ok) continue; unsigned k = x->t.tex.size; if (x->rt || (u32)x->t.tex.data >= 0x1F000000u) { vr += k; continue; } int f = x->t.tex.fmt & 15; sz[f] += k; cnt[f]++; all += k; if (gl_frames - tx_seen[i] > 300) old += k; big[k > 200000 ? 3 : k > 60000 ? 2 : k > 20000 ? 1 : 0] += k; }
    extern unsigned long pk_stat[4]; if (pk_stat[1]) b3_print("СЖАТЫЕ ФАЙЛЫ: с карты %lu КБ, игре %lu КБ, чтение %lu мс, распаковка %lu мс", pk_stat[0] >> 10, pk_stat[1] >> 10, pk_stat[2] / 1000, pk_stat[3] / 1000);
    struct mallinfo m = mallinfo(); b3_print("ПАМЯТЬ: картинки %u КБ (давно не нужны %u), в видео %u; RGBA8 %u/%u 565 %u/%u ETC1 %u/%u ETC1A4 %u/%u; по размеру <20К %u, <60К %u, <200К %u, больше %u; куча занято %u КБ, линейной свободно %lu КБ, выброшено %u", all >> 10, old >> 10, vr >> 10, sz[0] >> 10, cnt[0], sz[3] >> 10, cnt[3], sz[12] >> 10, cnt[12], sz[13] >> 10, cnt[13], big[0] >> 10, big[1] >> 10, big[2] >> 10, big[3] >> 10, m.uordblks >> 10, linearSpaceFree() >> 10, evicted);
#ifdef B3_WATCH
    extern void b3_heap_top(void); b3_heap_top();
#endif
}
void b3g_presentar(int d)
{
    if (dump_on) b3_print("ПОКАЗ %d", d);
    static unsigned long long t; frame(); if (!cur_rt) { C3D_FrameDrawOn(screen); } b3_gpu_stage = 3; u64 t1 = svcGetSystemTick(); fb_flush(); if (ring_at) svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)ring[gl_frames & 1], ring_at); svcFlushProcessDataCache(CUR_PROCESS_HANDLE, 0x14000000u, 64 << 20); C3D_FrameSplit(GX_CMDLIST_FLUSH); C3D_FrameEnd(0); b3_gpu_stage = 0; gl_us[2] += svcGetSystemTick() - t1; in_frame = 0; bury(); if (b3tex_pump()) tex_moved = 1; b3_shot();
    if (gl_frames < 10) b3_print("КАДР %u: вызовов %u, кольцо %lu, холст %d", gl_frames + 1, gl_draws, ring_at, cur_rt == screen ? 0 : 1);
    static int dump = -1, dump_step; if (dump < 0) { dump = 0; FILE *f = fopen("dump.txt", "r"); if (f) { fscanf(f, "%d %d", &dump, &dump_step); fclose(f); } } dump_on = dump && ((int)gl_frames + 1 == dump || dump_step && (int)gl_frames + 1 > dump && ((int)gl_frames + 1 - dump) % dump_step == 0); // разбор одного кадра по вызовам
    unsigned long long n = svcGetSystemTick(); if (++gl_frames % 30 == 0) { if (gl_frames % 150 == 0) mem_report(); b3_print("КАДРЫ %u: %u мкс на кадр, вызовов %u, вершин %u, чип %d%%, команд %d%%, линейной %lu КБ, видео %lu КБ, кольцо %lu, мкс: рисование %u (отправка %u), конец %u, ожидание %u, картинок %u за %u, часы %u", gl_frames, (unsigned)((n - t) / 268 / 30), gl_draws / 30, gl_verts / 30, (int)(C3D_GetDrawingTime() * 6), (int)(C3D_GetCmdBufUsage() * 100), linearSpaceFree() >> 10, vramSpaceFree() >> 10, ring_at, (unsigned)(gl_us[0] / 268), (unsigned)(gl_us[1] / 268), (unsigned)(gl_us[2] / 8040), (unsigned)(gl_us[3] / 8040), b3_tex_n, b3_tex_us, b3_clocks / 30); b3_clocks = 0; memset(gl_us, 0, sizeof gl_us); b3_tex_n = b3_tex_us = 0; t = n; gl_draws = gl_verts = 0; }
}
int b3g_resolucion(int w, int h) { return 1; } void b3g_vblank(int e) {} void b3g_doblar(void) {} void *b3g_alloc(uint32_t n) { return linearMemAlign(n, 256); } void b3g_libre(void *p) { linearFree(p); }
