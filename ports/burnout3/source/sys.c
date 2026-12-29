// Система: вызовы Vita, которые остались в коде порта, на libctru. Память Xbox – 64 МБ ровно по адресу 0x14000000: это начало линейной памяти, поэтому видеочип читает вершины игры прямо оттуда.
#include <3ds.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <psp2/all.h>
#include "sys.h"
#include "pack.h"
#include "port_updater.h"
#undef fopen
#undef remove
#undef opendir

// ---------- память ----------
#define XBOX_AT 0x14000000u
#define XBOX_SIZE 0x04000000u
extern char *fake_heap_start, *fake_heap_end; extern u32 __ctru_heap, __ctru_heap_size, __ctru_linear_heap, __ctru_linear_heap_size;
void mappableInit(u32, u32); u32 b3_heap_kb = 14 * 1024, b3_total_kb;
void __system_allocateHeaps(void)
{
    Handle rl = 0; s64 max = 0, cur = 0; ResourceLimitType t = RESLIMIT_COMMIT; u32 a;
    svcGetResourceLimit(&rl, CUR_PROCESS_HANDLE); svcGetResourceLimitLimitValues(&max, rl, &t, 1); svcGetResourceLimitCurrentValues(&cur, rl, &t, 1); svcCloseHandle(rl);
    u32 left = (u32)(max - cur) & ~0xFFFu; b3_total_kb = (u32)(max >> 10);
    if (R_FAILED(svcControlMemory(&a, 0, 0, XBOX_SIZE, MEMOP_ALLOC_LINEAR, MEMPERM_READWRITE)) || a != XBOX_AT) svcBreak(USERBREAK_PANIC);
    left -= XBOX_SIZE; if (left > (80u << 20)) b3_heap_kb = 24 * 1024; __ctru_heap_size = b3_heap_kb << 10; if (__ctru_heap_size > left / 2) __ctru_heap_size = left / 2 & ~0xFFFu;
    if (R_FAILED(svcControlMemory(&__ctru_heap, OS_HEAP_AREA_BEGIN, 0, __ctru_heap_size, MEMOP_ALLOC, MEMPERM_READWRITE))) svcBreak(USERBREAK_PANIC);
    __ctru_linear_heap_size = left - __ctru_heap_size; if (__ctru_linear_heap_size > (64u << 20)) __ctru_linear_heap_size = 64u << 20; // окно линейной памяти – 128 МБ вместе с памятью Xbox
    if (R_FAILED(svcControlMemory(&__ctru_linear_heap, 0, 0, __ctru_linear_heap_size, MEMOP_ALLOC_LINEAR, MEMPERM_READWRITE))) svcBreak(USERBREAK_PANIC);
    mappableInit(OS_MAP_AREA_BEGIN, OS_MAP_AREA_END); fake_heap_start = (char *)__ctru_heap; fake_heap_end = fake_heap_start + __ctru_heap_size;
}
#define MM_PAGES 48
static struct { u32 page; u8 *mem; } mm[MM_PAGES]; static u8 mm_mem[MM_PAGES][4096] __attribute__((aligned(4096))); static LightLock mm_lock = 1; static volatile int mm_n;
uint8_t *b3_mm(uint32_t off) // регистры железа Xbox: только те страницы, которые кто-то трогал
{
    u32 p = off >> 12; int i, n = mm_n; for (i = 0; i < n; i++) if (mm[i].page == p) return mm[i].mem + (off & 4095);
    LightLock_Lock(&mm_lock); for (i = 0; i < mm_n; i++) if (mm[i].page == p) break;
    if (i == mm_n) { if (i == MM_PAGES) { b3_print("MMIO: страницы кончились, %08lX", off); i = 0; } else { mm[i].page = p; mm[i].mem = mm_mem[i]; __dsb(); mm_n++; b3_print("MMIO: новая страница %06lX", off & ~4095u); } }
    LightLock_Unlock(&mm_lock); return mm[i].mem + (off & 4095);
}
#define BLOCKS 32
static void *blk[BLOCKS];
SceUID sceKernelAllocMemBlock(const char *n, unsigned type, SceSize size, void *o) { int i; for (i = 0; i < BLOCKS && blk[i]; i++); if (i == BLOCKS) return -1; blk[i] = linearMemAlign(size, 4096); if (!blk[i]) { b3_print("нет памяти: %s, %u КБ", n, size >> 10); return -1; } b3_print("блок %s: %u КБ", n, size >> 10); return i + 1; }
int sceKernelGetMemBlockBase(SceUID i, void **p) { if (i < 1 || i > BLOCKS || !blk[i - 1]) return -1; *p = blk[i - 1]; return 0; }
int sceKernelFreeMemBlock(SceUID i) { if (i < 1 || i > BLOCKS || !blk[i - 1]) return -1; linearFree(blk[i - 1]); blk[i - 1] = 0; return 0; }
int sceKernelGetFreeMemorySize(SceKernelFreeMemorySizeInfo *m) { struct mallinfo mi = mallinfo(); m->size_user = __ctru_heap_size - mi.uordblks; m->size_cdram = linearSpaceFree(); m->size_phycont = vramSpaceFree(); return 0; }

