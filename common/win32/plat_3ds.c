// Платформа New 3DS: время, потоки, журнал на SD и на нижнем экране, разбор сбоев.
#include <3ds.h>
#include "rt.h"
#include "snd.h"
#include "mods.h"
#include "entry.h"
#include "gfx.h"
#include "port_updater.h"
#include <stdarg.h>
#include <sys/stat.h>
#include <unistd.h>
#include <malloc.h>
#include <math.h>
#ifndef GUEST_MB
#ifdef KAL_XXL2
#define GUEST_MB 66                                        // на самом тяжёлом уровне оставалось 12 МБ памяти видеочипа, 6 из них отданы игре
#endif
#endif
#ifndef GUEST_MB
#define GUEST_MB 60
#endif
#define DIR GAME_DIR                                      // своя папка у каждой игры, задаёт n3ds.py
u32 __stacksize__ = 1 << 20; extern u32 __ctru_heap, __ctru_heap_size, __ctru_linear_heap, __ctru_linear_heap_size; extern char *fake_heap_start, *fake_heap_end;
void __system_allocateHeaps(void) {                       // вместо деления libctru: обычной куче 8 МБ, остальное – linear под память игры, текстуры и буферы кадра. Linear нужен одним куском: не дали целиком – просим меньше, разница уходит в обычную кучу
  Handle h; s64 top = 0, now = 0; ResourceLimitType t = RESLIMIT_COMMIT; svcGetResourceLimit(&h, CUR_PROCESS_HANDLE); svcGetResourceLimitLimitValues(&top, h, &t, 1); svcGetResourceLimitCurrentValues(&now, h, &t, 1); svcCloseHandle(h);
  u32 all = (u32)(top - now) & ~0xFFFu, lin = all - (8 << 20); const MemPerm rw = MEMPERM_READ | MEMPERM_WRITE; while (R_FAILED(svcControlMemory(&__ctru_linear_heap, 0, 0, lin, MEMOP_ALLOC_LINEAR, rw))) { if (lin < 70 << 20) svcBreak(USERBREAK_PANIC); lin -= 2 << 20; }
  u32 n = all - lin; if (R_FAILED(svcControlMemory(&__ctru_heap, OS_HEAP_AREA_BEGIN, 0, n, MEMOP_ALLOC, rw))) svcBreak(USERBREAK_PANIC);
  mappableInit(OS_MAP_AREA_BEGIN, OS_MAP_AREA_END); __ctru_linear_heap_size = lin; __ctru_heap_size = n; fake_heap_start = (char*)__ctru_heap; fake_heap_end = fake_heap_start + n; }
static LightLock gil_, lg_, sl_; static CondVar cv_; static u64 t0_; static FILE* log_; static u32 limit_; extern Ctx* rt_ctx;
volatile int plat_at; static u32 snap_; static u64 snapt_;                      // проверка: снимать верхний экран каждые snap_ секунд
static int con_, play_; static char ring_[10][200]; static int rn_; static volatile int stop_, once_; static u64 stopt_;      // con_ – журнал на нижнем экране, иначе там меню; stop_ – игра стоит, пока открыто меню
extern int ui_auto; extern u32 ui_keys; extern int ui_cst, ui_cam; int ui_touch(int held, int x, int y); void ui_wake(void); void ui_shot(const char* n); void ui_idle(void); void ui_info(void); int ui_load(void); void ui_loads(void); extern int gfx_hold; void ui_menu(void); void ui_pick(void); void ui_test(void); int plat_film(const char* path); extern int film_auto; void film_snap(const char* n); void ui_lines(const char* title, char (*l)[200], int n, int first, const char* foot); void mods_test(void);
u64 plat_us(void) { if (stop_) return stopt_; return (svcGetSystemTick() - t0_) * 1000 / (SYSCLOCK_ARM11 / 1000); }
// Сон и меню HOME: часы игры стоят, иначе после возврата она получит один шаг во весь простой. Начало сообщает aptHook, конец – возврат из aptMainLoop. Везде вместо aptMainLoop звать plat_alive
void plat_log(const char* f, ...); u64 plat_nap; static u64 nap0_; static int nap_, napt_;    // plat_nap – сколько тиков простояли всего, napt_ – проверка: столько мс «сна» на следующем вызове
static void nap_hook(APT_HookType t, void* p) { if ((t == APTHOOK_ONSUSPEND || t == APTHOOK_ONSLEEP) && !nap_) { stopt_ = plat_us(); nap0_ = svcGetSystemTick(); nap_ = stop_ ? 2 : 1; stop_ = 1; } }      // 2 – часы уже стояли (открыто меню порта), их пустит тот, кто остановил
int plat_alive(void) {
  static aptHookCookie ck; static int once; if (!once) { once = 1; aptHook(&ck, nap_hook, 0); }
  if (napt_) { nap_hook(APTHOOK_ONSUSPEND, 0); svcSleepThread(napt_ * 1000000ll); nap_hook(APTHOOK_ONSLEEP, 0); napt_ = 0; }
  int r = aptMainLoop(); if (nap_) { u64 d = svcGetSystemTick() - nap0_; plat_nap += d; if (nap_ == 1) { t0_ += d; stop_ = 0; } nap_ = 0; plat_log("сон или HOME: часы игры стояли %lu мс", (unsigned long)(d / (SYSCLOCK_ARM11 / 1000))); } return r; }
void plat_log(const char* f, ...) {
  va_list a; char b[1100]; int n = snprintf(b, sizeof b, "%7.3f ", (double)plat_us() / 1e6); va_start(a, f); vsnprintf(b + n, sizeof b - n, f, a); va_end(a);
  LightLock_Lock(&lg_); if (log_) { fputs(b, log_); fputc('\n', log_); fflush(log_); } if (con_) puts(b); snprintf(ring_[rn_++ % 10], 200, "%s", b); LightLock_Unlock(&lg_); }
