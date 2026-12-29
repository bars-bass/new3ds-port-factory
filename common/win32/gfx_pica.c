// Рисующая часть для New 3DS (citro3d). Память игры целиком лежит в linear, поэтому видеочип читает буферы вершин прямо из неё.
#include <3ds.h>
#include <citro3d.h>
#include <malloc.h>
#include "gfx.h"
#include "snd.h"
#include "gfx_pica_shbin.h"
#include "gfx_fast_shbin.h"
#include "film_shbin.h"
#define M_ARGB(v, opaque) ((v) >> 8 | ((opaque) ? 0xff000000u : (v) << 24))
#define XFER (GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8))
#define RING (2 << 20)
typedef struct { C3D_Tex t; u32 gen, obj; int ok; C3D_RenderTarget* rt; } Tex;
#define NT 2048
static Tex tx_[NT]; static u32 txhint_ = 1; static struct { void* p; C3D_RenderTarget* rt; u32 fr; } dead_[1024]; static u32 deadn_;
extern volatile int plat_at; static C3D_RenderTarget* top_; static C3D_Tex white_; static shaderProgram_s pr_, fpr_; static DVLB_s *dv_, *fdv_; static int fu_wvp_ = -1, fast_on_; static u32 clr_m_, clr_c_, clr_z_; static C3D_FogLut fog_; static float fogk_[4]; static int inited_, inframe_; static u32 bw_, bh_; static float sx_, sy_; static int ox_, oy_;
static u8 *ring_[2], *ext_[2][4]; static u32 rp_, xi_, ri_, fr_; static u32 cur_, low_ = ~0u;      // low_ – наименьший остаток linear, для журнала
enum { U_WVP, U_WORLD, U_UV0, U_UV1, U_VPS, U_VPO, U_MD, U_MA, U_ME, U_AC, U_SEL, U_LP, U_LC, U_LA, U_NL, U_RHW, U_LIT, U_ANY, U_NORM, U_WV, U_G0, U_G1, U_FLAT, U_GEN0, U_GEN1, U_GEN, U_N };
static int u_[U_N]; static const char* const un_[] = {"wvp", "world", "uvm0", "uvm1", "vpScale", "vpOff", "matDiff", "matAmb", "matEmi", "ambCol", "srcSel", "lpos", "lcol", "latt", "nLights", "isRhw", "isLit", "anyLight", "normN", "wv", "gsel0", "gsel1", "isFlat", "gen0", "gen1", "anyGen"};
typedef struct { C3D_RenderTarget* t; int flat, w, h, ox, oy; float sx, sy; } Tg; static Tg g_;      // куда рисуем: экран (повёрнут) или текстура
static inline float num(float f) { return f == f ? f : 0; }      // не-число в командах тоже вешает видеочип
#define V4(i, a, b, c, d) C3D_FVUnifSet(GPU_VERTEX_SHADER, i, num(a), num(b), num(c), num(d))
// 3D: оба глаза лежат в одном высоком буфере (левый выше), поэтому второй глаз – это только другое окно и сдвиг, без смены цели. Ползунок в нуле – рисуется один глаз, как в оригинале.
static C3D_RenderTarget* eye_[3]; static int st_, wd_, cur_eye_, chg_ = 1, vw_[4], sw_[5], pm_; static float sh_, wx_[4], ww_[4], vo_[2]; float gfx_deep = .015f, gfx_conv = 5; int gfx_auto = 1, gfx_sharp = 1; static float conv_ = 5;      // сдвиг дали в долях полуэкрана; расстояние до плоскости экрана; gfx_sharp – 800x240 в 2D (gfxSetWide)
static inline int scrw(void) { return wd_ ? 800 : 400; }
static void bind_prog(int fast) { if (fast != fast_on_) { fast_on_ = fast; C3D_BindProgram(fast ? &fpr_ : &pr_); d3.dirty |= DX; chg_ = 1; } }
static void eye(int e) {                                  // окно и сдвиг для глаза; pm_: 0 – плоская картинка, 1 – объёмная сцена, 2 – свои точки экрана с глубиной
  int two = st_ && !g_.flat, o = two && !e ? 400 : 0; float s = two ? e ? sh_ : -sh_ : 0; cur_eye_ = e; chg_ = 0; C3D_SetViewport(vw_[0], vw_[1] + o, vw_[2], vw_[3]);
  if (sw_[4]) C3D_SetScissor(GPU_SCISSOR_NORMAL, sw_[0], sw_[1] + o, sw_[2], sw_[3] + o); else C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
  if (pm_ == 1) V4(fast_on_ ? fu_wvp_ : u_[U_WVP], wx_[0] + s * ww_[0], wx_[1] + s * ww_[1], wx_[2] + s * ww_[2], wx_[3] + s * (ww_[3] - conv_)); else V4(u_[U_VPO], vo_[0] + (pm_ == 2 ? s : 0), vo_[1], pm_ == 2 ? -s * conv_ : 0, 0); }
static void window(int x, int y, int w, int h) { vw_[0] = x; vw_[1] = y; vw_[2] = w; vw_[3] = h; chg_ = 1; }
static void cut(int on, int x0, int y0, int x1, int y1) { sw_[0] = x0; sw_[1] = y0; sw_[2] = x1; sw_[3] = y1; sw_[4] = on; chg_ = 1; }
#define EYES(draw) do { if (chg_) eye(cur_eye_); draw; if (st_ && !g_.flat) { eye(!cur_eye_); draw; } } while (0)      // следующий вызов начнёт с того глаза, на котором закончил этот
static void selftest(void);
extern int gfx_wide; static int wide_;                          // «адаптивное разрешение»: кадр игры на весь экран. Камеру под него расширяет cheats.c, плоское остаётся в середине 4:3
static void fit(void) {                                   // иначе пропорции оригинала, по краям чёрное
  int W = scrw(); float k = W / 400.f; wide_ = gfx_wide; sx_ = (float)W / bw_; sy_ = 240.f / bh_;
  if (!wide_) { sx_ = sy_ * k; if (bw_ * sx_ > W) { sx_ = (float)W / bw_; sy_ = sx_ / k; } }
  ox_ = (int)(W - bw_ * sx_) / 2; oy_ = (int)(240 - bh_ * sy_) / 2; }
void gfx_init(u32 w, u32 h) {
  bw_ = w; bh_ = h; fit();
  if (inited_) return; inited_ = 1; C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 4);
  if (!(top_ = C3D_RenderTargetCreate(240, 800, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8))) LOG("нет видеопамяти под кадр");
  for (int i = 0; i < 2; i++) { eye_[i] = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, -1); C3D_RenderTargetSetOutput(eye_[i], GFX_TOP, i ? GFX_RIGHT : GFX_LEFT, XFER); vramFree(eye_[i]->frameBuf.colorBuf); eye_[i]->ownsColor = false; eye_[i]->frameBuf.colorBuf = (u8*)top_->frameBuf.colorBuf + i * 240 * 400 * 4; }
  eye_[2] = C3D_RenderTargetCreate(240, 800, GPU_RB_RGBA8, -1); vramFree(eye_[2]->frameBuf.colorBuf); eye_[2]->ownsColor = false; eye_[2]->frameBuf.colorBuf = top_->frameBuf.colorBuf;
  FILE* f3 = fopen(GAME_DIR "/3d.txt", "r"); if (f3) { float a_, b_; if (fscanf(f3, "%f %f", &a_, &b_) == 2 && a_ >= 0 && a_ <= 100 && b_ > 0) { gfx_deep = a_ / 200; gfx_conv = b_; gfx_auto = 0; } fclose(f3); }      // точек сдвига дали на глаз, расстояние до плоскости экрана
  dv_ = DVLB_ParseFile((u32*)gfx_pica_shbin, gfx_pica_shbin_size); shaderProgramInit(&pr_); shaderProgramSetVsh(&pr_, &dv_->DVLE[0]);
  for (int i = 0; i < U_N; i++) if ((u_[i] = shaderInstanceGetUniformLocation(pr_.vertexShader, un_[i])) < 0) LOG("шейдер: нет %s", un_[i]);
  fdv_ = DVLB_ParseFile((u32*)gfx_fast_shbin, gfx_fast_shbin_size); shaderProgramInit(&fpr_); shaderProgramSetVsh(&fpr_, &fdv_->DVLE[0]);
  fu_wvp_ = shaderInstanceGetUniformLocation(fpr_.vertexShader, "wvp");
  if (C3D_TexInitVRAM(&white_, 8, 8, GPU_RGBA8) || C3D_TexInit(&white_, 8, 8, GPU_RGBA8)) { memset(white_.data, 0xff, 8 * 8 * 4); C3D_TexFlush(&white_); }
  for (int i = 0; i < 2; i++) if (!(ring_[i] = linearAlloc(RING))) LOG("нет памяти под буфер кадра");
  selftest(); }
// Режим SYNCDRAW ждёт следующего обновления экрана всегда, даже если кадр уже опоздал: в среднем это полобновления, 8 мс впустую. Поэтому ждём только видеочип, а перед показом проверяем,
// что после прошлого показа обновление уже было (vsync): иначе новый кадр лёг бы в буфер, который ещё на экране
static u32 vb_; static void vsync(void) { u64 t = svcGetSystemTick(); while (C3D_FrameCounter(0) == vb_ && svcGetSystemTick() - t < SYSCLOCK_ARM11 / 20) gspWaitForVBlank(); }
int gfx_fps; static u64 twait_, tsum_, gsum_, tlast_; static u32 tmax_;
// Плоскость экрана ставится чуть дальше самого близкого в кадре: иначе при крупном плане (камера в шаге от героя) близкое разлетается между глазами и картинка распадается. Глубину берём из прошлого кадра, 96 точек левого глаза
static float pj_[2]; static void focus(void) {
  if (!gfx_auto) { conv_ = gfx_conv; return; } if (!st_ || !pj_[1]) return; static const u8 MX[8] = {0, 1, 4, 5, 16, 17, 20, 21}; const u32* p = top_->frameBuf.depthBuf; float v[96]; int n = 0;
  for (int i = 0; i < 12; i++) for (int k = 0; k < 8; k++) { u32 x = 239 - (24 + k * 27), y = 56 + i * 26, d = p[(y >> 3) * 1920 + (x >> 3) * 64 + MX[y & 7] * 2 + MX[x & 7]] & 0xffffff; float z = 1 - d / 16777215.f, w = pj_[1] / (z - pj_[0]); if (!d || !(w > .05f && w < 1e4f)) continue; int j = n++; while (j && v[j - 1] > w) { v[j] = v[j - 1]; j--; } v[j] = w; }
  if (n < 24) return; float q = v[n / 16] * 1.25f; if (q < .6f) q = .6f; if (q > 12) q = 12; conv_ = q > conv_ * 2 || q < conv_ * .5f ? q : conv_ + (q - conv_) * .08f; }      // смена плана – сразу, иначе плавно
// Бережливый режим: точки текстур лежат в памяти игры (она вся в linear), поэтому запас у моделей и текстур общий. Перед точками – адрес блока для gfree
extern int gfx_lean;                                      // сколько МБ у игры в бережливом режиме, 0 – обычный
static void* gtex(u32 n) { u32 p = galloc(n + 144); if (!p) return 0; u32 a = (p + 16 + 127) & ~127u; R32(a - 4) = p; return M + a; }
static void drop(void* q) { u32 p = (u32)q, g = (u8*)q - M; if (p >= 0x1F000000 && p < 0x1F600000) vramFree(q); else if (gfx_lean && g >= 0x400000 && g < 0x400000 + ((u32)gfx_lean << 20)) gfree(R32(g - 4)); else linearFree(q); }
// Неподвижные точки и индексы видеочип читает прямо из памяти игры, а рисует он ещё 20–50 мс после того, как кадр отдан. Игра в это время выгружает участок и грузит следующий: память освобождённых моделей
// заполняется новым, чип получает не-числа и встаёт (уровень 1, первый переход между участками). Поэтому такая память возвращается, только когда кадр, где она рисовалась, закончен. Эмулятор рисует сразу, там этого не видно
static struct { u32 p, n, fr; } gd_[4096]; static u32 gdn_;
static void drain(int all) { u32 k = 0, n = 0, b = 0; static int said; for (u32 i = 0; i < gdn_; i++) if (all || gd_[i].fr != fr_) { n++; b += gd_[i].n; gfree(gd_[i].p); } else gd_[k++] = gd_[i]; gdn_ = k; if (n && said < 12) { said++; LOG("выгрузка моделей: %u кусков, %u КБ ждали видеочип", n, b >> 10); } }
static void begin(void) {
  if (inframe_) return; inframe_ = 1; d3.dirty = ~0u; fr_++; ri_ ^= 1; rp_ = xi_ = 0; g_.t = 0; clr_m_ = 0;
  u32 k = 0; for (u32 i = 0; i < deadn_; i++) if (fr_ - dead_[i].fr > 2) { if (dead_[i].rt) C3D_RenderTargetDelete(dead_[i].rt); drop(dead_[i].p); } else dead_[k++] = dead_[i]; deadn_ = k;      // цель нельзя удалять внутри кадра
  float sl = osGet3DSliderState(); int st = sl > .02f && gfx_deep > 0;
#ifdef KAL_OLYMPIC
  extern int kal_play; static int menu_n_; if (kal_play) menu_n_ = 0; else if (menu_n_ < 15) menu_n_++;
  int wd = !st && gfx_sharp && (!kal_play && (wd_ || menu_n_ >= 15));      // в 3D-мире «Олимпийских игр» 400x240 вдвое быстрее, а меню чёткие 800x240 (без мигания на 1 кадр)
#else
  int wd = !st && gfx_sharp;
#endif
  sh_ = sl * gfx_deep;
  if (st != st_ || wd != wd_) { extern int gfx_hold; st_ = st; wd_ = wd; fit(); C3D_RenderTargetSetOutput(wd_ ? eye_[2] : eye_[0], GFX_TOP, GFX_LEFT, XFER); if (!gfx_hold) { if (st_) { gfxSetWide(false); gfxSet3D(true); } else { gfxSet3D(false); gfxSetWide(wd_ != 0); } }      // картинка загрузки плоская, одна на оба глаза
    LOG(st_ ? "3D включено (400x240 x2)" : wd_ ? "2D чёткий 800x240" : "2D обычный 400x240"); }
  plat_at = 1; u64 t0 = svcGetSystemTick(); C3D_FrameBegin(0); vb_ = C3D_FrameCounter(0); twait_ += svcGetSystemTick() - t0; plat_at = 0; if (gdn_) drain(0); if (wide_ != gfx_wide) fit(); focus(); top_->frameBuf.height = (st_ || wd_) ? 800 : 400; fast_on_ = 0; C3D_BindProgram(&pr_); }
