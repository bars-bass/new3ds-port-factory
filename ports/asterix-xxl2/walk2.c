// Робот прохождения XXL 2 (проверка, -DKAL_TOUR -DKAL_WALK). Ходит через стены: героя переносит прямо к цели, но засчитывает всё сама игра.
// Цели берёт из условий уровня (12,142): walk_NN.txt готовит check/goals.py. Условие живо, пока включены его участок и все участки над ним (12,163, +24 бит 0).
// Смотрит, каких листьев не хватает, и делает нужное: входит в датчик, бьёт отряд или рычаг, встаёт на плиту. Чего не умеет – «помощь»: посылает сообщения условия сам и пишет об этом в журнал.
extern Pad* pad_fake; void film_snap(const char*); extern int kal_play; extern Ctx* rt_ctx; extern u32 mem_total; u64 plat_us(void);
typedef struct { char k, a; u8 cat, kind; u16 n, cls, idx; float p[3]; } Nd;      // k: L лист (n – сравнение), & и | – n веток
typedef struct { u16 at, cnt; u8 pr; char nm[45]; } Tr;
static Nd nd_[8000]; static Tr tr_[800]; static int ntr_, wlv_ = -1; static u8 fired_[12][800], tries_[12][800];
static struct { u32 fires, first, help, dead; } sum_;
static Pad wp_; static u32 wg_;
static float gw(u32 a) { float f; memcpy(&f, M + a, 4); return f; }
static u32 wcall(u32 self, u32 va, int n, u32 a, u32 b) { Ctx* c = rt_ctx; u32 r1 = c->r[1]; c->r[1] = self; u32 v = n == 2 ? rt_call(c, va, 2, a, b) : n ? rt_call(c, va, 1, a) : rt_call(c, va, 0); c->r[1] = r1; return v; }
static u32 wcls(u32 c, u32 k) { u32 C = at(at(YP2, 0x48), 4), K = OK_(C) ? R32(C + 12 * c) : 0; return OK_(K) ? K + 28 * k : 0; }
static u32 wobj(u32 c, u32 k, u32 n) { u32 K = wcls(c, k), b = K ? R32(K) : 0, z = K ? R16(K + 0x12) : 0; if (n >= z || !OK_(b)) return 0; if (R8(K + 0x18)) return b + R16(K + 0x16) * n; return R32(K + 8) >> 17 == 1 ? b : R32(b + 4 * n); }
static int widx(u32 c, u32 k, u32 p) { u32 K = wcls(c, k), b = K ? R32(K) : 0, s = K ? R16(K + 0x16) : 0; return s && R8(K + 0x18) && p >= b && p < b + s * (R16(K + 0x12)) ? (p - b) / s : -1; }
static void wload(int lv) {
  char p[80], l[200]; ntr_ = 0; wlv_ = lv; snprintf(p, sizeof p, GAME_DIR "/walk_%02d.txt", lv); FILE* f = fopen(p, "r"); if (!f) { LOG("робот: нет файла целей %s", p); return; } int n = 0;
  while (fgets(l, sizeof l, f) && n < 7999) { Nd* q = nd_ + n; int a, b, c, d, e; if (*l == 'T') { Tr* t = tr_ + ntr_; if (sscanf(l, "T %d %d %d %44s", &a, &b, &c, t->nm) < 3 || a != ntr_) { while (ntr_ < a && ntr_ < 799) tr_[ntr_++].cnt = 0; t = tr_ + ntr_; sscanf(l, "T %d %d %d %44s", &a, &b, &c, t->nm); } t->at = n; t->cnt = c; t->pr = b; ntr_++; continue; }
    if (*l == 'L') { char x; if (sscanf(l, "L %d %c %d %d %d %f %f %f %d", &a, &x, &b, &c, &d, q->p, q->p + 1, q->p + 2, &e) == 9) { q->k = 'L'; q->a = x; q->n = a; q->cat = b; q->cls = c; q->idx = d; q->kind = e; n++; } continue; }
    if (sscanf(l + 1, "%d", &a) == 1) { q->k = *l; q->n = a; n++; } }
  fclose(f); LOG("робот: уровень %d, условий %d, узлов %d", lv, ntr_, n); }
// ---- условия: 494690 игры – обход включённых участков; здесь то же самое, но со счётом сработавших
static void fire_(u32 t) { u32 e = R32(t + 8), n = R32(t + 0xC); for (; n--; e += 12) wcall(R32(e + 4), R32(R32(R32(e + 4)) + 0x18), 2, R32(e + 8) & 0xFFFF, e); }
static void note_(u32 t) { int i = widx(12, 142, t), lv = wlv_; sum_.fires++; if (i < 0 || i >= ntr_ || lv < 0 || lv > 11) return; if (!fired_[lv][i]) { sum_.first++; if (tr_[i].pr != 9) LOG("робот: сработало #%d %s", i, tr_[i].nm); } if (fired_[lv][i] < 250) fired_[lv][i]++; }
static void dom_(u32 d) {
  u32 n = R32(d + 0x18); for (u32 i = 0; i < n; i++) { u32 q = R32(R32(d + 0x10) + 4 * i); if (R8(q + 0x24) & 1) dom_(q); }
  n = R32(d + 0xC); for (u32 i = 0; i < n; i++) { u32 t = R32(R32(d + 4) + 4 * i), r = R32(t + 4); if ((u8)wcall(r, R32(R32(r) + 0x50), 0, 0, 0) != 1) continue; note_(t); fire_(t); r = R32(t + 4); wcall(r, R32(R32(r) + 0x4C), 0, 0, 0); if (R8(d + 0x24) & 8) break; } }
