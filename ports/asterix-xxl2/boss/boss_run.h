// Подключение кода боссов к программе ПК: вызовы в обе стороны, создание объектов, запись пяти классов в игру.
static int in_bool(u32 va) { int l = 0, h = sizeof bool_ / 4 - 1; while (l <= h) { int m = (l + h) >> 1; if (bool_[m] == va) return 1; if (bool_[m] < va) l = m + 1; else h = m - 1; } return 0; }
static void vcall(u32 va) {
  if (va >= 0x400000) { pc_(va, in_bool(va), 6, ARGS_); return; }
  int l = 0, h = sizeof own_ / sizeof *own_ - 1; while (l <= h) { int m = (l + h) >> 1; if (own_[m].va == va) { own_[m].f(); return; } if (own_[m].va < va) l = m + 1; else h = m - 1; }
  if (va >= 0x1000 && va < 0x1100) { aot_call(cx, va); return; }
  LOG("босс: вызов неизвестного адреса %x", va); rt_die(cx, "босс: нет такой функции"); }
static u32 stk_;
static void boss_init(void) {                            // данные PS2 и таблицы функций – в память игры, один раз
  if (stk_) return;
  DB = galloc(sizeof seg_ + 16); DB = (DB + 15) & ~15u; memcpy(M + DB, seg_, sizeof seg_);
  for (int i = 0; i < NCLS; i++) { VT[i] = galloc(4 * cls_[i].m); memcpy(M + VT[i], cls_[i].vt, 4 * cls_[i].m); }
  stk_ = galloc(0x10000); G(sp) = ((stk_ + 0xfff0) & ~15u); LOG("боссы: %u функций, данные %u байт", (u32)(sizeof own_ / sizeof *own_), (u32)sizeof seg_); }
// вход из программы ПК: this – ecx, доводы – в стеке; сохраняемые регистры PS2 бережёт сам переведённый код
static void enter_(Ctx* c, void (*f)(void), u32 n, Ctx** old) { boss_init(); *old = cx; cx = c; u32 e = c->r[4]; G(a0) = X(c->r[1]); for (u32 i = 0; i < n && i < 7; i++) G(a1 + i) = X(R32(e + 4 + 4 * i)); }
#define WRAP(c, f, n, fl) do { Ctx* o_; enter_(c, f, n, &o_); u64 sp_ = G(sp); f(); G(sp) = sp_; if (!o_) { u64 v_ = G(v0); PROBE; G(v0) = v_; } if (fl) { c->x[c->t & (FXN - 1)] = F(0); c->t++; } else c->r[0] = (u32)G(v0); cx = o_; c->r[4] += 4 + 4 * (n); } while (0)
#ifdef KAL_TOUR
static void where_(const char* s, u32 k, u32 d) { char b[400]; int n = 0; u32 e = cx->r[4]; for (int i = 0; i < 160 && n < 330; i++) { u32 v = R32(e + 4 * i); if (v > 0x401000u && v < 0x5d2000u) n += snprintf(b + n, sizeof b - n, " %x", v); } LOG("%s %u:%s", s, k, b);
  if (d) for (int j = -64; j < 64; j += 32) LOG("  %x: %x %x %x %x %x %x %x %x", d + j, R32(d + j), R32(d + j + 4), R32(d + j + 8), R32(d + j + 12), R32(d + j + 16), R32(d + j + 20), R32(d + j + 24), R32(d + j + 28)); }
#endif
static void desc_(void) {                                // место 15: описание свойства. ПК: +4 функция, +8 довод, +C номер; PS2: +4 {сдвиг, -1, функция}, +10 довод, +14 номер
  u32 d = (u32)G(a1), q = stk_ + 16; LOG1("босс: свойство спрошено");
#ifdef KAL_TOUR
  where_("описание свойства", R32(d + 12), d);
#endif
  u64 k = G(a1); memset(M + q, 0, 32); R32(q) = R32(d); R32(q + 20) = R32(d + 12); G(a1) = q; b_32e2d0(); G(a1) = k;
  if (R32(q + 12)) { R32(d + 4) = R32(q + 12); R32(d + 8) = R32(q + 16); } }