static void bury(void* p, C3D_RenderTarget* rt) { if (deadn_ < 1024) { dead_[deadn_].p = p; dead_[deadn_].rt = rt; dead_[deadn_++].fr = fr_; } else LOG1("очередь освобождения полна"); }
#define EXT (1 << 20)                                     // тяжёлому кадру (Unfair XXL, уровень 6) двух мегабайт мало: берём добавочные куски, если память есть, и держим до выхода
static void* ring(u32 n) {
  n = (n + 15) & ~15u; if (!xi_ && rp_ + n <= RING) { void* p = ring_[ri_] + rp_; rp_ += n; return p; } if (!xi_ || rp_ + n > EXT) { if (xi_ < 5) xi_++; rp_ = 0; }
  if (xi_ > 4 || n > EXT) { LOG1("буфер кадра мал: нужно ещё %u", n); return 0; } u8** e = &ext_[ri_][xi_ - 1];
  if (!*e) { if (linearSpaceFree() < 3u << 20 || !(*e = linearAlloc(EXT))) { LOG1("буфер кадра мал, а память кончилась: нужно ещё %u", n); return 0; } LOG("буфер кадра: добавлен кусок %u", xi_); }
  void* p = *e + rp_; rp_ += n; return p; }
static int use(u32 s); static void overlay(float x0, float y0, float x1, float y1, float z, u32 c, const float (*uv)[2]);
// ---- текстуры
static const u8 MX[8] = {0, 1, 4, 5, 16, 17, 20, 21};
static int isrt(u32 o);
static u32 rgba(u32 r, u32 g, u32 b, u32 a) { return r << 24 | g << 16 | b << 8 | a; }
static void dxtblk(const u8* s, u32 f, u32 o[16]) {       // -> RGBA8 PICA
  const u8* c = f == 0x31545844 ? s : s + 8; u32 a = c[0] | c[1] << 8, b = c[2] | c[3] << 8, r[4], g[4], l[4], al[4] = {255, 255, 255, 255};
#define X5(v) ((v) << 3 | (v) >> 2)
#define X6(v) ((v) << 2 | (v) >> 4)
  r[0] = X5(a >> 11); g[0] = X6(a >> 5 & 63); l[0] = X5(a & 31); r[1] = X5(b >> 11); g[1] = X6(b >> 5 & 63); l[1] = X5(b & 31);
  if (a > b || f != 0x31545844) { r[2] = (2 * r[0] + r[1]) / 3; g[2] = (2 * g[0] + g[1]) / 3; l[2] = (2 * l[0] + l[1]) / 3; r[3] = (r[0] + 2 * r[1]) / 3; g[3] = (g[0] + 2 * g[1]) / 3; l[3] = (l[0] + 2 * l[1]) / 3; }
  else { r[2] = (r[0] + r[1]) / 2; g[2] = (g[0] + g[1]) / 2; l[2] = (l[0] + l[1]) / 2; r[3] = g[3] = l[3] = al[3] = 0; }
  u32 ix; memcpy(&ix, c + 4, 4); u8 at[8]; u64 ai = 0;
  if (f == 0x35545844 || f == 0x34545844) { at[0] = s[0]; at[1] = s[1]; for (int i = 2; i < 8; i++) at[i] = s[0] > s[1] ? ((8 - i) * s[0] + (i - 1) * s[1]) / 7 : i < 6 ? ((6 - i) * s[0] + (i - 1) * s[1]) / 5 : i == 6 ? 0 : 255; for (int i = 0; i < 6; i++) ai |= (u64)s[2 + i] << 8 * i; }
  for (int i = 0; i < 16; i++) { u32 q = ix >> 2 * i & 3, A_ = al[q]; if (f == 0x33545844 || f == 0x32545844) A_ = (s[i / 2] >> (i & 1) * 4 & 15) * 17; else if (f != 0x31545844) A_ = at[ai >> 3 * i & 7]; o[i] = rgba(r[q], g[q], l[q], A_); } }
extern int gfx_lean;                                      // бережливый режим: 16 бит с размыванием ступенек
static int leanfmt(u32 o) { const u32* p = (u32*)(M + F(o, O_DATA)); int half = 0; for (u32 n = F(o, O_SIZE) / 4; n--;) { u32 a = p[n] >> 24; if (a && a != 255) { half = 1; break; } } return half ? GPU_RGBA4 : GPU_RGBA5551; }
static u16 pack16(u32 v, int fmt, u32 x, u32 y) {       // ARGB -> 16 бит
  static const u8 B[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5}; u32 d = B[(y & 3) * 4 + (x & 3)], r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255, a = v >> 24;
#define Q(c, n) (((c) * ((1 << (n)) - 1) * 16 + d * 255) / (255 * 16))
  if (fmt == GPU_RGB565) return Q(r, 5) << 11 | Q(g, 6) << 5 | Q(b, 5); if (fmt == GPU_RGBA5551) return Q(r, 5) << 11 | Q(g, 5) << 6 | Q(b, 5) << 1 | a >> 7; return Q(r, 4) << 12 | Q(g, 4) << 8 | Q(b, 4) << 4 | (a * 15 + 127) / 255; }
static u32 wide16(u32 v, int fmt) { u32 r, g, b, a = 255; if (fmt == GPU_RGB565) { r = v >> 11; g = v >> 5 & 63; b = v & 31; return a << 24 | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | b << 3 | b >> 2; }
  if (fmt == GPU_RGBA5551) { r = v >> 11; g = v >> 6 & 31; b = v >> 1 & 31; a = v & 1 ? 255 : 0; return a << 24 | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | b << 3 | b >> 2; } return (v & 15) * 17 << 24 | (v >> 12) * 17 << 16 | (v >> 8 & 15) * 17 << 8 | (v >> 4 & 15) * 17; }