void f_00494690(Ctx* c) { u32 s = c->r[4]; dom_(c->r[1]); c->r[4] = s + 4; }
// ---- герой и предметы
static u32 walk_cam;                                      // камера мира – запоминает SYNC_ в kal2.c: нынешняя камера во время опроса кнопок бывает камерой надписей
static u32 wh_;                                          // герой: +C бит 2 – место берётся из кадра (ролик, поездка), иначе из +3F8; тех же мест в нём ещё восемь
static u32 whero(void) { u32 k = at(at(YP2, 0x80), 8), e = OK_(k) ? wcall(k, 0x402600, 0, 0, 0) : 0; e = OK_(e) ? R32(e) : 0; wh_ = e; u32 nd = at(e, 0x1C), f = at(nd, 4); return OK_(f) ? f : 0; }
static void wput(const float* p) { u32 f = whero(); if (!f) return; static const u16 P[] = {0x5C, 0x284, 0x2C8, 0x30C, 0x35C, 0x388, 0x3D4, 0x3E0, 0x3F8}; if (!(R32(wh_ + 12) & 2)) for (int i = 0; i < 9; i++) memcpy(M + wh_ + P[i], p, 12); memcpy(M + f + 64, p, 12); R32(f + 28) &= 0xfffdffff; wcall(0, 0x403ee0, 1, f, 0); }
static int wpos(u32 o, float* p) {                       // место предмета: первая ссылка на узел сцены (категория 11), у узла +4 кадр, у кадра +80 место в мире
  if (!OK_(o)) return 0; for (u32 i = 0x10; i < 0x68; i += 4) { u32 q = R32(o + i); if (!OK_(q)) continue; for (u32 k = 1; k < 36; k++) { u32 K = wcls(11, k), b = K ? R32(K) : 0, z = K ? R16(K + 0x12) : 0; if (!z) continue; int hit = 0;
      if (R8(K + 0x18)) hit = q >= b && q < b + R16(K + 0x16) * z; else if (R32(K + 8) >> 17 == 1) hit = q == b; else for (u32 j = 0; j < z && !hit; j++) hit = R32(b + 4 * j) == q;
      if (hit) { u32 f = R32(q + 4); if (!OK_(f)) break; memcpy(p, M + f + 128, 12); return 1; } } } return 0; }
static float d2(const float* a, const float* b) { float x = a[0] - b[0], z = a[2] - b[2]; return x * x + z * z; }
static u32 enemy_(const float* me, u32 sq, float r, float* p) {    // ближайший враг отряда sq (у врага +B4 – его отряд), 0 – любого
  static const u16 E[] = {228, 167, 244, 245, 247, 252, 265}; u32 best = 0; r *= r; for (int j = 0; j < 7; j++) { u32 K = wcls(2, E[j]), z = K ? R16(K + 0x12) : 0; if (z > 200) continue;
    for (u32 i = 0; i < z; i++) { u32 o = wobj(2, E[j], i), nd = at(o, 0x1C), f = at(nd, 4); if (!OK_(f) || (sq ? R32(o + 0xB4) != sq : !R32(o + 0xB4))) continue; float q[3]; memcpy(q, M + f + 64, 12); float d = d2(q, me); if (d < r) { r = d; best = o; memcpy(p, q, 12); } } } return best; }
static void wface(const float* me, const float* p) {      // джойстик в сторону цели: оси камеры RenderWare (+4 кадр, +50 вправо, +70 вперёд)
  u32 k = walk_cam, f = at(k, 4); if (!OK_(f)) return; float x = p[0] - me[0], z = p[2] - me[2], l = sqrtf(x * x + z * z) + .001f, rx = gw(f + 0x50), rz = gw(f + 0x58), ax = gw(f + 0x70), az = gw(f + 0x78), a = sqrtf(ax * ax + az * az) + .001f;
  wp_.x = (s32)(-(x * rx + z * rz) / l * 1000); wp_.y = (s32)(-(x * ax + z * az) / l / a * 1000); }
