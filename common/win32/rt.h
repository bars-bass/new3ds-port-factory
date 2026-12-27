// Замена Windows для переведённой игры. Общая часть одна для ПК и 3DS, разное – только plat_*.c.
#pragma once
#include "aot.h"
#include <stdio.h>
#include <stdlib.h>
extern u8* g_mem;                                       // адрес хоста = g_mem + адрес игры
#define M g_mem
#define A(n) R32(sp + 4 + 4 * (n))                      // аргумент n: sp указывает на адрес возврата
#define API(n) u32 h_##n(Ctx* c, u32 sp)                // gen.py находит обработчики по этому слову
#define S(a) ((char*)(M + (u32)(a)))
typedef u32 (*HostH)(Ctx*, u32);
typedef struct { const char* name; u32 args; HostH fn; } HostFn;
typedef struct { const char* name; u32 first, n; } HostVt;
extern const HostFn host_fn[]; extern const u32 host_fn_n, host_slot[][2], host_slot_n, host_vt_n; extern const HostVt host_vt[];
extern const FnEntry aot_table[]; extern const u32 aot_count;
#define HOSTVA 0xF0000000u                              // адреса «функций Windows» с точки зрения игры
typedef struct Th { Ctx c; u32 id, handle, err, teb, stk, stkn, start, arg, wake; u32 tls[64]; char name[16]; } Th;
#define TH ((Th*)c)
// rt.c
void rt_init(u32 heap_bytes); void rt_load(const char* game_file); int rt_main(u32 entry);
u32 rt_call(Ctx*, u32 va, int n, ...);                  // вызвать функцию игры с n аргументами stdcall/cdecl
u32 rt_host(const char* name);                          // адрес игры для обработчика по имени
u32 rt_vt(const char* iface);                           // таблица методов COM в памяти игры
Th* rt_thread(u32 start, u32 arg, u32 stack);
_Noreturn void rt_die(Ctx*, const char* why); _Noreturn void rt_exit(u32 code);
void rt_trace(Ctx*); extern int rt_verbose;
extern char rt_root[256], rt_save[256];
// mem.c
void mem_init(u32 lo, u32 hi); u32 galloc(u32 n); u32 galloc0(u32 n); void gfree(u32 p); int gowned(u32 p); u32 gsize(u32 p); u32 galign(u32 n, u32 al); extern u32 mem_used, mem_peak, mem_total;
u32 gstr(const char*); extern void (*mem_low)(void);    // зовётся, когда память кончилась: освободить что можно
// kernel.c
u32 k_wait(Ctx*, u32 h, u32 ms); void k_event(u32 h, int on); u32 k_new_thread_handle(Th*); void k_thread_done(Th*, u32 code); int k_path(char* out, const char* in, int write);
// user.c
extern u32 u_wnd, u_w, u_h; void u_post(u32 msg, u32 wp, u32 lp);
// платформа
void plat_log(const char*, ...); u64 plat_us(void); void plat_sleep(u32 ms); void plat_pump(void);
void gil_take(void); void gil_give(void); int gil_wait(u32 ms); void gil_wake(void);      // один замок на все потоки игры
void plat_thread(void (*fn)(void*), void* arg);
_Noreturn void plat_exit(int);
void plat_keys(u8* dik);                                 // 256 клавиш DirectInput
typedef struct { s32 x, y, rx, ry, pov; u32 b; } Pad;    // оси -1000..1000, вниз и вправо больше нуля; pov в сотых градуса или -1; биты кнопок 0..11
int plat_pad(Pad*); extern Pad* pad_fake; extern u8* key_fake;                // 0 – геймпада нет; pad_fake подменяет его в проверках
int plat_audio_start(void);                               // запускает поток звука; 0 – устройства нет, позиции идут по часам
void plat_snd_lock(void); void plat_snd_unlock(void);     // замок звука: держать недолго
void* plat_guest(u32 bytes);                             // обнулённый блок под память игры
Ctx* rt_ctx_new(void);                                   // контекст для проверок без запуска игры
#define LOG(...) plat_log(__VA_ARGS__)
#define LOG1(...) do { static int once_; if (!once_) { once_ = 1; plat_log(__VA_ARGS__); } } while (0)
#define VLOG(...) do { if (rt_verbose) plat_log(__VA_ARGS__); } while (0)