// ETC1: блок 4x4 в 8 байтах, у ETC1A4 перед ним 8 байт прозрачности. Точки в блоке идут столбцами, блоки в плитке 8x8 – по два в ряд
static const u8 ETM[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
static u32 etc_half(const int (*c)[3], const u8* ix, const int* b, u32* lo) {      // половина блока: лучшая таблица и поправки точек, возвращает ошибку
  int d[8]; u32 best = ~0u, bl = 0; int bt = 0, rest = 0; for (int i = 0; i < 8; i++) { int r = c[ix[i]][0] - b[0], g = c[ix[i]][1] - b[1], l = c[ix[i]][2] - b[2], s = r + g + l; d[i] = s; rest += 3 * (r * r + g * g + l * l) - s * s; }
  int m = 0; for (int i = 0; i < 8; i++) m += d[i] < 0 ? -d[i] : d[i]; int t0 = 0; while (t0 < 7 && m > 12 * (ETM[t0][0] + ETM[t0][1])) t0++;      // таблица примерно видна по среднему отклонению, проверяются соседние
  for (int t = t0 > 1 ? t0 - 2 : 0; t <= t0 + 1 && t < 8; t++) { int a = 3 * ETM[t][0], z = 3 * ETM[t][1]; u32 e = 0, w = 0; for (int i = 0; i < 8; i++) { int v = d[i] < 0 ? -d[i] : d[i], big = 2 * v > a + z, q = v - (big ? z : a); e += q * q; w |= (big ? 1u : 0) << ix[i] | (d[i] < 0 ? 1u : 0) << (16 + ix[i]); } if (e < best) best = e, bt = t, bl = w; }
  *lo |= bl; return (best + rest) << 3 | bt; }      // младшие три бита – номер таблицы
static void etc_block(const u32* p, u8* out) {            // p[столбец * 4 + строка] = ARGB
  static const u8 H[2][2][8] = {{{0, 1, 2, 3, 4, 5, 6, 7}, {8, 9, 10, 11, 12, 13, 14, 15}}, {{0, 1, 4, 5, 8, 9, 12, 13}, {2, 3, 6, 7, 10, 11, 14, 15}}};
  int c[16][3]; for (int i = 0; i < 16; i++) c[i][0] = p[i] >> 16 & 255, c[i][1] = p[i] >> 8 & 255, c[i][2] = p[i] & 255; u32 be = ~0u, bh = 0, bl = 0;
  for (int f = 0; f < 2; f++) { int q[2][3], b[2][3], df = 1; for (int h = 0; h < 2; h++) for (int k = 0; k < 3; k++) { int s = 0; for (int i = 0; i < 8; i++) s += c[H[f][h][i]][k]; q[h][k] = (s * 31 + 1020) / 2040; b[h][k] = s; }
    for (int k = 0; k < 3; k++) { int v = q[1][k] - q[0][k]; if (v < -4 || v > 3) df = 0; }
    u32 hi = f | df << 1; for (int k = 0; k < 3; k++) { int sh = 24 - 8 * k; if (df) { hi |= (u32)(q[0][k] << 3 | (q[1][k] - q[0][k] & 7)) << sh; for (int h = 0; h < 2; h++) b[h][k] = q[h][k] << 3 | q[h][k] >> 2; } else { int x = (b[0][k] * 15 + 1020) / 2040, y = (b[1][k] * 15 + 1020) / 2040; hi |= (u32)(x << 4 | y) << sh; b[0][k] = x * 17; b[1][k] = y * 17; } }
    u32 lo = 0, e0 = etc_half((const int (*)[3])c, H[f][0], b[0], &lo), e1 = etc_half((const int (*)[3])c, H[f][1], b[1], &lo); hi |= (e0 & 7) << 5 | (e1 & 7) << 2; u32 e = (e0 >> 3) + (e1 >> 3); if (e < be) be = e, bh = hi, bl = lo; }
  memcpy(out, &bl, 4); memcpy(out + 4, &bh, 4); }
static void etc_unblock(const u8* in, u32* p) { u32 lo, hi; memcpy(&lo, in, 4); memcpy(&hi, in + 4, 4); int b[2][3];
  for (int k = 0; k < 3; k++) { int v = hi >> (24 - 8 * k) & 255; if (hi & 2) { int x = v >> 3, y = x + ((v & 7) ^ 4) - 4; b[0][k] = x << 3 | x >> 2; b[1][k] = y << 3 | y >> 2; } else { b[0][k] = (v >> 4) * 17; b[1][k] = (v & 15) * 17; } }
  for (int i = 0; i < 16; i++) { int h = hi & 1 ? (i & 3) > 1 : i > 7, t = hi >> (h ? 2 : 5) & 7, m = ETM[t][lo >> i & 1]; if (lo >> (16 + i) & 1) m = -m; u32 v = 0xff; for (int k = 0; k < 3; k++) { int q = b[h][k] + m; v = v << 8 | (q < 0 ? 0 : q > 255 ? 255 : q); } p[i] = v; } }
static int isetc(int f) { return f == GPU_ETC1 || f == GPU_ETC1A4; }
static void etc_up(u8* d, int fmt, u32 dw, u32 dh, const u8* s, u32 sw, u32 sh, u32 pit) { int al = fmt == GPU_ETC1A4;
  for (u32 y = 0; y < dh; y += 8) for (u32 x = 0; x < dw; x += 8) for (int b = 0; b < 4; b++) { u32 p[16]; for (int j = 0; j < 4; j++) { u32 X = x + (b & 1) * 4, Y = y + (b >> 1) * 4 + j; const u32* r = (const u32*)(s + (sh == dh ? Y : Y * sh / dh) * pit); if (sw == dw) { r += X; p[j] = r[0]; p[4 + j] = r[1]; p[8 + j] = r[2]; p[12 + j] = r[3]; } else for (int i = 0; i < 4; i++) p[4 * i + j] = r[(X + i) * sw / dw]; }      // деление у ARM11 программное, поэтому обычный случай идёт без него
    if (al) { u64 a = 0; for (int i = 0; i < 16; i++) a |= (u64)(((p[i] >> 24) * 15 + 127) / 255) << 4 * i; memcpy(d, &a, 8); d += 8; } etc_block(p, d); d += 8; } }
static void etc_down(const u8* s, int fmt, u32 w, u32 h, u32* o) { int al = fmt == GPU_ETC1A4;
  for (u32 y = 0; y < h; y += 8) for (u32 x = 0; x < w; x += 8) for (int b = 0; b < 4; b++) { u32 p[16]; u64 a = ~0ull; if (al) memcpy(&a, s, 8), s += 8; etc_unblock(s, p); s += 8; for (int i = 0; i < 16; i++) o[(y + (b >> 1) * 4 + i % 4) * w + x + (b & 1) * 4 + i / 4] = (p[i] & 0xffffff) | (u32)((a >> 4 * i & 15) * 17) << 24; } }
static int hostfmt(u32 f) { switch (f) { case 23: return GPU_RGB565; case 24: case 25: return GPU_RGBA5551; case 26: case 30: return GPU_RGBA4; case 28: return GPU_A8; case 50: return GPU_L8; case 51: return GPU_LA8; } return GPU_RGBA8; }
static void upload(C3D_Tex* t, u32 hl, u32 o, u32 lv) {    // уровень lv -> уровень hl, с подгонкой размера повтором точек; первая строка памяти у PICA – верх картинки (v = 1)
  u32 f = F(o, O_FMT), sw = F(o, O_W) >> lv, sh = F(o, O_H) >> lv; if (!sw) sw = 1; if (!sh) sh = 1; u32 dw = t->width >> hl, dh = t->height >> hl, bits = fmt_bits(f), pit = level_size(f, sw, 1), sz;
  const u8* s = M + F(o, O_DATA) + level_off(o, lv); u8* d = C3D_Tex2DGetImagePtr(t, hl, &sz); if (isetc(t->fmt)) { etc_up(d, t->fmt, dw, dh, s, sw, sh, pit); return; } int dx = (f & 0xffffff) == 0x545844; u32* tmp = 0;
  if (dx) { tmp = malloc(((sw + 3) & ~3) * ((sh + 3) & ~3) * 4); if (!tmp) return; u32 W = (sw + 3) & ~3, q[16]; for (u32 y = 0; y < sh; y += 4) for (u32 x = 0; x < W; x += 4) { dxtblk(s, f, q); s += bits * 2; for (int i = 0; i < 16; i++) tmp[(y + i / 4) * W + x + i % 4] = q[i]; } pit = W * 4; s = (u8*)tmp; }
  for (u32 y = 0; y < dh; y++) { u32 ty = y; const u8* r = s + y * sh / dh * pit; u32 row = (ty >> 3) * dw * 8, my = MX[ty & 7] * 2;
    for (u32 x = 0; x < dw; x++) { u32 k = row + (x >> 3) * 64 + my + MX[x & 7], sx = sw == dw ? x : x * sw / dw;
      if (dx) ((u32*)d)[k] = ((u32*)r)[sx];
      else if (bits == 32) { u32 v = ((u32*)r)[sx]; if (t->fmt == GPU_RGB8) { u8* q = d + 3 * k; q[0] = v; q[1] = v >> 8; q[2] = v >> 16; continue; } if (t->fmt != GPU_RGBA8) { ((u16*)d)[k] = pack16(v, t->fmt, x, y); continue; } if (f == 22) v |= 0xff000000; ((u32*)d)[k] = f == 32 || f == 33 ? __builtin_bswap32(v) : v << 8 | v >> 24; }
      else if (bits == 24) ((u32*)d)[k] = rgba(r[3 * sx + 2], r[3 * sx + 1], r[3 * sx], 255);
      else if (bits == 16 && t->fmt == GPU_RGBA8) { u32 v = ((u16*)r)[sx]; ((u32*)d)[k] = rgba(X5(v >> 11), X6(v >> 5 & 63), X5(v & 31), 255); }
      else if (bits == 16) { u16 v = ((u16*)r)[sx]; if (f == 24) v |= 0x8000; if (f == 30) v |= 0xf000; ((u16*)d)[k] = f == 23 ? v : f == 51 ? (u16)(v << 8 | v >> 8) : f == 26 || f == 30 ? (u16)(v << 4 | v >> 12) : (u16)(v << 1 | v >> 15); }
      else d[k] = r[sx]; } }
  free(tmp); }
static int opaque(u32 o) { if (F(o, O_FMT) == 22) return 1; if (F(o, O_FMT) != 21) return 0; const u32* p = (u32*)(M + F(o, O_DATA)); for (u32 n = F(o, O_SIZE) / 4; n--;) if (p[n] < 0xff000000) return 0; return 1; }
static void upload_automip(C3D_Tex* t, u32 o) {           // авто-мипмапы для 3D-текстур без уровней (64..256): убирают промахи кэша PICA200
  u32 w = t->width, h = t->height, sz; u32* tmp = malloc(w * h * 4); if (!tmp) { upload(t, 0, o, 0); return; }
  const u32* src = (const u32*)(M + F(o, O_DATA)); u32 f = F(o, O_FMT);
  for (u32 i = 0; i < w * h; i++) tmp[i] = f == 22 ? (src[i] | 0xff000000u) : src[i];
  for (u32 l = 0; l <= t->maxLevel; l++) {
    u32 lw = w >> l, lh = h >> l; u8* d = C3D_Tex2DGetImagePtr(t, l, &sz);
    etc_up(d, t->fmt, lw, lh, (const u8*)tmp, lw, lh, lw * 4);
    if (l < t->maxLevel) {
      u32 nw = lw >> 1, nh = lh >> 1;
      for (u32 y = 0; y < nh; y++) for (u32 x = 0; x < nw; x++) {
        u32 c0 = tmp[(2 * y) * lw + 2 * x], c1 = tmp[(2 * y) * lw + 2 * x + 1], c2 = tmp[(2 * y + 1) * lw + 2 * x], c3 = tmp[(2 * y + 1) * lw + 2 * x + 1];
        u32 a = ((c0 >> 24) + (c1 >> 24) + (c2 >> 24) + (c3 >> 24) + 2) >> 2;
        u32 r = ((c0 >> 16 & 255) + (c1 >> 16 & 255) + (c2 >> 16 & 255) + (c3 >> 16 & 255) + 2) >> 2;
        u32 g = ((c0 >> 8 & 255) + (c1 >> 8 & 255) + (c2 >> 8 & 255) + (c3 >> 8 & 255) + 2) >> 2;
        u32 b = ((c0 & 255) + (c1 & 255) + (c2 & 255) + (c3 & 255) + 2) >> 2;
        tmp[y * nw + x] = a << 24 | r << 16 | g << 8 | b; } } }
  free(tmp); }
void gfx_restore(u32 o) {                                 // 32-битные текстуры без изменения размера: плитки -> строки; уровни меньше 8 точек видеочипу не нужны
  if (isrt(o)) { u32 a = F(o, O_DATA); F(o, O_DATA) = 0; gfx_read(o, a, level_size(F(o, O_FMT), F(o, O_W), 1), F(o, O_FMT)); F(o, O_DATA) = a; return; }      // иначе target() примет пустую копию за новую картинку и освободит её до чтения
  u32 h = F(o, O_HOST); if (!h || tx_[h].obj != o || !tx_[h].ok) return; C3D_Tex* t = &tx_[h].t; int rgb = t->fmt == GPU_RGB8;
  for (u32 l = 0; l <= t->maxLevel && l < F(o, O_LEVELS); l++) { u32 w = t->width >> l, g = t->height >> l, sz; const u8* s = C3D_Tex2DGetImagePtr(t, l, &sz); u32* p = (u32*)(M + F(o, O_DATA) + level_off(o, l)); if (isetc(t->fmt)) { etc_down(s, t->fmt, w, g, p); continue; }
    for (u32 y = 0; y < g; y++) for (u32 x = 0; x < w; x++) { u32 ty = y, k = (ty >> 3) * w * 8 + (x >> 3) * 64 + MX[ty & 7] * 2 + MX[x & 7]; if (!rgb && t->fmt != GPU_RGBA8) p[y * w + x] = wide16(((const u16*)s)[k], t->fmt); else if (rgb) { const u8* q = s + 3 * k; p[y * w + x] = 0xff000000 | q[2] << 16 | q[1] << 8 | q[0]; } else { u32 v = ((const u32*)s)[k]; p[y * w + x] = v >> 8 | v << 24; } } } }
static u32 pot(u32 n) { u32 p = 8; while (p < n && p < 1024) p <<= 1; return p; }
static u32 slot(u32 o) {                                  // место для объекта в таблице
  u32 h = F(o, O_HOST); if (h && tx_[h].obj == o) return h;
  for (h = txhint_; h < NT && tx_[h].obj; h++); if (h == NT) for (h = 1; h < NT && tx_[h].obj; h++); if (h == NT) { LOG1("слишком много текстур"); return 0; }
  txhint_ = h + 1; memset(&tx_[h], 0, sizeof tx_[h]); tx_[h].obj = o; F(o, O_HOST) = h; return h; }
static int isrt(u32 o) { return o != d3.back && F(o, O_USAGE) & 1; }
static u32 root(u32 s) { return F(s, O_KIND) == K_SURF && F(s, O_PARENT) ? F(s, O_PARENT) : s; }
static void stall(void) { begin(); C3D_FrameEnd(0); C3D_FrameBegin(0); fast_on_ = 0; C3D_BindProgram(&pr_); g_.t = 0; clr_m_ = 0; d3.dirty = ~0u; }      // дождаться видеочипа, не показывая кадр
void gfx_purge(void) {                                    // памяти нет: старые текстуры отдаём сразу, дождавшись видеочипа. Только из главного потока
  if (gdn_) { if (!threadGetCurrent()) stall(), drain(1); else if (!inframe_) svcSleepThread(100000000), drain(1); }      // поток загрузки кадр не трогает: ждёт, пока чип закончит сам
  if (!gfx_lean || !deadn_ || threadGetCurrent()) return; stall(); for (u32 i = 0; i < deadn_; i++) { if (dead_[i].rt) C3D_RenderTargetDelete(dead_[i].rt); drop(dead_[i].p); } deadn_ = 0; }
static Tex* target(u32 o) {                               // текстура-цель живёт в видеопамяти со своей глубиной
  u32 h = slot(o); if (!h) return 0; Tex* t = &tx_[h]; begin();
  if (!t->rt) { u32 w = pot(F(o, O_W)), g = pot(F(o, O_H)); if (!C3D_TexInitVRAM(&t->t, w, g, GPU_RGBA8)) { LOG1("нет видеопамяти под цель %ux%u", w, g); return 0; }
    if (!(t->rt = C3D_RenderTargetCreateFromTex(&t->t, GPU_TEXFACE_2D, 0, GPU_RB_DEPTH24_STENCIL8))) { LOG1("нет видеопамяти под глубину цели %ux%u", w, g); C3D_TexDelete(&t->t); return 0; }
    C3D_RenderTargetClear(t->rt, C3D_CLEAR_ALL, 0, 0); g_.t = 0; t->ok = 1; if (F(o, O_LEVELS) > 1) LOG1("у цели %ux%u рисуется только верхний уровень", w, g); if (!F(o, O_GEN)) { gfree(F(o, O_DATA)); F(o, O_DATA) = 0; } }
  if (F(o, O_DATA)) { if (t->gen != F(o, O_GEN)) { stall(); upload(&t->t, 0, o, 0); } gfree(F(o, O_DATA)); F(o, O_DATA) = 0; }      // игра писала в неё процессором
  t->gen = F(o, O_GEN); return t; }
static C3D_Tex* texture(u32 o) {
  if (isrt(o)) { Tex* t = target(o); return t ? &t->t : 0; }
  u32 h = slot(o); if (!h) return 0; if (tx_[h].ok && tx_[h].gen == F(o, O_GEN)) return &tx_[h].t;
  Tex* t = &tx_[h]; t->gen = F(o, O_GEN);
  if (!F(o, O_DATA)) return t->ok ? &t->t : 0;
  if (t->ok) { bury(t->t.data, 0); t->ok = 0; }               // старая картинка могла уйти в текущий кадр
  u32 w = pot(F(o, O_W)), g = pot(F(o, O_H)), mx = 0; while (mx + 1 < F(o, O_LEVELS) && (w >> (mx + 1)) >= 8 && (g >> (mx + 1)) >= 8) mx++;
  int automip = gfx_lean && (F(o, O_FMT) == 21 || F(o, O_FMT) == 22) && F(o, O_LEVELS) == 1 && !(F(o, O_USAGE) & 0x200) && w == F(o, O_W) && g == F(o, O_H) && w >= 64 && g >= 64 && w <= 256 && g <= 256;
  if (automip) { while ((w >> (mx + 1)) >= 8 && (g >> (mx + 1)) >= 8) mx++; }
  int op = opaque(o), fm = op ? GPU_RGB8 : hostfmt(F(o, O_FMT)); if (gfx_lean && F(o, O_FMT) >= 21 && F(o, O_FMT) <= 22) fm = mx ? op ? GPU_ETC1 : GPU_ETC1A4 : op ? GPU_RGB565 : leanfmt(o);      // без уменьшенных копий – обычно значки и надписи, их ETC1 портит
  int bits = fm == GPU_RGBA8 ? 32 : fm == GPU_RGB8 ? 24 : fm == GPU_L8 || fm == GPU_A8 || fm == GPU_ETC1A4 ? 8 : fm == GPU_ETC1 ? 4 : 16, good = 0, on_vram = 0;
  u32 l0sz = w * g * bits / 8, tot = C3D_TexCalcTotalSize(l0sz, mx);
  /* Используем свободную видеопамять VRAM (оставляем 1.2 МБ под цели рисования): в разы быстрее FCRAM для PICA200 */
  if (tot <= (256u << 10) && vramSpaceFree() >= tot + (1200u << 10)) {
    C3D_TexInitParams vp = {.width = w, .height = g, .maxLevel = mx, .format = fm, .type = GPU_TEX_2D, .onVram = true};
    good = C3D_TexInitWithParams(&t->t, 0, vp); on_vram = good;
  }
  if (!good) {
    C3D_TexInitParams p = {.width = w, .height = g, .maxLevel = mx, .format = fm, .type = GPU_TEX_2D, .onVram = false};
    if (gfx_lean) { C3D_Tex* x = &t->t; memset(x, 0, sizeof *x); x->fmt = fm; x->size = l0sz; x->width = w; x->height = g; x->param = GPU_TEXTURE_MODE(GPU_TEX_2D) | (fm == GPU_ETC1 ? GPU_TEXTURE_ETC1_PARAM : 0); x->maxLevel = mx; good = (x->data = gtex(tot)) != 0; }
    else good = C3D_TexInitWithParams(&t->t, 0, p);
  }
  if (!good) { LOG("нет памяти под текстуру %ux%u, свободно %u КБ", w, g, (u32)linearSpaceFree() >> 10); return 0; }
  u32 fr = linearSpaceFree(); if (fr < low_) low_ = fr;
  if (automip && isetc(t->t.fmt)) upload_automip(&t->t, o);
  else for (u32 i = 0; i <= mx; i++) upload(&t->t, i, o, i);
  if (!on_vram) C3D_TexFlush(&t->t);
  t->ok = 1;
  u32 f = F(o, O_FMT); if ((f == 21 || f == 22) && !(F(o, O_USAGE) & 0x200) && w == F(o, O_W) && g == F(o, O_H)) { gfree(F(o, O_DATA)); F(o, O_DATA) = 0; }   // вторая копия не нужна
  return &t->t; }
void gfx_free(u32 o) { u32 k = F(o, O_KIND), h = F(o, O_HOST); if ((k == K_VB || k == K_IB) && F(o, O_DATA) && F(o, O_FREE) == fr_ && fr_ && gdn_ < 4096) { gd_[gdn_].p = F(o, O_DATA); gd_[gdn_].n = F(o, O_SIZE); gd_[gdn_++].fr = fr_; F(o, O_DATA) = 0; } if (k != K_TEX && k != K_SURF) return; if (h && h < NT && tx_[h].obj == o) { if (tx_[h].ok) bury(tx_[h].t.data, tx_[h].rt); tx_[h].obj = 0; tx_[h].ok = 0; tx_[h].rt = 0; if (h < txhint_) txhint_ = h; g_.t = 0; } }
void gfx_take(u32 o) { if (!isrt(o)) texture(o); }
// ---- состояние
static GPU_TESTFUNC tf(u32 f, int rev) { static const u8 a[9] = {1, 0, 4, 2, 5, 6, 3, 7, 1}, b[9] = {1, 0, 6, 2, 7, 4, 3, 5, 1}; return (rev ? b : a)[f > 8 ? 8 : f]; }   // D3DCMP -> GPU_*; глубина у PICA наоборот
static GPU_BLENDFACTOR bf(u32 b) { static const u8 t[16] = {1, 0, 1, 2, 3, 6, 7, 8, 9, 4, 5, 14, 6, 7, 10, 11}; return b < 16 ? t[b] : 1; }
static GPU_BLENDEQUATION be(u32 o) { return o >= 1 && o <= 5 ? o - 1 : 0; }
static int arg(u32 a, int st, int* src, int alpha) {        // -> операнд; источник в *src
  switch (a & 15) { case 0: *src = GPU_PRIMARY_COLOR; break; case 1: *src = st ? GPU_PREVIOUS : GPU_PRIMARY_COLOR; break; case 2: *src = GPU_TEXTURE0 + st; break; case 3: *src = GPU_CONSTANT; break; default: LOG1("источник цвета %x", a); *src = GPU_PRIMARY_COLOR; }
  if (alpha) return a & 16 ? GPU_TEVOP_A_ONE_MINUS_SRC_ALPHA : GPU_TEVOP_A_SRC_ALPHA;
  return a & 32 ? (a & 16 ? GPU_TEVOP_RGB_ONE_MINUS_SRC_ALPHA : GPU_TEVOP_RGB_SRC_ALPHA) : a & 16 ? GPU_TEVOP_RGB_ONE_MINUS_SRC_COLOR : GPU_TEVOP_RGB_SRC_COLOR; }
static void side(C3D_TexEnv* e, int st, u32 op, u32 a1, u32 a2, u32 a0, int al, int stageTex) {
  int m = al ? C3D_Alpha : C3D_RGB, s1, s2, s0, o1 = arg(a1, st, &s1, al), o2 = arg(a2, st, &s2, al), o0 = arg(a0, st, &s0, al), fn = GPU_REPLACE, sc = 0, as = -1;
  switch (op) {
    case 2: break; case 3: s1 = s2; o1 = o2; break;
    case 4: fn = GPU_MODULATE; break; case 5: fn = GPU_MODULATE; sc = 1; break; case 6: fn = GPU_MODULATE; sc = 2; break;
    case 7: fn = GPU_ADD; break; case 8: fn = GPU_ADD_SIGNED; break; case 9: fn = GPU_ADD_SIGNED; sc = 1; break; case 10: fn = GPU_SUBTRACT; break;
    case 12: as = GPU_PRIMARY_COLOR; break; case 13: as = GPU_TEXTURE0 + st; break; case 14: as = GPU_CONSTANT; break; case 16: as = st ? GPU_PREVIOUS : GPU_PRIMARY_COLOR; break;
    case 24: fn = GPU_DOT3_RGB; break; case 25: fn = GPU_MULTIPLY_ADD; break;
    case 26: as = -2; break;
    default: LOG1("операция текстур %u", op); fn = GPU_MODULATE; }
  if (as != -1) { fn = GPU_INTERPOLATE; if (as >= 0) { s0 = as; o0 = al ? GPU_TEVOP_A_SRC_ALPHA : GPU_TEVOP_RGB_SRC_ALPHA; } }
  C3D_TexEnvSrc(e, m, s1, s2, s0); if (al) C3D_TexEnvOpAlpha(e, o1, o2, o0); else C3D_TexEnvOpRgb(e, o1, o2, o0); C3D_TexEnvFunc(e, m, fn); C3D_TexEnvScale(e, m, sc); }
static int mid_;
static void combiners(int rhw) {
  int n = 0; u32 tfac = d3.rs[60]; tfac = (tfac & 0xff00ff00) | (tfac >> 16 & 255) | (tfac & 255) << 16;
  int world3d = !rhw && !g_.flat && !mid_;
  for (; n < 3; n++) { u32* t = d3.tss[n]; if (t[1] == 1) break;
    C3D_Tex* x = d3.tex[n] ? texture(d3.tex[n]) : 0;
    int uses_rgb = (t[2] & 15) == 2 || (t[3] & 15) == 2 || t[1] == 13 || (t[1] >= 25 && (t[26] & 15) == 2);
    int uses_alp = t[4] != 1 && ((t[5] & 15) == 2 || (t[6] & 15) == 2 || t[4] == 13 || (t[4] >= 25 && (t[27] & 15) == 2));
    if (d3.tex[n] && x) { u32* s = d3.samp[n]; static const u8 W[6] = {GPU_REPEAT, GPU_REPEAT, GPU_MIRRORED_REPEAT, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_BORDER, GPU_CLAMP_TO_EDGE};
      C3D_TexSetWrap(x, W[s[1] > 5 ? 1 : s[1]], W[s[2] > 5 ? 1 : s[2]]); C3D_TexSetFilter(x, s[5] >= 2 ? GPU_LINEAR : GPU_NEAREST, s[6] >= 2 ? GPU_LINEAR : GPU_NEAREST);
      C3D_TexSetFilterMipmap(x, GPU_NEAREST);                 // ближайший мип вместо трилинейного: вдвое меньше чтений текстуры на PICA200
      C3D_Tex q = *x; if (!s[7] && !world3d) q.maxLevel = 0; float lb; memcpy(&lb, &s[8], 4); if (wd_ && q.maxLevel) lb -= .35f; C3D_TexSetLodBias(&q, lb); static C3D_Tex slot[3]; slot[n] = q; C3D_TexBind(n, &slot[n]); }
    else if (white_.data) C3D_TexBind(n, &white_);
    C3D_TexEnv* e = C3D_GetTexEnv(n); C3D_TexEnvInit(e); C3D_TexEnvColor(e, tfac);
    if ((uses_rgb || uses_alp) && !x) {
      if (uses_rgb) { u32 c1 = (t[2] & 15) == 2 ? 1 : t[2], c2 = (t[3] & 15) == 2 ? 1 : t[3]; side(e, n, (t[2] & 15) == 2 ? 3 : 2, c1, c2, 1, 0, 0); } else side(e, n, t[1], t[2], t[3], t[26], 0, 0);
      if (uses_alp || t[4] == 1) side(e, n, 2, 1, 1, 1, 1, 0); else side(e, n, t[4], t[5], t[6], t[27], 1, 0); }
    else { side(e, n, t[1], t[2], t[3], t[26], 0, 0); if (t[4] == 1) side(e, n, 2, 1, 1, 1, 1, 0); else side(e, n, t[4], t[5], t[6], t[27], 1, 0); } }
  if (d3.tss[3][1] != 1 && n == 3) LOG1("больше трёх слоёв текстур");
  if (white_.data) for (int k = n; k < 3; k++) C3D_TexBind(k, &white_);
  if (!n) { C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_Both, GPU_PRIMARY_COLOR, 0, 0); C3D_TexEnvFunc(e, C3D_Both, GPU_REPLACE); n = 1; }
  for (; n < 6; n++) C3D_TexEnvInit(C3D_GetTexEnv(n)); }