static void nudge_(u32 t) { static const s16 D[4][2] = {{0, -700}, {700, 0}, {0, 700}, {-700, 0}}; const s16* d = D[t / 150 & 3]; wp_.x = d[0]; wp_.y = d[1]; }      // топтаться на месте: стоящий герой не падает, и датчики его не видят
// ---- выбор цели
// проверка листа гасит событие (у данных вида 2 бит 0 байта +4) – возвращаем, иначе само условие игры события уже не увидит
static int live_(Nd* q) { u32 o = wobj(12, 140, q->n); if (!OK_(o)) return 0; u32 d[2] = {R32(o + 0xC), R32(o + 0x10)}; u8 b[2]; for (int i = 0; i < 2; i++) b[i] = OK_(d[i]) ? R8(d[i] + 4) : 0; int v = (u8)wcall(o, R32(R32(o) + 0x50), 0, 0, 0) == 1; for (int i = 0; i < 2; i++) if (OK_(d[i]) && (R32(d[i] + 0x10) >> 2 & 3) == 2) R8(d[i] + 4) = b[i]; return v; }
static Nd* todo_; static int see_(Nd** q) {               // 2 – уже верно, 1 – можем сделать сами (todo_ – первое дело), 0 – надо ждать другого
  Nd* m = (*q)++; if (m->k == 'L') { if (live_(m)) return 2; if (m->a == 'W' || m->a == 'U') return 0; if (!todo_) todo_ = m; return 1; }
  int all = 2, any = 0; Nd* first = todo_, *pick = 0; for (int i = 0; i < m->n; i++) { todo_ = first; int r = see_(q); if (r == 1 && !pick) pick = todo_; if (r < all) all = r; if (r > any) any = r; }
  todo_ = first ? first : pick; return m->k == '&' ? all : any; }
static int state_(int i) { Nd* q = nd_ + tr_[i].at; todo_ = 0; return see_(&q); }
static u16 act_[800]; static int nact_; static void acts_(u32 d) {
  if (!OK_(d) || !(R8(d + 0x24) & 1)) return; for (u32 i = 0; i < R32(d + 0x18); i++) acts_(R32(R32(d + 0x10) + 4 * i));
  for (u32 i = 0; i < R32(d + 0xC) && nact_ < 800; i++) { int k = widx(12, 142, R32(R32(d + 4) + 4 * i)); if (k >= 0 && k < ntr_ && tr_[k].cnt) act_[nact_++] = k; } }
// участок 0 включён всегда, а его места разбросаны по всему уровню: годятся только те, что рядом с местами загруженных участков, иначе герой окажется в пустоте
static float near_[256][3]; static int nnear_; static void nears_(void) {
  nnear_ = 0; for (int j = 0; j < nact_; j++) { Tr* t = tr_ + act_[j]; if (!strncmp(t->nm, "S00", 3)) continue; for (int k = 0; k < t->cnt && nnear_ < 256; k++) { Nd* q = nd_ + t->at + k; if (q->k == 'L' && q->cat == 12 && q->cls == 160) memcpy(near_[nnear_++], q->p, 12); } } }
static int near_ok(const float* p) { if (!nnear_) return 1; for (int i = 0; i < nnear_; i++) if (d2(p, near_[i]) < 25 * 25 && fabsf(p[1] - near_[i][1]) < 25) return 1; return 0; }
static int where_to(Nd* m, float* p) {
  if (m->cat == 12 && m->cls == 160) { memcpy(p, m->p, 12); return 1; }
  u32 o = wobj(m->cat, m->cls, m->idx); if (!OK_(o)) return 0;
  if (m->cat == 4 && m->cls == 24) { u32 q = R32(o + 0xBC); if (!OK_(q)) return 0; memcpy(p, M + q + 0x30, 12); return 1; }
  if (m->a == 'E') { u32 f = at(at(o, 0x1C), 4); if (!OK_(f)) return 0; memcpy(p, M + f + 64, 12); return 1; }
  return wpos(o, p); }
static int left_(u32 o) { return OK_(o) ? (int)wcall(o, 0x49cfd0, 1, 0, 0) : 0; }      // сколько врагов отряда осталось
static int cur_ = -1, clv_; static u32 ct_, st_t, cact_, idle_, dumped_; static float home_[3];
// ---- участок пройден: идём на следующий сами, через место появления игры (сообщение 203), – катапульты, лифты и канатки робот водить не умеет
static u32 alive_;      // с какого времени герой жив и игра идёт: сразу после гибели переходить нельзя, прежний участок ещё грузится, и игра встаёт навсегда (в самой игре так не бывает)
static u32 wpt_[128], nwpt_, seen_[12], tsec_, tcap_, jumps_; static void jump_(const char* why) {
  static const s8 NEXT[12] = {1, 2, 8, 4, 9, -1, 10, 11, 3, 6, 7, -1}; if (!nwpt_) for (u32 a = 0x650000; a < 0x600000 + mem_total - 0x140 && nwpt_ < 128; a += 4) if (R32(a) == 0x5FF848) { u32 l = R32(a + 0x120), g = OK_(l) ? R32(l + 0x120) : 0; if (OK_(g) && R32(g + 4) == wg_) wpt_[nwpt_++] = a; }
  int rest = 0; char b[200]; int l = 0; b[0] = 0; for (int j = 0; j < nact_; j++) if (!tr_[act_[j]].pr && !fired_[wlv_][act_[j]]) { rest++; if (l < 150) l += snprintf(b + l, 200 - l, " #%d", act_[j]); }
  int lv = wlv_; u32 best = 0; for (; lv > 0 && !best; lv = lv == wlv_ || !best ? NEXT[lv] : lv) { int bs = 99; for (u32 i = 0; i < nwpt_; i++) { int L = R32(R32(wpt_[i] + 0x120) + 0x124), S = R32(wpt_[i] + 0x124); if (L == lv && S > 0 && S < 32 && !(seen_[lv] >> S & 1) && S < bs) { bs = S; best = wpt_[i]; } } if (best) break; }
  LOG("робот: УЧАСТОК %d:%d окончен (%s), осталось %d:%s", wlv_, (int)R32(wg_ + 0x74), why, rest, b); tsec_ = plat_us() / 1000; if (!best) { LOG("робот: все участки пройдены"); plat_exit(0); return; }
  int S = R32(best + 0x124); seen_[lv] |= 1u << S; jumps_++; LOG("робот: ПЕРЕХОД %d:%d", lv, S); cur_ = -1; idle_ = 0; wcall(best, 0x40FED0, 2, 0x203, 0); }
