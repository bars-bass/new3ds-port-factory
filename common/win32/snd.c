// DirectSound 8: буферы, трёхмерный звук и смеситель. Позицию двигает только смеситель, поэтому игра видит то, что действительно прозвучало.
#include "rt.h"
#include "snd.h"
#include <math.h>
enum { B_DATA = 8, B_SIZE = 12, B_BPS = 16, B_PLAY = 20, B_LOOP = 24, B_POS = 28, B_FRAC = 32, B_FREQ = 36, B_VOL = 40, B_PAN = 44, B_BLK = 48, B_CH = 52, B_BITS = 56, B_FLAGS = 60, B_EV = 64, B_EVN = 68,
  B_GL = 72, B_GR = 76, B_NEW = 80, B_P3 = 84, B_V3 = 96, B_MIN = 108, B_MAX = 112, B_MODE = 116, B_BYTES = 128 };
#define MAXB 512
#define RF(a) (*(float*)(M + (a)))
static u32 ds_, sb_[MAXB], sbn_, prim_; static struct { float p[3], v[3], f[3], t[3], dist, roll, dop; } ls_ = {.f = {0, 0, 1}, .t = {0, 1, 0}, .dist = 1, .roll = 1, .dop = 1};
static u32 evq_[256]; static volatile u32 evw_, evr_;     // события на отметках: смеситель кладёт, snd_tick зовёт под замком игры
s16* snd_cap; u32 snd_capn, snd_capmax;                    // запись того, что ушло в динамики
static float af(u32 v) { float f; memcpy(&f, &v, 4); return f; }
static struct { u32 b, n, fresh, hold, stale; } sm_[8]; static volatile u32 late_;
static int strm(u32 b) { for (int i = 0; i < 8; i++) if (sm_[i].b == b) return i; return -1; }
static u32 com(const char* vt, u32 n) { u32 o = galloc0(n); R32(o) = rt_vt(vt); R32(o + 4) = 1; return o; }
static u32 ref1(u32 o) { return ++R32(o + 4); }
static u32 rel(u32 b) {                                   // данные общие у копий: освобождаются с последней
  u32 r = --R32(b + 4); if (r) return r; u32 d = R32(b + B_DATA), k = 0; plat_snd_lock(); for (u32 i = 0; i < sbn_;) if (sb_[i] == b) { int q = strm(b); if (q >= 0) sm_[q].b = 0; sb_[i] = sb_[--sbn_]; } else { k |= R32(sb_[i] + B_DATA) == d; i++; } if (prim_ == b) prim_ = 0; plat_snd_unlock();
  if (d && !k) gfree(d); if (R32(b + B_EV)) gfree(R32(b + B_EV)); gfree(b); return 0; }
