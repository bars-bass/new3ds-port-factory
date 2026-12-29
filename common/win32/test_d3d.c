// Проверка отрисовки без запуска игры: сцены через те же вызовы Direct3D 9, какими пользуется игра.
#include <3ds.h>
#include "gfx.h"
#include <math.h>
static Ctx* c_; static u32 dev_, w_, h_; static int bad_, all_;
static u32 vc(u32 o, const char* m, int n, u32* a) {       // метод COM по имени
  u32 f = rt_host(m), v[12] = {o}; for (int i = 0; i < n; i++) v[i + 1] = a[i];
  if (!f) { LOG("нет метода %s", m); return ~0u; } switch (n) { case 0: return rt_call(c_, f, 1, v[0]); case 1: return rt_call(c_, f, 2, v[0], v[1]); case 2: return rt_call(c_, f, 3, v[0], v[1], v[2]); case 3: return rt_call(c_, f, 4, v[0], v[1], v[2], v[3]); case 4: return rt_call(c_, f, 5, v[0], v[1], v[2], v[3], v[4]); case 5: return rt_call(c_, f, 6, v[0], v[1], v[2], v[3], v[4], v[5]); case 6: return rt_call(c_, f, 7, v[0], v[1], v[2], v[3], v[4], v[5], v[6]); case 7: return rt_call(c_, f, 8, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]); default: return rt_call(c_, f, 9, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]); } }
#define NA_(...) (sizeof((u32[]){0, ##__VA_ARGS__}) / 4 - 1)
#define D(m, ...) vc(dev_, "IDirect3DDevice9_" #m, NA_(__VA_ARGS__), (u32[]){__VA_ARGS__ + 0})
#define O(o, m, ...) vc(o, #m, NA_(__VA_ARGS__), (u32[]){__VA_ARGS__ + 0})
#define RS(s, v) D(SetRenderState, s, v)
#define TS(n, s, v) D(SetTextureStageState, n, s, v)
static u32 fb(float f) { u32 v; memcpy(&v, &f, 4); return v; }
static u32 put(const void* p, u32 n) { u32 a = galloc(n); memcpy(M + a, p, n); return a; }
static void mat(u32 t, const float* m) { u32 a = put(m, 64); D(SetTransform, t, a); gfree(a); }
static u32 out(void) { static u32 p; if (!p) p = galloc0(64); return p; }
static void shot1(const char* n, int side) {                          // кадр уже показан: снимаем верхний экран
  gspWaitForVBlank(); gspWaitForVBlank(); u16 h, w; u8* f = gfxGetFramebuffer(GFX_TOP, side, &h, &w); int W = w, H = h; u32 z = 54 + W * H * 3; GSPGPU_InvalidateDataCache(f, W * H * 3); u8* o = calloc(1, z);
#define P4(a, v) do { u32 q_ = (v); memcpy(o + (a), &q_, 4); } while (0)
  o[0] = 'B'; o[1] = 'M'; P4(2, z); P4(10, 54); P4(14, 40); P4(18, W); P4(22, H); o[26] = 1; o[28] = 24; P4(34, W * H * 3); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) memcpy(o + 54 + (y * W + x) * 3, f + (x * H + y) * 3, 3);
  char p[96]; snprintf(p, sizeof p, GAME_DIR "/%s.bmp", n); FILE* q = fopen(p, "wb"); if (q) { fwrite(o, 1, z, q); fclose(q); } free(o); }
static void shot(const char* n) { shot1(n, GFX_LEFT); if (gfxIs3D()) { char r[64]; snprintf(r, sizeof r, "%s_r", n); shot1(r, GFX_RIGHT); } }
static void device(u32 w, u32 h) { w_ = w; h_ = h; u32 d = rt_call(c_, rt_host("Direct3DCreate9"), 1, 31), pp = galloc0(64); R32(pp) = w; R32(pp + 4) = h; R32(pp + 8) = 22; R32(pp + 12) = 1; R32(pp + 32) = 1; R32(pp + 36) = 75; u32 r = O(d, IDirect3D9_CreateDevice, 0, 1, 0, 0x40, pp, out()); dev_ = R32(out()); LOG("устройство %x, ответ %x", dev_, r); }
// ---- сцена 1: уровень из файла просмотра (XLV1), кадр должен совпасть с level-view
static u32 rd32(FILE* f) { u32 v = 0; fread(&v, 4, 1, f); return v; }
typedef struct { s32 tex; u32 fv, fi, n; float lo[3], hi[3]; u32 fl; } B;
extern int gfx_nocull, gfx_budget; extern u32 gfx_last[2]; u32 gfx_hash(void);
static void look(const float* cam, float yaw, float* d, float* v) {
  float pit = cam[4], d_[3] = {sinf(yaw) * cosf(pit), sinf(pit), cosf(yaw) * cosf(pit)}; memcpy(d, d_, 12); float z[3] = {-d[0], -d[1], -d[2]}, l = sqrtf(z[0] * z[0] + z[2] * z[2]), x[3] = {z[2] / l, 0, -z[0] / l}, y[3] = {z[1] * x[2], z[2] * x[0] - z[0] * x[2], -z[1] * x[0]};
  float v_[16] = {x[0], y[0], z[0], 0, x[1], y[1], z[1], 0, x[2], y[2], z[2], 0, -(x[0] * cam[0] + x[1] * cam[1] + x[2] * cam[2]), -(y[0] * cam[0] + y[1] * cam[1] + y[2] * cam[2]), -(z[0] * cam[0] + z[1] * cam[1] + z[2] * cam[2]), 1}; memcpy(v, v_, 64); }
