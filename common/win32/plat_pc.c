// Платформа для отладки: ПК, без окна. gamedata/... – папка игры, журнал в консоль.
#include "rt.h"
#include "snd.h"
#include "mods.h"
#include <stdarg.h>
#define WIN32_LEAN_AND_MEAN
#undef M
#define M M_
#undef S
#include <windows.h>
#include <mmsystem.h>
static SRWLOCK gil_ = SRWLOCK_INIT, lg_ = SRWLOCK_INIT; static CONDITION_VARIABLE cv_ = CONDITION_VARIABLE_INIT; static LARGE_INTEGER f_, t0_; static u32 limit_; static FILE* keys_;
void plat_log(const char* f, ...) { va_list a; va_start(a, f); AcquireSRWLockExclusive(&lg_); printf("%7.3f ", plat_us() / 1e6); vprintf(f, a); putchar('\n'); fflush(stdout); ReleaseSRWLockExclusive(&lg_); va_end(a); }
u64 plat_us(void) { LARGE_INTEGER n; QueryPerformanceCounter(&n); return (u64)((n.QuadPart - t0_.QuadPart) * 1000000 / f_.QuadPart); }
void* plat_guest(u32 n) { return calloc(1, n); }
void plat_sleep(u32 ms) { Sleep(ms); }
extern Ctx* rt_ctx;
void plat_pump(void) { if (limit_ && plat_us() > limit_ * 1000000ull) { plat_log("время вышло"); rt_trace(rt_ctx); if (getenv("XXL_RAM")) { FILE* f = fopen(getenv("XXL_RAM"), "wb"); if (f) { fwrite(g_mem + 0x400000, 1, 100 << 20, f); fclose(f); } }      // слепок памяти игры с адреса 400000 для разбора
    plat_exit(0); } }
void gil_take(void) { AcquireSRWLockExclusive(&gil_); }
void gil_give(void) { ReleaseSRWLockExclusive(&gil_); }
int gil_wait(u32 ms) { return SleepConditionVariableSRW(&cv_, &gil_, ms, 0); }
void gil_wake(void) { WakeAllConditionVariable(&cv_); }
typedef struct { void (*fn)(void*); void* a; } T;
static DWORD WINAPI tb(void* p) { T t = *(T*)p; free(p); t.fn(t.a); return 0; }
void plat_thread(void (*fn)(void*), void* a) { T* t = malloc(sizeof *t); t->fn = fn; t->a = a; CreateThread(0, 16 << 20, tb, t, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); }
void plat_exit(int c) { fflush(stdout); TerminateProcess(GetCurrentProcess(), c); for (;;); }
// сценарий клавиш: строки "секунды код_DIK нажато" (1000..1011 – кнопки геймпада, 1020..1023 – левый стик, 1030..1033 – правый при XXL_PAD=1)
static struct { double t; int k, on; } ks_[512]; static int kn_;
int plat_pad(Pad* p) {
  extern int pad_play(void); if (!getenv("XXL_PAD")) return 0; pad_play();
  double t = plat_us() / 1e6; u32 b = 0; int ax[8] = {0};
  for (int i = 0; i < kn_ && ks_[i].t <= t; i++) {
    int k = ks_[i].k;
    if (k >= 1000 && k < 1012) { if (ks_[i].on) b |= 1u << (k - 1000); else b &= ~(1u << (k - 1000)); }
    else if (k >= 1020 && k < 1024) ax[k - 1020] = ks_[i].on;
    else if (k >= 1030 && k < 1034) ax[4 + k - 1030] = ks_[i].on;
  }
  p->b = b; p->y = (ax[1] - ax[0]) * 1000; p->x = (ax[3] - ax[2]) * 1000; p->ry = (ax[5] - ax[4]) * 1000; p->rx = (ax[7] - ax[6]) * 1000; p->pov = -1; return 1; }