static u32 sub(u32 o) { u32 r = --R32(o + 4); if (!r) { rel(R32(o + 8)); gfree(o); } return r; }
API(DirectSoundCreate8) { if (!ds_) ds_ = com("IDirectSound8", 16); R32(A(1)) = ds_; return 0; }
API(IDirectSound8_QueryInterface) { R32(A(2)) = A(0); return 0; }
API(IDirectSound8_AddRef) { return ref1(A(0)); }
API(IDirectSound8_Release) { return 1; }
API(IDirectSound8_SetCooperativeLevel) { return 0; }
API(IDirectSound8_Compact) { return 0; }
API(IDirectSound8_Initialize) { return 0; }
API(IDirectSound8_GetSpeakerConfig) { R32(A(1)) = 4; return 0; }
API(IDirectSound8_SetSpeakerConfig) { return 0; }
API(IDirectSound8_GetCaps) { u32 p = A(1); memset(M + p + 4, 0, 92); R32(p + 4) = 0xF5F; R32(p + 8) = 100; R32(p + 12) = 200000; R32(p + 16) = 1; return 0; }
static void wfx(u32 b, u32 w) { R32(b + B_CH) = R16(w + 2); R32(b + B_FREQ) = R32(w + 4); R32(b + B_BPS) = R32(w + 8); R32(b + B_BLK) = R16(w + 12); R32(b + B_BITS) = R16(w + 14); if (R16(w) != 1 || (R16(w + 14) != 16 && R16(w + 14) != 8)) LOG1("звук: формат %u, %u бит не поддержан", R16(w), R16(w + 14)); }
static void add(u32 b) { plat_snd_lock(); if (sbn_ < MAXB) sb_[sbn_++] = b; else LOG1("звук: больше %u буферов", MAXB); plat_snd_unlock(); }
API(IDirectSound8_CreateSoundBuffer) {                    // DSBUFFERDESC: размер, флаги, байты, -, WAVEFORMATEX*
  u32 d = A(1), b = com("IDirectSoundBuffer8", B_BYTES), fl = R32(d + 4), z = R32(d + 8); R32(b + B_FLAGS) = fl; R32(b + B_SIZE) = z; RF(b + B_MIN) = 1; RF(b + B_MAX) = 1e9f;
  if (z && !(R32(b + B_DATA) = galloc0(z))) { gfree(b); R32(A(2)) = 0; return 0x8007000E; }
  if (R32(d + 16)) wfx(b, R32(d + 16)); else { R32(b + B_CH) = 2; R32(b + B_FREQ) = 44100; R32(b + B_BPS) = 176400; R32(b + B_BLK) = 4; R32(b + B_BITS) = 16; }
  if (fl & 1) prim_ = b; else add(b); VLOG("звуковой буфер %u байт, %u Гц, каналов %u, флаги %x", z, R32(b + B_FREQ), R32(b + B_CH), fl); R32(A(2)) = b; return 0; }
API(IDirectSound8_DuplicateSoundBuffer) { u32 s = A(1), b = com("IDirectSoundBuffer8", B_BYTES); memcpy(M + b + 8, M + s + 8, B_BYTES - 8); R32(b + B_PLAY) = R32(b + B_POS) = R32(b + B_FRAC) = R32(b + B_EV) = R32(b + B_EVN) = 0; add(b); R32(A(2)) = b; return 0; }
API(IDirectSoundBuffer8_QueryInterface) {
  u32 g = R32(A(1)), b = A(0); const char* i = 0;
  switch (g) {
    case 0: case 0x6825A449: case 0x279AFA85: R32(A(2)) = b; ref1(b); return 0;
    case 0x279AFA84: i = "IDirectSound3DListener"; break; case 0x279AFA86: i = "IDirectSound3DBuffer"; break;
    case 0xB0210783: i = "IDirectSoundNotify"; break; case 0x31EFAC30: i = "IKsPropertySet"; break; }      // последний есть у любой карты, свойств EAX в нём нет
  if (!i) { LOG("звук: интерфейса %x нет", g); R32(A(2)) = 0; return 0x80004002; }
  u32 o = com(i, 16); R32(o + 8) = b; ref1(b); R32(A(2)) = o; return 0; }
API(IKsPropertySet_AddRef) { return ref1(A(0)); }
API(IKsPropertySet_Release) { return sub(A(0)); }
API(IKsPropertySet_QuerySupport) { return 0x80070490; }
API(IKsPropertySet_Get) { return 0x80070490; }
API(IKsPropertySet_Set) { return 0x80070490; }
static u32 dmorel(u32 o) { u32 r = --R32(o + 4); if (!r) gfree(o); return r; }
u32 snd_dmo_new(void) { return com("IMediaObject", 16); }
API(IMediaObject_QueryInterface) {
  u32 g = R32(A(1)); const char* i = g == 0x651b9ad0 ? "IMediaObjectInPlace" : g == 0x4b166a6a ? "IDirectSoundFXI3DL2Reverb" : 0;
  if (g == 0 || g == 0xd8ad0f58) { R32(A(2)) = A(0); ref1(A(0)); return 0; }
  if (!i) { R32(A(2)) = 0; return 0x80004002; }
  R32(A(2)) = com(i, 16); return 0; }
