// user32, gdi32: одно окно на весь экран и очередь сообщений.
#include "rt.h"
u32 u_wnd, u_w = 640, u_h = 480; static u32 proc_, style_, shown_;
static struct { u32 m, w, l; } q_[64]; static u32 qa_, qb_;
void u_post(u32 m, u32 w, u32 l) { if (qb_ - qa_ < 64) { q_[qb_ & 63].m = m; q_[qb_ & 63].w = w; q_[qb_ & 63].l = l; qb_++; } }
// клавиатуру XXL берёт из сообщений окна: коды DirectInput -> виртуальные клавиши Windows
static const u8 VK[256] = {[1] = 27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', 189, 187, 8, 9, 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', 219, 221, 13, 17, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', 186, 222, 192, 16, 220, 'Z', 'X', 'C', 'V', 'B', 'N', 'M', 188, 190, 191, 16, 106, 18, 32, 20, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 144, 145, 103, 104, 105, 109, 100, 101, 102, 107, 97, 98, 99, 96, 110, [0x57] = 122, 123, [0x9C] = 13, 17, [0xB5] = 111, [0xB8] = 18, [0xC7] = 36, 38, 33, [0xCB] = 37, [0xCD] = 39, [0xCF] = 35, 40, 34, 45, 46};
u8* key_fake; static void keys(void) { static u8 was[256]; u8 now[256] = {0}; if (key_fake) memcpy(now, key_fake, 256); else plat_keys(now); for (u32 i = 0; i < 256; i++) if ((now[i] ^ was[i]) & 0x80) { was[i] = now[i]; if (VK[i]) u_post(now[i] ? 0x100 : 0x101, VK[i], 1 | (i & 127) << 16 | (i >> 7) << 24 | (now[i] ? 0 : 0xC0000000)); } }
static u32 send(Ctx* c, u32 m, u32 w, u32 l) { return proc_ ? rt_call(c, proc_, 4, u_wnd, m, w, l) : 0; }
API(RegisterClassA) { proc_ = R32(A(0) + 4); return 0xC001; }
API(UnregisterClassA) { return 1; }
API(LoadIconA) { return 0x20001; }
API(LoadCursorA) { return 0x20002; }
API(CreateWindowExA) { u_wnd = 0x10001; style_ = A(3); if ((s32)A(6) > 0) u_w = A(6); if ((s32)A(7) > 0) u_h = A(7); LOG("окно %ux%u", u_w, u_h); u32 cs = galloc0(64); send(c, 0x81, 0, cs); send(c, 1, 0, cs); gfree(cs); return u_wnd; }
API(ShowWindow) { if (!shown_ && A(1)) { shown_ = 1; send(c, 0x18, 1, 0); u_post(0x1C, 1, 0); u_post(6, 1, 0); u_post(7, 0, 0); send(c, 5, 0, u_h << 16 | u_w); } return 1; }
API(UpdateWindow) { return 1; }
API(DestroyWindow) { send(c, 2, 0, 0); return 1; }
API(DefWindowProcA) { return A(1) == 0x81; }
API(PostQuitMessage) {
#ifdef PAD_SEQ
  rt_trace(c);                                           // проба: кто закрывает игру
#endif
  u_post(0x12, A(0), 0); return 0; }
static int fetch(u32 p, int rm) { if (qa_ == qb_) return 0; memset(M + p, 0, 28); R32(p) = u_wnd; R32(p + 4) = q_[qa_ & 63].m; R32(p + 8) = q_[qa_ & 63].w; R32(p + 12) = q_[qa_ & 63].l; if (rm) qa_++; return 1; }
API(PeekMessageA) { plat_pump(); keys(); gil_give(); plat_sleep(0); gil_take(); return fetch(A(0), A(4) & 1); }
API(GetMessageA) { while (qa_ == qb_) { plat_pump(); keys(); if (qa_ != qb_) break; gil_give(); plat_sleep(5); gil_take(); } fetch(A(0), 1); return R32(A(0) + 4) != 0x12; }
API(TranslateMessage) { return 0; }
API(DispatchMessageA) { u32 p = A(0); return send(c, R32(p + 4), R32(p + 8), R32(p + 12)); }
API(MessageBoxA) { LOG("СООБЩЕНИЕ [%s]: %s", A(2) ? S(A(2)) : "", A(1) ? S(A(1)) : ""); return 1; }
API(FindWindowA) { return 0; }
API(GetFocus) { return u_wnd; }
API(GetForegroundWindow) { return u_wnd; }
API(GetActiveWindow) { return u_wnd; }
API(GetLastActivePopup) { return u_wnd; }
API(IsIconic) { return 0; }
API(GetMenu) { return 0; }
API(GetDC) { return 0x30001; }
API(ReleaseDC) { return 1; }
static u32 rect(u32 p) { R32(p) = R32(p + 4) = 0; R32(p + 8) = u_w; R32(p + 12) = u_h; return 1; }
API(GetClientRect) { return rect(A(1)); }
API(GetWindowRect) { return rect(A(1)); }
API(AdjustWindowRect) { return 1; }
API(AdjustWindowRectEx) { return 1; }
API(SetWindowPos) { if (!(A(6) & 1) && A(4) && A(5)) { u_w = A(4); u_h = A(5); } return 1; }
API(GetWindowLongA) { return A(1) == (u32)-16 ? style_ : 0; }
API(SetWindowLongA) { u32 o = style_; if (A(1) == (u32)-16) { style_ = A(2); return o; } return 0; }
API(SetWindowTextA) { return 1; }
API(ShowCursor) { return 0; }
API(GetCursorPos) { R32(A(0)) = u_w / 2; R32(A(0) + 4) = u_h / 2; return 1; }
API(GetKeyState) { return 0; }
API(keybd_event) { return 0; }
API(SetTimer) { return 1; }
API(ExitWindowsEx) { return 0; }
API(DeleteObject) { return 1; }
API(GetDeviceGammaRamp) { for (int i = 0; i < 768; i++) R16(A(1) + 2 * i) = (i & 255) * 257; return 1; }
API(SetDeviceGammaRamp) { return 1; }
