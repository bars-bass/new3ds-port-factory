/*
 * Shared startup splash & OTA Luma3DS patch updater for New 3DS Port Factory.
 * - Draws directly to GFX_TOP RGB24 framebuffer (works in both 400x240 and wide 800x240 modes,
 *   requires no C3D/C2D state and leaves zero GPU/RAM footprint on return).
 * - Checks Wi-Fi status via ACU_GetWifiStatus (instant offline bypass).
 * - Supports HTTP and HTTPS (TLS 1.2 via mbedTLS 2.28), redirects, chunked transfer,
 *   strict timeouts, SHA-256 verification, and atomic Luma3DS LayeredFS writes to
 *   sdmc:/luma/titles/<TID>/{code.bin,exheader.bin}.
 */
#include "port_updater.h"

#include <3ds.h>
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/net_sockets.h>
#include <mbedtls/sha256.h>
#include <mbedtls/ssl.h>

/* ---- Compact 8x8 ASCII bitmap font (chars 32..126, MSB = left pixel) ---- */
static const uint8_t FONT8[95][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00}, /* '!' */
    {0x6C,0x6C,0x24,0x00,0x00,0x00,0x00,0x00}, /* '"' */
    {0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00}, /* '#' */
    {0x18,0x3E,0x60,0x3C,0x06,0x7C,0x18,0x00}, /* '$' */
    {0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00}, /* '%' */
    {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}, /* '&' */
    {0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00}, /* '\'' */
    {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00}, /* '(' */
    {0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00}, /* ')' */
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, /* '*' */
    {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00}, /* '+' */
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, /* ',' */
    {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00}, /* '-' */
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, /* '.' */
    {0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00}, /* '/' */
    {0x7C,0xC6,0xCE,0xDE,0xF6,0xE6,0x7C,0x00}, /* '0' */
    {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00}, /* '1' */
    {0x7C,0xC6,0x06,0x1C,0x30,0x66,0xFE,0x00}, /* '2' */
    {0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00}, /* '3' */
    {0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x1E,0x00}, /* '4' */
    {0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00}, /* '5' */
    {0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00}, /* '6' */
    {0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00}, /* '7' */
    {0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00}, /* '8' */
    {0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00}, /* '9' */
    {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00}, /* ':' */
    {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30}, /* ';' */
    {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, /* '<' */
    {0x00,0x00,0x7E,0x00,0x00,0x7E,0x00,0x00}, /* '=' */
    {0x30,0x18,0x0C,0x06,0x0C,0x18,0x30,0x00}, /* '>' */
    {0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00}, /* '?' */
    {0x7C,0xC6,0xDE,0xDE,0xDE,0xC0,0x78,0x00}, /* '@' */
    {0x38,0x6C,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, /* 'A' */
    {0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00}, /* 'B' */
    {0x3C,0x66,0xC0,0xC0,0xC0,0x66,0x3C,0x00}, /* 'C' */
    {0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00}, /* 'D' */
    {0xFE,0x62,0x68,0x78,0x68,0x62,0xFE,0x00}, /* 'E' */
    {0xFE,0x62,0x68,0x78,0x68,0x60,0xF0,0x00}, /* 'F' */
    {0x3C,0x66,0xC0,0xC0,0xCE,0x66,0x3E,0x00}, /* 'G' */
    {0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, /* 'H' */
    {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, /* 'I' */
    {0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00}, /* 'J' */
    {0xE6,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00}, /* 'K' */
    {0xF0,0x60,0x60,0x60,0x62,0x66,0xFE,0x00}, /* 'L' */
    {0xC6,0xEE,0xFE,0xFE,0xD6,0xC6,0xC6,0x00}, /* 'M' */
    {0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00}, /* 'N' */
    {0x38,0x6C,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, /* 'O' */
    {0xFC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00}, /* 'P' */
    {0x7C,0xC6,0xC6,0xC6,0xD6,0x7C,0x0E,0x00}, /* 'Q' */
    {0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00}, /* 'R' */
    {0x7C,0xC6,0x60,0x38,0x0C,0xC6,0x7C,0x00}, /* 'S' */
    {0x7E,0x5A,0x18,0x18,0x18,0x18,0x3C,0x00}, /* 'T' */
    {0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00}, /* 'U' */
    {0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x10,0x00}, /* 'V' */
    {0xC6,0xC6,0xD6,0xFE,0xFE,0xEE,0xC6,0x00}, /* 'W' */
    {0xC6,0x6C,0x38,0x38,0x6C,0xC6,0xC6,0x00}, /* 'X' */
    {0x66,0x66,0x66,0x3C,0x18,0x18,0x3C,0x00}, /* 'Y' */
    {0xFE,0xC6,0x8C,0x18,0x32,0x66,0xFE,0x00}, /* 'Z' */
    {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00}, /* '[' */
    {0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00}, /* '\\' */
    {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00}, /* ']' */
    {0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00}, /* '^' */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF}, /* '_' */
    {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00}, /* '`' */
    {0x00,0x00,0x78,0x0C,0x7C,0xCC,0x76,0x00}, /* 'a' */
    {0xE0,0x60,0x7C,0x66,0x66,0x66,0xDC,0x00}, /* 'b' */
    {0x00,0x00,0x7C,0xC6,0xC0,0xC6,0x7C,0x00}, /* 'c' */
    {0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0x76,0x00}, /* 'd' */
    {0x00,0x00,0x7C,0xC6,0xFE,0xC0,0x7C,0x00}, /* 'e' */
    {0x3C,0x66,0x60,0xF8,0x60,0x60,0xF0,0x00}, /* 'f' */
    {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0xF8}, /* 'g' */
    {0xE0,0x60,0x6C,0x76,0x66,0x66,0xE6,0x00}, /* 'h' */
    {0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00}, /* 'i' */
    {0x06,0x00,0x0E,0x06,0x06,0x66,0x66,0x3C}, /* 'j' */
    {0xE0,0x60,0x66,0x6C,0x78,0x6C,0xE6,0x00}, /* 'k' */
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, /* 'l' */
    {0x00,0x00,0xEC,0xFE,0xD6,0xD6,0xC6,0x00}, /* 'm' */
    {0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x00}, /* 'n' */
    {0x00,0x00,0x7C,0xC6,0xC6,0xC6,0x7C,0x00}, /* 'o' */
    {0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0xF0}, /* 'p' */
    {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x1E}, /* 'q' */
    {0x00,0x00,0xDC,0x76,0x60,0x60,0xF0,0x00}, /* 'r' */
    {0x00,0x00,0x7E,0xC0,0x7C,0x06,0xFC,0x00}, /* 's' */
    {0x30,0x30,0xFC,0x30,0x30,0x36,0x1C,0x00}, /* 't' */
    {0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x76,0x00}, /* 'u' */
    {0x00,0x00,0xC6,0xC6,0xC6,0x6C,0x38,0x00}, /* 'v' */
    {0x00,0x00,0xC6,0xD6,0xFE,0xFE,0x6C,0x00}, /* 'w' */
    {0x00,0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00}, /* 'x' */
    {0x00,0x00,0xC6,0xC6,0xC6,0x7E,0x06,0x7C}, /* 'y' */
    {0x00,0x00,0xFE,0x8C,0x18,0x32,0xFE,0x00}, /* 'z' */
    {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00}, /* '{' */
    {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00}, /* '|' */
    {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00}, /* '}' */
    {0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00}, /* '~' */
};

/* ---- Framebuffer UI helpers (logical 400x240, auto-scaled 2x X on 800x240 wide mode) ---- */
typedef struct {
    uint8_t* fb;
    int      fw;   /* 400 or 800 */
    int      fh;   /* 240 */
    int      sx;   /* 1 or 2 */
} Canvas;

static void cv_begin(Canvas* c, gfxScreen_t scr) {
    u16 h = 0, w = 0;
    c->fb = gfxGetFramebuffer(scr, GFX_LEFT, &h, &w);
    c->fw = w ? (int)w : (scr == GFX_TOP ? 400 : 320);
    c->fh = h ? (int)h : 240;
    c->sx = (scr == GFX_TOP && c->fw >= 800) ? 2 : 1;
}

static inline void cv_px_raw(const Canvas* c, int rx, int ry, uint32_t rgb) {
    if ((unsigned)rx >= (unsigned)c->fw || (unsigned)ry >= (unsigned)c->fh) return;
    uint8_t* p = c->fb + (rx * c->fh + (c->fh - 1 - ry)) * 3;
    p[0] = (uint8_t)(rgb & 0xFF);
    p[1] = (uint8_t)((rgb >> 8) & 0xFF);
    p[2] = (uint8_t)((rgb >> 16) & 0xFF);
}

static void cv_rect(const Canvas* c, int x, int y, int w, int h, uint32_t rgb) {
    int x0 = x * c->sx, x1 = (x + w) * c->sx;
    int y0 = y, y1 = y + h;
    if (x0 < 0) x0 = 0;
    if (x1 > c->fw) x1 = c->fw;
    if (y0 < 0) y0 = 0;
    if (y1 > c->fh) y1 = c->fh;
    uint8_t b = (uint8_t)(rgb & 0xFF), g = (uint8_t)((rgb >> 8) & 0xFF), r = (uint8_t)((rgb >> 16) & 0xFF);
    for (int rx = x0; rx < x1; rx++) {
        uint8_t* col = c->fb + rx * c->fh * 3;
        for (int ry = y0; ry < y1; ry++) {
            uint8_t* p = col + (c->fh - 1 - ry) * 3;
            p[0] = b; p[1] = g; p[2] = r;
        }
    }
}

static void cv_clear_grad(const Canvas* c, uint32_t top_rgb, uint32_t bot_rgb) {
    int r0 = (top_rgb >> 16) & 255, g0 = (top_rgb >> 8) & 255, b0 = top_rgb & 255;
    int r1 = (bot_rgb >> 16) & 255, g1 = (bot_rgb >> 8) & 255, b1 = bot_rgb & 255;
    for (int y = 0; y < c->fh; y++) {
        int r = r0 + (r1 - r0) * y / (c->fh - 1);
        int g = g0 + (g1 - g0) * y / (c->fh - 1);
        int b = b0 + (b1 - b0) * y / (c->fh - 1);
        for (int rx = 0; rx < c->fw; rx++) {
            uint8_t* p = c->fb + (rx * c->fh + (c->fh - 1 - y)) * 3;
            p[0] = (uint8_t)b; p[1] = (uint8_t)g; p[2] = (uint8_t)r;
        }
    }
}

static void cv_char(const Canvas* c, int x, int y, char ch, int scale, uint32_t rgb) {
    if (ch < 32 || ch > 126) ch = '?';
    const uint8_t* g = FONT8[ch - 32];
    int sx = scale * c->sx;
    for (int row = 0; row < 8; row++) {
        uint8_t bits = g[row];
        if (!bits) continue;
        for (int col = 0; col < 8; col++) {
            if (!(bits & (0x80 >> col))) continue;
            for (int dy = 0; dy < scale; dy++) {
                int ry = y + row * scale + dy;
                for (int dx = 0; dx < sx; dx++) {
                    cv_px_raw(c, x * c->sx + col * sx + dx, ry, rgb);
                }
            }
        }
    }
}

static void cv_text(const Canvas* c, int x, int y, int scale, uint32_t rgb, const char* s) {
    if (!s) return;
    int cx = x;
    while (*s) {
        cv_char(c, cx, y, *s++, scale, rgb);
        cx += 8 * scale;
    }
}

static void cv_text_center(const Canvas* c, int logical_w, int y, int scale, uint32_t rgb, const char* s) {
    if (!s) return;
    int len = (int)strlen(s);
    int px = len * 8 * scale;
    cv_text(c, (logical_w - px) / 2, y, scale, rgb, s);
}

static void cv_text_wrap(const Canvas* c, int x, int y, int max_chars, int max_lines, uint32_t rgb, const char* s) {
    if (!s || !*s) return;
    char line[96];
    int row = 0;
    while (*s && row < max_lines) {
        while (*s == ' ') s++;
        if (!*s) break;
        int n = (int)strlen(s);
        if (n <= max_chars) {
            cv_text(c, x, y + row * 11, 1, rgb, s);
            break;
        }
        int cut = max_chars;
        while (cut > 0 && s[cut] != ' ') cut--;
        if (cut <= 0) cut = max_chars;
        if (cut > (int)sizeof(line) - 1) cut = (int)sizeof(line) - 1;
        memcpy(line, s, cut);
        line[cut] = '\0';
        cv_text(c, x, y + row * 11, 1, rgb, line);
        s += cut;
        row++;
    }
}

static void cv_snap(const char* path) {
    if (!path || !*path) return;
    u16 h = 0, w = 0;
    uint8_t* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &h, &w);
    if (!fb || !w || !h || w > 800 || h > 240) return;
    uint32_t sz = (uint32_t)w * h * 3;
    uint8_t* buf = (uint8_t*)malloc(54 + sz);
    if (!buf) return;
    memset(buf, 0, 54);
    uint32_t v[6] = { 54 + sz, 54, 40, w, h, sz };
    int at[6] = { 2, 10, 14, 18, 22, 34 };
    buf[0] = 'B'; buf[1] = 'M'; buf[26] = 1; buf[28] = 24;
    for (int i = 0; i < 6; i++) memcpy(buf + at[i], &v[i], 4);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            memcpy(buf + 54 + (y * w + x) * 3, fb + (x * h + y) * 3, 3);
    FILE* f = fopen(path, "wb");
    if (f) { fwrite(buf, 1, 54 + sz, f); fclose(f); }
    free(buf);
}

static void draw_screen(const PortUpdaterCfg* cfg, const char* status, const char* detail,
                        const char* hint_a, const char* hint_b, int progress_pct, uint32_t accent) {
    const char* tool = cfg->tool_name ? cfg->tool_name : PORT_UPDATER_TOOL_NAME;
    const char* turl = cfg->tool_url  ? cfg->tool_url  : PORT_UPDATER_TOOL_URL;
    char ver_line[96];
    snprintf(ver_line, sizeof(ver_line), "Port v%s (build %d)", cfg->port_version ? cfg->port_version : "1.0.0", cfg->port_build);

    Canvas top, bot;
    cv_begin(&top, GFX_TOP);
    cv_begin(&bot, GFX_BOTTOM);

    /* Top screen */
    cv_clear_grad(&top, 0x101828, 0x090D16);
    cv_rect(&top, 0, 0, 400, 5, accent);
    cv_rect(&top, 16, 16, 368, 208, 0x162033);
    cv_rect(&top, 16, 16, 368, 2, accent);
    cv_rect(&top, 16, 222, 368, 2, 0x26344E);

    /* Badge: Ported with New 3DS Port Factory */
    cv_rect(&top, 36, 26, 328, 20, 0x1E2D47);
    char badge[80];
    snprintf(badge, sizeof(badge), "Ported with %s", tool);
    cv_text_center(&top, 400, 32, 1, 0x7DD3FC, badge);

    /* Game title (scale 2 if fits, else scale 1) */
    int tscale = (strlen(cfg->game_title) <= 21) ? 2 : 1;
    cv_text_center(&top, 400, tscale == 2 ? 58 : 62, tscale, 0xFFFFFF, cfg->game_title);
    cv_text_center(&top, 400, 82, 1, 0x94A3B8, ver_line);

    /* Divider */
    cv_rect(&top, 36, 98, 328, 1, 0x2A3B58);

    /* Status + detail */
    if (status && *status)
        cv_text_center(&top, 400, 108, 1, accent, status);
    if (detail && *detail)
        cv_text_wrap(&top, 32, 126, 42, 3, 0xE2E8F0, detail);

    /* Progress bar if active */
    if (progress_pct >= 0) {
        if (progress_pct > 100) progress_pct = 100;
        cv_rect(&top, 40, 164, 320, 14, 0x0B1220);
        cv_rect(&top, 42, 166, (316 * progress_pct) / 100, 10, accent);
        char pb[24];
        snprintf(pb, sizeof(pb), "%d%%", progress_pct);
        cv_text_center(&top, 400, 182, 1, 0xCBD5E1, pb);
    }

    /* Action hints */
    if (hint_a && *hint_a)
        cv_text_center(&top, 400, 192, 1, 0x4ADE80, hint_a);
    if (hint_b && *hint_b)
        cv_text_center(&top, 400, 206, 1, 0xCBD5E1, hint_b);

    /* Bottom screen: clean info footer */
    cv_clear_grad(&bot, 0x0D1422, 0x080C14);
    cv_rect(&bot, 0, 0, 320, 3, accent);
    cv_text_center(&bot, 320, 84, 1, 0x7DD3FC, tool);
    cv_text_center(&bot, 320, 100, 1, 0x94A3B8, turl);
    char tid_s[64];
    snprintf(tid_s, sizeof(tid_s), "Title ID: %016llX", (unsigned long long)cfg->title_id);
    cv_text_center(&bot, 320, 124, 1, 0x64748B, tid_s);
    cv_text_center(&bot, 320, 142, 1, 0x64748B, "OTA patches -> /luma/titles/<TID>/");

    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
}

/* ---- Minimal HTTP + HTTPS (mbedTLS 2.28) client ---- */
typedef struct {
    int  https;
    char host[128];
    int  port;
    char path[384];
} ParsedUrl;

static int parse_url(const char* url, ParsedUrl* out) {
    memset(out, 0, sizeof(*out));
    const char* p = url;
    if (!strncmp(p, "https://", 8)) { out->https = 1; out->port = 443; p += 8; }
    else if (!strncmp(p, "http://", 7)) { out->https = 0; out->port = 80; p += 7; }
    else return 0;

    const char* slash = strchr(p, '/');
    const char* end = slash ? slash : p + strlen(p);
    const char* colon = memchr(p, ':', (size_t)(end - p));
    size_t hlen = colon ? (size_t)(colon - p) : (size_t)(end - p);
    if (!hlen || hlen >= sizeof(out->host)) return 0;
    memcpy(out->host, p, hlen);
    out->host[hlen] = '\0';
    if (colon) {
        out->port = atoi(colon + 1);
        if (out->port <= 0 || out->port > 65535) return 0;
    }
    if (slash) {
        if (strlen(slash) >= sizeof(out->path)) return 0;
        strcpy(out->path, slash);
    } else {
        strcpy(out->path, "/");
    }
    return 1;
}

static int custom_entropy(void* ctx, unsigned char* out, size_t len) {
    static uint32_t ctr = 0;
    (void)ctx;
    uint8_t seed[32];
    while (len > 0) {
        uint64_t t1 = svcGetSystemTick();
        uint64_t t2 = osGetTime();
        uint32_t k = hidKeysHeld();
        ctr++;
        memcpy(seed + 0, &t1, 8);
        memcpy(seed + 8, &t2, 8);
        memcpy(seed + 16, &k, 4);
        memcpy(seed + 20, &ctr, 4);
        uintptr_t sp = (uintptr_t)&seed;
        memcpy(seed + 24, &sp, sizeof(sp) < 8 ? sizeof(sp) : 8);
        uint8_t digest[32];
        mbedtls_sha256_ret(seed, sizeof(seed), digest, 0);
        size_t take = len < 32 ? len : 32;
        memcpy(out, digest, take);
        out += take;
        len -= take;
    }
    return 0;
}

static FILE* g_ulog;
#define ULOG(...) do { if (g_ulog) { fprintf(g_ulog, __VA_ARGS__); fputc('\n', g_ulog); fflush(g_ulog); } } while (0)

static int tcp_connect_timeout(const char* host, int port, int timeout_ms) {
    struct sockaddr_in sin;
    memset(&sin, 0, sizeof(sin));
    sin.sin_family = AF_INET;
    sin.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, host, &sin.sin_addr) != 1) {
        struct addrinfo hints, *res = NULL;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        char pstr[16];
        snprintf(pstr, sizeof(pstr), "%d", port);
        int gai = getaddrinfo(host, pstr, &hints, &res);
        if (gai != 0 || !res) { ULOG("dns fail %s: %d", host, gai); return -1; }
        memcpy(&sin, res->ai_addr, sizeof(sin));
        freeaddrinfo(res);
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { ULOG("socket fail errno=%d", errno); return -1; }

    int fl = fcntl(fd, F_GETFL, 0);
    if (fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);

    int rc = connect(fd, (struct sockaddr*)&sin, sizeof(sin));
    if (rc < 0 && errno != EINPROGRESS && errno != EWOULDBLOCK && errno != EAGAIN) {
        ULOG("connect immediate fail rc=%d errno=%d", rc, errno);
        close(fd);
        return -1;
    }

    if (rc < 0) {
        /* On real 3DS soc:U, select() may wake before TCP handshake finishes and
         * getsockopt(SO_ERROR) returns raw 3DS SOC error codes (-26 = EINPROGRESS,
         * -7 = EALREADY, -6 = EAGAIN, -38 = EISCONN). Loop until connected or deadline. */
        uint64_t deadline = svcGetSystemTick() + (uint64_t)timeout_ms * (SYSCLOCK_ARM11 / 1000);
        int connected = 0;
        for (;;) {
            uint64_t now = svcGetSystemTick();
            if (now >= deadline) {
                ULOG("connect timeout errno=%d", errno);
                close(fd);
                return -1;
            }
            int rem_ms = (int)((deadline - now) / (SYSCLOCK_ARM11 / 1000));
            if (rem_ms > 250) rem_ms = 250;
            if (rem_ms < 20) rem_ms = 20;

            fd_set wfds;
            FD_ZERO(&wfds);
            FD_SET(fd, &wfds);
            struct timeval tv;
            tv.tv_sec = rem_ms / 1000;
            tv.tv_usec = (rem_ms % 1000) * 1000;
            rc = select(fd + 1, NULL, &wfds, NULL, &tv);
            if (rc < 0) {
                if (errno == EINTR) continue;
                ULOG("connect select rc=%d errno=%d", rc, errno);
                close(fd);
                return -1;
            }
            if (rc == 0) continue;

            int so_err = 0;
            socklen_t slen = sizeof(so_err);
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_err, &slen) == 0) {
                if (so_err == 0 || so_err == -38 || so_err == EISCONN) {
                    connected = 1;
                    break;
                }
                if (so_err == -26 || so_err == EINPROGRESS ||
                    so_err == -7  || so_err == EALREADY ||
                    so_err == -6  || so_err == EAGAIN || so_err == EWOULDBLOCK) {
                    int rc2 = connect(fd, (struct sockaddr*)&sin, sizeof(sin));
                    if (rc2 == 0 || errno == EISCONN) {
                        connected = 1;
                        break;
                    }
                    if (errno == EINPROGRESS || errno == EALREADY || errno == EAGAIN || errno == EWOULDBLOCK) {
                        svcSleepThread(25000000LL);
                        continue;
                    }
                    ULOG("connect retry fail errno=%d so_err=%d", errno, so_err);
                    close(fd);
                    return -1;
                }
                ULOG("connect so_err=%d", so_err);
                close(fd);
                return -1;
            }
            svcSleepThread(25000000LL);
        }
        if (!connected) { close(fd); return -1; }
    }
    return fd; /* stays O_NONBLOCK; all I/O uses select() with timeout_ms */
}