// ---------- часы ----------
static inline u64 us_of(u64 t) { const u32 k = 4100939370u; return ((t >> 32) * k >> 8) + ((u64)(u32)t * k >> 40); } // 2^40 / 268,111856
static u64 t0; unsigned b3_clocks; unsigned long long sceKernelGetProcessTimeWide(void) { b3_clocks++; return us_of(svcGetSystemTick() - t0); }
unsigned long long sceKernelGetSystemTimeWide(void) { return us_of(svcGetSystemTick() - t0); } SceUInt sceKernelGetProcessTimeLow(void) { return (SceUInt)us_of(svcGetSystemTick() - t0); }
int sceKernelDelayThread(SceUInt us) { svcSleepThread(us ? (s64)us * 1000 : 1000); return 0; }
int usleep(useconds_t us) { return sceKernelDelayThread(us); }

// ---------- потоки ----------
#define THREADS 40
typedef struct { SceKernelThreadEntry f; Thread t; void *arg; SceSize n, stack; int prio, core, used; char name[20]; } th_t; static th_t th[THREADS]; static LightLock th_lock = 1;
#define TLS(o) (*(u32 *)((u8 *)getThreadLocalStorage() + (o))) // 0x30 – состояние переводчика (xb_ctx), 0x34 – номер потока
static int prio3(int p) { if (p >= 0x10000000) p = 0xA0; p = 0x19 + (p - 0x40) * 0x24 / 0x80; return p < 0x18 ? 0x18 : p > 0x3E ? 0x3E : p; }
// На 3DS потоки с равным приоритетом не чередуются: кто крутится в ожидании, не пускает соседа. Поэтому видеопоток ниже потоков загрузки.
static const struct { const char *n; int core, prio; } where[] = { { "xds_salida", 1 }, { "b3_wma", 1 }, { "b3log", 1 }, { "b3par", 2, 0x37 }, { "b3snd", 2, 0x38 }, { "xb_gpu", 2, 0x3B } }; // ядро 1 система даёт нам на треть, и игра ждала звук; ядро 2 целиком наше, видеопоток там уступает
static void th_main(void *p) { th_t *t = p; TLS(0x30) = 0; TLS(0x34) = (u32)(t - th) + 1; t->f(t->n, t->arg); free(t->arg); t->arg = 0; }
SceUID sceKernelCreateThread(const char *n, SceKernelThreadEntry f, int prio, SceSize stack, SceUInt at, int cores, const void *o)
{
    int i; LightLock_Lock(&th_lock); for (i = 1; i < THREADS && th[i].used; i++); if (i == THREADS) { LightLock_Unlock(&th_lock); return -1; }
    th_t *t = &th[i]; memset(t, 0, sizeof *t); t->used = 1; LightLock_Unlock(&th_lock); t->f = f; t->stack = stack; t->prio = prio3(prio); snprintf(t->name, sizeof t->name, "%s", n); t->core = cores & 0x40000 ? 0 : 2;
    for (unsigned k = 0; k < sizeof where / sizeof *where; k++) if (!strcmp(where[k].n, n)) { t->core = where[k].core; if (where[k].prio) t->prio = where[k].prio; }
    return i + 1;
}
int sceKernelStartThread(SceUID id, SceSize n, void *a)
{
    th_t *t = &th[id - 1]; t->n = n; t->arg = n ? malloc(n) : 0; if (n) memcpy(t->arg, a, n);
    t->t = threadCreate(th_main, t, t->stack < 0x4000 ? 0x4000 : t->stack, t->prio, t->core, false); if (!t->t) t->t = threadCreate(th_main, t, t->stack < 0x4000 ? 0x4000 : t->stack, t->prio, 0, false);
    b3_print("поток %s: ядро %d, приоритет %X, стек %u КБ%s", t->name, t->core, t->prio, t->stack >> 10, t->t ? "" : " – НЕ СОЗДАН"); return t->t ? 0 : -1;
}
int sceKernelWaitThreadEnd(SceUID id, int *s, SceUInt *to) { if (id > 1 && th[id - 1].t) threadJoin(th[id - 1].t, U64_MAX); return 0; }
int sceKernelDeleteThread(SceUID id) { if (id > 1) { if (th[id - 1].t) threadFree(th[id - 1].t); th[id - 1].used = 0; } return 0; }
int sceKernelExitDeleteThread(int r) { int i = TLS(0x34); if (i > 1) { free(th[i - 1].arg); if (th[i - 1].t) threadDetach(th[i - 1].t); th[i - 1].used = 0; } threadExit(r); return 0; }
const char *b3_thread_name(int i) { return i > 1 ? th[i - 1].name : "игра"; }
int sceKernelGetThreadId(void) { int i = TLS(0x34); return i ? i : 1; }
int sceKernelChangeThreadPriority(SceUID id, int p) { return id ? -1 : svcSetThreadPriority(CUR_THREAD_HANDLE, prio3(p)); }
int sceKernelChangeThreadCpuAffinityMask(SceUID id, int m) { return -1; } int sceKernelGetThreadCpuAffinityMask(SceUID id) { return 0; }
int sceKernelGetThreadInfo(SceUID id, SceKernelThreadInfo *t) { return -1; }
#define LOCKS 64
static RecursiveLock lk[LOCKS]; static int lk_n;
SceUID sceKernelCreateMutex(const char *n, SceUInt a, int c, const void *o) { int i = __sync_fetch_and_add(&lk_n, 1); if (i >= LOCKS) { b3_print("замки кончились: %s", n); return -1; } RecursiveLock_Init(&lk[i]); if (c) RecursiveLock_Lock(&lk[i]); return i + 1; }
int sceKernelLockMutex(SceUID i, int n, SceUInt *t) { if (i < 1) return -1; RecursiveLock_Lock(&lk[i - 1]); return 0; }
int sceKernelTryLockMutex(SceUID i, int n) { return i < 1 || RecursiveLock_TryLock(&lk[i - 1]) ? -1 : 0; }
int sceKernelUnlockMutex(SceUID i, int n) { if (i < 1) return -1; if (lk[i - 1].thread_tag != (u32)getThreadLocalStorage()) return -1; RecursiveLock_Unlock(&lk[i - 1]); return 0; }
static LightSemaphore se[LOCKS]; static int se_n;
SceUID sceKernelCreateSema(const char *n, SceUInt a, int c, int m, const void *o) { int i = __sync_fetch_and_add(&se_n, 1); if (i >= LOCKS) return -1; LightSemaphore_Init(&se[i], c, m > 32767 ? 32767 : m); return i + 1; }
int sceKernelSignalSema(SceUID i, int n) { if (i < 1) return -1; LightSemaphore_Release(&se[i - 1], n); return 0; }
int sceKernelWaitSema(SceUID i, int n, SceUInt *us)
{
    if (i < 1) return -1; if (!us) { LightSemaphore_Acquire(&se[i - 1], n); return 0; }
    u64 end = sceKernelGetProcessTimeWide() + *us; while (LightSemaphore_TryAcquire(&se[i - 1], n)) { if (sceKernelGetProcessTimeWide() >= end) return -1; svcSleepThread(200000); } return 0;
}

