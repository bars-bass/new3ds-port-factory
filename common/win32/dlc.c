// Дополнение: признак финала и кампания внутри игры. Адреса и поля хозяина игры сверены с кодом игры (обработчик «End level», 4FEB70) и с aoxxl_coop (лицензия MIT).
#include "mods.h"
#define YP R32(0x6621F4)
static int in(u32 a) { return a >= 0x400000 && !(a & 3) && a < 0x600000 + mem_total; }      // похоже на адрес игры: до конца загрузки там может быть мусор
// Состояние уровней – слово +14 блока сохранения: по два бита на уровень начиная с бита 3; 0 – закрыт, 1 и 2 – открыт, 3 – пройден. Тройку ставит только «End level» и код разработчиков.
// После уровня 6 игра сама переходит на уровень 8, это финальный ролик, а после уровней 1–5 – на 7. Поэтому сюжет пройден, когда тройки у всех шести: переход прямо на уровень (goto.txt) их не даёт.
#define DONE 0x7FF8u
#define CHEAT 0x24011980u                                  // +408 хозяина: введён код, открывающий все уровни. Прохождением не считается
void mods_watch(void) {                                    // зовётся при открытии файлов, а не каждый кадр: финал – это всегда загрузка уровня 8
  if (mods_open || !g_mem || !in(YP)) return; u32 gm = R32(YP + 0x8C); if (!in(gm) || R32(gm) != 0x627F6C) return; u32 b = R32(gm + 0x40), n = R16(gm + 0x6A); if (!in(b) || R32(gm + 0x408) == CHEAT) return;
  for (int i = 0; i < 6; i++) { u32 s = b + n * i; if (in(s) && (!i || R8(s + 8) == 1) && (R32(s + 0x14) & DONE) == DONE) { mods_finish(); return; } } }      // 0 – текущая игра, дальше пять записанных
// ---- кампания: девять глав стоят на участках уровней 2, 4 и 5, файлы участков лежат в пакете. Места и события – в dlc.txt пакета (его пишет story/build.py):
//   d УРОВЕНЬ номера...                отряды уровня, которые сами идут в бой (проверено на каждом);   c ГЛАВА УРОВЕНЬ УЧАСТОК x y z     начало главы;   e ВИД x y z [число]     событие последней главы
// Игра загружает уровень как обычно; дальше мы просим у неё нужный участок (поле +34 хозяина участков) и ставим героев на старт. Зоны и переходы самого уровня на это время гасим: они нарисованы под другое место.
enum { E_START, E_SQUAD, E_CRATE, E_CHECK, E_LAUREL, E_HELMETS, E_SWITCH, E_FINISH, E_BOSS, E_PATH, E_KINDS }; static const char* const en_[E_KINDS] = {"start", "squad", "crate", "checkpoint", "laurel", "helmets", "switch", "finish", "boss", "path"};
typedef struct { int k, n, on; float p[3]; u32 o; } Ev; typedef struct { int lv, sec, n; float at[3], low; Ev e[64]; } Ch; static Ch ch_[12]; static u8 don_[9][32]; static int dnn_[9], chn_, cur_, step_, wait_, again_; static float back_[3];
int (*dlc_film)(int n);
static float gf(u32 a) { float f; u32 v = R32(a); memcpy(&f, &v, 4); return f; }
static void pf(u32 a, float f) { u32 v; memcpy(&v, &f, 4); R32(a) = v; }
static void progress(int w) { char p[400]; snprintf(p, sizeof p, "%s/chapter.txt", rt_save); FILE* f = w ? save_open(p, 0) : fopen(p, "r"); if (!f) return; if (w) { fprintf(f, "%d\n", cur_); save_done(f, p, 1); return; } else if (fscanf(f, "%d", &cur_) != 1 || cur_ < 0 || cur_ > chn_) cur_ = 0; fclose(f); }
static void state(u32 gm, int w) {                        // шлемы, лавры, комбо и счётчики. Поля те же, что игра пишет в свой файл (5392B0), кроме пройденных уровней (+14): указатели и места героев не трогаем
  static const u8 f_[][2] = {{0x0C, 4}, {0x10, 4}, {0x18, 4}, {0x53, 8}, {0x5B, 1}, {0x68, 28}, {0x88, 4}, {0xCC, 11}, {0xD8, 8}};
  u32 b = in(gm) ? R32(gm + 0x40) : 0; if (!in(b) || R16(gm + 0x6A) != 224) return; u8 t[225]; char p[400]; snprintf(p, sizeof p, "%s/state.bin", rt_save); FILE* f = w ? save_open(p, 0) : fopen(p, "rb"); if (!f) return;
  if (w) { fwrite(M + b, 1, 224, f); save_done(f, p, 1); return; } if (fread(t, 1, 225, f) == 224) { for (u32 i = 0; i < sizeof f_ / 2; i++) memcpy(M + b + f_[i][0], t + f_[i][0], f_[i][1]); LOG("дополнение: шлемов %d, лавры и комбо возвращены", R32(b + 0x68)); } fclose(f); }