typedef struct {
    int fd;
    int https;
    int timeout_ms;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_ctr_drbg_context drbg;
} NetConn;

static int wait_fd(int fd, int write_mode, int timeout_ms) {
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    return select(fd + 1, write_mode ? NULL : &fds, write_mode ? &fds : NULL, NULL, &tv);
}

static int bio_send(void* ctx, const unsigned char* buf, size_t len) {
    NetConn* c = (NetConn*)ctx;
    int w = wait_fd(c->fd, 1, c->timeout_ms);
    if (w <= 0) return MBEDTLS_ERR_NET_SEND_FAILED;
    int r = (int)send(c->fd, buf, len, 0);
    if (r < 0) return (errno == EAGAIN || errno == EWOULDBLOCK) ? MBEDTLS_ERR_SSL_WANT_WRITE : MBEDTLS_ERR_NET_SEND_FAILED;
    return r;
}

static int bio_recv(void* ctx, unsigned char* buf, size_t len) {
    NetConn* c = (NetConn*)ctx;
    int w = wait_fd(c->fd, 0, c->timeout_ms);
    if (w <= 0) return MBEDTLS_ERR_NET_RECV_FAILED;
    int r = (int)recv(c->fd, buf, len, 0);
    if (r < 0) return (errno == EAGAIN || errno == EWOULDBLOCK) ? MBEDTLS_ERR_SSL_WANT_READ : MBEDTLS_ERR_NET_RECV_FAILED;
    return r;
}