// ---------- файлы ----------
#define BASE "sdmc:/3ds/burnout3/"
static char flags[96][40]; static int flags_n = -1, in_rom, rom_up; // в корне папки лежат выключатели порта: список читаем один раз, на карту каждый раз не ходим
static void flags_read(void) { DIR *d = opendir(BASE); struct dirent *e; flags_n = 0; if (d) { while ((e = readdir(d))) if (flags_n < 96 && strlen(e->d_name) < 40) strcpy(flags[flags_n++], e->d_name); closedir(d); } struct stat s; rom_up = !stat("romfs:/DEFAULT.XBE", &s); in_rom = rom_up || !stat("romfs:/default.xbe", &s); }
static int small(const char *n) { const char *e = strrchr(n, '.'); return !strchr(n, '/') && (!e || !strcasecmp(e, ".on") || !strcasecmp(e, ".off") || !strcasecmp(e, ".txt") || !strcasecmp(e, ".tmp") || !strcasecmp(e, ".ini")); }
static int map(const char *p, char *b, int write) // 0 – такого файла точно нет
{
    const char *n = 0; if (!strncmp(p, "ux0:data/burnout3", 17)) { n = p + 17; if (*n == '/') n++; } else if (!strchr(p, ':') && *p != '/') n = p;
    if (!n) { if (!strncmp(p, "sdmc:", 5) || !strncmp(p, "romfs:", 6)) { snprintf(b, 300, "%s", p); return 1; } return 0; }
    if (flags_n < 0) flags_read();
    static char other[16]; static int other_on = -1; if (other_on < 0) { other_on = 0; FILE *f = fopen(BASE "track.txt", "r"); if (f) { other_on = fscanf(f, "%15s", other) == 1; fclose(f); } } // проверка: track.txt = «EU/C1_V1» – вместо первой трассы грузится эта
    char swap[300]; if (other_on && !strncasecmp(n, "tracks/US/C3_V1", 15)) { snprintf(swap, sizeof swap, "tracks/%s%s", other, n + 15); n = swap; }
    if (!write && *n && small(n)) { int i; for (i = 0; i < flags_n && strcasecmp(flags[i], n); i++); if (i == flags_n) return 0; }
    else if (!write && in_rom && *n) {
        if (rom_up) { int k = snprintf(b, 300, "romfs:/%s", n); for (int i = 7; i < k && i < 299; i++) { unsigned char c = b[i]; if (c >= 'a' && c <= 'z') b[i] = c - 32; else if (c == '\\') b[i] = '/'; } }
        else snprintf(b, 300, "romfs:/%s", n);
        struct stat s; if (!stat(b, &s)) return 1;
    }
    snprintf(b, 300, BASE "%s", n); return 1;
}
FILE *b3_fopen(const char *p, const char *m) { char b[300]; if (!map(p, b, *m != 'r' || strchr(m, '+'))) { errno = ENOENT; return NULL; } FILE *f; return *m == 'r' && pk_may(b) && (f = pk_file(b)) ? f : fopen(b, m); }
int b3_stat(const char *p, struct stat *s) { char b[300]; if (!map(p, b, 0) || stat(b, s)) return -1; long z = pk_size(b); if (z >= 0) s->st_size = z; return 0; } int b3_remove(const char *p) { char b[300]; return map(p, b, 0) ? remove(b) : -1; } DIR *b3_opendir(const char *p) { char b[300]; return map(p, b, 0) ? opendir(b) : 0; }
#define PKS 0x5000 // сжатые файлы: свои номера
static pk_t *pks[8];
SceUID sceIoOpen(const char *p, int f, int mode)
{
    char b[300]; int o = (f & 3) == 3 ? O_RDWR : f & 2 ? O_WRONLY : O_RDONLY; if (f & 0x100) o |= O_APPEND; if (f & 0x200) o |= O_CREAT; if (f & 0x400) o |= O_TRUNC;
    if (!map(p, b, f & 2)) return -2; if (!(f & 2) && pk_may(b)) { pk_t *k = pk_open(b); if (k) { int i; for (i = 0; i < 8 && !__sync_bool_compare_and_swap(&pks[i], NULL, k); i++); if (i < 8) return PKS + i; pk_close(k); return -2; } }
    int r = open(b, o, 0666); return r < 0 ? -2 : r;
}
int sceIoRead(SceUID d, void *p, SceSize n) { return d >= PKS ? pk_read(pks[d - PKS], p, n) : read(d, p, n); } int sceIoWrite(SceUID d, const void *p, SceSize n) { return write(d, p, n); } int sceIoClose(SceUID d) { if (d < PKS) return close(d); pk_t *k = pks[d - PKS]; pks[d - PKS] = NULL; return pk_close(k); }
SceOff sceIoLseek(SceUID d, SceOff o, int w) { return d >= PKS ? pk_seek(pks[d - PKS], o, w) : lseek(d, o, w); }
int sceIoGetstat(const char *p, SceIoStat *st)
{
    char b[300]; struct stat s; if (!map(p, b, 0) || stat(b, &s)) return -2; memset(st, 0, sizeof *st); st->st_mode = S_ISDIR(s.st_mode) ? 0x1000 : 0x2000; st->st_size = s.st_size; { long z = pk_size(b); if (z >= 0) st->st_size = z; }
    st->st_mtime = (SceDateTime){ 2026, 1, 1, 0, 0, 0, 0 }; return 0;
}
static DIR *dirs[8]; SceUID sceIoDopen(const char *p) { char b[300]; int i; for (i = 0; i < 8 && dirs[i]; i++); if (i == 8 || !map(p, b, 0) || !(dirs[i] = opendir(b))) return -2; return i + 1000; }
int sceIoDread(SceUID d, SceIoDirent *e) { struct dirent *x = readdir(dirs[d - 1000]); if (!x) return 0; memset(e, 0, sizeof *e); snprintf(e->d_name, sizeof e->d_name, "%s", x->d_name); e->d_stat.st_mode = x->d_type == DT_DIR ? 0x1000 : 0x2000;
    archive_dir_t *a = (archive_dir_t *)dirs[d - 1000]->dirData->dirStruct; if (a->magic == ARCHIVE_DIRITER_MAGIC) e->d_stat.st_size = a->entry_data[a->index].fileSize; return 1; }