static void script(void) {
  static int done; if (done) return; done = 1; char p[400], l[200], w[24]; if (!mods_path(p, sizeof p, mods_camp, "dlc.txt")) { LOG("дополнение: нет %s/dlc.txt", mods_camp); return; } FILE* f = fopen(p, "r"); if (!f) { LOG("дополнение: нет %s", p); return; } Ch* c = 0;
  while (fgets(l, sizeof l, f)) { int n, a, b; float x, y, z; if (sscanf(l, "c %d %d %d %f %f %f", &n, &a, &b, &x, &y, &z) == 6 && chn_ < 12) { c = &ch_[chn_++]; c->lv = a; c->sec = b; c->at[0] = x; c->at[1] = y; c->at[2] = z; c->low = y; }
    else if (*l == 'd') { char* t = strtok(l + 1, " \n"); int v = t ? atoi(t) : 0; if (v > 0 && v < 9) while (dnn_[v] < 32 && (t = strtok(0, " \n"))) don_[v][dnn_[v]++] = atoi(t); }
    else if (c && c->n < 64 && (n = 0, sscanf(l, "e %23s %f %f %f %d", w, &x, &y, &z, &n) >= 4)) for (int k = 0; k < E_KINDS; k++) if (!strcmp(w, en_[k])) { Ev* e = &c->e[c->n++]; e->k = k; e->n = n; e->p[0] = x; e->p[1] = y; e->p[2] = z; if (y < c->low) c->low = y; } }
  fclose(f); progress(0); LOG("дополнение: глав %d, начинаем с %d", chn_, cur_ + 1); }
static u32 hero(int i) { u32 t = kal_obj(4, 12, 0); return t && i < 3 ? R32(t + 0x30 + 4 * i) : 0; }
static u32 leader(void) { u32 t = kal_obj(4, 12, 0); return t ? hero(R8(t + 0x2C)) : 0; }
static void place(u32 h, float x, float y, float z) {      // место героя и его узла: +40 своя матрица, +80 мировая
  if (!h) return; pf(h + 0x6C, x); pf(h + 0x70, y); pf(h + 0x74, z); u32 nd = R32(h + 0x10), m = nd ? R32(nd + 4) : 0; if (m) for (int i = 0x40; i <= 0x80; i += 0x40) { pf(m + i, x); pf(m + i + 4, y); pf(m + i + 8, z); } }
static void party(const float* p) { static const float d[3][2] = {{0, 0}, {-1.4f, -.4f}, {1.2f, -.6f}}; for (int i = 0; i < 3; i++) place(hero(i), p[0] + d[i][0], p[1] + .6f, p[2] + d[i][1]); memcpy(back_, p, 12); }
static void hush(u32 lm) {                                 // зоны уровня и переходы между участками молчат
  u32 n = R32(lm + 0x20); for (u32 i = 0; i < n && i < 32; i++) { u32 s = R32(R32(lm + 4) + 4 * i); if (s) R32(s + 0x14) = 0; }
  u32 d = R32(YP + 0x54); if (d && R32(d) == 0x62504C) for (int o = 0x2C; o <= 0x4C; o += 8) { u32 a = R32(d + o), k = R16(d + o + 4); for (u32 i = 0; i < k; i++) R8(a + 8 * i + 4) &= ~1; } }
static float d2(const float* a, u32 v) { float x = a[0] - gf(v), z = a[2] - gf(v + 8); return x * x + z * z; }
static void quiet(void) {                                  // сценарий самого уровня (ролики, двери, смена участка и героев) молчит: его сообщения уходят группе бонусов, а та отвечает «принято» и ничего не делает
  u32 e = R32(YP + 0x6C), nul = kal_obj(4, 48, 0); if (!e || !nul) return; u32 n = R16(e + 0x1C) + R16(e + 0x1E) + R16(e + 0x20), t = R32(e + 0x10), g = R32(e + 0xC); int k = 0;
  for (u32 i = 0; i < n; i++) for (u32 j = R8(g + 3 * i); j--; t += 4) { u32 o = R32(t); if (!in(o)) continue; u32 v = R32(o); if (v == 0x6256A0 || v == 0x627F6C || v == R32(R32(YP + 0x90)) || (v >= 0x624A00 && v < 0x625000) || v == 0x6266B0 || v == R32(R32(YP + 0x68))) R32(t) = nul, k++; }
  LOG("дополнение: сценарий уровня молчит, сообщений %d", k); }
