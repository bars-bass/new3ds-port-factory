// Нижний экран: в игре пустой с одной подсказкой, по касанию – меню модов. Буквы берём из системного шрифта консоли.
#include <3ds.h>
#include "mods.h"
#include <math.h>
int plat_alive(void); extern u64 plat_nap;
static u16 b_[320 * 240]; static int top_, sel_;          // кадр собирается здесь и выводится целиком, без мерцания
#define RGB(r, g, b) ((r) >> 3 << 11 | (g) >> 2 << 5 | (b) >> 3)
#define BG RGB(18, 20, 28)
#define FG RGB(236, 236, 230)
#define DIM RGB(172, 176, 188)
#define ON RGB(240, 190, 60)
static void show(void) { u8* f = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, 0, 0); memcpy(f, b_, sizeof b_); GSPGPU_FlushDataCache(f, sizeof b_); }
// ---- верхний экран, пока игра сама ничего не рисует: картинка кампании при выборе и экран загрузки самой игры
// Файл .pic – 400x240 точек по три байта (синий, зелёный, красный) сразу в порядке экрана: столбцами слева направо, в столбце снизу вверх. Делает tools/mods_art.py
int gfx_hold; void ui_idle(void);                         // 1 – наверху картинка загрузки: пустые кадры игры её не стирают (gfx_pica.c)
static int pic(const char* path) {
  enum { N = 400 * 240 * 3 }; FILE* f = fopen(path, "rb"); if (!f) return 0; u8* t = malloc(N); int ok = t && fread(t, 1, N, f) == N; fclose(f);
  if (ok) { gfxSet3D(false); for (int i = 0; i < 2; i++) { u8* b = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, 0, 0); memcpy(b, t, N); GSPGPU_FlushDataCache(b, N); gfxScreenSwapBuffers(GFX_TOP, false); gspWaitForVBlank(); } } else LOG("картинка не прочитана: %s", path);
  free(t); return ok; }
static int pic_own(const char* n) { static const char* D[] = {GAME_DIR, "upd:", "romfs:"}; char p[96]; for (int i = 0; i < 3; i++) { snprintf(p, sizeof p, "%s/pic/%s.pic", D[i], n); if (pic(p)) return 1; } return 0; }      // своя картинка игрока, из обновления, из самой игры
static void pic_camp(int m) { char p[600]; if (m >= 0 && (mods_path(p, sizeof p, mod_[m].id, "top.pic") && pic(p) || pic_own(mod_[m].id))) return; pic_own("main"); }      // m – номер мода, -1 – основная игра
int ui_load(void) { return pic_own("load"); }
static void loading(void) {                               // игра открыла файл уровня: если наверху чернота, ставим картинку загрузки. Нарисованное игрой не трогаем
  if (gfx_hold) return; gspWaitForVBlank(); gspWaitForVBlank(); const u8* b = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, 0, 0); GSPGPU_InvalidateDataCache(b, 400 * 240 * 3); int lit = 0; for (int i = 0; i < 400 * 240 * 3; i += 97) lit += b[i] > 24; if (lit > 8) return;
  gfx_hold = ui_load(); if (gfx_hold) ui_idle(); }
void ui_loads(void) { extern void (*mods_level)(void); mods_level = loading; }
static void box(int x, int y, int w, int h, u16 c) { for (int i = x < 0 ? 0 : x; i < x + w && i < 320; i++) for (int k = y < 0 ? 0 : y; k < y + h && k < 240; k++) b_[i * 240 + 239 - k] = c; }
static u32 code(const char** p) { const u8* s = (const u8*)*p; u32 c = *s++; int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0; if (n) c &= 0x3F >> n; while (n-- && (*s & 0xC0) == 0x80) c = c << 6 | (*s++ & 0x3F); *p = (const char*)s; return c; }
static int texel(const u8* t, int w, int x, int y) { int m = 0; for (int i = 0; i < 3; i++) m |= (x >> i & 1) << 2 * i | (y >> i & 1) << (2 * i + 1); int o = ((y >> 3) * (w >> 3) + (x >> 3)) * 64 + m; return t[o >> 1] >> (o & 1) * 4 & 15; }
static int glyph(CFNT_s* F, u32 c) {                      // нет «ё» – берём «е»
  int id = fontGlyphIndexFromCodePoint(F, c); if (id == F->finf.alterCharIndex && (c == 0x451 || c == 0x401)) id = fontGlyphIndexFromCodePoint(F, c == 0x451 ? 0x435 : 0x415); return id; }
static int text(int x0, int y0, float z, u16 col, int maxx, const char* s) {      // z – размер от системного; возвращает правый край. Не влезло – обрезаем
  CFNT_s* F = fontGetSystemFont(); TGLP_s* g = fontGetGlyphInfo(F); float x = x0;
  while (*s) {
    int id = glyph(F, code(&s)), per = g->nRows * g->nLines, q = id % per; charWidthInfo_s* w = fontGetCharWidthInfo(F, id); if (x + w->charWidth * z > maxx) break;
    const u8* t = fontGetGlyphSheetTex(F, id / per); int sx = q % g->nRows * (g->cellWidth + 1) + 1, sy = q / g->nRows * (g->cellHeight + 1) + 1; float gx = x + w->left * z;
    for (int px = (int)gx; px < gx + w->glyphWidth * z; px++) for (int py = 0; py < g->cellHeight * z; py++) {      // среднее по 3x3 точкам внутри точки экрана
      int a = 0; for (int i = 0; i < 9; i++) { int u = (int)floorf((px + (i % 3 + .5f) / 3 - gx) / z), v = (int)((py + (i / 3 + .5f) / 3) / z); if (u >= 0 && u < w->glyphWidth && v < g->cellHeight) a += texel(t, g->sheetWidth, sx + u, sy + v); }
      int X = px, Y = y0 + py; if (!a || X < 0 || X >= 320 || Y < 0 || Y >= 240) continue; u16* d = &b_[X * 240 + 239 - Y]; int k = a * 256 / 135, r = *d >> 11, G = *d >> 5 & 63, B = *d & 31; r += ((col >> 11) - r) * k >> 8; G += ((col >> 5 & 63) - G) * k >> 8; B += ((col & 31) - B) * k >> 8; *d = r << 11 | G << 5 | B; }
    x += w->charWidth * z; }
  return (int)x; }