static void parts(const B* b, u32 nb, const u32* tex, u32 nv, const float* cam, const float* d) {
    for (int ps = 0; ps < 2; ps++) { RS(27, ps); RS(15, ps); RS(25, 5); RS(24, 8); static u8 done[4096]; memset(done, 0, sizeof done);
      for (u32 k = 0; k < nb; k++) { u32 i = k; if (ps) { float best = -1e9f; i = ~0u; for (u32 j = 0; j < nb; j++) if (b[j].fl & 1 && !done[j]) { float q = 0; for (int m = 0; m < 3; m++) q += ((b[j].lo[m] + b[j].hi[m]) / 2 - cam[m]) * d[m]; if (q > best) { best = q; i = j; } } if (i == ~0u) break; done[i] = 1; } else if (b[i].fl & 1) continue;
        D(SetTexture, 0, b[i].tex >= 0 ? tex[b[i].tex] : 0); TS(0, 1, b[i].tex >= 0 ? 4 : 3); TS(0, 4, b[i].tex >= 0 ? 4 : 3); TS(0, 6, 0); TS(0, 3, 0); D(DrawIndexedPrimitive, 4, b[i].fv, 0, 65535 < nv - b[i].fv ? 65535 : nv - b[i].fv, b[i].fi, b[i].n / 3); } } }
static void level(const char* file, const float* cam) {
  static const u8 X[8] = {0, 1, 4, 5, 16, 17, 20, 21}; FILE* f = fopen(file, "rb"); if (!f) { LOG("нет %s", file); return; } setvbuf(f, 0, _IOFBF, 128 << 10); rd32(f); u32 nt = rd32(f); u32* tex = calloc(nt, 4);
  for (u32 i = 0; i < nt; i++) { u32 wh = rd32(f), w = wh & 0xffff, h = wh >> 16, fmt = rd32(f), n = rd32(f), b = fmt ? 3 : 4; u8* s = malloc(n); fread(s, 1, n, f); D(CreateTexture, w, h, 0, 0, fmt ? 22 : 21, 1, out()); u32 t = tex[i] = R32(out()); u32 *prev = 0, lv = O(t, IDirect3DTexture9_GetLevelCount);
    u32* p = malloc(w * h * 4); for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) { u32 yy = y, k = (yy >> 3) * w * 8 + (x >> 3) * 64 + X[yy & 7] * 2 + X[x & 7]; const u8* q = s + k * b; p[y * w + x] = b == 4 ? (u32)q[3] << 16 | q[2] << 8 | q[1] | (u32)q[0] << 24 : (u32)q[2] << 16 | q[1] << 8 | q[0] | 0xff000000; }
    for (u32 l = 0; l < lv; l++) { O(t, IDirect3DTexture9_LockRect, l, out(), 0, 0); u32 pit = R32(out()), a = R32(out() + 4); for (u32 y = 0; y < h; y++) memcpy(M + a + y * pit, p + y * w, w * 4); O(t, IDirect3DTexture9_UnlockRect, l);
      u32 w2 = w > 1 ? w / 2 : 1, h2 = h > 1 ? h / 2 : 1; for (u32 y = 0; y < h2; y++) for (u32 x = 0; x < w2; x++) { u32 r = 0; for (int k = 0; k < 32; k += 8) { u32 m = 0; for (int j = 0; j < 4; j++) { u32 xx = 2 * x + (j & 1), yy = 2 * y + (j >> 1); m += p[(yy < h ? yy : h - 1) * w + (xx < w ? xx : w - 1)] >> k & 255; } r |= (m / 4) << k; } p[y * w2 + x] = r; } w = w2; h = h2; }
    free(p); free(s); (void)prev; }
  u32 nv = rd32(f), ni = rd32(f); D(CreateVertexBuffer, nv * 24, 8, 0, 1, out(), 0); u32 vb = R32(out()); O(vb, IDirect3DVertexBuffer9_Lock, 0, 0, out(), 0); u32 a = R32(out()); fread(M + a, 24, nv, f);
  for (u32 i = 0; i < nv; i++) { u8* v = M + a + 24 * i; u8 t = v[12]; v[12] = v[14]; v[14] = t; float y; memcpy(&y, v + 20, 4); y = 1 - y; memcpy(v + 20, &y, 4); } O(vb, IDirect3DVertexBuffer9_Unlock);
  D(CreateIndexBuffer, ni * 2, 8, 101, 1, out(), 0); u32 ib = R32(out()); O(ib, IDirect3DIndexBuffer9_Lock, 0, 0, out(), 0); fread(M + R32(out()), 2, ni, f); O(ib, IDirect3DIndexBuffer9_Unlock);
  u32 nb = rd32(f); rd32(f); B* b = malloc(nb * sizeof(B)); fread(b, sizeof(B), nb, f); fclose(f); LOG("уровень: частей %u, текстур %u, память игры %u КБ, linear свободно %u КБ", nb, nt, mem_used >> 10, (u32)linearSpaceFree() >> 10);
  float d[3], v[16], in[5]; if (cam[0] > 1e8f) { memcpy(in, cam, 20); const B* m = &b[nb / 2]; in[0] = (m->lo[0] + m->hi[0]) / 2; in[1] = m->hi[1] + 2; in[2] = (m->lo[2] + m->hi[2]) / 2; cam = in; }      // место не задано: над серединой одной из частей
  look(cam, cam[3], d, v);
  float ys = 1 / tanf(50 * 3.14159265f / 360), n = .3f, fr = 600, p[16] = {ys * 240 / 400, 0, 0, 0, 0, ys, 0, 0, 0, 0, fr / (n - fr), -1, 0, 0, n * fr / (n - fr), 0}; mat(2, v); mat(3, p);
  RS(23, 2);                                              // строго меньше, как в level-view: иначе у двусторонних листьев побеждает другая сторона
  RS(22, 1); RS(137, 0); RS(19, 5); RS(20, 6); D(SetSamplerState, 0, 5, 2); D(SetSamplerState, 0, 6, 2); D(SetSamplerState, 0, 7, 2); D(SetFVF, 0x142); D(SetStreamSource, 0, vb, 0, 24); D(SetIndices, ib);
