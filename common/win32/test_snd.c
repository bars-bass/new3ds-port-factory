// Проверка звука без запуска игры, через вызовы DirectSound 8. Ожидаемые числа посчитаны заранее.
#include "snd.h"
#include <math.h>
static Ctx* c_; static u32 ds_, out_; static int bad_, all_; static s16 o_[2 * SND_N];
static u32 vc(u32 o, const char* m, int n, const u32* a) { u32 f = rt_host(m), v[8] = {o}; for (int i = 0; i < n; i++) v[i + 1] = a[i]; if (!f) { LOG("ОШИБКА нет метода %s", m); bad_++; return ~0u; }
  switch (n) { case 0: return rt_call(c_, f, 1, v[0]); case 1: return rt_call(c_, f, 2, v[0], v[1]); case 2: return rt_call(c_, f, 3, v[0], v[1], v[2]); case 3: return rt_call(c_, f, 4, v[0], v[1], v[2], v[3]); case 4: return rt_call(c_, f, 5, v[0], v[1], v[2], v[3], v[4]); default: return rt_call(c_, f, 8, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]); } }
#define O(o, m, ...) vc(o, #m, sizeof((u32[]){0, ##__VA_ARGS__}) / 4 - 1, (u32[]){__VA_ARGS__ + 0})
#define B(b, m, ...) O(b, IDirectSoundBuffer8_##m, ##__VA_ARGS__)
static u32 fb(float f) { u32 v; memcpy(&v, &f, 4); return v; }
static void ok(const char* n, double got, double want, double tol) { all_++; int e = fabs(got - want) > tol; bad_ += e; LOG("%s %s: %.3f, надо %.3f", e ? "ОШИБКА" : "верно", n, got, want); }
static u32 mk(u32 fl, u32 n, u32 hz, u32 ch, u32 bits) { u32 w = galloc0(20), d = galloc0(36); R16(w) = 1; R16(w + 2) = ch; R32(w + 4) = hz; R32(w + 8) = hz * ch * bits / 8; R16(w + 12) = ch * bits / 8; R16(w + 14) = bits; R32(d) = 36; R32(d + 4) = fl; R32(d + 8) = n; R32(d + 16) = fl & 1 ? 0 : w; O(ds_, IDirectSound8_CreateSoundBuffer, d, out_, 0); gfree(w); gfree(d); return R32(out_); }
static u32 data(u32 b) { B(b, Lock, 0, 0, out_, out_ + 4, out_ + 8, out_ + 12, 2); return R32(out_); }
static u32 flat(u32 fl, int v, u32 hz) { u32 b = mk(fl, 4000, hz, 1, 16), a = data(b); for (int i = 0; i < 2000; i++) *(s16*)(M + a + 2 * i) = v; return b; }
static u32 posn(u32 b) { B(b, GetCurrentPosition, out_, 0); return R32(out_); }
static u32 stat(u32 b) { B(b, GetStatus, out_); return R32(out_); }
static u32 iface(u32 b, u32 g) { u32 p = galloc0(16); R32(p) = g; B(b, QueryInterface, p, out_); gfree(p); return R32(out_); }
static void music(const char* path) {                      // настоящая музыка игры: кольцевой буфер, половины дописываются по отметкам
  FILE* f = fopen(path, "rb"); if (!f) { LOG("нет %s: проверка музыкой пропущена", path); return; }
  u32 z = 32768, b = mk(0x100, z, SND_RATE, 2, 16), a = data(b), n = iface(b, 0xB0210783), t = galloc0(16), ev[2]; for (int i = 0; i < 2; i++) { ev[i] = rt_call(c_, rt_host("CreateEventA"), 4, 0, 0, 0, 0); R32(t + 8 * i) = i * z / 2; R32(t + 8 * i + 4) = ev[i]; }
  O(n, IDirectSoundNotify_SetNotificationPositions, 2, t); fread(M + a, 1, z, f); R32(out_ + 16) = ev[0]; R32(out_ + 20) = ev[1];
  snd_capmax = 6 * SND_RATE; snd_cap = calloc(snd_capmax, 4); snd_capn = 0; rt_call(c_, rt_host("WaitForSingleObject"), 2, ev[0], 0); B(b, Play, 0, 0, 1); int first = 1; u32 late = 0;
  while (snd_capn + SND_N <= snd_capmax) { u32 w = 2; for (int k = 0; k < 500 && w > 1; k++) w = !rt_call(c_, rt_host("WaitForSingleObject"), 2, ev[0], 0) ? 0 : !rt_call(c_, rt_host("WaitForSingleObject"), 2, ev[1], 2) ? 1 : 2; if (w > 1) { late++; break; } if (first && !w) { first = 0; continue; } u32 h = w ? 0 : z / 2; u32 g = (u32)fread(M + a + h, 1, z / 2, f); if (g < z / 2) memset(M + a + h + g, 0, z / 2 - g); }
  B(b, Stop); fclose(f); f = fopen(path, "rb"); u32 s0 = 0; while (s0 < snd_capn && !snd_cap[2 * s0] && !snd_cap[2 * s0 + 1]) s0++; s16 q[2]; u32 k0 = 0; while (fread(q, 4, 1, f) == 1 && !q[0] && !q[1]) k0++;
  u32 wrong = 0, cnt = 0; for (u32 i = s0; i < snd_capn; i++) { if (i > s0 && fread(q, 4, 1, f) != 1) break; cnt++; wrong += q[0] != snd_cap[2 * i] || q[1] != snd_cap[2 * i + 1]; } fclose(f);
  LOG("музыка: %u отсчётов, тишины в начале %u", cnt, k0); ok("музыка дошла без единого искажения", wrong + 1000 * late + (cnt < 4 * SND_RATE ? 1e6 : 0), 0, 0); free(snd_cap); snd_cap = 0; B(b, Release); }
