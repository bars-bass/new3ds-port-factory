#include "game.h"
#include "world_shbin.h"
#include <citro2d.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static const u32 SKY = 0xFFF0CD8C;                         // ABGR
#define XFER (GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8))
static C3D_RenderTarget *g_left, *g_right, *g_bottom;
static shaderProgram_s g_prog; static DVLB_s* g_dvlb;
static int uProj, uView, uTint;
static C3D_FogLut g_fog;
static C2D_TextBuf g_text;
static Game g;
static bool g_playing = false;
static int g_batches = 0;
static float g_cpuMs = 0, g_gpuMs = 0;

static FILE* g_log;
static void logf(const char* fmt, ...) {
    if (!g_log) return;
    va_list a; va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a); fputc('\n', g_log); fflush(g_log);
}

// ---- 3D ----
struct Frustum { C3D_FVec p[6]; };
static Frustum frustum(const C3D_Mtx& m) {
    Frustum f;
    // Клип PICA: -w<=x,y<=w, -w<=z<=0
    f.p[0] = FVec4_Add(m.r[3], m.r[0]); f.p[1] = FVec4_Subtract(m.r[3], m.r[0]);
    f.p[2] = FVec4_Add(m.r[3], m.r[1]); f.p[3] = FVec4_Subtract(m.r[3], m.r[1]);
    f.p[4] = FVec4_Add(m.r[3], m.r[2]); f.p[5] = FVec4_Negate(m.r[2]);
    return f;
}
static bool visible(const Frustum& f, const V3& lo, const V3& hi) {
    for (auto& p : f.p)
        if (p.x * (p.x > 0 ? hi.x : lo.x) + p.y * (p.y > 0 ? hi.y : lo.y) + p.z * (p.z > 0 ? hi.z : lo.z) + p.w < 0) return false;
    return true;
}
static void bind3D() {
    C3D_BindProgram(&g_prog);
    C3D_AttrInfo* a = C3D_GetAttrInfo(); AttrInfo_Init(a);
    AttrInfo_AddLoader(a, 0, GPU_FLOAT, 3); AttrInfo_AddLoader(a, 1, GPU_UNSIGNED_BYTE, 4); AttrInfo_AddLoader(a, 2, GPU_FLOAT, 2);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
    C3D_CullFace(GPU_CULL_BACK_CCW);
    C3D_AlphaTest(true, GPU_GREATER, 40);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    for (int i = 1; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
    C3D_FogGasMode(GPU_FOG, GPU_PLAIN_DENSITY, false); C3D_FogColor(0xF0CD8C); C3D_FogLutBind(&g_fog);
}
static int g_lastTex;
static void drawBatch(u32 i) {
    const Batch& b = g.level.batches[i];
    if (b.tex != g_lastTex) {
        g_lastTex = b.tex;
        C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e);
        if (b.tex >= 0) { C3D_TexBind(0, &g.level.tex[b.tex]); C3D_TexEnvSrc(e, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR); C3D_TexEnvFunc(e, C3D_Both, GPU_MODULATE); }
        else C3D_TexEnvSrc(e, C3D_Both, GPU_PRIMARY_COLOR);
    }
    C3D_BufInfo* bi = C3D_GetBufInfo(); BufInfo_Init(bi);
    BufInfo_Add(bi, g.level.vtx + b.firstVtx, sizeof(Vtx), 3, 0x210);
    C3D_DrawElements(GPU_TRIANGLES, b.numIdx, C3D_UNSIGNED_SHORT, g.level.idx + b.firstIdx);
    g_batches++;
}
enum PartKind { PK_BODY, PK_ARM_L, PK_ARM_R, PK_LEG_L, PK_LEG_R };
static void drawModel(const Model* m, const C3D_Mtx& view, const Frustum& f, V3 p, float yaw, float walk, float attack, bool lying, bool blink) {
    if (!m || !visible(f, {p.x - 1.5f, p.y - 0.5f, p.z - 1.5f}, {p.x + 1.5f, p.y + 3, p.z + 1.5f})) return;
    if (blink) C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, 1, 0.45f, 0.45f, 1);
    for (auto& part : m->parts) {
        C3D_Mtx w = view;
        Mtx_Translate(&w, p.x, p.y, p.z, true); Mtx_RotateY(&w, yaw, true);
        if (lying) { Mtx_Translate(&w, 0, 0.4f, 0, true); Mtx_RotateX(&w, -M_PI / 2, true); }
        float sw = sinf(walk * 1.9f) * 0.75f, ang = 0;
        if (part.kind == PK_ARM_L || part.kind == PK_LEG_R) ang = sw;
        if (part.kind == PK_ARM_R || part.kind == PK_LEG_L) ang = -sw;
        if (part.kind == PK_ARM_R && attack > 0) ang = 1.9f;
        Mtx_Translate(&w, part.pivot.x, part.pivot.y, part.pivot.z, true); Mtx_RotateX(&w, ang, true);
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &w);
        drawBatch(part.batch);
    }
    if (blink) C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, 1, 1, 1, 1);
}
static void drawScene(C3D_RenderTarget* t, float iod) {
    C3D_RenderTargetClear(t, C3D_CLEAR_ALL, 0x8CCDF0FF, 0);
    C3D_FrameDrawOn(t);
    bind3D(); g_lastTex = -99;
    C3D_Mtx proj, view, full;
    Mtx_PerspStereoTilt(&proj, C3D_AngleFromDegrees(mod(MOD_WIDEFOV) ? 58.f : 45.f), C3D_AspectRatioTop, 0.2f, 160.f, iod, 7.f, false);
    Mtx_LookAt(&view, FVec3_New(g.camPos.x, g.camPos.y, g.camPos.z), FVec3_New(g.camAt.x, g.camAt.y + 1.4f, g.camAt.z), FVec3_New(0, 1, 0), false);
    Mtx_Multiply(&full, &proj, &view);
    Frustum f = frustum(full);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &proj);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, 1, 1, 1, 1);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &view);
    for (int pass = 0; pass < 2; pass++) {
        if (pass) {   // персонажи между непрозрачным и прозрачным проходами
            const Model *hm[2] = {g.level.model("asterix"), g.level.model("obelix")}, *rm = g.level.model("roman"), *he = g.level.model("helmet"), *po = g.level.model("potion");
            for (int i = 0; i < 2; i++) { auto& h = g.hero[i]; drawModel(hm[i], view, f, h.pos, h.yaw, h.walk, h.attack, h.downed, h.hurt > 0 && ((int)(h.hurt * 12) & 1)); }
            for (auto& r : g.romans) if (r.alive) drawModel(rm, view, f, r.pos, r.yaw, r.walk, r.cool > 1.3f, false, r.stun > 0.4f);
            for (auto& p : g.pickups) if (!p.taken) drawModel(p.type == IT_POTION ? po : he, view, f, p.pos, g.time * 2, 0, 0, false, false);
            C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &view);
        }
        for (u32 i = 0; i < g.level.numWorld; i++) {
            const Batch& b = g.level.batches[i];
            if ((int)(b.flags & BATCH_ALPHA) == pass && visible(f, b.lo, b.hi)) drawBatch(i);
        }
    }
    C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);
}

