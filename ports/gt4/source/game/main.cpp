#ifdef __3DS__
// Gran Turismo 4 на New 3DS. Данные – sdmc:/3ds/gt4, их готовит gt4head (pack, convert) из своего образа.
#include "hud.h"
#include "music.h"
#include "model.h"
#include "anim.h"
#include "effects.h"
#include "race.h"
#include "port_updater.h"
#include "gt4r/race/car_pose.h"
#include "gt4r/race/drive_camera.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <malloc.h>
#include <map>
#include <memory>
#include <set>
#include <sys/stat.h>
#include <unistd.h>
#define DIR_ "sdmc:/3ds/gt4/"         // сохранение, журнал, проверки
static std::string g_data = DIR_;     // данные игры: папка на карте, а если её нет – внутри самой CIA
extern "C" { u32 __stacksize__ = 256 * 1024; u32 __ctru_heap_size = 24 << 20; }
namespace race = gt4r::race;
#define XFER (GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8))
static C3D_RenderTarget *g_top, *g_bot;
static FILE* g_log;
#define LOG(...) do { if (g_log) fprintf(g_log, __VA_ARGS__), fflush(g_log); } while (0)
struct Item { std::string label, name; int places = 6, ps = 0, kg = 0; float pace() const { return ps > 0 && kg > 0 ? std::log(float(ps) / float(kg)) : -2.0f; } };
static Music g_music;
static std::vector<Item> g_courses, g_cars;
static std::map<std::string, double> g_records;
struct Choice { int course = 0, car = 0, rivals = 5, laps = 2, automatic = 1; } g_pick;
// Куда уходит время процессора в кадре: миллисекунды по частям, среднее; печатается в журнал проверки.
enum { T_LOGIC, T_SKY, T_CARS, T_COURSE, T_LATE, T_HUD, T_BOTTOM, T_END, T_COUNT };
static float g_part[T_COUNT];
static u64 g_mark;
static void mark(int k) { const u64 t = svcGetSystemTick(); if (k >= 0) g_part[k] += (float(double(t - g_mark) / CPU_TICKS_PER_MSEC) - g_part[k]) * 0.05f; g_mark = t; }
struct Test { int every = 0, shots = 0, view = 1, taken = 0, frames = 0, laps = 0, again = 0; } g_test; // autotest.txt: КАДРОВ СНИМКОВ ВИД КРУГОВ ПОВТОРОВ

