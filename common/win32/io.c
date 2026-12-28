// DirectInput 8.
#include "rt.h"
static u32 com(const char* vt, u32 n) { u32 o = galloc0(n); R32(o) = rt_vt(vt); R32(o + 4) = 1; return o; }
// ---- ввод
static u32 di_;
API(DirectInput8Create) { if (!di_) di_ = com("IDirectInput8A", 16); R32(A(3)) = di_; return 0; }
API(IDirectInput8A_QueryInterface) { R32(A(2)) = A(0); return 0; }
API(IDirectInput8A_AddRef) { return ++R32(A(0) + 4); }
API(IDirectInput8A_Release) { return 1; }
#ifdef KAL_WALK
#define WALK_POLL plat_pad(p)                              // робот (walk2.c) работает из опроса кнопок – опрашивать и при подменённых
#else
#define WALK_POLL (void)0
#endif
Pad* pad_fake; static int pad(Pad* p) { memset(p, 0, sizeof *p); p->pov = -1; if (pad_fake) { WALK_POLL; *p = *pad_fake; return 1; } return plat_pad(p); }
static const u32 PADID[4] = {0x33445350, 0x11D05844, 0x4553A1BF, 0x00005453};      // свой номер устройства
API(IDirectInput8A_EnumDevices) {                        // тип, обратный вызов, данные, флаги: 1 – подключённые, 0x100 – только с отдачей (её нет)
  Pad p; VLOG("EnumDevices тип %u, флаги %x", A(1), A(4)); if ((A(1) != 4 && A(1) != 0) || A(4) & 0x100 || !pad(&p)) return 0;
  u32 d = galloc0(580), cb = A(2), cx = A(3); R32(d) = 580; memcpy(M + d + 4, PADID, 16); memcpy(M + d + 20, PADID, 16); R32(d + 36) = 0x215; strcpy(S(d + 40), "New 3DS"); strcpy(S(d + 300), "New 3DS"); rt_call(c, cb, 2, d, cx); gfree(d); LOG("игра нашла геймпад"); return 0; }
API(IDirectInput8A_GetDeviceStatus) { return 1; }
// устройство: [8] вид (0 мышь, 1 клавиатура, 2 геймпад) [12] [16] пределы осей
API(IDirectInput8A_CreateDevice) { u32 t = R32(A(1)), k = t == 0x6F1D2B61 ? 1 : t == PADID[0] ? 2 : 0; if (!k && t != 0x6F1D2B60) { LOG("устройство ввода %x: нет", t); return 0x80040154; } u32 o = com("IDirectInputDevice8A", 64); R32(o + 8) = k; R32(o + 16) = 65535; R32(A(2)) = o; return 0; }
API(IDirectInputDevice8A_QueryInterface) { R32(A(2)) = A(0); return 0; }
API(IDirectInputDevice8A_AddRef) { return ++R32(A(0) + 4); }
API(IDirectInputDevice8A_Release) { return R32(A(0) + 4) ? --R32(A(0) + 4) : 0; }
API(IDirectInputDevice8A_GetCapabilities) { u32 p = A(1), k = R32(A(0) + 8); static const u32 C[3][4] = {{0x212, 3, 3, 0}, {0x413, 0, 101, 0}, {0x215, 4, 12, 1}}; R32(p + 4) = 1; memcpy(M + p + 8, C[k], 16); return 0; }
API(IDirectInputDevice8A_EnumObjects) {                  // обратный вызов, данные, виды; перечисляем только геймпад
  static const struct { u32 g, of, ty; const char* n; } T[] = {{0xA36D02E0, 0, 2, "X"}, {0xA36D02E1, 4, 0x102, "Y"}, {0xA36D02E3, 0x14, 0x202, "Rz"}, {0xA36D02E4, 0x18, 0x302, "Slider"}, {0xA36D02F2, 0x20, 0x10, "POV"}}; if (R32(A(0) + 8) != 2) return 0;
  u32 cb = A(1), cx = A(2), f = A(3), p = galloc0(316); for (u32 i = 0; i < 17; i++) { u32 b = i >= 5, ty = b ? (i - 5) << 8 | 4 : T[i].ty; if (f && !(ty & f & 0xff)) continue; memset(M + p, 0, 316); R32(p) = 316; R32(p + 4) = b ? 0xA36D02F0 : T[i].g; R32(p + 8) = 0x11CFC9F3; R32(p + 12) = 0x4544C7BF; R32(p + 16) = 0x00005453; R32(p + 20) = b ? 0x30 + i - 5 : T[i].of; R32(p + 24) = ty; if (b) snprintf(S(p + 32), 32, "Button %u", i - 5); else strcpy(S(p + 32), T[i].n); if (!rt_call(c, cb, 2, p, cx)) break; }
  gfree(p); return 0; }