// ---- шрифт и кнопки самой игры: читаются из 00GLOC.KWN игрока, в порт не вложены. Русские буквы «Акелла» положила на латинские коды.
typedef struct { float u0, v0, u1, v1, adv; u8 tex; } Gl;
static u32* px_[2]; static u16 gi_[128], wi_[16]; static Gl gl_[200]; static int gn_; static float gh_;
static u32 rd(const u8* d, u32 p) { u32 v; memcpy(&v, d + p, 4); return v; }
#define VER 0x1803ffff
int ui_font_load(void) {                                  // 0 – издание не русское или файл другой: пишем системным шрифтом
  char path[600]; gn_ = 0; for (int i = 0; i < 2; i++) { free(px_[i]); px_[i] = 0; } k_path(path, "00GLOC.KWN", 0); FILE* f = fopen(path, "rb"); if (!f) { LOG("меню: нет %s, шрифт системный", path); return 0; }
  fseek(f, 0, SEEK_END); u32 n = ftell(f); fseek(f, 0, SEEK_SET); u8* d = n > 64 && n < 4 << 20 ? malloc(n) : 0; if (!d || fread(d, 1, n, f) != n) { free(d); fclose(f); return 0; } fclose(f);
  static const u16 RU[] = {'U', 'P', '0', 'D', '0', 'V', 'W', '<', 'T', 'J'}; int ru = 0; u32 im[8], imn = 0, fo = 0; char nm[8][33] = {{0}};      // «ПРОДОЛЖИТЬ» кодами «Акеллы»
  for (u32 p = 0; p + 48 < n; p++) {
    if (!ru && d[p] == 'U' && !memcmp(d + p, RU, sizeof RU)) ru = 1; if (rd(d, p + 8) != VER) continue; u32 t = rd(d, p), z = rd(d, p + 4); if (z > n || p + 12 + z > n) continue;
    if (t == 0x18 && imn < 8 && rd(d, p + 12) == 1) im[imn++] = p;
    else if (t == 6 && imn && !*nm[imn - 1] && rd(d, p + 12) == 1) { u32 k = p + 24 + rd(d, p + 16); if (k < n - 44 && rd(d, k) == 2) memcpy(nm[imn - 1], d + k + 12, 32); }
    else if (t == 0x199 && !fo && z > 292) { u32 ng = rd(d, p + 12 + 28), nw = rd(d, p + 12 + 32); u16 a; if (ng <= 200 && nw < 65536 && p + 12 + 36 + 2 * nw + 256 + 21 * ng + 4 <= n) {      // размер в заголовке куска меньше настоящего, ему не верим
      memcpy(&a, d + p + 48 + 2 * nw + 2 * 'A', 2); if (a < ng) fo = p + 12; } } }
  if (ru && fo) {
    u32 fw = rd(d, fo + 24), ng = rd(d, fo + 28), nw = rd(d, fo + 32), w = fo + 36, c = w + 2 * nw, g = c + 256, t = g + 21 * ng, nt = rd(d, t); memcpy(&gh_, d + fo + 8, 4); memcpy(gi_, d + c, 256);
    for (int i = 0; i < 16; i++) { u32 k = 0xE000 + i - fw; wi_[i] = 0xffff; if (k < nw) memcpy(&wi_[i], d + w + 2 * k, 2); }
    for (u32 i = 0; i < ng; i++) { memcpy(&gl_[i], d + g + 21 * i, 20); gl_[i].tex = d[g + 21 * i + 20]; }
    int got = 0; for (u32 k = 0; k < nt && k < 2 && t + 36 + 32 * k <= n; k++) for (u32 i = 0; i < imn; i++) if (!strncasecmp(nm[i], (char*)d + t + 4 + 32 * k, 32)) { u32 p = im[i] + 24, wd = rd(d, p), h = rd(d, p + 4), b = rd(d, p + 8), pitch = rd(d, p + 12); if (wd != 256 || h != 256 || b != 32 || pitch != 1024 || p + 16 + 262144 > n) continue; if ((px_[k] = malloc(262144))) { memcpy(px_[k], d + p + 16, 262144); got++; } break; }
    if (got == 2 && gh_ > 8 && gh_ < 64) gn_ = ng; }
  free(d); LOG(gn_ ? "меню: шрифт игры, %d знаков" : "меню: шрифт системный", gn_); return gn_; }
static const char RUS[] = "A\0Z\0B\0F\0D\0E\0W\0" "3\0<\0S\0K\0V\0M\0H\0" "0\0U\0P\0C\0T\0Y\0Q\0" "X\0&\0" "\1\0G\0O\0J\0L\0J\0" "\2\0N\0R";      // А..Я через один знак; 1 – Ч, 2 – Э
static int gglyph(u32 c) {                                // буква -> номер рисунка; -1 – нет
  if (c >= 0xE000 && c < 0xE010) return wi_[c - 0xE000] < gn_ ? wi_[c - 0xE000] : -1; if (c == 0x451 || c == 0x401) c = 0x415; if (c >= 0x430 && c < 0x450) c -= 32; if (c == 0xAB || c == 0xBB) c = '"'; if (c == 0x2013 || c == 0x2014) c = '-';
  if (c >= 0x410 && c < 0x430) { c = RUS[(c - 0x410) * 2]; if (c < 3) return c == 1 ? 89 : 87; } else if (c >= 'A' && c <= 'Z') c += 32;      // латиницы заглавной в шрифте нет, игра сама пишет «xxl»
  return c < 128 && gi_[c] < gn_ ? gi_[c] : -1; }