static void help2(void) {                                 // дел нет, а сюжет стоит: берём условие, которому мешает то, чего робот не умеет или не смог
  int best = -1, bs = 1 << 30; static u32 dry_; u32 now = plat_us() / 1000; for (int j = 0; j < nact_; j++) { int i = act_[j]; Tr* t = tr_ + i; if (t->pr || fired_[wlv_][i]) continue; int bad = 0, s = state_(i); for (int k = 0; k < t->cnt; k++) { Nd* q = nd_ + t->at + k; if (q->k == 'L' && !live_(q)) bad += q->a == 'U' ? 1 : q->a == 'W' ? 30 : tries_[wlv_][i] >= 2 ? 2 : 9; } if (s == 2) continue; if (bad < bs) { bs = bad; best = i; } }
  if (best < 0) { if (now - alive_ > 8000) jump_("дел нет"); return; } if ( bs >= 30 && now - dry_ < 12000) { static int k; if (k++ < 12) for (int j = 0, n = 0; j < nact_ && n < 14; j++) { Tr* t = tr_ + act_[j]; if (t->pr || fired_[wlv_][act_[j]]) continue; char b[160]; int l = 0; b[0] = 0; for (int k = 0; k < t->cnt && l < 120; k++) { Nd* q = nd_ + t->at + k; if (q->k == 'L' && !live_(q)) l += snprintf(b + l, 160 - l, " %c %d:%d:%d", q->a, q->cat, q->cls, q->idx); } n++; LOG("робот: стоит #%d %s –%s", act_[j], t->nm, b); } return; }
  dry_ = now; sum_.help++; LOG("робот: ПОМОЩЬ #%d %s", best, tr_[best].nm); u32 t = wobj(12, 142, best); note_(t); fire_(t); }
static int boss_alive(void);
static void pick_(const float* me) {
  nact_ = 0; u32 root = at(at(YP2, 0x90), 0xC); acts_(root); nears_(); { static u32 was; u32 h = wlv_; for (u32 i = 0; OK_(root) && i < R32(root + 0x18); i++) h = h * 2 + (R8(R32(R32(root + 0x10) + 4 * i) + 0x24) & 1); if (h != was) { was = h; memset(tries_[wlv_], 0, 800); char b[80]; int n = 0; for (u32 i = 0; OK_(root) && i < R32(root + 0x18) && n < 70; i++) if (R8(R32(R32(root + 0x10) + 4 * i) + 0x24) & 1) n += snprintf(b + n, 80 - n, " %u", i); LOG("робот: включены участки%s, условий %d, герой %.0f %.0f %.0f", b, nact_, me[0], me[1], me[2]); } } int best = -1; float bs = 1e9f; int ba = boss_alive(); for (int j = 0; j < nact_; j++) { int i = act_[j], pr = tr_[i].pr, f = fired_[wlv_][i], t = tries_[wlv_][i]; if (pr == 9 || pr == 2 || t >= 2 || f >= (pr == 0 ? 1 : pr == 1 ? 3 : 2)) continue; if (ba && (strstr(tr_[i].nm, "video") || strstr(tr_[i].nm, "Niveau") || strstr(tr_[i].nm, "sortie") || strstr(tr_[i].nm, "telepherique"))) continue; if (state_(i) != 1 || !todo_) continue; float p[3], s = pr * 100 + t * 40 + f * 70; if (!where_to(todo_, p)) { if (todo_->a != 'Q') continue; } else if (!strncmp(tr_[i].nm, "S00", 3) && !near_ok(p)) continue; else s += fminf(sqrtf(d2(p, me)), 80) * .5f; if (s < bs) { bs = s; best = i; } }
  u32 ms = plat_us() / 1000; if (best < 0) { if (!idle_) { idle_ = ms; LOG("робот: дел нет, жду (включено условий %d)", nact_); } if (ms - idle_ > 10000) { idle_ = ms - 5000; help2(); } return; }
  idle_ = 0; cur_ = best; clv_ = wlv_; ct_ = st_t = ms; cact_ = 0; memcpy(home_, me, 12); state_(best); LOG("робот: цель #%d %s – %c %d:%d:%d", best, tr_[best].nm, todo_->a, todo_->cat, todo_->cls, todo_->idx); }
