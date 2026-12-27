// Direct3D 9 для игры: объекты живут в памяти игры, состояние – в d3, рисует gfx_*.c.
#include "gfx.h"
#define BAD 0x8876086Cu
#define NA 0x8876086Au
D3D d3; static u32 dev_, d3d_, back_, depth_, pp_[14];
static u32 texs_[2048], texn_;                            // живые текстуры; O_LEVEL у текстуры – сколько раз она сейчас открыта
static const u32 modes_[][2] = {{640, 480}, {800, 600}};
u32 fmt_bits(u32 f) { switch (f) { case 20: return 24; case 21: case 22: case 32: case 33: case 71: case 75: case 77: case 79: return 32; case 23: case 24: case 25: case 26: case 30: case 40: case 51: case 60: case 70: case 73: case 80: return 16; case 28: case 41: case 50: case 52: return 8; case 0x31545844: return 4; case 0x32545844: case 0x33545844: case 0x34545844: case 0x35545844: return 8; case 100: case 101: return f == 101 ? 16 : 32; } return 32; }
static int dxt(u32 f) { return (f & 0xffffff) == 0x545844; }
static u32 pitch(u32 f, u32 w) { return dxt(f) ? (w + 3) / 4 * (fmt_bits(f) * 2) : ((w * fmt_bits(f) + 7) / 8 + 3) & ~3u; }
u32 level_size(u32 f, u32 w, u32 h) { return pitch(f, w) * (dxt(f) ? (h + 3) / 4 : h); }
#define LW(o, l) (F(o, O_W) >> (l) ? F(o, O_W) >> (l) : 1)
#define LH(o, l) (F(o, O_H) >> (l) ? F(o, O_H) >> (l) : 1)
u32 level_off(u32 t, u32 lv) { u32 s = 0; for (u32 i = 0; i < lv; i++) s += level_size(F(t, O_FMT), LW(t, i), LH(t, i)); return s; }
u32 fvf_stride(u32 f) { static const u8 p[16] = {0, 0, 12, 0, 16, 0, 16, 0, 20, 0, 24, 0, 28, 0, 32, 0}; u32 s = p[f & 14]; if (f & 0x10) s += 12; if (f & 0x20) s += 4; if (f & 0x40) s += 4; if (f & 0x80) s += 4; for (u32 i = 0; i < (f >> 8 & 15); i++) { static const u8 z[4] = {8, 12, 16, 4}; s += z[f >> (16 + 2 * i) & 3]; } return s; }
static u32 obj(const char* vt, u32 kind) { u32 o = galloc0(4 * O_N); F(o, O_VT) = rt_vt(vt); F(o, O_REF) = 1; F(o, O_KIND) = kind; return o; }
static u32 addref(u32 o) { if (F(o, O_KIND) == K_SURF && F(o, O_PARENT)) { addref(F(o, O_PARENT)); return ++F(o, O_REF); } return ++F(o, O_REF); }
static void unbind(u32 o) { d3.dirty |= DT; for (int i = 0; i < 16; i++) if (d3.tex[i] == o) d3.tex[i] = 0; for (int i = 0; i < 8; i++) if (d3.vb[i] == o) d3.vb[i] = 0; if (d3.ib == o) d3.ib = 0; if (d3.vs == o) d3.vs = 0; if (d3.ps == o) d3.ps = 0; if (d3.decl == o) d3.decl = 0; }
static u32 release(u32 o) {
  u32 k = F(o, O_KIND), par = k == K_SURF ? F(o, O_PARENT) : 0; if (F(o, O_REF)) F(o, O_REF)--; u32 r = F(o, O_REF);
  if (par) { release(par); return r; }
  if (r || o == back_ || o == depth_ || o == dev_ || o == d3d_) return r;
  if (k == K_TEX) for (u32 i = 0; i < texn_; i++) if (texs_[i] == o) { texs_[i] = texs_[--texn_]; break; }
  unbind(o); gfx_free(o); if (k == K_TEX) for (u32 i = 0; i < 12; i++) if (F(o, O_SUB + i)) gfree(F(o, O_SUB + i)); gfree(F(o, O_DATA)); gfree(o); return 0; }