static float gwidth(float z, const char* s) { float x = 0; while (*s) { int g = gglyph(code(&s)); if (g >= 0) x += gl_[g].adv * gh_ * z; } return x; }
static void mix(u16* d, int r, int g, int b, int k) { int R = *d >> 11, G = *d >> 5 & 63, B = *d & 31; R += ((r >> 3) - R) * k >> 8; G += ((g >> 2) - G) * k >> 8; B += ((b >> 3) - B) * k >> 8; *d = R << 11 | G << 5 | B; }
static int gtext(int x0, int y0, float z, u16 col, int maxx, const char* s) {
  float x = x0; int cr = col >> 11 << 3, cg = (col >> 5 & 63) << 2, cb = (col & 31) << 3;
  while (*s) { int q = gglyph(code(&s)); if (q < 0) continue; const Gl* g = &gl_[q]; if (x + g->adv * gh_ * z > maxx) break; const u32* t = px_[g->tex & 1]; float u0 = g->u0 * 256, v0 = g->v0 * 256, w = (g->u1 - g->u0) * 256, h = (g->v1 - g->v0) * 256;
    for (int px = (int)x; px < x + w * z; px++) for (int py = 0; py < h * z; py++) {
      int a = 0, r = 0, G = 0, b = 0; for (int i = 0; i < 4; i++) { float u = (px + .25f + (i & 1) * .5f - x) / z, v = (py + .25f + (i >> 1) * .5f) / z; if (u < 0 || u >= w || v >= h) continue; u32 c = t[((int)(v0 + v) & 255) * 256 + ((int)(u0 + u) & 255)]; int k = c >> 24; a += k; r += (c & 255) * k; G += (c >> 8 & 255) * k; b += (c >> 16 & 255) * k; }
      if (!a || px < 0 || px >= 320 || y0 + py < 0 || y0 + py >= 240) continue; mix(&b_[px * 240 + 239 - y0 - py], r / a * cr >> 8, G / a * cg >> 8, b / a * cb >> 8, a * 256 / 1020); }
    x += g->adv * gh_ * z; }
  return (int)x; }
// надпись стилем игры; al: 0 – от x, 1 – по центру x, 2 – до x вправо. Высота букв как в игре на половинном экране
static void say(int x, int y, int small, u16 col, int al, int maxx, const char* s) {
  if (!gn_) { text(al == 1 ? x - 60 : al == 2 ? x - 90 : x, y - 3, small ? .42f : .52f, col, maxx, s); return; }
  float z = small ? .42f : .5f; int w = (int)gwidth(z, s); gtext(al == 1 ? x - w / 2 : al == 2 ? x - w : x, y, z, col, maxx, s); }
#define WHITE RGB(248, 248, 248)
#define MUTE RGB(150, 144, 168)
static void shade(int x, int y, int w, int h, int r, int g, int b, int k) { for (int i = x; i < x + w; i++) for (int j = y; j < y + h; j++) mix(&b_[i * 240 + 239 - j], r, g, b, k); }
static float noise(float x, float y) { int a = (int)x, b = (int)y; float u = x - a, v = y - b, q[4]; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v); for (int i = 0; i < 4; i++) { u32 h = (a + (i & 1)) * 374761393u + (b + (i >> 1)) * 668265263u; h = (h ^ h >> 13) * 1274126177u; q[i] = ((h ^ h >> 16) & 1023) / 1023.f; } return (q[0] * (1 - u) + q[1] * u) * (1 - v) + (q[2] * (1 - u) + q[3] * u) * v; }
static void sky(void) {                                   // облачное небо, как за меню игры; считается один раз
  static u16* k_; if (!k_ && (k_ = malloc(sizeof b_))) for (int x = 0; x < 320; x++) for (int y = 0; y < 240; y++) { float n = .65f * noise(x / 90.f + 3, y / 70.f + 1) + .35f * noise(x / 34.f + 9, y / 30.f + 5), w = y / 240.f, a = n * 1.5f - .25f; if (a < 0) a = 0; if (a > 1) a = 1; int r = 96 + a * 100 + w * 46, g = 134 + a * 70 + w * 14, b = 200 + a * 25 - w * 50; k_[x * 240 + 239 - y] = RGB(r, g, b); }
  if (k_) memcpy(b_, k_, sizeof b_); else box(0, 0, 320, 240, RGB(110, 140, 190)); }
static void panel(const char* title) { sky(); shade(16, 4, 288, 200, 8, 10, 20, 256); shade(17, 5, 286, 198, 30, 40, 66, 184); say(160, 12, 0, WHITE, 1, 316, title); shade(0, 208, 320, 24, 24, 22, 22, 190); }
static void icon(int x, int y, int id, u16 c) { char t[4] = {0xEE, 0x80, 0x80 | id, 0}; if (gn_) gtext(x, y, .5f, c, 320, t); }
static void key(int x, int y, const char* s, int r, int g, int b) {      // кнопка консоли: кружок её цвета с буквой. Латинских заглавных в шрифте игры нет, буквы русские
  for (int i = 0; i < 18; i++) for (int j = 0; j < 18; j++) { float d = sqrtf((i - 8.5f) * (i - 8.5f) + (j - 8.5f) * (j - 8.5f)), a = 8.8f - d, l = 1.15f - j * .025f; if (a <= 0) continue; if (a > 1) a = 1; if (d > 7.4f) l *= .55f; u16* q = &b_[(x + i) * 240 + 239 - y - j]; int R = r * l, G = g * l, B = b * l; mix(q, R > 255 ? 255 : R, G > 255 ? 255 : G, B > 255 ? 255 : B, a * 256); }
  if (gn_) { int w = (int)gwidth(.46f, s); gtext(x + 9 - w / 2, y + 2, .46f, WHITE, 320, s); } else text(x + 4, y - 1, .5f, WHITE, 320, s); }
