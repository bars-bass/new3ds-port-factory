// kernel32, advapi32, ole32, winmm: память, файлы, потоки, время, строки.
#include "rt.h"
#include "mods.h"
#include <sys/stat.h>
#include <ctype.h>
#include <errno.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0777)
#endif
#define ERR(e) (TH->err = (e))
#define INV 0xFFFFFFFFu
// ---- объекты
enum { FREE, EVENT, SEM, MUTEX, THREAD, FILEH, MAPH, HEAPH };
typedef struct { u32 kind, a, b, owner; Th* th; FILE* f; u32 size, pos; char* name; u8 wr, last, sv; } Obj;      // sv: 1 – сохранение пишется в соседний файл (save.c), 2 – в нём что-то изменилось
static Obj ob[512];
static u32 mk(u32 kind, u32 a, u32 b) { for (u32 i = 1; i < 512; i++) if (!ob[i].kind) { memset(&ob[i], 0, sizeof(Obj)); ob[i].kind = kind; ob[i].a = a; ob[i].b = b; return 0x100 + 4 * i; } LOG("кончились объекты"); return 0; }
static Obj* get(u32 h, u32 kind) { u32 i = (h - 0x100) / 4; if (h < 0x104 || i >= 512 || (h & 3) || !ob[i].kind || kind && ob[i].kind != kind) return 0; return &ob[i]; }
static int take(Ctx* c, Obj* o) {                        // попытка захвата
  switch (o->kind) {
    case EVENT: if (!o->a) return 0; if (!o->b) o->a = 0; return 1;
    case SEM: if (!o->a) return 0; o->a--; return 1;
    case MUTEX: if (o->a && o->owner != TH->id) return 0; o->a++; o->owner = TH->id; return 1;
    case THREAD: return o->a;
    default: return 1; } }
u32 k_wait(Ctx* c, u32 h, u32 ms) {
  if (h == INV) return 0;
  u64 end = plat_us() + (u64)ms * 1000;
  for (;;) {
    Obj* o = get(h, 0); if (!o) { ERR(6); return INV; }
    if (take(c, o)) return 0;
    if (!ms) { gil_give(); plat_sleep(0); gil_take(); return 0x102; }
    u32 left = 1000; if (ms != INV) { u64 n = plat_us(); if (n >= end) return 0x102; left = (u32)((end - n) / 1000) + 1; }
    int ok = gil_wait(left); if (!ok && ms == INV && rt_verbose) LOG("[%u] ждёт %x (вид %u) из %x", TH->id, h, o->kind, R32(c->r[4])); } }