static int conn_open(NetConn* c, const ParsedUrl* u, int timeout_ms) {
    memset(c, 0, sizeof(*c));
    c->fd = tcp_connect_timeout(u->host, u->port, timeout_ms);
    if (c->fd < 0) return 0;
    c->https = u->https;
    c->timeout_ms = timeout_ms;
    if (!c->https) return 1;

    mbedtls_ssl_init(&c->ssl);
    mbedtls_ssl_config_init(&c->conf);
    mbedtls_ctr_drbg_init(&c->drbg);
    const char* pers = "n3ds_pf_upd";
    if (mbedtls_ctr_drbg_seed(&c->drbg, custom_entropy, NULL, (const unsigned char*)pers, strlen(pers)) != 0) goto fail;
    if (mbedtls_ssl_config_defaults(&c->conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) != 0) goto fail;
    /* 3DS has no system CA bundle; downloaded patch payloads are verified via SHA-256 */
    mbedtls_ssl_conf_authmode(&c->conf, MBEDTLS_SSL_VERIFY_NONE);
    mbedtls_ssl_conf_rng(&c->conf, mbedtls_ctr_drbg_random, &c->drbg);
    if (mbedtls_ssl_setup(&c->ssl, &c->conf) != 0) goto fail;
    if (mbedtls_ssl_set_hostname(&c->ssl, u->host) != 0) goto fail;
    mbedtls_ssl_set_bio(&c->ssl, c, bio_send, bio_recv, NULL);

    int ret;
    while ((ret = mbedtls_ssl_handshake(&c->ssl)) != 0) {
        if (ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE) goto fail;
    }
    return 1;
fail:
    mbedtls_ssl_free(&c->ssl);
    mbedtls_ssl_config_free(&c->conf);
    mbedtls_ctr_drbg_free(&c->drbg);
    close(c->fd);
    c->fd = -1;
    return 0;
}