static float fl(u32 v) { float f; memcpy(&f, &v, 4); return f; }
static void fog(void) {
  u32* r = d3.rs; u32 md = r[35] ? r[35] : r[140]; if (!r[28] || !md) { C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false); return; }
  float a = fabsf(d3.proj[10]), n = 0, f = 1, st = fl(r[36]), en = fl(r[37]), de = fl(r[38]); if (d3.proj[15] == 0 && a > 1.00001f) { n = fabsf(d3.proj[14]) / a; f = a * n / (a - 1); } else { LOG1("туман при ортопроекции"); C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false); return; }
  float key[4] = {n, f, md == 3 ? st : -(float)md, md == 3 ? en : de};
  if (memcmp(key, fogk_, 16)) { memcpy(fogk_, key, 16); float v[256], p = 0; for (int i = 0; i <= 128; i++) { float z = FogLut_CalcZ(i / 128.f, n, f), q = md == 3 ? (en - z) / (en - st) : md == 1 ? expf(-de * z) : expf(-de * de * z * z); q = q < 0 ? 0 : q > 1 ? 1 : q; if (i < 128) v[i] = q; if (i) v[i + 127] = q - p; p = q; } FogLut_FromArray(&fog_, v); }
  u32 c = r[34]; C3D_FogGasMode(GPU_FOG, GPU_PLAIN_DENSITY, false); C3D_FogColor((c >> 16 & 255) | (c & 0xff00) | (c & 255) << 16); C3D_FogLutBind(&fog_); }
static void state(int rhw) {
  u32* r = d3.rs; int zt = r[7] != 0 && d3.ds; u32 cw = r[168]; C3D_DepthTest(zt, zt ? tf(r[23], 1) : GPU_ALWAYS, (cw & 15) | (zt && r[14] ? GPU_WRITE_DEPTH : 0));
  C3D_CullFace(r[22] == 2 ? GPU_CULL_BACK_CCW : r[22] == 3 ? GPU_CULL_FRONT_CCW : GPU_CULL_NONE);
  C3D_AlphaTest(r[15] != 0, tf(r[25], 0), r[24] & 255);
  int blend_on = r[27] && !(r[19] == 2 && r[20] == 1 && r[171] <= 1);      // ONE+ZERO эквивалентно непрозрачному выводу без чтения VRAM
  if (blend_on) { u32 s = r[19], d = r[20]; if (s == 12) { s = 5; d = 6; } GPU_BLENDFACTOR a = bf(s), b = bf(d); C3D_AlphaBlend(be(r[171]), be(r[171]), a, b, a, b); } else C3D_ColorLogicOp(GPU_LOGICOP_COPY);
  if (r[52]) { static const u8 so[9] = {0, 0, 1, 2, 3, 4, 5, 6, 7}; C3D_StencilTest(true, tf(r[56], 0), r[57], r[58], r[59]); C3D_StencilOp(so[r[53] % 9], so[r[54] % 9], so[r[55] % 9]); } else C3D_StencilTest(false, GPU_ALWAYS, 0, 0, 0);
  float z0 = fl(d3.vp[4]), z1 = fl(d3.vp[5]); C3D_DepthMap(true, -(z1 - z0), 1 - z1 - fl(r[195]));
  int W = g_.flat ? g_.w : scrw(); int ox = g_.ox; float sx = g_.sx; if (mid_) { float k = W / 400.f; sx = sy_ * k; ox = (int)(W - bw_ * sx) / 2; }      // плоское поверх широкого кадра: середина 4:3, форма как в оригинале
  int x0 = (int)(ox + d3.vp[0] * sx + .5f), y0 = (int)(g_.oy + d3.vp[1] * g_.sy + .5f), x1 = (int)(ox + (d3.vp[0] + d3.vp[2]) * sx + .5f), y1 = (int)(g_.oy + (d3.vp[1] + d3.vp[3]) * g_.sy + .5f); if (x1 > g_.w) x1 = g_.w; if (y1 > g_.h) y1 = g_.h; if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1;
  if (g_.flat) window(x0, g_.h - y1, x1 - x0, y1 - y0); else window(240 - y1, W - x1, y1 - y0, x1 - x0);
  if (r[174]) { const s32* c = (s32*)d3.scissor; int a0 = (int)(ox + c[0] * sx + .5f), b0 = (int)(g_.oy + c[1] * g_.sy + .5f), a1 = (int)(ox + c[2] * sx + .5f), b1 = (int)(g_.oy + c[3] * g_.sy + .5f); if (a0 > x0) x0 = a0; if (b0 > y0) y0 = b0; if (a1 < x1) x1 = a1; if (b1 < y1) y1 = b1; if (x1 < x0) x1 = x0; if (y1 < y0) y1 = y0; }
  if (g_.flat) cut(1, x0, g_.h - y1, x1, g_.h - y0); else cut(1, 240 - y1, W - x1, 240 - y0, W - x0); fog(); }