API(IMediaObject_AddRef) { return ref1(A(0)); }
API(IMediaObject_Release) { return dmorel(A(0)); }
API(IMediaObject_SetInputType) { return 0; }
API(IMediaObject_SetOutputType) { return 0; }
API(IMediaObject_Flush) { return 0; }
API(IMediaObject_ProcessInput) { return 0; }
API(IMediaObject_ProcessOutput) { if (A(4)) R32(A(4)) = 0; return 0; }
API(IMediaObjectInPlace_QueryInterface) { return h_IMediaObject_QueryInterface(c, sp); }
API(IMediaObjectInPlace_AddRef) { return ref1(A(0)); }
API(IMediaObjectInPlace_Release) { return dmorel(A(0)); }
API(IMediaObjectInPlace_Process) { return 0; }
API(IMediaObjectInPlace_GetLatency) { if (A(1)) { R32(A(1)) = 0; R32(A(1) + 4) = 0; } return 0; }
API(IDirectSoundFXI3DL2Reverb_QueryInterface) { return h_IMediaObject_QueryInterface(c, sp); }
API(IDirectSoundFXI3DL2Reverb_AddRef) { return ref1(A(0)); }
API(IDirectSoundFXI3DL2Reverb_Release) { return dmorel(A(0)); }
API(IDirectSoundFXI3DL2Reverb_SetAllParameters) { return 0; }
API(IDirectSoundFXI3DL2Reverb_GetAllParameters) { if (A(1)) memset(M + A(1), 0, 48); return 0; }
API(IDirectSoundFXI3DL2Reverb_SetPreset) { return 0; }
API(IDirectSoundFXI3DL2Reverb_GetPreset) { if (A(1)) R32(A(1)) = 0; return 0; }
API(IDirectSoundFXI3DL2Reverb_SetQuality) { return 0; }
API(IDirectSoundFXI3DL2Reverb_GetQuality) { if (A(1)) R32(A(1)) = 2; return 0; }
API(IDirectSoundBuffer8_AddRef) { return ref1(A(0)); }
API(IDirectSoundBuffer8_Release) { return rel(A(0)); }
API(IDirectSoundBuffer8_GetCaps) { u32 p = A(1); R32(p + 4) = R32(A(0) + B_FLAGS); R32(p + 8) = R32(A(0) + B_SIZE); R32(p + 12) = R32(p + 16) = 0; return 0; }
API(IDirectSoundBuffer8_GetCurrentPosition) { u32 b = A(0), p = R32(b + B_POS); if (A(1)) R32(A(1)) = p; if (A(2)) R32(A(2)) = p; return 0; }      // дальше p ничего ещё не смешано: сообщишь больше – игра затрёт звучащий хвост (щелчки)
API(IDirectSoundBuffer8_GetFormat) { u32 b = A(0), p = A(1); if (A(3)) R32(A(3)) = 18; if (p) { R16(p) = 1; R16(p + 2) = R32(b + B_CH); R32(p + 4) = R32(b + B_FREQ); R32(p + 8) = R32(b + B_BPS); R16(p + 12) = R32(b + B_BLK); R16(p + 14) = R32(b + B_BITS); if (A(2) >= 18) R16(p + 16) = 0; } return 0; }
API(IDirectSoundBuffer8_SetFormat) { wfx(A(0), A(1)); return 0; }
API(IDirectSoundBuffer8_GetVolume) { R32(A(1)) = R32(A(0) + B_VOL); return 0; }
API(IDirectSoundBuffer8_SetVolume) { R32(A(0) + B_VOL) = A(1); return 0; }
API(IDirectSoundBuffer8_GetPan) { R32(A(1)) = R32(A(0) + B_PAN); return 0; }
API(IDirectSoundBuffer8_SetPan) { R32(A(0) + B_PAN) = A(1); return 0; }
API(IDirectSoundBuffer8_GetFrequency) { R32(A(1)) = R32(A(0) + B_FREQ); return 0; }
API(IDirectSoundBuffer8_SetFrequency) { u32 b = A(0), k = R32(b + B_BLK); R32(b + B_FREQ) = A(1) ? A(1) : k ? R32(b + B_BPS) / k : 44100; return 0; }
API(IDirectSoundBuffer8_GetStatus) { u32 b = A(0); R32(A(1)) = R32(b + B_PLAY) ? 1 | (R32(b + B_LOOP) ? 4 : 0) : 0; return 0; }
API(IDirectSoundBuffer8_Lock) {                           // смещение, байты, p1, n1, p2, n2, флаги
  u32 b = A(0), o = A(1), n = A(2), z = R32(b + B_SIZE); if (A(7) & 2) n = z; if (A(7) & 1) o = R32(b + B_POS); if (o >= z || n > z) return 0x80070057;
  u32 n1 = o + n > z ? z - o : n; R32(A(3)) = R32(b + B_DATA) + o; R32(A(4)) = n1; if (A(5)) { R32(A(5)) = n > n1 ? R32(b + B_DATA) : 0; R32(A(6)) = n - n1; } return 0; }