// ---- 2D ----
static void text(float x, float y, float s, u32 col, const char* str, bool center = false) {
    C2D_Text t; C2D_TextParse(&t, g_text, str); C2D_TextOptimize(&t);
    C2D_DrawText(&t, C2D_WithColor | (center ? C2D_AlignCenter : 0), x, y, 0.5f, s, s, col);
}
static void textf(float x, float y, float s, u32 col, const char* fmt, ...) {
    char b[256]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); text(x, y, s, col, b);
}
static const u32 INK = C2D_Color32(40, 26, 16, 255), PAPER = C2D_Color32(245, 226, 184, 255), RED = C2D_Color32(178, 38, 30, 255),
                 GOLD = C2D_Color32(226, 158, 34, 255), DIM = C2D_Color32(122, 98, 70, 255), WHITE = C2D_Color32(255, 255, 255, 255);

enum Tab { TAB_LEVELS, TAB_MODS, TAB_PACKS, TAB_INFO, TAB_COUNT };
static int g_tab = TAB_LEVELS, g_sel = 0; static std::string g_note;
static const int ROWS = 5; static const float ROW_Y = 34, ROW_H = 31;
static int rowCount() { return g_tab == TAB_LEVELS ? (int)g_levels.size() : g_tab == TAB_MODS ? (int)MOD_COUNT : g_tab == TAB_PACKS ? (int)g_packs.size() : 0; }