// Кнопки: настоящие плюс сценарий проверки keys.txt («кадр длительность маска_hex стик_x» в строке; кадры – от запуска).
struct Pad { u32 down = 0, held = 0, rep = 0; int x = 0; } g_pad;
struct Press { int at, len; u32 keys; int x; };
static std::vector<Press> g_script;
static void read_pad() {
    static int frame = 0;
    hidScanInput();
    circlePosition c;
    hidCircleRead(&c);
    g_pad = {hidKeysDown(), hidKeysHeld(), hidKeysDownRepeat(), c.dx};
    for (const Press& p : g_script) {
        if (frame == p.at) g_pad.down |= p.keys, g_pad.rep |= p.keys;
        if (frame >= p.at && frame < p.at + p.len) g_pad.held |= p.keys, g_pad.x += p.x;
    }
    ++frame;
}
struct Car { Model m; race::CarSpec spec; std::vector<race::CameraMount> mounts; };
static bool load_car(Car& x, const std::string& label) {
    if (!x.m.load(g_data + "car/" + label + ".g4m")) return false;
    const G4Head& h = *x.m.h;
    race::CarSpec& s = x.spec;
    s.wheelbase = h.wheelbase, s.red_line = h.red_line, s.rev_limit = h.rev_limit;
    for (int a = 0; a < 2; ++a) s.half_track[a] = h.half_track[a], s.ride_height[a] = h.ride_height[a], s.tire_width[a] = h.tire_width[a], s.tire_radius[a] = h.tire_radius[a], s.rim_radius[a] = h.rim_radius[a], s.tire_top[a] = h.tire_top[a];
    x.mounts.clear();
    for (u32 i = 0; i < h.nmount; ++i) { const auto& q = h.mount[i]; race::CameraMount m; m.pos = {q.pos[0], q.pos[1], q.pos[2]}, m.pitch = q.pitch, m.yaw = q.yaw, m.roll = q.roll, m.zoom = q.zoom, m.flags = q.flags; x.mounts.push_back(m); }
    return true;
}
static void read_lists() {
    std::set<std::string> have;
    for (const char* sub : {"crs", "car"}) if (::DIR* d = opendir((g_data + sub).c_str())) { while (dirent* e = readdir(d)) have.insert(e->d_name); closedir(d); }
    if (FILE* f = fopen((g_data + "list.txt").c_str(), "r")) {
        char l[256];
        while (fgets(l, sizeof l, f)) {
            char *a = strchr(l, '|'), *b = a ? strchr(a + 1, '|') : nullptr;
            if (!b) continue;
            *a = *b = 0, b[1 + strcspn(b + 1, "\r\n")] = 0;
            const std::string label = a + 1;
            for (auto [x, y] : {std::pair("\u2606", "*  "), std::pair("\uFF65", "-  ")}) while (char* z = strstr(b + 1, x)) *z = *y, memmove(z + 1, z + 3, strlen(z + 3) + 1); // нет в шрифте
            char* c = strchr(b + 1, '|');
            const int first = c ? atoi(c + 1) : 6, places = std::clamp(first, 1, 6);
            const char* c2 = c ? strchr(c + 1, '|') : nullptr;
            if (c) *c = 0;
            if (have.count(label + ".g4m") && (l[1] == 'a' || have.count(label + ".run"))) (l[1] == 'a' ? g_cars : g_courses).push_back({label, b + 1, places, first, c2 ? atoi(c2 + 1) : 0});
        }
        fclose(f);
    }
    std::stable_sort(g_cars.begin(), g_cars.end(), [](const Item& a, const Item& b) { return a.name < b.name; });
    if (FILE* f = fopen(DIR_ "save.txt", "r")) { // выбор и рекорды кругов
        char l[256], n[128], c[128];
        double t;
        while (fgets(l, sizeof l, f)) {
            if (sscanf(l, "record %127s %lf", n, &t) == 2) g_records[n] = t;
            else if (sscanf(l, "pick %127s %127s %d %d %d", n, c, &g_pick.rivals, &g_pick.laps, &g_pick.automatic) == 5) {
                for (size_t i = 0; i < g_courses.size(); ++i) if (g_courses[i].label == n) g_pick.course = int(i);
                for (size_t i = 0; i < g_cars.size(); ++i) if (g_cars[i].label == c) g_pick.car = int(i);
            }
        }
        fclose(f);
    }
}
static void save() { // сначала новый файл, потом замена: оборванная запись не портит старый
    FILE* f = fopen(DIR_ "save.new", "w");
    if (!f) return;
    fprintf(f, "pick %s %s %d %d %d\n", g_courses[size_t(g_pick.course)].label.c_str(), g_cars[size_t(g_pick.car)].label.c_str(), g_pick.rivals, g_pick.laps, g_pick.automatic);
    for (auto& [n, t] : g_records) fprintf(f, "record %s %.3f\n", n.c_str(), t);
    const bool ok = !ferror(f);
    if (fclose(f) == 0 && ok) remove(DIR_ "save.txt"), rename(DIR_ "save.new", DIR_ "save.txt");
}
static void shot() { // снимки обоих экранов для проверки без окна
    gspWaitForVBlank(), gspWaitForVBlank();
    std::vector<u8> o(54 + 400 * 480 * 3);
    auto p = [&](int at, u32 v) { memcpy(&o[size_t(at)], &v, 4); };
    o[0] = 'B', o[1] = 'M', p(2, u32(o.size())), p(10, 54), p(14, 40), p(18, 400), p(22, 480), o[26] = 1, o[28] = 24;
    for (int s = 0; s < 2; ++s) {
        u16 h, w;
        u8* fb = gfxGetFramebuffer(s ? GFX_BOTTOM : GFX_TOP, GFX_LEFT, &h, &w);
        const int W = s ? 320 : 400, x0 = s ? 40 : 0, step = (w >= W * 2) ? 2 : 1;
        GSPGPU_InvalidateDataCache(fb, u32(w * 240 * 3));
        for (int y = 0; y < 240; ++y) for (int x = 0; x < W; ++x) memcpy(&o[size_t(54 + ((y + (s ? 0 : 240)) * 400 + x + x0) * 3)], fb + ((x * step) * 240 + y) * 3, 3);
    }
    char f[64];
    const int idx = g_test.taken++;
    snprintf(f, sizeof f, DIR_ "shot%02d.bmp", idx);
    if (FILE* q = fopen(f, "wb")) fwrite(o.data(), 1, o.size(), q), fclose(q);
    u16 th, tw;
    u8* tfb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &th, &tw);
    if (tw == 800 && th == 240) {
        std::vector<u8> hi(54 + 800 * 240 * 3);
        auto hp = [&](int at, u32 v) { memcpy(&hi[size_t(at)], &v, 4); };
        hi[0] = 'B', hi[1] = 'M', hp(2, u32(hi.size())), hp(10, 54), hp(14, 40), hp(18, 800), hp(22, 240), hi[26] = 1, hi[28] = 24;
        GSPGPU_InvalidateDataCache(tfb, 800 * 240 * 3);
        for (int y = 0; y < 240; ++y) for (int x = 0; x < 800; ++x) memcpy(&hi[size_t(54 + (y * 800 + x) * 3)], tfb + (x * 240 + y) * 3, 3);
        snprintf(f, sizeof f, DIR_ "top%02d.bmp", idx);
        if (FILE* q = fopen(f, "wb")) fwrite(hi.data(), 1, hi.size(), q), fclose(q);
    }
}
static std::vector<std::string> g_sweep; // sweep.txt: трассы для обхода, по снимку на каждой
static bool shot_next() { return g_test.every && (g_test.frames + 1) % g_test.every == 0; }
static bool test_tick() { if (g_test.every && ++g_test.frames % g_test.every == 0) { shot(); return true; } return false; }
static void bottom(u32 color = 0xFF20140C) { hud_frame(), C2D_TargetClear(g_bot, color), C2D_SceneBegin(g_bot); }
static void message(const char* title, const char* line) {
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    hud_frame(), C2D_Prepare(), C2D_TargetClear(g_top, 0xFF20140C), C2D_SceneBegin(g_top), C2D_SceneSize(240, 400, true);
    text(200, 90, 26, kWhite, CENTER, "%s", title), text(200, 126, 15, kGray, CENTER, "%s", line);
    C2D_TargetClear(g_bot, 0xFF20140C), C2D_SceneBegin(g_bot);
    C3D_FrameEnd(0);
}
static void wait_gpu() { C3D_FrameBegin(C3D_FRAME_SYNCDRAW); C3D_FrameEnd(0); C3D_FrameBegin(C3D_FRAME_SYNCDRAW); C3D_FrameEnd(0); gspWaitForVBlank(); } // чип больше не читает старые модели