#define KEY_ICON_A(x, y) key(x, y, "А", 200, 44, 48)
#define KEY_ICON_B(x, y) key(x, y, "В", 206, 150, 24)
enum { UP = 5, DOWN = 6, RIGHT = 7, LEFT = 8, YES = 14, NO = 15 };
// ---- чем занят нижний экран во время игры: 0 – заставка, 1 – камера и две кнопки, 2 – выключен. Выбор лежит в screen.txt, второе число – правый стик, третье – кадр на весь экран (нет его – да)
#define MODS_DIR "/3ds/" GAME_ID "/mods"
#define SCR GAME_DIR "/screen.txt"
int ui_scr, ui_cst; extern int gfx_wide; u32 ui_keys; static int tz_, sx_, sy_; static const char* SN[3] = {"сведения", "камера", "выключен"};
static const char *CN[2] = {"камера", "клавиши"}, *CA[2] = {"Второй джойстик плавно крутит камеру", "Shift и Ctrl (для режима клавиатуры)"};      // ui_cst
static const char* SA[3] = {"Здоровье, шлемы, римляне, кадры и моды", "Палец крутит камеру, кнопки 11 и 12", "Бережёт батарею. Касание – меню"};
static void light(int on) { static int off; if (on == !off || R_FAILED(gspLcdInit())) return; if (R_SUCCEEDED(on ? GSPLCD_PowerOnBacklight(GSPLCD_SCREEN_BOTTOM) : GSPLCD_PowerOffBacklight(GSPLCD_SCREEN_BOTTOM))) off = !on; gspLcdExit(); }
static void hook(APT_HookType t, void* p) { static int play; if (t == APTHOOK_ONRESTORE || t == APTHOOK_ONWAKEUP) { if (play) light(0); } else { if (t != APTHOOK_ONEXIT) play = ui_scr == 2 && !tz_; light(1); } }      // меню HOME и сон – с подсветкой
static void scr_load(void) { static aptHookCookie ck; static int once; if (once) return; once = 1; aptHook(&ck, hook, 0); FILE* f = fopen(SCR, "r"); if (f) { int c = 0, w = 1; if (fscanf(f, "%d %d %d", &ui_scr, &c, &w) < 1 || ui_scr < 0 || ui_scr > 2) ui_scr = 0; ui_cst = !!c; gfx_wide = !!w; fclose(f); } else gfx_wide = 1; }
static void scr_set(int v, int c) { ui_scr = v; ui_cst = c; FILE* f = fopen(SCR, "w"); if (!f) { LOG("не записан %s", SCR); return; } fprintf(f, "%d %d %d\n", v, c, gfx_wide); fclose(f); }
#define PADH 146                                           // выше – камера, ниже – кнопки, в самом низу – меню
int ui_touch(int held, int x, int y) {                    // раз в кадр; 1 – открыть меню. Биты ui_keys: 0 и 1 – кнопки, 2..5 – камера влево, вправо, вверх, вниз, пока палец сдвинут от места касания
  if (!held) { tz_ = 0; ui_keys = 0; return 0; }
  if (!tz_) { if (ui_scr != 1 || y >= 206) { tz_ = 4; return 1; } tz_ = y < PADH ? 1 : x < 160 ? 2 : 3; sx_ = x; sy_ = y; }
  if (tz_ == 1) { int x1 = x - sx_, y1 = y - sy_; ui_keys = (x1 < -12) << 2 | (x1 > 12) << 3 | (y1 < -12) << 4 | (y1 > 12) << 5; }
  else if (tz_ < 4) ui_keys = 1u << (tz_ - 2); return 0; }      // 4 – этим касанием меню уже открывали, ждём, пока палец уберут
void ui_wake(void) { light(1); }
enum { IL = 6 }; static u16* bg_; static char il_[IL][96]; void ui_info(void);
void ui_idle(void) {
  scr_load(); ui_keys = 0; if (!px_[0]) ui_font_load(); if (ui_scr == 2) { box(0, 0, 320, 240, 0); show(); light(0); return; }
  light(1); sky(); shade(0, 0, 320, 240, 0, 0, 0, 170); shade(0, 208, 320, 24, 24, 22, 22, 190);
  if (gfx_hold) { say(160, 96, 0, RGB(200, 200, 208), 1, 316, GAME_NAME); say(160, 213, 0, MUTE, 1, 316, "Загрузка..."); }      // касания игра пока не слышит
  else if (ui_scr == 1) { shade(8, 8, 304, PADH - 12, 150, 170, 210, 46); shade(8, PADH, 148, 54, 150, 170, 210, 70); shade(164, PADH, 148, 54, 150, 170, 210, 70); icon(60, 64, LEFT, MUTE); icon(244, 64, RIGHT, MUTE); icon(152, 24, UP, MUTE); icon(152, 108, DOWN, MUTE); say(160, 66, 0, RGB(200, 200, 208), 1, 316, "Камера"); say(82, PADH + 20, 0, RGB(200, 200, 208), 1, 156, "Кнопка 11"); say(238, PADH + 20, 0, RGB(200, 200, 208), 1, 312, "Кнопка 12"); say(160, 213, 0, MUTE, 1, 316, "Коснитесь: меню"); }
  else if (*dlc_note[0]) { say(160, 60, 0, WHITE, 1, 316, dlc_note[0]); say(160, 100, 0, RGB(200, 200, 208), 1, 316, dlc_note[1]); say(160, 126, 0, RGB(200, 200, 208), 1, 316, dlc_note[2]); say(160, 213, 0, MUTE, 1, 316, "Коснитесь: меню"); }
  else say(160, 213, 0, MUTE, 1, 316, "Коснитесь: меню");
  if (!bg_ && !gfx_hold) bg_ = malloc(sizeof b_); if (bg_) memcpy(bg_, b_, sizeof b_); memset(il_, 0, sizeof il_); show(); ui_info(); }