// Отряды: игра уже создала их для своих участков. Берём готовый отряд с рядовыми врагами, переносим строй, зону боя, коробку включения и метки подкрепления к нашему месту, а число врагов ставим своё. Остальные отряды уровня спят.
#define SQ 64
static u32 sq_[SQ]; static int sqn_; static u32 mk_;       // mk_ – наши метки подкрепления
static void box(u32 a, const float* p, float r, float h) { for (int i = 0; i < 3; i++) { float d = i == 1 ? h : r; pf(a + 4 * i, p[i] + d); pf(a + 12 + 4 * i, p[i] - d); } }
static int fit(u32 s, int* put) { u32 n = R32(s + 0x14C), r = R32(s + 0x144); *put = 0; if (!n || n > 6) return 0; for (u32 i = 0; i < n; i++) { u32 c = R32(r + 0x1C * i + 4), v = c ? R32(c) : 0; if (v != 0x627BD0 && v != 0x627C30 && v != 0x627CC0) return 0; *put += R8(r + 0x1C * i + 0x10); } return *put >= 2 && *put <= 12; }
static void squads(Ctx* c, Ch* h) {
  static const float far_[3] = {0, -9000, 0}; sqn_ = 0; for (int i = 0; i < SQ; i++) { u32 s = kal_obj(4, 26, i); if (!s) break; if (R32(s) != 0x6266B0) continue; sq_[sqn_++] = s; if (R8(s + 0x152) & 2) kal_call(c, s, R32(R32(s) + 0x88), 0, 0, 0); box(s + 0x11C, far_, 1, 1); R8(s + 0x152) &= ~2; }
  if (!mk_) mk_ = galloc0(64 * 64); int m = 0; u8 used[SQ] = {0};
  for (;;) { Ev* e = 0; for (int i = 0; i < h->n; i++) if ((h->e[i].k == E_SQUAD || h->e[i].k == E_BOSS) && !h->e[i].on && (!e || h->e[i].n > e->n)) e = &h->e[i]; if (!e) break; e->on = 1;      // сначала самые большие: им нужны метки подкрепления
    int b = -1, bp = 0; float bs = -1; for (int i = 0; i < sqn_; i++) { int put; if (used[i] || !fit(sq_[i], &put)) continue; int nm = R32(sq_[i] + 0x64), r = 0; while (r < dnn_[h->lv] && don_[h->lv][r] != i) r++; float w = (r < dnn_[h->lv] ? 50 - r : 0) + (nm > 1 && e->n > put ? 100 : 0) - abs(put - (e->n > 6 ? 6 : e->n)); if (r == dnn_[h->lv]) w -= 90; if (b < 0 || w > bs) b = i, bs = w, bp = put; }
    if (b < 0) { LOG("дополнение: на место %.0f %.0f %.0f отряда не хватило", e->p[0], e->p[1], e->p[2]); continue; }
    used[b] = 1; u32 s = sq_[b], r = R32(s + 0x144), n = R32(s + 0x14C); e->o = s; float o[3]; u32 q = R32(s + 0x30); for (int i = 0; i < 3; i++) o[i] = gf(q + 0x30 + 4 * i);
    for (int w = 0; w < 2; w++) { u32 a = R32(s + 0x2C + 4 * w); for (int i = 0; i < 3; i++) pf(a + 0x30 + 4 * i, e->p[i]); } for (int i = 0; i < 3; i++) if (gf(s + 0x74 + 4 * i)) pf(s + 0x74 + 4 * i, e->p[i]);
    box(s + 0x104, e->p, 16, 10); box(s + 0x11C, e->p, 26, 12); int left = e->n; for (u32 i = 0; i < n; i++) { u32 a = r + 0x1C * i; int u = R8(a + 0x10); if (i) { R16(a + 0x18) = u; left -= u; } } int u = R8(r + 0x10); R16(r + 0x18) = left > u ? left : u;
    u32 nm = R32(s + 0x64), ms = R32(s + 0x5C); for (u32 i = 0; i < nm && m < 64; i++, m++) { u32 a = mk_ + 64 * m; float t = 6.283f * i / nm; { u32 q0 = R32(ms + 8 * i); for (int j = 0; j < 24; j += 4) R32(a + j) = R32(q0 + j); } pf(a, e->p[0] + 7 * sinf(t)); pf(a + 4, e->p[1] + .3f); pf(a + 8, e->p[2] + 7 * cosf(t)); R32(ms + 8 * i) = a; }
    LOG("дополнение: отряд %d на %.0f %.0f %.0f, врагов %d, сразу %d, меток %d", b, e->p[0], e->p[1], e->p[2], R16(r + 0x18), bp, nm); } }