// Музыка и реплики: буфер из двух половин, игра пишет ту, что сейчас не звучит. Не успела – голос затихает и ждёт у границы, а не повторяет старое
API(IDirectSoundBuffer8_Unlock) {
  u32 b = A(0), z = R32(b + B_SIZE), o = A(1) - R32(b + B_DATA); if (!R32(b + B_LOOP) || !R32(b + B_PLAY) || A(2) != z / 2 || (o && o != z / 2)) return 0;
  plat_snd_lock(); int i = strm(b); if (i < 0 && (i = strm(0)) >= 0) { sm_[i].b = b; sm_[i].n = 0; sm_[i].fresh = 3; sm_[i].hold = sm_[i].stale = 0; } if (i >= 0) { sm_[i].n++; sm_[i].fresh |= o ? 2 : 1; } plat_snd_unlock(); return 0; }
API(IDirectSoundBuffer8_Play) { u32 b = A(0); plat_snd_lock(); if (!R32(b + B_PLAY)) { R32(b + B_NEW) = 1; int i = strm(b); if (i >= 0) sm_[i].b = 0; } R32(b + B_LOOP) = A(3) & 1; R32(b + B_PLAY) = 1; plat_snd_unlock(); return 0; }
static void evpush(u32 h) { if (evw_ - evr_ < 256) { evq_[evw_ & 255] = h; __sync_synchronize(); evw_++; } }
static void stopped(u32 b) { for (u32 k = 0, n = R32(b + B_EVN), e = R32(b + B_EV); k < n; k++) if (R32(e + 8 * k) == ~0u) evpush(R32(e + 8 * k + 4)); }
API(IDirectSoundBuffer8_Stop) { u32 b = A(0); plat_snd_lock(); if (R32(b + B_PLAY)) { stopped(b); } R32(b + B_PLAY) = 0; plat_snd_unlock(); return 0; }
API(IDirectSoundBuffer8_SetCurrentPosition) { u32 b = A(0), k = R32(b + B_BLK); if (A(1) >= R32(b + B_SIZE)) return 0x80070057; plat_snd_lock(); R32(b + B_POS) = k ? A(1) / k * k : A(1); R32(b + B_FRAC) = 0; plat_snd_unlock(); return 0; }
API(IDirectSoundBuffer8_Restore) { return 0; }
API(IDirectSoundBuffer8_Initialize) { return 0; }
API(IDirectSoundBuffer8_SetFX) { return 0x80004001; }
API(IDirectSoundNotify_AddRef) { return ref1(A(0)); }
API(IDirectSoundNotify_Release) { return sub(A(0)); }
API(IDirectSoundNotify_SetNotificationPositions) { u32 b = R32(A(0) + 8), n = A(1), e = n ? galloc(8 * n) : 0, old = R32(b + B_EV); if (n && !e) return 0x8007000E; if (n) memcpy(M + e, M + A(2), 8 * n); plat_snd_lock(); R32(b + B_EV) = e; R32(b + B_EVN) = n; plat_snd_unlock(); if (old) gfree(old); VLOG("звук: %u отметок в буфере", n); return 0; }
// ---- трёхмерный звук; отложенные изменения применяются сразу
static void v3(u32 a, float x, float y, float z) { RF(a) = x; RF(a + 4) = y; RF(a + 8) = z; }
#define B3 R32(A(0) + 8)
#define F3(i) af(A(i)), af(A(i + 1)), af(A(i + 2))
API(IDirectSound3DBuffer_AddRef) { return ref1(A(0)); }
API(IDirectSound3DBuffer_Release) { return sub(A(0)); }
API(IDirectSound3DBuffer_SetPosition) { v3(B3 + B_P3, F3(1)); return 0; }
API(IDirectSound3DBuffer_GetPosition) { memcpy(M + A(1), M + B3 + B_P3, 12); return 0; }
API(IDirectSound3DBuffer_SetVelocity) { v3(B3 + B_V3, F3(1)); return 0; }
API(IDirectSound3DBuffer_GetVelocity) { memcpy(M + A(1), M + B3 + B_V3, 12); return 0; }
API(IDirectSound3DBuffer_SetMinDistance) { R32(B3 + B_MIN) = A(1); return 0; }
API(IDirectSound3DBuffer_GetMinDistance) { R32(A(1)) = R32(B3 + B_MIN); return 0; }
API(IDirectSound3DBuffer_SetMaxDistance) { R32(B3 + B_MAX) = A(1); return 0; }
API(IDirectSound3DBuffer_GetMaxDistance) { R32(A(1)) = R32(B3 + B_MAX); return 0; }
API(IDirectSound3DBuffer_SetMode) { R32(B3 + B_MODE) = A(1); return 0; }
API(IDirectSound3DBuffer_GetMode) { R32(A(1)) = R32(B3 + B_MODE); return 0; }
API(IDirectSound3DBuffer_SetAllParameters) { u32 p = A(1), b = B3; memcpy(M + b + B_P3, M + p + 4, 24); R32(b + B_MIN) = R32(p + 52); R32(b + B_MAX) = R32(p + 56); R32(b + B_MODE) = R32(p + 60); if (R32(p + 28) < 360) LOG1("звук: направленный конус источника не учтён"); return 0; }
API(IDirectSound3DBuffer_GetAllParameters) { u32 p = A(1), b = B3; memcpy(M + p + 4, M + b + B_P3, 24); R32(p + 28) = R32(p + 32) = 360; v3(p + 36, 0, 0, 1); R32(p + 48) = 0; R32(p + 52) = R32(b + B_MIN); R32(p + 56) = R32(b + B_MAX); R32(p + 60) = R32(b + B_MODE); return 0; }
API(IDirectSound3DBuffer_SetConeAngles) { if (A(1) < 360) LOG1("звук: направленный конус источника не учтён"); return 0; }
API(IDirectSound3DBuffer_SetConeOrientation) { return 0; }
API(IDirectSound3DBuffer_SetConeOutsideVolume) { return 0; }
API(IDirectSound3DListener_AddRef) { return ref1(A(0)); }
API(IDirectSound3DListener_Release) { return sub(A(0)); }
static void h3(float* d, u32 a) { memcpy(d, M + a, 12); }
API(IDirectSound3DListener_SetAllParameters) { memcpy(&ls_, M + A(1) + 4, 60); return 0; }
API(IDirectSound3DListener_GetAllParameters) { memcpy(M + A(1) + 4, &ls_, 60); return 0; }
API(IDirectSound3DListener_SetDistanceFactor) { ls_.dist = af(A(1)); return 0; }
API(IDirectSound3DListener_SetDopplerFactor) { ls_.dop = af(A(1)); return 0; }
API(IDirectSound3DListener_SetRolloffFactor) { ls_.roll = af(A(1)); return 0; }
API(IDirectSound3DListener_SetOrientation) { float q[6] = {F3(1), F3(4)}; memcpy(ls_.f, q, 24); return 0; }
API(IDirectSound3DListener_SetPosition) { float q[3] = {F3(1)}; memcpy(ls_.p, q, 12); return 0; }
API(IDirectSound3DListener_GetPosition) { memcpy(M + A(1), ls_.p, 12); return 0; }
API(IDirectSound3DListener_SetVelocity) { float q[3] = {F3(1)}; memcpy(ls_.v, q, 12); return 0; }
API(IDirectSound3DListener_CommitDeferredSettings) { return 0; }
static float dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float db(s32 v) { return v >= 0 ? 1 : v <= -10000 ? 0 : powf(10, v / 2000.f); }      // сотые доли децибела
static void gains(u32 b, float master, float* l, float* r, float* rate) {
  float g = db((s32)R32(b + B_VOL)) * master; s32 pan = (s32)R32(b + B_PAN); *rate = 1; *l = pan > 0 ? g * db(-pan) : g; *r = pan < 0 ? g * db(pan) : g;
  u32 md = R32(b + B_MODE); if (!(R32(b + B_FLAGS) & 0x10) || md == 2) return;
  float d[3], v[3]; h3(d, b + B_P3); h3(v, b + B_V3); if (md != 1) for (int i = 0; i < 3; i++) d[i] -= ls_.p[i];
  float n = sqrtf(dot(d, d)), mn = RF(b + B_MIN), mx = RF(b + B_MAX), q = n < mn ? mn : n; if (n > mx) { if (R32(b + B_FLAGS) & 0x20000) { *l = *r = 0; return; } q = mx > mn ? mx : mn; }
  g *= mn > 0 ? mn / (mn + ls_.roll * (q - mn)) : 0; *l = *r = g; if (n < 1e-6f) return;
  float R[3] = {ls_.t[1] * ls_.f[2] - ls_.t[2] * ls_.f[1], ls_.t[2] * ls_.f[0] - ls_.t[0] * ls_.f[2], ls_.t[0] * ls_.f[1] - ls_.t[1] * ls_.f[0]}, z = sqrtf(dot(R, R)), x = md == 1 ? d[0] / n : z > 0 ? dot(d, R) / (n * z) : 0;
  if (x > 1) x = 1; if (x < -1) x = -1; if (x > 0) *l = g * sqrtf(1 - x); else *r = g * sqrtf(1 + x);      // дальнее ухо глуше
  if (ls_.dop > 0) { float c = 343 / (ls_.dist > 0 ? ls_.dist : 1), vs = -dot(v, d) / n * ls_.dop, vl = md == 1 ? 0 : -dot(ls_.v, d) / n * ls_.dop, k = c - vs; k = k > 0 ? (c - vl) / k : 2; *rate = k < .5f ? .5f : k > 2 ? 2 : k; } }
