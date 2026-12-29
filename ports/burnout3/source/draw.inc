// Отрисовка: часть gl.c. Вариант вершинной программы (номера – как в nat_var порта для Vita) -> шейдер PICA и его числа.
typedef struct { float x, y, z, w; } v4; static inline v4 row(const float *f) { return (v4){ f[0], f[1], f[2], f[3] }; }
static inline v4 mix(v4 a, float s, v4 b, float t) { return (v4){ a.x * s + b.x * t, a.y * s + b.y * t, a.z * s + b.z * t, a.w * s + b.w * t }; }
static inline void put(int r, v4 a) { memcpy(U[r], &a, 16); }
static C3D_Tex white, proj; static float *quad; static struct { float a, b, cap, far, n; C3D_FogLut l; } fogs[4]; static int fog_n, fog_cur = -1;
static void draw_init(void)
{
    if (quad) return; quad = linearAlloc(64); for (int i = 0; i < 4; i++) quad[i * 4] = i & 1 ? 1 : -1, quad[i * 4 + 1] = i & 2 ? 1 : -1, quad[i * 4 + 2] = 0, quad[i * 4 + 3] = 1; svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)quad, 64);
    C3D_TexInit(&white, 8, 8, GPU_RGBA8); memset(white.data, 255, white.size); svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)white.data, white.size);
}
// ---------- какие входы у варианта: цвет, координаты, вторые координаты или нормаль (-1 – нет) ----------
static const signed char inputs[33][3] = { { -1, 2, 1 }, { -1, 2, 1 }, { 2, 1, -1 }, { -1, -1, -1 }, { 1, 2, -1 }, { 1, 2, -1 }, { 1, 2, -1 }, { 3, 2, 1 }, { 1, -1, -1 }, { -1, 1, -1 }, { 1, 2, 3 }, { -1, 1, -1 }, { -1, 1, 2 }, { 1, 2, -1 }, { 1, 2, 3 }, { -1, -1, -1 }, { 1, 2, 3 }, { -1, 1, 2 }, { 1, 2, -1 }, { 1, 2, 3 }, { -1, 3, 1 }, { 2, 1, -1 }, { 1, 2, -1 }, { 2, 3, 1 }, { 1, 2, -1 }, { 2, -1, 1 }, { -1, 1, -1 }, { -1, -1, -1 }, { -1, -1, -1 }, { -1, -1, -1 }, { -1, 1, -1 }, { 2, 1, -1 }, { 1, 2, -1 } };
static const u8 shader_of[33] = { S_car, S_lit, S_screen, S_sky, S_mesh, S_mesh, S_refl, S_spec, S_prof, S_mesh, S_screen, S_lin, S_mesh2, S_mesh, S_screen, S_mesh, S_mesh2, S_screen, S_screen, S_mesh2, S_car, S_screen, S_meshn, S_spec, S_proj, S_mesh, S_mesh, S_mesh, S_mesh, S_mesh, S_mesh, S_meshn, S_mesh };
// ряды K: x y z w, окно 58 и 59, предел тумана (-1 – нет)
static const signed char rows[33][7] = { { 9, 8, 10, 12, 13, 14, -1 }, { 0, 1, 2, 3, 8, 9, 5 }, { -1 }, { 0, 1, -1, 2, 4, 5, -1 }, { 0, 1, 2, 3, 4, 5, -1 }, { 1, 2, 3, 4, 6, 7, 5 }, { 1, 2, 3, 4, 7, 8, -1 }, { 4, 5, 7, 6, 9, 10, 8 }, { 0, 1, 2, 3, 5, 6, -1 }, { 0, 1, 2, 3, 4, 5, -1 }, { -1 }, { 0, 1, 2, 3, 5, 6, -1 }, { 0, 1, 2, 3, 4, 6, -1 }, { 0, 1, 2, 3, 4, 5, -1 }, { -1 }, { 0, 1, 2, 3, 5, 6, -1 }, { 0, 1, 2, 3, -1, 4, -1 }, { -1 }, { -1 }, { 0, 1, 2, 3, -1, 4, -1 }, { -1 }, { -1 }, { 0, 1, 2, 3, 4, 5, -1 }, { 4, 5, 7, 6, 9, 10, 8 }, { 0, 1, 2, 3, 6, 7, 4 }, { 5, 6, 7, 8, 10, 11, 9 }, { 0, 1, 2, 3, 5, 6, 4 }, { -1 }, { -1 }, { -1 }, { U_M, U_M + 1, U_M + 2, U_M + 3, U_V58, U_V59, U_FZ }, { -1, -1, -1, -1, U_V58, U_V59, U_FZ }, { U_M, U_M + 1, U_M + 2, U_M + 3, -1, -1, -1 } };
static v4 texmap(int st, const float (*u)[4]) // координаты игры -> координаты PICA (ось v снизу вверх, картинка занимает часть квадрата)
{
    const tx_t *x = &tx[bound[st]]; const float *t = u[U_TS + st]; float us = x->t.ok ? x->t.us : 1, vs = x->t.ok ? x->t.vs : 1, sx = t[0] * us, sy = t[1] * vs, ox = 0, oy = 0; int up = x->rt ? t[2] < .5f : t[2] > .5f;
    if (t[3] > .5f) ox = us, sx = -sx; if (!up) oy = vs, sy = -sy; if (x->film) oy += 1 - vs; return (v4){ sx, sy, ox, oy };
}
static void put_screen(v4 x, v4 y, v4 z, v4 w) // нормированные координаты -> часть холста, на экране ещё и поворот
{
    float W = 960, H = 544; if (cur_fbo) W = S.vp[2], H = S.vp[3]; float sx = S.vp[2] / W, ox = cur_fbo ? 0 : (2 * S.vp[0] + S.vp[2]) / W - 1, sy = S.vp[3] / H, oy = cur_fbo ? 0 : (2 * S.vp[1] + S.vp[3]) / H - 1; x = mix(x, sx, w, ox); y = mix(y, sy, w, oy);
    if (cur_fbo) put(0, x), put(1, y); else put(0, y), put(1, mix(x, -1, x, 0)); put(2, z); put(3, w);
}
static void fog(int on, const float *fc, const float *fp, float cap, v4 z, v4 w) // линейный туман игры от глубины z = A*w + B; глубина на чипе – w / b3_far
{
    if (!on) { if (K.fog) { K.fog = 0; C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false); } return; }
    float lw = w.x * w.x + w.y * w.y + w.z * w.z, A = lw > 1e-9f ? (z.x * w.x + z.y * w.y + z.z * w.z) / lw : 1, B = z.w - A * w.w; int k; if (cap <= 0) cap = 1e9f;
    for (k = 0; k < 4; k++) if (fogs[k].far == b3_far && fogs[k].a == fp[0] && fogs[k].b == fp[1] * A && fabsf(fogs[k].n - fp[1] * B) < .002f && fogs[k].cap == cap) break;
    if (k == 4) { k = fog_n++ & 3; fogs[k].far = b3_far; fogs[k].a = fp[0]; fogs[k].b = fp[1] * A; fogs[k].n = fp[1] * B; fogs[k].cap = cap; float d[256]; for (int i = 0; i <= 128; i++) { float t = A * b3_far * i / 128 + B; if (t > cap) t = cap; t = fp[0] + t * fp[1] - 1; t = t < 0 ? 0 : t > 1 ? 1 : t; if (i < 128) d[i] = t; if (i) d[127 + i] = t - d[i - 1]; } FogLut_FromArray(&fogs[k].l, d); if (fog_cur == k) fog_cur = -1; }
    u32 col = (u32)(fc[0] * 255) | (u32)(fc[1] * 255) << 8 | (u32)(fc[2] * 255) << 16; if (K.fog == (col | 1u << 24) && fog_cur == k) return; K.fog = col | 1u << 24; C3D_FogGasMode(GPU_FOG, GPU_PLAIN_DENSITY, false); C3D_FogColor(col); if (fog_cur != k) C3D_FogLutBind(&fogs[k].l); fog_cur = k;
}
static int gsize(int t) { return t == GL_FLOAT ? 4 : t == GL_UNSIGNED_SHORT || t == GL_SHORT ? 2 : 1; }
static int dump_on; static u8 *car_ring(const u16 **ix, u32 n); unsigned gl_lost, gl_var[33];
static void draw_(int prim, int first, int n, const u16 *ix);
u64 gl_us[4]; static void draw(int prim, int first, int n, const u16 *ix) { if (gl_frames % 30 != 28) { draw_(prim, first, n, ix); return; } u64 t = svcGetSystemTick(); draw_(prim, first, n, ix); gl_us[0] += svcGetSystemTick() - t; } // спросить время стоит дорого: меряем один кадр из 30
// Буквы рассчитаны на 640x480 и на нашем экране бывают шириной в одну-две точки: узкая могла не попасть ни на одну, у «D» пропадала палочка. Прямоугольник буквы сдвигается на целые точки.
static void snap_text(const u8 *v, u32 st, const u16 *ix, int n, float ax, float bx, float ay, float by)
{
    for (int i = 0; i + 5 < n; i += 6)
    {
        float *q[6], x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; int ok = 1; for (int k = 0; k < 6; k++) { q[k] = (float *)(v + ix[i + k] * st); if (q[k][0] < x0) x0 = q[k][0]; if (q[k][0] > x1) x1 = q[k][0]; if (q[k][1] < y0) y0 = q[k][1]; if (q[k][1] > y1) y1 = q[k][1]; }
        float X0 = ax * x0 + bx, X1 = ax * x1 + bx, Y0 = ay * y0 + by, Y1 = ay * y1 + by; if (!(X1 - X0 > .1f) || X1 - X0 > 28 || !(Y1 - Y0 > .1f) || Y1 - Y0 > 20) continue;
        for (int k = 0; k < 6; k++) if ((q[k][0] != x0 && q[k][0] != x1) || (q[k][1] != y0 && q[k][1] != y1)) ok = 0; if (!ok) continue;
        X0 = floorf(X0 + .5f); X1 = floorf(X1 + .5f); if (X1 < X0 + 1) X1 = X0 + 1; Y0 = floorf(Y0 + .5f); Y1 = floorf(Y1 + .5f); if (Y1 < Y0 + 1) Y1 = Y0 + 1;
        float nx[2] = { (X0 - bx) / ax, (X1 - bx) / ax }, ny[2] = { (Y0 - by) / ay, (Y1 - by) / ay }; u8 rx[6], ry[6]; for (int k = 0; k < 6; k++) rx[k] = q[k][0] == x1, ry[k] = q[k][1] == y1; for (int k = 0; k < 6; k++) q[k][0] = nx[rx[k]], q[k][1] = ny[ry[k]];
    }
}
static void draw_(int prim, int first, int n, const u16 *ix)
{
    pr_t *p = &pr[pr_cur]; int var = p->var; if (var < 0 || var > 32 || n < 3 || prim < GL_TRIANGLES || (S.cull && S.cm == GL_FRONT_AND_BACK)) return; if (!S.mask && !(S.dt && S.dm)) return; C3D_RenderTarget *t = target(); if (!t) { gl_lost++; return; } draw_init();
    const float (*u)[4] = (const float (*)[4])p->u; int in[4] = { 0, inputs[var][0], inputs[var][1], inputs[var][2] }, sh_ = shader_of[var], mx = first + n - 1; const u8 *q[4];
    // --- индексы и вершины: из памяти Xbox напрямую, остальное – через кольцо
    if (ix && !IS_LINEAR(ix)) { if (!(ix = ring_copy(ix, n * 2))) { gl_lost++; return; } }
    int need = 0; for (int i = 0; i < 4; i++) if (in[i] >= 0) { const typeof(*at) *a = &at[in[i]]; if (!a->on) { in[i] = -1; continue; } q[i] = a->buf ? buf_ptr(a->buf) + (u32)a->p : a->p; if (!IS_LINEAR(q[i])) need = 1; }
    if (in[0] < 0) { gl_lost++; return; }
    if (need) { if (ix && var != 20) { mx = 0; for (int i = 0; i < n; i++) if (ix[i] > mx) mx = ix[i]; } const u8 *lo = q[0]; int st = at[in[0]].stride; for (int i = 1; i < 4; i++) if (in[i] >= 0 && q[i] < lo) lo = q[i]; const u8 *d = var == 20 ? car_ring(&ix, ix ? n : mx + 1) : ring_copy(lo, (mx + 1) * st); if (!d) { gl_lost++; return; } for (int i = 0; i < 4; i++) if (in[i] >= 0) q[i] = d + (q[i] - lo); }
    int o[4], na = 0; for (int i = 0; i < 4; i++) if (in[i] >= 0) { int k = na++; while (k && q[o[k - 1]] > q[i]) o[k] = o[k - 1], k--; o[k] = i; } // по порядку в памяти
    u32 fmt = 0, perm = 0, ld[12], nl = 0, nc = 0, at_ = 0, pst = 0; u64 cmp = 0; const u8 *base = 0; memset(ld, 0, sizeof ld);
    for (int k = 0; k < na; k++)
    {
        int i = o[k]; const typeof(*at) *a = &at[in[i]]; u32 st = a->stride ? a->stride : a->size * gsize(a->type), gap = base ? (u32)(q[i] - base) - at_ : 0; fmt |= ((a->type == GL_FLOAT ? 3 : a->type == GL_UNSIGNED_SHORT || a->type == GL_SHORT ? 2 : 1) | (a->size - 1) << 2) << (4 * k); perm |= i << (4 * k);
        if (!base || (int)gap < 0 || (gap & 3) || gap > 32 || nc > 8 || pst != st) {
            if (nl) { while (at_ < pst && nc < 12) { u32 g = pst - at_; if (g > 16) g = 16; if (g < 4) break; cmp |= (u64)(11 + g / 4) << (4 * nc++); at_ += g; } u32 *pl = &ld[(nl - 1) * 3]; pl[1] = (u32)cmp; pl[2] = (u32)(cmp >> 32) | pst << 16 | nc << 28; }
            base = q[i]; at_ = 0; nc = 0; cmp = 0; gap = 0; pst = st; ld[nl * 3] = osConvertVirtToPhys(base) - 0x18000000u; nl++;
        }
        while (gap && nc < 11) { u32 g = gap > 16 ? 16 : gap; cmp |= (u64)(11 + g / 4) << (4 * nc++); gap -= g; at_ += g; } cmp |= (u64)k << (4 * nc++); at_ += a->size * gsize(a->type); u32 *l = &ld[(nl - 1) * 3]; l[1] = (u32)cmp; l[2] = (u32)(cmp >> 32) | st << 16 | nc << 28;
    }
    if (nl) { while (at_ < pst && nc < 12) { u32 g = pst - at_; if (g > 16) g = 16; if (g < 4) break; cmp |= (u64)(11 + g / 4) << (4 * nc++); at_ += g; } u32 *pl = &ld[(nl - 1) * 3]; pl[1] = (u32)cmp; pl[2] = (u32)(cmp >> 32) | pst << 16 | nc << 28; }
    int tot = na; u32 used = 0; for (int k = 0; k < na; k++) used |= 1u << o[k];
    for (int i = 0; i < 4; i++) if (!(used & (1u << i))) perm |= (u32)i << (4 * tot++);
    // --- шейдер и матрица
    use(sh_); const float *sc = u[U_SC], *zp = u[U_ZP]; v4 x, y, z = { 0, 0, 0, 0 }, w = { 0, 0, 0, 1 }, cm = { 0, 0, 0, 0 }, ca = { 1, 1, 1, 1 }; const signed char *R = rows[var]; int depth = S.dt; const float *K58 = 0, *K59 = 0; float cap = 0; int obj = var >= 30;
    if (sh_ == S_screen)
    {
        x = (v4){ sc[0], 0, 0, sc[1] }; y = (v4){ 0, sc[2], 0, sc[3] }; z = (v4){ 0, 0, 0, -.5f }; put_screen(x, y, z, w);
        v4 s = { 1, 1, 1, 1 }, o = { 0, 0, 0, 0 }; if (var == 2 || var == 21) s = (v4){ 1, 1, 0, 0 }, o = (v4){ u[0][0], u[0][1], 0, u[0][3] }; else if (var == 10) s = row(u[1]), o = (v4){ u[0][0] * s.x, u[0][1] * s.y, u[0][2] * s.z, u[0][3] * s.w }; else if (var == 18) s = row(u[0]), o = row(u[1]);
        put(uX, s); put(uX + 1, o); UF(uX + 2, 1e-6f, 0, 0, 0);
    }
    else
    {
        static const float one[4] = { 1, 1, 1, 1 }, zero[4]; static const float S16[4] = { 16777215.f, 16777215.f, 16777215.f, 1 }; const float *Rz = 0;
        if (var == 31) x = (v4){ 1, 0, 0, 0 }, y = (v4){ 0, 1, 0, 0 }, z = (v4){ 0, 0, 1, 0 }, w = (v4){ 0, 0, 0, 1 };
        else if (var == 20) x = row(skinK[176]), y = row(skinK[177]), z = row(skinK[178]), w = row(skinK[179]);
        else x = row(u[R[0]]), y = row(u[R[1]]), w = row(u[R[3]]), z = R[2] >= 0 ? row(u[R[2]]) : w;
        v4 cz = z; if (var == 20) K58 = skinK[122], K59 = skinK[123]; else K58 = R[4] >= 0 ? u[R[4]] : one, K59 = R[5] >= 0 ? u[R[5]] : zero;
        if (var != 32) { x = mix(x, K58[0] * sc[0], w, K59[0] * sc[0] + sc[1]); y = mix(y, K58[1] * sc[2], w, K59[1] * sc[2] + sc[3]); z = mix(z, K58[2] / 16777215.f, w, K59[2] / 16777215.f); }
        if (var == 3) z = mix(w, .9999f, w, 0); if (!depth) z = mix(w, .5f, w, 0); put_screen(x, y, mix(z, -1, z, 0), w);
        if (var != 20 && R[6] >= 0) cap = u[R[6]][R[6] == U_FZ ? 0 : 2]; int on = u[U_FP][2] > .5f && var != 20 && R[6] >= 0 && (obj || b3comb_fogged(p->comb)); fog(on, u[U_FG], u[U_FP], cap, cz, w);
        const float (*kk)[4] = var == 20 ? 0 : u; v4 t1 = texmap(1, u);
        switch (sh_)
        {
        case S_sky: { v4 a = texmap(0, u), rx = row(u[0]), ry = row(u[1]); put(uX, mix(rx, u[3][2] * a.x, w, u[3][2] * a.x + a.z)); put(uX + 1, mix(ry, u[3][3] * a.y, w, u[3][2] * a.y + a.w)); put(uX + 2, w); break; }
        case S_lin: put(uX, (v4){ 0, 0, u[4][0] * t1.x, u[4][0] * u[4][1] * t1.x + t1.z }); put(uX + 1, (v4){ u[4][0] * t1.y, 0, 0, u[4][0] * u[4][1] * t1.y + t1.w }); break;
        case S_proj: { v4 rx = row(u[0]), ry = row(u[1]); put(uX, mix(rx, u[5][1] * t1.x, w, u[5][1] * t1.x + t1.z)); put(uX + 1, mix(ry, u[5][3] * t1.y, w, u[5][2] * t1.y + t1.w)); put(uX + 2, w); break; }
        case S_refl: put(uX, row(u[0])); break;
        case S_spec: put(uX, row(u[0])); put(uX + 1, row(u[1])); UF(uX + 2, 0, u[2][0] > 0 ? 1 : 0, 0, u[2][3]); break;
        case S_lit: put(uX, row(u[4])); put(uX + 1, row(u[6])); put(uX + 2, row(u[7])); break;
        case S_prof: put(uX, mix(cz, u[4][0], cz, 0)); break;
        case S_car: if (var == 20) { for (int i = 0; i < 3; i++) put(uX + i, row(skinK[180 + i])); for (int i = 0; i < 4; i++) put(uX + 3 + i, row(skinK[160 + i])); put(uX + 7, row(skinK[172])); put(uX + 8, row(skinK[175])); } else { for (int i = 0; i < 8; i++) put(uX + i, row(u[i])); put(uX + 8, row(u[11])); } break;
        }
    }
    if (sh_ == S_screen) fog(0, 0, 0, 0, z, w);
    // --- цвет вершин
    const float b = 1 / 255.f; if (in[1] >= 0) cm = (v4){ b, b, b, b }, ca = (v4){ 0, 0, 0, 0 }; if (var == 15) ca = row(u[4]); if (var == 22) cm = (v4){ 2 * b, 2 * b, 2 * b, 2 * b }; if (var == 23) cm.w = 0, ca.w = 1; if (var == 25) cm = (v4){ u[4][0] * b, u[4][0] * b, u[4][0] * b, 0 }, ca.w = .5f;
    if (var == 32) cm = (v4){ 2 * b, 2 * b, 2 * b, b }; if (var == 30) ca = row(u[U_COL]), ca.w = 1; if (var == 31) cm.w = 0, ca.w = 1; if (in[1] < 0 && !obj && var != 15) ca = (v4){ 0, 0, 0, 0 }; put(uCM, cm); put(uCA, ca);
    // --- картинки
    v4 a = texmap(0, u); if (var == 5) a.z += u[0][0] * a.x, a.w += u[0][1] * a.y; if (var == 6) a.z += u[5][0] * a.x, a.w += u[5][1] * a.y; if (var == 7 || var == 23) a.z += u[3][0] * a.x, a.w += u[3][1] * a.y; if (var == 8) a.x *= b, a.y *= b; put(uT0, a);
    a = texmap(1, u); if (var == 12) a.z += u[5][3] * a.x; if (var == 6) a = (v4){ u[6][2] * a.x, u[6][2] * a.y, a.z + u[6][2] * a.x, a.w + u[6][2] * a.y }; put(uT1, a);
    if (tex_moved) K.t[0] = K.t[1] = (C3D_Tex *)-1, tex_moved = 0;
    for (int i = 0; i < 2; i++) { if (i && (obj || !b3comb_second(p->comb))) continue; tx_t *x_ = &tx[bound[i]]; tx_seen[bound[i]] = gl_frames; C3D_Tex *g = x_->t.ok ? &x_->t.tex : &white; if (!i && sh_ == S_sky) { proj = *g; proj.param = (proj.param & ~(7u << 28)) | GPU_TEXTURE_MODE(GPU_TEX_PROJECTION); g = &proj; K.t[0] = 0; } if (K.t[i] != g) K.t[i] = g, C3D_TexBind(i, g); }
    // --- состояние
    int af = obj ? GPU_GREATER : (int)b3comb_atest(p->comb), ar = obj ? (int)(u[U_AREF][0] * 255) : (int)u[U_FP][3]; if (!obj) af = af ? gpu_fn(af) : GPU_ALWAYS; ar = ar < 0 ? 0 : ar > 255 ? 255 : ar;
    u32 e[4] = { af | ar << 8 | (sh_ == S_screen) << 16 | depth << 17 | (S.df_ & 7) << 18 | S.mask << 21 | (depth && S.dm) << 25 | S.st << 26, S.blend ? 1 | S.eq << 1 | S.sf << 17 : 0, S.blend ? S.df : 0, !S.cull ? 0 : 1 + ((S.cm == GL_BACK) == (S.ff == GL_CCW)) }; if (S.st) e[2] ^= S.sfn << 16 ^ S.sref << 24, e[3] ^= S.smsk << 8 ^ S.swm << 16 ^ (S.sop[0] * 7 ^ S.sop[1] * 31 ^ S.sop[2] * 113) << 20;
    if (memcmp(e, K.e, sizeof e))
    {
        memcpy(K.e, e, sizeof e); C3D_AlphaTest(af != GPU_ALWAYS, af, ar); if (sh_ == S_screen) C3D_DepthMap(true, 0, 0); else C3D_DepthMap(false, 0, 1.f / b3_far);
        if (S.blend) C3D_AlphaBlend(gpu_eq(S.eq), gpu_eq(S.eq), gpu_bf(S.sf), gpu_bf(S.df), gpu_bf(S.sf), gpu_bf(S.df)); else C3D_ColorLogicOp(GPU_LOGICOP_COPY);
        C3D_DepthTest(depth, gpu_fn(S.df_), S.mask | (depth && S.dm ? GPU_WRITE_DEPTH : 0)); C3D_CullFace(!S.cull ? GPU_CULL_NONE : (S.cm == GL_BACK) == (S.ff == GL_CCW) ? GPU_CULL_BACK_CCW : GPU_CULL_FRONT_CCW);
        C3D_StencilTest(S.st, gpu_fn(S.sfn), S.sref, S.smsk, S.swm); C3D_StencilOp(gpu_op(S.sop[0]), gpu_op(S.sop[1]), gpu_op(S.sop[2]));
    }
    window(); if (obj) b3comb_object(var == 32); else b3comb_use(p->comb, (float (*)[4])u[U_CK]);
    if (var == 2 && need && ix && prim == GL_TRIANGLES && !cur_fbo && S.vp[2] == 960 && S.vp[3] == 544 && x.y == 0 && y.x == 0 && x.x > 0 && y.y < 0) snap_text(q[0], at[in[0]].stride, ix, n, x.x * 400, (x.w + 1) * 400, y.y * -120, (1 - y.w) * 120);
    if (dump_on) { const float *f = (const float *)q[0]; b3_print("ВЫЗОВ в%d к%d холст %d, %s%d из %d, окно %d %d %d %d рез %d %d %d %d %d, картинки %d%s %d%s, смеш %d %x %x, глуб %d %x %d, маска %x, прозр %d>%d, отсеч %d %x %x, трафарет %d", var, p->comb, cur_fbo ? fb[cur_fbo].tex : 0, ix ? "инд " : "", n, prim, S.vp[0], S.vp[1], S.vp[2], S.vp[3], S.sc, S.scr[0], S.scr[1], S.scr[2], S.scr[3], bound[0], tx[bound[0]].t.ok ? "" : "-", bound[1], tx[bound[1]].t.ok ? "" : "-", S.blend, S.sf, S.df, S.dt, S.df_, S.dm, S.mask, af, ar, S.cull, S.cm, S.ff, S.st);
        b3_print("   v0 %g %g %g %g  M %.4g %.4g %.4g %.4g | %.4g %.4g %.4g %.4g | %.4g %.4g %.4g %.4g  T0 %.3g %.3g %.3g %.3g SC %g %g %g %g C %.3g %.3g", f[0], f[1], f[2], f[3], x.x, x.y, x.z, x.w, y.x, y.y, y.z, y.w, w.x, w.y, w.z, w.w, texmap(0, u).x, texmap(0, u).y, texmap(0, u).z, texmap(0, u).w, sc[0], sc[1], sc[2], sc[3], ca.x, ca.w); for (int i = 0; i < 2; i++) { const tx_t *g = &tx[bound[i]]; b3_print("   гнездо %d: %d, %dx%d -> %dx%d%s%s us %.3f vs %.3f TS %g %g %g %g", i, bound[i], g->t.w, g->t.h, g->t.tex.width, g->t.tex.height, g->rt ? " холст" : "", g->t.ok ? "" : " НЕТ", g->t.us, g->t.vs, u[U_TS + i][0], u[U_TS + i][1], u[U_TS + i][2], u[U_TS + i][3]); } if (sh_ == S_car) { b3_print("   C0a %g %g %g %g %g %g %g %g C1a %g %g %g %g %g %g %g %g", u[U_CK][3], u[U_CK + 1][3], u[U_CK + 2][3], u[U_CK + 3][3], u[U_CK + 4][3], u[U_CK + 5][3], u[U_CK + 6][3], u[U_CK + 7][3], u[U_CK + 8][3], u[U_CK + 9][3], u[U_CK + 10][3], u[U_CK + 11][3], u[U_CK + 12][3], u[U_CK + 13][3], u[U_CK + 14][3], u[U_CK + 15][3]); } if (sh_ == S_car) for (int i = 0; i < 9; i++) b3_print("   v0X%d %g %g %g %g", i, U[uX + i][0], U[uX + i][1], U[uX + i][2], U[uX + i][3]); b3_print("   C0 %g %g %g %g  C1 %g %g %g %g  v1 %g %g", u[U_CK][0], u[U_CK][1], u[U_CK][2], u[U_CK][3], u[U_CK + 8][0], u[U_CK + 8][1], u[U_CK + 8][2], u[U_CK + 8][3], in[3] >= 0 ? ((float *)q[3])[0] : 0, 0.f); if (in[1] >= 0) for (int i = 0; i < 4 && i < n; i++) { int k = ix ? ix[i] : first + i, s0 = at[in[0]].stride, s1 = at[in[1]].stride; const float *g = (const float *)(q[0] + k * s0); b3_print("   верш %d: %g %g %g %g цвет %08lX", k, g[0], g[1], g[2], g[3], *(u32 *)(q[1] + k * s1)); } if (var == 20) { static const u8 kk[] = { 180, 181, 182, 160, 161, 162, 163, 172, 175 }; for (int i = 0; i < 9; i++) b3_print("   K%d %.4g %.4g %.4g %.4g", kk[i] - 64, skinK[kk[i]][0], skinK[kk[i]][1], skinK[kk[i]][2], skinK[kk[i]][3]); } if (var == 0) for (int i = 0; i < 12; i++) b3_print("   K%d %g %g %g %g", i, u[i][0], u[i][1], u[i][2], u[i][3]); if (var == 0) b3_print("   нормаль %08lX CK %g %g", *(u32 *)q[3], u[U_CK][3], u[U_CK + 8][3]); }
    int pt = prim == GL_TRIANGLE_STRIP ? GPU_TRIANGLE_STRIP : prim == GL_TRIANGLE_FAN ? GPU_TRIANGLE_FAN : GPU_TRIANGLES; int timed = gl_frames % 30 == 28; u64 t_ = timed ? svcGetSystemTick() : 0; c3d_update(); static const u8 nx[S_COUNT] = { [S_lin] = 2, [S_sky] = 3, [S_proj] = 3, [S_refl] = 1, [S_spec] = 3, [S_lit] = 3, [S_car] = 9, [S_prof] = 1, [S_screen] = 3 }; flush_u(nx[sh_]);
    u32 *g = gpuCmdBuf + gpuCmdBufOffset; g = cw(g, GPUREG_ATTRIBBUFFERS_LOC, 15, 0x18000000u >> 3); g[0] = fmt; g[1] = GPUREG_ATTRIBBUFFERS_FORMAT_LOW | 15 << 16 | 13u << 20 | 1u << 31; g[2] = (0xFFFu & ~((1u << na) - 1)) << 16 | (u32)(tot - 1) << 28; memcpy(g + 3, ld, 48); g += 15; *g++ = 0;
    g = cw(g, GPUREG_VSH_INPUTBUFFER_CONFIG, 11, 0xA0000000u | (tot - 1)); g = cw(g, GPUREG_VSH_NUM_ATTR, 15, tot - 1); g = cw(g, GPUREG_VSH_ATTRIBUTES_PERMUTATION_LOW, 15, perm); g = cw(g, GPUREG_VSH_ATTRIBUTES_PERMUTATION_HIGH, 15, 0); int tri = ix && pt == GPU_TRIANGLES;
    g = cw(g, GPUREG_PRIMITIVE_CONFIG, 2, tri ? 0x300 : pt); g = cw(g, GPUREG_RESTART_PRIMITIVE, 15, 1); g = cw(g, GPUREG_INDEXBUFFER_CONFIG, 15, ix ? (osConvertVirtToPhys(ix) - 0x18000000u) | 1u << 31 : 1u << 31); g = cw(g, GPUREG_NUMVERTICES, 15, n); g = cw(g, GPUREG_VERTEX_OFFSET, 15, first);
    if (!ix) { g = cw(g, GPUREG_GEOSTAGE_CONFIG2, 1, 1); g = cw(g, GPUREG_START_DRAW_FUNC0, 1, 0); g = cw(g, GPUREG_DRAWARRAYS, 15, 1); g = cw(g, GPUREG_START_DRAW_FUNC0, 1, 1); g = cw(g, GPUREG_GEOSTAGE_CONFIG2, 1, 0); g = cw(g, GPUREG_VTX_FUNC, 15, 1); }
    else { if (tri) g = cw(g, GPUREG_GEOSTAGE_CONFIG, 2, 0x100), g = cw(g, GPUREG_GEOSTAGE_CONFIG2, 2, 0x100); g = cw(g, GPUREG_START_DRAW_FUNC0, 1, 0); g = cw(g, GPUREG_DRAWELEMENTS, 15, 1); g = cw(g, GPUREG_START_DRAW_FUNC0, 1, 1); if (tri) g = cw(g, GPUREG_GEOSTAGE_CONFIG, 2, 0), g = cw(g, GPUREG_GEOSTAGE_CONFIG2, 2, 0); g = cw(g, GPUREG_VTX_FUNC, 15, 1); g = cw(g, GPUREG_PRIMITIVE_CONFIG, 8, 0); g = cw(g, GPUREG_PRIMITIVE_CONFIG, 8, 0); }
    gpuCmdBufOffset = g - gpuCmdBuf; fb_drawn = 1; if (timed) gl_us[1] += svcGetSystemTick() - t_; gl_draws++; gl_verts += n; gl_var[var]++;
}
static u16 car_v[65536], car_n[65536]; static u8 *car_ring(const u16 **ix, u32 n) // берутся только вершины самой детали и нумеруются заново: промежуток номеров у детали бывает во всю машину, и кольцо кадра кончалось – мятая машина: две кости на вершину, складывает процессор; шейдер – обычной машины
{
    const typeof(*at) *P = &at[0], *N = &at[1], *W = &at[2], *T = &at[3]; u32 st = P->stride; const u8 *lo = P->p; (void)T; const u16 *I = *ix;
    if (I) { static u16 seen[65536]; static u16 mark; if (!++mark) memset(seen, 0, sizeof seen), mark = 1; u16 *J = ring_copy(I, n * 2); if (!J) return 0; u32 c = 0; for (u32 i = 0; i < n; i++) { u16 v = I[i]; if (seen[v] != mark) seen[v] = mark, car_n[v] = c, car_v[c++] = v; J[i] = car_n[v]; } *ix = J; n = c; }
    if (ring_at + n * st > RING - (384u << 10)) return 0; u8 *d = ring_room(n * st); // запас в конце – для дыма, надписей и вывода сцены на экран: лучше без одной детали, чем чёрный кадр
    for (u32 i = 0; i < n; i++) {
        u32 at0 = (I ? car_v[i] : i) * st; memcpy(d + i * st, lo + at0, st); const float *v = (const float *)(P->p + at0); const u16 *s = (const u16 *)(W->p + at0); const u8 *m = N->p + at0; int i0 = s[0], i1 = s[1]; float w0 = (s[2] & 255) / 255.f, w1 = (s[2] >> 8) / 255.f, w2 = (s[3] & 255) / 255.f, r[3], q[3]; if (i0 > 86) i0 = 0; if (i1 > 86) i1 = 0;
        u32 c = m[0] | m[1] << 8 | m[2] << 16 | (u32)m[3] << 24; int nn[3] = { (int)(c << 21) >> 21, (int)(c << 10) >> 21, (int)c >> 22 };
        for (int k = 0; k < 3; k++) { const float *A = skinK[231 + i0 + k], *B = skinK[231 + i1 + k], *C = skinK[228 + k]; float a = w0 * A[0] + w1 * B[0] + w2 * C[0], b = w0 * A[1] + w1 * B[1] + w2 * C[1], e = w0 * A[2] + w1 * B[2] + w2 * C[2], f = w0 * A[3] + w1 * B[3] + w2 * C[3]; r[k] = a * v[0] + b * v[1] + e * v[2] + f; q[k] = a * nn[0] + b * nn[1] + 2 * e * nn[2]; }
        memcpy(d + i * st, r, 12); for (int k = 0; k < 3; k++) q[k] = q[k] < -1023 ? -1023 : q[k] > 1023 ? 1023 : q[k]; c = ((int)q[0] & 2047) | ((int)q[1] & 2047) << 11 | (u32)((int)(q[2] / 2) & 1023) << 22; memcpy(d + i * st + (N->p - lo), &c, 4);
    }
    return d;
}
void glDrawElements(GLenum m, GLsizei n, GLenum t, const void *i) { if (eb) i = buf_ptr(eb) + (u32)i; draw(m, 0, n, i); }
void glDrawArrays(GLenum m, GLint f, GLsizei n) { draw(m, f, n, 0); }
void glMultiDrawElements(GLenum m, const GLsizei *c, GLenum t, const void *const *i, GLsizei n) { for (; n--; c++, i++) glDrawElements(m, *c, t, *i); }