// Сведения во время игры. Обновляются раз в секунду, перерисовываются только изменившиеся строки
void ui_info(void) {
  static u64 t; u64 now = svcGetSystemTick(); if (ui_scr || gfx_hold || !bg_ || *il_[0] && now - t < SYSCLOCK_ARM11) return; t = now;
  static const char* const LV[] = {"", "Галлия", "Нормандия", "Греция", "Гельвеция", "Египет", "Рим"}; extern int gfx_fps; char l[IL][96] = {{0}}; int v[5], in = game_info(v), dlc = !!*dlc_note[0], y = dlc ? 3 : 0;
  if (!dlc) snprintf(l[0], 96, "%s", in && v[0] < 7 ? LV[v[0]] : GAME_NAME); else strcpy(l[0], " ");
  if (in) { snprintf(l[1], 96, "Здоровье: %d из %d", v[1], 5 * v[2]); snprintf(l[2], 96, "Шлемы: %d", v[3]); if (v[4] > 0 && v[4] < 1000) snprintf(l[3], 96, "Осталось римлян: %d", v[4]); }
  snprintf(l[4], 96, "Кадров в секунду: %d", gfx_fps); int n = 0, k = 0; char* m = l[5]; for (int i = 0; i < mod_n; i++) if (mods_active(i)) { if (++k > 2) continue; n += snprintf(m + n, 96 - n, "%s%s", k > 1 ? ", " : "Моды: ", mod_[i].name); if (n > 95) n = 95; } if (!k) strcpy(m, "Моды: нет"); else if (k > 2) snprintf(m, 96, "Модов включено: %d", k);
  int dirty = 0; (void)y; for (int i = 0; i < IL; i++) { if (!strcmp(l[i], il_[i]) || dlc && !i) { if (dlc && !i) strcpy(il_[0], " "); continue; } strcpy(il_[i], l[i]); dirty = 1; int Y = dlc ? 134 + (i - 1) * 15 : 22 + i * 30, h = dlc ? 15 : 24; if (dlc && Y + h > 208) continue;
    for (int x = 0; x < 320; x++) memcpy(&b_[x * 240 + 240 - Y - h], &bg_[x * 240 + 240 - Y - h], 2 * h); say(160, Y + (dlc ? 0 : 3), dlc, i ? RGB(200, 200, 208) : WHITE, 1, 316, l[i]); }
  if (dirty) show(); }
void ui_lines(const char* title, char (*l)[200], int n, int first, const char* foot) {      // последние строки журнала, когда игра остановилась
  light(1); panel(title); for (int i = 0; i < n; i++) text(24, 32 + i * 17, .4f, FG, 298, l[(first + i) % n]); say(160, 213, 0, WHITE, 1, 316, foot); show(); }
#define VIS 5                                              // строк на экране
#define RH 28
#define Y0 36
static int kind(int k, int n, int lock) {                 // строки меню: 0 – мод, 1 – замок, 2 – «всё как в оригинале», 3 – кадр на весь экран, 4 – нижний экран, 5 – правый стик, 6 – строки нет
  if (k < n) return 0; k -= n; if (lock && !k--) return 1; if (n && !k--) return 2; return k > 2 ? 6 : 3 + k; }
static void keys_line(const char* no) { icon(10, 213, UP, WHITE); icon(26, 213, DOWN, WHITE); say(44, 213, 0, WHITE, 0, 104, "Выбор"); KEY_ICON_A(108, 211); say(128, 213, 0, WHITE, 0, 212, "Принять"); if (no) { KEY_ICON_B(220, 211); say(240, 213, 0, WHITE, 0, 316, no); } }
static void draw(void) {
  int r[MODS], n = mods_rows(r), lock = mods_locked() > 0, all = n + lock + !!n + 3; panel("Моды и экран"); const char* about = "Изменения – после загрузки уровня";
  if (!n && !lock) { say(160, 124, 0, WHITE, 1, 304, "Модов нет"); say(160, 148, 1, MUTE, 1, 304, "Игра идёт как в оригинале"); say(160, 164, 1, MUTE, 1, 304, "Папка модов: " MODS_DIR); }
  for (int i = 0; i < VIS && top_ + i < all; i++) { int k = top_ + i, y = Y0 + i * RH, t = kind(k, n, lock); u16 c = k == sel_ ? WHITE : MUTE;
    if (t == 3) { say(30, y + 6, 0, c, 0, 262, "Адаптивное разрешение"); icon(272, y + 6, gfx_wide ? YES : NO, c); if (!gn_) say(262, y + 6, 0, c, 0, 304, gfx_wide ? "да" : "нет"); if (k == sel_) about = gfx_wide ? "Камера видит шире, полос по бокам нет" : "Кадр 4:3 с полосами, как в оригинале"; continue; }
    if (t > 3) { int st = t == 5; say(30, y + 6, 0, c, 0, 170, st ? "Правый стик" : "Нижний экран"); icon(166, y + 6, LEFT, c); say(186, y + 6, 0, c, 0, 279, st ? CN[ui_cst] : SN[ui_scr]); icon(280, y + 6, RIGHT, c); if (k == sel_) about = st ? CA[ui_cst] : SA[ui_scr]; continue; }
    if (t == 2) { say(160, y + 6, 0, c, 1, 300, "Всё как в оригинале"); if (sel_ == k) about = "Выключить все моды"; continue; }
    if (t == 1) { say(30, y + 6, 0, c, 0, 300, "Дополнения закрыты"); if (sel_ == k) about = "Откроются после финала игры"; continue; }
    int f = r[k], cur = mods_cur(f); const Mod* m = &mod_[cur >= 0 ? cur : f];
    if (*m->group) { say(30, y + 6, 0, c, 0, 150, m->group); icon(150, y + 6, LEFT, c); say(172, y + 6, 0, c, 0, 278, cur < 0 ? "оригинал" : m->name); icon(280, y + 6, RIGHT, c); }
    else { say(30, y + 6, 0, c, 0, 262, m->name); icon(272, y + 6, cur < 0 ? NO : YES, c); if (!gn_) say(262, y + 6, 0, c, 0, 304, cur < 0 ? "нет" : "да"); }
    if (k == sel_ && *m->about) about = m->about; }
  if (top_) icon(153, 25, UP, WHITE); if (top_ + VIS < all) icon(153, Y0 + VIS * RH - 4, DOWN, WHITE);
  say(160, 186, 1, RGB(196, 190, 170), 1, 300, about); keys_line("Назад"); show(); }
