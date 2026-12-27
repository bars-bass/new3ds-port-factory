// Моды лежат в mods/ИМЯ: mod.txt (строки name=, about=, group=) и files/ с теми же путями, что у игры.
// Файлы игры не меняются: при открытии файла среда сначала смотрит во включённые моды. Список включённых – mods/on.txt.
// Дополнение (dlc=1) – отдельная кампания: её файлы видны, только когда она выбрана при запуске. До финала закрыто всё, кроме модов с always=1.
#include "mods.h"
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MKD(p) _mkdir(p)
#else
#define MKD(p) mkdir(p, 0777)
#endif
Mod mod_[MODS]; int mod_n, mods_own = 1; char rt_mods[256], rt_mods_rom[256];
static int cmp(const void* a, const void* b) { return strcmp(((const Mod*)a)->id, ((const Mod*)b)->id); }
static void line(char* s) { size_t n = strlen(s); while (n && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ')) s[--n] = 0; }
static void put(char* d, size_t n, const char* s) {        // обрезать по целой букве UTF-8
  size_t k = strlen(s); if (k >= n) { k = n - 1; while (k && (s[k] & 0xC0) == 0x80) k--; } memcpy(d, s, k); d[k] = 0; }
static int same(int a, int b) { return a == b || (*mod_[a].group && !strcmp(mod_[a].group, mod_[b].group)); }
#define VOICE "ru-voice"                                  // русские голоса: включаются строкой языка в игре, в меню модов их нет
static int seen(int i) { return !mod_[i].dlc && (mods_open || mod_[i].always) && strcmp(mod_[i].id, VOICE); }      // видно в меню
int mods_open; char mods_camp[48];
int mods_active(int i) { return mod_[i].on && seen(i); }
int mods_mem(void) { for (int i = 0; i < mod_n; i++) if (*mods_camp && !strcmp(mod_[i].id, mods_camp) && mod_[i].mem > 60 && mod_[i].mem <= 100) return mod_[i].mem; return 0; }
int mods_locked(void) { int n = 0; for (int i = 0; i < mod_n; i++) n += !mods_open && !mod_[i].always; return n; }
int mods_camps(int* r) { int n = 0; for (int i = 0; i < mod_n; i++) if (mod_[i].dlc && mods_open) r[n++] = i; return n; }
void mods_finish(void) { char p[400]; mods_open = 1; snprintf(p, sizeof p, "%s/open.txt", rt_mods); FILE* f = fopen(p, "w"); if (!f) { LOG("не записан %s", p); return; } fputs("Сюжет пройден, дополнения открыты\n", f); fclose(f); LOG("сюжет пройден: дополнения открыты"); }
void mods_save(void) {                                    // игра открывает SAVE/AOXXL.sav только как готовый файл (на ПК его кладёт установщик) и сама не создаёт: без него любая запись кончается ошибкой. Пустого ей хватает
  save_fix(); char p[300]; struct stat st; snprintf(p, sizeof p, "%s/SAVE", rt_save); MKD(p); snprintf(p, sizeof p, "%s/SAVE/AOXXL.sav", rt_save); if (!stat(p, &st)) return;
  FILE* f = fopen(p, "wb"); if (f) fclose(f); LOG(f ? "место для сохранений готово: %s" : "не создать %s", p); }
int mods_campaign(const char* id) {                       // сохранения кампании лежат рядом с обычными: save-ИМЯ
  int r[MODS], n = mods_camps(r); for (int i = 0; i < n; i++) if (!strcmp(mod_[r[i]].id, id)) { size_t k = strlen(rt_save); if (*mods_camp || k + strlen(id) + 2 > 256) return 0; strcpy(mods_camp, id); snprintf(rt_save + k, 256 - k, "-%s", id); MKD(rt_save); LOG("кампания %s, сохранения в %s", id, rt_save); return 1; }
  return 0; }
static void save(void) {
  char p[400]; snprintf(p, sizeof p, "%s/on.txt", rt_mods); FILE* f = fopen(p, "w"); if (!f) { LOG("не записан %s", p); return; }
  for (int i = 0; i < mod_n; i++) if (mod_[i].on) fprintf(f, "%s\n", mod_[i].id); fclose(f); }      // и закрытые замком: выбор игрока не стираем
static void scan_dir(const char* root) {
  char p[400], l[320]; DIR* d = opendir(root); struct dirent* e; struct stat st;
  while (d && (e = readdir(d))) {
    if (e->d_name[0] == '.' || e->d_name[0] == '+' || strlen(e->d_name) >= sizeof mod_[0].id) continue;
    int dup = 0; for (int i = 0; i < mod_n; i++) if (!strcmp(mod_[i].id, e->d_name)) dup = 1;
    if (dup) continue;
    snprintf(p, sizeof p, "%s/%s", root, e->d_name); if (stat(p, &st) || !(st.st_mode & S_IFDIR)) continue;
    if (mod_n == MODS) { LOG("модов больше %d, остальные не показаны", MODS); break; }
    Mod* m = &mod_[mod_n++]; memset(m, 0, sizeof *m); strcpy(m->id, e->d_name); put(m->name, sizeof m->name, m->id);
    strcat(p, "/mod.txt"); FILE* f = fopen(p, "r"); if (!f) continue;
    while (fgets(l, sizeof l, f)) { char* s = l; if (!memcmp(s, "\xEF\xBB\xBF", 3)) s += 3; line(s); if (!strncmp(s, "name=", 5)) put(m->name, sizeof m->name, s + 5); else if (!strncmp(s, "about=", 6)) put(m->about, sizeof m->about, s + 6); else if (!strncmp(s, "group=", 6)) put(m->group, sizeof m->group, s + 6); else if (!strncmp(s, "dlc=", 4)) m->dlc = s[4] == '1'; else if (!strncmp(s, "always=", 7)) m->always = s[7] == '1'; else if (!strncmp(s, "mem=", 4)) m->mem = atoi(s + 4); }
    fclose(f); }
  if (d) closedir(d); }
void mods_load(void) {
  char p[400], l[320]; struct stat st; mod_n = 0;
  scan_dir(rt_mods); if (*rt_mods_rom) scan_dir(rt_mods_rom);
  qsort(mod_, mod_n, sizeof *mod_, cmp); if (mods_own) cheats_list();
  snprintf(p, sizeof p, "%s/open.txt", rt_mods); mods_open = !stat(p, &st);
  if (!mods_open && *rt_mods_rom) { snprintf(p, sizeof p, "%s/open.txt", rt_mods_rom); mods_open = !stat(p, &st); }
  snprintf(p, sizeof p, "%s/on.txt", rt_mods); FILE* f = fopen(p, "r");
  if (!f && *rt_mods_rom) { snprintf(p, sizeof p, "%s/on.txt", rt_mods_rom); f = fopen(p, "r"); }
  if (f) { while (fgets(l, sizeof l, f)) { line(l); for (int i = 0; i < mod_n; i++) if (!strcmp(l, mod_[i].id) && !mod_[i].dlc) { int dup = 0; for (int k = 0; k < mod_n; k++) dup |= mod_[k].on && same(i, k); if (!dup) mod_[i].on = 1; } } fclose(f); }
  int on = 0; for (int i = 0; i < mod_n; i++) on += mods_active(i); LOG("модов %d, включено %d, %s", mod_n, on, mods_open ? "дополнения открыты" : "дополнения закрыты до финала"); }
int mods_path(char* out, int n, const char* id, const char* rel) {
  char p[600]; struct stat st;
  snprintf(p, sizeof p, "%s/%s/%s", rt_mods, id, rel);
  if (!stat(p, &st) && !(st.st_mode & S_IFDIR)) { snprintf(out, n, "%s", p); return 1; }
  if (*rt_mods_rom) {
    snprintf(p, sizeof p, "%s/%s/%s", rt_mods_rom, id, rel);
    if (!stat(p, &st) && !(st.st_mode & S_IFDIR)) { snprintf(out, n, "%s", p); return 1; }
  }
  return 0; }
static int has(char* out, int n, const char* id, const char* rel) {
  char p[600]; struct stat st;
  snprintf(p, sizeof p, "%s/%s/files/%s", rt_mods, id, rel);
  if (!stat(p, &st) && !(st.st_mode & S_IFDIR)) { snprintf(out, n, "%s", p); return 1; }
  if (*rt_mods_rom) {
    char up[300]; int k = 0; for (; rel[k] && k < 299; k++) up[k] = toupper((u8)rel[k]); up[k] = 0;
    snprintf(p, sizeof p, "%s/%s/files/%s", rt_mods_rom, id, up);
    if (!stat(p, &st) && !(st.st_mode & S_IFDIR)) { snprintf(out, n, "%s", p); return 1; }
  }
  return 0; }
void (*mods_level)(void);                                 // игра открывает файл уровня LVLnnn/LVLnn.KWN: на консоли – показать картинку загрузки
// Голоса выбирает строка языка в самой игре. В этом издании все пять языков – один и тот же русский текст с английской речью, поэтому строка 1 (стоит по умолчанию) – русские голоса, остальные – английские.
// lang – цифра языка в имени файла речи (SPEECH/1/1_WIN9.RWS) или длительностей (LVL001/01LLOC01.KWN); at – где она стоит
static int lang(const char* r, int at[2]) {
  size_t z = strlen(r); if (z >= 300) return -1; at[0] = at[1] = -1;
  for (size_t i = 0; i + 10 < z; i++) if (!strncasecmp(r + i, "/SPEECH/", 8) && r[i + 8] >= '0' && r[i + 8] < '5' && r[i + 9] == '/' && r[i + 10] == r[i + 8]) { at[0] = i + 8; at[1] = i + 10; return r[i + 8] - '0'; }
  if (z > 12 && r[z - 13] == '/' && r[z - 12] == '0' && r[z - 11] >= '0' && r[z - 11] < '5' && !strncasecmp(r + z - 10, "LLOC", 4)) { at[0] = z - 11; return r[z - 11] - '0'; } return -1; }
static int find1(char* out, int n, const char* rel, int l, const char* zero) {      // сначала кампания; при споре за файл побеждает мод, который ниже в списке
  if (*mods_camp && (has(out, n, mods_camp, rel) || zero && has(out, n, mods_camp, zero))) return 1;
  for (int i = mod_n - 1; i >= 0; i--) { if (*mod_[i].id == '+') continue; int v = !strcmp(mod_[i].id, VOICE); if (v ? l == 1 && has(out, n, mod_[i].id, zero) : mods_active(i) && has(out, n, mod_[i].id, rel)) return 1; } return 0; }
int mods_find(char* out, int n, const char* rel) {
#ifdef KAL_XXL2
  if (kal_open(out, n, rel)) return 1;                    // русский текст вместо английского (kal2.c)
#endif
  if (mods_level && strlen(rel) == 16 && !strncasecmp(rel, "LVL", 3) && !strncasecmp(rel + 7, "LVL", 3)) mods_level();
  mods_watch(); cheats_hook(); int at[2], l = lang(rel, at); char t[300]; if (l < 0) return find1(out, n, rel, l, 0);
  strcpy(t, rel); for (int i = 0; i < 2; i++) if (at[i] >= 0) t[at[i]] = '0'; return find1(out, n, rel, l, t); }
int mods_voice(void) { for (int i = 0; i < mod_n; i++) if (!strcmp(mod_[i].id, VOICE)) return 1; return 0; }
int mods_rows(int* first) { int r = 0; for (int i = 0; i < mod_n; i++) if (seen(i)) { int dup = 0; for (int k = 0; k < r; k++) dup |= same(first[k], i); if (!dup) first[r++] = i; } return r; }
int mods_cur(int first) { for (int i = 0; i < mod_n; i++) if (mods_active(i) && same(first, i)) return i; return -1; }
void mods_next(int first) { int c = mods_cur(first); for (int i = 0; i < mod_n; i++) if (same(first, i)) mod_[i].on = 0; for (int i = c + 1; i < mod_n; i++) if (seen(i) && same(first, i)) { mod_[i].on = 1; break; } save(); }
void mods_reset(void) { for (int i = 0; i < mod_n; i++) if (seen(i)) mod_[i].on = 0; save(); }