#define NUL 0x4000u
static u32* nul_;                                                               // «нулевая страница» игры: чтение через пустой указатель даёт нули, а не падение консоли. В сборке с WALK её нет: там такие чтения ловит эмулятор
void* plat_guest(u32 n) {                                                       // игра видит память с адреса 4 МБ, поэтому её адрес 0 – ровно на 4 МБ раньше блока; промежуток возвращаем под текстуры
#ifndef WALK
  u8* z = linearMemAlign(NUL, 4096); void* g = linearMemAlign((4 << 20) - NUL, 4096); u8* q = linearMemAlign(n, 4096); if (g) linearFree(g);
  if (z && q && q - z == 4 << 20) { memset(z, 0, NUL); memset(q, 0, n); nul_ = (u32*)z; return q; } plat_log("нулевая страница не вышла: %p %p", z, q); if (q) linearFree(q); if (z) linearFree(z);
#endif
  void* p = linearMemAlign(n, 4096); if (p) memset(p, 0, n); return p; }
void plat_null(void) { static int said; if (nul_) for (u32 i = 0; i < NUL / 4; i++) if (nul_[i]) { if (said < 20) { said++; plat_log("запись через пустой указатель: +%lx = %lx", (unsigned long)(i * 4), (unsigned long)nul_[i]); } nul_[i] = 0; } }
void k_pack(const char* list); void d3d_test(const char* scene); void pad_test(void);
// svcSleepThread(0) на консоли уступает только потокам того же ранга, а Azahar пускает любой. Поэтому «уступить» – это очень короткий сон.
// В проверках (limit_) главный поток не уступает совсем: если порядок потоков сломать, музыка и ролики встанут и в эмуляторе
void plat_sleep(u32 ms) { if (!ms && limit_ && !threadGetCurrent()) return; svcSleepThread(ms ? ms * 1000000ll : 1000); }
static void pump(void);
void plat_pump(void) { static u32 k; if (!(++k & 31)) plat_null(); int a = plat_at; plat_at = 3; pump(); plat_at = a; }
static void pump(void) {
  wide_hook();
#ifdef AUTO_NAP
  { static u32 nx = AUTO_NAP; u32 ms = plat_us() / 1000; if (ms > nx) { nx = ms + AUTO_NAP; napt_ = 4000; } }      // проверка: «сон» на 4 с каждые AUTO_NAP мс игры
#endif
  u64 nb = plat_us(); int nt = napt_;
  if (!plat_alive()) plat_exit(0);
  if (nt) plat_log("проверка сна: консоль спала %d мс, для игры прошло %lu мс", nt, (unsigned long)((plat_us() - nb) / 1000));
  hidScanInput(); if ((hidKeysHeld() & (KEY_START | KEY_SELECT)) == (KEY_START | KEY_SELECT)) plat_exit(0);
  touchPosition tp; hidTouchRead(&tp); int go = !con_ && ui_touch(!!(hidKeysHeld() & KEY_TOUCH), tp.px, tp.py);
  static int load_; if (gfx_hold) load_ = 1; else if (load_) { load_ = 0; plat_log("картинка загрузки убрана: игра рисует сама"); if (!con_) ui_idle(); }
  if (snap_ && plat_us() > snapt_) { char n[24]; static int k; snprintf(n, sizeof n, "snap_%02d", k); film_snap(n); snprintf(n, sizeof n, "info_%02d", k++); if (!con_) ui_shot(n); snapt_ = plat_us() + snap_ * 1000000ull; }
  if (dlc_noted) { dlc_noted = 0; if (!con_) ui_idle(); } if (!con_) ui_info();
  if (go || !con_ && ui_auto) { u64 a = svcGetSystemTick(); stopt_ = plat_us(); stop_ = 1; ui_menu(); ui_idle(); t0_ += svcGetSystemTick() - a; stop_ = 0; }
  if (limit_ && plat_us() > limit_ * 1000000ull) { plat_log("время вышло"); rt_trace(rt_ctx); plat_exit(0); } }