int ui_step(u32 down, int tx, int ty) {                   // одно нажатие; 1 – закрыть меню
  int r[MODS], n = mods_rows(r), lock = mods_locked() > 0, all = n + lock + !!n + 3, hit = -1; if (down & (KEY_B | KEY_START)) return 1;
  if (down & KEY_TOUCH) { if (ty >= 206) { if (tx >= 214) return 1; if (tx >= 104) hit = sel_; } else if (ty >= Y0 && ty < Y0 + VIS * RH && top_ + (ty - Y0) / RH < all) hit = sel_ = top_ + (ty - Y0) / RH; }
  if (down & KEY_DOWN) sel_ = (sel_ + 1) % all; if (down & KEY_UP) sel_ = (sel_ + all - 1) % all; if (sel_ < top_) top_ = sel_; if (sel_ >= top_ + VIS) top_ = sel_ - VIS + 1; if (down & KEY_A) hit = sel_;
  switch (hit < 0 ? 6 : kind(hit, n, lock)) { case 0: mods_next(r[hit]); break; case 2: mods_reset(); break; case 3: gfx_wide = !gfx_wide; scr_set(ui_scr, ui_cst); break; case 4: scr_set((ui_scr + 1) % 3, ui_cst); break; case 5: scr_set(ui_scr, !ui_cst); } draw(); return 0; }
// ---- выбор кампании до запуска игры: только если дополнение установлено и открыто
static int pick_step(u32 down, int tx, int ty) {          // 0 – ещё выбирает, иначе номер строки + 1: 1 – основная игра
  int r[MODS], n = mods_camps(r) + 1, hit = -1; if (down & KEY_TOUCH) { if (ty >= 206) { if (tx >= 104) hit = sel_; } else if (ty >= Y0 && ty < Y0 + VIS * RH && top_ + (ty - Y0) / RH < n) hit = sel_ = top_ + (ty - Y0) / RH; }
  if (down & KEY_DOWN) sel_ = (sel_ + 1) % n; if (down & KEY_UP) sel_ = (sel_ + n - 1) % n; if (sel_ < top_) top_ = sel_; if (sel_ >= top_ + VIS) top_ = sel_ - VIS + 1; if (down & (KEY_A | KEY_START)) hit = sel_;
  static int up = -2; int m = sel_ ? r[sel_ - 1] : -1; if (!down || m != up) pic_camp(up = m);
  panel("Во что играем"); for (int i = 0; i < VIS && top_ + i < n; i++) { int k = top_ + i, y = Y0 + i * RH; u16 c = k == sel_ ? WHITE : MUTE; if (k == sel_) icon(30, y + 6, RIGHT, c); say(50, y + 6, 0, c, 0, 300, k ? mod_[r[k - 1]].name : "Основная игра"); }
  say(160, 186, 1, RGB(196, 190, 170), 1, 300, sel_ ? mod_[r[sel_ - 1]].about : "Без изменений, как на диске"); keys_line(0); show(); return hit + 1; }
void ui_pick(void) {                                      // основная игра стоит первой: просто A – и всё как раньше
  int r[MODS], n = mods_camps(r), g = 0; if (!n) return; scr_load(); light(1); if (!px_[0]) ui_font_load(); top_ = sel_ = 0; pick_step(0, 0, 0);
  while (!g && plat_alive()) { hidScanInput(); touchPosition t; hidTouchRead(&t); u32 d = hidKeysDown(); if (d) g = pick_step(d, t.px, t.py); gspWaitForVBlank(); }
  if (!g && aptShouldClose()) plat_exit(0);      // игру закрыли прямо в окне выбора
  if (g > 1) mods_campaign(mod_[r[g - 2]].id); top_ = sel_ = 0; for (int i = 0; i < 120 && plat_alive(); i++) { hidScanInput(); if (!hidKeysHeld()) break; gspWaitForVBlank(); } }
int ui_auto;                                              // для проверки: закрыть меню через столько кадров
void ui_menu(void) {
  light(1); mods_load(); top_ = sel_ = 0; ui_step(0, 0, 0); while (plat_alive()) { hidScanInput(); touchPosition t; hidTouchRead(&t); u32 d = hidKeysDown(); if (d && ui_step(d, t.px, t.py) || ui_auto && !--ui_auto) break; gspWaitForVBlank(); }
  for (int i = 0; i < 120 && plat_alive(); i++) { hidScanInput(); if (!hidKeysHeld()) break; gspWaitForVBlank(); } }      // кнопка, закрывшая меню, до игры не доходит