#define FRAME do { D(BeginScene); D(Clear, 0, 0, 3, 0xff000000, fb(1), 0); parts(b, nb, tex, nv, cam, d); D(EndScene); u64 t = plat_us(); D(Present, 0, 0, 0, 0); shown = (u32)(plat_us() - t); } while (0)
  u32 shown = 0; for (int i = 0; i < 3; i++) { FRAME; LOG("кадр уровня: показ %u мкс", shown); } shot("d3d_level");
  gfx_budget = 1 << 30; int bad = 0, same = 0; u32 was = 0, us[2] = {0}, cut = 0; for (int k = 0; k < 8; k++) {      // восемь сторон: кадр с отсечением и без него должен совпасть до точки
    look(cam, cam[3] + k * .7853982f, d, v); mat(2, v); u32 h[2]; for (int off = 1; off >= 0; off--) { gfx_nocull = off; for (int i = 0; i < (k ? 1 : 3); i++) FRAME; us[off] += gfx_last[0]; if (!off) cut += gfx_last[1]; h[off] = gfx_hash(); }
    if (h[0] != h[1]) { bad++; LOG("ОШИБКА поворот %d: кадры разные", k * 45); } same += k && h[0] == was; was = h[0]; }
  LOG("%s отсечение не меняет кадр: разных %d из 8, одинаковых соседних видов %d; частей %u, за кадром в среднем %u, подготовка %u мкс вместо %u", bad || same ? "ОШИБКА" : "верно", bad, same, nb, cut / 8, us[0] / 8, us[1] / 8); }