int sceIoDclose(SceUID d) { closedir(dirs[d - 1000]); dirs[d - 1000] = 0; return 0; } int sceIoMkdir(const char *p, int m) { char b[300]; return map(p, b, 1) ? mkdir(b, 0777) : -1; } int sceIoRemove(const char *p) { return b3_remove(p); }

// ---------- журнал ----------
// строки порта (кадры, время, память) – ещё и в b3.log на карте: копятся в памяти, раз в 3 с их пишет поток на ядре 1, чтобы запись не портила замер
static char lb[16384]; static int lb_n; static LightLock lb_l = 1;
void b3_print(const char *f, ...) { char b[514]; va_list a; va_start(a, f); int n = vsnprintf(b, 512, f, a); va_end(a); if (n > 511) n = 511; if (n < 0) return; svcOutputDebugString(b, n); b[n++] = '\n'; LightLock_Lock(&lb_l); if (lb_n + n <= (int)sizeof lb) memcpy(lb + lb_n, b, n), lb_n += n; LightLock_Unlock(&lb_l); }
static void log_file(void *x)
{
    extern unsigned gl_frames; extern volatile int b3_gpu_stage; unsigned last_f = 0; int stall = 0;
    static char o[sizeof lb]; FILE *f = fopen(BASE "b3.log", "wb"); if (!f) return; setvbuf(f, 0, _IONBF, 0);
    for (int all = 0; all < 4 << 20;) {
        svcSleepThread(3000000000ll);
        if (gl_frames != last_f) { last_f = gl_frames; stall = 0; }
        else if (gl_frames > 0 && (++stall == 2 || stall == 5)) {
            u32 s = 0, c[5] = { 0 }; GSPGPU_ReadHWRegs(0x400034, &s, 4); GSPGPU_ReadHWRegs(0x4018E0, c, 20);
            b3_print("СТОРОЖ GPU: кадр %u стоит %d с, этап %d, видеочип %08lx, команды: размер %lx адрес %lx идут %lx", gl_frames, stall * 3, b3_gpu_stage, s, c[0], c[2], c[4]);
        }
        LightLock_Lock(&lb_l); int n = lb_n; memcpy(o, lb, n); lb_n = 0; LightLock_Unlock(&lb_l); if (n) fwrite(o, 1, n, f), all += n;
    }
    fclose(f);
}
int sceClibPrintf(const char *f, ...) { char b[600]; va_list a; va_start(a, f); int n = vsnprintf(b, sizeof b, f, a); va_end(a); if (n > 599) n = 599; if (n && b[n - 1] == '\n') n--; svcOutputDebugString(b, n); return n; }