static int bad_, all_; void mods_test_make(int make);
static void ok(const char* n, int got, int want) { all_++; int e = got != want; bad_ += e; LOG("%s %s: %d, надо %d", e ? "ОШИБКА" : "верно", n, got, want); }
void ui_shot(const char* n) {                         // читаем с самого экрана, а не из заготовки
  u8* f = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, 0, 0); u32 z = 54 + 320 * 240 * 3; u8* o = calloc(1, z); if (!o) return; o[0] = 'B'; o[1] = 'M'; memcpy(o + 2, &z, 4); o[10] = 54; o[14] = 40; o[18] = 320 & 255; o[19] = 1; o[22] = 240; o[26] = 1; o[28] = 24;
  for (int y = 0; y < 240; y++) for (int x = 0; x < 320; x++) { u16 c = ((u16*)f)[x * 240 + y]; u8* d = o + 54 + (y * 320 + x) * 3; d[0] = (c & 31) << 3; d[1] = (c >> 5 & 63) << 2; d[2] = c >> 11 << 3; }
  char p[96]; snprintf(p, sizeof p, GAME_DIR "/%s.bmp", n); FILE* q = fopen(p, "wb"); if (q) { fwrite(o, 1, z, q); fclose(q); } free(o); }
int plat_pad(Pad* p); extern s16 cst_test[3]; extern u32 held_test; extern int pad_mode;
void ui_test(void) {
  scr_load(); int was = ui_scr, wasc = ui_cst; ui_scr = 0; ui_cst = 1;
  CFNT_s* F = fontGetSystemFont(); static const char* L = "АБЯабяёЁ:–"; int miss = 0; for (const char* s = L; *s;) miss += glyph(F, code(&s)) == F->finf.alterCharIndex; ok("русские буквы есть в шрифте", miss, 0);
  ok("шрифт игры прочитан", ui_font_load() > 0, 1); const char* A = "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабя0123456789 xxl.,:-()/"; int none = 0; for (const char* q = A; *q;) none += gglyph(code(&q)) < 0; ok("все буквы есть в шрифте игры", none, 0);
  panel("Буквы"); say(24, 40, 0, WHITE, 0, 304, "АБВГДЕЁЖЗИЙКЛМ"); say(24, 64, 0, WHITE, 0, 304, "НОПРСТУФХЦЧШЩ"); say(24, 88, 0, WHITE, 0, 304, "ЪЫЬЭЮЯ 0123456789"); say(24, 112, 1, MUTE, 0, 304, "Съешь же ещё этих мягких булок"); show(); ui_shot("ui_abc");
  static char ln[2][200] = {"  1.234 первая строка журнала", "  2.345 вторая: Module 1"}; ui_lines("Игра остановилась", ln, 2, 0, "START – выход"); ui_shot("ui_stop"); ui_idle(); ui_shot("ui_idle"); int keep = mod_n; mod_n = 0; top_ = sel_ = 0; ui_step(0, 0, 0); ui_shot("ui_empty"); { int w = gfx_wide, v = -1; ui_step(KEY_TOUCH, 100, 50); ok("галочка «Адаптивное разрешение»", gfx_wide, !w); ui_shot("ui_wide"); FILE* q = fopen(SCR, "r"); if (q) { fscanf(q, "%*d %*d %d", &v); fclose(q); } ok("галочка записана", v, !w); ui_step(KEY_TOUCH, 100, 50); ok("и возвращается", gfx_wide, w); } ui_step(KEY_TOUCH, 100, 78); ok("без модов экран настраивается", ui_scr, 1); scr_set(0, 1); ok("пустое меню закрывается", ui_step(KEY_TOUCH, 250, 218), 1); mod_n = keep;
  mods_test_make(1); top_ = sel_ = 0; u64 t = svcGetSystemTick(); ui_step(0, 0, 0); LOG("меню рисуется %.1f мс", (svcGetSystemTick() - t) / CPU_TICKS_PER_MSEC); ui_shot("ui_off"); ok("при открытии всё выключено", mods_cur(0) + mods_cur(1) + mods_cur(2), -3);
  ui_step(KEY_TOUCH, 100, 50); ok("касание включает мод", mod_[0].on, 1); ui_step(KEY_TOUCH, 100, 106); ok("касание меняет голоса", mod_[2].on, 1); ui_shot("ui_on"); ui_step(KEY_TOUCH, 100, 190); ui_step(KEY_TOUCH, 50, 218); ok("пустое место не нажимается", mods_cur(0) + mods_cur(1) + mods_cur(2), 0 - 1 + 2);
  ui_step(KEY_UP, 0, 0); ui_step(KEY_A, 0, 0); ok("кнопками: второй мод", mod_[1].on, 1); ok("крестик не закрывает", ui_step(KEY_DOWN, 0, 0), 0); ui_step(KEY_TOUCH, 100, 134); ok("всё как в оригинале", mods_cur(0) + mods_cur(1) + mods_cur(2), -3); ok("B закрывает", ui_step(KEY_B, 0, 0), 1); ok("кнопка «Назад»", ui_step(KEY_TOUCH, 250, 218), 1);
  top_ = sel_ = 0; ui_step(KEY_UP, 0, 0); ui_step(KEY_A, 0, 0); ok("правый стик: геймпад", ui_cst, 0); ui_shot("ui_stick"); ui_step(KEY_A, 0, 0); ok("правый стик: камера", ui_cst, 1); ui_step(KEY_UP, 0, 0); ui_step(KEY_A, 0, 0); ok("нижний экран: камера", ui_scr, 1); ui_shot("ui_screen"); int v = -1; FILE* q = fopen(SCR, "r"); if (q) { fscanf(q, "%d", &v); fclose(q); } ok("выбор записан", v, 1); ui_idle(); ui_shot("ui_pad");
  Pad p; static u8 k[256]; 
#define CAM(n, held, x, y, l, r, u, d) memset(k, 0, 256); ui_touch(held, x, y); plat_keys(k); ok(n, !!k[42] | !!k[54] << 1 | !!k[29] << 2 | !!k[157] << 3, l | r << 1 | u << 2 | d << 3)
  ok("палец на камере не открывает меню", ui_touch(1, 100, 70), 0); CAM("на месте камера стоит", 1, 100, 70, 0, 0, 0, 0); CAM("вправо", 1, 145, 70, 0, 1, 0, 0); CAM("влево и вверх", 1, 60, 34, 1, 0, 1, 0); CAM("вниз", 1, 100, 100, 0, 0, 0, 1); CAM("палец ушёл на строку меню – крутит дальше", 1, 300, 230, 0, 1, 0, 1); CAM("отпустил – остановилась", 0, 0, 0, 0, 0, 0, 0);
  memset(&p, 0, sizeof p); ui_touch(1, 50, 170); plat_pad(&p); ok("кнопка 11", p.b, 1 << 10); ui_touch(0, 0, 0); memset(&p, 0, sizeof p); ui_touch(1, 250, 170); plat_pad(&p); ok("кнопка 12", p.b, 1 << 11); ui_touch(0, 0, 0); ok("нижняя строка открывает меню", ui_touch(1, 60, 220), 1); ok("то же касание второй раз не открывает", ui_touch(1, 60, 220), 0); ui_touch(0, 0, 0);
  scr_set(2, 1); ui_idle(); ui_shot("ui_dark"); ok("выключен: касание открывает меню", ui_touch(1, 100, 70), 1); ui_touch(0, 0, 0); scr_set(0, 1); ui_idle(); ok("обычный: касание открывает меню", ui_touch(1, 100, 70), 1); ui_touch(0, 0, 0);
#define CST(n, x, y, l, r, u, d) memset(k, 0, 256); cst_test[0] = x; cst_test[1] = y; cst_test[2] = 1; plat_keys(k); ok(n, !!k[42] | !!k[54] << 1 | !!k[29] << 2 | !!k[157] << 3, l | r << 1 | u << 2 | d << 3)
  { static const struct { u32 k; int play, menu; const char* n; } B[] = {{KEY_A, 1, 0, "A: удар, в меню подтвердить"}, {KEY_B, 0, 3, "B: прыжок, в меню отменить"}, {KEY_Y, 2, 1, "Y: действие"}, {KEY_X, 3, 2, "X: действие"}};
    #define PB(m, k) (pad_mode = m, held_test = k, memset(&p, 0, sizeof p), plat_pad(&p), p.b)
    PB(0, 0); for (int i = 0; i < 4; i++) { ok(B[i].n, PB(0, B[i].k), 1 << B[i].menu); PB(0, 0); PB(1, 0); ok(B[i].n, PB(1, B[i].k), 1 << B[i].play); PB(1, 0); PB(0, 0); }
    PB(0, KEY_B); ok("закрыли паузу на B: прыжка нет", PB(1, KEY_B), 0); PB(1, 0); ok("нажали снова: прыжок", PB(1, KEY_B), 1); held_test = 0; pad_mode = -1; }
  CST("стик в покое", 6, -5, 0, 0, 0, 0); CST("стик вправо", 140, 10, 0, 1, 0, 0); CST("стик влево", -70, 0, 1, 0, 0, 0); CST("стик вверх", 8, 130, 0, 0, 1, 0); CST("стик вниз и вправо", 100, -100, 0, 1, 0, 1); memset(&p, 0, sizeof p); plat_pad(&p); ok("игра не получает стик дважды", p.rx | p.ry, 0);
  ui_cst = 0; CST("режим «геймпад»: клавиш нет", 140, 0, 0, 0, 0, 0); memset(&p, 0, sizeof p); plat_pad(&p); ok("режим «геймпад»: стик как был", p.rx, 1000); cst_test[2] = 0; scr_set(was, wasc);
  // замок и выбор кампании
  top_ = sel_ = 0; ok("выбор: ничего не нажато", pick_step(0, 0, 0), 0); ui_shot("ui_pick1"); void film_snap(const char*); film_snap("top_pick1"); ok("выбор: A – основная игра", pick_step(KEY_A, 0, 0), 1); ok("выбор: вниз", pick_step(KEY_DOWN, 0, 0), 0); ui_shot("ui_pick2"); film_snap("top_pick2"); ok("выбор: A – дополнение", pick_step(KEY_A, 0, 0), 2); ok("выбор: касание", pick_step(KEY_TOUCH, 100, 45), 1); ok("выбор: B не закрывает", pick_step(KEY_B, 0, 0), 0);
  mods_open = 0; top_ = sel_ = 0; ui_step(0, 0, 0); ui_step(KEY_DOWN, 0, 0); ui_shot("ui_lock"); ui_step(KEY_A, 0, 0); int on = 0; for (int i = 0; i < mod_n; i++) on += mod_[i].on; ok("строка замка ничего не включает", on, 0); ui_step(KEY_UP, 0, 0); ui_step(KEY_A, 0, 0); ok("под замком голоса включаются", mods_cur(2), 2); ui_step(KEY_DOWN, 0, 0); ui_step(KEY_DOWN, 0, 0); ui_step(KEY_A, 0, 0); ok("под замком сброс работает", mods_cur(2), -1);
  mods_test_make(0); int open = mods_open; mods_open = 1; top_ = sel_ = 0; ui_step(0, 0, 0); ui_shot("ui_own1"); for (int i = 0; i < 6; i++) ui_step(KEY_DOWN, 0, 0); ui_shot("ui_own2"); mods_open = open; LOG("меню: проверок %d, ошибок %d", all_, bad_); }