// Сетка проходов главы (NN.pf, её пишет story/paths.py): по ней ходят враги и спутник. Узлы и связи берём у самой игры, наши у них только рамки, клетки и двери; лишние узлы уходят под землю.
static u32 gput(const u8* d, u32 n) { u32 a = galloc0(n + 3 & ~3); for (u32 i = 0; i < n; i++) R8(a + i) = d[i]; return a; }
static void graph(int ch) {
  static u32 old[2]; for (int i = 0; i < 2; i++) if (old[i]) gfree(old[i]), old[i] = 0; char nm[32], p[400]; snprintf(nm, sizeof nm, "%02d.pf", ch); if (!mods_path(p, sizeof p, mods_camp, nm)) { LOG("дополнение: нет %s/%s", mods_camp, nm); return; } FILE* f = fopen(p, "rb"); if (!f) { LOG("дополнение: нет %s", p); return; }
  fseek(f, 0, SEEK_END); u32 n = ftell(f); rewind(f); u8* d = malloc(n + 4); if (!d || fread(d, 1, n, f) != n || memcmp(d, "PF01", 4)) { fclose(f); free(d); LOG("дополнение: плохой %s", p); return; } fclose(f); u32 nn, nl, k, q = 12; memcpy(&nn, d + 4, 4); memcpy(&nl, d + 8, 4);
  u32 tab = old[0] = galloc0(4 * nl + 4); for (k = 0; k < nl; k++) R32(tab + 4 * k) = kal_obj(12, 2, k); if (!kal_obj(12, 16, nn - 1) || (nl && !kal_obj(12, 2, nl - 1))) { LOG("дополнение: в уровне мало узлов для %u и %u", nn, nl); free(d); return; }
  u32 g = old[1] = gput(d, n);                             // клетки и двери игра читает прямо отсюда
  for (k = 0; k < nn; k++) { u32 o = kal_obj(12, 16, k), c = 0; for (int i = 0; i < 6; i++) R32(o + 8 + 4 * i) = R32(g + q + 4 * i); R8(o + 0x28) = d[q + 24]; R8(o + 0x29) = d[q + 25]; R16(o + 0x30) = R16(g + q + 26); R32(o + 0x2C) = tab + 4 * R32(g + q + 28); c = (d[q + 24] * d[q + 25] + 1) / 2; R32(o + 0x24) = g + q + 32; q += 32 + (c + 3 & ~3); }
  for (; ; k++) { u32 o = kal_obj(12, 16, k); if (!o) break; pf(o + 12, -8999); pf(o + 24, -9000); R16(o + 0x30) = 0; }
  u32 nd = 0, dn = 0; for (u32 i = 0, z = q; i < nl; i++) { nd += R32(g + z + 4); z += 8 + 24 * R32(g + z + 4); } u32 dr = galloc0(0x38 * (nd + nl) + 4);      // перед дверями каждой связи пустая дверь: уходя с уровня, игра смотрит туда за числом дверей и отметкой своего блока, а нули значат «не освобождать»
  static u32 od; if (od) gfree(od); od = dr;
  for (u32 i = 0; i < nl; i++) { u32 t = kal_obj(12, 2, i), m = R32(g + q + 4); dn++; R8(t + 4) = 0; R32(t + 8) = kal_obj(12, 16, R32(g + q)); R32(t + 12) = ~0u; R32(t + 16) = dr + 0x38 * dn; R32(t + 20) = m; q += 8; for (u32 j = 0; j < m; j++, dn++, q += 24) for (int w = 0; w < 12; w++) R32(dr + 0x38 * dn + 4 + 4 * w) = R32(g + q + 4 * (w % 6)); }
  // Враг вне сетки получает номер узла -1, и игра читает таблицу узлов далеко за концом (сбой 14f851). Даём таблицу на все 65536 номеров: лишние показывают на первый узел.
  static u32 wide; if (!wide) wide = galloc0(0x40010); u32 pm = R32(YP + 0x64); if (wide && in(pm)) { u32 t = wide + 8, cnt = R32(pm + 0x10), o = R32(pm + 0xC), n0 = kal_obj(12, 16, 0); for (k = 0; k < 0x10000; k++) R32(t + 4 * k) = k < cnt ? R32(o + 4 * k) : n0; R32(pm + 0xC) = t; }
  LOG("дополнение: сетка проходов: узлов %u, связей %u, дверей %u", nn, nl, nd); free(d); }
// Рычаги, предметы и ящики. Рычаг берём у этого же участка; срабатывает от удара рядом. Кусты предметов (маяки) переносим к местам главы: ящики к ящикам, венки к венкам, шлемы вдоль дороги; лишнее уходит под землю.
static u32 frame(u32 o) { u32 n = R32(o + 0x10); n = in(n) ? R32(n + 4) : 0; return in(n) ? n : 0; }
static void put(u32 m, const float* p) { for (int i = 0x40; i <= 0x80; i += 0x40) for (int j = 0; j < 3; j++) pf(m + i + 4 * j, p[j]); }
static void hooks(Ch* h) {
  static const u8 K[] = {33, 45, 47, 60, 73, 77, 98, 102, 108, 111, 171, 173, 190}; float a[3], b[3]; memcpy(a, h->at, 12); memcpy(b, h->at, 12); for (int i = 0; i < h->n; i++) for (int j = 0; j < 3; j++) { float v = h->e[i].p[j]; if (v < a[j]) a[j] = v; if (v > b[j]) b[j] = v; }
  for (u32 q = 0; q < sizeof K; q++) for (int i = 0; ; i++) { u32 o = kal_obj(2, K[q], i), m; if (!o) break; if (!(m = frame(o))) continue; int ok = 1; for (int j = 0; j < 3; j++) { float v = gf(m + 0x80 + 4 * j); if (!(v > a[j] - 30 && v < b[j] + 30)) ok = 0; } if (ok) pf(m + 0x44, gf(m + 0x44) - 1000), pf(m + 0x84, gf(m + 0x84) - 1000); }      // чужие предметы посреди нашей локации
  int e = 0, k = 0; for (int i = 0; ; i++) { u32 o = kal_obj(2, 52, i), m; if (!o) break; if (!(m = frame(o))) continue; float v = gf(m + 0x84); if (!(v < -700 && v > -1200) || !in(R32(R32(o + 0x10) + 12))) continue; while (e < h->n && (h->e[e].k != E_SWITCH || h->e[e].on > 1)) e++; if (e == h->n) break; put(m, h->e[e].p); R32(o + 8) &= ~0x1Cu; h->e[e].o = o; k++; e++; }
  LOG("дополнение: рычагов %d", k); }