// ---------- кнопки ----------
int sceCtrlSetSamplingMode(int m) { return 0; } u32 b3_keys_extra; // b3_keys_extra – нажатия робота
int sceCtrlPeekBufferPositive(int p, SceCtrlData *c, int n)
{
    static const struct { u32 k, v; } m[] = { { KEY_A, SCE_CTRL_CROSS }, { KEY_B, SCE_CTRL_CIRCLE }, { KEY_X, SCE_CTRL_SQUARE }, { KEY_Y, SCE_CTRL_TRIANGLE } /* буквы как на значках игры */, { KEY_R | KEY_ZR, SCE_CTRL_RTRIGGER }, { KEY_L | KEY_ZL, SCE_CTRL_LTRIGGER },
        { KEY_START, SCE_CTRL_START }, { KEY_SELECT, SCE_CTRL_SELECT }, { KEY_DUP, SCE_CTRL_UP }, { KEY_DDOWN, SCE_CTRL_DOWN }, { KEY_DLEFT, SCE_CTRL_LEFT }, { KEY_DRIGHT, SCE_CTRL_RIGHT } };
    circlePosition l, r = { 0, 0 }; hidScanInput(); u32 k = hidKeysHeld() | b3_keys_extra; hidCircleRead(&l); irrstCstickRead(&r); memset(c, 0, sizeof *c); for (unsigned i = 0; i < sizeof m / sizeof *m; i++) if (k & m[i].k) c->buttons |= m[i].v;
#define AX(v) ({ int q = 128 + (v) * 128 / 150; q < 0 ? 0 : q > 255 ? 255 : q; })
    c->lx = AX(l.dx); c->ly = AX(-l.dy); c->rx = AX(r.dx); c->ry = AX(-r.dy); return 1;
}
int sceTouchSetSamplingState(int a, int b) { return 0; } int sceTouchPeek(int p, SceTouchData *t, int n) { t->reportNum = 0; return 0; }