API(IDirectInputDevice8A_CreateEffect) { if (A(3)) R32(A(3)) = 0; return 0x80004001; }      // отдачи нет
API(IDirectInputDevice8A_GetProperty) { u32 p = A(2); if (A(1) == 4) { R32(p + 16) = R32(A(0) + 12); R32(p + 20) = R32(A(0) + 16); } return 0; }
API(IDirectInputDevice8A_SetProperty) { u32 p = A(2); if (A(1) == 4) { if ((s32)R32(p + 16) >= (s32)R32(p + 20)) return 0x80070057; R32(A(0) + 12) = R32(p + 16); R32(A(0) + 16) = R32(p + 20); } return 0; }
API(IDirectInputDevice8A_SetDataFormat) { return 0; }
API(IDirectInputDevice8A_SetEventNotification) { return 0; }
API(IDirectInputDevice8A_SetCooperativeLevel) { return 0; }
API(IDirectInputDevice8A_Acquire) { return 0; }
API(IDirectInputDevice8A_Unacquire) { return 0; }
API(IDirectInputDevice8A_Poll) { return 0; }
static s32 axis(u32 o, s32 v) { s32 a = R32(o + 12), b = R32(o + 16); return v >= 1000 ? b : v <= -1000 ? a : (s32)(a + ((s64)b - a) * (v + 1000) / 2000); }
API(IDirectInputDevice8A_GetDeviceState) {
  if (R32(A(0) + 8) == 2) { u32 o = A(0), p = A(2); Pad g; if (A(1) < 0x50) return 0x80070057; memset(M + p, 0, A(1)); if (!pad(&g)) return 0x8007001E; for (u32 i = 0; i < 8; i++) R32(p + 4 * i) = axis(o, 0); R32(p) = axis(o, g.x); R32(p + 4) = axis(o, g.y); R32(p + 0x14) = axis(o, g.rx); R32(p + 0x18) = axis(o, g.ry); for (int i = 1; i < 4; i++) R32(p + 0x20 + 4 * i) = ~0u; R32(p + 0x20) = g.pov; for (int i = 0; i < 12; i++) R8(p + 0x30 + i) = g.b >> i & 1 ? 0x80 : 0; return 0; }
  memset(M + A(2), 0, A(1)); if (R32(A(0) + 8) == 1 && A(1) >= 256) plat_keys(M + A(2)); return 0; }
static u8 last_[256];
API(IDirectInputDevice8A_GetDeviceData) {                // события клавиш: {код, данные, время, номер, доп}
  u32 want = R32(A(3)), out = A(2), n = 0; static u32 seq;
  if (R32(A(0) + 8) == 1) { u8 k[256]; memset(k, 0, 256); plat_keys(k); for (int i = 0; i < 256; i++) if (k[i] != last_[i]) { if (n >= want) break; if (out) { u32 p = out + n * A(1); R32(p) = i; R32(p + 4) = k[i]; R32(p + 8) = (u32)(plat_us() / 1000); R32(p + 12) = ++seq; if (!(A(4) & 1)) last_[i] = k[i]; } n++; } }
  R32(A(3)) = n; return 0; }