void k_event(u32 h, int on) { Obj* o = get(h, EVENT); if (o) { o->a = on; if (on) gil_wake(); } }
u32 k_new_thread_handle(Th* t) { u32 h = mk(THREAD, 0, 0); get(h, 0)->th = t; t->handle = h; return h; }
void k_thread_done(Th* t, u32 code) { Obj* o = get(t->handle, THREAD); if (o) { o->a = 1; o->b = code; gfree(t->stk); gfree(t->teb); t->stk = t->teb = 0; if (o->wr) o->kind = FREE; } gil_wake(); }      // стек игры больше не нужен: каждая подгрузка участка – новый поток, без этого теряется по 64 КБ
API(WaitForSingleObject) { return k_wait(c, A(0), A(1)); }
API(CreateEventA) { return mk(EVENT, A(2) != 0, A(1) != 0); }
API(SetEvent) { k_event(A(0), 1); return 1; }
API(CreateSemaphoreA) { return mk(SEM, A(1), A(2)); }
API(ReleaseSemaphore) { Obj* o = get(A(0), SEM); if (!o) { ERR(6); return 0; } if (A(2)) R32(A(2)) = o->a; if (o->a + A(1) > o->b) { ERR(298); return 0; } o->a += A(1); gil_wake(); return 1; }
API(CreateMutexA) { u32 h = mk(MUTEX, A(1) != 0, 0); get(h, 0)->owner = A(1) ? TH->id : 0; ERR(0); return h; }
API(ReleaseMutex) { Obj* o = get(A(0), MUTEX); if (!o || o->owner != TH->id || !o->a) return 0; if (!--o->a) { o->owner = 0; gil_wake(); } return 1; }
API(CloseHandle) { Obj* o = get(A(0), 0); if (!o) { ERR(6); return 0; } if (o->f) { if (o->sv) save_done(o->f, o->name, o->sv > 1); else fclose(o->f); } if (o->name) free(o->name); if (o->kind == THREAD && !o->a) { o->wr = 1; return 1; } o->kind = FREE; return 1; }
API(CreateThread) { Th* t = rt_thread(A(2), A(3), A(1)); u32 h = k_new_thread_handle(t); if (!(A(4) & 4)) t->wake = 0; if (A(5)) R32(A(5)) = t->id; LOG("поток %u: функция %x", t->id, A(2)); return h; }
API(ResumeThread) { Obj* o = get(A(0), THREAD); if (!o) return INV; u32 r = o->th->wake; o->th->wake = 0; gil_wake(); return r; }
API(SetThreadPriority) { return 1; }
API(GetCurrentThread) { return 0xFFFFFFFE; }
API(GetCurrentProcess) { return INV; }
API(GetCurrentThreadId) { return TH->id; }
API(GetCurrentProcessId) { return 0x1234; }
API(ExitThread) { Th* t = TH; k_thread_done(t, A(0)); gil_give(); for (;;) plat_sleep(1000000); }
API(ExitProcess) { rt_exit(A(0)); }
API(TerminateProcess) { rt_exit(A(1)); }
API(Sleep) { u32 ms = A(0); gil_give(); plat_sleep(ms); gil_take(); return 0; }
// ---- критические секции: [0] владелец, [4] счётчик, [8] метка
API(InitializeCriticalSection) { memset(M + A(0), 0, 24); return 0; }
API(DeleteCriticalSection) { return 0; }
API(EnterCriticalSection) { u32 p = A(0); while (R32(p + 4) && R32(p) != TH->id) gil_wait(1000); R32(p) = TH->id; R32(p + 4)++; return 0; }
API(LeaveCriticalSection) { u32 p = A(0); if (R32(p + 4) && !--R32(p + 4)) { R32(p) = 0; gil_wake(); } return 0; }
API(InterlockedIncrement) { return ++R32(A(0)); }
API(InterlockedDecrement) { return --R32(A(0)); }
API(InterlockedExchange) { u32 v = R32(A(0)); R32(A(0)) = A(1); return v; }
API(TlsAlloc) { static u32 n; return n++; }
API(TlsFree) { return 1; }
API(TlsSetValue) { if (A(0) < 64) TH->tls[A(0)] = A(1); return 1; }
API(TlsGetValue) { ERR(0); return A(0) < 64 ? TH->tls[A(0)] : 0; }
API(GetLastError) { return TH->err; }
API(SetLastError) { ERR(A(0)); return 0; }
// ---- память
API(GetProcessHeap) { return 0x90000; }
API(HeapCreate) { return 0x90000; }
API(HeapDestroy) { return 1; }
API(HeapAlloc) { return (A(1) & 8 ? galloc0 : galloc)(A(2) ? A(2) : 1); }
API(HeapFree) { gfree(A(2)); return 1; }
API(HeapSize) { return gsize(A(2)); }
API(HeapReAlloc) { u32 o = gsize(A(2)), n = A(3), p; if (A(1) & 0x10) return n <= o ? A(2) : 0; p = galloc(n); if (!p) return 0; memcpy(M + p, M + A(2), o < n ? o : n); if (A(1) & 8 && n > o) memset(M + p + o, 0, n - o); gfree(A(2)); return p; }
API(VirtualAlloc) { if (A(0)) return A(0); u32 p = galign(A(1), 0x1000); if (p) memset(M + p, 0, A(1)); return p; }
API(VirtualFree) { return 1; }
API(VirtualProtect) { if (A(3)) R32(A(3)) = 4; return 1; }
API(IsBadReadPtr) { return A(0) < 0x400000; }
API(IsBadWritePtr) { return A(0) < 0x400000; }
API(IsBadCodePtr) { return A(0) < 0x400000; }
// ---- время
API(QueryPerformanceFrequency) { R32(A(0)) = 1000000; R32(A(0) + 4) = 0; return 1; }
API(QueryPerformanceCounter) { u64 t = plat_us() + 5000000; R32(A(0)) = (u32)t; R32(A(0) + 4) = (u32)(t >> 32); return 1; }
API(GetTickCount) { return (u32)(plat_us() / 1000) + 5000; }
API(timeGetTime) { return (u32)(plat_us() / 1000) + 5000; }
API(timeKillEvent) { return 0; }
API(GetSystemTimeAsFileTime) { u64 t = 127500000000000000ull + plat_us() * 10; R32(A(0)) = (u32)t; R32(A(0) + 4) = (u32)(t >> 32); return 0; }
// ---- сведения о системе: Windows XP
API(GetVersion) { return 0x0A280105; }
API(GetVersionExA) { u32 p = A(0); R32(p + 4) = 5; R32(p + 8) = 1; R32(p + 12) = 2600; R32(p + 16) = 2; memset(M + p + 20, 0, 128); return 1; }
API(GetSystemInfo) { memset(M + A(0), 0, 36); R32(A(0) + 4) = 4096; R32(A(0) + 8) = 0x10000; R32(A(0) + 12) = 0x7FFEFFFF; R32(A(0) + 16) = 1; R32(A(0) + 20) = 1; R32(A(0) + 24) = 586; R32(A(0) + 28) = 0x10000; return 0; }
API(IsProcessorFeaturePresent) { return 0; }
API(GetSystemDefaultLangID) { return 0x409; }
API(GetUserDefaultLCID) { return 0x409; }
API(GetACP) { return 1252; }
API(GetOEMCP) { return 437; }
API(IsValidCodePage) { return A(0) == 1252 || A(0) == 437; }
API(IsValidLocale) { return 1; }
API(GetCPInfo) { u32 p = A(1); memset(M + p, 0, 18); R32(p) = 1; R8(p + 4) = '?'; return 1; }
static u16 ctype1(u32 ch) { u16 r = 0; if (ch < 128) { if (isupper(ch)) r |= 1; if (islower(ch)) r |= 2; if (isdigit(ch)) r |= 4; if (isspace(ch)) r |= 8; if (ispunct(ch)) r |= 16; if (iscntrl(ch)) r |= 32; if (ch == ' ' || ch == 9) r |= 64; if (isxdigit(ch)) r |= 128; if (isalpha(ch)) r |= 256; } else if (ch >= 0xC0) r = ch < 0xE0 ? 0x101 : 0x102; else if (ch >= 0xA0) r = 16; return r; }
API(GetStringTypeA) { u32 n = A(3) == INV ? (u32)strlen(S(A(2))) + 1 : A(3); for (u32 i = 0; i < n; i++) R16(A(4) + 2 * i) = A(1) == 1 ? ctype1(R8(A(2) + i)) : 0; return 1; }
API(GetStringTypeW) { u32 n = A(2); if (n == INV) for (n = 1; R16(A(1) + 2 * n - 2);) n++; for (u32 i = 0; i < n; i++) R16(A(3) + 2 * i) = A(0) == 1 ? ctype1(R16(A(1) + 2 * i) & 255) : 0; return 1; }
static u32 lcase(u32 fl, u32 x) { if (fl & 0x100 && (x >= 'A' && x <= 'Z' || x >= 0xC0 && x < 0xDF && x != 0xD7)) return x + 32; if (fl & 0x200 && (x >= 'a' && x <= 'z' || x >= 0xE0 && x < 0xFF && x != 0xF7)) return x - 32; return x; }
API(LCMapStringA) { u32 n = A(3) == INV ? (u32)strlen(S(A(2))) + 1 : A(3); if (!A(5)) return n; if (n > A(5)) { ERR(122); return 0; } for (u32 i = 0; i < n; i++) R8(A(4) + i) = lcase(A(1), R8(A(2) + i)); return n; }
API(LCMapStringW) { u32 n = A(3); if (n == INV) for (n = 1; R16(A(2) + 2 * n - 2);) n++; if (!A(5)) return n; if (n > A(5)) { ERR(122); return 0; } for (u32 i = 0; i < n; i++) R16(A(4) + 2 * i) = lcase(A(1), R16(A(2) + 2 * i)); return n; }
API(MultiByteToWideChar) { u32 n = A(3) == INV ? (u32)strlen(S(A(2))) + 1 : A(3); if (!A(5)) return n; if (n > A(5)) { ERR(122); return 0; } for (u32 i = 0; i < n; i++) R16(A(4) + 2 * i) = R8(A(2) + i); return n; }
API(WideCharToMultiByte) { u32 n = A(3); if (n == INV) for (n = 1; R16(A(2) + 2 * n - 2);) n++; if (!A(5)) return n; if (n > A(5)) { ERR(122); return 0; } for (u32 i = 0; i < n; i++) { u32 w = R16(A(2) + 2 * i); R8(A(4) + i) = w < 256 ? w : '?'; } if (A(7)) R32(A(7)) = 0; return n; }
API(lstrcmpiA) { const u8 *a = M + A(0), *b = M + A(1); int d; do d = tolower(*a) - tolower(*b); while (!d && *a++ && b++); return (u32)d; }
API(GetCommandLineA) { static u32 p; if (!p) p = gstr("\"C:\\XXL\\GameModule.elb\""); return p; }
API(GetEnvironmentStrings) { static u32 p; if (!p) { p = galloc0(32); strcpy(S(p), "OS=Windows_NT"); } return p; }
API(FreeEnvironmentStringsA) { return 1; }
API(GetStartupInfoA) { memset(M + A(0), 0, 68); R32(A(0)) = 68; return 0; }
API(GetStdHandle) { return A(0) == (u32)-10 ? 0x10 : A(0) == (u32)-11 ? 0x14 : 0x18; }
API(SetStdHandle) { return 1; }
API(GetFileType) { return A(0) < 0x20 ? 2 : 1; }
API(SetHandleCount) { return A(0); }
API(SetUnhandledExceptionFilter) { return 0; }
API(UnhandledExceptionFilter) { return 1; }
API(RaiseException) { LOG("исключение %x", A(0)); rt_die(c, "RaiseException"); }
API(RtlUnwind) { rt_die(c, "RtlUnwind"); }
API(GetModuleHandleA) { if (!A(0)) return 0x400000; VLOG("GetModuleHandle %s", S(A(0))); return 0x10000000; }
API(LoadLibraryA) { LOG("LoadLibrary %s", S(A(0))); return 0x10000000; }
API(GetProcAddress) { u32 v = A(1) < 0x10000 ? 0 : rt_host(S(A(1))); LOG("GetProcAddress %s -> %x", A(1) < 0x10000 ? "#" : S(A(1)), v); return v; }
API(GetModuleFileNameA) { strcpy(S(A(1)), "C:\\XXL\\GameModule.elb"); return (u32)strlen(S(A(1))); }
API(GetSystemDirectoryA) { strcpy(S(A(0)), "C:\\WINDOWS\\system32"); return 19; }
// ресурсы файла игры: дерево тип -> имя -> язык
static u32 rdir(u32 root, u32 d, const char* nm, u32 id) {
  u32 a = R16(d + 12), b = R16(d + 14);
  for (u32 i = 0; i < a + b; i++) { u32 k = R32(d + 16 + 8 * i), v = R32(d + 20 + 8 * i); int ok = !nm && !id;
    if (nm && k >> 31) { u32 q = root + (k & 0x7fffffff), n = R16(q); ok = n == strlen(nm); for (u32 x = 0; ok && x < n; x++) ok = toupper(R16(q + 2 + 2 * x)) == toupper((u8)nm[x]); }
    else if (id && !(k >> 31)) ok = k == id;
    if (ok) return root + (v & 0x7fffffff); }
  return 0; }