static void startLevel(int i) {
    if (i < 0 || i >= (int)g_levels.size()) return;
    g_playing = g.start(g_levels[i].path.c_str());
    g_note = g_playing ? "" : "Не открылось: " + g.level.error;
    logf("level %s ok=%d batches=%u vtx=%u romans=%u linear_free=%lu", g_levels[i].path.c_str(), g_playing, (unsigned)g.level.batches.size(),
         (unsigned)g.level.numVtx, (unsigned)g.romans.size(), (unsigned long)linearSpaceFree());
}
static void activate() {
    if (g_tab == TAB_LEVELS) startLevel(g_sel);
    else if (g_tab == TAB_MODS && g_sel < MOD_COUNT) { g_mods[g_sel].on ^= 1; modsSave(); logf("mod %s=%d", g_mods[g_sel].key, g_mods[g_sel].on); if (g_sel == MOD_DOUBLE) g_note = "Сработает при запуске уровня"; }
    else if (g_tab == TAB_PACKS && g_sel < (int)g_packs.size()) { g_packs[g_sel].on ^= 1; modsSave(); levelsScan(); logf("pack %s=%d levels=%u", g_packs[g_sel].id.c_str(), g_packs[g_sel].on, (unsigned)g_levels.size()); g_note = "Список уровней изменился"; }
}
static void menuInput(u32 down, touchPosition tp) {
    int n = rowCount(), old = g_sel, top = g_sel / ROWS * ROWS;
    if (down & (KEY_DLEFT | KEY_DRIGHT)) { g_tab = (g_tab + (down & KEY_DRIGHT ? 1 : TAB_COUNT - 1)) % TAB_COUNT; g_sel = 0; g_note.clear(); return; }
    if (down & KEY_DDOWN) g_sel++;
    if (down & KEY_DUP) g_sel--;
    if (n) g_sel = (g_sel + n) % n; else g_sel = 0;
    if (g_sel != old) g_note.clear();
    if ((down & KEY_A) && n && !g.over) activate();
    if (down & KEY_TOUCH) {
        if (tp.py < 30) { g_tab = tp.px / 80; if (g_tab >= TAB_COUNT) g_tab = TAB_COUNT - 1; g_sel = 0; g_note.clear(); }
        else { int row = (int)((tp.py - ROW_Y) / ROW_H); if (tp.py >= ROW_Y && row < ROWS && top + row < n) { g_sel = top + row; activate(); } }
    }
}
static void drawMenu() {
    static const char* tabs[] = {"Уровни", "Моды", "Дополнения", "Справка"};
    C2D_DrawRectSolid(0, 0, 0, 320, 240, PAPER);
    for (int i = 0; i < TAB_COUNT; i++) {
        C2D_DrawRectSolid(i * 80, 0, 0.1f, 79, 28, i == g_tab ? RED : DIM);
        text(i * 80 + 40, 6, 0.48f, WHITE, tabs[i], true);
    }
    int n = rowCount(), top = g_sel / ROWS * ROWS;
    for (int i = top; i < n && i < top + ROWS; i++) {
        float y = ROW_Y + (i - top) * ROW_H; bool sel = i == g_sel, on = false, sw = true; const char *a = "", *b = "";
        if (g_tab == TAB_LEVELS) { a = g_levels[i].name.c_str(); b = g_levels[i].source.c_str(); sw = false; }
        if (g_tab == TAB_MODS) { a = g_mods[i].name; b = g_mods[i].desc; on = g_mods[i].on; }
        if (g_tab == TAB_PACKS) { a = g_packs[i].name.c_str(); b = g_packs[i].author.c_str(); on = g_packs[i].on; }
        C2D_DrawRectSolid(6, y, 0.1f, 308, ROW_H - 3, sel ? GOLD : C2D_Color32(232, 208, 158, 255));
        text(14, y + 1, 0.52f, INK, a); text(14, y + 15, 0.38f, sel ? INK : DIM, b);
        if (sw) { C2D_DrawRectSolid(268, y + 6, 0.2f, 36, 16, on ? RED : DIM); C2D_DrawRectSolid(on ? 288 : 270, y + 8, 0.3f, 14, 12, WHITE); }
    }
    if (g_tab == TAB_PACKS && !n) { text(160, 80, 0.55f, INK, "Дополнений пока нет", true); text(160, 104, 0.42f, DIM, "Папки: 3ds/platform-test/mods/<имя>/mod.ini", true); }
    if (g_tab == TAB_INFO) {
        text(14, 40, 0.5f, INK, "Стик – идти, C-стик – камера"); text(14, 60, 0.5f, INK, "B – прыжок, Y – удар, X – герой");
        text(14, 80, 0.5f, INK, "L – камера за спину"); text(14, 100, 0.5f, INK, "START + SELECT – выход");
        text(14, 134, 0.42f, DIM, "Разбор игры: AdrienTD, Qupci (MIT)."); text(14, 150, 0.42f, DIM, "Данных игры в порте нет, нужна своя копия.");
    }
    if (!g_note.empty()) text(160, 192, 0.45f, RED, g_note.c_str(), true);
    textf(8, 218, 0.42f, DIM, "CPU %.1f мс  GPU %.1f мс  пакетов %d", g_cpuMs, g_gpuMs, g_batches);
    if (n > ROWS) textf(268, 218, 0.42f, DIM, "%d / %d", g_sel + 1, n);
}
static void drawHud() {
    if (!g_playing) {
        C2D_DrawRectSolid(0, 0, 0, 400, 240, RED); C2D_DrawRectSolid(0, 150, 0, 400, 90, GOLD);
        text(200, 60, 1.1f, WHITE, "Проверка оболочки", true); text(200, 172, 0.6f, INK, "Выбери уровень на нижнем экране", true);
        return;
    }
    for (int i = 0; i < 2; i++) {
        const Hero& h = g.hero[i]; float y = 6 + i * 20, w = 90 * h.hp / g.maxHp(i);
        C2D_DrawRectSolid(6, y, 0, 94, 14, INK); C2D_DrawRectSolid(8, y + 2, 0.1f, w, 10, i == g.leader ? RED : DIM);
        text(106, y - 1, 0.45f, WHITE, i ? "Обеликс" : "Астерикс");
    }
    textf(300, 5, 0.5f, WHITE, "Шлемы %d", g.helmets);
    if (g.potion > 0) { C2D_DrawRectSolid(300, 24, 0, 90 * fminf(1, g.potion / 10), 6, GOLD); }
    if (g.over) { C2D_DrawRectSolid(0, 90, 0.4f, 400, 60, RED); text(200, 100, 0.8f, WHITE, "Герои повержены", true); text(200, 126, 0.5f, WHITE, "A – попробовать снова", true); }
}