// ---- сцена 2: плитки с заранее посчитанным цветом
typedef struct { float x, y, z, w; u32 c; float u, v; } Q;
static void quad(int i, u32 col, float z) { float x = 20 + i % 10 * 60, y = 20 + i / 10 * 60; Q q[4] = {{x, y, z, 1, col, 0, 0}, {x + 50, y, z, 1, col, 1, 0}, {x, y + 50, z, 1, col, 0, 1}, {x + 50, y + 50, z, 1, col, 1, 1}}; u32 a = put(q, sizeof q); D(SetFVF, 0x144); D(DrawPrimitiveUP, 5, 2, a, sizeof(Q)); gfree(a); }
static struct { int i, dx, dy; u32 want; const char* n; } ex_[100]; static int en_;
static void at(int i, int dx, int dy, u32 rgb, const char* n) { ex_[en_].i = i; ex_[en_].dx = dx; ex_[en_].dy = dy; ex_[en_].want = rgb; ex_[en_++].n = n; }
static void want(int i, u32 rgb, const char* n) { at(i, 0, 0, rgb, n); }
static u32 solid(u32 f, const void* px, u32 n, u32 w, u32 h) { D(CreateTexture, w, h, 1, 0, f, 1, out()); u32 t = R32(out()); O(t, IDirect3DTexture9_LockRect, 0, out(), 0, 0); u32 a = R32(out() + 4), z = F(t, O_SIZE); for (u32 i = 0; i < z; i++) R8(a + i) = ((const u8*)px)[i % n]; O(t, IDirect3DTexture9_UnlockRect, 0); return t; }
static void tss(u32 op, u32 a1, u32 a2, u32 aop, u32 b1, u32 b2) { TS(0, 1, op); TS(0, 2, a1); TS(0, 3, a2); TS(0, 4, aop); TS(0, 5, b1); TS(0, 6, b2); }
static void scene(void) {
  en_ = 0; RS(28, 0); RS(27, 0); RS(15, 0); RS(168, 15); D(SetTexture, 0, 0);
  D(BeginScene); D(Clear, 0, 0, 3, 0xff204060, fb(1), 0); RS(22, 1); RS(137, 0); RS(7, 0); int i = 0;
  tss(3, 2, 0, 3, 2, 0); quad(i, 0xffff8000, 0); want(i++, 0xff8000, "цвет вершины");
  u32 t32 = solid(21, (u32[]){0xff80c040}, 4, 8, 8), t565 = solid(23, (u16[]){0xf81f}, 2, 16, 16), t1555 = solid(25, (u16[]){0x83e0}, 2, 8, 8), t4444 = solid(26, (u16[]){0xf08f}, 2, 8, 8), tl8 = solid(50, (u8[]){0x90}, 1, 8, 8), t1 = solid(0x31545844, (u8[]){0, 0xf8, 0x1f, 0, 0, 0, 0, 0}, 8, 8, 8), t5 = solid(0x35545844, (u8[]){255, 0, 0, 0, 0, 0, 0, 0, 0xe0, 7, 0, 0, 0, 0, 0, 0}, 16, 8, 8), tsm = solid(21, (u32[]){0xff3060ff}, 4, 2, 2), t30 = solid(21, (u32[]){0x40ffffff}, 4, 8, 8);
  tss(2, 2, 0, 2, 2, 0); struct { u32 t, c; const char* n; } T[] = {{t32, 0x80c040, "A8R8G8B8"}, {t565, 0xff00ff, "R5G6B5"}, {t1555, 0x00ff00, "A1R5G5B5"}, {t4444, 0x0088ff, "A4R4G4B4"}, {tl8, 0x909090, "L8"}, {t1, 0xff0000, "DXT1"}, {t5, 0x00ff00, "DXT5"}, {tsm, 0x3060ff, "2x2"}};
  for (int k = 0; k < 8; k++) { D(SetTexture, 0, T[k].t); quad(i, 0xffffffff, 0); want(i++, T[k].c, T[k].n); }
  D(SetTexture, 0, t32); tss(4, 2, 0, 2, 2, 0); quad(i, 0xff8080ff, 0); want(i++, 0x406040, "MODULATE");
  tss(5, 2, 0, 2, 2, 0); quad(i, 0xff808080, 0); want(i++, 0x80c140, "MODULATE2X"); tss(7, 2, 0, 2, 2, 0); quad(i, 0xff202020, 0); want(i++, 0xa0e060, "ADD"); tss(10, 2, 0, 2, 2, 0); quad(i, 0xff202020, 0); want(i++, 0x60a020, "SUBTRACT"); tss(8, 2, 0, 2, 2, 0); quad(i, 0xffa0a0a0, 0); want(i++, 0xa0e060, "ADDSIGNED");
  RS(60, 0xff102030); tss(2, 3, 0, 2, 3, 0); quad(i, 0xffffffff, 0); want(i++, 0x102030, "TFACTOR"); tss(12, 2, 3, 2, 2, 0); quad(i, 0x80ffffff, 0); want(i++, 0x487038, "BLENDDIFFUSEALPHA"); tss(2, 0x10 | 0, 0, 2, 0, 0); quad(i, 0xff2040c0, 0); want(i++, 0xdfbf3f, "COMPLEMENT");
  tss(2, 2, 0, 2, 2, 0); D(SetTexture, 0, t30); RS(27, 1); RS(19, 5); RS(20, 6); quad(i, 0xffffffff, 0); want(i++, 0x577088, "SRCALPHA/INVSRCALPHA"); RS(19, 2); RS(20, 2); D(SetTexture, 0, t32); quad(i, 0xffffffff, 0); want(i++, 0xa0ffa0, "ONE/ONE"); RS(19, 1); RS(20, 3); quad(i, 0xffffffff, 0); want(i++, 0x103018, "ZERO/SRCCOLOR"); RS(27, 0);
  D(SetTexture, 0, t30); RS(15, 1); RS(25, 5); RS(24, 0x80); quad(i, 0xffffffff, 0); want(i++, 0x204060, "ALPHATEST отбросил"); RS(24, 0x20); quad(i, 0xffffffff, 0); want(i++, 0xffffff, "ALPHATEST пропустил"); RS(15, 0);
  tss(3, 2, 0, 3, 2, 0); RS(7, 1); RS(23, 4); quad(i, 0xff00ff00, .3f); quad(i, 0xffff0000, .6f); want(i++, 0x00ff00, "глубина LESSEQUAL"); RS(23, 5); quad(i, 0xff0000ff, .3f); want(i++, 0x204060, "глубина GREATER"); RS(23, 4);
  RS(14, 0); quad(i, 0xff00ff00, .3f); RS(14, 1); quad(i, 0xffff0000, .6f); want(i++, 0xff0000, "без записи глубины"); RS(168, 1); quad(i, 0xffffffff, .1f); want(i++, 0xff4060, "только красный канал"); RS(168, 15); RS(22, 3); quad(i, 0xffffff00, .1f); want(i++, 0xffff00, "видна по часовой (CULL CCW)"); RS(22, 2); quad(i, 0xffffff00, .1f); want(i++, 0x204060, "скрыта по часовой (CULL CW)"); RS(22, 1);
  // трёхмерные плитки: ортопроекция в точках экрана, свет и туман
  float p[16] = {2.f / w_, 0, 0, 0, 0, -2.f / h_, 0, 0, 0, 0, .001f, 0, -1, 1, 0, 1}; mat(3, p); float id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; mat(2, id); mat(256, id); RS(137, 1); RS(139, 0xff202020); float mt[17] = {1, .5f, .25f, 1, 1, 1, 1, 1}; u32 a = put(mt, 68); D(SetMaterial, a); float li[26] = {0}; u32 ty = 3; memcpy(li, &ty, 4); li[1] = li[2] = li[3] = .5f; li[18] = 1; a = put(li, 104); D(SetLight, 0, a); D(LightEnable, 0, 1);
  for (int k = 0; k < 3; k++) { if (k == 1) { float s = -.7071068f; li[18] = -s; li[16] = -s; a = put(li, 104); D(SetLight, 0, a); } if (k == 2) { ty = 1; memcpy(li, &ty, 4); li[13] = 20 + i % 10 * 60 + 25; li[14] = 20 + i / 10 * 60 + 25; li[15] = -1000; li[21] = 0; li[22] = .001f; li[23] = 0; a = put(li, 104); D(SetLight, 0, a); }
    float x = 20 + i % 10 * 60, y = 20 + i / 10 * 60, v[4][6] = {{x, y, 1, 0, 0, -1}, {x + 50, y, 1, 0, 0, -1}, {x, y + 50, 1, 0, 0, -1}, {x + 50, y + 50, 1, 0, 0, -1}}; a = put(v, sizeof v); D(SetFVF, 0x12); D(DrawPrimitiveUP, 5, 2, a, 24); want(i++, k == 1 ? 0x7a4d37 : 0xa06040, k == 0 ? "направленный свет" : k == 1 ? "свет под углом 45" : "точечный источник"); }
  RS(137, 0); for (int k = 0; k < 2; k++) { RS(28, 1); RS(34, 0xff0000ff); RS(35, 3); RS(36, fb(0)); RS(37, fb(100)); float ys = 1, n = 1, f = 200, pr[16] = {ys * h_ / w_, 0, 0, 0, 0, ys, 0, 0, 0, 0, f / (f - n), 1, 0, 0, -n * f / (f - n), 0}; mat(3, pr); float zz = k ? 75 : 25, sx = (20 + i % 10 * 60), sy = (20 + i / 10 * 60); struct { float x, y, z; u32 c; } v[4]; for (int j = 0; j < 4; j++) { float X = sx + (j & 1) * 50, Y = sy + (j >> 1) * 50; v[j].x = (2 * X / w_ - 1) * zz * w_ / h_; v[j].y = (1 - 2 * Y / h_) * zz; v[j].z = zz; v[j].c = 0xffff0000; } a = put(v, sizeof v); D(SetFVF, 0x42); D(DrawPrimitiveUP, 5, 2, a, 16); want(i++, k ? 0x4000bf : 0xbf0040, k ? "туман 75 %" : "туман 25 %"); }
  RS(28, 0); D(EndScene); D(Present, 0, 0, 0, 0); }