API(FindResourceA) {
  u32 pe = 0x400000 + R32(0x40003C), root = 0x400000 + R32(pe + 0x88), d = root; if (root == 0x400000) { ERR(1812); return 0; }
  for (int k = 2; k > 0; k--) { u32 v = A(k); d = rdir(root, d, v >> 16 ? S(v) : 0, v >> 16 ? 0 : v); if (!d) { ERR(1814); return 0; } }
  return rdir(root, d, 0, 0); }
API(LoadResource) { return A(1) ? 0x400000 + R32(A(1)) : 0; }
API(LockResource) { return A(0); }
API(FreeResource) { return 0; }
API(DeviceIoControl) { ERR(6); return 0; }                // драйверов нет, как на чистой Windows
// ---- файлы
static struct { char *a, *b; } *al_; static int aln_; int rt_pack;      // игра внутри CIA: имена заглавными, одинаковые файлы лежат один раз, список повторов в alias.txt
static int alc(const void* x, const void* y) { return strcmp(*(char**)x, *(char**)y); }
void k_pack(const char* list) {
  rt_pack = 1; FILE* f = fopen(list, "rb"); if (!f) return; fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); char* t = malloc(n + 1); n = (long)fread(t, 1, n, f); t[n] = 0; fclose(f);
  int m = 0; for (char* p = t; *p; p++) m += *p == '\n'; al_ = malloc((m + 1) * sizeof *al_); for (char* p = t; p < t + n;) { char *s = strchr(p, '\t'), *e = strchr(p, '\n'); if (!s || !e) break; *s = *e = 0; al_[aln_].a = p; al_[aln_++].b = s + 1; p = e + 1; } }      // список уже по порядку