// ролик дополнения внутри игры: часы и звук игры стоят, как при открытом меню
#ifdef AUTO_A
#define FILM_TEST -1                                      // проверка управления: ролик пропустить
#else
#define FILM_TEST 4
#endif
static int film_in(int n) { char nm[32], p[400]; snprintf(nm, sizeof nm, "film/%02d.film", n); if (!mods_path(p, sizeof p, mods_camp, nm)) snprintf(p, sizeof p, "%s/%s/%s", rt_mods, mods_camp, nm); u64 a = svcGetSystemTick(); stopt_ = plat_us(); stop_ = 1; if (limit_) film_auto = FILM_TEST; int r = plat_film(p); if (!con_) ui_idle(); t0_ += svcGetSystemTick() - a; stop_ = 0; return r; }
#ifdef NOT_XXL1
#ifndef VID_SEC
#define VID_SEC 3                                         // в проверках каждый ролик идёт столько секунд, 0 – до конца
#endif
int plat_video(const char* path, int track); extern int vid_auto; extern int (*vid_show)(const char*, int);
static int video_in(const char* p, int track) { u64 a = svcGetSystemTick(); stopt_ = plat_us(); stop_ = 1; if (limit_) vid_auto = VID_SEC; int r = plat_video(p, track); if (!con_) ui_idle(); t0_ += svcGetSystemTick() - a; stop_ = 0; return r; }
#endif
// Потоки игры (музыка читается ими) стоят в очереди раньше главного: он отдаёт замок раз в кадр, и ждущий должен успеть его взять. Долгое ожидание пишется в журнал
static u32 gmax_ = 60;
void gil_take(void) { if (!LightLock_TryLock(&gil_)) return; u64 t = svcGetSystemTick(); LightLock_Lock(&gil_); u32 ms = (u32)((svcGetSystemTick() - t) / (SYSCLOCK_ARM11 / 1000)); if (ms > gmax_ && threadGetCurrent() != 0) { gmax_ = ms * 3 / 2; plat_log("поток игры ждал очереди %lu мс", (unsigned long)ms); } }
void gil_give(void) { LightLock_Unlock(&gil_); }
int gil_wait(u32 ms) { if (ms == ~0u) { CondVar_Wait(&cv_, &gil_); return 1; } return !CondVar_WaitTimeout(&cv_, &gil_, ms * 1000000ll); }
void gil_wake(void) { CondVar_Broadcast(&cv_); }
// ---- сторож: кадр не меняется 20 секунд – пишет в журнал, чем занят главный поток, что делает видеочип и не было ли сбоя. Игру не трогает: долгая загрузка тоже сюда попадёт
// plat_at – главный поток: 0 – код игры, 1 – ждёт видеочип, 2 – отдаёт кадр, 3 – кнопки и система
static volatile u32 exc_[5]; static u8 est_[32 << 10] __attribute__((aligned(8)));      // сбой: вид + 1, адрес кода, откуда вызван, адрес данных, повторный сбой в обработчике
static void crash(ERRF_ExceptionInfo* e, CpuRegisters* r);
static void watch(void* p) {
  static const char* W[] = {"код игры", "ждёт видеочип", "отдаёт кадр", "кнопки и система"}; u32 f = ~0u, n = 0, said = 0, ex = 0;
  for (;;) {
    svcSleepThread(1000000000); { static int syn; FILE* l = log_; if (l && !once_ && syn != rn_) { syn = rn_; fsync(fileno(l)); } }      // libctru пишет без сброса: если консоль выключить кнопкой, хвост журнала пропадёт
    if (exc_[0] && !ex++) { svcSleepThread(2000000000); plat_log("сторож: сбой вида %lu, код %lx, вызван из %lx, адрес %lx, повторных %lu", exc_[0] - 1, exc_[1], exc_[2], exc_[3], exc_[4]); }
    if (n >= 20) { hidScanInput(); if ((hidKeysHeld() & (KEY_START | KEY_SELECT)) == (KEY_START | KEY_SELECT)) { plat_log("игра висит, выход по START+SELECT"); plat_exit(6); } }
    if (stop_ || d3.frame != f) { f = d3.frame; n = said = 0; continue; } if (++n % 15 && !(n == 5 && (plat_at == 1 || plat_at == 2)) || said++ > 5) continue;
    u32 a[4] = {0}, b[4] = {0}, s = 0, t = 0, c[5] = {0}; GSPGPU_ReadHWRegs(0x400010, a, 16); GSPGPU_ReadHWRegs(0x400020, b, 16); GSPGPU_ReadHWRegs(0x400034, &s, 4); GSPGPU_ReadHWRegs(0x400C18, &t, 4); GSPGPU_ReadHWRegs(0x4018E0, c, 20);
    plat_log("сторож: кадр %lu стоит %lu с, главный поток: %s; видеочип %08lx, заливка %lx %lx, перенос %lx, команды: размер %lx адрес %lx идут %lx", f, n, W[plat_at & 3], s, a[3], b[3], t, c[0], c[2], c[4]); if (!plat_at) { void k_threads(void); rt_trace(rt_ctx); k_threads(); }
    if (log_) fsync(fileno(log_));
    if (plat_at == 1 && n >= 10) ui_lines("Видеочип остановился", ring_, rn_ < 10 ? rn_ : 10, rn_ < 10 ? 0 : rn_ % 10, "START+SELECT – выход"); } }
typedef struct { void (*fn)(void*); void* a; } Tr;
static void tramp(void* p) { Tr t = *(Tr*)p; free(p); threadOnException(crash, est_ + sizeof est_, WRITE_DATA_TO_HANDLER_STACK); t.fn(t.a); }      // сбой в любом потоке попадает в журнал
void plat_thread(void (*fn)(void*), void* a) { Tr* t = malloc(sizeof *t); if (t) *t = (Tr){fn, a}; if (!t || !threadCreate(tramp, t, 256 << 10, 0x2F, -2, true)) { plat_log("нет памяти под поток"); plat_exit(1); } }
// Выход: звук, экран, система – каждый отпускается явно. aptExit только готовит закрытие, само «я закрылся» меню HOME получает из __system_retAddr (его зовёт обычный выход libctru).
// Без этого вызова окно «Закрытие программы» висит. Обычный exit() не подходит: он освобождает память, пока потоки игры ещё работают
extern void (*__system_retAddr)(void); static int snd_on_;
static void gone(void) { void (*f)(void) = __system_retAddr; __system_retAddr = 0; if (f) f(); svcExitProcess(); for (;;); }
static void late(void* p) { svcSleepThread(4000000000ll); plat_log("выход: не дождались, закрываемся"); gone(); }
static void bye(void) {
  threadCreate(late, 0, 8 << 10, 0x19, -2, true); if (snd_on_) { snd_on_ = 0; ndspExit(); plat_log("выход: звук отпущен"); }
  gfxExit(); plat_log("выход: экран отпущен"); aptExit(); plat_log("выход: система предупреждена"); LightLock_Lock(&lg_); if (log_) { fclose(log_); log_ = 0; } LightLock_Unlock(&lg_); gone(); }