static void check(void) {
  u16 h, w; u8* f = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &h, &w); float sc = 240.f / h_, kx = w / 400.f; int ox = (int)(w - w_ * sc * kx) / 2;
  for (int k = 0; k < en_; k++) { int X = ox + (int)((20 + ex_[k].i % 10 * 60 + 25 + ex_[k].dx) * sc * kx), Y = (int)((20 + ex_[k].i / 10 * 60 + 25 + ex_[k].dy) * sc); u8* q = f + (X * h + h - 1 - Y) * 3; u32 g = q[2] << 16 | q[1] << 8 | q[0]; int d = 0; for (int s = 0; s < 24; s += 8) { int e = abs((int)(g >> s & 255) - (int)(ex_[k].want >> s & 255)); if (e > d) d = e; } all_++; if (d > 6) bad_++; LOG("%s %s: %06x, надо %06x", d > 6 ? "ОШИБКА" : "верно", ex_[k].n, g, ex_[k].want); } }
static void tiles(void) {
  for (int k = 0; k < 3; k++) scene();                    // картинка видна через кадр: экраны меняются местами
  shot("d3d_tiles");
  check();
  for (int k = 0; k < 2; k++) { u32 px[256]; for (int i = 0; i < 256; i++) px[i] = (k ? 0x01000000u * i : 0xff000000u) | (i * 0x010307 & 0xffffff); u32 t = solid(21, px, 1024, 16, 16); D(SetTexture, 0, t); tss(2, 2, 0, 2, 2, 0); D(BeginScene); quad(0, ~0u, 0); D(EndScene); D(Present, 0, 0, 0, 0);
    int gone = !F(t, O_DATA); O(t, IDirect3DTexture9_LockRect, 0, out(), 0, 0); int same = !memcmp(M + R32(out() + 4), px, 1024); all_++; if (!gone || !same) bad_++; LOG("%s возврат текстуры после освобождения, %s", gone && same ? "верно" : "ОШИБКА", k ? "с прозрачностью" : "непрозрачная"); }
  LOG("проверок %d, ошибок %d", all_, bad_); }
