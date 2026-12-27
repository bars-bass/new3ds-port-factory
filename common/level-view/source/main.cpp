// Показ мира уровня: свободная камера, без логики игры. Уровень готовит tools/kwn2xlv.py.
#include "../../platform-test/source/level.h"
#include "world_shbin.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
extern "C" { u32 __ctru_linear_heap_size = 46 << 20; }                 // самый большой уровень с уменьшенными текстурами
#define DIR "sdmc:/3ds/level-view"
#define XFER (GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8))
static C3D_RenderTarget *g_eye[2]; static shaderProgram_s g_prog; static int uProj, uView, uTint;
static Level g_lv; static V3 g_pos{0, 12, 0}; static float g_yaw = 0, g_pitch = -0.1f;
static int g_level = 1, g_draws, g_tris; static float g_cpu, g_gpu;
static std::vector<std::pair<float, u32>> g_alpha;

static void drawBatch(const Batch& b, int& last) {
    if (b.tex != last) {
        last = b.tex; C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e);
        if (b.tex >= 0) { C3D_TexBind(0, &g_lv.tex[b.tex]); C3D_TexEnvSrc(e, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_Both, GPU_MODULATE); }
        else C3D_TexEnvSrc(e, C3D_Both, GPU_PRIMARY_COLOR);
    }
    C3D_BufInfo* bi = C3D_GetBufInfo(); BufInfo_Init(bi); BufInfo_Add(bi, g_lv.vtx + b.firstVtx, sizeof(Vtx), 3, 0x210);
    C3D_DrawElements(GPU_TRIANGLES, b.numIdx, C3D_UNSIGNED_SHORT, g_lv.idx + b.firstIdx); g_draws++; g_tris += b.numIdx / 3;
}
static void scene(C3D_RenderTarget* t, float iod) {
    C3D_RenderTargetClear(t, C3D_CLEAR_ALL, g_level > 6 ? 0x78AADCFF : 0x000000FF, 0); C3D_FrameDrawOn(t); C3D_BindProgram(&g_prog);
    C3D_AttrInfo* a = C3D_GetAttrInfo(); AttrInfo_Init(a); AttrInfo_AddLoader(a, 0, GPU_FLOAT, 3); AttrInfo_AddLoader(a, 1, GPU_UNSIGNED_BYTE, 4); AttrInfo_AddLoader(a, 2, GPU_FLOAT, 2);
    C3D_CullFace(GPU_CULL_NONE); C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL); for (int i = 1; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ZERO);
    C3D_Mtx proj, view, m; Mtx_PerspStereoTilt(&proj, C3D_AngleFromDegrees(50), C3D_AspectRatioTop, 0.3f, 600, iod, 8, false);
    V3 d{sinf(g_yaw) * cosf(g_pitch), sinf(g_pitch), cosf(g_yaw) * cosf(g_pitch)};
    Mtx_LookAt(&view, FVec3_New(g_pos.x, g_pos.y, g_pos.z), FVec3_New(g_pos.x + d.x, g_pos.y + d.y, g_pos.z + d.z), FVec3_New(0, 1, 0), false); Mtx_Multiply(&m, &proj, &view);
    C3D_FVec p[5] = {FVec4_Add(m.r[3], m.r[0]), FVec4_Subtract(m.r[3], m.r[0]), FVec4_Add(m.r[3], m.r[1]), FVec4_Subtract(m.r[3], m.r[1]), FVec4_Negate(m.r[2])};
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &proj); C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &view); C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, 1, 1, 1, 1);
    g_alpha.clear(); int last = -99; C3D_AlphaTest(false, GPU_ALWAYS, 0);
    for (u32 i = 0; i < g_lv.numWorld; i++) {
        const Batch& b = g_lv.batches[i]; bool in = true;
        for (auto& q : p) if (q.x * (q.x > 0 ? b.hi.x : b.lo.x) + q.y * (q.y > 0 ? b.hi.y : b.lo.y) + q.z * (q.z > 0 ? b.hi.z : b.lo.z) + q.w < 0) { in = false; break; }
        if (!in) continue;
        if (b.flags & BATCH_ALPHA) { float x = (b.lo.x + b.hi.x) / 2 - g_pos.x, y = (b.lo.y + b.hi.y) / 2 - g_pos.y, z = (b.lo.z + b.hi.z) / 2 - g_pos.z; g_alpha.push_back({-(x * d.x + y * d.y + z * d.z), i}); }
        else drawBatch(b, last);
    }
    std::sort(g_alpha.begin(), g_alpha.end()); C3D_AlphaTest(true, GPU_GREATER, 8);
    for (auto& q : g_alpha) drawBatch(g_lv.batches[q.second], last);
}
static void frame() {
    g_draws = g_tris = 0; float s = osGet3DSliderState(); gfxSet3D(s > 0); C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    scene(g_eye[0], s > 0 ? -s * 0.15f : 0); if (s > 0) scene(g_eye[1], s * 0.15f);
    C3D_FrameEnd(0); g_cpu = C3D_GetProcessingTime(); g_gpu = C3D_GetDrawingTime();
}
static bool g_ok; static u32 g_ms;
static const char* const NAMES[] = {"Galliya", "Normandiya", "Gretsiya", "Gelvetsiya", "Egipet", "Rim"};
static const float START[][5] = {{0, 15, 0, 3.14f, -0.2f}
#include "starts.inc"
};
static void openLevel(int n) {
    C3D_FrameBegin(0); C3D_FrameEnd(0); gspWaitForVBlank(); char f[64]; snprintf(f, sizeof f, DIR "/%d.xlv", n); g_level = n; u64 t = osGetTime(); g_ok = g_lv.load(f); g_ms = osGetTime() - t;
    // 11-19 - локации мода, своей начальной камеры у них нет
    static const float ORIGIN[5] = {0, 8, 0, 0, -0.1f}; const float* s = n <= (int)(sizeof START / sizeof *START) ? START[n - 1] : ORIGIN; g_pos = {s[0], s[1], s[2]}; g_yaw = s[3]; g_pitch = s[4];
    consoleClear(); printf("\x1b[8;1HUroven %d: %s\n%s\nCircle Pad - move, C-stick - look\nX / B - up / down, R - faster\nD-Pad < > - level, START - exit", n, n <= 6 ? NAMES[n - 1] : "mod", g_ok ? "" : ("Net faila urovnya: " + g_lv.error).c_str());
}
static void info() { printf("\x1b[1;1H%6.1f %6.1f %6.1f  %5.2f %5.2f\ndraws %4d  tris %6d\ncpu %5.2f ms  gpu %5.2f ms \nsvobodno linear %lu KB   \n", g_pos.x, g_pos.y, g_pos.z, g_yaw, g_pitch, g_draws, g_tris, g_cpu, g_gpu, linearSpaceFree() / 1024); }
static void shot(int n, gfxScreen_t scr, const char* sfx) {
    u16 h, w; u8* fb = gfxGetFramebuffer(scr, GFX_LEFT, &h, &w); int W = w, H = h; if (scr == GFX_BOTTOM) { static u8 z[320 * 240 * 3]; fb = z; W = 320; H = 240; } else GSPGPU_InvalidateDataCache(fb, W * H * 3);
    std::vector<u8> o(54 + W * H * 3); auto p = [&](int at, u32 v) { memcpy(&o[at], &v, 4); };
    o[0] = 'B'; o[1] = 'M'; p(2, o.size()); p(10, 54); p(14, 40); p(18, W); p(22, H); o[26] = 1; o[28] = 24; p(34, W * H * 3);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) memcpy(&o[54 + (y * W + x) * 3], fb + (x * H + y) * 3, 3);
    char f[96]; snprintf(f, sizeof f, DIR "/shot%02d_%s.bmp", n, sfx); if (FILE* q = fopen(f, "wb")) { fwrite(o.data(), 1, o.size(), q); fclose(q); }
}
int main() {
    osSetSpeedupEnable(true); gfxInitDefault(); consoleInit(GFX_BOTTOM, nullptr); C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 4);
    for (int i = 0; i < 2; i++) { g_eye[i] = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8); C3D_RenderTargetSetOutput(g_eye[i], GFX_TOP, i ? GFX_RIGHT : GFX_LEFT, XFER); }
    DVLB_s* dv = DVLB_ParseFile((u32*)world_shbin, world_shbin_size); shaderProgramInit(&g_prog); shaderProgramSetVsh(&g_prog, &dv->DVLE[0]);
    uProj = shaderInstanceGetUniformLocation(g_prog.vertexShader, "projection"); uView = shaderInstanceGetUniformLocation(g_prog.vertexShader, "modelView"); uTint = shaderInstanceGetUniformLocation(g_prog.vertexShader, "tint");
    FILE* log = nullptr; FILE* sc = fopen(DIR "/autotest.txt", "r"); if (sc) log = fopen(DIR "/autotest.log", "w");
    openLevel(1);
    if (sc) {
        char l[160]; int n = 0; float x, y, z, a, b;
        while (aptMainLoop() && fgets(l, sizeof l, sc)) {
            if (sscanf(l, "cam %f %f %f %f %f", &x, &y, &z, &a, &b) == 5) { g_pos = {x, y, z}; g_yaw = a; g_pitch = b; }
            else if (sscanf(l, "level %f", &x) == 1) { openLevel((int)x); fprintf(log, "load level=%d ok=%d ms=%lu batches=%u error=%s\n", g_level, g_ok, g_ms, (unsigned)g_lv.batches.size(), g_lv.error.c_str()); }
            else if (!strncmp(l, "state", 5)) fprintf(log, "state level=%d ok=%d x=%.1f y=%.1f z=%.1f draws=%d tris=%d cpu=%.2f gpu=%.2f free_kb=%lu\n", g_level, g_ok, g_pos.x, g_pos.y, g_pos.z, g_draws, g_tris, g_cpu, g_gpu, linearSpaceFree() / 1024);
            else if (!strncmp(l, "shot", 4)) { for (int i = 0; i < 3; i++) frame(); info(); gspWaitForVBlank(); gspWaitForVBlank(); shot(n, GFX_TOP, "top"); shot(n++, GFX_BOTTOM, "bot"); }
            fflush(log);
        }
        fprintf(log, "done\n"); fclose(log); fclose(sc);
    }
    while (aptMainLoop()) {
        hidScanInput(); u32 h = hidKeysHeld(); if (h & KEY_START) break; u32 dn = hidKeysDown(); if (dn & KEY_DRIGHT) openLevel(g_level % 6 + 1); if (dn & KEY_DLEFT) openLevel((g_level + 4) % 6 + 1);
        circlePosition s, c; hidCircleRead(&s); hidCstickRead(&c); auto dz = [](int v) { return abs(v) < 20 ? 0.f : v / 150.f; };
        float k = (h & KEY_R ? 1.5f : 0.4f), f = dz(s.dy) * k, r = dz(s.dx) * k; g_yaw -= dz(c.dx) * 0.04f; g_pitch = fmaxf(-1.5f, fminf(1.5f, g_pitch + dz(c.dy) * 0.03f));
        g_pos.x += sinf(g_yaw) * f - cosf(g_yaw) * r; g_pos.z += cosf(g_yaw) * f + sinf(g_yaw) * r; g_pos.y += ((h & KEY_X) ? k : 0) - ((h & KEY_B) ? k : 0);
        frame(); info();
    }
    g_lv.unload(); shaderProgramFree(&g_prog); DVLB_Free(dv); C3D_Fini(); gfxExit(); return 0;
}