void plat_exit(int c) {
  if (once_) for (;;) svcSleepThread(1000000000ll); once_ = 1;
  ui_wake(); if ((!limit_ || play_) && !aptShouldClose()) { ui_lines("Игра остановилась", ring_, rn_ < 10 ? rn_ : 10, rn_ < 10 ? 0 : rn_ % 10, "START – выход"); if (play_) ui_shot("ui_end"); }
#ifdef REC
  if (snd_cap) { FILE* f = fopen(DIR "/rec.raw", "wb"); fwrite(snd_cap, 4, snd_capn, f); fclose(f); }
#endif
  if (!limit_) { while (plat_alive()) { hidScanInput(); if (hidKeysDown() & KEY_START) break; gspWaitForVBlank(); } }
  plat_log("done"); bye(); }
// Управление: консоль видна игре как геймпад. Соответствие кнопок – в keys.txt рядом с портом, строки "ИМЯ НОМЕР":
// номер 0..11 – кнопка геймпада, -1 – ничего, k28 – клавиша клавиатуры с кодом DirectInput 28. Что значит номер, задаёт таблица в GAME.KWN: 0 – прыжок, а в меню «подтвердить», 1 – удар, 2 и 3 – действия, 3 в меню «отменить».
// Поэтому раскладок две, как принято на Nintendo: на уровне B – прыжок, A – удар (таблица K_, её меняет keys.txt), в меню A – подтвердить, B – отменить (menu_). Меняешь K_ – меняй PB_ в mods.h.
enum { C0 = BIT(12), C1 = BIT(13), C2 = BIT(18), C3 = BIT(19) };
#define T1 BIT(22)                                        // эти биты консоль не занимает
#define T2 BIT(23)
s16 cst_test[3];                                          // проверка подставляет сюда второй джойстик
static circlePosition cst(void) { circlePosition r = {0, 0}; if (cst_test[2]) { r.dx = cst_test[0]; r.dy = cst_test[1]; } else irrstCstickRead(&r); return r; }
u32 held_test;                                             // проверка: будто нажаты эти кнопки
#ifdef PAD_SEQ
// проба: /3ds/ИГРА/seq.txt – с какой секунды и какие кнопки по порядку: A B X Y L R S(START) s(SELECT) u d l r, точка – подождать; между шагами 1,5 с, перед каждым следующим снимок step_NN
static int go_test; static u32 seq(void) { static char q[400]; static int n = -1, k = -1; static u32 from; u32 ms = plat_us() / 1000; if (n < 0) { n = 0; FILE* f = fopen(DIR "/seq.txt", "r"); if (f) { char t[400]; if (fscanf(f, "%lu", &from) == 1) while (n < 399 && fscanf(f, "%1s", t) == 1) q[n++] = *t; fclose(f); } }
  if (!n || ms < from * 1000) return 0; u32 i = (ms - from * 1000) / 1500, t = (ms - from * 1000) % 1500; static int lo; int all = i, round = 0; if (q[n - 1] == '*') { if (!lo) for (int j = 0; j < n; j++) if (q[j] == '|') lo = j + 1; if ((int)i >= n - 1) { i = lo + (i - lo) % (n - 1 - lo); round = 1; } }      // «начало|круг*» – повторять круг до конца прогона
  if (all != k && all <= (round ? all : n)) { k = all; if (!round || k % 10 == 0) { char nm[24]; snprintf(nm, sizeof nm, "step_%02d", k); film_snap(nm); } } { const char* w = i < (u32)n && t < 1200 ? strchr("><^v", q[i]) : 0; static const s16 W[4][2] = {{140, 0}, {-140, 0}, {0, 140}, {0, -140}}; cst_test[2] = !!w; if (w) { int j = *w == '>' ? 0 : *w == '<' ? 1 : *w == '^' ? 2 : 3; cst_test[0] = W[j][0]; cst_test[1] = W[j][1]; } }      // > < ^ v – второй джойстик
  { extern int kal_play; if (round && !kal_play) { go_test = 0; return t < 150 ? KEY_A : 0; } }      // в круге в меню только A: на B и стрелках робот однажды дошёл до «выйти из игры»
  { static u32 dn; if (i < (u32)n && q[i] == 'D' && dn <= i) { dn = i + 1; char p[80]; snprintf(p, sizeof p, DIR "/dump_%02lu.bin", i); FILE* f = fopen(p, "wb"); if (f) { extern u32 mem_total; fwrite(M + 0x650000, 1, mem_total - 0x60000, f); fclose(f); } plat_log("память записана: шаг %lu", i); } }      // D – снимок памяти игры для сравнения
  { static int hn = -1; if (!round && i < (u32)n && t > 350 && q[i] != '.' && hn != (int)i) { hn = i; char nm[24]; snprintf(nm, sizeof nm, "hit_%02lu%c", i, q[i]); film_snap(nm); } }      // снимок через 0,35 с после нажатия: виден прыжок или удар
  go_test = i < (u32)n && strchr("FfGH12346789", q[i]) ? q[i] : 0; if (go_test && go_test <= '9') return t > 200 && t < 330 || t > 650 && t < 780 ? KEY_B : 0; if (go_test) return go_test == 'F' ? 0 : go_test == 'H' ? (t % 400 < 120 ? KEY_A : 0) : t % 500 < 120 ? KEY_A : 0;      // F – вперёд, f – вперёд и бить, G – назад и бить, H – бить на месте, цифры – идти в сторону, как на цифровой клавиатуре, с двойным прыжком
  if (i >= n || t > 150) return 0;
  static const char K[] = "ABXYLRSsudlrZz"; static const u32 V[] = {KEY_A, KEY_B, KEY_X, KEY_Y, KEY_L, KEY_R, KEY_START, KEY_SELECT, KEY_DUP, KEY_DDOWN, KEY_DLEFT, KEY_DRIGHT, KEY_ZR, KEY_ZL}; 
#ifdef KAL_SAVE
  { extern int save_ask; if (q[i] == 'M') save_ask = 1; }      // M – попросить сохранение, как карта на уровне XXL 2
#endif
  const char* c = strchr(K, q[i]); return c ? V[c - K] : 0; }