// ---- сцена 3: рисование в текстуру, копии, чтение обратно, линии, точки, отражения
static u32 rt_(u32 w, u32 h) { D(CreateTexture, w, h, 1, 1, 21, 0, out()); return R32(out()); }
static u32 top(u32 t) { O(t, IDirect3DTexture9_GetSurfaceLevel, 0, out()); return R32(out()); }
static void block(float x, float y, float w, float h, u32 c) { Q q[4] = {{x, y, 0, 1, c}, {x + w, y, 0, 1, c}, {x, y + h, 0, 1, c}, {x + w, y + h, 0, 1, c}}; u32 a = put(q, sizeof q); D(SetFVF, 0x144); D(DrawPrimitiveUP, 5, 2, a, sizeof(Q)); gfree(a); }
static u32 rc(int x0, int y0, int x1, int y1) { static u32 p; if (!p) p = galloc0(64); R32(p) = x0; R32(p + 4) = y0; R32(p + 8) = x1; R32(p + 12) = y1; return p; }
static void view(u32 x, u32 y, u32 w, u32 h) { u32 p = galloc0(24); R32(p) = x; R32(p + 4) = y; R32(p + 8) = w; R32(p + 12) = h; R32(p + 20) = fb(1); D(SetViewport, p); gfree(p); }
static void four(int i, const char* n) { static char b[32][4][64]; static const char* const c[4] = {"левый верх", "правый верх", "левый низ", "правый низ"}; static const u32 q[4] = {0xff0000, 0x00ff00, 0x0000ff, 0xffff00}; for (int k = 0; k < 4; k++) { snprintf(b[i][k], 64, "%s, %s", n, c[k]); at(i, k & 1 ? 14 : -14, k >> 1 ? 14 : -14, q[k], b[i][k]); } }
#define TX(i) (20 + (i) % 10 * 60)
#define TY(i) (20 + (i) / 10 * 60)
static u32 ra_, rb_, rc_, rd_, q4_, bk_, us_, ud_;
static void scene3(void) {
  en_ = 0; int i = 0; float id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; mat(2, id); mat(256, id); RS(7, 0); RS(22, 1); RS(137, 0); RS(27, 0); RS(15, 0); RS(28, 0); D(SetTexture, 0, 0); D(BeginScene); D(Clear, 0, 0, 3, 0xff204060, fb(1), 0);
  D(SetRenderTarget, 0, top(ra_)); D(Clear, 0, 0, 1, 0xff808080, fb(1), 0); tss(3, 2, 0, 3, 2, 0); RS(22, 3); block(0, 0, 64, 64, 0xffff0000); block(64, 0, 64, 64, 0xff00ff00); block(0, 64, 64, 64, 0xff0000ff); block(64, 64, 64, 64, 0xffffff00); RS(22, 2); block(0, 0, 128, 128, 0xffffffff); RS(22, 1);
  D(SetRenderTarget, 0, bk_); D(SetTexture, 0, ra_); tss(2, 2, 0, 2, 2, 0); quad(i, ~0u, 0); four(i++, "рисование в текстуру");
  D(StretchRect, bk_, rc(20, 20, 70, 70), top(rb_), 0, 1); D(SetTexture, 0, rb_); quad(i, ~0u, 0); four(i++, "кадр в текстуру");
  D(StretchRect, top(ra_), 0, bk_, rc(TX(i), TY(i), TX(i) + 50, TY(i) + 50), 2); four(i++, "текстура в кадр");
  view(TX(i), TY(i), 50, 50); D(Clear, 0, 0, 3, 0xffff00ff, fb(1), 0); at(i, 0, 0, 0xff00ff, "очистка окна вывода"); at(i, 29, 0, 0x204060, "очистка окна не выходит за край"); view(0, 0, 640, 480); i++;
  D(Clear, 1, rc(TX(i), TY(i), TX(i) + 25, TY(i) + 50), 1, 0xffff8000, fb(1), 0); at(i, -12, 0, 0xff8000, "очистка по списку"); at(i, 12, 0, 0x204060, "очистка по списку, снаружи"); i++;
  D(ColorFill, top(rc_), 0, 0xff00ff80); D(ColorFill, top(rc_), rc(0, 0, 32, 64), 0xff8000ff); D(SetTexture, 0, rc_); quad(i, ~0u, 0); at(i, -12, 0, 0x8000ff, "заливка прямоугольника"); at(i, 12, 0, 0x00ff80, "заливка целиком"); i++;
  D(SetScissorRect, rc(TX(i), TY(i), TX(i) + 25, TY(i) + 50)); RS(174, 1); tss(3, 2, 0, 3, 2, 0); quad(i, 0xffffffff, 0); RS(174, 0); at(i, -12, 0, 0xffffff, "ножницы внутри"); at(i, 12, 0, 0x204060, "ножницы снаружи"); i++;
  { float x = TX(i), y = TY(i) + 25; Q l[2] = {{x, y, 0, 1, 0xffffff00}, {x + 50, y, 0, 1, 0xffffff00}}; u32 a = put(l, sizeof l); D(SetFVF, 0x144); D(DrawPrimitiveUP, 2, 1, a, sizeof(Q)); gfree(a); at(i, 0, 0, 0xffff00, "линия"); at(i, 0, 6, 0x204060, "рядом с линией"); i++; }
  { float p[16] = {2.f / w_, 0, 0, 0, 0, -2.f / h_, 0, 0, 0, 0, .001f, 0, -1, 1, 0, 1}; mat(3, p); float x = TX(i), y = TY(i); struct { float x, y, z; u32 c; } l[3] = {{x + 5, y + 25, 1, 0xff00ffff}, {x + 25, y + 25, 1, 0xff00ffff}, {x + 25, y + 45, 1, 0xff00ffff}}; u32 a = put(l, sizeof l); D(SetFVF, 0x42); D(DrawPrimitiveUP, 3, 2, a, 16); gfree(a); at(i, -10, 0, 0x00ffff, "ломаная в пространстве, первое звено"); at(i, 0, 12, 0x00ffff, "ломаная, второе звено"); at(i, 10, 0, 0x204060, "рядом с ломаной"); i++; }
  { RS(154, fb(20)); Q l = {TX(i) + 25, TY(i) + 25, 0, 1, 0xffff80ff}; u32 a = put(&l, sizeof l); D(SetFVF, 0x144); D(DrawPrimitiveUP, 1, 1, a, sizeof(Q)); gfree(a); RS(154, fb(1)); at(i, 7, -7, 0xff80ff, "точка размером 20"); at(i, 14, 0, 0x204060, "рядом с точкой"); i++; }
  D(SetTexture, 0, q4_); tss(2, 2, 0, 2, 2, 0); TS(0, 24, 2);
  for (int k = 0; k < 2; k++) { float z = k ? 5e6f : 1, p[16] = {2.f / w_, 0, 0, 0, 0, -2.f / h_, 0, 0, 0, 0, k ? 1e-7f : .001f, 0, -1, 1, 0, 1}, t[16] = {k ? .4f : .5f, 0, 0, 0, 0, k ? .4f : -.5f, 0, 0, 0, 0, 0, 0, .5f, k ? .25f : .5f, 0, 1}; mat(3, p); mat(16, t); TS(0, 11, k ? 0x30000 : 0x10000);
    float x = TX(i), y = TY(i), n[3] = {.7071f, k ? 0 : .7f, k ? -.7071f : -.1f}, v[4][6]; for (int j = 0; j < 4; j++) { v[j][0] = x + (j & 1) * 50; v[j][1] = y + (j >> 1) * 50; v[j][2] = z; memcpy(&v[j][3], n, 12); } u32 a = put(v, sizeof v); D(SetFVF, 0x12); D(DrawPrimitiveUP, 5, 2, a, 24); gfree(a); at(i++, 0, 0, 0x00ff00, k ? "координаты из отражения" : "координаты из нормали"); }
  TS(0, 24, 0); TS(0, 11, 0); mat(16, id);
  D(UpdateSurface, top(us_), 0, top(ud_), 0); D(SetTexture, 0, ud_); quad(i, ~0u, 0); four(i++, "UpdateSurface");
  if (!O(rd_, IDirect3DTexture9_LockRect, 0, out(), 0, 0)) { u32 a = R32(out() + 4), pit = R32(out()); for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) R32(a + y * pit + x * 4) = 0xff000000 | (y < 32 ? x < 32 ? 0xff0000 : 0xff00 : x < 32 ? 0xff : 0xffff00); O(rd_, IDirect3DTexture9_UnlockRect, 0); }
  D(SetTexture, 0, rd_); quad(i, ~0u, 0); four(i++, "запись процессором в текстуру-цель");
  D(EndScene); D(Present, 0, 0, 0, 0); }