// ---- Меню ----
static bool menu() { // false – выход из игры
    Car show;
    std::string shown;
    int row = 0, still = 0;
    float turn = 0.6f;
    G4Head room{};
    room.fog_b = 1;
    Light light{gt3r::render::normalize({-0.4f, 0.8f, 0.5f}), {0.55f, 0.55f, 0.57f}, {1.1f, 1.1f, 1.08f}, {0.8f, 0.8f, 0.8f}};
    Env hall;
    hall.studio();
    while (aptMainLoop()) {
        read_pad();
        const u32 down = g_pad.down, rep = g_pad.rep;
        if (down & KEY_START) return false;
        const int step = (rep & (KEY_RIGHT) ? 1 : 0) - (rep & (KEY_LEFT) ? 1 : 0) + ((rep & KEY_R) ? 10 : 0) - ((rep & KEY_L) ? 10 : 0);
        row = (row + (rep & KEY_DOWN ? 1 : 0) + (rep & KEY_UP ? 5 : 0)) % 6;
        auto cycle = [](int& v, int d, int n) { if (d) v = ((v + d) % n + n) % n; };
        if (row == 0) cycle(g_pick.course, step, int(g_courses.size()));
        if (row == 1) cycle(g_pick.car, step, int(g_cars.size()));
        if (row == 2) g_pick.rivals = std::clamp(g_pick.rivals + step, 0, std::min(5, int(g_cars.size()) - 1));
        g_pick.rivals = std::min(g_pick.rivals, g_courses[size_t(g_pick.course)].places - 1);
        if (row == 3) g_pick.laps = std::clamp(g_pick.laps + step, 1, 99);
        if (row == 4 && step) g_pick.automatic ^= 1;
        if (down & KEY_A) { wait_gpu(); return true; }
        const std::string& want = g_cars[size_t(g_pick.car)].label;
        still = step ? 0 : still + 1;
        if (want != shown && (still > 12 || shown.empty())) { wait_gpu(), load_car(show, want), shown = want; }
        turn += 0.008f;
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C3D_RenderTargetClear(g_top, C3D_CLEAR_ALL, 0x2A3038FF, 0);
        if (show.m.h && shown == want) {
            const Vec3 at{0, 0.45f, 0}, eye{std::sin(turn) * 5.4f, 1.5f, std::cos(turn) * 5.4f};
            gfx_begin(g_top, {gt3r::render::look_at(eye, at, {0, 1, 0}), eye, 0.62f, 400.0f / 240, 0.3f, 100}, room);
            race::CarState s; // машина стоит: колёса – на своих местах
            s.position = {0, 0, 0}, s.forward = {0, 0, -1}, s.right = {1, 0, 0}, s.body_placed = true;
            for (int w = 0; w < 4; ++w) { const int a = w / 2; s.wheels[w].center = {(w & 1 ? 1 : -1) * show.spec.half_track[a], show.spec.tire_radius[a] - show.spec.ride_height[a], (a ? 0.5f : -0.5f) * show.spec.wheelbase}; }
            const Mat4 body = race::body_matrix(s, show.spec);
            draw_shadow(show.m, body, -show.spec.ride_height[0], 0.6f);
            for (int late = 0; late < 2; ++late) {
                draw_part(show.m, kPartBody, body, light, late);
                for (int w = 0; w < 4; ++w) draw_part(show.m, kPartWheel + w, race::wheel_matrix(s, show.spec, w), light, late);
            }
            if (hall.h) {
                env_begin(hall), env_place(hall, 0), env_part(show.m, kPartBody, body);
                for (int w = 0; w < 4; ++w) env_part(show.m, kPartWheel + w, race::wheel_matrix(s, show.spec, w));
                env_end();
            }
            gfx_end();
        }
        hud_frame(), C2D_Prepare(), C2D_SceneBegin(g_top), C2D_SceneSize(240, 400, true);
        text(10, 6, 24, kWhite, LEFT, "Gran Turismo 4");
        const Item& mine = g_cars[size_t(g_pick.car)];
        text(200, 198, 19, kWhite, CENTER, "%s", mine.name.c_str()), text(200, 220, 14, kGray, CENTER, "%d л.с.   %d кг", mine.ps, mine.kg);
        C2D_TargetClear(g_bot, 0xFF20140C), C2D_SceneBegin(g_bot);
        const char* names[] = {"Трасса", "Машина", "Соперники", "Круги", "Коробка", "Старт"};
        for (int i = 0; i < 6; ++i) {
            const float y = 12 + 32 * float(i);
            if (i == row) box(6, y - 4, 308, 28, 0x80C07028);
            text(16, y, 17, i == row ? kWhite : kGray, LEFT, "%s", names[i]);
            const u32 c = i == row ? kYellow : kWhite;
            if (i == 0) text(306, y, 15, c, RIGHT, "%.26s", g_courses[size_t(g_pick.course)].name.c_str());
            if (i == 1) text(306, y, 15, c, RIGHT, "%.26s", g_cars[size_t(g_pick.car)].name.c_str());
            if (i == 2) text(306, y, 17, c, RIGHT, "%d", g_pick.rivals);
            if (i == 3) text(306, y, 17, c, RIGHT, "%d", g_pick.laps);
            if (i == 4) text(306, y, 17, c, RIGHT, g_pick.automatic ? "автомат" : "ручная");
        }
        const auto rec = g_records.find(g_courses[size_t(g_pick.course)].label);
        text(16, 206, 13, kGray, LEFT, "Рекорд круга: %s", time_text(rec == g_records.end() ? 0 : rec->second).c_str());
        text(16, 221, 12, kGray, LEFT, "< > выбор   L/R по 10   A ехать   START выход");
        C3D_FrameEnd(0);
        if (test_tick() && g_script.empty()) return true;
        if (g_test.every && g_test.taken >= g_test.shots) return false;
    }
    return false;
}