#ifdef KAL_TOUR
static u32 boss_; u32 boss_obj(void) { return boss_; }                                        // проба: состояние босса раз в секунду и при каждой смене
u32 boss_dead_;
static void probe_(void) { if (!boss_) return; boss_dead_ = R8(boss_ + 1824) == 19; static u32 t, w; u32 v = R8(boss_ + 1824) | R32(boss_ + 1816) << 8 | (R32(boss_ + 624) & 0x7fff) << 16, n = plat_us() / 1000; if (v == w && n - t < 2000) return; if (v == w && n - t < 10000) return; w = v; t = n;
  float h[3] = {0}, b[3] = {0}; u32 g = R32(0x651074u), q = g ? R32(g + 128) : 0, k = q ? R32(q + 8) : 0; Ctx* c = cx;
  if (k) { u32 r1 = c->r[1]; c->r[1] = k; u32 e = rt_call(c, 0x402600, 0); c->r[1] = r1; e = e ? R32(e) : 0; if (e && R32(e + 28)) memcpy(h, M + R32(R32(e + 28) + 4) + 64, 12); } if (R32(boss_ + 64)) memcpy(b, M + R32(R32(boss_ + 64) + 4) + 64, 12);
  LOG("босс: состояние %u, сторона %u, фаза %x/%x, флаги %x, жизнь %u, клетка %u:%u, место %.1f %.1f %.1f, герой %.1f %.1f %.1f", R8(boss_ + 1824), R32(boss_ + 1816), R32(boss_ + 624), R32(boss_ + 628), R32(boss_ + 620), R8(boss_ + 1812), R8(boss_ + 304), R8(boss_ + 305), b[0], b[1], b[2], h[0], h[1], h[2]); }
// «помощь» для проверки: boss.txt – пары СЕКУНДА:СОСТОЯНИЕ от начала боя; 99 – удар по слабому месту, как в 32D348 (жизнь – 1, панель, состояние 17)
static void st_(u32 n) { u32 o = R8(boss_ + 1824), tb = R32(boss_ + 0x71C);
  if (o != 255) { G(a0) = X(boss_); G(a1) = 0; G(a2) = 2; G(a3) = n; G(t9) = X(tb + o * 12); b_22c220(); }
  R8(boss_ + 1824) = n; G(a0) = X(boss_); G(a1) = 0; G(a2) = 1; G(a3) = o; G(t9) = X(tb + n * 12); b_22c220(); }
static void put_(u32 fr, const float* p) { if (!fr) return; memcpy(M + fr + 64, p, 12); R32(fr + 28) &= 0xfffdffff; pc_(0x403ee0, 0, 1, (const u32[]){fr}); }
static float P[40][3];
static void help_(void) { static int T[40], S[40], n = -1, i, hb = -1, hh = -1; static u32 t0; if (!boss_ || R8(boss_ + 1824) == 255) return; u32 ms = plat_us() / 1000;
  if (n < 0) { n = 0; t0 = ms; FILE* f = fopen(GAME_DIR "/boss.txt", "r"); if (f) { char w_[80]; while (n < 40 && fscanf(f, "%79s", w_) == 1 && sscanf(w_, "%d:%d:%f:%f:%f", &T[n], &S[n], P[n], P[n] + 1, P[n] + 2) >= 2) n++; fclose(f); } LOG("помощь: шагов %d", n); }
  // 97:x:y:z – держать босса в этом месте (ловушка), 96:x:y:z – держать там героя (выход к друиду, безопасное место), 95 и 94 – отпустить босса и героя
  if (hb >= 0 && R32(boss_ + 64)) { put_(R32(R32(boss_ + 64) + 4), P[hb]); memcpy(M + boss_ + 0x138, P[hb], 12); }
  { static u32 tp; static float was[3]; u32 g = R32(R32(0x651074u) + 128), k = R32(g + 8); if (k) { Ctx* c = cx; u32 r1 = c->r[1]; c->r[1] = k; u32 e = rt_call(c, 0x402600, 0); c->r[1] = r1; e = e ? R32(e) : 0; if (e && R32(e + 28)) { u32 fr = R32(R32(e + 28) + 4); float* q = (float*)(M + fr + 64); if (ms - tp > 700 && (q[0] - was[0]) * (q[0] - was[0]) + (q[1] - was[1]) * (q[1] - was[1]) + (q[2] - was[2]) * (q[2] - was[2]) > .5f) { tp = ms; memcpy(was, q, 12); LOG("герой: %.1f %.1f %.1f", q[0], q[1], q[2]); } if (hh >= 0) put_(fr, P[hh]); } } }
  if (i >= n || ms - t0 < (u32)T[i] * 1000 || S[i] == 99 && R8(boss_ + 1824) > 1) return; u32 k = S[i++];      // удар – только когда босс стоит: из прыжка он в игре невозможен
  if (k >= 94 && k <= 97) { LOG("помощь: %s", k == 97 ? "босс на ловушку" : k == 96 ? "герой на место" : k == 95 ? "босса отпустить" : "героя отпустить"); if (k & 1) hb = k == 97 ? i - 1 : -1; else hh = k == 96 ? i - 1 : -1; return; }
  LOG("помощь: %s %u, было %u, жизнь %u", k == 99 ? "удар" : "состояние", k, R8(boss_ + 1824), R8(boss_ + 1812));
  if (k == 99) { R8(boss_ + 1812)--; G(a0) = X(R32(R32(0x651074u) + 128)); panel_(60); k = 17; } st_(k); }