static void okd(int c, const char* n) { all_++; bad_ += !c; LOG("%s %s", c ? "верно" : "ОШИБКА", n); }
static u32 px(u32 s, int x, int y) { O(s, IDirect3DSurface9_LockRect, out(), 0, 0); u32 v = R32(R32(out() + 4) + y * R32(out()) + x * 4); O(s, IDirect3DSurface9_UnlockRect); return v & 0xffffff; }
static void targets(void) {
  D(GetBackBuffer, 0, 0, 0, out()); bk_ = R32(out()); ra_ = rt_(128, 128); rb_ = rt_(64, 64); rc_ = rt_(64, 64); rd_ = rt_(64, 64); static u32 z[256]; for (int i = 0; i < 256; i++) z[i] = 0xff000000 | (i / 16 < 8 ? i % 16 < 8 ? 0xff0000 : 0xff00 : i % 16 < 8 ? 0xff : 0xffff00); q4_ = solid(21, z, 1024, 16, 16); us_ = solid(21, z, 1024, 16, 16); ud_ = solid(21, (u32[]){~0u}, 4, 16, 16);
  for (int k = 0; k < 3; k++) scene3(); shot("d3d_targets"); check();
  { u32 r = O(rd_, IDirect3DTexture9_LockRect, 0, out(), 0, 0), a = R32(out() + 4), p = R32(out()); okd(!r && p == 256 && R32(a) == 0xffff0000 && R32(a + 63 * 4) == 0xff00ff00 && R32(a + 63 * p) == 0xff0000ff, "текстура-цель читается процессором после рисования"); if (!r) O(rd_, IDirect3DTexture9_UnlockRect, 0); }
  D(CreateOffscreenPlainSurface, 640, 480, 21, 2, out(), 0); u32 s = R32(out()); D(GetRenderTargetData, bk_, s); okd(px(s, 31, 31) == 0xff0000 && px(s, 59, 31) == 0x00ff00 && px(s, 31, 59) == 0x0000ff && px(s, 5, 5) == 0x204060, "чтение кадра обратно"); D(CreateOffscreenPlainSurface, 128, 128, 21, 2, out(), 0); s = R32(out()); D(GetRenderTargetData, top(ra_), s); okd(px(s, 10, 10) == 0xff0000 && px(s, 100, 10) == 0x00ff00 && px(s, 10, 100) == 0x0000ff && px(s, 100, 100) == 0xffff00, "чтение текстуры-цели обратно");
  for (int k = 0; k < 6; k++) D(Present, 0, 0, 0, 0); u32 v0 = vramSpaceFree(), m0 = mem_used, l0 = linearSpaceFree(); for (int k = 0; k < 40; k++) { u32 t = rt_(128, 128), sf = top(t); D(SetRenderTarget, 0, sf); D(Clear, 0, 0, 1, ~0u, fb(1), 0); D(SetRenderTarget, 0, bk_); O(sf, IDirect3DSurface9_Release); O(t, IDirect3DTexture9_Release); D(Present, 0, 0, 0, 0); } for (int k = 0; k < 6; k++) D(Present, 0, 0, 0, 0);
  LOG("видеопамять %u КБ -> %u КБ, память игры %d байт, linear %d байт", v0 >> 10, (u32)vramSpaceFree() >> 10, (int)(mem_used - m0), (int)(l0 - linearSpaceFree())); okd(vramSpaceFree() == v0 && mem_used == m0 && linearSpaceFree() == l0, "40 текстур-целей созданы и освобождены без утечки"); LOG("проверок %d, ошибок %d", all_, bad_); }