#endif
static u32 held(void) { static const u32 B[6] = {T1, T2, C0, C1, C2, C3}; u32 h = hidKeysHeld() & ~(T1 | T2 | C0 | C1 | C2 | C3) | held_test;
#ifdef PAD_SEQ
  h |= seq();
#endif
#ifdef AUTO_A
#ifndef AUTO_STEP
#define AUTO_STEP 0
#endif
#ifndef AUTO_DIR
#define AUTO_DIR AUTO_GO
#endif
#ifndef AUTO_FROM
#define AUTO_FROM (AUTO_STEP ? 9000 : 7000)      // с какой миллисекунды жать A
#endif
#define AUTO_PER (AUTO_STEP && ms < AUTO_DIR ? 4800 : 1600)      // AUTO_STEP: стрелка, потом A – по разу за 4,8 с, иначе меню языков листается без конца
  { u32 ms = plat_us() / 1000; if (ms > (AUTO_FROM) && ms < AUTO_A && (AUTO_STEP ? ms % AUTO_PER / 250 == 3 : ms / 150 % 4 == 0)) h |= KEY_A; if (pad_play() && ms % 4000 < 300) h |= KEY_B; }      // проверка: сама жмёт A в выборе языка и B на уровне
#endif
  for (int i = 0; i < 6; i++) if (ui_keys >> i & 1) h |= B[i];
  if (ui_cst) { circlePosition r = cst(); int x = abs(r.dx), y = abs(r.dy); if (x > 45 && x * 5 > y * 2) h |= r.dx < 0 ? C0 : C1; if (y > 45 && y * 5 > x * 2) h |= r.dy > 0 ? C2 : C3; } return h; }      // наискосок – две клавиши сразу
static struct { const char* n; u32 k; int to; } K_[] = {{"A", KEY_A, 1}, {"B", KEY_B, 0}, {"Y", KEY_Y, 2}, {"X", KEY_X, 3}, {"ZL", KEY_ZL, 4}, {"ZR", KEY_ZR, 5}, {"L", KEY_L, 6}, {"R", KEY_R, 7}, {"SELECT", KEY_SELECT, 8}, {"START", KEY_START, 9}, {"T1", T1, 10}, {"T2", T2, 11}, {"CAML", C0, 1042}, {"CAMR", C1, 1054}, {"CAMU", C2, 1029}, {"CAMD", C3, 1157}};      // нижний экран: две кнопки и камера – Shift и Ctrl, как в настройках игры
#define NK (sizeof K_ / sizeof *K_)
static int cswap_, dead_ = 20;                            // cswap: поменять оси правого стика; dead: мёртвая зона левого стика, из 156
static void keys_load(void) { FILE* f = fopen(DIR "/keys.txt", "r"); if (!f) return; char l[80], n[16], v[16]; while (fgets(l, sizeof l, f)) { if (sscanf(l, "%15s %15s", n, v) != 2 || *n == '#') continue; if (!strcmp(n, "CSWAP")) cswap_ = atoi(v); else if (!strcmp(n, "DEAD")) dead_ = atoi(v); for (u32 i = 0; i < NK; i++) if (!strcmp(n, K_[i].n)) K_[i].to = *v == 'k' ? 1000 + (atoi(v + 1) & 255) : atoi(v); } fclose(f); if (dead_ < 0 || dead_ > 100) dead_ = 20; }
static void stick(s32 x, s32 y, s32 dead, s32 top, s32* ox, s32* oy) {      // мёртвая зона кругом, дальше ровный рост
  float l = sqrtf((float)(x * x + y * y)); *ox = *oy = 0; if (l <= dead) return; float q = (l - dead) / (top - dead); if (q > 1) q = 1; *ox = (s32)(x / l * q * 1000); *oy = (s32)(-y / l * q * 1000); }
int cam_flip(void);                                       // kal2.c, cheats.c: какие оси камеры игра сейчас крутит наоборот, 1 – вбок, 2 – вверх и вниз
int pad_mode = -1;                                        // проверка подставляет 0 (меню) или 1 (уровень)
#ifdef KAL_OLYMPIC
#define BACK_ 2                                            // в «Олимпийских» «назад» на кнопке 2, в обеих XXL на 3 (проверено нажатием)
#else
#define BACK_ 3
#endif
static int menu_(u32 k, int to) { return k == KEY_A ? 0 : k == KEY_B ? BACK_ : k == KEY_Y ? 1 : k == KEY_X ? 5 - BACK_ : to; }
static u32 fresh(u32 h, int play) {                       // раскладка сменилась – нажатая кнопка молчит, пока не отпустят: закрыл паузу на B и не прыгнул
  static int was; static u32 mute; if (play != was) { was = play; mute = h & (KEY_A | KEY_B | KEY_X | KEY_Y); } mute &= h; return h & ~mute; }