void snd_test(void) {
  gil_take(); c_ = rt_ctx_new(); out_ = galloc0(64); rt_call(c_, rt_host("DirectSoundCreate8"), 3, 0, out_, 0); ds_ = R32(out_); u32 b, e, a, used = mem_used;
#define MIX() snd_mix(o_)
#define L o_[2 * 200]
#define R o_[2 * 200 + 1]
  b = flat(0, 8000, SND_RATE); B(b, Play, 0, 0, 1); MIX(); ok("моно слева", L, 8000, 1); ok("моно справа", R, 8000, 1); ok("позиция, байт", posn(b), 2 * SND_N, 0);
  B(b, SetPan, 1000); MIX(); MIX(); ok("панорама +10 дБ слева", L, 2530, 2); ok("панорама +10 дБ справа", R, 8000, 1); B(b, SetPan, 0);
  B(b, SetVolume, (u32)-600); MIX(); MIX(); ok("громкость -6 дБ", L, 4009, 2); B(b, SetVolume, (u32)-10000); MIX(); MIX(); ok("громкость -100 дБ", L, 0, 0); B(b, SetVolume, 0); MIX(); MIX();
  u32 p = mk(1, 0, 0, 0, 0); B(p, SetVolume, (u32)-600); MIX(); MIX(); ok("общая громкость -6 дБ", L, 4009, 2); B(p, Release); MIX(); MIX(); ok("без основного буфера", L, 8000, 1);
  e = flat(0, 30000, SND_RATE); B(e, Play, 0, 0, 1); MIX(); ok("сумма не переполняется", L, 32767, 0); B(e, Release); B(b, Stop); MIX(); ok("после Stop тишина", L, 0, 0); ok("состояние после Stop", stat(b), 0, 0); B(b, Release);
  b = mk(0, 4000, SND_RATE / 2, 1, 16); a = data(b); for (int i = 0; i < 2000; i++) *(s16*)(M + a + 2 * i) = i * 10; B(b, Play, 0, 0, 0); MIX(); ok("половинная частота, между точками", o_[2 * 101], 505, 1); ok("половинная частота, позиция", posn(b), SND_N, 0);
  B(b, SetFrequency, SND_RATE * 2); B(b, SetCurrentPosition, 0); MIX(); ok("двойная частота", o_[2 * 100], 2000, 1); B(b, SetFrequency, 0); B(b, GetFrequency, out_); ok("исходная частота", R32(out_), SND_RATE / 2, 0); ok("играет один раз", stat(b), 1, 0);
  for (int i = 0; i < 12; i++) MIX(); ok("закончился сам", stat(b), 0, 0); ok("позиция в начале", posn(b), 0, 0); ok("тишина после конца", L, 0, 0); B(b, Release);
  b = mk(0, 1000, SND_RATE, 1, 16); B(b, Play, 0, 0, 1); for (int i = 0; i < 4; i++) MIX(); ok("повтор: позиция", posn(b), 4 * 2 * SND_N % 1000, 0); ok("повтор: состояние", stat(b), 5, 0); B(b, Release);
  b = mk(0, 2000, SND_RATE, 1, 8); a = data(b); memset(M + a, 192, 2000); B(b, Play, 0, 0, 1); MIX(); ok("8 бит", L, 16384, 1); B(b, Release);
  b = mk(0, 8000, SND_RATE, 2, 16); a = data(b); for (int i = 0; i < 2000; i++) { *(s16*)(M + a + 4 * i) = 1000; *(s16*)(M + a + 4 * i + 2) = -3000; } B(b, Play, 0, 0, 1); MIX(); ok("стерео слева", L, 1000, 1); ok("стерео справа", R, -3000, 1);
  O(ds_, IDirectSound8_DuplicateSoundBuffer, b, out_); e = R32(out_); B(b, Release); B(e, Play, 0, 0, 1); MIX(); ok("копия жива после оригинала", R, -3000, 1); B(e, Release);
  b = flat(0x10, 10000, SND_RATE); u32 q = iface(b, 0x279AFA86), pr = mk(1, 0, 0, 0, 0), li = iface(pr, 0x279AFA84); B(b, Play, 0, 0, 1);
#define P3(x, y, z) O(q, IDirectSound3DBuffer_SetPosition, fb(x), fb(y), fb(z), 0), MIX(), MIX()
  P3(0, 0, 10); ok("3D: спереди в 10 раз дальше", L, 1000, 1); ok("3D: спереди, справа", R, 1000, 1); P3(10, 0, 0); ok("3D: справа, левое ухо", L, 0, 1); ok("3D: справа, правое ухо", R, 1000, 1); P3(-10, 0, 0); ok("3D: слева, левое ухо", L, 1000, 1); ok("3D: слева, правое ухо", R, 0, 1);
  O(li, IDirectSound3DListener_SetOrientation, 0, 0, fb(-1), 0, fb(1), 0, 0); MIX(); MIX(); ok("3D: слушатель обернулся", R, 1000, 1); O(li, IDirectSound3DListener_SetPosition, fb(-5), 0, 0, 0); MIX(); MIX(); ok("3D: слушатель подошёл", R, 2000, 1); O(li, IDirectSound3DListener_SetPosition, 0, 0, 0, 0);
  P3(0, 0, .5f); ok("3D: ближе минимума", L, 10000, 1); O(q, IDirectSound3DBuffer_SetMaxDistance, fb(20), 0); P3(0, 0, 500); ok("3D: дальше максимума", L, 500, 1); O(q, IDirectSound3DBuffer_SetMode, 2, 0); MIX(); MIX(); ok("3D выключен", L, 10000, 1); O(q, IDirectSound3DBuffer_SetMode, 0, 0);
  P3(0, 0, 10); O(q, IDirectSound3DBuffer_SetVelocity, 0, 0, fb(-34.3f), 0); B(b, SetCurrentPosition, 0); MIX(); ok("3D: приближается, сдвиг частоты 1/0.9", posn(b) / 2, SND_N / .9, 1); O(q, IDirectSound3DBuffer_Release); O(li, IDirectSound3DListener_Release); B(b, Release); B(pr, Release);
  ok("утечки памяти, байт", (double)mem_used - used, 0, 0);
  b = mk(0x100, 4000, SND_RATE, 1, 16); u32 n = iface(b, 0xB0210783), t = galloc0(24), ev[3]; const u32 at[3] = {0, 1000, ~0u}; for (int i = 0; i < 3; i++) { ev[i] = rt_call(c_, rt_host("CreateEventA"), 4, 0, 0, 0, 0); R32(t + 8 * i) = at[i]; R32(t + 8 * i + 4) = ev[i]; } O(n, IDirectSoundNotify_SetNotificationPositions, 3, t);
#define EV(i) (snd_tick(), rt_call(c_, rt_host("WaitForSingleObject"), 2, ev[i], 0) == 0)
  B(b, Play, 0, 0, 1); MIX(); ok("отметка 0 сработала", EV(0), 1, 0); ok("отметка 1000 ещё нет", EV(1), 0, 0); MIX(); ok("отметка 1000 сработала", EV(1), 1, 0); for (int i = 0; i < 4; i++) MIX(); ok("отметка 0 до конца круга молчит", EV(0), 0, 0); MIX(); ok("отметка 0 на втором круге", EV(0), 1, 0); B(b, Stop); ok("отметка остановки", EV(2), 1, 0); B(b, Release);
  // живой вывод: позиция должна идти со скоростью часов
  { u32 hz = 2560 * 2; b = mk(0x100, 2 * hz, SND_RATE, 1, 16); a = data(b); B(b, Play, 0, 0, 1); int v = 1000, in = 0;      // игра подаёт половины, один раз опаздывает
#define FILL(h) { for (u32 i = 0; i < 2560; i++) *(s16*)(M + a + (h) * hz + 2 * i) = v; B(b, Lock, (h) * hz, hz, out_, out_ + 4, out_ + 8, out_ + 12, 0); B(b, Unlock, a + (h) * hz, hz, 0, 0); }
    FILL(0) FILL(1) B(b, GetCurrentPosition, out_, out_ + 4); ok("место записи не дальше звучащего", R32(out_ + 4) - R32(out_), 0, 0);
    for (int n = 0; n < 60; n++) { MIX(); int h = posn(b) >= hz; if (h != in) { in = h; v += 1000; FILL(!h) } } for (int n = 0; n < 40; n++) { MIX(); in = posn(b) >= hz; }
    MIX(); ok("опоздание: тишина, а не повтор", L, 0, 0); u32 p2 = posn(b); MIX(); ok("опоздание: место стоит", posn(b), p2, 0); v = 7777; FILL(!in) for (int n = 0; n < 4; n++) MIX(); ok("данные пришли: звук пошёл дальше", L, 7777, 1); B(b, Release); }
  b = mk(0, 4 * SND_RATE, SND_RATE, 1, 16); int live = plat_audio_start(); LOG("вывод звука: %s", live ? "есть" : "нет, идёт по часам"); B(b, Play, 0, 0, 1); gil_give(); plat_sleep(200); gil_take(); u32 p0 = posn(b); u64 t0 = plat_us(); gil_give(); plat_sleep(1500); gil_take(); double sp = (posn(b) - p0) / 2.0 / ((plat_us() - t0) / 1e6); ok("скорость вывода, отсчётов в секунду", sp, SND_RATE, SND_RATE * .02); B(b, Release);
  char path[300]; snprintf(path, sizeof path, "%s", rt_root); char* sl = strrchr(path, '/'); if (sl) strcpy(sl, "/music.raw"); music(path);
  LOG("звук: проверок %d, ошибок %d", all_, bad_); gil_give(); }