static void beacons(Ch* h) {
  static const float down[3] = {0, -900, 0}; u32 lm = R32(YP + 0x90), se = R32(R32(lm + 4) + 4 * R32(lm + 0x24)); int at[3] = {0}, cnt[4] = {0}, turn = 0;      // ящики, венки, шлемы и дорога
  for (u32 k = R32(se + 0x34), g = 0; in(k) && g < 200; k = R32(k + 4), g++) {
    u32 b = R32(k + 0x1C), n = R16(k + 0x24); int what = -1; if (!in(b) || n > 15) continue; for (u32 i = 0; i < n; i++) if (R32(b + 24 * i + 12)) { int id = R8(b + 24 * i + 0x12); what = id == 13 ? 1 : id == 3 || id == 4 ? what == 1 ? 1 : 0 : id >= 6 && id <= 12 ? what < 0 ? 2 : what : what; }
    const float* p = down; float q[3]; if (what >= 0) { int* i = &at[what]; for (; *i < h->n; ++*i) { int t = h->e[*i].k; if (what == 0 ? t == E_CRATE : what == 1 ? t == E_LAUREL : t == E_HELMETS || t == E_PATH || t == E_CHECK) break; } if (*i < h->n) p = h->e[(*i)++].p; else if (what != 2 && at[2] < h->n) { for (; at[2] < h->n && h->e[at[2]].k != E_PATH; at[2]++); if (at[2] < h->n) p = h->e[at[2]++].p; } }
    memcpy(q, p, 12); if (p != down) q[0] += turn++ & 1 ? 1.6f : -1.6f; int s = 0; for (u32 i = 0; i < n; i++) { u32 z = b + 24 * i, a = R32(z + 8), m = R32(z + 12), id = R8(z + 0x12); if (!in(a) || m > 64) continue; int box_ = id == 3 || id == 4, ok = p != down && (box_ || (id >= 6 && id <= 13));
      for (u32 j = 0; j < m; j++, s += ok) { float x = q[0], y = ok ? q[1] + (box_ ? 0 : .5f) : -900, w = q[2]; if (ok && s) { float t = 1.05f * s; int ring = 1 + (s - 1) / 6; x += 1.2f * ring * sinf(t); w += 1.2f * ring * cosf(t); } R16(a + 8 * j) = (s16)(x * 10); R16(a + 8 * j + 2) = (s16)(y * 10); R16(a + 8 * j + 4) = (s16)(w * 10); } }
    pf(k + 8, q[0]); pf(k + 12, q[1] + 1); pf(k + 16, q[2]); pf(k + 20, 3.f + 1.2f * (1 + s / 6)); cnt[what < 0 || p == down ? 3 : what]++; }
  LOG("дополнение: кустов с ящиками %d, с венками %d, со шлемами %d, убрано %d", cnt[0], cnt[1], cnt[2], cnt[3]); }
static int beaten(u32 s) { u32 r = R32(s + 0x144), n = R32(s + 0x14C); if (!(R8(s + 0x152) & 2)) return 0; for (u32 i = 0; i < n; i++, r += 0x1C) if (R8(r + 0x11) || R8(r + 0x14) || R8(r + 0x15) || (s16)R16(r + 0x18) > R16(r + 0x16)) return 0; return 1; }
static void setup(Ctx* c, Ch* h) { for (int i = 0; i < h->n; i++) h->e[i].on = 0, h->e[i].o = 0; quiet(); graph(h - ch_ + 1); squads(c, h); hooks(h); beacons(h); }
// Проверочная лента mods/tape.txt: «t секунды lx ly кнопки» – держать стик и кнопки, «s секунды имя» – снимок экрана (к имени добавится номер главы), «p секунды x y z» – поставить героев. Время идёт от старта главы, в каждой главе лента начинается сначала.
void (*dlc_shot)(const char* n); static float mt_; static u32 ms_;      // часы главы: чистое игровое время, без загрузок
static struct { float t; int x, y, b; char n[24]; float p[3]; } tp_[128]; static int tn_, bot_; static Pad pd_;
void dlc_init(void) {                                      // до того, как игра ищет геймпад: ленте он нужен
  char p[400], l[120]; snprintf(p, sizeof p, "%s/tape.txt", rt_mods); FILE* f = fopen(p, "r"); if (!f) return; pd_.pov = -1;
  while (tn_ < 128 && fgets(l, sizeof l, f)) { *tp_[tn_].n = 0; if (sscanf(l, "t %f %d %d %i", &tp_[tn_].t, &tp_[tn_].x, &tp_[tn_].y, &tp_[tn_].b) == 4 ? (pad_fake = &pd_, 1) : sscanf(l, "s %f %23s", &tp_[tn_].t, tp_[tn_].n) == 2) tn_++; else if (sscanf(l, "p %f %f %f %f", &tp_[tn_].t, tp_[tn_].p, tp_[tn_].p + 1, tp_[tn_].p + 2) == 4) *tp_[tn_].n = 1, tn_++; else if (sscanf(l, "b %d", &bot_) == 1 && bot_ >= 1000) pad_fake = &pd_; } fclose(f); }
static void tape(void) {
  static int i, ch; if (ch != cur_) ch = cur_, i = 0; while (i < tn_ && mt_ >= tp_[i].t) { if (*tp_[i].n == 1) party(tp_[i].p); else if (*tp_[i].n) { char n[40]; snprintf(n, sizeof n, "%s%d", tp_[i].n, cur_ + 1); if (dlc_shot) dlc_shot(n); } else { pd_.x = tp_[i].x; pd_.y = tp_[i].y; pd_.b = tp_[i].b; } i++; } }