static void done_(const char* w) { if (w) { if (tries_[clv_][cur_] < 250) tries_[clv_][cur_]++; LOG("робот: не вышло #%d %s – %s", cur_, tr_[cur_].nm, w); } cur_ = -1; st_t = plat_us() / 1000; }
// ---- босс: рычаг включает ловушку, герой стоит на ней приманкой, босс падает (состояние 12), герой запрыгивает (13…) и бьёт
u32 boss_obj(void); static u32 btm_, bst_, bhit_, bdead_; static int lure_, bwas_ = -1, bhp_ = 9;
static int boss_alive(void) { u32 b = boss_obj(); if (wlv_ < 8 || !OK_(b) || !OK_(R32(b + 64))) return 0; int st = R8(b + 1824), hp = R8(b + 1812); return st != 255 && st != 19 && hp > 0 && hp <= 9; }
static int boss_fight(const float* me) {
  u32 b = boss_obj(), ms = plat_us() / 1000; if (!boss_alive()) { bwas_ = -1; bdead_ = 0; bhp_ = 9; bhit_ = 0; return 0; }
  int st = R8(b + 1824), hp = R8(b + 1812);
  if (hp < bhp_) { if (bhp_ < 9) bdead_ |= 1u << lure_; bhp_ = hp; } else if (hp > bhp_) { bdead_ = 0; bhp_ = hp; }
  float q[3], L[12][3], W[8][3], e[3]; int nl = 0, nw = 0; u32 f = R32(R32(b + 64) + 4); memcpy(q, M + f + 64, 12); tsec_ = ms;
  for (int i = 0; i < 6; i++) if (wpos(wobj(2, 261, i), L[nl])) nl++; if (wlv_ == 9) for (int i = 0; i < 4; i++) if (wpos(wobj(2, 233, i), L[nl])) nl++;
  u32 Kl = wcls(2, 52), zl = Kl ? R16(Kl + 0x12) : 0; for (u32 i = 0; i < zl && nw < 8; i++) { float p[3]; if (wpos(wobj(2, 52, i), p) && p[1] > q[1] - 1.5f && p[1] < q[1] + 5.f) memcpy(W[nw++], p, 12); }
  if (d2(q, me) > 60 * 60) return 0;      // ещё не в арене: ведут обычные цели
  if (st != bwas_) { u32 hn = R32(b + 76), hf = OK_(hn) ? R32(hn + 4) : 0; float g[3] = {0}; if (OK_(hf)) memcpy(g, M + hf + 128, 12); LOG("робот: босс состояние %d (было %d), жизнь %d, место %.1f %.1f %.1f, захват %.1f %.1f %.1f (r=%.1f), герой %.1f %.1f %.1f, рычагов %d", st, bwas_, hp, q[0], q[1], q[2], g[0], g[1], g[2], gw(b + 568), me[0], me[1], me[2], nw); bwas_ = st; bst_ = ms; if (st >= 11) bhit_ = 0; }
  u32 t = ms - bst_; float d = d2(q, me), l = sqrtf(d) + .01f;
  if (st >= 12 && st <= 16) {      // упал: к точке захвата (b+76), пробуем захват; если держит – меняем героя и бьём слабое место
    u32 hn = R32(b + 76), hf = OK_(hn) ? R32(hn + 4) : 0, wn = R32(b + 132), wf = OK_(wn) ? R32(wn + 4) : 0;
    float g[3], wp[3]; if (OK_(hf)) memcpy(g, M + hf + 128, 12); else memcpy(g, q, 12);
    if (OK_(wf)) memcpy(wp, M + wf + 128, 12); else memcpy(wp, q, 12);
    if (st == 12) {
      if (R32(b + 100)) return 1;      // герой уже зацепился и прыгает на босса – не мешаем wput/кнопками!
      if (d2(g, me) > 1.5f || t % 1200 < 60) { memcpy(e, g, 12); e[1] = (t / 2400 & 1) ? g[1] : q[1] + .3f; wput(e); }
      wface(me, q); static const u32 B[4] = {PB_X, PB_B, PB_Y, PB_A}; wp_.b = (t / 150 & 1) ? B[t / 1200 & 3] : 0;
    } else if (st == 15) {
      if (R32(b + 100) == wh_ && t % 1500 < 150) wp_.b = 1 << 7;
      else {
        float dx = wp[0] - q[0], dz = wp[2] - q[2], dl = sqrtf(dx * dx + dz * dz) + .01f;
        float aim[3] = {wp[0] + dx / dl * 1.1f, q[1] + .3f, wp[2] + dz / dl * 1.1f};
        if (d2(aim, me) > 2.2f || t < 150) wput(aim);
        wface(me, wp);
        u32 cyc = t % 900;
        if (wp[1] > q[1] + 1.6f && (t / 2700 & 1)) wp_.b = cyc < 140 ? PB_B : (cyc > 220 && cyc < 450 ? PB_A : 0);
        else wp_.b = ms / 130 & 1 ? (ms / 520 & 1 ? PB_Y : PB_A) : 0;
      }
    } else { wp_.x = wp_.y = 0; wp_.b = ms / 130 & 1 ? PB_A : 0; } return 1; }
  if (st == 11 || st >= 17) return 1;
  if (st == 6) { wp_.b = t / 260 & 1 ? PB_B : 0; nudge_(t); return 1; }      // ударная волна босса: перепрыгиваем
  if (wlv_ != 9 && !nw) return 0;      // рычаги ещё не подняты – даём сработать обычным целям арены
  if (!nl) { nudge_(t); return 1; }
  if (bdead_ == (1u << nl) - 1) bdead_ = 0;
  // если босс уже под целой ловушкой – бьём ближайший поднятый рычаг, потом отходим ждать падения
  int on = -1; for (int i = 0; i < nl; i++) if (!(bdead_ >> i & 1) && d2(q, L[i]) < 3.5f * 3.5f) { on = i; break; }
  if (on >= 0 && !bhit_) { lure_ = on; bhit_ = ms; LOG("робот: босс под ловушкой %d (%.1f м) – бьём рычаг", on, sqrtf(d2(q, L[on]))); }
  if (bhit_) {
    u32 hc = ms - bhit_;
    if (hc < 2200 && nw) {
      float bd = 1e9f, w[3]; int k = -1; for (int i = 0; i < nw; i++) { float x = d2(W[i], L[lure_]); if (x < bd) { bd = x; k = i; memcpy(w, W[i], 12); } }
      if (k >= 0) {
        float dx = q[0] - w[0], dz = q[2] - w[2], dl = sqrtf(dx * dx + dz * dz) + .01f;
        memcpy(e, w, 12); e[0] += dx / dl * .6f; e[2] += dz / dl * .6f; e[1] = w[1] + .35f;
        if (hc < 140 || fabsf(me[1] - w[1]) > 1.5f || d2(e, me) > 1.2f) wput(e); else { wface(me, w); wp_.b = hc / 140 & 1 ? PB_A : 0; }
        return 1; } }
    if (hc < 5500) {
      if (hc < 2350 || me[1] < q[1] - 1.f) { int safe = (lure_ + 1) % nl; memcpy(e, L[safe], 12); e[1] = q[1] + .5f; wput(e); }
      nudge_(t); return 1; }
    bhit_ = 0; btm_ = ms; bdead_ |= 1u << lure_; if (bdead_ == (1u << nl) - 1) bdead_ = 0;
    for (int s = 0; s < nl; s++) { lure_ = (lure_ + 1) % nl; if (!(bdead_ >> lure_ & 1)) break; } }
  u32 c = ms - btm_; if (!btm_ || c > 20000 || (bdead_ >> lure_ & 1)) { btm_ = ms; c = 0; for (int s = 0; s < nl; s++) { lure_ = (lure_ + 1) % nl; if (!(bdead_ >> lure_ & 1)) break; } LOG("робот: приманка у ловушки %d: %.1f %.1f %.1f, босс в %.1f, состояние %d", lure_, L[lure_][0], L[lure_][1], L[lure_][2], l, st); }
  if (d2(L[lure_], me) > 4 || fabsf(me[1] - q[1]) > 3 || c < 200) { memcpy(e, L[lure_], 12); e[1] = e[1] > q[1] + 4.f ? q[1] + .5f : e[1] + .5f; wput(e); } nudge_(t); return 1; }