static void mul(float* o, const float* a, const float* b) { for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) o[4 * i + j] = a[4 * i] * b[j] + a[4 * i + 1] * b[4 + j] + a[4 * i + 2] * b[8 + j] + a[4 * i + 3] * b[12 + j]; }
static void uvm(int u, int st) { u32 t = d3.tss[st][24] & 7, ci = d3.tss[st][11]; float* m = d3.texm[st]; if (d3.tss[st][24] & 256) LOG1("проецируемые координаты текстур"); if (t == 2 || t == 3) { V4(u, m[0], m[4], m[8], m[12]); V4(u + 1, m[1], m[5], m[9], m[13]); } else { V4(u, 1, 0, 0, 0); V4(u + 1, 0, 1, 0, 0); } }
static void uniforms(int rhw, int hascol, int hasnorm) {
  if (fast_on_) {
    float wv[16], m[16]; mul(wv, d3.world[0], d3.view); mul(m, wv, d3.proj); for (int j = 1; j < 4; j++) V4(fu_wvp_ + j, m[j], m[4 + j], m[8 + j], m[12 + j]);
    int persp = d3.proj[15] == 0 && d3.proj[11] != 0; for (int j = 0; j < 4; j++) { wx_[j] = m[4 * j]; ww_[j] = persp ? m[4 * j + 3] : 0; } if (persp && !g_.flat) { pj_[0] = d3.proj[10]; pj_[1] = d3.proj[14]; } if (!persp) ww_[3] = conv_; pm_ = 1; chg_ = 1; return;
  }
  C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[U_RHW], rhw); int lit = d3.rs[137] && !rhw; C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[U_LIT], lit); uvm(u_[U_UV0], 0); uvm(u_[U_UV1], 1);
  if (rhw) { for (int i = U_GEN0; i <= U_GEN; i++) C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[i], false); V4(u_[U_VPS], 2.f / d3.vp[2], -2.f / d3.vp[3], 0, 0); vo_[0] = -1 - 2.f * d3.vp[0] / d3.vp[2]; vo_[1] = 1 + 2.f * d3.vp[1] / d3.vp[3]; pm_ = rhw == 2 ? 2 : 0; chg_ = 1; return; }
  float wv[16], m[16]; mul(wv, d3.world[0], d3.view); mul(m, wv, d3.proj); for (int j = 1; j < 4; j++) V4(u_[U_WVP] + j, m[j], m[4 + j], m[8 + j], m[12 + j]);
  int persp = d3.proj[15] == 0 && d3.proj[11] != 0; for (int j = 0; j < 4; j++) { wx_[j] = m[4 * j]; ww_[j] = persp ? m[4 * j + 3] : 0; } if (persp && !g_.flat) { pj_[0] = d3.proj[10]; pj_[1] = d3.proj[14]; } if (!persp) ww_[3] = conv_; pm_ = 1; chg_ = 1;      // без перспективы сдвига нет
  int any = 0; for (int i = 0; i < 2; i++) { u32 q = d3.tss[i][1] == 1 ? 0 : d3.tss[i][11] >> 16; if (q > 3) { LOG1("сферические координаты текстуры: %u", q); q = 3; } C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[U_GEN0 + i], q != 0); any |= q; V4(u_[U_G0 + i], q == 1, q == 2, q == 3, 0); }
  C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[U_GEN], any != 0); if (any) for (int j = 0; j < 3; j++) V4(u_[U_WV] + j, wv[j], wv[4 + j], wv[8 + j], wv[12 + j]);
  if (!lit) { C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[U_NORM], d3.rs[143] && hasnorm && any); return; }
  float* w = d3.world[0]; for (int j = 0; j < 3; j++) V4(u_[U_WORLD] + j, w[j], w[4 + j], w[8 + j], w[12 + j]);
  u32* r = d3.rs; int cv = r[141] && hascol, sd = cv && r[145] == 1, sa = cv && r[147] == 1, se = cv && r[148] == 1; float am[3], *mt = d3.mtl; u32 g = r[139]; am[0] = (g >> 16 & 255) / 255.f; am[1] = (g >> 8 & 255) / 255.f; am[2] = (g & 255) / 255.f; int n = 0;
  for (int i = 0; i < 8; i++) if (d3.light_on[i]) { float* l = d3.light[i]; u32 ty; memcpy(&ty, l, 4); for (int k = 0; k < 3; k++) am[k] += l[9 + k];
    if (ty == 3) { V4(u_[U_LP] + n, -l[16], -l[17], -l[18], 0); V4(u_[U_LA] + n, 1, 0, 0, 0); } else { if (ty == 2) LOG1("прожектор рисуется как точечный источник"); V4(u_[U_LP] + n, l[13], l[14], l[15], 1); V4(u_[U_LA] + n, l[21], l[22], l[23], 0); }
    V4(u_[U_LC] + n, l[1], l[2], l[3], 0); n++; }
  C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[U_NORM], d3.rs[143] && hasnorm && (any || n > 0));      // не делать rsq(0) без нормалей (XXL 2)
  C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[U_ANY], n > 0); if (n) C3D_IVUnifSet(GPU_VERTEX_SHADER, u_[U_NL], n - 1, 0, 1, 0);
  V4(u_[U_MD], mt[0], mt[1], mt[2], mt[3]); V4(u_[U_MA], sa ? 0 : mt[4] * am[0], sa ? 0 : mt[5] * am[1], sa ? 0 : mt[6] * am[2], 0); V4(u_[U_ME], se ? 0 : mt[12], se ? 0 : mt[13], se ? 0 : mt[14], 0); V4(u_[U_AC], sa ? am[0] : 0, sa ? am[1] : 0, sa ? am[2] : 0, 0); V4(u_[U_SEL], sd, sa, se, 0); }
// ---- вершины
typedef struct { u32 off, type, stream, on; } El;
static const u8 TY[17] = {GPU_FLOAT, GPU_FLOAT, GPU_FLOAT, GPU_FLOAT, GPU_UNSIGNED_BYTE, GPU_UNSIGNED_BYTE, GPU_SHORT, GPU_SHORT}, TN[17] = {1, 2, 3, 4, 4, 4, 2, 4};
static int layout(El e[5]) {                              // 0 позиция 1 нормаль 2 цвет 3 uv0 4 uv1; возвращает rhw
  memset(e, 0, 5 * sizeof(El)); int rhw = 0, ci[2] = {d3.tss[0][11] & 7, d3.tss[1][11] & 7};
  if (d3.decl) { for (u32 p = F(d3.decl, O_DATA), n = F(d3.decl, O_SIZE); n--; p += 8) { u32 us = R8(p + 6), ix = R8(p + 7), k = 9; if (us == 0 || us == 9) { if (!ix) { k = 0; rhw = us == 9; } } else if (us == 3) k = ix ? 9 : 1; else if (us == 10) k = ix ? 9 : 2; else if (us == 5) k = ix == ci[0] ? 3 : ix == ci[1] ? 4 : 9; if (k == 9) continue; e[k] = (El){R16(p + 2), R8(p + 4), R16(p), 1}; if (e[k].type > 7) LOG1("тип вершин %u", e[k].type); if (us == 5 && ix == ci[1] && k == 3) e[4] = e[3]; } return rhw; }
  u32 f = d3.fvf, o = 0; static const u8 p[16] = {0, 0, 12, 0, 16, 0, 16, 0, 20, 0, 24, 0, 28, 0, 32, 0}; rhw = (f & 14) == 4; e[0] = (El){0, rhw ? 3 : 2, 0, 1}; o = p[f & 14];
  if (f & 0x10) { e[1] = (El){o, 2, 0, 1}; o += 12; } if (f & 0x20) o += 4; if (f & 0x40) { e[2] = (El){o, 4, 0, 1}; o += 4; } if (f & 0x80) o += 4;
  for (int i = 0; i < (int)(f >> 8 & 15); i++) { static const u8 z[4] = {1, 2, 3, 0}; u32 t = z[f >> (16 + 2 * i) & 3]; for (int k = 0; k < 2; k++) if (ci[k] == i) e[3 + k] = (El){o, t, 0, 1}; o += 4 * (t + 1); } return rhw; }
// Видеочип требует, чтобы описанные части вершины вместе давали ровно её шаг, иначе зависает (GBATEK, 3DS GPU Pitfalls; эмулятор прощает). Поэтому поток – один буфер, а ненужные игре места закрыты пропусками: C, D, E, F – 4, 8, 12, 16 байт.
// Часть, которая читает то же место второй раз (обе картинки с одними координатами), идёт отдельным буфером с тем же шагом
static void bufs(C3D_BufInfo* b, const El e[5], const u8* const base[8], const u32 st[8]) {
  static const u8 Z[8] = {4, 8, 12, 16, 4, 4, 4, 8}; int left = 0; for (int i = 0; i < 5; i++) if (e[i].on) left |= 1 << i;
  while (left) {
    int s = -1; for (int i = 0; i < 5 && s < 0; i++) if (left >> i & 1) s = e[i].stream; u32 at = 0, n = 0; u64 p = 0;
#define SKIP(to) while (at < (to) && n < 12) { u32 q = ((to) - at) / 4; if (q > 4) q = 4; if (!q) { LOG1("шаг вершин не кратен 4: %u", st[s]); break; } p |= (u64)(11 + q) << 4 * n++; at += 4 * q; }
    for (;;) { int k = -1; for (int i = 0; i < 5; i++) if (left >> i & 1 && (int)e[i].stream == s && e[i].off >= at && (k < 0 || e[i].off < e[k].off)) k = i; if (k < 0) break; SKIP(e[k].off) p |= (u64)k << 4 * n++; at += Z[e[k].type & 7]; left &= ~(1 << k); }
    SKIP(st[s]) if (at != st[s] || n > 12) LOG1("вершина %u байт при шаге %u, частей %u", at, st[s], n);
#undef SKIP
    if (BufInfo_Add(b, base[s], st[s], n, p) < 0) LOG1("буфер вне памяти видеочипа"); } }
