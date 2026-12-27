#ifdef __3DS__
#include "hud.h"
#include "font_data.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
static C2D_TextBuf g_buf;
static C2D_Font g_font; // Russo One: в системном шрифте европейской консоли кириллица есть, но мелкая и тонкая
static float g_line = 30;
void hud_init() { g_buf = C2D_TextBufNew(4096), g_font = C2D_FontLoadFromMem(font_data, sizeof font_data); if (g_font) g_line = float(C2D_FontGetInfo(g_font)->lineFeed) * 1.18f; }
void hud_exit() { if (g_font) C2D_FontFree(g_font); C2D_TextBufDelete(g_buf); }
void hud_frame() { C2D_TextBufClear(g_buf); }
void text(float x, float y, float size, u32 color, int align, const char* fmt, ...) {
    char b[256];
    va_list a;
    va_start(a, fmt), vsnprintf(b, sizeof b, fmt, a), va_end(a);
    C2D_Text t;
    C2D_TextFontParse(&t, g_font, g_buf, b), C2D_TextOptimize(&t);
    const float s = size / g_line;
    if ((color >> 24) > 0xC0) C2D_DrawText(&t, C2D_WithColor | u32(align), x + 1, y + 1, 0.5f, s, s, 0xC0000000u);
    C2D_DrawText(&t, C2D_WithColor | u32(align), x, y, 0.5f, s, s, color);
}
void box(float x, float y, float w, float h, u32 color) { C2D_DrawRectSolid(x, y, 0.5f, w, h, color); }
std::string time_text(double t) {
    if (t <= 0) return "--:--.---";
    const int ms = int(t * 1000 + 0.5);
    char b[24];
    snprintf(b, sizeof b, "%d:%02d.%03d", ms / 60000, ms / 1000 % 60, ms % 1000);
    return b;
}
void hud_top(const RaceView& v, const HudInfo& h) {
    const auto& me = v.cur[0];
    text(8, 4, 30, kWhite, LEFT, "%d", v.place[0]);
    text(v.place[0] > 9 ? 40 : 25, 15, 17, kGray, LEFT, "/%d", int(v.cur.size()));
    text(8, 34, 14, kWhite, LEFT, "Круг %d/%d", std::clamp(v.lap[0] + 1, 1, h.laps), h.laps);
    text(392, 4, 17, kWhite, RIGHT, "%s", time_text(v.time - v.lap_start).c_str());
    if (v.last_lap > 0) text(392, 22, 13, kYellow, RIGHT, "%s", time_text(v.last_lap).c_str());
    // Тахометр: полоса до отсечки, конец – красная зона.
    const float x = 268, w = 124, y = 226, top = std::max(h.rev_limit, 1000.0f), k = std::clamp(me.engine_rpm / top, 0.0f, 1.0f), red = std::clamp(h.red_line / top, 0.0f, 1.0f);
    box(x - 2, y - 2, w + 4, 10, kPanel);
    box(x + w * red, y, w * (1 - red), 6, 0xFF101060);
    box(x, y, w * k, 6, k >= red ? kRed : kWhite);
    text(372, 188, 34, kWhite, RIGHT, "%d", int(std::fabs(me.speed) * 3.6f + 0.5f));
    text(375, 206, 12, kGray, LEFT, "км/ч");
    char g[4];
    if (me.gear < 0) snprintf(g, sizeof g, "R"); else if (me.gear == 0) snprintf(g, sizeof g, "N"); else snprintf(g, sizeof g, "%d", me.gear);
    text(280, 192, 28, me.clutch_closed ? kYellow : kGray, CENTER, "%s", g);
    if (v.hold) { const int s = int((v.hold + 59) / 60); text(200, 70, 60, s == 1 ? kYellow : kRed, CENTER, "%d", s); }
    else if (v.time < 1.2 && !v.finished) text(200, 80, 46, 0xFF50E050, CENTER, "СТАРТ!");
    if (v.finished) text(200, 60, 44, kYellow, CENTER, "ФИНИШ"), text(200, 108, 20, kWhite, CENTER, "Место %d   %s", v.place[0], time_text(v.total[0]).c_str());
    if (h.paused) box(0, 0, 400, 240, 0x90000000), text(200, 96, 40, kWhite, CENTER, "Пауза");
    if (h.autopilot && !v.finished) text(200, 4, 13, kGray, CENTER, "автопилот");
}
void hud_bottom(const RaceView& v, const G4Head& c, const std::vector<std::string>& names, double record, const char* debug) {
    // Карта: вся трасса в квадрате 170 x 200.
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
    for (u32 i = 0; i < c.nmap; ++i) for (int k = 0; k < 2; ++k) lo[k] = std::min(lo[k], c.map[i][k]), hi[k] = std::max(hi[k], c.map[i][k]);
    const float s = std::min(150 / std::max(hi[0] - lo[0], 1.0f), 196 / std::max(hi[1] - lo[1], 1.0f));
    auto px = [&](float x) { return 84 + (x - (lo[0] + hi[0]) / 2) * s; };
    auto py = [&](float z) { return 112 + (z - (lo[1] + hi[1]) / 2) * s; };
    for (int pass = 0; pass < 2; ++pass) for (u32 i = 0; i < c.nmap; ++i) {
        const float *a = c.map[i], *b = c.map[(i + 1) % c.nmap];
        C2D_DrawLine(px(a[0]), py(a[1]), pass ? kGray : 0xFF302820, px(b[0]), py(b[1]), pass ? kGray : 0xFF302820, pass ? 3 : 7, 0.5f);
    }
    if (c.nmap) box(px(c.map[0][0]) - 4, py(c.map[0][1]) - 1, 8, 3, kWhite);
    for (size_t i = v.cur.size(); i-- > 0;) C2D_DrawCircleSolid(px(v.cur[i].position.x), py(v.cur[i].position.z), 0.5f, i ? 3.5f : 5, i ? kRed : kYellow);
    std::vector<size_t> order(v.cur.size());
    for (size_t i = 0; i < order.size(); ++i) order[size_t(v.place[i] - 1) % order.size()] = i;
    for (size_t k = 0; k < order.size(); ++k) {
        const size_t i = order[k];
        const float y = 8 + 20 * float(k);
        if (i == 0) box(172, y - 1, 144, 19, 0x603080C0);
        text(178, y, 14, i ? kWhite : kYellow, LEFT, "%d  %.17s", int(k) + 1, names[i].c_str());
    }
    text(178, 136, 13, kGray, LEFT, "Прошлый круг"), text(312, 136, 13, kWhite, RIGHT, "%s", time_text(v.last_lap).c_str());
    text(178, 152, 13, kGray, LEFT, "Лучший"), text(312, 152, 13, kWhite, RIGHT, "%s", time_text(v.best_lap).c_str());
    text(178, 168, 13, kGray, LEFT, "Рекорд"), text(312, 168, 13, kYellow, RIGHT, "%s", time_text(record).c_str());
    text(172, 190, 10, kGray, LEFT, "Y вид, ZL назад, START пауза");
    if (debug) text(4, 224, 11, kGray, LEFT, "%s", debug);
}
#endif