static void walk2(int play) {
  static u32 t0, tsnap, tlv, tsum; static int nsnap, frame; u32 ms = plat_us() / 1000; frame++; pad_fake = &wp_; memset(&wp_, 0, sizeof wp_); wp_.pov = -1; if (!t0) t0 = ms;
  if (ms - tsnap > 12000 && nsnap < 300) { tsnap = ms; char nm[24]; snprintf(nm, sizeof nm, "walk_%03d", nsnap++); film_snap(nm); }
  if (!wg_ || R32(wg_) != 0x5FF8E8) { static u32 ts; wg_ = 0; if (ms - ts > 2000) { ts = ms; for (u32 a = 0x650000; a < 0x600000 + mem_total - 0x140 && !wg_; a += 4) if (R32(a) == 0x5FF8E8 && OK_(R32(a + 0x5C))) wg_ = a; if (wg_) LOG("робот: менеджер игры %X", wg_); } }
  int lv = wg_ ? (int)R32(wg_ + 0x6C) : -1, st = wg_ ? R8(wg_ + 0x109) : 0; if (st != 8) alive_ = ms; { static int was = -9; if (lv * 256 + st != was) { if (was >> 8 != lv) tlv = ms; was = lv * 256 + st; LOG("робот: уровень %d, состояние %d", lv, st); if (st == 9) sum_.dead++; } }
  if (ms - tsum > 60000) { tsum = ms; int a = 0, b = 0; if (wlv_ > 0 && wlv_ < 12) for (int i = 0; i < ntr_; i++) if (tr_[i].cnt && tr_[i].pr != 9) { a++; b += fired_[wlv_][i] > 0; } LOG("робот: %u мин, уровень %d: сработало %d из %d, всего впервые %u, помощи %u, гибелей %u, переходов %u", (ms - t0) / 60000, wlv_, b, a, sum_.first, sum_.help, sum_.dead, jumps_); void k_objects(void); k_objects(); }
  { static int w = -9; int q = at(at(at(R32(YP2), 8), 0x70), 0x64); if (q != w) { w = q; LOG("робот: окно %d", q); } }
  int press = ms % 700 < 120; { static u32 tm; if (play || st != 8) tm = ms; if (ms - tm > 10000) play = 1; }      // окно 3 бывает и посреди игры (бой у башни), не только в меню
  if (wg_ && lv > 0 && lv < 12) { static int sq = -1; int S = R32(wg_ + 0x74), q = lv * 64 + S; if (q != sq) { sq = q; tsec_ = ms; if (S == -2) S = 1; if (S > 0 && S < 32) seen_[lv] |= 1u << S; tcap_ = ms; LOG("робот: участок %d:%d", lv, S); } } if (!play || lv < 1 || lv > 11 || st != 8) { wp_.b = press; cur_ = -1; st_t = ms; return; }
  if (lv != wlv_) { wload(lv); cur_ = -1; } if (ms - tlv < 3000 || !ntr_) return;
  u32 f = whero(); if (!f) return; float me[3]; memcpy(me, M + (R32(wh_ + 12) & 2 ? f + 64 : wh_ + 0x3F8), 12);
  { static u32 tr; if (!(R32(wh_ + 12) & 2)) tr = ms; else { static u32 tq; if (ms - tr > 1500 && ms - tr < 20000) st_t = ms, cur_ = -1; if (ms - tr > 20000 && ms - tq > 30000) { tq = ms; LOG("робот: герой занят уже %u с, признаки %X, место %.1f %.1f %.1f", (ms - tr) / 1000, R32(wh_ + 12), me[0], me[1], me[2]); } if (ms - tr < 20000) { wp_.b = ms - tr > 8000 && press; return; } } }      // герой занят роликом или едет – ждём
  { static u32 fw; if (sum_.first != fw) { fw = sum_.first; tsec_ = ms; } } if (ms - alive_ > 8000 && (ms - tsec_ > 240000 || ms - tcap_ > 900000)) { tcap_ = ms; jump_("вышло время"); return; } if (boss_fight(me)) { cur_ = -1; st_t = ms; return; } if (cur_ < 0) { if (ms - st_t > 700) pick_(me); return; }
  if (clv_ != wlv_) { cur_ = -1; return; } static int f0; if (st_t == ct_ && !cact_) f0 = fired_[wlv_][cur_]; if (fired_[wlv_][cur_] > f0) { done_(0); return; }
  int s = state_(cur_); Nd* m = todo_; if (s == 2) { if (ms - ct_ > 8000) done_("верно, но не срабатывает"); return; } static u32 tb; if (s == 0 || !m) { if (ms - tb > 6000) { LOG("робот: отложено #%d %s – ждёт другого", cur_, tr_[cur_].nm); if (tries_[clv_][cur_] < 250) tries_[clv_][cur_]++; done_(0); } return; } tb = ms;
  u32 key = (u32)(m - nd_) + 1; if (key != cact_) { cact_ = key; st_t = ms; if (ms == ct_) st_t++; } u32 t = ms - st_t, lim = m->a == 'K' || m->a == 'E' ? 60000 : m->a == 'R' ? 25000 : m->a == 'B' ? 14000 : m->a == 'H' || m->a == 'C' ? 12000 : m->a == 'D' ? 8000 : 5500; float p[3], e[3];
  if (t > lim) { done_("время вышло"); return; } if (m->a == 'Q') { if (t % 2000 < 200) { e[0] = home_[0]; e[1] = home_[1] + .3f; e[2] = home_[2]; wput(e); } return; } if (!where_to(m, p)) { done_("нет места"); return; }
  switch (m->a) {
    case 'I': case 'O': { u32 c = t % 1800; memcpy(e, p, 12); if (m->kind & 3 && (m->kind & 3) == 2) { static const float S[6][3] = {{-.8f}, {.8f}, {0, 0, -.8f}, {0, 0, .8f}, {0, .8f, 0}, {0, -.8f, 0}}; if (c < 1200) { const float* o = S[c / 100 % 6]; for (int i = 0; i < 3; i++) e[i] += o[i]; wput(e); } }
      else if (c < 120) wput(e); else if (m->a == 'O' && c > 900 && c < 1000) { memcpy(e, home_, 12); e[1] += .3f; wput(e); } nudge_(t); break; }
    case 'P': if (t % 3000 < 150) { memcpy(e, p, 12); e[1] += .7f; wput(e); } else nudge_(t); break;
    case 'D': { u32 c = t % 3500; if (c < 150) { memcpy(e, p, 12); e[1] += .6f; wput(e); } else if (c > 500 && c < 750) wp_.b = 1 << 7; else nudge_(t); break; }
    case 'C': { u32 c = t % 2800; if (c < 150) { memcpy(e, p, 12); e[1] += .6f; wput(e); } else if (t > 5500 && t < 5750) wp_.b = 1 << 7; else { wface(me, p); nudge_(t); static const u32 B[4] = {PB_X, PB_A, PB_Y, PB_B}; wp_.b = (c / 160 & 1) ? B[c / 700 & 3] : 0; } break; }
    case 'B': { u32 c = t % 3400, a = t / 3400 & 3; memcpy(e, p, 12); e[a & 1 ? 0 : 2] += a & 2 ? 1.4f : -1.4f; e[1] += .3f; if (c < 180) wput(e); else { wface(me, p); wp_.b = c > 250 && c < 2900 ? PB_X : 0; } break; }
    case 'R': { float q[3]; u32 o = enemy_(me, 0, 50, q); if (!o) { if (t % 3000 < 150) { memcpy(e, p, 12); e[1] += .5f; wput(e); } nudge_(t); break; }
      u32 c = t % 3600; if (c < 1600) { float d = d2(q, me); if (d > 4 && c % 800 < 120) { float l_ = sqrtf(d) + .01f; memcpy(e, q, 12); e[0] += (me[0] - q[0]) / l_ * 1.1f; e[2] += (me[2] - q[2]) / l_ * 1.1f; e[1] += .2f; wput(e); } else { wface(me, q); wp_.b = c < 500 ? (c / 130 & 1 ? PB_Y : 0) : (c / 140 & 1 ? PB_X : 0); } }
      else { wface(me, p); wp_.b = c < 2600 ? PB_X : (c / 130 & 1 ? PB_A : 0); } break; }
    case 'N': if (t % 3000 < 150) { memcpy(e, p, 12); e[0] += 1.5f; e[1] += .5f; wput(e); } else nudge_(t); break;
    case 'H': { u32 c = t % 1800, a = t / 1800 & 3; memcpy(e, p, 12); e[a & 1 ? 0 : 2] += a & 2 ? 1.3f : -1.3f; e[1] += .3f; if (t > 5400 && t < 5620) wp_.b = 1 << 7; else if (c < 150) wput(e); else { if (c < 500) wface(me, p); if (c > 350) wp_.b = c / 150 & 1 ? (c > 1200 ? PB_Y : PB_A) : 0; } break; }
    case 'K': case 'E': { float q[3]; u32 o = m->a == 'E' ? wobj(m->cat, m->cls, m->idx) : enemy_(me, wobj(4, 24, m->idx), 60, q); if (m->a == 'E') memcpy(q, p, 12); static u32 tl; static int l0; int l = m->cat == 4 ? left_(wobj(4, 24, m->idx)) : 0; if (ms - tl > 5000) { tl = ms; LOG("робот: отряд %d, осталось %d, рядом враг %X, расстояние %.1f, герой %.1f %.1f %.1f", m->idx, l, o, o ? sqrtf(d2(q, me)) : -1, me[0], me[1], me[2]); }
      static u32 tn; if (l != l0) { l0 = l; if (l) st_t = ms; } if (o || t < 200) tn = ms; if (ms - tn > 9000) { done_("врагов нет"); break; } if (!o) { if (t % 2500 < 150) { memcpy(e, p, 12); e[1] += .5f; wput(e); } break; }
      float d = d2(q, me); if ((d > 6 || fabsf(q[1] - me[1]) > 2) && t % 1000 < 100) { memcpy(e, q, 12); float l_ = sqrtf(d); e[0] += (me[0] - q[0]) / l_ * 1.2f; e[2] += (me[2] - q[2]) / l_ * 1.2f; e[1] += .2f; wput(e); } else { wface(me, q); if (d < 2) wp_.x /= 3, wp_.y /= 3; u32 ph = t / 6000 % 4; wp_.b = (t > 12000 && t % 12000 < 160) ? (1 << 7) : (ms / 130 & 1 ? (ph == 3 ? PB_X : ms / 1040 % 4 == 3 ? PB_Y : PB_A) : 0); if (d > 1.6f * 1.6f && t % 1500 < 40) { float l_ = sqrtf(d); memcpy(e, q, 12); e[0] += (me[0] - q[0]) / l_; e[2] += (me[2] - q[2]) / l_; e[1] += .1f; wput(e); } } break; } } }