static s32 smp(const u8* d, u32 i, int ch, int c, int b16) { return b16 ? ((const s16*)d)[i * ch + c] : (d[i * ch + c] - 128) << 8; }
static void crossed(u32 b, u32 was, u32 adv) {            // отметки на пути was .. was + adv, с переходом через край
  u32 z = R32(b + B_SIZE), e = R32(b + B_EV); for (u32 k = 0, n = R32(b + B_EVN); k < n; k++) { u32 o = R32(e + 8 * k); if (o < z && (o + z - was) % z < adv) evpush(R32(e + 8 * k + 4)); } }
static void voice(u32 b, s32* acc, float master) {
  u32 k = R32(b + B_BLK), z = k ? R32(b + B_SIZE) / k : 0, ch = R32(b + B_CH), b16 = R32(b + B_BITS) == 16; if (!z || !R32(b + B_DATA)) return;
  float l, r, rt; gains(b, master, &l, &r, &rt); if (R32(b + B_NEW)) { RF(b + B_GL) = l; RF(b + B_GR) = r; R32(b + B_NEW) = 0; }
  int sm = strm(b); if (sm >= 0 && sm_[sm].n > 3) {        // rem – сколько смешиваний осталось до границы половины
    u32 p = R32(b + B_POS), hz = R32(b + B_SIZE) / 2, ok = sm_[sm].fresh & (p < hz ? 2 : 1); float rem = (hz - p % hz) / (k * (float)R32(b + B_FREQ) * rt * SND_N / SND_RATE); if (ok) sm_[sm].hold = 0; if (sm_[sm].stale) l = r = 0;
    if (!ok && rem < 2.1f && sm_[sm].hold < 150) { if (rem <= 1.05f) { if (!sm_[sm].hold++) late_++; RF(b + B_GL) = RF(b + B_GR) = 0; return; } l = r = 0; } }
  s32 gl = (s32)(RF(b + B_GL) * 65536), gr = (s32)(RF(b + B_GR) * 65536), dl = ((s32)(l * 65536) - gl) / SND_N, dr = ((s32)(r * 65536) - gr) / SND_N; RF(b + B_GL) = l; RF(b + B_GR) = r;   // громкость меняется плавно, без щелчков
  u32 st = (u32)(R32(b + B_FREQ) * rt * (65536.0 / SND_RATE) + .5), i = R32(b + B_POS) / k, fr = R32(b + B_FRAC), loop = R32(b + B_LOOP), was = i * k, adv = 0, end = 0; const u8* d = M + R32(b + B_DATA); int mute = !(gl | gr | dl | dr); if (i >= z) i = 0;
  for (u32 n = 0; n < SND_N; n++) {
    if (!mute) { u32 j = i + 1 < z ? i + 1 : loop ? 0 : i; s32 a = smp(d, i, ch, 0, b16), c = a + (((smp(d, j, ch, 0, b16) - a) * (s32)(fr >> 2)) >> 14), e = c; if (ch > 1) { a = smp(d, i, ch, 1, b16); e = a + (((smp(d, j, ch, 1, b16) - a) * (s32)(fr >> 2)) >> 14); }
      acc[2 * n] += (s32)((s64)c * gl >> 16); acc[2 * n + 1] += (s32)((s64)e * gr >> 16); gl += dl; gr += dr; }
    fr += st; u32 q = fr >> 16; fr &= 65535; i += q; adv += q; if (i >= z) { if (!loop) { end = 1; adv -= i - z; break; } i %= z; } }
  if (R32(b + B_EVN) && adv) crossed(b, was, adv * k > R32(b + B_SIZE) ? R32(b + B_SIZE) : adv * k);
  if (end) { R32(b + B_PLAY) = R32(b + B_POS) = R32(b + B_FRAC) = 0; stopped(b); } else { R32(b + B_POS) = i * k; R32(b + B_FRAC) = fr; }
  if (sm >= 0) { u32 hz = R32(b + B_SIZE) / 2, h = i * k >= hz; if (h != was >= hz) { sm_[sm].stale = !(sm_[sm].fresh & (1 << h)) && sm_[sm].n > 3; sm_[sm].fresh &= ~(1 << h); } } }
void snd_mix(s16* out) {                                  // SND_N стереоотсчётов
  static s32 acc[2 * SND_N]; memset(acc, 0, sizeof acc); plat_snd_lock(); float m = prim_ ? db((s32)R32(prim_ + B_VOL)) : 1;
  for (u32 i = 0; i < sbn_; i++) if (R32(sb_[i] + B_PLAY)) voice(sb_[i], acc, m); plat_snd_unlock();
  for (u32 i = 0; i < 2 * SND_N; i++) out[i] = acc[i] > 32767 ? 32767 : acc[i] < -32768 ? -32768 : acc[i];
  if (snd_cap && snd_capn + SND_N <= snd_capmax) { memcpy(snd_cap + 2 * snd_capn, out, 4 * SND_N); snd_capn += SND_N; } }
void snd_tick(void) { static u32 say = 1; if (late_ >= say) { LOG("музыка ждала данных: %u раз", late_); say = late_ * 2; } while (evr_ != evw_) { u32 h = evq_[evr_ & 255]; __sync_synchronize(); evr_++; k_event(h, 1); } }      // раз в несколько мс, под замком игры