// ---- Гонка ----
static std::string short_name(const std::string& s) {
    for (const char* two : {"AC Cars ", "Alfa Romeo ", "Aston Martin ", "AMG Mercedes "}) if (s.rfind(two, 0) == 0) return s.substr(strlen(two));
    const size_t k = s.find(' ');
    return k == std::string::npos ? s : s.substr(k + 1); // без марки
}
enum class After { Menu, Again, Exit };
static After drive() {
    const Item& course = g_courses[size_t(g_pick.course)];
    const int rivals = std::min(g_pick.rivals, course.places - 1);
    std::vector<std::string> labels{g_cars[size_t(g_pick.car)].label}, names{g_cars[size_t(g_pick.car)].name};
    // Соперники – случайные из двадцати машин, самых близких по мощности на килограмм; одинаковых названий не берём.
    std::vector<const Item*> near;
    const float pace = g_cars[size_t(g_pick.car)].pace();
    for (const Item& c : g_cars) near.push_back(&c);
    std::stable_sort(near.begin(), near.end(), [&](const Item* a, const Item* b) { return std::abs(a->pace() - pace) < std::abs(b->pace() - pace); });
    static u32 dice = g_test.every ? 1 : u32(osGetTime()) | 1;
    for (size_t reach = 20; int(labels.size()) <= rivals && reach < near.size() + 20; reach += 20) for (int k = 0; k < 60 && int(labels.size()) <= rivals; ++k) {
        dice = dice * 1664525u + 1013904223u;
        const Item& c = *near[(dice >> 8) % std::min(reach, near.size())];
        if (std::find(names.begin(), names.end(), c.name) == names.end()) labels.push_back(c.label), names.push_back(c.name);
    }
    const u64 t0 = osGetTime();
    g_load = {};
    message(course.name.c_str(), "Загрузка трассы...");
    auto world = std::make_unique<Model>(), sky = std::make_unique<Model>(), far = std::make_unique<Model>(), gad = std::make_unique<Model>();
    auto anim = std::make_unique<CourseAnim>();
    if (!world->load(g_data + "crs/" + course.label + ".g4m")) { LOG("no course model %s\n", course.label.c_str()); return After::Menu; }
    auto env = std::make_unique<Env>();
    env->load(g_data + "crs/" + course.label + ".env");
    auto effects = std::make_unique<Effects>();
    sky->load(g_data + "crs/" + course.label + "_sky.g4m"), far->load(g_data + "crs/" + course.label + "_far.g4m");
    gad->load(g_data + "crs/" + course.label + "_gad.g4m"), anim->load(g_data + "crs/" + course.label + "_anim.g4a");
    std::vector<std::string> brief;
    for (const std::string& n : names) brief.push_back(short_name(n));
    message(course.name.c_str(), "Загрузка машин...");
    std::vector<std::unique_ptr<Car>> cars;
    for (const std::string& l : labels) { cars.push_back(std::make_unique<Car>()); if (!load_car(*cars.back(), l)) { LOG("no car model %s\n", l.c_str()); return After::Menu; } }
    LOG("models %llu ms (read %.0f, unpack %.0f; %lu KB from disk, %lu KB in memory), linear free %lu KB\n", osGetTime() - t0, g_load.read / 268111.856, g_load.unpack / 268111.856, (unsigned long)g_load.disk / 1024, (unsigned long)g_load.memory / 1024, (unsigned long)linearSpaceFree() / 1024);
    RaceThread sim;
    if (!sim.start(g_data, course.label, labels, g_pick.laps, g_pick.automatic, env->h ? env->h->env0 : nullptr)) return After::Menu;
    race::DriveCamera camera;
    static int view = 1;
    if (g_test.every) view = g_test.view;
    bool ready = false, paused = false, autopilot = g_test.every > 0 && g_script.empty();
    int pick = 0, end_frames = 0;
    u32 seen = 0;
    RaceView v;
    std::vector<race::CarState> now;
    Vec3 last_eye{};
    u32 low_at = 0;
    int slow = 0, calm = 0;
    bool half = false;
    std::vector<float> widths;
    for (auto& c : cars) widths.push_back(c->spec.tire_width[0]), widths.push_back(c->spec.tire_width[1]);
    float cpu = 0, gpu = 0, fps = 0;
    u64 fps_t = osGetTime();
    int fps_n = 0;
    double record = 0;
    if (auto r = g_records.find(course.label); r != g_records.end()) record = r->second;
    After after = After::Exit;
    while (aptMainLoop()) {
        read_pad();
        mark(-1);
        const u32 down = g_pad.down, held = g_pad.held;
        if (sim.state() != RaceThread::Running) {
            message(course.name.c_str(), sim.state() == RaceThread::Failed ? sim.message().c_str() : "Подготовка гонки...");
            if (sim.state() == RaceThread::Failed) { LOG("%s\n", sim.message().c_str()); if (g_test.every || (down & (KEY_A | KEY_B | KEY_START))) { after = g_test.every ? After::Exit : After::Menu; break; } }
            continue;
        }
        const bool menu_open = paused || end_frames > 180;
        if (menu_open) {
            pick = (pick + (down & KEY_DOWN ? 1 : 0) + (down & KEY_UP ? 2 : 0)) % 3;
            if (down & KEY_A) { if (pick == 0 && paused) sim.pause(paused = false); else if (pick == 1 || (pick == 0 && !paused)) { after = After::Again; break; } else { after = After::Menu; break; } }
        }
        if ((down & KEY_START) && end_frames == 0) sim.pause(paused = !paused), pick = 0;
        if (down & KEY_SELECT) autopilot = !autopilot;
        if (down & KEY_Y) view = view == 1 ? 20 : view == 20 ? 6 : view == 6 ? 0 : 1;
        race::CarInput in;
        const float a = std::abs(g_pad.x) < 12 ? 0.0f : float(std::abs(g_pad.x) - 12) / 140.0f;
        in.steer = std::copysign(std::min(a, 1.0f), float(g_pad.x));
        if (held & KEY_DLEFT) in.steer = -1;
        if (held & KEY_DRIGHT) in.steer = 1;
        const bool man = !g_pick.automatic;
        in.throttle = held & (man ? KEY_A : KEY_A | KEY_R) ? 1 : 0, in.brake = held & (man ? KEY_B : KEY_B | KEY_L) ? 1 : 0, in.handbrake = (held & KEY_X) != 0, in.reverse = (held & KEY_DDOWN) != 0;
        if (man) in.shift_up = (held & KEY_R) != 0, in.shift_down = (held & KEY_L) != 0;
        if (menu_open) in = {};
        sim.input(in, autopilot);
        sim.view(v);
        if (!ready) { ready = true, camera.reset(v.cur[0]), seen = v.steps; LOG("race ready %llu ms, core %d, heap %u KB (top %u), linear free %lu KB\n", osGetTime() - t0, sim.core(), unsigned(mallinfo().uordblks) / 1024, unsigned(mallinfo().arena) / 1024, (unsigned long)linearSpaceFree() / 1024); }
        for (u32 k = std::min<u32>(v.steps - seen, 8); k > 0; --k) camera.step(v.cur[0], 1 / 60.0f), effects->step(v.cur, widths, v.shadow, env->h ? env->h->env0 : nullptr, last_eye), anim->tick(1 / 60.0f, v.cur);
        seen = v.steps;
        if (v.finished) ++end_frames;
        if (v.best_lap > 0 && !autopilot && (record <= 0 || v.best_lap < record)) record = g_records[course.label] = v.best_lap;
        // Кадр между двумя шагами физики.
        const float t = paused ? 1 : std::min(1.0f, float(double(svcGetSystemTick() - v.tick) / CPU_TICKS_PER_MSEC / (1000.0 / 60)));
        now.clear();
        for (size_t i = 0; i < v.cur.size(); ++i) now.push_back(race::blend_states(v.prev[i], v.cur[i], t));
        std::vector<Mat4> body;
        for (size_t i = 0; i < now.size(); ++i) body.push_back(race::body_matrix(now[i], cars[i]->spec));
        race::ViewPose pose = camera.pose(now[0], body[0], cars[0]->mounts, view < 90 ? view : 1, (held & KEY_ZL) != 0);
        if (view >= 90) { // проверка: вид сбоку на машину номер view - 90
            const Mat4& b = body[size_t(view - 90) % body.size()];
            pose.eye = b.transform_point({-3.2f, 0.9f, -3.4f}), pose.view = gt3r::render::look_at(pose.eye, b.transform_point({0, 0.4f, 0}), {0, 1, 0});
        }
        {
            const Mat4& w = pose.view; // оси камеры – строки вида
            gt4r::audio::SoundListener ear;
            ear.position = {pose.eye.x, pose.eye.y, pose.eye.z}, ear.right = {w.at(0, 0), w.at(0, 1), w.at(0, 2)}, ear.up = {w.at(1, 0), w.at(1, 1), w.at(1, 2)}, ear.forward = {-w.at(2, 0), -w.at(2, 1), -w.at(2, 2)};
            ear.kind = view == 0 || view == 6 ? gt4r::audio::SoundListener::Kind::InCar : gt4r::audio::SoundListener::Kind::Chase;
            sim.listener(ear);
        }
        const G4Head& h = *world->h;
        last_eye = pose.eye;
        if (!env->h) for (Light& l : v.light) { l.dir = gt3r::render::normalize({h.light_dir[0], h.light_dir[1], h.light_dir[2]}); for (int k = 0; k < 3; ++k) l.amb[k] = h.ambient[k], l.dif[k] = h.diffuse[k], l.spec[k] = h.specular[k]; }
        mark(T_LOGIC);
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        mark(-1);
        auto col = [&](int k) { return u32(std::min(1.0f, h.fog_rgb[k]) * 255); };
        C3D_RenderTargetClear(g_top, C3D_CLEAR_ALL, col(0) << 24 | col(1) << 16 | col(2) << 8 | 255, 0);
        gfx_begin(g_top, {pose.view, pose.eye, pose.fovy(400.0f / 240), 400.0f / 240, view == 0 ? 0.1f : 0.25f, 4000.0f}, h);
        if (sky->h) draw_background(*sky, true);
        if (far->h) draw_background(*far, false);
        mark(T_SKY);
        const Vec3 fwd{-pose.view.at(2, 0), -pose.view.at(2, 1), -pose.view.at(2, 2)};
        auto each_car = [&](auto&& f) {
            for (size_t i = 0; i < now.size(); ++i) {
                if (i == 0 && pose.body_hidden) continue;
                const Vec3 d = Vec3{body[i].at(0, 3), body[i].at(1, 3), body[i].at(2, 3)} - pose.eye;
                const float dist = gt3r::render::length(d);
                if (dist < 500 && gt3r::render::dot(fwd, d) > -6) f(i, dist);
            }
        };
        auto draw_cars = [&](bool late) {
            each_car([&](size_t i, float dist) {
                const int lod = dist < 14 ? 0 : dist < 35 ? 1 : 2;
                const Light& light = v.light[i];
                g_brake = now[i].brake_lamps;
                draw_part(cars[i]->m, kPartBody | lod << 8, body[i], light, late);
                g_brake = false;
                if (lod < 2) for (int w = 0; w < 4; ++w) draw_part(cars[i]->m, (kPartWheel + w) | lod << 8, race::wheel_matrix(now[i], cars[i]->spec, w), light, late);
            });
        };
        draw_cars(false), mark(T_CARS), draw_course(*world);
        if (gad->h) draw_course(*gad);
        if (anim->ok()) anim->draw(now, world->vis, pose.eye, false);
        mark(T_COURSE);
        effects->draw_marks();
        each_car([&](size_t i, float dist) { if (dist < 120 && v.shadow[i] > 0.1f) draw_shadow(cars[i]->m, body[i], -cars[i]->spec.ride_height[0], std::clamp(h.shadow_alpha, 0.3f, 0.75f) * v.shadow[i]); });
        draw_late();
        if (anim->ok()) anim->draw(now, world->vis, pose.eye, true);
        draw_cars(true);
        if (env->h) {
            env_begin(*env);
            each_car([&](size_t i, float dist) {
                const int lod = dist < 14 ? 0 : 1;
                if (dist > 35) return;
                env_place(*env, now[i].course_v), env_part(cars[i]->m, kPartBody | lod << 8, body[i]);
                if (!lod) for (int w = 0; w < 4; ++w) env_part(cars[i]->m, kPartWheel + w, race::wheel_matrix(now[i], cars[i]->spec, w));
            });
            env_end();
            effects->draw_smoke(pose.eye, {pose.view.at(0, 0), pose.view.at(0, 1), pose.view.at(0, 2)}, {pose.view.at(1, 0), pose.view.at(1, 1), pose.view.at(1, 2)}, fwd, &env->smoke);
        }
        gfx_end(), mark(T_LATE);
        const Stats st = g_stats;
        hud_frame(), C2D_Prepare(), C2D_SceneBegin(g_top), C2D_SceneSize(240, 400, true);
        hud_top(v, {g_pick.laps, paused, autopilot, !man, cars[0]->spec.red_line, cars[0]->spec.rev_limit});
        mark(T_HUD);
        // Карта и таблица меняются медленно: нижний экран рисуем раз в шесть шагов игры, меню – каждый кадр.
        const bool low = menu_open || v.steps - low_at >= 6 || v.steps < low_at || shot_next();
        if (low) low_at = v.steps, C2D_TargetClear(g_bot, 0xFF20140C), C2D_SceneBegin(g_bot);
        if (!low) {
        } else if (menu_open) {
            text(160, 14, 20, kWhite, CENTER, v.finished ? "Итоги" : "Пауза");
            for (size_t i = 0; v.finished && i < v.cur.size(); ++i) {
                const float y = 44 + 17 * float(v.place[i] - 1);
                text(14, y, 14, i ? kWhite : kYellow, LEFT, "%d  %.22s", v.place[i], names[i].c_str()), text(306, y, 14, i ? kWhite : kYellow, RIGHT, "%s", time_text(v.total[i]).c_str());
            }
            const char* items[] = {v.finished ? "Ещё раз" : "Продолжить", v.finished ? "Ещё раз" : "Заново", "В меню"};
            int line = 0;
            for (int i = 0; i < 3; ++i) { if (v.finished && i == 1) continue; const float y = 156 + 26 * float(line++); if (i == pick || (v.finished && pick == 1 && i == 0)) box(80, y - 3, 160, 24, 0x80C07028); text(160, y, 16, kWhite, CENTER, "%s", items[i]); }
        } else {
            char dbg[96];
            snprintf(dbg, sizeof dbg, "%.0f fps  cpu %.1f  gpu %.1f  физика %.1f/%.1f мс  %d/%dk", double(fps), double(cpu), double(gpu), double(v.step_ms), double(v.worst_ms), st.draws, st.tris / 1000);
            hud_bottom(v, h, brief, record, dbg);
        }
        mark(T_BOTTOM);
        C3D_FrameEnd(0);
        mark(T_END);
        cpu += (C3D_GetProcessingTime() - cpu) * 0.1f, gpu += (C3D_GetDrawingTime() - gpu) * 0.1f, ++fps_n;
        if (const u64 m = osGetTime(); m - fps_t >= 1000) {
            fps = float(fps_n) * 1000.0f / float(m - fps_t), fps_t = m, fps_n = 0;
            // Не успеваем за 60 – держим ровные 30: скачки между ними заметнее. Обратно – после пяти секунд с запасом.
            if (!half && fps < 56 && ++slow > 1) half = true, calm = 0, C3D_FrameRate(30);
            else if (half) { calm = std::max(cpu, gpu) < 12.5f ? calm + 1 : 0; if (calm >= 5) half = false, slow = 0, C3D_FrameRate(60); }
            else if (fps >= 56) slow = 0;
        }
        if (test_tick()) {
            LOG("%s: ", course.label.c_str());
            LOG("[logic %.2f sky %.2f cars %.2f course %.2f late %.2f hud %.2f bottom %.2f end %.2f] ", double(g_part[0]), double(g_part[1]), double(g_part[2]), double(g_part[3]), double(g_part[4]), double(g_part[5]), double(g_part[6]), double(g_part[7]));
            LOG("shot %d view %d t %.2f v %.1f lap %d place %d speed %.1f km/h draws %d tris %d nodes %d step %.2f worst %.2f cpu %.2f gpu %.2f sound %.2f ms voices %d channels %d\n", g_test.taken - 1, view, v.time, double(v.cur[0].course_v), v.lap[0], v.place[0], double(v.cur[0].speed * 3.6f), st.draws, st.tris, st.meshes, double(v.step_ms), double(v.worst_ms), double(cpu), double(gpu), double(v.sound_ms), v.voices, v.channels);
            if (size_t(g_test.taken) < g_sweep.size()) {
                for (size_t i = 0; i < g_courses.size(); ++i) if (g_courses[i].label == g_sweep[size_t(g_test.taken)]) g_pick.course = int(i);
                after = After::Again;
                break;
            }
            if (g_test.taken >= g_test.shots || (g_script.empty() && g_test.laps && end_frames > 200)) {
                LOG("finished %d, total %.3f, best %.3f, music %u KB played\n", v.finished, v.total[0], v.best_lap, unsigned(g_music.played() / 1024));
                if (g_test.again > 0) --g_test.again, g_test.taken = 0, after = After::Again;
                break;
            }
        }
    }
    sim.stop();
    C3D_FrameRate(60);
    wait_gpu();
    save();
    return after;
}
int main() {
    osSetSpeedupEnable(true);
    gfxInitDefault();
    gfxSetWide(true);
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/gt4", 0777);
    if (FILE* f = fopen(DIR_ "autotest.txt", "r")) { if (fscanf(f, "%d %d %d %d %d", &g_test.every, &g_test.shots, &g_test.view, &g_test.laps, &g_test.again) < 2) g_test.every = 0; fclose(f); }
    {
        PortUpdaterCfg u{};
        u.game_id = "gt4";
        u.game_title = "Gran Turismo 4";
        u.port_version = "1.0.1";
        u.port_build = 101;
        u.title_id = 0x000400000FB3A400ull;
        u.data_dir = "sdmc:/3ds/gt4";
        u.skip_check = g_test.every != 0;
        if (port_updater_run(&u)) { gfxExit(); return 0; }
    }
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 4), C2D_Init(2048);
    g_top = C3D_RenderTargetCreate(240, 800, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    C3D_RenderTargetSetOutput(g_top, GFX_TOP, GFX_LEFT, XFER);
    g_bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    gfx_init(), hud_init();
    hidSetRepeatParameters(20, 5);
    freopen(DIR_ "log.txt", "w", stderr);
    g_log = fopen(DIR_ "game.txt", "w");
    Music& music = g_music;
    if (access(DIR_ "list.txt", R_OK) != 0 && R_SUCCEEDED(romfsInit()) && access("romfs:/list.txt", R_OK) == 0) g_data = "romfs:/";
    LOG("data %s\n", g_data.c_str());
    const Result snd = ndspInit(); // нужен sdmc:/3ds/dspfirm.cdc; без него игра идёт молча
    if (R_SUCCEEDED(snd)) { ndspSetOutputMode(NDSP_OUTPUT_STEREO); if (music.start(g_data)) RaceThread::sound_on(music.player()); }
    LOG("ndspInit %08lx\n", (unsigned long)snd);
    if (FILE* f = g_test.every ? fopen(DIR_ "keys.txt", "r") : nullptr) { Press p; while (fscanf(f, "%d %d %lx %d", &p.at, &p.len, &p.keys, &p.x) == 4) g_script.push_back(p); fclose(f); }
    read_lists();
    if (g_test.laps) g_pick.laps = g_test.laps;
    LOG("courses %u, cars %u\n", unsigned(g_courses.size()), unsigned(g_cars.size()));
    if (g_courses.empty() || g_cars.empty()) {
        while (aptMainLoop()) { hidScanInput(); if (hidKeysDown() || g_test.every) break; message("Нет данных игры", "Нужна полная CIA или папка sdmc:/3ds/gt4"); }
    } else {
        After a = After::Menu;
        if (FILE* f = g_test.every ? fopen(DIR_ "sweep.txt", "r") : nullptr) {
            char l[64];
            while (fscanf(f, "%63s", l) == 1) g_sweep.push_back(l);
            fclose(f);
            for (size_t i = 0; i < g_courses.size(); ++i) if (!g_sweep.empty() && g_courses[i].label == g_sweep[0]) g_pick.course = int(i);
            if (!g_sweep.empty()) a = After::Again;
        }
        while (a != After::Exit && (a == After::Again || menu())) a = drive();
    }
    LOG("DONE\n");
    if (g_log) fclose(g_log);
    if (R_SUCCEEDED(snd)) music.stop(), ndspExit();
    hud_exit(), gfx_exit(), C2D_Fini(), C3D_Fini(), gfxExit();
    return 0;
}
#endif
