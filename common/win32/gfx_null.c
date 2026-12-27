// Рисующая часть без картинки: только считает.
#include "gfx.h"
void gfx_init(u32 w, u32 h) { }
void gfx_clear(u32 f, u32 col, float z, u32 s) { }
void gfx_draw(const Draw* d) { }
void gfx_free(u32 o) { }
void gfx_present(void) { if (d3.frame < 5 || d3.frame % 120 == 0) LOG("кадр %u: вызовов %u, треугольников %u, память игры %u КБ (пик %u)", d3.frame, d3.draws, d3.prims, mem_used >> 10, mem_peak >> 10); }
void gfx_restore(u32 o) { }
void gfx_take(u32 o) { }
void gfx_blit(u32 s, const s32* a, u32 d, const s32* b, int l) { }
void gfx_fill(u32 d, const s32* r, u32 c) { }
void gfx_read(u32 o, u32 a, u32 p, u32 f) { }