static void frame() {
    g_batches = 0;
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    float slider = mod(MOD_STEREO) ? osGet3DSliderState() : 0;
    gfxSet3D(slider > 0);
    C2D_TextBufClear(g_text);
    for (int eye = 0; eye < (slider > 0 ? 2 : 1); eye++) {
        C3D_RenderTarget* t = eye ? g_right : g_left;
        if (g_playing) drawScene(t, slider > 0 ? (eye ? slider : -slider) * 0.12f : 0);
        else { C2D_TargetClear(t, 0xFF000000); C3D_FrameDrawOn(t); }
        C2D_Prepare(); C2D_SceneTarget(t); drawHud(); C2D_Flush();
    }
    C2D_Prepare(); C2D_TargetClear(g_bottom, PAPER); C2D_SceneBegin(g_bottom); drawMenu(); C2D_Flush();
    C3D_FrameEnd(0);
    g_cpuMs = C3D_GetProcessingTime(); g_gpuMs = C3D_GetDrawingTime();
}

// ---- Автотест: сценарий на SD вместо кнопок. Формат в tests/README.md ----
static void shot(const char* name, gfxScreen_t scr) {
    u16 h, w; u8* fb = gfxGetFramebuffer(scr, GFX_LEFT, &h, &w);     // экран повёрнут: столбцы по 240
    int W = w, H = h; u32 size = 54 + W * H * 3;
    GSPGPU_InvalidateDataCache(fb, W * H * 3);
    std::vector<u8> o(size, 0);
    auto p32 = [&](int at, u32 v) { memcpy(&o[at], &v, 4); };
    o[0] = 'B'; o[1] = 'M'; p32(2, size); p32(10, 54); p32(14, 40); p32(18, W); p32(22, H); o[26] = 1; o[28] = 24; p32(34, W * H * 3);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) memcpy(&o[54 + (y * W + x) * 3], fb + (x * H + y) * 3, 3);
    char path[128]; snprintf(path, sizeof path, DATA_DIR "/%s.bmp", name);
    if (FILE* f = fopen(path, "wb")) { fwrite(o.data(), 1, size, f); fclose(f); }
}
struct Cmd { std::string op; float a, b, c, d; };
static std::vector<Cmd> readScript() {
    std::vector<Cmd> v; char line[160], op[64];
    if (FILE* f = fopen(DATA_DIR "/autotest.txt", "r")) {
        while (fgets(line, sizeof line, f)) { Cmd c{}; if (sscanf(line, "%63s %f %f %f %f", op, &c.a, &c.b, &c.c, &c.d) >= 1 && op[0] != '#') { c.op = op; v.push_back(c); } }
        fclose(f);
    }
    return v;
}
static void runScript(const std::vector<Cmd>& cmds) {
    g_log = fopen(DATA_DIR "/autotest.log", "w");
    logf("start levels=%u packs=%u", (unsigned)g_levels.size(), (unsigned)g_packs.size());
    int shots = 0;
    for (auto& c : cmds) {
        if (!aptMainLoop()) break;
        if (c.op == "level") startLevel((int)c.a);
        else if (c.op == "mod") { if (c.a >= 0 && c.a < MOD_COUNT) g_mods[(int)c.a].on = c.b != 0; }
        else if (c.op == "menu") { touchPosition t{}; menuInput((u32)c.a, t); }
        else if (c.op == "touch") { touchPosition t{(u16)c.a, (u16)c.b}; menuInput(KEY_TOUCH, t); }
        else if (c.op == "tp") { g.hero[g.leader].pos = {c.a, c.b, c.c}; g.hero[g.leader].vy = 0; }
        else if (c.op == "hurt") { for (int i = 0; i < (int)c.a; i++) { g.hero[g.leader].hurt = 0; g.hero[g.leader].hp = 0; g.hero[g.leader].downed = true; } }
        // press <кнопки> <кадров> <ход вбок> <ход вперёд>: кнопка нажата в первый кадр
        else if (c.op == "press") { u64 t0 = osGetTime(); int n = (int)c.b; float worst = 0;
            for (int i = 0; i < n && aptMainLoop(); i++) { Input in{c.c, c.d, 0, 0, i ? 0 : (u32)c.a, (u32)c.a}; if (g_playing) g.step(in, 1 / 30.f); frame(); worst = fmaxf(worst, g_cpuMs); }
            u64 ms = osGetTime() - t0; logf("press frames=%d ms=%llu cpu_worst=%.2f gpu=%.2f batches=%d", n, ms, worst, g_gpuMs, g_batches); }
        else if (c.op == "state") { auto& a = g.hero[0]; auto& b = g.hero[1]; int alive = 0; for (auto& r : g.romans) alive += r.alive;
            logf("state leader=%d ax=%.2f ay=%.2f az=%.2f ahp=%.1f adown=%d bx=%.2f by=%.2f bz=%.2f bhp=%.1f bdown=%d ground=%d romans=%d kills=%d helmets=%d potion=%.1f over=%d levels=%u", g.leader, a.pos.x, a.pos.y, a.pos.z, a.hp, a.downed,
                 b.pos.x, b.pos.y, b.pos.z, b.hp, b.downed, g.hero[g.leader].grounded, alive, g.kills, g.helmets, g.potion, g.over, (unsigned)g_levels.size()); }
        else if (c.op == "shot") { for (int i = 0; i < 3; i++) frame(); gspWaitForVBlank(); gspWaitForVBlank(); char n[32]; snprintf(n, sizeof n, "shot%02d_top", shots); shot(n, GFX_TOP); snprintf(n, sizeof n, "shot%02d_bot", shots++); shot(n, GFX_BOTTOM); }
    }
    logf("done"); fclose(g_log); g_log = nullptr;
}