static u32 verts(u32 p, u32 n) { return p == 4 ? n * 3 : p == 5 || p == 6 ? n + 2 : p == 2 ? n * 2 : p == 3 ? n + 1 : n; }
static void flush(u32 o) { if (F(o, O_HOST) != F(o, O_GEN) + 1) { svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)(M + F(o, O_DATA)), F(o, O_SIZE)); F(o, O_HOST) = F(o, O_GEN) + 1; } }
// ---- отсечение: кусок, который целиком за краем кадра, видеочипу не отдаём. Границы неподвижной геометрии считаются один раз, со второй встречи: одноразовая того не стоит. За кадр – не больше gfx_budget вершин (около 3 мс), чтобы загрузка уровня не дёргала
int gfx_nocull, gfx_budget = 10000; u32 gfx_last[2]; static int spent_; static u32 culled_, bset_;               // gfx_nocull – для проверки, что картинка от отсечения не меняется
typedef struct { u32 k[8]; float c[3], e[3]; u32 st; } Bd; static Bd* bd_;      // ключ, середина, полуразмер; st: 0 пусто, 1 встречен, 2 границы есть, 3 не считать
#define NBD 4096
static int hidden(const Draw* d, const El* p, u32 nv) {
  if (gfx_nocull || !d->indexed || d->up_v || d->up_i || d3.vs || d3.rs[151] || !d3.ib || p->type != 2) return 0; u32 vb = d3.vb[p->stream], ib = d3.ib; if (!vb || (F(vb, O_USAGE) | F(ib, O_USAGE)) & 0x200) return 0;
  if (!bd_ && !(bd_ = calloc(NBD, sizeof(Bd)))) return 0; u32 st = d3.vbstride[p->stream], at = d3.vboff[p->stream] + d->base * st + p->off, k[8] = {vb, F(vb, O_GEN), ib, F(ib, O_GEN), at, st, d->start, nv}, h = 2166136261u; for (int i = 0; i < 8; i++) h = (h ^ k[i]) * 16777619u; h ^= h >> 15;
  Bd* b = &bd_[h & (NBD - 1)]; if (memcmp(b->k, k, 32)) { memcpy(b->k, k, 32); b->st = 1; return 0; }
  if (b->st == 1) { if (spent_ && spent_ + (int)nv > gfx_budget) return 0; spent_ += nv; b->st = 3; u32 f = F(ib, O_FMT), sz = f == 102 ? 4 : 2, vs = F(vb, O_SIZE); if ((d->start + nv) * sz > F(ib, O_SIZE)) return 0; const u8 *v = M + F(vb, O_DATA) + at, *x = M + F(ib, O_DATA) + d->start * sz; float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (u32 i = 0; i < nv; i++) { u32 q = sz == 4 ? ((u32*)x)[i] : ((u16*)x)[i]; if (at + q * st + 12 > vs) return 0; const float* s = (const float*)(v + q * st); for (int j = 0; j < 3; j++) { float w = s[j]; if (!(w > -1e9f && w < 1e9f)) return 0; if (w < lo[j]) lo[j] = w; if (w > hi[j]) hi[j] = w; } }
    for (int j = 0; j < 3; j++) { b->c[j] = (lo[j] + hi[j]) / 2; b->e[j] = (hi[j] - lo[j]) / 2 * 1.0001f + 1e-4f; } b->st = 2; bset_++; }
  if (b->st != 2) return 0;
  static float key[48], m[16]; if (memcmp(key, d3.world[0], 64) || memcmp(key + 16, d3.view, 64) || memcmp(key + 32, d3.proj, 64)) { memcpy(key, d3.world[0], 64); memcpy(key + 16, d3.view, 64); memcpy(key + 32, d3.proj, 64); float t[16]; mul(t, d3.world[0], d3.view); mul(m, t, d3.proj); }
  float g = st_ && !g_.flat && d3.proj[15] == 0 && d3.proj[11] != 0 ? fabsf(sh_) : 0;      // 3D сдвигает точку не дальше g * (w + conv_)
  for (int s = 0; s < 6; s++) { float v = 0, r = 0, big = 0; for (int j = 0; j < 4; j++) { float q = s < 2 ? m[4 * j + 3] * (1 + g) + (s ? -m[4 * j] : m[4 * j]) : s < 4 ? m[4 * j + 3] + (s & 1 ? -m[4 * j + 1] : m[4 * j + 1]) : s == 4 ? m[4 * j + 2] : m[4 * j + 3] - m[4 * j + 2]; if (j < 3) { v += q * b->c[j]; r += fabsf(q) * b->e[j]; big += fabsf(q * b->c[j]); } else { v += q; big += fabsf(q); } }
    if (s < 2) v += g * conv_; if (v + r < -1e-3f - big * 1e-5f) { culled_++; return 1; } }      // запас на округление
  if (d3.proj[15] == 0 && d3.proj[11] > .99f && d3.proj[11] < 1.01f) {      // отсечение за стеной тумана (без потери картинки) и далёких кустов/мелочи в «Олимпийских играх»
    float zc = m[3] * b->c[0] + m[7] * b->c[1] + m[11] * b->c[2] + m[15];
    float zr = fabsf(m[3]) * b->e[0] + fabsf(m[7]) * b->e[1] + fabsf(m[11]) * b->e[2];
    float zmin = zc - zr;
    u32 md = d3.rs[35] ? d3.rs[35] : d3.rs[140];
    if (d3.rs[28] && md == 3) { float fe = fl(d3.rs[37]); if (fe > 1.f && zmin > fe) { culled_++; return 1; } }
#ifdef KAL_OLYMPIC
    if (zmin > 55.f && (d3.rs[15] || (d3.rs[27] && d3.rs[19] == 5 && d3.rs[20] == 6))) { culled_++; return 1; }
    if (zmin > 12.f && zr * fabsf(d3.proj[5]) < zmin * .014f) { culled_++; return 1; }
#endif
  }
  return 0; }
// ---- проба: вызов нового вида (вершины, слои, режимы) первый раз рисуем отдельно и по частям и ждём видеочип. Встал – журнал назовёт вызов и часть. Каждый вид пробуется один раз, дальше всё идёт как обычно
int gfx_probe; static u32 pset_[4096], pn_;              // gfx_probe включает plat_3ds.c в самой игре; в проверках выключена
static int fresh(const Draw* d, const El* e, const u32* st, int rhw) {
  static const u8 R[] = {7, 14, 15, 19, 20, 22, 23, 25, 27, 28, 35, 52, 137, 140, 171, 174}; u32 h = 2166136261u;
#define H(v) h = (h ^ (u32)(v)) * 16777619u
  H(d->prim); H(d->indexed); H(!!d->up_v); H(!!d->up_i); H(rhw); H(g_.flat); for (int i = 0; i < 5; i++) { H(e[i].on); if (e[i].on) { H(e[i].type); H(e[i].off); H(st[e[i].stream]); } } for (u32 i = 0; i < sizeof R; i++) H(d3.rs[R[i]]);
  for (int n = 0; n < 3 && d3.tss[n][1] != 1; n++) { for (int i = 1; i < 7; i++) H(d3.tss[n][i]); H(d3.tss[n][11]); H(d3.tss[n][24]); H(d3.samp[n][7]); u32 t = d3.tex[n]; H(!!t); if (t) { H(F(t, O_FMT)); H(F(t, O_W)); H(F(t, O_H)); H(F(t, O_LEVELS)); H(isrt(t)); } }
#undef H
  if (!h) h = 1; u32 k = h >> 7 & 4095; for (int i = 0; i < 4096; i++, k = k + 1 & 4095) { if (pset_[k] == h) return 0; if (!pset_[k]) { if (pn_ > 3500) return 0; pset_[k] = h; pn_++; return 1; } } return 0; }
static void tell(const Draw* d, const El* e, const u32* st, const u8* const* base, u32 nv, int rhw) {
  LOG("вид %u: фигура %u, вершин %u, индексы %u, rhw %d, цель %dx%d; тест: z %u/%u a %u/%u смесь %u:%u/%u туман %u свет %u отсеч %u", pn_, d->prim, nv, d->indexed, rhw, g_.w, g_.h, d3.rs[7], d3.rs[23], d3.rs[15], d3.rs[25], d3.rs[27], d3.rs[19], d3.rs[20], d3.rs[28], d3.rs[137], d3.rs[22]);
  char b[180]; int n = 0; b[0] = 0; for (int i = 0; i < 5; i++) if (e[i].on) n += snprintf(b + n, sizeof b - n, " %d:тип%u+%u/%u@%x", i, e[i].type, e[i].off, st[e[i].stream], (u32)osConvertVirtToPhys(base[e[i].stream] + e[i].off)); LOG(" вершины%s", b);
  for (int k = 0; k < 3 && d3.tss[k][1] != 1; k++) { u32 t = d3.tex[k]; C3D_Tex* x = t ? texture(t) : 0; LOG(" слой %d: %u(%x,%x) %u(%x,%x) картинка %ux%u вид %u уровней %u -> %ux%u вид %u ур %u @%x", k, d3.tss[k][1], d3.tss[k][2], d3.tss[k][3], d3.tss[k][4], d3.tss[k][5], d3.tss[k][6], t ? F(t, O_W) : 0, t ? F(t, O_H) : 0, t ? F(t, O_FMT) : 0, t ? F(t, O_LEVELS) : 0, x ? x->width : 0, x ? x->height : 0, x ? (u32)x->fmt : 0, x ? (u32)x->maxLevel : 0, x ? (u32)osConvertVirtToPhys(x->data) : 0); }
  if (e[0].on && nv) { const float* v = (const float*)(base[e[0].stream] + e[0].off + (d->indexed ? d->min : 0) * st[e[0].stream]); LOG(" первая вершина %.3f %.3f %.3f %.3f", v[0], v[1], v[2], rhw ? v[3] : 1.f); } }
static int part(const char* n) {                          // выполнить накопленное и начать кадр заново
  u64 t = svcGetSystemTick(); plat_at = 1; C3D_FrameSplit(GX_CMDLIST_FLUSH); C3D_FrameEnd(0); while (!C3D_FrameBegin(C3D_FRAME_NONBLOCK)) { if (svcGetSystemTick() - t > SYSCLOCK_ARM11) { LOG("видеочип ЗАВИС: %s (вид %u, кадр %u)", n, pn_, d3.frame); plat_exit(7); } svcSleepThread(100000); }
  plat_at = 0; fast_on_ = 0; C3D_BindProgram(&pr_); C3D_FrameDrawOn(g_.t); chg_ = 1; return 1; }      // FrameDrawOn ставит окно во всю цель: в 3D следующий вызов попал бы мимо своего глаза
static u64 tdraw_;                                       // время в отрисовке за кадр, такты
static void thin(const Draw* d);
int wide_2d(void);                                       // cheats.c: игра сейчас рисует камерой надписей и значков
static int full(const Draw* d, const El* p, const u8* v, u32 st, u32 nv, int rhw) {      // затемнение или полоса во всю ширину кадра: её тянем до краёв
  if (p->type < 2) return 0; float lo = 1e30f, hi = -1e30f, m[16], t[16]; if (!rhw) { mul(t, d3.world[0], d3.view); mul(m, t, d3.proj); } u32 a = d->indexed ? d->min : 0, n = d->indexed ? d->nv : nv; if (n > 64) return 0;
  for (u32 i = 0; i < n; i++) { const float* q = (const float*)(v + (a + i) * st); float x = rhw ? q[0] : ((q[0] * m[0] + q[1] * m[4] + q[2] * m[8] + m[12]) + 1) / 2 * d3.vp[2]; if (x < lo) lo = x; if (x > hi) hi = x; } return hi - lo > .95f * bw_; }
static int room(void) { u32 *b, n, o; GPUCMD_GetBuffer(&b, &n, &o); if (o + 2048 < n) return 1; LOG1("команды кадра не помещаются, остаток кадра не рисуем"); return 0; }      // иначе libctru останавливает программу; самый длинный вызов на два глаза – меньше 2048 слов
static void draw_(const Draw* d) {
  if (!d->count || !d3.rt || !use(d3.rt) || !room()) return; if (d->prim < 4) { thin(d); return; }
  El e[5]; int rhw = layout(e); if (!e[0].on) return; u32 nv = verts(d->prim, d->count); if (!rhw && hidden(d, &e[0], nv)) return; clr_m_ = 0; u32 n = d->indexed ? d->nv : nv, first = d->indexed ? d->min : d->start; const u8* base[8]; u32 st[8];
  for (int s = 0; s < 8; s++) { int use = 0; for (int i = 0; i < 5; i++) use |= e[i].on && e[i].stream == (u32)s; if (!use) continue;
    if (d->up_v) { st[s] = d->stride; u8* q = ring(n * d->stride); if (!q) return; u32 f0 = d->indexed ? d->min : 0; memcpy(q, M + d->up_v + f0 * d->stride, n * d->stride); svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)q, n * d->stride); base[s] = q - f0 * d->stride; continue; }
    u32 vb = d3.vb[s]; if (!vb) return; st[s] = d3.vbstride[s]; u32 lo = d3.vboff[s] + (first + (d->indexed ? d->base : 0)) * st[s];
    if (lo + n * st[s] > F(vb, O_SIZE)) { LOG1("вершины за концом буфера: %u + %u*%u > %u", lo, n, st[s], F(vb, O_SIZE)); return; }
    if (F(vb, O_USAGE) & 0x200) { u8* q = ring(n * st[s]); if (!q) return; memcpy(q, M + F(vb, O_DATA) + lo, n * st[s]); svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)q, n * st[s]); base[s] = d->indexed ? q - first * st[s] : q; }   // игра перепишет буфер раньше, чем его прочтёт видеочип
    else { flush(vb); F(vb, O_FREE) = fr_; base[s] = M + F(vb, O_DATA) + (d->indexed ? lo - first * st[s] : lo); } }
  C3D_AttrInfo* a = C3D_GetAttrInfo(); AttrInfo_Init(a); C3D_BufInfo* b = C3D_GetBufInfo(); BufInfo_Init(b);
  for (int i = 0; i < 5; i++) if (e[i].on) { AttrInfo_AddLoader(a, i, TY[e[i].type], TN[e[i].type]); }
    else { int id = AttrInfo_AddFixed(a, i); if (i == 2) C3D_FixedAttribSet(id, 255, 255, 255, 255); else C3D_FixedAttribSet(id, 0, 0, 0, 1); }
  bufs(b, e, base, st); C3D_AttrInfo ai = *a; C3D_BufInfo bi = *b;
  static int key_ = -1; int key = rhw | e[2].on << 1 | e[1].on << 2; if (key != key_) { key_ = key; d3.dirty |= DX; }
  for (int i = 0; i < 3; i++) if (d3.tex[i]) { u32 h = F(d3.tex[i], O_HOST); if (!h || tx_[h].obj != d3.tex[i] || tx_[h].gen != F(d3.tex[i], O_GEN)) d3.dirty |= DT; }   // картинку переписали
  { int m = wide_ && !g_.flat && wide_2d(); if (m) m = !full(d, &e[0], base[e[0].stream] + e[0].off, st[e[0].stream], nv, rhw); if (m != mid_) { mid_ = m; d3.dirty |= DS | DT; } }
  int want_fast = !rhw && !g_.flat && !d3.rs[137] && d3.tss[1][1] == 1 && (d3.tss[0][11] >> 16) == 0 && (d3.tss[0][24] & 7) < 2 && !gfx_probe && fu_wvp_ >= 0;
  bind_prog(want_fast);
  if (d3.dirty & DT) combiners(rhw); if (d3.dirty & DS) state(rhw); if (d3.dirty & DX) uniforms(rhw, e[2].on, e[1].on); d3.dirty = 0;
  static const u16 pm[7] = {0, 0, 0, 0, GPU_TRIANGLES, GPU_TRIANGLE_STRIP, GPU_TRIANGLE_FAN};
  const u8* ix = 0; u32 f = d->up_i ? d->up_ifmt : d3.ib ? F(d3.ib, O_FMT) : 0, sz = f == 102 ? 4 : 2; if (d->indexed && !f) return;
  if (!d->indexed) ; else if (d->up_i || sz == 4 || F(d3.ib, O_USAGE) & 0x200) { u16* q = ring(nv * 2); if (!q) return; const u8* s = M + (d->up_i ? d->up_i : F(d3.ib, O_DATA) + d->start * sz); if (sz == 2) memcpy(q, s, nv * 2); else for (u32 i = 0; i < nv; i++) q[i] = (u16)((u32*)s)[i]; svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)q, nv * 2); ix = (u8*)q; }
  else { flush(d3.ib); F(d3.ib, O_FREE) = fr_; ix = M + F(d3.ib, O_DATA) + d->start * 2; }