int plat_pad(Pad* p) {
  circlePosition c, r = {0, 0}; hidCircleRead(&c); if (!ui_cst) r = cst(); u32 h = held();
#ifdef PAD_SEQ
  if (go_test && go_test != 'H') { int d = go_test <= '9' ? go_test - '1' : go_test == 'G' ? 1 : 7; c.dx = 150 * (d % 3 - 1); c.dy = 150 * (d / 3 - 1); }
#endif
  stick(c.dx, c.dy, dead_, 150, &p->x, &p->y); stick(r.dx, r.dy, 20, 140, &p->rx, &p->ry);
#ifdef AUTO_GO
  { u32 ms = plat_us() / 1000; if (ms > (AUTO_FROM) && ms < AUTO_DIR && ms % AUTO_PER < 250) p->y = 1000; if (ms > AUTO_GO) { static const s16 W[4][2] = {{0, -1000}, {700, -700}, {0, -1000}, {-700, -700}}; p->x = W[ms / 2000 & 3][0]; p->y = W[ms / 2000 & 3][1]; } }      // проверка: сама идёт вперёд
#endif
  if (!p->rx && (ui_keys & 12)) p->rx = (ui_keys & 8 ? 1000 : 0) - (ui_keys & 4 ? 1000 : 0);
  if (!p->ry && (ui_keys & 48)) p->ry = (ui_keys & 32 ? 1000 : 0) - (ui_keys & 16 ? 1000 : 0);
  if (cswap_) { s32 t = p->rx; p->rx = p->ry; p->ry = t; }
  { int f = ui_cam == 2 ? 0 : cam_flip() ^ (ui_cam == 1) * 2; if (f & 1) p->rx = -p->rx; if (f & 2) p->ry = -p->ry; }      // чтобы стик вправо – смотрим вправо, вверх – вверх; 2 – как в самой игре
  int up = !!(h & KEY_DUP), dn = !!(h & KEY_DDOWN), lf = !!(h & KEY_DLEFT), rt = !!(h & KEY_DRIGHT); static const s16 P[3][3] = {{31500, 0, 4500}, {27000, -1, 9000}, {22500, 18000, 13500}}; p->pov = P[1 + dn - up][1 + rt - lf];
  int play = pad_mode < 0 ? pad_play() : pad_mode; h = fresh(h, play); for (u32 i = 0; i < NK; i++) { int to = play ? K_[i].to : menu_(K_[i].k, K_[i].to); if (h & K_[i].k && to >= 0 && to < 12) p->b |= 1u << to; }
#ifdef PAD_PROBE
  { u32 ms = plat_us() / 1000; if (ms > PAD_PROBE) { u32 k = (ms - PAD_PROBE) / 3000, t = (ms - PAD_PROBE) % 3000; static u32 sn; if (k < 12) { p->b = t < 200 ? 1u << k : 0; if (t > 500 && sn == k * 2 || t > 1100 && sn == k * 2 + 1) { char n[20]; snprintf(n, sizeof n, "pad_%02d_%d", (int)k, (int)(sn & 1)); sn++; film_snap(n); } } } }      // проба: по очереди каждая кнопка игры
#endif
  return 1; }
void plat_keys(u8* d) { u32 h = held(); for (u32 i = 0; i < NK; i++) if (h & K_[i].k && K_[i].to >= 1000) d[K_[i].to - 1000] = 0x80; }
void plat_snd_lock(void) { LightLock_Lock(&sl_); }
void plat_snd_unlock(void) { LightLock_Unlock(&sl_); }
volatile u64 snd_time;                                    // время смешивания, такты: gfx_pica.c пишет его в журнал
static LightEvent se_; static void scb(void* p) { LightEvent_Signal(&se_); }
static void audio(void* live) {                          // шесть кусков по 10 мс (60 мс запас против подгрузок озвучки); без DSP звук считается по часам
  static s16 dump[2 * SND_N]; if (!live) { u64 n = 0, t = plat_us(); for (;;) { svcSleepThread(5000000); if (limit_ && plat_us() > (limit_ + 15) * 1000000ull) { plat_log("зависло"); rt_trace(rt_ctx); plat_exit(5); } while (n * SND_N * 1000000 / SND_RATE < plat_us() - t) { snd_mix(dump); n++; } } }
  s16* m = linearAlloc(6 * 4 * SND_N); if (!m) { plat_log("нет памяти под звук"); return; } static ndspWaveBuf w[6]; for (int i = 0; i < 6; i++) { w[i].data_vaddr = m + i * 2 * SND_N; w[i].nsamples = SND_N; w[i].status = NDSP_WBUF_DONE; }
#ifdef REC
  snd_capmax = REC * SND_RATE; snd_cap = linearAlloc(snd_capmax * 4); plat_log("запись звука: %s", snd_cap ? "идёт" : "нет памяти");
#endif
  for (;;) { for (int i = 0; i < 6; i++) { while (w[i].status != NDSP_WBUF_DONE) { LightEvent_Wait(&se_); while (!snd_on_) svcSleepThread(1000000000); if (limit_ && plat_us() > (limit_ + 15) * 1000000ull) { plat_log("зависло"); rt_trace(rt_ctx); plat_exit(5); } } if (stop_) memset((void*)w[i].data_vaddr, 0, 4 * SND_N); else { u64 t = svcGetSystemTick(); snd_mix((s16*)w[i].data_vaddr); snd_time += svcGetSystemTick() - t; } svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)w[i].data_vaddr, 4 * SND_N); ndspChnWaveBufAdd(0, &w[i]); } } }
static void tick(void* p);
int plat_audio_start(void) {
  Result r = ndspInit(); int live = snd_on_ = R_SUCCEEDED(r); if (!live) plat_log("звука не будет: ndspInit %08lx. Нужен файл sdmc:/3ds/dspfirm.cdc (меню Rosalina, Dump DSP firmware)", r);
  LightEvent_Init(&se_, RESET_ONESHOT); if (live) { ndspSetOutputMode(NDSP_OUTPUT_STEREO); ndspChnReset(0); ndspChnSetInterp(0, NDSP_INTERP_NONE); ndspChnSetRate(0, NDSP_SAMPLE_RATE); ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16); float mix[12] = {1, 1}; ndspChnSetMix(0, mix); ndspSetCallback(scb, 0); }
  if (!threadCreate(audio, (void*)live, 32 << 10, 0x20, -2, true)) plat_log("нет памяти под поток звука"); plat_thread(tick, 0); return live; }