#define PROBE (probe_(), help_())
#else
#define PROBE
#endif
static u32 mem_(Ctx* c, u32 n) { G(a0) = n; pc_(0x4015a0, 0, 1, (const u32[]){n}); return (u32)G(v0); }
static void del_(u32 p) { pc_(0x4015e0, 0, 1, (const u32[]){p}); }
#ifdef KAL_TOUR
static void seen_(u32 k, u32 v) { static u32 w[8], on; k -= 100; if (on >> k & 1 && w[k] == v) return; on |= 1 << k; w[k] = v; LOG("свойство босса %u: %u", k + 100, v); }
#define SEEN(k, v) seen_(k, v)
#else
#define SEEN(k, v)
#endif
static u32 vt_abs(void) { return 0; }
static void ctor_(int i, u32 p) { G(a0) = X(p); vcall(cls_[i].ctor); }
static void dtor_(int i, u32 p) { G(a0) = X(p); G(a1) = 0; vcall(cls_[i].dtor); }
static void boss_new(Ctx* c, int i) { boss_init(); Ctx* o = cx; cx = c; u32 p = mem_(c, cls_[i].size); if (p) ctor_(i, p); c->r[0] = p; cx = o; c->r[4] += 4; }
static void boss_many(Ctx* c, int i) {                   // (число, u16* шаг): перед массивом – слово с числом, как у ПК
  boss_init(); Ctx* o = cx; cx = c; u32 e = c->r[4], n = R32(e + 4), out = R32(e + 8), z = cls_[i].size; if (out) R16(out) = z;
  u32 p = mem_(c, n * z + 4); if (p) { R32(p) = n; p += 4; for (u32 k = 0; k < n; k++) ctor_(i, p + k * z); } LOG("боссы: %s, штук %u", cls_[i].n, n);
#ifdef KAL_TOUR
  if (i == 3) boss_ = p;
#endif
  c->r[0] = p; cx = o; c->r[4] = e + 4; }
static void boss_dtor(Ctx* c, int i) {                   // место 0 таблицы: флаг 1 – освободить, 2 – массив
  boss_init(); Ctx* o = cx; cx = c; u32 e = c->r[4], p = c->r[1], fl = R32(e + 4);
  if (fl & 2) { u32 n = R32(p - 4); for (u32 k = n; k--;) dtor_(i, p + k * cls_[i].size); p -= 4; } else dtor_(i, p);
  if (fl & 1) del_(p); c->r[0] = p; cx = o; c->r[4] = e + 8; }
void x_f_00534a40(Ctx*); void f_00534a40(Ctx* c) {       // запись класса «ловушка босса» – следом записываем сами классы боссов
  x_f_00534a40(c); boss_init();
  for (int i = 0; i < NCLS; i++) { u32 nm = gstr(cls_[i].n), o = galloc0(16), b = 0x1000 + 16 * i; u32 r1 = c->r[1]; c->r[1] = o; rt_call(c, 0x496f10, 8, cls_[i].k, cls_[i].id, cls_[i].cnt, b + 4, 0x407530, b + 8, 0x407590, nm); c->r[1] = r1; }
  LOG("боссы: классы записаны"); }
