// Сохранения, которые переживают обрыв. Запись идёт в ФАЙЛ.tmp, после закрытия прошлый файл становится ФАЙЛ.bak, а новый встаёт на его место.
// Где бы ни села батарея, на карте остаётся целый старый или целый новый файл. Недоделанное разбирает save_fix при запуске.
#include "rt.h"
#include "mods.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#ifdef _WIN32
#include <io.h>
#define fsync _commit
#endif
extern char rt_save[]; int save_cut;                      // проверка: на каком шаге «села батарея»; 0 – никогда
static long size_(const char* p) { struct stat st; return stat(p, &st) ? -1 : (long)st.st_size; }
static int copy_(const char* from, FILE* b) { FILE* a = fopen(from, "rb"); if (!a) return 1; static u8 bf[4096]; size_t n; int ok = 1; while ((n = fread(bf, 1, sizeof bf, a))) ok &= fwrite(bf, 1, n, b) == n; fclose(a); rewind(b); return ok; }
FILE* save_open(const char* path, const char* old) {      // old – откуда взять прежнее содержимое, 0 – начать пустым
  char t[620]; snprintf(t, sizeof t, "%s.tmp", path); FILE* f = fopen(t, "wb+"); if (f && old && !copy_(old, f)) { fclose(f); remove(t); return 0; } return f; }
int save_done(FILE* f, const char* path, int changed) {   // 1 – новое сохранение на месте; 0 – осталось старое
  char t[620], b[620]; snprintf(t, sizeof t, "%s.tmp", path); snprintf(b, sizeof b, "%s.bak", path);
  if (save_cut == 1) { fclose(f); return 0; }
  int bad = fflush(f) || ferror(f) || fsync(fileno(f)); bad |= fclose(f) != 0; if (!changed) { remove(t); return 1; }
  if (bad) { LOG("сохранение не записалось, осталось прежнее: %s", path); remove(t); return 0; }
  if (save_cut == 2) return 0;
  if (size_(path) >= 0) { remove(b); if (save_cut == 3) return 0; if (rename(path, b)) goto over; }      // даже пустой: по копии save_fix видит, что новый файл уже записан целиком
  if (save_cut == 4) return 0;
  if (rename(t, path)) goto over;
  LOG("сохранено: %s, %ld байт", path, size_(path)); return 1;
over: { FILE* q = fopen(path, "wb+"); int ok = q && copy_(t, q) && !fflush(q) && !fsync(fileno(q)); if (q) fclose(q); if (ok) remove(t); LOG("сохранение: замена не вышла, записано поверх: %s, %s", path, ok ? "верно" : "ОШИБКА"); return ok; } }      // файл держит ещё кто-то: пишем как раньше
static void fix_(const char* dir) {
  char n[32][64], p[620], q[620]; int k = 0; DIR* d = opendir(dir); if (!d) return; struct dirent* e;
  while (k < 32 && (e = readdir(d))) { size_t l = strlen(e->d_name); if (l > 4 && l < 64 && (!strcmp(e->d_name + l - 4, ".tmp") || !strcmp(e->d_name + l - 4, ".bak"))) strcpy(n[k++], e->d_name); } closedir(d);
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < k; i++) { size_t l = strlen(n[i]); int tmp = !strcmp(n[i] + l - 4, ".tmp"); if (tmp == pass) continue;
    snprintf(p, sizeof p, "%s/%s", dir, n[i]); snprintf(q, sizeof q, "%s/%.*s", dir, (int)l - 4, n[i]); long z = size_(q);
    if (tmp) { char b[640]; snprintf(b, sizeof b, "%s.bak", q); if (z < 0 && size_(b) >= 0) { int r = rename(p, q); LOG("сохранение дописано после обрыва: %s, %s", q, r ? "ОШИБКА" : "верно"); } else { remove(p); LOG("недописанное сохранение убрано: %s", p); } }      // основной файл пропадает только после того, как новый записан целиком
    else if (!size_(p)) remove(p);                       // пустая копия не нужна, а XXL 2 из-за лишнего файла в папке не может убрать её и ждёт вечно
    else if (z <= 0) { FILE* f = fopen(q, "wb+"); int r = f && copy_(p, f); if (f) { fflush(f); fsync(fileno(f)); fclose(f); } LOG("сохранение взято из копии: %s, %s", q, r ? "верно" : "ОШИБКА"); } } }
void save_fix(void) { char p[300]; fix_(rt_save); snprintf(p, sizeof p, "%s/SAVE", rt_save); fix_(p); }
