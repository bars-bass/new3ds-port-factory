// Состояние Direct3D 9, которое видит рисующая часть (gfx_null.c, позже PICA200).
#pragma once
#include "rt.h"
enum { K_D3D = 1, K_DEV, K_TEX, K_SURF, K_VB, K_IB, K_DECL, K_VS, K_PS, K_SB, K_CHAIN, K_QUERY };
enum { O_VT, O_REF, O_KIND, O_W, O_H, O_LEVELS, O_FMT, O_USAGE, O_POOL, O_DATA, O_SIZE, O_GEN, O_PARENT, O_LEVEL, O_HOST, O_FREE, O_SUB = 16, O_N = 32 };
#define F(o, i) R32((o) + 4 * (i))                      // поле объекта в памяти игры
typedef struct {
  u32 rs[256], tss[8][34], samp[16][14], tex[16], vs, ps, decl, fvf, ib, vb[8], vboff[8], vbstride[8], rt, ds, vp[6], light_on[8], scissor[4];
  float world[4][16], view[16], proj[16], texm[8][16], mtl[17], light[8][26], vsc[256][4], psc[32][4];
  u32 frame, draws, prims, clears, in_scene, back;        // back – кадровый буфер
  u32 dirty; } D3D;                                     // что менялось с прошлого рисования
enum { DT = 1, DS = 2, DX = 4 };                        // текстуры и слои, режимы, матрицы и свет
extern D3D d3;
u32 fmt_bits(u32 f); u32 level_off(u32 tex, u32 lv); u32 level_size(u32 fmt, u32 w, u32 h); u32 fvf_stride(u32 fvf);
typedef struct { u32 prim, count, indexed, base, start, min, nv, stride, up_v, up_i, up_ifmt; } Draw;
void gfx_init(u32 w, u32 h); void gfx_clear(u32 flags, u32 color, float z, u32 st); void gfx_draw(const Draw*); void gfx_present(void); void gfx_free(u32 obj);
void gfx_take(u32 tex);                                  // забрать точки текстуры в видеопамять
void gfx_blit(u32 src, const s32* sr, u32 dst, const s32* dr, int linear);      // копия прямоугольника (x0 y0 x1 y1) в кадр или в текстуру-цель
void gfx_fill(u32 dst, const s32* r, u32 color);
void gfx_read(u32 obj, u32 addr, u32 pitch, u32 fmt);    // точки кадра или текстуры-цели в память игры
void gfx_restore(u32 tex);                               // вернуть точки текстуры в память игры, если отрисовка их забрала