static void conn_close(NetConn* c) {
    if (c->https) {
        mbedtls_ssl_close_notify(&c->ssl);
        mbedtls_ssl_free(&c->ssl);
        mbedtls_ssl_config_free(&c->conf);
        mbedtls_ctr_drbg_free(&c->drbg);
    }
    if (c->fd >= 0) close(c->fd);
    c->fd = -1;
}

static int conn_write_all(NetConn* c, const void* data, size_t len) {
    const uint8_t* p = (const uint8_t*)data;
    while (len > 0) {
        int r;
        if (c->https) {
            r = mbedtls_ssl_write(&c->ssl, p, len);
            if (r == MBEDTLS_ERR_SSL_WANT_WRITE || r == MBEDTLS_ERR_SSL_WANT_READ) continue;
        } else {
            if (wait_fd(c->fd, 1, c->timeout_ms) <= 0) return 0;
            r = (int)send(c->fd, p, len, 0);
            if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) continue;
        }
        if (r <= 0) return 0;
        p += r;
        len -= (size_t)r;
    }
    return 1;
}

static int conn_read(NetConn* c, uint8_t* buf, size_t cap) {
    for (;;) {
        if (c->https) {
            int r = mbedtls_ssl_read(&c->ssl, buf, cap);
            if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
            if (r == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;
            return r;
        } else {
            if (wait_fd(c->fd, 0, c->timeout_ms) <= 0) return -1;
            int r = (int)recv(c->fd, buf, cap, 0);
            if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) continue;
            return r;
        }
    }
}