void pad_test(void); void mods_test(void);
void plat_keys(u8* d) { double t = plat_us() / 1e6; for (int i = 0; i < kn_ && ks_[i].t <= t; i++) if (ks_[i].k < 256) d[ks_[i].k & 255] = ks_[i].on ? 0x80 : 0; }
static SRWLOCK sl_ = SRWLOCK_INIT;
void plat_snd_lock(void) { AcquireSRWLockExclusive(&sl_); }
void plat_snd_unlock(void) { ReleaseSRWLockExclusive(&sl_); }
static void audio(void* p) { static s16 o[2 * SND_N]; u64 n = 0, t = plat_us(); for (;;) { Sleep(5); if (limit_ && plat_us() > (limit_ + 2) * 1000000ull) { plat_log("зависло"); rt_trace(rt_ctx); plat_exit(5); } while (n * SND_N * 1000000 / SND_RATE < plat_us() - t) { snd_mix(o); n++; } } }
static DWORD WINAPI tick(void* p);
int plat_audio_start(void) { plat_thread(audio, 0); CreateThread(0, 0, tick, 0, 0, 0); return 0; }
static DWORD WINAPI tick(void* p) { for (;;) { Sleep(5); gil_take(); if (g_mem) snd_tick(); gil_give(); } }
static LONG WINAPI crash(EXCEPTION_POINTERS* e) {
  EXCEPTION_RECORD* r = e->ExceptionRecord; if (r->ExceptionCode != 0xC0000005 && r->ExceptionCode < 0xC0000000) return EXCEPTION_CONTINUE_SEARCH;
  plat_log("СБОЙ %lx: %s адрес игры %llx, код %llx", r->ExceptionCode, r->ExceptionInformation[0] ? "запись" : "чтение", (unsigned long long)(r->ExceptionInformation[1] - (u64)g_mem), (unsigned long long)((u64)r->ExceptionAddress - (u64)GetModuleHandle(0)));
  void* bt[24]; int n = CaptureStackBackTrace(0, 24, bt, 0); char b[600]; int k = 0; for (int i = 0; i < n; i++) k += snprintf(b + k, sizeof b - k, " %llx", (unsigned long long)((u64)bt[i] - (u64)GetModuleHandle(0))); plat_log("вызовы (адреса exe):%s", b); rt_trace(rt_ctx); plat_exit(4); }
typedef struct { const char* game; u32 entry, mb; } Args;
static DWORD WINAPI mainth(void* p) { Args* a = p; rt_init(a->mb << 20); rt_load(a->game); if (getenv("XXL_TEST")) { if (!strcmp(getenv("XXL_TEST"), "input")) pad_test(); else if (!strcmp(getenv("XXL_TEST"), "mods")) mods_test(); else snd_test(); plat_exit(0); } plat_audio_start(); rt_main(a->entry); rt_exit(0); }
int main(int n, char** v) {                              // exe ФАЙЛ_ИГРЫ ПАПКА_ИГРЫ ПАПКА_СОХРАНЕНИЙ вход(hex) секунд [подробность] [клавиши.txt]
  SetConsoleOutputCP(65001); QueryPerformanceFrequency(&f_); QueryPerformanceCounter(&t0_); timeBeginPeriod(1);
  if (n < 6) { puts("exe ФАЙЛ ПАПКА СОХР вход секунд [подробность] [клавиши]"); return 1; }
  static Args a; a.game = v[1]; snprintf(rt_root, 256, "%s", v[2]); snprintf(rt_save, 256, "%s", v[3]); CreateDirectoryA(v[3], 0); snprintf(rt_mods, 256, "%s/../mods", v[3]); mods_load(); if (getenv("XXL_DLC") && !mods_campaign(getenv("XXL_DLC"))) plat_log("кампания %s не найдена или закрыта", getenv("XXL_DLC")); mods_save(); a.entry = strtoul(v[4], 0, 16); limit_ = atoi(v[5]); if (n > 6) rt_verbose = atoi(v[6]); a.mb = 160;
  if (n > 7 && (keys_ = fopen(v[7], "r"))) while (kn_ < 512 && fscanf(keys_, "%lf %i %d", &ks_[kn_].t, &ks_[kn_].k, &ks_[kn_].on) == 3) kn_++;
  AddVectoredExceptionHandler(1, crash);
  HANDLE h = CreateThread(0, 256 << 20, mainth, &a, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); WaitForSingleObject(h, INFINITE); return 0; }