// ---------- звук: готовые куски 48 кГц стерео ----------
#define GR 6
static ndspWaveBuf wb[GR]; static s16 *pcm; static int au_ok, au_len, au_i;
int sceAudioOutOpenPort(int t, int len, int rate, int mode)
{
    au_len = len; if (R_FAILED(ndspInit())) { b3_print("звука нет: нужен dspfirm.cdc"); return 1; }
    pcm = linearAlloc(GR * len * 4); if (!pcm) return 1; memset(pcm, 0, GR * len * 4); ndspSetOutputMode(NDSP_OUTPUT_STEREO); ndspChnReset(0); ndspChnSetInterp(0, NDSP_INTERP_LINEAR); ndspChnSetRate(0, rate); ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
    float mix[12] = { 1, 1 }; ndspChnSetMix(0, mix); for (int i = 0; i < GR; i++) { wb[i].data_vaddr = pcm + i * len * 2; wb[i].nsamples = len; wb[i].status = NDSP_WBUF_DONE; } au_ok = 1; return 1;
}
static void au_dump(const void *d) // проверка без динамиков: pcm.txt = сколько секунд писать в sound.raw
{
    static int on = -1; static FILE *f; static int left; if (!on) return; if (on < 0) { on = 0; FILE *t = b3_fopen("pcm.txt", "r"); if (!t) return; if (fscanf(t, "%d", &left) == 1) f = b3_fopen("sound.raw", "wb"); fclose(t); if (!f) return; on = 1; left = left * 48000 / au_len; }
    fwrite(d, 4, au_len, f); if (!--left) { fclose(f); on = 0; }
}
int sceAudioOutOutput(int p, const void *d)
{
    if (d) au_dump(d);
    if (!au_ok || !d) { svcSleepThread((s64)au_len * 1000000000 / 48000); return 0; } ndspWaveBuf *w = &wb[au_i]; au_i = (au_i + 1) % GR;
    while (w->status != NDSP_WBUF_DONE) svcSleepThread(1000000); memcpy((void *)w->data_vaddr, d, au_len * 4); DSP_FlushDataCache(w->data_vaddr, au_len * 4); ndspChnWaveBufAdd(0, w); return 0;
}
int sceAudioOutReleasePort(int p) { if (au_ok) { au_ok = 0; ndspExit(); } return 0; }