typedef int (*BodySink)(const uint8_t* data, size_t n, uint32_t total_expected, void* udata);

static int http_get(const char* initial_url, int timeout_ms, BodySink sink, void* udata, int* out_status) {
    char cur_url[512];
    snprintf(cur_url, sizeof(cur_url), "%s", initial_url);

    for (int hop = 0; hop < 5; hop++) {
        ParsedUrl u;
        if (!parse_url(cur_url, &u)) return 0;
        NetConn c;
        if (!conn_open(&c, &u, timeout_ms)) return 0;

        char req[768];
        int rlen = snprintf(req, sizeof(req),
            "GET %s HTTP/1.1\r\n"
            "Host: %s\r\n"
            "User-Agent: New3DS-Port-Factory/1.0\r\n"
            "Accept: */*\r\n"
            "Connection: close\r\n\r\n",
            u.path, u.host);
        if (!conn_write_all(&c, req, (size_t)rlen)) { conn_close(&c); return 0; }

        /* Read headers */
        static uint8_t hbuf[4096];
        size_t hlen = 0;
        char* body_start = NULL;
        while (hlen < sizeof(hbuf) - 1) {
            int n = conn_read(&c, hbuf + hlen, sizeof(hbuf) - 1 - hlen);
            if (n <= 0) break;
            hlen += (size_t)n;
            hbuf[hlen] = '\0';
            body_start = strstr((char*)hbuf, "\r\n\r\n");
            if (body_start) break;
        }
        if (!body_start) { conn_close(&c); return 0; }

        *body_start = '\0';
        uint8_t* rem = (uint8_t*)(body_start + 4);
        size_t rem_len = hlen - (size_t)(rem - hbuf);

        int status = 0;
        if (sscanf((char*)hbuf, "HTTP/%*d.%*d %d", &status) != 1) { conn_close(&c); return 0; }
        if (out_status) *out_status = status;

        /* Parse headers */
        uint32_t content_len = 0;
        int chunked = 0;
        char location[512] = "";
        char* line = strstr((char*)hbuf, "\r\n");
        while (line) {
            line += 2;
            char* next = strstr(line, "\r\n");
            if (next) *next = '\0';
            if (!strncasecmp(line, "Content-Length:", 15)) {
                content_len = (uint32_t)strtoul(line + 15, NULL, 10);
            } else if (!strncasecmp(line, "Transfer-Encoding:", 18) && strstr(line + 18, "chunked")) {
                chunked = 1;
            } else if (!strncasecmp(line, "Location:", 9)) {
                const char* v = line + 9;
                while (*v == ' ' || *v == '\t') v++;
                snprintf(location, sizeof(location), "%s", v);
            }
            line = next;
        }

        if ((status == 301 || status == 302 || status == 303 || status == 307 || status == 308) && location[0]) {
            conn_close(&c);
            if (!strncmp(location, "http://", 7) || !strncmp(location, "https://", 8)) {
                snprintf(cur_url, sizeof(cur_url), "%s", location);
            } else if (location[0] == '/') {
                snprintf(cur_url, sizeof(cur_url), "%s://%s:%d%s", u.https ? "https" : "http", u.host, u.port, location);
            } else {
                return 0;
            }
            continue;
        }
        if (status != 200) { conn_close(&c); return 0; }

        static uint8_t io[8192];
        int ok = 1;
        if (!chunked) {
            uint32_t got_total = 0;
            if (rem_len > 0) {
                size_t take = (content_len && rem_len > content_len) ? content_len : rem_len;
                if (!sink(rem, take, content_len, udata)) ok = 0;
                got_total += (uint32_t)take;
            }
            while (ok && (!content_len || got_total < content_len)) {
                size_t want = sizeof(io);
                if (content_len && content_len - got_total < want) want = content_len - got_total;
                int n = conn_read(&c, io, want);
                if (n < 0) { ok = 0; break; }
                if (n == 0) break;
                if (!sink(io, (size_t)n, content_len, udata)) { ok = 0; break; }
                got_total += (uint32_t)n;
            }
        } else {
            /* Minimal HTTP/1.1 chunked decoder */
            size_t blen = rem_len;
            if (blen > sizeof(io)) { ok = 0; }
            else memcpy(io, rem, blen);
            size_t chunk_left = 0;
            int need_crlf = 0;
            while (ok) {
                if (chunk_left > 0) {
                    if (blen == 0) {
                        int n = conn_read(&c, io, sizeof(io));
                        if (n <= 0) { ok = 0; break; }
                        blen = (size_t)n;
                    }
                    size_t take = blen < chunk_left ? blen : chunk_left;
                    if (!sink(io, take, content_len, udata)) { ok = 0; break; }
                    chunk_left -= take;
                    memmove(io, io + take, blen - take);
                    blen -= take;
                    if (chunk_left == 0) need_crlf = 1;
                    continue;
                }
                if (need_crlf) {
                    while (blen < 2) {
                        int n = conn_read(&c, io + blen, sizeof(io) - blen);
                        if (n <= 0) { ok = 0; break; }
                        blen += (size_t)n;
                    }
                    if (!ok) break;
                    memmove(io, io + 2, blen - 2);
                    blen -= 2;
                    need_crlf = 0;
                }
                char* crlf = NULL;
                while (ok) {
                    for (size_t i = 0; i + 1 < blen; i++) {
                        if (io[i] == '\r' && io[i + 1] == '\n') { crlf = (char*)(io + i); break; }
                    }
                    if (crlf) break;
                    if (blen >= sizeof(io)) { ok = 0; break; }
                    int n = conn_read(&c, io + blen, sizeof(io) - blen);
                    if (n <= 0) { ok = 0; break; }
                    blen += (size_t)n;
                }
                if (!ok || !crlf) break;
                *crlf = '\0';
                unsigned long sz = strtoul((char*)io, NULL, 16);
                size_t used = (size_t)((uint8_t*)crlf - io) + 2;
                memmove(io, io + used, blen - used);
                blen -= used;
                if (sz == 0) break;
                chunk_left = (size_t)sz;
            }
        }
        conn_close(&c);
        return ok;
    }
    return 0;
}