// ---- 3D: на сколько точек разошлись левый и правый глаз у предметов на разной глубине
static float mid(int side, u32 rgb, int* n) { u16 h, w; u8* f = gfxGetFramebuffer(GFX_TOP, side, &h, &w); float s = 0; *n = 0; for (int x = 0; x < w; x++) for (int y = 0; y < h; y++) { u8* p = f + (x * h + y) * 3; if (p[0] == (rgb & 255) && p[1] == (rgb >> 8 & 255) && p[2] == (rgb >> 16 & 255)) { s += x; ++*n; } } return *n ? s / *n : -1; }
static void stereo(void) {
  static const struct { float w; u32 c; const char* n; } T[] = {{5, 0xff0000, "на плоскости экрана"}, {10, 0x00ff00, "вдвое дальше"}, {3.5f, 0x0000ff, "ближе экрана"}, {500, 0xffff00, "вдали"}, {10, 0xff00ff, "линия вдвое дальше"}, {0, 0x00ffff, "плоская картинка"}, {0, 0xffffff, "текстура-цель"}}; float sl = osGet3DSliderState(), p[16] = {1.2f, 0, 0, 0, 0, 2, 0, 0, 0, 0, 1.0005f, 1, 0, 0, -.50025f, 0}, id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  D(GetBackBuffer, 0, 0, 0, out()); u32 bk = R32(out()); D(CreateTexture, 64, 64, 1, 1, 21, 0, out()); u32 rt = R32(out()); O(rt, IDirect3DTexture9_GetSurfaceLevel, 0, out()); u32 rs = R32(out()); LOG("ползунок 3D %.2f", sl); RS(22, 1); RS(137, 0); RS(7, 0); mat(2, id); mat(256, id);
  extern int gfx_probe, gfx_auto; extern float gfx_deep, gfx_conv; gfx_auto = 0; gfx_deep = .03f; gfx_conv = 5; for (int R = 0; R < 3; R++) { gfx_probe = R == 1; float cv = 5, dp = .03f; if (R == 2) { gfx_auto = 1; cv = 2; dp = gfx_deep = .015f; LOG("расстояние до плоскости экрана подбирается само: ближайшее в 1.6, должно выйти 2"); } if (R == 1) LOG("то же с пробой: каждый вызов рисуется по частям");      // после пробы окно рисования должно вернуться к своему глазу
  for (int k = 0; k < (R == 1 ? 2 : 4); k++) { D(BeginScene); D(SetRenderTarget, 0, rs); D(Clear, 0, 0, 1, 0xffffffff, fb(1), 0); D(SetRenderTarget, 0, bk); D(Clear, 0, 0, 3, 0xff204060, fb(1), 0); D(SetTexture, 0, 0); mat(3, p); D(SetFVF, 0x42);
    if (R == 2) { float w = 1.6f; struct { float x, y, z; u32 c; } v[4] = {{-w, w, w, 0xff101010}, {w, w, w, 0xff101010}, {-w, -w, w, 0xff101010}, {w, -w, w, 0xff101010}}; u32 a = put(v, sizeof v); RS(7, 1); RS(14, 1); RS(23, 8); D(DrawPrimitiveUP, 5, 2, a, 16); RS(7, 0); gfree(a); }
    for (int i = 0; i < 5; i++) { float w = T[i].w, y = (.8f - i * .2f) * w / 2, e = .05f * w, x = .1f * w; struct { float x, y, z; u32 c; } v[4] = {{x - e, y + e, w, T[i].c | ~0xffffffu}, {x + e, y + e, w, T[i].c | ~0xffffffu}, {x - e, y - e, w, T[i].c | ~0xffffffu}, {x + e, y - e, w, T[i].c | ~0xffffffu}}; if (i == 4) { v[1].x = x - e; v[1].y = y - e; v[0].x = x - e; } u32 a = put(v, sizeof v); D(DrawPrimitiveUP, i == 4 ? 2 : 5, i == 4 ? 1 : 2, a, 16); gfree(a); }
    Q q[4] = {{300, 200, 0, 1, 0xff00ffff}, {320, 200, 0, 1, 0xff00ffff}, {300, 220, 0, 1, 0xff00ffff}, {320, 220, 0, 1, 0xff00ffff}}; for (int i = 0; i < 2; i++) { if (i) { D(SetTexture, 0, rt); for (int j = 0; j < 4; j++) { q[j].x -= 100; q[j].c = ~0u; } } u32 a = put(q, sizeof q); D(SetFVF, 0x144); D(DrawPrimitiveUP, 5, 2, a, sizeof(Q)); gfree(a); } D(EndScene); D(Present, 0, 0, 0, 0); }
  shot(R == 2 ? "d3d_stereo3" : R ? "d3d_stereo2" : "d3d_stereo"); all_++; if (gfxIs3D() != (sl > .02f)) { bad_++; LOG("ОШИБКА режим 3D не совпал с ползунком"); }
  for (int i = 0; i < 7; i++) { int a, b = 0; float l = mid(GFX_LEFT, T[i].c, &a), q = gfxIs3D() ? mid(GFX_RIGHT, T[i].c, &b) : l, w = T[i].w, want = w && gfxIs3D() ? 2 * sl * dp * 200 * (1 - cv / w) : 0; int e = !a || gfxIs3D() && !b || fabsf(q - l - want) > 1.01f; all_++; bad_ += e; LOG("%s %s: точек %d и %d, расхождение %.1f, надо %.1f", e ? "ОШИБКА" : "верно", T[i].n, a, b, q - l, want); } } gfx_probe = 0;
  LOG("проверок %d, ошибок %d", all_, bad_); }
void d3d_test(const char* s) {
  gil_take(); c_ = rt_ctx_new();
  if (!strcmp(s, "tiles")) { device(640, 480); tiles(); } else if (!strcmp(s, "targets")) { device(640, 480); targets(); } else if (!strcmp(s, "stereo")) { device(400, 240); stereo(); } else { float cam[5] = {strcmp(s, "1") ? 1e9f : 41.3f, 3.1f, 127.4f, 0, -.06f}; FILE* f = fopen("sdmc:/3ds/xxl/cam.txt", "r"); if (f) { for (int i = 0; i < 5; i++) fscanf(f, "%f", &cam[i]); fclose(f); } char p[64]; snprintf(p, sizeof p, "sdmc:/3ds/level-view/%s.xlv", s); device(400, 240); level(p, cam); }
  gil_give(); }