API(IDirect3D9_AddRef) { return addref(A(0)); }
API(IDirect3D9_Release) { return release(A(0)); }
API(IDirect3DDevice9_AddRef) { return addref(A(0)); }
API(IDirect3DDevice9_Release) { return release(A(0)); }
API(IDirect3DTexture9_AddRef) { return addref(A(0)); }
API(IDirect3DTexture9_Release) { return release(A(0)); }
API(IDirect3DSurface9_AddRef) { return addref(A(0)); }
API(IDirect3DSurface9_Release) { return release(A(0)); }
API(IDirect3DVertexBuffer9_AddRef) { return addref(A(0)); }
API(IDirect3DVertexBuffer9_Release) { return release(A(0)); }
API(IDirect3DIndexBuffer9_AddRef) { return addref(A(0)); }
API(IDirect3DIndexBuffer9_Release) { return release(A(0)); }
API(IDirect3DVertexDeclaration9_AddRef) { return addref(A(0)); }
API(IDirect3DVertexDeclaration9_Release) { return release(A(0)); }
API(IDirect3DVertexDeclaration9_GetDeclaration) { u32 o = A(0), n = F(o, O_SIZE) + 1; if (A(2)) R32(A(2)) = n; if (A(1)) memcpy(M + A(1), M + F(o, O_DATA), 8 * n); return 0; }
API(IDirect3DVertexShader9_AddRef) { return addref(A(0)); }
API(IDirect3DVertexShader9_Release) { return release(A(0)); }
API(IDirect3DPixelShader9_AddRef) { return addref(A(0)); }
API(IDirect3DPixelShader9_Release) { return release(A(0)); }
// ---- IDirect3D9
int gfx_lean;                                             // бережливый режим (mem= в mod.txt): 32-битные текстуры хранятся в 16 битах и сразу уходят видеочипу, чтобы не дробить память игры
void (*d3_open)(void);                                    // игра настраивается под себя до запуска RenderWare
API(Direct3DCreate9) { if (!d3d_) d3d_ = obj("IDirect3D9", K_D3D); else addref(d3d_); LOG("Direct3DCreate9(%u)", A(0)); if (d3_open) d3_open(); return d3d_; }
API(IDirect3D9_GetAdapterCount) { return 1; }
API(IDirect3D9_GetAdapterIdentifier) { u32 p = A(3); memset(M + p, 0, 1100); strcpy(S(p), "new3ds.dll"); strcpy(S(p + 512), "New 3DS"); strcpy(S(p + 1024), "\\\\.\\DISPLAY1"); R32(p + 1064) = 0x1002; R32(p + 1068) = 0x5144; return 0; }
static int okfmt(u32 f) { return f == 22; }
API(IDirect3D9_GetAdapterModeCount) { return okfmt(A(2)) ? 2 : 0; }
static void mode(u32 p, u32 i) { R32(p) = modes_[i][0]; R32(p + 4) = modes_[i][1]; R32(p + 8) = 60; R32(p + 12) = 22; }
API(IDirect3D9_EnumAdapterModes) { if (!okfmt(A(2)) || A(3) > 1) return BAD; mode(A(4), A(3)); return 0; }
API(IDirect3D9_GetAdapterDisplayMode) { mode(A(2), 0); return 0; }
API(IDirect3D9_CheckDeviceType) { return 0; }
API(IDirect3D9_CheckDeviceFormat) {                      // adapter, type, afmt, usage, rtype, fmt
  u32 us = A(4), rt = A(5), f = A(6);
  if (rt == 4 || rt == 5 || rt == 2) return NA;
  if (us & 2) return f == 80 || f == 75 || f == 77 ? 0 : NA;
  if (us & 1) return f == 21 || f == 22 || f == 23 ? 0 : NA;
  if (us & 0x7a000) return us & 0x78000 && f != 21 ? NA : 0;
  switch (f) { case 21: case 22: case 23: case 25: case 26: case 28: case 50: case 0x31545844: case 0x33545844: case 0x35545844: return 0; } return NA; }
API(IDirect3D9_CheckDeviceMultiSampleType) { if (A(6)) R32(A(6)) = 1; return A(5) ? NA : 0; }
API(IDirect3D9_CheckDepthStencilMatch) { return 0; }
API(IDirect3D9_CheckDeviceFormatConversion) { return 0; }
static u32 caps(u32 p) {
  memset(M + p, 0, 304);
#define C(o, v) R32(p + (o)) = (v)
#define CF(o, v) stf(M + p + (o), v)
  C(0, 1); C(12, 0x20020000); C(16, 0x20 | 0x100 | 0x200); C(20, 0x80000001); C(24, 1); C(28, 0x10000 | 0x8000 | 0x2000 | 0x800 | 0x400 | 0x200 | 0x100 | 0x80 | 0x40 | 0x10); C(32, 2 | 0x10 | 0x20 | 0x40 | 0x80 | 0x800); C(36, 0x1 | 0x10 | 0x80 | 0x100 | 0x2000 | 0x10000 | 0x100000 | 0x200000 | 0x1000000 | 0x2000000);
  C(40, 0xff); C(44, 0x1fff); C(48, 0x1fff); C(52, 0xff); C(56, 0x84208); C(60, 1 | 2 | 4 | 0x40 | 0x400 | 0x4000 | 0x100); C(64, 0x03030700); C(76, 0x3f); C(84, 0x1f);
  C(88, 1024); C(92, 1024); C(100, 128); C(104, 1024); C(108, 1); CF(112, 1e10f); CF(116, -32768); CF(120, -32768); CF(124, 32768); CF(128, 32768); C(136, 0xff); C(140, 0x100000 | 8); C(144, 0x03ffffff & ~(0x200000 | 0x400000)); C(148, 3); C(152, 3); C(156, 1 | 2 | 8 | 0x10 | 0x20 | 0x100); C(160, 8); C(164, 0); C(168, 0); CF(176, 64); C(180, 0xfffff); C(184, 0xffff); C(188, 1); C(192, 255); C(196, 0xfffe0000); C(204, 0xffff0000); C(212, 1); C(232, 1); C(240, 1); C(244, 0x03000300);
  return 0; }