static void bot(Ctx* c, Ch* h, u32 gm, u32 who) {                  // «b КЛАВИША» в ленте (1000 + номер – кнопка геймпада: на консоли игра слушает его) – проверка без человека: бессмертный герой сам встаёт к отрядам, рычагам и финишу и бьёт
  static int n; if (!bot_) return; static int hurt; { u32 hp = R32(gm + 0x40) + 0x50; if (R8(hp) < 15 && ++hurt % 5 == 1) LOG("герой ранен, раз: %d", hurt); R8(hp) = 15; } static u8 kk[256]; int on = ++n / 6 & 1; if (bot_ >= 1000) pd_.b = on << (bot_ - 1000); else key_fake = kk, kk[bot_ & 255] = on ? 0x80 : 0; if (n % 40) return; static const int O[] = {E_CHECK, E_SQUAD, E_SWITCH, E_BOSS, E_FINISH}; const Ev* t = 0; float b = 1e18f, z = gf(who + 0x74), x = gf(who + 0x6C);
  for (int i = 0; i < 5 && !t; i++) for (int j = 0; j < h->n; j++) { const Ev* e = &h->e[j]; if (e->k != O[i] || (e->k == E_CHECK ? e->on : e->k == E_FINISH ? 0 : !e->o || e->on > 1)) continue; float d = (e->p[0] - x) * (e->p[0] - x) + (e->p[2] - z) * (e->p[2] - z); if (d < b) b = d, t = e; }
  static const Ev* t0; static int tt; tt = t == t0 ? tt + 1 : 0; t0 = t; if (t && t->o && t->k != E_SWITCH && tt > 4 && (bot_ < 256 || bot_ >= 1000)) { u32 r = R32(t->o + 0x144); for (u32 i = 0; i < R32(t->o + 0x14C); i++, r += 0x1C) R16(r + 0x18) = R16(r + 0x16), R8(r + 0x14) = R8(r + 0x15) = 0; kal_call(c, t->o, R32(R32(t->o) + 0x80), 0, 0, 0); for (r = R32(t->o + 0x144); R8(r + 0x11); ) R8(r + 0x11) = 0; if (R32(t->o + 0x14C) > 1) R8(r + 0x2D) = 0; if (R32(t->o + 0x14C) > 2) R8(r + 0x49) = 0; r = R32(t->o + 0x144); for (u32 i = 0; i < R32(t->o + 0x14C); i++, r += 0x1C) R16(r + 0x18) = R16(r + 0x16); R8(t->o + 0x152) |= 2; tt = 0; return; }      // КЛАВИША меньше 256: не побил за десять проверок – отряд снимаем, важен ход главы
  if (t) { float p[3] = {t->p[0], t->p[1], t->p[2]}, k[3]; memcpy(k, back_, 12); u32 l; if (t->k == E_SQUAD || t->k == E_BOSS) { l = kal_call(c, t->o, R32(R32(t->o) + 0x30), 0, 0, 0); l = in(l) ? R32(l) : 0; u32 m = in(l) ? frame(l) : 0; if (m) p[0] = gf(m + 0x80), p[1] = gf(m + 0x84), p[2] = gf(m + 0x88); u32 w = frame(who); if (m && w) p[0] -= 1.1f * gf(w + 0x30), p[2] -= 1.1f * gf(w + 0x38); } float dx = p[0] - x, dz = p[2] - z; if (dx * dx + dz * dz > (t->k == E_SWITCH ? 2 : .2f) || n % 600 == 0) party(p); memcpy(back_, k, 12); } }
// Нижний экран: какая глава и что осталось сделать. Меняется строка – экран перерисуется.
char dlc_note[3][96]; int dlc_noted; static const char* const nm_[9] = {"Дача Особняков", "Гавань викингов", "Лондиниум", "Дом, который сводит с ума", "Пещера Зверя", "Дворец Клеопатры", "Олимпия", "Лас-Вегум", "Арена"};
static void note(const Ch* h) {
  static char old[3][96]; int a = 0, b = 0, r = 0, q = 0; for (int i = 0; i < h->n; i++) { const Ev* e = &h->e[i]; if (!e->o) continue; if (e->k == E_SWITCH) q++, r += e->on > 1; else b++, a += e->on > 1; }
  snprintf(dlc_note[0], 96, "Глава %d. %s", (int)(h - ch_) + 1, cur_ < 9 ? nm_[cur_] : ""); snprintf(dlc_note[1], 96, "Отряды: %d из %d", a, b); if (q) snprintf(dlc_note[2], 96, "Рычаги: %d из %d", r, q); else *dlc_note[2] = 0;
  if (memcmp(old, dlc_note, sizeof old)) memcpy(old, dlc_note, sizeof old), dlc_noted = 1; }
static int shown_ = -1, away_; static void film(int n) { if (dlc_film) dlc_film(n); ms_ = plat_us() / 1000; }
static void next(u32 gm) {                                 // глава пройдена: следующая, а после девятой – развязка, пир и меню
  LOG("дополнение: глава %d пройдена за %.0f с", cur_ + 1, mt_); cur_++; step_ = 0; mt_ = 0; if (cur_ >= chn_) { film(10); film(11); cur_ = 0; shown_ = -1; progress(1); R32(gm + 8) = 0; away_ = 1; LOG("дополнение пройдено"); return; }
  state(gm, 1); progress(1); R32(gm + 8) = ch_[cur_].lv; away_ = 1; }      // уровень грузим заново, даже тот же: иначе побитые отряды не оживут, а камера и герой останутся в прежнем состоянии