static void groot(char* out, char* t) {
  if (rt_pack) { for (char* p = t; *p; p++) *p = toupper((u8)*p); void* r = aln_ ? bsearch(&t, al_, aln_, sizeof *al_, alc) : 0; if (r) t = ((char**)r)[1]; }
  snprintf(out, 600, "%s/%s", rt_root, t); }
int k_path(char* out, const char* in, int write) {        // C:\XXL\a\b -> <папка игры>/a/b; запись всегда в rt_save
  if (!strncmp(in, "\\\\", 2)) return 0;                 // устройства
  if (in[0] && in[1] == ':') { in += 2; while (*in == '\\' || *in == '/') in++; if (!strncasecmp(in, "XXL", 3) && (in[3] == '\\' || in[3] == '/' || !in[3])) in += 3; }
  while (*in == '\\' || *in == '/' || in[0] == '.' && (in[1] == '\\' || in[1] == '/')) in++;
  char t[300]; int n = 0; for (; *in && n < 299; in++) { char x = *in == '\\' ? '/' : *in; if (x == '/' && n && t[n - 1] == '/') continue; t[n++] = x; } while (n && t[n - 1] == '/') n--; t[n] = 0;
  struct stat st; snprintf(out, 600, "%s/%s", rt_save, t);
  if (write) { for (char* p = out + strlen(rt_save) + 1; (p = strchr(p, '/')); p++) { *p = 0; MKDIR(out); *p = '/'; } return 1; }
  if (stat(out, &st) && !mods_find(out, 600, t) && (strncasecmp(t, "SAVE", 4) || (t[4] && t[4] != '/'))) groot(out, t);      // сохранения (только из rt_save), потом моды, потом игра
  return 1; }