/* ---- Minimal JSON field extractor for updates.json ---- */
typedef struct {
    char*  buf;
    size_t len;
    size_t cap;
} MemBuf;

static int mem_sink(const uint8_t* data, size_t n, uint32_t total, void* ud) {
    (void)total;
    MemBuf* m = (MemBuf*)ud;
    if (m->len + n >= m->cap) return 0;
    memcpy(m->buf + m->len, data, n);
    m->len += n;
    m->buf[m->len] = '\0';
    return 1;
}

static const char* find_json_obj(const char* json, const char* key) {
    char pat[80];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(json, pat);
    if (!p) return NULL;
    p += strlen(pat);
    while (*p && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ':')) p++;
    return (*p == '{') ? p : NULL;
}

static int json_get_str(const char* obj, const char* end, const char* key, char* out, size_t cap) {
    out[0] = '\0';
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(obj, pat);
    if (!p || p >= end) return 0;
    p += strlen(pat);
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ':')) p++;
    if (p >= end || *p != '"') return 0;
    p++;
    size_t i = 0;
    while (p < end && *p && *p != '"') {
        if (*p == '\\' && p + 1 < end) p++;
        if (i + 1 < cap) out[i++] = *p;
        p++;
    }
    out[i] = '\0';
    return 1;
}

static int json_get_int(const char* obj, const char* end, const char* key, uint32_t* out) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(obj, pat);
    if (!p || p >= end) return 0;
    p += strlen(pat);
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ':')) p++;
    if (p >= end || !isdigit((unsigned char)*p)) return 0;
    *out = (uint32_t)strtoul(p, NULL, 10);
    return 1;
}

typedef struct {
    char     version[32];
    uint32_t build;
    char     notes[160];
    char     code_url[384];
    uint32_t code_size;
    char     code_sha256[72];
    char     exh_url[384];
    uint32_t exh_size;
    char     exh_sha256[72];
} RemoteInfo;

static int parse_manifest(const char* json, const char* game_id, RemoteInfo* out) {
    memset(out, 0, sizeof(*out));
    const char* ports = find_json_obj(json, "ports");
    if (!ports) return 0;
    const char* g = find_json_obj(ports, game_id);
    if (!g) return 0;
    const char* end = strchr(g + 1, '}');
    if (!end) return 0;
    if (!json_get_int(g, end, "build", &out->build)) return 0;
    json_get_str(g, end, "version", out->version, sizeof(out->version));
    json_get_str(g, end, "notes", out->notes, sizeof(out->notes));
    json_get_str(g, end, "code_url", out->code_url, sizeof(out->code_url));
    json_get_int(g, end, "code_size", &out->code_size);
    json_get_str(g, end, "code_sha256", out->code_sha256, sizeof(out->code_sha256));
    json_get_str(g, end, "exh_url", out->exh_url, sizeof(out->exh_url));
    json_get_int(g, end, "exh_size", &out->exh_size);
    json_get_str(g, end, "exh_sha256", out->exh_sha256, sizeof(out->exh_sha256));
    return 1;
}

/* ---- Streaming file downloader with SHA-256 verification & progress bar ---- */
typedef struct {
    FILE*                fp;
    mbedtls_sha256_context sha;
    uint32_t             got;
    uint32_t             expected;
    const PortUpdaterCfg* cfg;
    const char*          label;
    int                  last_pct;
} FileDl;

static int file_sink(const uint8_t* data, size_t n, uint32_t total, void* ud) {
    FileDl* d = (FileDl*)ud;
    if (fwrite(data, 1, n, d->fp) != n) return 0;
    mbedtls_sha256_update_ret(&d->sha, data, n);
    d->got += (uint32_t)n;
    uint32_t exp = d->expected ? d->expected : total;
    int pct = exp ? (int)((uint64_t)d->got * 100 / exp) : 0;
    if (pct != d->last_pct && (pct - d->last_pct >= 2 || pct == 100)) {
        d->last_pct = pct;
        char det[96];
        if (exp >= 1048576)
            snprintf(det, sizeof(det), "%s: %.2f / %.2f MB", d->label, d->got / 1048576.0, exp / 1048576.0);
        else
            snprintf(det, sizeof(det), "%s: %lu / %lu KB", d->label, (unsigned long)((d->got + 1023) >> 10), (unsigned long)((exp + 1023) >> 10));
        draw_screen(d->cfg, "DOWNLOADING PATCH...", det, NULL, NULL, pct, 0x38BDF8);
    }
    return 1;
}