static void play(Ctx* c, Ch* h, u32 gm, u32 who) {
  float w[3] = {gf(who + 0x6C), gf(who + 0x70), gf(who + 0x74)}; u32 b = R32(gm + 0x40); if (in(b)) for (int i = 0; i < 3; i++) pf(b + 0x20 + 4 * i, back_[i]), pf(b + 0x2C + 4 * i, back_[i]);      // сюда игра вернёт героев после гибели
  u32 iv = R32(YP + 0x14); iv = in(iv) ? R32(iv + 0x1C) : 0; int hit = in(iv) && (R8(iv + 5) || R8(iv + 7)), left = 0; const Ev* fin = 0;
  for (int i = 0; i < h->n; i++) { Ev* e = &h->e[i]; float x = w[0] - e->p[0], y = w[1] - e->p[1], z = w[2] - e->p[2], d = x * x + z * z; if (y > 5 || y < -5) d = 1e9f;
    if (e->k == E_CHECK && !e->on && d < 20) { e->on = 1; memcpy(back_, e->p, 12); LOG("дополнение: точка возврата %.0f %.0f %.0f", back_[0], back_[1], back_[2]); }
    if ((e->k == E_SQUAD || e->k == E_BOSS) && e->o && e->on < 2 && beaten(e->o)) { e->on = 2; LOG("дополнение: отряд %d побеждён", i); }
    if (e->k == E_SWITCH && e->o && e->on < 2 && ((R32(e->o + 8) >> 2 & 7) || (d < 6 && hit))) { e->on = 2; if (!(R32(e->o + 8) >> 2 & 7)) kal_call(c, e->o, 0x53B610, 0, 0, 0); LOG("дополнение: рычаг %d", i); }
    if ((e->k == E_BOSS || e->k == E_SWITCH) && e->o && e->on < 2) left++; if (e->k == E_FINISH && d < 25) fin = e; }
  note(h); static int told; if (fin && !left) next(gm); else if (fin && !told) LOG("дополнение: финиш закрыт, осталось %d", left); told = !!fin; }
void dlc_tick(Ctx* c, int lv, u32 gm) {
  if (!*mods_camp) return; script(); if (cur_ >= chn_) return; Ch* h = &ch_[cur_]; int next = R32(gm + 8); if (away_) { if (lv > 0 && next >= 0) return; away_ = step_ = again_ = 0; }
  if (lv <= 0) { static int was; if (next > 0 && was <= 0 && cur_) state(gm, 0); was = next; step_ = again_ = 0; if (next > 0 && next != h->lv) { LOG("дополнение: глава %d, уровень %d вместо %d", cur_ + 1, h->lv, next); R32(gm + 8) = h->lv; } return; }
  if (lv != h->lv) { if (next < 0) R32(gm + 8) = h->lv; step_ = 0; return; }
  u32 lm = R32(YP + 0x90), who = leader(); if (!lm || !who) return; int sec = R32(lm + 0x24), busy = (int)R32(lm + 0x2C) != -2 || (int)R32(lm + 0x30) != -2;
  if (step_ == 0) { if (busy || sec < 0) { wait_ = 0; return; } if (++wait_ < 20) return; LOG("дополнение: глава %d, участок %d (сейчас %d)", cur_ + 1, h->sec, sec); if (sec != h->sec) R32(lm + 0x34) = h->sec; step_ = 1; wait_ = 0; return; }
  if (step_ == 1) { if (sec != h->sec || busy) return; hush(lm); step_ = 2; wait_ = 0; if (again_) { again_ = 0; hooks(h); beacons(h); float p[3]; memcpy(p, back_, 12); party(p); LOG("дополнение: снова у точки возврата"); return; }
    if (shown_ != cur_) { if (!cur_ && shown_ < 0) film(0); film(cur_ + 1); shown_ = cur_; mt_ = 0; } setup(c, h); party(h->at); LOG("дополнение: участок %d на месте, герои на старте %.1f %.1f %.1f", sec, h->at[0], h->at[1], h->at[2]); return; }
  if (sec != h->sec) { if (!busy && ++wait_ > 5) { R32(lm + 0x34) = h->sec; again_ = 1; step_ = 1; } return; }      // после гибели игра возвращает героев в первый участок
  { u32 now = plat_us() / 1000, d = now - ms_; ms_ = now; if (d < 200) mt_ += d / 1000.f; } tape(); bot(c, h, gm, who); hush(lm); float x = gf(who + 0x6C), y = gf(who + 0x70), z = gf(who + 0x74); if (rt_verbose && ++wait_ % 60 == 0) { u32 cs = R32(YP + 0x80), m = R32(R32(who + 0x10) + 4); LOG("герой %.2f %.2f %.2f, участок %d, сост. %02x %02x, удар %02x, здоровье %d/%d, флаги %x %x %x, хозяин %x, ролик %x, узел %.2f %.2f %.2f", x, y, z, sec, R8(who + 0x18), R8(who + 0x1A), R8(who + 0x135), R8(R32(gm + 0x40) + 0x50), R8(R32(gm + 0x40) + 0x51), R32(who + 0x390), R32(who + 0x3EC), R32(who + 0x3F0), R32(gm + 0x5C), R8(cs + 0xC), gf(m + 0x40), gf(m + 0x44), gf(m + 0x48)); u32 n = R32(cs + 0x14); for (u32 i = 0; i < n; i++) { u32 q = R32(R32(cs + 0x10) + 4 * i); if (q && R16(q + 0x20) & 1) LOG("   играет сцена %u из %u: флаги %x, +30 %x", i, n, R16(q + 0x20), R8(q + 0x30)); } }
  if (rt_verbose && wait_ % 60 == 0) for (int i = 0; i < h->n; i++) if (h->e[i].o && h->e[i].k != E_SWITCH) { u32 s = h->e[i].o, r = R32(s + 0x144); LOG("   отряд %d: фаза %d живых %d введено %d из %d флаги %x", i, (s8)R8(s + 0x154), R8(r + 0x11), R16(r + 0x16), R16(r + 0x18), R32(s + 0x150)); u32 l = kal_call(c, s, R32(R32(s) + 0x30), 0, 0, 0); if (d2(back_, s + 0x110) < 9000) for (u32 q = in(l) ? R32(l) : 0, k = 0; in(q) && k < 12; q = R32(q + 4), k++) { u32 nd = R32(q + 0x10), mm = in(nd) ? R32(nd + 4) : 0; if (in(mm)) LOG("      враг %x (%x) %.1f %.1f %.1f", q, R32(q), gf(mm + 0x40), gf(mm + 0x44), gf(mm + 0x48)); } }
  play(c, h, gm, who); if (y < h->low - 12) { LOG("дополнение: упали, возвращаем"); party(back_); } }