API(CreateFileA) {
  char p[600]; u32 acc = A(1), cd = A(4); struct stat st;
  if (!k_path(p, S(A(0)), 0)) { LOG("устройство %s: нет", S(A(0))); ERR(2); return INV; }
  int there = !stat(p, &st), wr = (acc & 0x40000000) != 0 || acc & 2;
  if (there && (st.st_mode & S_IFDIR)) { ERR(5); return INV; }
  if (!there && (cd == 3 || cd == 5)) { LOG("нет файла %s", S(A(0))); ERR(2); return INV; }
  if (there && cd == 1) { ERR(80); return INV; }
  FILE* f; int sv = 0;
  if (!wr) f = fopen(p, "rb");
  else {
    char q[600]; k_path(q, S(A(0)), 1); int fresh = cd == 1 || cd == 2 || cd == 5 || !there;
    f = save_open(q, fresh ? 0 : p); sv = fresh ? 2 : 1; strcpy(p, q); }      // меняем копию: ни файл игры, ни прежнее сохранение не трогаем, пока новое не записано целиком
  if (!f) { LOG("не открылся %s (%d)", p, errno); ERR(5); return INV; }
  setvbuf(f, 0, _IOFBF, 128 << 10);                      // игра читает по несколько байт, а обращение к SD на 3DS дорогое
  u32 h = mk(FILEH, 0, 0); Obj* o = get(h, 0); o->f = f; o->wr = wr; o->sv = sv; o->name = strdup(p); fseek(f, 0, SEEK_END); o->size = (u32)ftell(f); fseek(f, 0, SEEK_SET);
  LOG("файл %s%s, %u байт", S(A(0)), wr ? " (запись)" : "", o->size); ERR(there && cd == 2 ? 183 : 0); return h; }
