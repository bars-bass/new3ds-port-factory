#pragma once
#include <3ds.h>
#include <citro3d.h>
typedef struct { C3D_Tex tex; int ok, w, h, pw, ph; float us, vs; } b3tex_t; // us, vs – какую часть квадрата PICA занимает картинка
void b3tex_init(void); void b3tex_dxt(b3tex_t *t, int type, int w, int h, const void *src); void b3tex_rgba(b3tex_t *t, int w, int h, const void *src, int bgra); void b3_shot(void); void b3tex_cancel(b3tex_t *t); int b3tex_pump(void);
extern unsigned b3_tex_us, b3_tex_n;