// ---------- чего на 3DS нет ----------
int scePowerSetArmClockFrequency(int f) { return 0; } int scePowerSetBusClockFrequency(int f) { return 0; } int scePowerSetGpuClockFrequency(int f) { return 0; } int scePowerSetGpuXbarClockFrequency(int f) { return 0; }
int scePowerGetArmClockFrequency(void) { return 804; } int scePowerGetBusClockFrequency(void) { return 0; } int scePowerGetGpuClockFrequency(void) { return 268; } int scePowerGetBatteryTemp(void) { return 0; } int scePowerGetBatteryLifePercent(void) { return 100; } int scePowerIsBatteryCharging(void) { return 0; }
int sceKernelPowerTick(int t) { return 0; } int sceDisplaySetFrameBuf(const SceDisplayFrameBuf *f, int s) { return 0; } int sceDisplayGetVcount(void) { return (int)b3_vblanks; } int sceAppMgrLoadExec(const char *p, char *const *a, const void *o) { return -1; } int sceSysmoduleLoadModule(int m) { return -1; }
int sceGxmMapMemory(void *p, SceSize n, int a) { return 0; } int sceGxmUnmapMemory(void *p) { return 0; }

// ---------- запуск ----------
static const char *const defs[][2] = { { "carga_bloqueante.on" }, { "cola_propia.on" }, { "streamed_tarjeta.on" }, { "faltas_siguen.on", "x" }, { "flip_libre.on" }, { "kick_frames.on" }, { "kick_retraso.on" }, { "nativo_2d.on" }, { "nativo_coche.on" }, { "nativo_edif.on" }, { "nativo_obj.on" }, { "nativo_pista.on" },
    { "rellenar_alto.on" }, { "vblank_nativo.on" }, { "cesion.txt", "512" }, { "coop.txt", "1000000 500" }, { "modo_grafico.txt", "2" }, { "config.ini", "bloom=0.00\nmotion_blur=0.00\nvehicle_detail=1.00\nscenery_detail=1.00\nrival_marker=0\nspeed_units=kmh\nrace_clock=1\n" } };