static u32 rw(Ctx* c, u32 h, u32 buf, u32 n, u32 done, u32 ov, int wr) {
  if (h >= 0x10 && h < 0x20) { if (wr) LOG("игра: %.*s", (int)n, S(buf)); if (done) R32(done) = wr ? n : 0; return 1; }
  Obj* o = get(h, FILEH); if (!o) { ERR(6); return 0; }
  u32 pos = ov ? R32(ov + 8) : o->pos;
  FILE* f = o->f; if ((u32)ftell(f) != pos || o->last != wr) fseek(f, (long)pos, SEEK_SET); o->last = wr;
  u32 k = (u32)(wr ? fwrite(M + buf, 1, n, f) : fread(M + buf, 1, n, f)); if (wr && o->sv) o->sv = 2; o->pos = pos + k; if (o->pos > o->size) o->size = o->pos;
  if (done) R32(done) = k;
  if (ov) { R32(ov) = 0; R32(ov + 4) = k; if (R32(ov + 16)) k_event(R32(ov + 16) & ~1u, 1); if (!k && n && !wr) { ERR(38); return 0; } }
  return 1; }
API(ReadFile) { return rw(c, A(0), A(1), A(2), A(3), A(4), 0); }
API(WriteFile) { return rw(c, A(0), A(1), A(2), A(3), A(4), 1); }
API(GetOverlappedResult) { R32(A(2)) = R32(A(1) + 4); return 1; }
API(SetFilePointer) { Obj* o = get(A(0), FILEH); if (!o) { ERR(6); return INV; } s32 d = (s32)A(1); u32 m = A(3); o->pos = (m == 0 ? 0 : m == 1 ? o->pos : o->size) + d; if (A(2)) R32(A(2)) = 0; ERR(0); return o->pos; }
API(GetFileSize) { Obj* o = get(A(0), FILEH); if (!o) { ERR(6); return INV; } if (A(1)) R32(A(1)) = 0; return o->size; }
API(FlushFileBuffers) { Obj* o = get(A(0), FILEH); if (o) fflush(o->f); return 1; }
API(SetEndOfFile) { Obj* o = get(A(0), FILEH); if (!o) return 0; fflush(o->f);
#ifdef _WIN32
  _chsize(_fileno(o->f), (long)o->pos);
#else
  ftruncate(fileno(o->f), o->pos);
#endif
  o->size = o->pos; if (o->sv) o->sv = 2; return 1; }
API(GetFileAttributesA) { char p[600]; struct stat st; if (!k_path(p, S(A(0)), 0) || stat(p, &st)) { VLOG("нет %s", S(A(0))); ERR(2); return INV; } return st.st_mode & S_IFDIR ? 16 : 32; }
API(CreateDirectoryA) { char p[600]; struct stat st; if (!k_path(p, S(A(0)), 0)) return 0; if (!stat(p, &st)) { ERR(183); return 0; } k_path(p, S(A(0)), 1); return !MKDIR(p); }
API(RemoveDirectoryA) { return 1; }
API(GetFullPathNameA) { const char* s = S(A(0)); char t[300]; if (s[0] && s[1] == ':') snprintf(t, 300, "%s", s); else snprintf(t, 300, "C:\\XXL\\%s", s[0] == '\\' ? s + 1 : s); u32 n = (u32)strlen(t); if (n + 1 > A(1)) return n + 1; strcpy(S(A(2)), t); if (A(3)) { char* q = strrchr(t, '\\'); R32(A(3)) = q ? A(2) + (u32)(q + 1 - t) : 0; } return n; }
API(GetDiskFreeSpaceExA) { for (int i = 1; i < 4; i++) if (A(i)) { R32(A(i)) = 0x40000000; R32(A(i) + 4) = 0; } return 1; }
// ---- реестр, COM
API(RegOpenKeyA) { return 2; }
API(RegCreateKeyExA) { VLOG("реестр %s", S(A(1))); return 2; }
API(RegQueryValueExA) { return 2; }
API(RegCloseKey) { return 0; }
API(CoInitialize) { return 0; }
API(CoUninitialize) { return 0; }
API(CoCreateGuid) { static u32 n = 0x1234567; for (int i = 0; i < 4; i++) R32(A(0) + 4 * i) = n = n * 1664525 + 1013904223; return 0; }
API(CoTaskMemAlloc) { return galloc(A(0)); }
API(CoTaskMemFree) { gfree(A(0)); return 0; }
u32 snd_dmo_new(void);
API(CoCreateInstance) { u32 k = A(0); if (R32(k) == 0xef985e71) { if (A(4)) R32(A(4)) = snd_dmo_new(); return 0; } LOG("COM-объект {%08x-%04x-%04x}: нет", R32(k), R16(k + 4), R16(k + 6)); if (A(4)) R32(A(4)) = 0; return 0x80040154; }