static void tick(void* p) { for (;;) { svcSleepThread(5000000); gil_take(); if (g_mem) snd_tick(); gil_give(); } }
static void crash(ERRF_ExceptionInfo* e, CpuRegisters* r) {
  if (exc_[0]) { exc_[4]++; for (;;) svcSleepThread(1000000000); } exc_[1] = r->pc; exc_[2] = r->lr; exc_[3] = e->far; exc_[0] = e->type + 1;      // сначала запомнить: если сама запись сорвётся, скажет сторож
  plat_log("СБОЙ типа %d: код %lx, вызван из %lx, адрес %lx (адрес игры %lx)", e->type, r->pc, r->lr, e->far, e->far - (unsigned long)g_mem); rt_trace(rt_ctx); plat_exit(4); }
// Обновление (cia.py --update) – отдельный маленький CIA: программа и картинки в нём свои, а игра и моды читаются из установленной игры. Свои файлы обновления видны как upd:
static int base(void) { struct stat s; if (R_SUCCEEDED(romfsInit()) && !stat("romfs:/GameModule.elb", &s)) return 1; romfsUnmount("romfs"); if (R_SUCCEEDED(romfsMountFromTitle(GAME_TID, MEDIATYPE_SD, "romfs")) && !stat("romfs:/GameModule.elb", &s)) return 1; return 0; }
static void update(void) { u32 w[3] = {5}; FS_Path a = {PATH_EMPTY, 1, ""}, b = {PATH_BINARY, sizeof w, w}; Handle h; if (R_SUCCEEDED(FSUSER_OpenFileDirectly(&h, ARCHIVE_ROMFS, a, b, FS_OPEN_READ, 0)) && R_SUCCEEDED(romfsMountFromFile(h, 0, "upd"))) { char v[32] = ""; FILE* f = fopen("upd:/version.txt", "r"); if (f) { fgets(v, sizeof v, f); fclose(f); } v[strcspn(v, "\r\n")] = 0; plat_log("обновление %s", v); } }
// Список тел, которые расталкивают друг друга: 50 мест, а игра границу не проверяет – 51-й враг затирает счётчик (+D8), дальше запись идёт по случайным адресам. Случается в Cesar's Challenge, участок 3
#ifndef NOT_XXL1
void __real_f_004600a0(Ctx*); void __wrap_f_004600a0(Ctx* c) {
  if (R32(c->r[1] + 0xD8) < 50) { __real_f_004600a0(c); return; }
  static int said; if (!said++) plat_log("в списке столкновений уже 50 тел, лишние не расталкиваются");
  u32 b = R32(c->r[4] + 4); for (int i = 0; i < 12; i += 4) R32(b + 0x14 + i) = R32(0x6621d8 + i); R32(b + 0x20) = 0; c->r[4] += 8; }      // ret 4
#endif
extern int gfx_lean; extern void (*d3_open)(void);
#ifdef PROF
// Замер (-DPROF): раз в 2 мс смотрим стек игры. «сам» – верхняя функция, «всего» – доля выборок, где этот адрес возврата есть на стеке. Старые значения на стеке немного врут
#ifdef NOT_XXL1
#define GAME_CODE_END 0x6E2000
#else
#define GAME_CODE_END 0x60f000
#endif
static int ret_(u32 v) { return v > 0x401010 && v < (GAME_CODE_END) && (R8(v - 5) == 0xE8 || R8(v - 6) == 0xFF || R8(v - 3) == 0xFF || R8(v - 2) == 0xFF); }
static void prof(void* u) {
  static struct { u32 a, n; } h[2][2048]; static const char* N[] = {"сам", "всего"}; u32 k = 0;
  for (;;) { svcSleepThread(2000000); if (!rt_ctx) continue; u32 sp = rt_ctx->r[4] & ~3u; if (sp < 0x400000 || sp > 0x6000000) continue; int top = 0;
    for (int j = 0; j < 260; j++) { u32 v = R32(sp + 4 * j); if (!ret_(v)) continue; for (int w = top ? 1 : 0; w < 2; w++) { u32 i = v * 2654435761u >> 21; int g = 0; while (h[w][i].n && h[w][i].a != v && ++g < 64) i = (i + 1) & 2047; if (g < 64) { h[w][i].a = v; h[w][i].n++; } } top = 1; }
    if (++k % 4000 == 0) { extern u32 skin_n, skin_v, land_n, land_t, crowd_cut, crowd_pose, crowd_ai; static u32 f0; u32 f = d3.frame - f0 + !(d3.frame - f0); f0 = d3.frame; plat_log("проф кадров %lu, на кадр согнуто моделей %lu, точек %lu; поисков земли %lu, треугольников %lu; дальних скрыто %lu, поз отложено %lu, ходов %lu", f, skin_n / f, skin_v / f, land_n / f, land_t / f, crowd_cut / f, crowd_pose / f, crowd_ai / f); crowd_pose = crowd_ai = crowd_cut = skin_n = skin_v = land_n = land_t = 0; for (int w = 0; w < 2; w++) for (int r = 0; r < (w ? 45 : 16); r++) { int b = 0; for (int q = 1; q < 2048; q++) if (h[w][q].n > h[w][b].n) b = q; if (h[w][b].n < 40) break; plat_log("проф %s %d%% %lx", N[w], (int)(h[w][b].n / 40), (unsigned long)h[w][b].a); h[w][b].n = 0; } memset(h, 0, sizeof h); } } }