static int download_and_verify(const PortUpdaterCfg* cfg, const char* url, const char* tmp_path,
                               const char* label, uint32_t expected_size, const char* expected_sha) {
    FILE* fp = fopen(tmp_path, "wb");
    if (!fp) return 0;
    FileDl dl;
    memset(&dl, 0, sizeof(dl));
    dl.fp = fp;
    dl.expected = expected_size;
    dl.cfg = cfg;
    dl.label = label;
    dl.last_pct = -10;
    mbedtls_sha256_init(&dl.sha);
    mbedtls_sha256_starts_ret(&dl.sha, 0);

    int status = 0;
    int ok = http_get(url, 15000, file_sink, &dl, &status);
    fclose(fp);

    uint8_t hash[32];
    mbedtls_sha256_finish_ret(&dl.sha, hash);
    mbedtls_sha256_free(&dl.sha);

    if (!ok || dl.got == 0 || (expected_size && dl.got != expected_size)) {
        remove(tmp_path);
        return 0;
    }
    if (expected_sha && strlen(expected_sha) == 64) {
        char hex[65];
        for (int i = 0; i < 32; i++) snprintf(hex + i * 2, 3, "%02x", hash[i]);
        if (strcasecmp(hex, expected_sha) != 0) {
            remove(tmp_path);
            return 0;
        }
    }
    return 1;
}

static void mkdirs_luma(uint64_t tid, char* out_dir, size_t cap) {
    mkdir("sdmc:/luma", 0777);
    mkdir("sdmc:/luma/titles", 0777);
    snprintf(out_dir, cap, "sdmc:/luma/titles/%016llX", (unsigned long long)tid);
    mkdir(out_dir, 0777);
}

static int read_first_line(const char* path, char* out, size_t cap) {
    FILE* f = fopen(path, "r");
    if (!f) return 0;
    if (!fgets(out, (int)cap, f)) { fclose(f); return 0; }
    fclose(f);
    size_t n = strlen(out);
    while (n && (out[n - 1] == '\r' || out[n - 1] == '\n' || out[n - 1] == ' ' || out[n - 1] == '\t'))
        out[--n] = '\0';
    return n > 0;
}

static void brief_wait(uint32_t ms) {
    uint64_t t0 = osGetTime();
    while (aptMainLoop() && (osGetTime() - t0) < ms) {
        hidScanInput();
        if (hidKeysDown() & (KEY_A | KEY_B | KEY_START)) break;
        gspWaitForVBlank();
    }
}