#define GO() do { if (d->indexed) EYES(C3D_DrawElements(pm[d->prim], nv, C3D_UNSIGNED_SHORT, ix)); else EYES(C3D_DrawArrays(pm[d->prim], 0, nv)); } while (0)
  if (gfx_probe && fresh(d, e, st, rhw)) {
    part("вызовы до этого"); if (pn_ <= 12) tell(d, e, st, base, nv, rhw); static const char* const P[] = {"форма", "форма и картинки", "весь вызов"}; 
    for (int k = 0; k < 3; k++) {
      state(rhw); uniforms(rhw, e[2].on, e[1].on); C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false); C3D_AlphaTest(false, GPU_ALWAYS, 0); C3D_StencilTest(false, GPU_ALWAYS, 0, 0, 0); C3D_ColorLogicOp(GPU_LOGICOP_COPY); C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
      if (k) combiners(rhw); else { C3D_TexEnv* q = C3D_GetTexEnv(0); C3D_TexEnvInit(q); C3D_TexEnvSrc(q, C3D_Both, GPU_PRIMARY_COLOR, 0, 0); for (int i = 1; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i)); }
      if (k == 2) state(rhw); *C3D_GetAttrInfo() = ai; *C3D_GetBufInfo() = bi; GO(); part(P[k]); }
    return; }
  GO(); }
// ---- свои прямоугольники, линии и точки
typedef struct { float x, y, z, w; u32 c; float u, v; } Rv;
static void raw(const Rv* q, u32 n, GPU_Primitive_t p) {
  svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)q, n * sizeof(Rv)); C3D_AttrInfo* a = C3D_GetAttrInfo(); AttrInfo_Init(a); AttrInfo_AddLoader(a, 0, GPU_FLOAT, 4); int id = AttrInfo_AddFixed(a, 1); C3D_FixedAttribSet(id, 0, 0, 0, 1); AttrInfo_AddLoader(a, 2, GPU_UNSIGNED_BYTE, 4); AttrInfo_AddLoader(a, 3, GPU_FLOAT, 2); id = AttrInfo_AddFixed(a, 4); C3D_FixedAttribSet(id, 0, 0, 0, 1);
  C3D_BufInfo* b = C3D_GetBufInfo(); BufInfo_Init(b); BufInfo_Add(b, q, sizeof(Rv), 3, 0x320); EYES(C3D_DrawArrays(p, 0, n)); }
static void plain(void) {                                 // режимы для служебных прямоугольников во всю цель, координаты в её точках
  bind_prog(0); clr_m_ = 0; d3.dirty = ~0u; window(0, 0, g_.flat ? g_.w : 240, g_.flat ? g_.h : scrw()); cut(0, 0, 0, 0, 0); pm_ = 0; vo_[0] = -1; vo_[1] = 1; C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR); C3D_DepthMap(true, -1, 0); C3D_StencilTest(false, GPU_ALWAYS, 0, 0, 0); C3D_AlphaTest(false, GPU_ALWAYS, 0); C3D_CullFace(GPU_CULL_NONE); C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false); C3D_ColorLogicOp(GPU_LOGICOP_COPY);
  C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_Both, GPU_PRIMARY_COLOR, 0, 0); for (int i = 1; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i)); C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[U_RHW], true); for (int i = U_GEN0; i <= U_GEN; i++) C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[i], false);
  V4(u_[U_VPS], 2.f / g_.w, -2.f / g_.h, 0, 0); V4(u_[U_UV0], 1, 0, 0, 0); V4(u_[U_UV0] + 1, 0, 1, 0, 0); }
static void overlay(float x0, float y0, float x1, float y1, float z, u32 c, const float (*uv)[2]) {
  Rv* q = ring(4 * sizeof(Rv)); if (!q) return; for (int i = 0; i < 4; i++) q[i] = (Rv){i & 1 ? x1 : x0, i >> 1 ? y1 : y0, z, 1, c, uv ? uv[i][0] : 0, uv ? uv[i][1] : 0}; raw(q, 4, GPU_TRIANGLE_STRIP); }
static int use(u32 s) {
  begin(); u32 o = root(s); Tg n = {0};
  if (o == d3.back) n = (Tg){top_, 0, scrw(), 240, ox_, oy_, sx_, sy_};
  else { if (!isrt(o) || (o != s && F(s, O_LEVEL))) { LOG1("такая цель рисования не поддержана: вид %u, уровень %u", F(o, O_KIND), o != s ? F(s, O_LEVEL) : 0); return 0; } Tex* t = target(o); if (!t) return 0; n = (Tg){t->rt, 1, t->t.width, t->t.height, 0, 0, (float)t->t.width / F(o, O_W), (float)t->t.height / F(o, O_H)}; }
  if (n.t != g_.t) { g_ = n; C3D_FrameDrawOn(n.t); C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[U_FLAT], n.flat); d3.dirty = ~0u; } return 1; }
void gfx_clear(u32 f, u32 c, float z, u32 st) {
  if (!(f & 7) || !d3.rt || !use(d3.rt)) return; u32 o = root(d3.rt);
  // заливку памяти видеочип делает до списка команд, поэтому посреди кадра (XXL 2 чистит глубину после фона и перед надписями) чистим прямоугольником: он встаёт в очередь на своё место
  int mid = o == d3.back && d3.draws;
  if (!mid && !d3.vp[0] && !d3.vp[1] && d3.vp[2] >= F(o, O_W) && d3.vp[3] >= F(o, O_H)) {
    u32 cm = (f & 1 ? C3D_CLEAR_COLOR : 0) | (f & 6 ? C3D_CLEAR_DEPTH : 0), cv = c << 8 | c >> 24, zv = (u32)((1 - z) * 0xffffff) | st << 24;
    if (o == d3.back) {
      u32 need = cm;
      if ((need & C3D_CLEAR_COLOR) && (clr_m_ & C3D_CLEAR_COLOR) && clr_c_ == cv) need &= ~C3D_CLEAR_COLOR;
      if ((need & C3D_CLEAR_DEPTH) && (clr_m_ & C3D_CLEAR_DEPTH) && clr_z_ == zv) need &= ~C3D_CLEAR_DEPTH;
      if (!need) return;                                   // повторная заливка тем же значением до первого вызова не нужна (XXL 2 делает её трижды подряд)
      if (need & C3D_CLEAR_COLOR) clr_c_ = cv; if (need & C3D_CLEAR_DEPTH) clr_z_ = zv; clr_m_ |= need; cm = need;
    }
    C3D_RenderTargetClear(g_.t, cm, cv, zv); g_.t = 0; return; }
  plain(); C3D_DepthTest(true, GPU_ALWAYS, (f & 1 ? GPU_WRITE_COLOR : 0) | (f & 2 ? GPU_WRITE_DEPTH : 0)); if (f & 4) { C3D_StencilTest(true, GPU_ALWAYS, st, 255, 255); C3D_StencilOp(GPU_STENCIL_REPLACE, GPU_STENCIL_REPLACE, GPU_STENCIL_REPLACE); }
  overlay(g_.ox + d3.vp[0] * g_.sx, g_.oy + d3.vp[1] * g_.sy, g_.ox + (d3.vp[0] + d3.vp[2]) * g_.sx, g_.oy + (d3.vp[1] + d3.vp[3]) * g_.sy, z, c, 0); }
void gfx_fill(u32 d, const s32* r, u32 c) { if (!use(d)) return; plain(); overlay(g_.ox + r[0] * g_.sx, g_.oy + r[1] * g_.sy, g_.ox + r[2] * g_.sx, g_.oy + r[3] * g_.sy, 0, c, 0); }
void gfx_blit(u32 s, const s32* a, u32 d, const s32* b, int lin) {
  static C3D_Tex cp, bound; begin(); u32 o = root(s); float uv[4][2]; C3D_Tex* x; if (o == root(d)) { LOG1("копия картинки в саму себя"); return; }
  if (o == d3.back) {                                     // кадр 240x400 или 240x800 плитками -> текстура 256x1024
    if (!cp.data && !C3D_TexInitVRAM(&cp, 256, 1024, GPU_RGBA8) && !C3D_TexInit(&cp, 256, 1024, GPU_RGBA8)) { LOG1("нет видеопамяти под копию кадра"); return; } x = &cp;
    C3D_SyncTextureCopy(top_->frameBuf.colorBuf, GX_BUFFER_DIM(7680 >> 4, 0), cp.data, GX_BUFFER_DIM(7680 >> 4, 1024 >> 4), 7680 * (wd_ ? 100 : 50), GX_TRANSFER_RAW_COPY(1)); g_.t = 0;
    for (int i = 0; i < 4; i++) { float hx = ox_ + a[i & 1 ? 2 : 0] * sx_, hy = oy_ + a[i >> 1 ? 3 : 1] * sy_; uv[i][0] = (240 - hy) / 256; uv[i][1] = hx / 1024; } }
  else { if (!(x = texture(o))) return; for (int i = 0; i < 4; i++) { uv[i][0] = (float)a[i & 1 ? 2 : 0] / F(o, O_W); uv[i][1] = (float)a[i >> 1 ? 3 : 1] / F(o, O_H); } }
  if (!use(d)) return; plain(); bound = *x; bound.maxLevel = 0; C3D_TexSetFilter(&bound, lin ? GPU_LINEAR : GPU_NEAREST, lin ? GPU_LINEAR : GPU_NEAREST); C3D_TexSetWrap(&bound, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE); C3D_TexBind(0, &bound);
  C3D_TexEnv* e = C3D_GetTexEnv(0); C3D_TexEnvInit(e); C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, 0, 0); C3D_TexEnvSrc(e, C3D_Alpha, o == d3.back ? GPU_PRIMARY_COLOR : GPU_TEXTURE0, 0, 0);
  overlay(g_.ox + b[0] * g_.sx, g_.oy + b[1] * g_.sy, g_.ox + b[2] * g_.sx, g_.oy + b[3] * g_.sy, 0, ~0u, uv); }
void gfx_read(u32 s, u32 to, u32 pit, u32 f) {
  u32 o = root(s), W = F(o, O_W), H = F(o, O_H), w = 240, h = scrw(); const u32* p = 0; int bk = o == d3.back; if (!bk) { Tex* t = target(o); if (!t) return; w = t->t.width; h = t->t.height; p = t->t.data; }
  stall(); if (bk) p = top_->frameBuf.colorBuf; if (f != 21 && f != 22 && f != 23) { LOG1("чтение кадра в формат %u", f); return; }
  for (u32 y = 0; y < H; y++) for (u32 x = 0; x < W; x++) { u32 fx, fy; if (bk) { fx = 239 - (u32)(oy_ + (y + .5f) * sy_); fy = (u32)(ox_ + (x + .5f) * sx_); } else { fx = x * w / W; fy = y * h / H; }
    u32 v = p[(fy >> 3) * w * 8 + (fx >> 3) * 64 + MX[fy & 7] * 2 + MX[fx & 7]], q = M_ARGB(v, bk || f == 22); if (f == 23) R16(to + y * pit + x * 2) = (q >> 8 & 0xf800) | (q >> 5 & 0x7e0) | (q >> 3 & 31); else R32(to + y * pit + x * 4) = q; } }