API(IDirect3D9_GetDeviceCaps) { return caps(A(3)); }
API(IDirect3DDevice9_GetDeviceCaps) { return caps(A(1)); }
API(IDirect3D9_GetAdapterMonitor) { return 0x40001; }
static const float ID[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
static u32 surf(u32 w, u32 h, u32 f, u32 us, u32 pool, int data) { u32 o = obj("IDirect3DSurface9", K_SURF); F(o, O_W) = w; F(o, O_H) = h; F(o, O_FMT) = f; F(o, O_USAGE) = us; F(o, O_POOL) = pool; F(o, O_LEVELS) = 1; F(o, O_SIZE) = level_size(f, w, h); if (data) F(o, O_DATA) = galloc0(F(o, O_SIZE)); return o; }
void __attribute__((weak)) gfx_purge(void) {}
static void take(void) { for (u32 i = 0; i < texn_; i++) { u32 t = texs_[i]; if (!F(t, O_LEVEL) && F(t, O_GEN) && F(t, O_DATA) && !(F(t, O_USAGE) & 0x200)) gfx_take(t); } }
static void trim(void) { gfx_purge(); take(); }
static void defaults(void) {
  mem_low = trim;
  d3.dirty = ~0u;
  memset(d3.rs, 0, sizeof d3.rs); memset(d3.tss, 0, sizeof d3.tss); memset(d3.samp, 0, sizeof d3.samp); u32* r = d3.rs;
  r[7] = pp_[8] != 0; r[8] = 3; r[9] = 2; r[14] = 1; r[19] = 2; r[20] = 1; r[22] = 3; r[23] = 4; r[25] = 8; r[34] = 0; r[36] = 0; r[37] = r[38] = 0x3f800000; r[52] = 0; r[53] = r[54] = r[55] = 1; r[56] = 8; r[58] = r[59] = ~0u; r[60] = ~0u; r[136] = 1; r[137] = 1; r[139] = 0; r[141] = 1; r[142] = 1; r[145] = 1; r[146] = 2; r[147] = 0; r[148] = 0; r[154] = 0x3f800000; r[155] = 0x3f800000; r[158] = 0x3f800000; r[161] = 1; r[166] = 0x42800000; r[168] = 15; r[171] = 1; r[193] = ~0u; r[194] = 0; r[207] = 1; r[208] = 2; r[209] = 1;
  for (int i = 0; i < 8; i++) { d3.tss[i][1] = i ? 1 : 4; d3.tss[i][2] = 2; d3.tss[i][3] = 1; d3.tss[i][4] = i ? 1 : 2; d3.tss[i][5] = 2; d3.tss[i][6] = 1; d3.tss[i][11] = i; d3.tss[i][26] = d3.tss[i][27] = d3.tss[i][28] = 1; memcpy(d3.texm[i], ID, 64); }
  for (int i = 0; i < 16; i++) { u32* s = d3.samp[i]; s[1] = s[2] = s[3] = 1; s[5] = s[6] = 1; s[10] = 1; }
  for (int i = 0; i < 4; i++) memcpy(d3.world[i], ID, 64); memcpy(d3.view, ID, 64); memcpy(d3.proj, ID, 64);
  d3.vp[0] = d3.vp[1] = 0; d3.vp[2] = pp_[0]; d3.vp[3] = pp_[1]; float z = 1; d3.vp[4] = 0; memcpy(&d3.vp[5], &z, 4); d3.rt = back_; d3.ds = depth_; d3.back = back_; }
static void setup(u32 p) {
  if (!R32(p)) R32(p) = u_w; if (!R32(p + 4)) R32(p + 4) = u_h; if (!R32(p + 8)) R32(p + 8) = 22; if (!R32(p + 12)) R32(p + 12) = 1;
  for (int i = 0; i < 14; i++) pp_[i] = R32(p + 4 * i);  // [8] оконный режим у D3DPP – [7], глубина – [9],[10]
  u_w = pp_[0]; u_h = pp_[1]; LOG("устройство D3D: %ux%u, формат %u, глубина %u/%u", pp_[0], pp_[1], pp_[2], pp_[8], pp_[9]);
  if (!back_) back_ = surf(pp_[0], pp_[1], pp_[2], 1, 0, 0); if (!depth_) depth_ = surf(pp_[0], pp_[1], pp_[9] ? pp_[9] : 80, 2, 0, 0);
  F(back_, O_W) = F(depth_, O_W) = pp_[0]; F(back_, O_H) = F(depth_, O_H) = pp_[1]; F(back_, O_FMT) = pp_[2]; defaults(); gfx_init(pp_[0], pp_[1]); }
API(IDirect3D9_CreateDevice) { setup(A(5)); if (!dev_) dev_ = obj("IDirect3DDevice9", K_DEV); else F(dev_, O_REF)++; R32(A(6)) = dev_; return 0; }
// ---- устройство
API(IDirect3DDevice9_TestCooperativeLevel) { return 0; }
API(IDirect3DDevice9_GetAvailableTextureMem) { return 48 << 20; }
API(IDirect3DDevice9_EvictManagedResources) { return 0; }
API(IDirect3DDevice9_GetDirect3D) { R32(A(1)) = d3d_; addref(d3d_); return 0; }
API(IDirect3DDevice9_GetDisplayMode) { mode(A(2), 0); R32(A(2)) = pp_[0]; R32(A(2) + 4) = pp_[1]; return 0; }
API(IDirect3DDevice9_GetCreationParameters) { R32(A(1)) = 0; R32(A(1) + 4) = 1; R32(A(1) + 8) = u_wnd; R32(A(1) + 12) = 0x40; return 0; }
API(IDirect3DDevice9_Reset) { setup(A(1)); return 0; }
API(IDirect3DDevice9_Present) { d3.frame++; gfx_present(); d3.draws = d3.prims = d3.clears = 0; plat_pump(); gil_give(); plat_sleep(0); gil_take(); return 0; }
API(IDirect3DDevice9_GetBackBuffer) { R32(A(4)) = back_; addref(back_); return 0; }
API(IDirect3DDevice9_GetNumberOfSwapChains) { return 1; }
API(IDirect3DDevice9_GetRenderTarget) { if (!d3.rt) return BAD; R32(A(2)) = d3.rt; addref(d3.rt); return 0; }
API(IDirect3DDevice9_SetRenderTarget) { d3.dirty |= DS | DX; if (A(1)) return 0; if (d3.rt != A(2)) { d3.rt = A(2); u32 o = d3.rt, w = F(o, O_W), h = F(o, O_H); if (F(o, O_PARENT)) { u32 l = F(o, O_LEVEL); w = LW(F(o, O_PARENT), l); h = LH(F(o, O_PARENT), l); } d3.vp[0] = d3.vp[1] = 0; d3.vp[2] = w; d3.vp[3] = h; } return 0; }
API(IDirect3DDevice9_GetDepthStencilSurface) { if (!d3.ds) { R32(A(1)) = 0; return 0x88760866; } R32(A(1)) = d3.ds; addref(d3.ds); return 0; }
API(IDirect3DDevice9_SetDepthStencilSurface) { d3.dirty |= DS; d3.ds = A(1); return 0; }
API(IDirect3DDevice9_CreateRenderTarget) { R32(A(7)) = surf(A(1), A(2), A(3), 1, 0, 1); return 0; }
API(IDirect3DDevice9_CreateDepthStencilSurface) { R32(A(7)) = surf(A(1), A(2), A(3), 2, 0, 0); return 0; }
API(IDirect3DDevice9_CreateOffscreenPlainSurface) { R32(A(5)) = surf(A(1), A(2), A(3), 0, A(4), 1); return 0; }
API(IDirect3DDevice9_BeginScene) { d3.in_scene = 1; return 0; }
API(IDirect3DDevice9_EndScene) { d3.in_scene = 0; return 0; }
API(IDirect3DDevice9_Clear) {                             // чистит только окно вывода, а со списком – только прямоугольники внутри него
  d3.clears++; float z = ldf(M + sp + 24); u32 n = A(1), a = A(2); if (!n || !a) { gfx_clear(A(3), A(4), z, A(6)); return 0; }
  u32 v[4]; memcpy(v, d3.vp, 16); for (u32 i = 0; i < n; i++, a += 16) { s32 x0 = R32(a), y0 = R32(a + 4), x1 = R32(a + 8), y1 = R32(a + 12), X1 = v[0] + v[2], Y1 = v[1] + v[3]; if (x0 < (s32)v[0]) x0 = v[0]; if (y0 < (s32)v[1]) y0 = v[1]; if (x1 > X1) x1 = X1; if (y1 > Y1) y1 = Y1; if (x1 <= x0 || y1 <= y0) continue;
    d3.vp[0] = x0; d3.vp[1] = y0; d3.vp[2] = x1 - x0; d3.vp[3] = y1 - y0; gfx_clear(A(3), A(4), z, A(6)); }
  memcpy(d3.vp, v, 16); d3.dirty |= DS | DX; return 0; }
static float* xf(u32 t) { if (t == 2) return d3.view; if (t == 3) return d3.proj; if (t >= 16 && t < 24) return d3.texm[t - 16]; if (t >= 256 && t < 260) return d3.world[t - 256]; return 0; }
API(IDirect3DDevice9_SetTransform) { float* f = xf(A(1)); if (f && memcmp(f, M + A(2), 64)) { memcpy(f, M + A(2), 64); d3.dirty |= A(1) == 3 ? DX | DS : DX; } return 0; }
API(IDirect3DDevice9_GetTransform) { float* f = xf(A(1)); if (!f) return BAD; memcpy(M + A(2), f, 64); return 0; }
API(IDirect3DDevice9_MultiplyTransform) { d3.dirty |= DX | DS; float *f = xf(A(1)), a[16], r[16]; if (!f) return BAD; memcpy(a, M + A(2), 64); for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { r[4 * i + j] = 0; for (int k = 0; k < 4; k++) r[4 * i + j] += a[4 * i + k] * f[4 * k + j]; } memcpy(f, r, 64); return 0; }
API(IDirect3DDevice9_SetViewport) { d3.dirty |= DS | DX; memcpy(d3.vp, M + A(1), 24); return 0; }
API(IDirect3DDevice9_GetViewport) { memcpy(M + A(1), d3.vp, 24); return 0; }
API(IDirect3DDevice9_SetScissorRect) { d3.dirty |= DS; memcpy(d3.scissor, M + A(1), 16); return 0; }
API(IDirect3DDevice9_SetMaterial) { d3.dirty |= DX; memcpy(d3.mtl, M + A(1), 68); return 0; }
API(IDirect3DDevice9_GetMaterial) { memcpy(M + A(1), d3.mtl, 68); return 0; }
API(IDirect3DDevice9_SetLight) { d3.dirty |= DX; if (A(1) < 8) memcpy(d3.light[A(1)], M + A(2), 104); return 0; }
API(IDirect3DDevice9_GetLight) { if (A(1) >= 8) return BAD; memcpy(M + A(2), d3.light[A(1)], 104); return 0; }
API(IDirect3DDevice9_LightEnable) { d3.dirty |= DX; if (A(1) < 8) d3.light_on[A(1)] = A(2); return 0; }
API(IDirect3DDevice9_GetLightEnable) { R32(A(2)) = A(1) < 8 ? d3.light_on[A(1)] : 0; return 0; }
API(IDirect3DDevice9_SetClipPlane) { return 0; }
API(IDirect3DDevice9_SetRenderState) { u32 k = A(1); if (k < 256 && d3.rs[k] != A(2)) { d3.rs[k] = A(2); d3.dirty |= k == 60 ? DT : k >= 137 && k <= 148 ? DX | DS : DS; } return 0; }
API(IDirect3DDevice9_GetRenderState) { R32(A(2)) = A(1) < 256 ? d3.rs[A(1)] : 0; return 0; }
API(IDirect3DDevice9_SetTexture) { if (A(1) < 16 && d3.tex[A(1)] != A(2)) { d3.tex[A(1)] = A(2); d3.dirty |= DT; } return 0; }
API(IDirect3DDevice9_GetTexture) { u32 t = A(1) < 16 ? d3.tex[A(1)] : 0; R32(A(2)) = t; if (t) addref(t); return 0; }
API(IDirect3DDevice9_SetTextureStageState) { if (A(1) < 8 && A(2) < 34 && d3.tss[A(1)][A(2)] != A(3)) { d3.tss[A(1)][A(2)] = A(3); d3.dirty |= DT | DX; } return 0; }
API(IDirect3DDevice9_GetTextureStageState) { R32(A(3)) = A(1) < 8 && A(2) < 34 ? d3.tss[A(1)][A(2)] : 0; return 0; }
API(IDirect3DDevice9_SetSamplerState) { if (A(1) < 16 && A(2) < 14 && d3.samp[A(1)][A(2)] != A(3)) { d3.samp[A(1)][A(2)] = A(3); d3.dirty |= DT; } return 0; }
API(IDirect3DDevice9_GetSamplerState) { R32(A(3)) = A(1) < 16 && A(2) < 14 ? d3.samp[A(1)][A(2)] : 0; return 0; }
API(IDirect3DDevice9_ValidateDevice) { R32(A(1)) = 1; return 0; }
API(IDirect3DDevice9_SetSoftwareVertexProcessing) { return 0; }
API(IDirect3DDevice9_SetFVF) { d3.fvf = A(1); if (A(1)) d3.decl = 0; return 0; }
API(IDirect3DDevice9_GetFVF) { R32(A(1)) = d3.fvf; return 0; }
API(IDirect3DDevice9_CreateVertexDeclaration) { u32 n = 0; while (R16(A(1) + 8 * n) != 0xff) n++; u32 o = obj("IDirect3DVertexDeclaration9", K_DECL); F(o, O_SIZE) = n; F(o, O_DATA) = galloc(8 * n + 8); memcpy(M + F(o, O_DATA), M + A(1), 8 * n + 8); R32(A(2)) = o; return 0; }
API(IDirect3DDevice9_SetVertexDeclaration) { d3.decl = A(1); if (A(1)) d3.fvf = 0; return 0; }
API(IDirect3DDevice9_GetVertexDeclaration) { R32(A(1)) = d3.decl; if (d3.decl) addref(d3.decl); return 0; }
API(IDirect3DDevice9_CreateVertexShader) { LOG1("CreateVertexShader: версия %x", R32(A(1))); return BAD; }
API(IDirect3DDevice9_CreatePixelShader) { LOG1("CreatePixelShader: версия %x", R32(A(1))); return BAD; }
API(IDirect3DDevice9_SetVertexShader) { d3.vs = A(1); return 0; }
API(IDirect3DDevice9_SetPixelShader) { d3.ps = A(1); return 0; }
API(IDirect3DDevice9_GetVertexShader) { R32(A(1)) = d3.vs; return 0; }
API(IDirect3DDevice9_GetPixelShader) { R32(A(1)) = d3.ps; return 0; }
API(IDirect3DDevice9_SetVertexShaderConstantF) { if (A(1) + A(3) <= 256) memcpy(d3.vsc[A(1)], M + A(2), 16 * A(3)); return 0; }
API(IDirect3DDevice9_SetPixelShaderConstantF) { if (A(1) + A(3) <= 32) memcpy(d3.psc[A(1)], M + A(2), 16 * A(3)); return 0; }
API(IDirect3DDevice9_SetStreamSource) { u32 i = A(1); if (i < 8) { d3.vb[i] = A(2); d3.vboff[i] = A(3); d3.vbstride[i] = A(4); } return 0; }
API(IDirect3DDevice9_GetStreamSource) { u32 i = A(1); R32(A(2)) = d3.vb[i & 7]; if (d3.vb[i & 7]) addref(d3.vb[i & 7]); R32(A(3)) = d3.vboff[i & 7]; R32(A(4)) = d3.vbstride[i & 7]; return 0; }
API(IDirect3DDevice9_SetStreamSourceFreq) { return 0; }
API(IDirect3DDevice9_SetIndices) { d3.ib = A(1); return 0; }
API(IDirect3DDevice9_GetIndices) { R32(A(1)) = d3.ib; if (d3.ib) addref(d3.ib); return 0; }
API(IDirect3DDevice9_CreateQuery) { return NA; }
static void draw(Draw d) { d3.draws++; d3.prims += d.count; gfx_draw(&d); }
API(IDirect3DDevice9_DrawPrimitive) { draw((Draw){.prim = A(1), .start = A(2), .count = A(3)}); return 0; }
API(IDirect3DDevice9_DrawIndexedPrimitive) { draw((Draw){.prim = A(1), .indexed = 1, .base = A(2), .min = A(3), .nv = A(4), .start = A(5), .count = A(6)}); return 0; }
API(IDirect3DDevice9_DrawPrimitiveUP) { draw((Draw){.prim = A(1), .count = A(2), .up_v = A(3), .stride = A(4)}); d3.vb[0] = 0; return 0; }
API(IDirect3DDevice9_DrawIndexedPrimitiveUP) { draw((Draw){.prim = A(1), .indexed = 1, .min = A(2), .nv = A(3), .count = A(4), .up_i = A(5), .up_ifmt = A(6), .up_v = A(7), .stride = A(8)}); d3.vb[0] = d3.ib = 0; return 0; }
// ---- ресурсы
API(IDirect3DDevice9_CreateTexture) {                    // w h levels usage fmt pool out
  u32 w = A(1), h = A(2), l = A(3), o; if (!w || !h) return BAD;
  if (gfx_lean) take();
  if (!l || A(4) & 0x400) for (l = 1; (w | h) >> l; l++);
  o = obj("IDirect3DTexture9", K_TEX); F(o, O_W) = w; F(o, O_H) = h; F(o, O_LEVELS) = l; F(o, O_USAGE) = A(4); F(o, O_FMT) = A(5); F(o, O_POOL) = A(6); F(o, O_SIZE) = level_off(o, l);
  if (!(F(o, O_DATA) = galloc0(F(o, O_SIZE)))) { gfree(o); return 0x8007000E; } if (texn_ < 2048) texs_[texn_++] = o; else LOG1("больше 2048 текстур"); R32(A(7)) = o; VLOG("текстура %ux%u уровней %u формат %x", w, h, l, A(5)); return 0; }
static u32 buf(const char* vt, u32 kind, u32 n, u32 us, u32 f, u32 pool) { u32 o = obj(vt, kind); F(o, O_SIZE) = n; F(o, O_USAGE) = us; F(o, O_FMT) = f; F(o, O_POOL) = pool; F(o, O_DATA) = galloc0(n); static u32 gen; F(o, O_GEN) = gen += 0x10001; return o; }      // новый буфер на месте старого не должен сойти за него
API(IDirect3DDevice9_CreateVertexBuffer) { R32(A(5)) = buf("IDirect3DVertexBuffer9", K_VB, A(1), A(2), A(3), A(4)); return 0; }
API(IDirect3DDevice9_CreateIndexBuffer) { R32(A(5)) = buf("IDirect3DIndexBuffer9", K_IB, A(1), A(2), A(3), A(4)); return 0; }
#define BUF(I) u32 o = A(0), n = A(1); if (n > F(o, O_SIZE)) return BAD; R32(A(3)) = F(o, O_DATA) + n; F(o, O_GEN)++; return 0;
API(IDirect3DVertexBuffer9_Lock) { BUF() }
API(IDirect3DIndexBuffer9_Lock) { BUF() }
API(IDirect3DVertexBuffer9_Unlock) { return 0; }
API(IDirect3DIndexBuffer9_Unlock) { return 0; }
API(IDirect3DVertexBuffer9_GetDesc) { u32 o = A(0), p = A(1); R32(p) = 100; R32(p + 4) = 6; R32(p + 8) = F(o, O_USAGE); R32(p + 12) = F(o, O_POOL); R32(p + 16) = F(o, O_SIZE); R32(p + 20) = F(o, O_FMT); return 0; }
API(IDirect3DIndexBuffer9_GetDesc) { u32 o = A(0), p = A(1); R32(p) = F(o, O_FMT); R32(p + 4) = 7; R32(p + 8) = F(o, O_USAGE); R32(p + 12) = F(o, O_POOL); R32(p + 16) = F(o, O_SIZE); return 0; }
static int ongpu(u32 o) { return o == back_ || F(o, O_USAGE) & 1; }
static void ensure(u32 t) { if (t != back_ && t != depth_ && !(F(t, O_USAGE) & 2) && !F(t, O_DATA) && (F(t, O_DATA) = galloc0(F(t, O_SIZE)))) gfx_restore(t); }
static u32 lock(u32 t, u32 lv, u32 out, u32 rc) {
  ensure(t);
  u32 f = F(t, O_FMT), w = LW(t, lv), p = pitch(f, w), a = F(t, O_DATA) + level_off(t, lv);
  if (!F(t, O_DATA)) { if (t != back_ && t != depth_) return BAD; if (!(F(t, O_DATA) = galloc0(F(t, O_SIZE)))) return 0x8007000E; a = F(t, O_DATA); }
  if (t == back_) gfx_read(t, F(t, O_DATA), p, f);         // запись в кадр процессором на экран не попадает
  if (rc) a += dxt(f) ? R32(rc + 4) / 4 * p + R32(rc) / 4 * fmt_bits(f) * 2 : R32(rc + 4) * p + R32(rc) * fmt_bits(f) / 8;
  R32(out) = p; R32(out + 4) = a; F(t, O_GEN)++; if (F(t, O_KIND) == K_TEX) F(t, O_LEVEL)++; return 0; }
static u32 unlock(u32 t) { if (F(t, O_KIND) == K_TEX && F(t, O_LEVEL)) F(t, O_LEVEL)--; return 0; }
API(IDirect3DTexture9_LockRect) { return A(1) < F(A(0), O_LEVELS) ? lock(A(0), A(1), A(2), A(3)) : BAD; }
API(IDirect3DTexture9_UnlockRect) { return unlock(A(0)); }
API(IDirect3DTexture9_AddDirtyRect) { return 0; }
API(IDirect3DTexture9_GetLevelCount) { return F(A(0), O_LEVELS); }
API(IDirect3DTexture9_GetType) { return 3; }
API(IDirect3DTexture9_SetLOD) { return 0; }
API(IDirect3DTexture9_GetLOD) { return 0; }
API(IDirect3DTexture9_SetPriority) { return 0; }
API(IDirect3DTexture9_PreLoad) { return 0; }
API(IDirect3DTexture9_GenerateMipSubLevels) { return 0; }
API(IDirect3DTexture9_SetAutoGenFilterType) { return 0; }
static u32 desc(u32 t, u32 lv, u32 p) { R32(p) = F(t, O_FMT); R32(p + 4) = 1; R32(p + 8) = F(t, O_USAGE); R32(p + 12) = F(t, O_POOL); R32(p + 16) = R32(p + 20) = 0; R32(p + 24) = LW(t, lv); R32(p + 28) = LH(t, lv); return 0; }
API(IDirect3DTexture9_GetLevelDesc) { return A(1) < F(A(0), O_LEVELS) ? desc(A(0), A(1), A(2)) : BAD; }
API(IDirect3DTexture9_GetSurfaceLevel) { u32 t = A(0), l = A(1); if (l >= F(t, O_LEVELS)) return BAD; u32 s = F(t, O_SUB + l); if (!s) { s = obj("IDirect3DSurface9", K_SURF); F(s, O_REF) = 0; F(s, O_PARENT) = t; F(s, O_LEVEL) = l; F(t, O_SUB + l) = s; } addref(s); R32(A(2)) = s; return 0; }
API(IDirect3DSurface9_LockRect) { u32 s = A(0), t = F(s, O_PARENT); return t ? lock(t, F(s, O_LEVEL), A(1), A(2)) : lock(s, 0, A(1), A(2)); }
API(IDirect3DSurface9_UnlockRect) { u32 t = F(A(0), O_PARENT); return t ? unlock(t) : 0; }
API(IDirect3DSurface9_GetDesc) { u32 s = A(0), t = F(s, O_PARENT); return t ? desc(t, F(s, O_LEVEL), A(1)) : desc(s, 0, A(1)); }
API(IDirect3DSurface9_GetType) { return 1; }
API(IDirect3DSurface9_GetContainer) { u32 t = F(A(0), O_PARENT); if (!t) t = dev_; R32(A(2)) = t; addref(t); return 0; }
static u32 root(u32 s) { return F(s, O_PARENT) ? F(s, O_PARENT) : s; }
static void rect(u32 s, u32 a, s32* r) { u32 o = root(s), l = F(s, O_PARENT) ? F(s, O_LEVEL) : 0; if (a) memcpy(r, M + a, 16); else { r[0] = r[1] = 0; r[2] = LW(o, l); r[3] = LH(o, l); } }
static u32 copy(u32 s, const s32* q, u32 d, s32 x, s32 y) {      // процессором, без изменения размера и формата
  u32 a = root(s), b = root(d), f = F(a, O_FMT), la = a == s ? 0 : F(s, O_LEVEL), lb = b == d ? 0 : F(d, O_LEVEL), k = dxt(f) ? 4 : 1; ensure(a); ensure(b);
  if (f != F(b, O_FMT)) { LOG1("копия с другим форматом: %x -> %x", f, F(b, O_FMT)); return BAD; } if (!F(a, O_DATA) || !F(b, O_DATA)) return 0x8007000E;
  s32 w = q[2] - q[0], h = q[3] - q[1]; if (x < 0 || y < 0 || q[0] < 0 || q[1] < 0 || w < 0 || h < 0 || q[2] > (s32)LW(a, la) || q[3] > (s32)LH(a, la) || x + w > (s32)LW(b, lb) || y + h > (s32)LH(b, lb)) return BAD;
  u32 pa = pitch(f, LW(a, la)), pb = pitch(f, LW(b, lb)), u = fmt_bits(f) * k * k / 8, n = (w + k - 1) / k * u; for (u32 i = 0; i < (h + k - 1) / k; i++) memmove(M + F(b, O_DATA) + level_off(b, lb) + (y / k + i) * pb + x / k * u, M + F(a, O_DATA) + level_off(a, la) + (q[1] / k + i) * pa + q[0] / k * u, n);
  F(b, O_GEN)++; return 0; }
API(IDirect3DDevice9_UpdateSurface) { s32 q[4]; rect(A(1), A(2), q); u32 p = A(4); return copy(A(1), q, A(3), p ? R32(p) : 0, p ? R32(p + 4) : 0); }
API(IDirect3DDevice9_UpdateTexture) { u32 a = A(1), b = A(2); ensure(a); ensure(b); if (!F(a, O_DATA) || !F(b, O_DATA)) return 0x8007000E; if (F(a, O_SIZE) == F(b, O_SIZE)) memcpy(M + F(b, O_DATA), M + F(a, O_DATA), F(a, O_SIZE)); F(b, O_GEN)++; return 0; }
API(IDirect3DDevice9_StretchRect) { s32 a[4], b[4]; rect(A(1), A(2), a); rect(A(3), A(4), b); if (ongpu(root(A(3)))) { gfx_blit(A(1), a, A(3), b, A(5) >= 2); return 0; } if (ongpu(root(A(1))) || a[2] - a[0] != b[2] - b[0] || a[3] - a[1] != b[3] - b[1]) { LOG1("StretchRect в обычную картинку"); return BAD; } return copy(A(1), a, A(3), b[0], b[1]); }
API(IDirect3DDevice9_GetRenderTargetData) { u32 d = root(A(2)), l = d == A(2) ? 0 : F(A(2), O_LEVEL); if (!ongpu(root(A(1)))) return BAD; ensure(d); if (!F(d, O_DATA)) return 0x8007000E; gfx_read(A(1), F(d, O_DATA) + level_off(d, l), pitch(F(d, O_FMT), LW(d, l)), F(d, O_FMT)); F(d, O_GEN)++; return 0; }
API(IDirect3DDevice9_ColorFill) { s32 r[4]; rect(A(1), A(2), r); if (!ongpu(root(A(1)))) { LOG1("ColorFill обычной картинки"); return BAD; } gfx_fill(A(1), r, A(3)); return 0; }
API(IDirect3DDevice9_SetGammaRamp) { return 0; }
API(IDirect3DDevice9_GetGammaRamp) { for (int i = 0; i < 768; i++) R16(A(2) + 2 * i) = (i & 255) * 257; return 0; }
API(IDirect3DDevice9_ShowCursor) { return 0; }