// Проверка хода главы на поддельных объектах (зовёт test_mods.c): точка возврата, отряд, рычаг, финиш, переход и конец дополнения.
static int fl_[8], fln_; static int fake_film(int n) { if (fln_ < 8) fl_[fln_++] = n; return 0; }
void dlc_test(Ctx* c, void (*ok)(const char*, int, int)) {
  Ch* sv = malloc(sizeof ch_); memcpy(sv, ch_, sizeof ch_); int n0 = chn_, c0 = cur_, s0 = shown_, a0 = away_; float b0[3]; memcpy(b0, back_, 12); int (*f0)(int) = dlc_film; dlc_film = fake_film; fln_ = 0; memset(ch_, 0, sizeof ch_); chn_ = 2; cur_ = 0; away_ = 0;
  Ch* h = ch_; h->lv = ch_[1].lv = 4; static const struct { int k; float x; } T[] = {{E_CHECK, 10}, {E_SQUAD, 20}, {E_SWITCH, 30}, {E_FINISH, 60}}; h->n = 4; for (int i = 0; i < 4; i++) h->e[i].k = T[i].k, h->e[i].p[0] = T[i].x;
  u32 gm = galloc0(0x100), b = galloc0(0x100), who = galloc0(0x200), sq = galloc0(0x200), r = galloc0(0x38), sw = galloc0(0x20), y0 = YP, yp = galloc0(0x100); YP = yp; R32(gm + 0x40) = b; R32(sq + 0x144) = r; R32(sq + 0x14C) = 2; h->e[1].o = sq; h->e[2].o = sw; R16(r + 0x18) = 3;
  play(c, h, gm, who); ok("вдали точка возврата не берётся", h->e[0].on, 0); pf(who + 0x6C, 9); pf(who + 0x70, 9); play(c, h, gm, who); ok("этажом выше тоже", h->e[0].on, 0); pf(who + 0x70, 0); play(c, h, gm, who); ok("рядом берётся", h->e[0].on, 1); play(c, h, gm, who); ok("игра вернёт героев сюда", (int)gf(b + 0x20) * 100 + (int)gf(b + 0x2C), 1010);
  ok("спящий отряд не побеждён", beaten(sq), 0); R8(sq + 0x152) = 2; R16(r + 0x16) = 2; ok("не все вышли", beaten(sq), 0); R16(r + 0x16) = 3; R8(r + 0x1C + 0x11) = 1; ok("командир ещё жив", beaten(sq), 0); R8(r + 0x1C + 0x11) = 0; play(c, h, gm, who); ok("отряд побеждён", h->e[1].on, 2);
  pf(who + 0x6C, 60); play(c, h, gm, who); ok("финиш закрыт, пока рычаг не тронут", cur_, 0); R32(sw + 8) = 1 << 2; play(c, h, gm, who); ok("рычаг и финиш: глава 2", cur_, 1); ok("уровень грузится заново", R32(gm + 8), 4); ok("на экране следующая не раньше загрузки", away_, 1);
  h = &ch_[1]; h->n = 1; h->e[0].k = E_FINISH; h->e[0].p[0] = 60; play(c, h, gm, who); ok("после последней – меню", R32(gm + 8), 0); ok("развязка и пир", fln_ == 2 && fl_[0] == 10 && fl_[1] == 11, 1); ok("дополнение начнётся с первой главы", cur_, 0);
  char p[400]; snprintf(p, sizeof p, "%s/chapter.txt", rt_save); remove(p); strcat(p, ".bak"); remove(p); memcpy(ch_, sv, sizeof ch_); free(sv); chn_ = n0; cur_ = c0; shown_ = s0; away_ = a0; memcpy(back_, b0, 12); dlc_film = f0; dlc_noted = 0; memset(dlc_note, 0, sizeof dlc_note); gfree(gm); gfree(b); gfree(who); gfree(sq); gfree(r); gfree(sw); gfree(yp); YP = y0; }