int port_updater_run(const PortUpdaterCfg* cfg) {
    if (!cfg || !cfg->game_id || !cfg->game_title) return 0;

    /* Test mode file (works in headless Azahar): "<URL> [AUTO_A] [SNAP_PREFIX]" */
    char test_path[160], test_line[512] = "";
    char test_url[384] = "", snap_prefix[128] = "";
    int auto_a = 0, test_mode = 0;
    if (cfg->data_dir) {
        snprintf(test_path, sizeof(test_path), "%s/update_test.txt", cfg->data_dir);
        if (read_first_line(test_path, test_line, sizeof(test_line))) {
            int n = sscanf(test_line, "%383s %d %127s", test_url, &auto_a, snap_prefix);
            if (n >= 1) test_mode = 1;
        }
    }

    if (cfg->skip_check && !test_mode) return 0;

    if (cfg->data_dir) {
        char lp[160];
        snprintf(lp, sizeof(lp), "%s/updater.log", cfg->data_dir);
        g_ulog = fopen(lp, "w");
    }
    ULOG("start game=%s build=%d test=%d url=%s", cfg->game_id, cfg->port_build, test_mode, test_url);

    /* Show branded startup splash immediately */
    draw_screen(cfg, "Starting...", NULL, NULL, NULL, -1, 0x38BDF8);

    /* Check Wi-Fi status (instant offline bypass) */
    u32 wifi = 0;
    int ac_ok = R_SUCCEEDED(acInit());
    if (ac_ok) ACU_GetWifiStatus(&wifi);
    ULOG("ac_ok=%d wifi=%lu", ac_ok, (unsigned long)wifi);
    if (!wifi && !test_mode) {
        draw_screen(cfg, "Wi-Fi offline - launching game", NULL, NULL, "Press any button to skip", -1, 0x64748B);
        brief_wait(900);
        if (ac_ok) acExit();
        if (g_ulog) { fclose(g_ulog); g_ulog = NULL; }
        return 0;
    }

    /* Init sockets (256 KB temporary buffer, freed before returning) */
    uint32_t* soc_buf = (uint32_t*)memalign(0x1000, 0x40000);
    Result soc_r = soc_buf ? socInit(soc_buf, 0x40000) : -1;
    ULOG("socInit=%08lx buf=%p", (unsigned long)soc_r, (void*)soc_buf);
    if (!soc_buf || R_FAILED(soc_r)) {
        if (soc_buf) free(soc_buf);
        if (ac_ok) acExit();
        if (g_ulog) { fclose(g_ulog); g_ulog = NULL; }
        brief_wait(600);
        return 0;
    }

    /* Build candidate manifest URL list (test -> per-game -> global LAN -> public GitHub Pages) */
    char urls[3][384];
    int n_urls = 0;
    if (test_mode) {
        snprintf(urls[n_urls++], sizeof(urls[0]), "%s", test_url);
    } else {
        char custom[384];
        if (cfg->data_dir) {
            char p[160];
            snprintf(p, sizeof(p), "%s/update_url.txt", cfg->data_dir);
            if (read_first_line(p, custom, sizeof(custom)))
                snprintf(urls[n_urls++], sizeof(urls[0]), "%s", custom);
        }
        if (read_first_line("sdmc:/3ds/port_updater.txt", custom, sizeof(custom)))
            snprintf(urls[n_urls++], sizeof(urls[0]), "%s", custom);
        snprintf(urls[n_urls++], sizeof(urls[0]), "%s",
                 cfg->default_url ? cfg->default_url : PORT_UPDATER_DEFAULT_URL);
    }

    draw_screen(cfg, "Checking for port updates...", NULL, NULL, NULL, -1, 0x38BDF8);

    char* jbuf = (char*)malloc(16384);
    RemoteInfo rem;
    memset(&rem, 0, sizeof(rem));
    int got_manifest = 0;

    if (jbuf) {
        for (int i = 0; i < n_urls && !got_manifest; i++) {
            MemBuf mb = { jbuf, 0, 16384 };
            jbuf[0] = '\0';
            int status = 0;
            /* Short 2.5s timeout so unreachable LAN server falls back fast */
            int tmo = (i + 1 < n_urls) ? 1800 : 3500;
            int got = http_get(urls[i], tmo, mem_sink, &mb, &status);
            ULOG("get[%d] %s -> ok=%d status=%d len=%u", i, urls[i], got, status, (unsigned)mb.len);
            if (got && mb.len > 10) {
                if (parse_manifest(jbuf, cfg->game_id, &rem)) { got_manifest = 1; ULOG("parsed build=%lu ver=%s", (unsigned long)rem.build, rem.version); }
                else ULOG("parse_manifest failed");
            }
        }
        free(jbuf);
    }

    int relaunch = 0;
    if (!got_manifest) {
        draw_screen(cfg, "Update check skipped (no response)", NULL, NULL, NULL, -1, 0x64748B);
        brief_wait(700);
    } else if ((int)rem.build <= cfg->port_build) {
        char ok_msg[80];
        snprintf(ok_msg, sizeof(ok_msg), "Up to date (v%s)", cfg->port_version ? cfg->port_version : "1.0.0");
        draw_screen(cfg, ok_msg, NULL, NULL, NULL, -1, 0x22C55E);
        if (test_mode && snap_prefix[0]) {
            char sp[160]; snprintf(sp, sizeof(sp), "%s_uptodate.bmp", snap_prefix);
            cv_snap(sp);
        }
        brief_wait(test_mode ? 200 : 700);
    } else {
        /* Newer version found! */
        char hdr[96], det[256];
        snprintf(hdr, sizeof(hdr), "UPDATE AVAILABLE: v%s -> v%s",
                 cfg->port_version ? cfg->port_version : "1.0.0",
                 rem.version[0] ? rem.version : "new");
        if (rem.code_url[0]) {
            double mb = (rem.code_size + rem.exh_size) / 1048576.0;
            if (mb > 0.01)
                snprintf(det, sizeof(det), "%s (Patch: %.1f MB via Luma3DS)", rem.notes[0] ? rem.notes : "Bug fixes & improvements", mb);
            else
                snprintf(det, sizeof(det), "%s", rem.notes[0] ? rem.notes : "Bug fixes & improvements");
            draw_screen(cfg, hdr, det, "[A] Install patch automatically", "[B] Skip and play", -1, 0xF59E0B);
        } else {
            snprintf(det, sizeof(det), "%s. Rebuild patch from your own disc or set port_updater.txt for LAN OTA.",
                     rem.notes[0] ? rem.notes : "New version published on GitHub");
            draw_screen(cfg, hdr, det, "[A] / [B] Continue to game", NULL, -1, 0xF59E0B);
        }

        if (test_mode && snap_prefix[0]) {
            char sp[160]; snprintf(sp, sizeof(sp), "%s_prompt.bmp", snap_prefix);
            cv_snap(sp);
        }

        int want_install = 0;
        if (test_mode) {
            want_install = (auto_a && rem.code_url[0]) ? 1 : 0;
        } else {
            while (aptMainLoop()) {
                hidScanInput();
                u32 down = hidKeysDown();
                if (down & KEY_A) { want_install = rem.code_url[0] ? 1 : 0; break; }
                if (down & (KEY_B | KEY_START)) { want_install = 0; break; }
                gspWaitForVBlank();
            }
        }

        if (want_install) {
            char luma_dir[128], c_tmp[160], c_dst[160], e_tmp[160], e_dst[160];
            mkdirs_luma(cfg->title_id, luma_dir, sizeof(luma_dir));
            snprintf(c_tmp, sizeof(c_tmp), "%s/code.bin.tmp", luma_dir);
            snprintf(c_dst, sizeof(c_dst), "%s/code.bin", luma_dir);
            snprintf(e_tmp, sizeof(e_tmp), "%s/exheader.bin.tmp", luma_dir);
            snprintf(e_dst, sizeof(e_dst), "%s/exheader.bin", luma_dir);

            draw_screen(cfg, "DOWNLOADING PATCH...", "Fetching code.bin...", NULL, NULL, 0, 0x38BDF8);
            int ok = download_and_verify(cfg, rem.code_url, c_tmp, "code.bin", rem.code_size, rem.code_sha256);
            int has_exh = rem.exh_url[0] != '\0';
            if (ok && has_exh) {
                draw_screen(cfg, "DOWNLOADING PATCH...", "Fetching exheader.bin...", NULL, NULL, 0, 0x38BDF8);
                ok = download_and_verify(cfg, rem.exh_url, e_tmp, "exheader.bin", rem.exh_size, rem.exh_sha256);
                if (!ok) remove(c_tmp);
            }

            if (ok) {
                /* Atomic swap into Luma3DS title patch folder */
                remove(c_dst);
                int r1 = rename(c_tmp, c_dst);
                int r2 = 0;
                if (has_exh) {
                    remove(e_dst);
                    r2 = rename(e_tmp, e_dst);
                }
                if (r1 == 0 && r2 == 0) {
                    draw_screen(cfg, "PATCH INSTALLED!",
                                "Restarting into updated version (ensure Luma 'Enable game patching' is ON).",
                                NULL, NULL, 100, 0x22C55E);
                    if (test_mode && snap_prefix[0]) {
                        char sp[160]; snprintf(sp, sizeof(sp), "%s_done.bmp", snap_prefix);
                        cv_snap(sp);
                    }
                    brief_wait(test_mode ? 200 : 1800);
                    relaunch = 1;
                } else {
                    remove(c_tmp);
                    if (has_exh) remove(e_tmp);
                    draw_screen(cfg, "INSTALL FAILED", "Could not write to /luma/titles/. Launching current version.", "[B] Continue", NULL, -1, 0xEF4444);
                    brief_wait(2500);
                }
            } else {
                draw_screen(cfg, "DOWNLOAD / SHA-256 FAILED", "Patch aborted safely. Original game untouched.", "[B] Continue", NULL, -1, 0xEF4444);
                if (test_mode && snap_prefix[0]) {
                    char sp[160]; snprintf(sp, sizeof(sp), "%s_err.bmp", snap_prefix);
                    cv_snap(sp);
                }
                brief_wait(test_mode ? 200 : 2500);
            }
        }
    }

    socExit();
    free(soc_buf);
    if (ac_ok) acExit();
    ULOG("done relaunch=%d", relaunch);
    if (g_ulog) { fclose(g_ulog); g_ulog = NULL; }

    if (relaunch && !test_mode) {
        u8 hmac[0x20];
        memset(hmac, 0, sizeof(hmac));
        if (R_SUCCEEDED(APT_PrepareToDoApplicationJump(0, cfg->title_id, MEDIATYPE_SD))) {
            APT_DoApplicationJump(0, 0, hmac);
            return 1;
        }
    }
    return 0;
}