#endif
#ifdef NOT_XXL1
#ifdef KAL_OLYMPIC
#define ARENA (R32(0x7F60C8) + 0x128)
#else
#define ARENA (R32(0x655290) + 0x128)
#endif
#else
#define ARENA (R32(0x66885C) + 0x154)
#endif
static void arena(void) { u32 a = ARENA; plat_log("запасник RenderWare: %lu КБ", (unsigned long)R32(a) >> 10); if (R32(a) == 8 << 20) { R32(a) = 2 << 20; plat_log("запасник RenderWare: 2 МБ вместо 8"); } }      // бережливый режим; RwGlobals+154 (у новых игр +128): при открытии движка они уже в куче, читаются при запуске
static const char* game_title_en(void) {
#ifdef KAL_OLYMPIC
  return "Asterix at the Olympic Games";
#elif defined(KAL_XXL2)
  return "Asterix & Obelix XXL 2";
#else
  return "Asterix & Obelix XXL";
#endif
}
int main(void) {
  static char test[32], camp[48];
  osSetSpeedupEnable(true); gfxInitDefault(); LightLock_Init(&gil_); LightLock_Init(&lg_); LightLock_Init(&sl_); CondVar_Init(&cv_); t0_ = svcGetSystemTick();
  mkdir("sdmc:/3ds", 0777); mkdir(DIR, 0777); log_ = fopen(DIR "/log.txt", "w"); FILE* f = fopen(DIR "/autotest.txt", "r"); if (f) { int v = 0; fscanf(f, "%lu %d %31s %47s", (unsigned long*)&limit_, &v, test, camp); rt_verbose = v % 10; snap_ = v / 10; fclose(f); } play_ = !strcmp(test, "play"); if (play_) *test = 0; con_ = limit_ && !play_;
  { PortUpdaterCfg u = { GAME_ID, game_title_en(), "1.0.3", 103, GAME_TID, DIR, NULL, NULL, NULL, limit_ != 0 };
    if (port_updater_run(&u)) { gfxExit(); return 0; } }
  consoleInit(GFX_BOTTOM, 0); fontEnsureMapped();
  plat_log("программа от " __DATE__ " " __TIME__); int pack = base(); if (!envIsHomebrew()) update(); snprintf(rt_root, 256, pack ? "romfs:/game" : DIR "/game"); if (pack) k_pack("romfs:/alias.txt");      // CIA со всей игрой внутри или файлы на SD
  snprintf(rt_save, 256, DIR "/save"); mkdir(rt_save, 0777); Result ir = irrstInit(); if (R_FAILED(ir)) plat_log("второй джойстик не найден: %08lx", ir); keys_load(); snprintf(rt_mods, 256, DIR "/mods"); mkdir(rt_mods, 0777); if (pack) snprintf(rt_mods_rom, 256, "romfs:/mods"); mods_load();
  if (!strcmp(test, "film")) { char p[96]; snprintf(p, sizeof p, DIR "/film/%s.film", camp); film_auto = 3; plat_film(p); u32 l = linearSpaceFree(); film_auto = -1; plat_film(p); plat_log("%s после второго показа linear та же: %lu КБ", l == linearSpaceFree() ? "верно" : "ОШИБКА", (unsigned long)(linearSpaceFree() >> 10)); plat_exit(0); }
#ifdef NOT_XXL1
  { extern void (*vid_hint)(const char*); void ui_hint(const char*); vid_hint = ui_hint; } vid_show = video_in;
#endif
  dlc_film = film_in; if (limit_) dlc_shot = film_snap; if (*camp) mods_campaign(camp); else if (!limit_) ui_pick(); mods_save(); if (!con_) { gfx_hold = ui_load(); if (play_) film_snap("top_load"); ui_idle(); if (play_) ui_shot("ui_load"); ui_loads(); }      // выбор кампании: только если дополнение стоит и открыто; проверка называет её четвёртым словом
  threadOnException(crash, est_ + sizeof est_, WRITE_DATA_TO_HANDLER_STACK);
  plat_log("память приложения %lu КБ, куча %lu КБ, функций %u", (unsigned long)(osGetMemRegionSize(MEMREGION_APPLICATION) >> 10), (unsigned long)(envGetHeapSize() >> 10), (unsigned)aot_count);
  int mb = mods_mem(); if (mb) { gfx_lean = mb; d3_open = arena; plat_log("бережливый режим: игре %d МБ", mb); } 
#ifdef LEAN_MB
  else { gfx_lean = mb = LEAN_MB; d3_open = arena; plat_log("бережливый режим: игре %d МБ", mb); }      // игре не хватает обычного деления: текстуры лежат в её же памяти
#else
  else mb = GUEST_MB;
#endif
  rt_init(mb << 20); rt_load(pack ? "romfs:/GameModule.elb" : DIR "/GameModule.elb"); plat_log("файл игры загружен, linear свободно %lu КБ", (unsigned long)(linearSpaceFree() >> 10));
  if (test[0]) { if (!strcmp(test, "sound")) snd_test(); else if (!strcmp(test, "input")) pad_test(); else if (!strcmp(test, "mods")) { mods_test(); con_ = 0; ui_test(); ui_auto = 60; u64 a = svcGetSystemTick(), t = plat_us(); plat_pump(); u32 real = (svcGetSystemTick() - a) / (SYSCLOCK_ARM11 / 1000), game = (plat_us() - t) / 1000; plat_log("%s меню открыто %lu мс, часы игры ушли на %lu мс", real > 800 && game < 20 ? "верно" : "ОШИБКА", (unsigned long)real, (unsigned long)game); } else d3d_test(test); plat_exit(0); }
#ifdef PROF
  threadCreate(prof, 0, 8 << 10, 0x18, -2, true);
#endif
  if (!threadCreate(watch, 0, 16 << 10, 0x19, -2, true)) plat_log("нет памяти под сторожа"); extern int gfx_probe; { struct stat ps; gfx_probe = !stat(DIR "/probe.txt", &ps); }      // проба рисует каждый новый вид вызова по частям: рывки и порченые кадры, только для поиска зависаний
   plat_audio_start(); rt_main(AOT_ENTRY); rt_exit(0); }