static void defaults(void) { for (unsigned i = 0; i < sizeof defs / sizeof *defs; i++) { char b[80]; struct stat s; snprintf(b, sizeof b, BASE "%s", defs[i][0]); if (!stat(b, &s)) continue; FILE *f = fopen(b, "wb"); if (f) { if (defs[i][1]) fputs(defs[i][1], f); fclose(f); } } } // порт для Vita рисует, только если эти выключатели лежат в папке данных
volatile u32 b3_vblanks; static void vbl(void *p) { b3_vblanks++; } int b3_game_main(void); static volatile int over;
int sceKernelExitProcess(int r) { over = 1; if (TLS(0x34) != 1 || 1) for (;;) svcSleepThread(1000000000); return 0; }
static void game(void *p) { TLS(0x30) = 0; TLS(0x34) = 1; b3_game_main(); over = 1; }
int main(void)
{
    t0 = svcGetSystemTick(); osSetSpeedupEnable(true); APT_SetAppCpuTimeLimit(30); gfxInitDefault(); gfxSetWide(true); mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/burnout3", 0777);
    { struct stat as; int is_auto = !stat(BASE "auto.txt", &as);
      PortUpdaterCfg u = { "burnout3", "Burnout 3: Takedown", "1.0.2", 102, 0x000400000FB3A500ull, "sdmc:/3ds/burnout3", NULL, NULL, NULL, is_auto };
      if (port_updater_run(&u)) { gfxExit(); return 0; } }
    romfsInit(); irrstInit(); defaults(); gspSetEventCallback(GSPGPU_EVENT_VBlank0, vbl, 0, false);
    b3_print("память: приложению %lu МБ, куча %lu КБ, линейная %lu КБ", b3_total_kb >> 10, __ctru_heap_size >> 10, __ctru_linear_heap_size >> 10);
    threadCreate(log_file, 0, 0x2000, 0x3E, 1, true);
    b3_watch_start(); extern void b3_prof_start(void); b3_prof_start(); Thread g = threadCreate(game, 0, 0x100000, 0x31, 0, false); if (!g) b3_print("поток игры не создан");
    while (aptMainLoop() && !over) svcSleepThread(16000000);
    b3_print("конец"); irrstExit(); romfsExit(); gfxExit(); return 0;
}

#ifdef B3_EA_FULL // поиск функций, которые трогают железо Xbox: в быстрой сборке проверка адреса остаётся только в них (build/ea_full.txt)
uint8_t *__real_xb_ea_lento(uint32_t a); uint8_t *__wrap_xb_ea_lento(uint32_t a) {
    static uint32_t seen[1024]; uint32_t r = (uint32_t)__builtin_return_address(0), h = r * 2654435761u >> 22; int n = 0;
    while (seen[h] && seen[h] != r && n++ < 1000) h = (h + 1) & 1023;
    if (seen[h] != r) { seen[h] = r; b3_print("ЖЕЛЕЗО %08lX адрес %08lX\n", r, a); }
    return __real_xb_ea_lento(a);
}
#endif
// Сборка IND=1: каждая новая пара «место вызова – функция» – строкой в журнал, дальше calls.py сверяет типы с объявлениями.
void b3_ind(const char *type, const char *who, uint32_t addr, int virt)
{
    if (addr >> 31 || !strcmp(who, "fn_001D420A")) return; // ядро и 8000 конструкторов при запуске
    static struct { const char *w; uint32_t a; } h[8192]; u32 k = ((u32)who * 31 ^ addr * 2654435761u) >> 7 & 8191;
    for (int i = 0; i < 64; i++, k = (k + 1) & 8191) { if (h[k].w == who && h[k].a == addr) return; if (!h[k].w) { h[k].w = who; h[k].a = addr; b3_print("ИНД %lX %d %s %s", addr, virt, who, type); return; } }
}