static void thin(const Draw* d) {                         // линий и точек у PICA нет: рисуются прямоугольниками шириной в точку игры, но не тоньше точки экрана
  El e[5]; int rhw = layout(e); if (!e[0].on) return; u32 n = verts(d->prim, d->count), isz = d->up_i ? (d->up_ifmt == 102 ? 4 : 2) : d3.ib && F(d3.ib, O_FMT) == 102 ? 4 : 2, k = 0; if (d->prim == 1) n = d->count; float m[16], t[16]; if (!rhw) { mul(t, d3.world[0], d3.view); mul(m, t, d3.proj); if (d3.rs[137]) LOG1("линии и точки со светом рисуются цветом вершин"); }
  Rv* q = ring((d->prim == 3 ? n - 1 : d->prim == 2 ? n / 2 : n) * 6 * sizeof(Rv)); if (!q) return; float (*c)[7] = malloc(n * 28); if (!c) return;      // x y z w (до деления), u v, цвет
  for (u32 i = 0; i < n; i++) { u32 ix = i + (d->indexed ? 0 : d->up_v ? 0 : d->start); if (d->indexed) { u32 a = (d->up_i ? d->up_i : F(d3.ib, O_DATA) + d->start * isz) + i * isz; ix = isz == 4 ? R32(a) : R16(a); if (!d->up_v) ix += d->base; }
    const u8* v[5]; for (int j = 0; j < 5; j++) if (e[j].on) { u32 s = e[j].stream; v[j] = M + (d->up_v ? d->up_v + ix * d->stride : F(d3.vb[s], O_DATA) + d3.vboff[s] + ix * d3.vbstride[s]) + e[j].off; }
    float p[4] = {0, 0, 0, 1}; memcpy(p, v[0], rhw ? 16 : 12); if (rhw) memcpy(c[i], p, 16); else for (int j = 0; j < 4; j++) c[i][j] = p[0] * m[j] + p[1] * m[4 + j] + p[2] * m[8 + j] + m[12 + j]; c[i][4] = c[i][5] = 0; if (e[3].on) memcpy(&c[i][4], v[3], 8); u32 col = ~0u; if (e[2].on) memcpy(&col, v[2], 4); memcpy(&c[i][6], &col, 4); }
#define SCR(o, s) do { float w_ = (s)[3]; if (rhw) (o) = (Rv){(s)[0], (s)[1], (s)[2], w_}; else (o) = (Rv){d3.vp[0] + ((s)[0] / w_ + 1) / 2 * d3.vp[2], d3.vp[1] + (1 - (s)[1] / w_) / 2 * d3.vp[3], (s)[2] / w_, 1 / w_}; memcpy(&(o).c, &(s)[6], 4); (o).u = (s)[4]; (o).v = (s)[5]; } while (0)
  float px = g_.sx < 1 ? 1 / g_.sx : 1; Rv r[4];
  if (d->prim == 1) { float z = fl(d3.rs[154]); if (z < px) z = px; if (d3.rs[157]) LOG1("точки с размером от расстояния: берём постоянный"); for (u32 i = 0; i < n; i++) { if (!rhw && (c[i][2] < 0 || c[i][3] <= 0)) continue; Rv o; SCR(o, c[i]); for (int j = 0; j < 4; j++) { r[j] = o; r[j].x += (j & 1 ? z : -z) / 2; r[j].y += (j >> 1 ? z : -z) / 2; if (d3.rs[156]) { r[j].u = j & 1; r[j].v = j >> 1; } } q[k++] = r[0]; q[k++] = r[1]; q[k++] = r[2]; q[k++] = r[2]; q[k++] = r[1]; q[k++] = r[3]; } }
  else for (u32 i = 0; i + 1 < n; i += d->prim == 2 ? 2 : 1) { float a[7], b[7]; memcpy(a, c[i], 28); memcpy(b, c[i + 1], 28);
    if (!rhw) { if (a[2] < 0 && b[2] < 0) continue; float* s = a[2] < 0 ? a : b[2] < 0 ? b : 0; if (s) { float* o = s == a ? b : a, f = o[2] / (o[2] - s[2]); for (int j = 0; j < 6; j++) s[j] = o[j] + (s[j] - o[j]) * f; } if (a[3] <= 0 || b[3] <= 0) continue; }      // обрезка ближней плоскостью
    Rv A_, B_; SCR(A_, a); SCR(B_, b); float dx = B_.x - A_.x, dy = B_.y - A_.y, l = sqrtf(dx * dx + dy * dy); if (l < 1e-6f) { dx = 1; dy = 0; l = 1; } dx *= px / 2 / l; dy *= px / 2 / l; r[0] = r[1] = A_; r[2] = r[3] = B_; r[0].x += -dx - dy; r[0].y += -dy + dx; r[1].x += -dx + dy; r[1].y += -dy - dx; r[2].x += dx - dy; r[2].y += dy + dx; r[3].x += dx + dy; r[3].y += dy - dx;
    q[k++] = r[0]; q[k++] = r[1]; q[k++] = r[2]; q[k++] = r[2]; q[k++] = r[1]; q[k++] = r[3]; }
  free(c); if (!k) return; bind_prog(0); clr_m_ = 0; combiners(1); state(1); C3D_CullFace(GPU_CULL_NONE); { int persp = !rhw && d3.proj[15] == 0 && d3.proj[11] != 0; uniforms(persp ? 2 : 1, 1, 0); } raw(q, k, GPU_TRIANGLES); d3.dirty = ~0u; }
void gfx_draw(const Draw* d) { u64 t = svcGetSystemTick(); draw_(d); tdraw_ += svcGetSystemTick() - t; }
// Проверка видеочипа при запуске, по одному действию: на консоли он может встать там, где эмулятор прощает, и тогда журнал назовёт действие. Занимает несколько кадров
static int done(const char* n) {
  u64 t = svcGetSystemTick(); C3D_FrameSplit(GX_CMDLIST_FLUSH); C3D_FrameEnd(0); while (!C3D_FrameBegin(C3D_FRAME_NONBLOCK)) { if (svcGetSystemTick() - t > SYSCLOCK_ARM11) { u32 s = 0; GSPGPU_ReadHWRegs(0x400034, &s, 4); LOG("видеочип: %s – ЗАВИС, состояние %08x", n, s); return 0; } svcSleepThread(200000); }
  C3D_FrameEnd(0); LOG("видеочип: %s – верно, %u мкс", n, (u32)((svcGetSystemTick() - t) / (SYSCLOCK_ARM11 / 1000000))); return 1; }
static void selftest(void) {
  extern int ui_load(void), gfx_hold; Tg was = g_; int ok; plat_at = 1;
  C3D_FrameBegin(C3D_FRAME_SYNCDRAW); C3D_RenderTargetClear(top_, C3D_CLEAR_ALL, 255, 0); ok = done("заливка");
  if (ok) { C3D_FrameBegin(C3D_FRAME_SYNCDRAW); eye_[0]->used = true; ok = done("вывод на экран"); }
  // дальше рисование от простого к сложному: шейдер роликов; он же с постоянными значениями вместо массивов; полный шейдер игры
  static shaderProgram_s sp; DVLB_s* sd = DVLB_ParseFile((u32*)film_shbin, film_shbin_size); shaderProgramInit(&sp); shaderProgramSetVsh(&sp, &sd->DVLE[0]); int um = shaderInstanceGetUniformLocation(sp.vertexShader, "mvp");
  for (int k = 0; ok && k < 4; k++) {
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW); ri_ = 0; rp_ = xi_ = 0; g_ = (Tg){top_, 0, 400, 240, ox_, oy_, sx_, sy_}; fast_on_ = 0; C3D_BindProgram(k < 2 ? &sp : k == 2 ? &pr_ : &fpr_); C3D_FrameDrawOn(top_); if (k == 2) C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_[U_FLAT], 0);
    if (k == 3) { plain(); fast_on_ = 1; C3D_BindProgram(&fpr_); pm_ = 1; wx_[0] = 1; wx_[1] = wx_[2] = wx_[3] = 0; ww_[0] = ww_[1] = ww_[2] = 0; ww_[3] = 1; chg_ = 1; for (int j = 1; j < 4; j++) V4(fu_wvp_ + j, 0, j == 1, 0, j == 3 ? 1 : j == 2 ? .5f : 0); Rv* q = ring(4 * sizeof(Rv)); for (int j = 0; j < 4; j++) q[j] = (Rv){j & 1 ? 1 : -1, j >> 1 ? 1 : -1, 0, 1, 0xff000000, 0, 0}; raw(q, 4, GPU_TRIANGLE_STRIP); }
    else if (k == 2) { plain(); overlay(0, 0, 400, 240, 0, 0xff000000, 0); }
    else { plain(); C3D_BindProgram(&sp); for (int j = 0; j < 4; j++) V4(um + j, j == 0, j == 1, 0, j == 3 ? 1 : j == 2 ? -.5f : 0); C3D_SetViewport(0, 0, 240, 400); C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0); Rv* q = ring(4 * sizeof(Rv)); for (int j = 0; j < 4; j++) q[j] = (Rv){j & 1 ? 1 : -1, j >> 1 ? 1 : -1, 0, 1, 0xff000000, 0, 0};
      GSPGPU_FlushDataCache(q, 4 * sizeof(Rv)); C3D_AttrInfo* a = C3D_GetAttrInfo(); AttrInfo_Init(a); AttrInfo_AddLoader(a, 0, GPU_FLOAT, 4); AttrInfo_AddLoader(a, 1, GPU_UNSIGNED_BYTE, 4); AttrInfo_AddLoader(a, 2, GPU_FLOAT, 2); if (k) for (int j = 3; j < 5; j++) C3D_FixedAttribSet(AttrInfo_AddFixed(a, j), 0, 0, 0, 1);
      C3D_BufInfo* b = C3D_GetBufInfo(); BufInfo_Init(b); BufInfo_Add(b, q, sizeof(Rv), 3, 0x210); C3D_DrawArrays(GPU_TRIANGLE_STRIP, 0, 4); }
    static const char* const N[] = {"простой шейдер", "постоянные значения", "шейдер игры", "быстрый шейдер"}; ok = done(N[k]); }
  if (!ok) plat_exit(7);                                  // покажет журнал на нижнем экране
  g_ = was; g_.t = 0; fast_on_ = 0; C3D_BindProgram(&pr_); d3.dirty = ~0u; plat_at = 0; if (gfx_hold) ui_load(); }
extern int gfx_hold;                                     // plat_3ds_ui.c: наверху картинка загрузки, до первого рисования игры кадры не показываем
void gfx_present(void) {
  begin(); use(d3.back); int W = scrw();
  if (ox_ || oy_) { plain(); if (ox_) { overlay(0, 0, ox_, 240, 0, 0xff000000, 0); overlay(W - ox_, 0, W, 240, 0, 0xff000000, 0); } if (oy_) { overlay(0, 0, W, oy_, 0, 0xff000000, 0); overlay(0, 240 - oy_, W, 240, 0, 0xff000000, 0); } }
  if (d3.draws && gfx_hold) { gfx_hold = 0; C3D_RenderTargetSetOutput(wd_ ? eye_[2] : eye_[0], GFX_TOP, GFX_LEFT, XFER); if (st_) { gfxSetWide(false); gfxSet3D(true); } else { gfxSet3D(false); gfxSetWide(wd_ != 0); } } eye_[0]->used = !gfx_hold && !wd_; eye_[1]->used = st_ && !gfx_hold; eye_[2]->used = !gfx_hold && wd_; float cb = C3D_GetCmdBufUsage(); plat_at = 2; { u64 t0 = svcGetSystemTick(); vsync(); twait_ += svcGetSystemTick() - t0; } C3D_FrameSplit(GX_CMDLIST_FLUSH); C3D_FrameEnd(0); plat_at = 0; inframe_ = 0; if (cb > .8f) LOG1("буфер команд занят на %d %%", (int)(cb * 100));
  if (d3.frame < 5 || d3.frame % 120 == 0) LOG("кадр %u: вызовов %u (за кадром %u), треугольников %u, отрисовка %.2f мс из %.1f, память игры %u КБ (пик %u), linear свободно %u КБ, VRAM %u КБ, куча %u КБ", d3.frame, d3.draws, culled_, d3.prims, tdraw_ / (SYSCLOCK_ARM11 / 1000.0), (double)C3D_GetProcessingTime(), mem_used >> 10, mem_peak >> 10, (u32)linearSpaceFree() >> 10, (u32)vramSpaceFree() >> 10, (u32)mallinfo().arena >> 10);
  { static u32 n, k; static u64 s0; u64 t = svcGetSystemTick(); if (!s0) s0 = tlast_ = t; u32 ms = (t - tlast_) / (SYSCLOCK_ARM11 / 1000); tlast_ = t; if (ms > tmax_) tmax_ = ms; tsum_ += tdraw_; gsum_ += (u64)(C3D_GetDrawingTime() * 1000); n++;      // раз в секунду – кадры в секунду, раз в 10 секунд – строка в журнал
    if (t - s0 >= SYSCLOCK_ARM11) { gfx_fps = (int)(n * (float)SYSCLOCK_ARM11 / (t - s0) + .5f); static u32 N; N += n; n = 0; s0 = t; if (++k == 10) { const float q = SYSCLOCK_ARM11 / 1000.f; LOG("скорость: %.1f кадров в секунду, худший кадр %u мс; на кадр: отрисовка %.1f, ожидание %.1f, видеочип %.1f мс; звук %u мс в секунду", N / 10.f, tmax_, tsum_ / q / N, twait_ / q / N, gsum_ / 1000.f / N, (u32)(snd_time / q / 10)); snd_time = 0; k = N = tmax_ = 0; tsum_ = twait_ = gsum_ = 0; } } }
  gfx_last[0] = tdraw_ / (SYSCLOCK_ARM11 / 1000000); gfx_last[1] = culled_; tdraw_ = 0; culled_ = 0; spent_ = 0; }
u32 gfx_hash(void) { stall(); const u32* p = top_->frameBuf.colorBuf; u32 h = 2166136261u; for (u32 i = 0; i < 240 * ((st_ || wd_) ? 800 : 400); i++) h = (h ^ p[i]) * 16777619u; return h; }      // для проверки: весь кадр одним числом, оба глаза
void gfx_prog(void) { fast_on_ = 0; C3D_BindProgram(&pr_); }          // перед удалением чужого шейдера: citro3d при следующей смене заглядывает в прежний, и удалённый роняет консоль
void* gfx_film(int on) {                                  // показ ролика (plat_3ds_film.c) берёт видеочип себе: 1 – закончить свой кадр, 0 – вернуть экран. 0 в ответ – рисование ещё не заводили
  if (!inited_) return 0; if (on) { if (inframe_) { C3D_FrameEnd(0); inframe_ = 0; } gfxSetWide(false); return top_; }
  C3D_RenderTargetSetOutput(wd_ ? eye_[2] : eye_[0], GFX_TOP, GFX_LEFT, XFER); C3D_RenderTargetSetOutput(eye_[1], GFX_TOP, GFX_RIGHT, XFER); if (st_) { gfxSetWide(false); gfxSet3D(true); } else { gfxSet3D(false); gfxSetWide(wd_ != 0); } g_.t = 0; d3.dirty = ~0u; return top_; }