int main() {
    osSetSpeedupEnable(true);
    gfxInitDefault(); romfsInit();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 2); C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    g_left = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8); C3D_RenderTargetSetOutput(g_left, GFX_TOP, GFX_LEFT, XFER);
    g_right = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8); C3D_RenderTargetSetOutput(g_right, GFX_TOP, GFX_RIGHT, XFER);
    g_bottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    g_dvlb = DVLB_ParseFile((u32*)world_shbin, world_shbin_size); shaderProgramInit(&g_prog); shaderProgramSetVsh(&g_prog, &g_dvlb->DVLE[0]);
    uProj = shaderInstanceGetUniformLocation(g_prog.vertexShader, "projection"); uView = shaderInstanceGetUniformLocation(g_prog.vertexShader, "modelView"); uTint = shaderInstanceGetUniformLocation(g_prog.vertexShader, "tint");
    FogLut_Exp(&g_fog, 0.010f, 1.8f, 0.2f, 160.f);
    g_text = C2D_TextBufNew(4096);
    modsLoad();

    auto script = readScript();
    if (!script.empty()) runScript(script);
    else {
        u64 last = svcGetSystemTick();
        while (aptMainLoop()) {
            hidScanInput(); u32 down = hidKeysDown(), held = hidKeysHeld();
            if ((held & KEY_START) && (held & KEY_SELECT)) break;
            circlePosition s, c; hidCircleRead(&s); hidCstickRead(&c); touchPosition tp; hidTouchRead(&tp);
            menuInput(down, tp);
            u64 now = svcGetSystemTick(); float dt = fminf(0.05f, (now - last) / (float)SYSCLOCK_ARM11); last = now;
            auto dz = [](int v) { return abs(v) < 20 ? 0.f : fmaxf(-1, fminf(1, v / 150.f)); };
            if (g_playing) g.step({dz(s.dx), dz(s.dy), dz(c.dx), dz(c.dy), down, held}, dt);
            frame();
        }
    }
    g.level.unload();
    C2D_TextBufDelete(g_text); shaderProgramFree(&g_prog); DVLB_Free(g_dvlb);
    C2D_Fini(); C3D_Fini(); romfsExit(); gfxExit();
    return 0;
}
