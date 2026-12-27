#ifndef __3DS__
// Эталон на ПК: gt4head ОБРАЗ info | verify | demos [начало имени] | race ТРАССА ЧИСЛО_МАШИН КРУГОВ [ФАЙЛ_СЛЕДА] | courses
#include "headless.h"
#include "convert.h"
#include "setup.h"
#include "base/ee_float.h"
#include "gt4r/disc/disc.h"
#include "gt4r/formats/db/race_events.h"
#include "gt4r/race/demonstration_run.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
using namespace gt4r;
static uint64_t now_us() { return uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }
static int demos(Disc& first, const char* image, const std::string& prefix) {
    std::vector<std::string> labels;
    for (const std::string& l : first.volume().list_dir("replay/license")) if (l.rfind(prefix, 0) == 0) labels.push_back(l);
    std::vector<std::string> lines(labels.size());
    std::atomic<size_t> next{0};
    std::atomic<int> ran{0}, timed{0}, exact{0};
    auto work = [&] {
#if GT4_HWFLOAT
        gt3r::ee::hw::Scope hw; // округление PS2 – своё у каждого потока
#endif
        auto disc = Disc::open(image); // у каждого потока свой образ
        gt3r::Volume* vol = &disc->volume();
        auto read = [vol](const std::string& p) -> std::optional<Bytes> { const auto* e = vol->find(p); return e ? std::optional<Bytes>(vol->read(*e)) : std::nullopt; };
        db::SpecDb sdb(read, [vol](const std::string& d) { return vol->list_dir(d); }, "american");
        const db::RaceEvents ev(sdb, read);
        for (size_t i; (i = next++) < labels.size();) {
            if (!ev.event(labels[i])) continue;
            const race::DemonstrationRun r = race::run_demonstration(*disc, sdb, labels[i], {});
            char b[200];
            if (r.ran) {
                ++ran, timed += r.recorded_ms > 0, exact += r.exact();
                std::snprintf(b, sizeof b, "%-12s %-24s recorded %7d ours %7d fail %d %s", labels[i].c_str(), r.course.c_str(), r.recorded_ms, r.ended_ms, r.fail, r.exact() ? "EXACT" : "");
            } else std::snprintf(b, sizeof b, "%-12s error %s", labels[i].c_str(), r.error.c_str());
            lines[i] = b;
        }
    };
    std::vector<std::thread> t;
    for (int i = 0; i < 8; ++i) t.emplace_back(work);
    for (auto& x : t) x.join();
    for (const auto& l : lines) if (!l.empty()) std::puts(l.c_str());
    std::printf("demos: ran %d, with a recorded time %d, exact %d\n", ran.load(), timed.load(), exact.load());
    return 0;
}
int main(int c, char** v) try {
    if (c < 3) return 2;
    const std::string cmd = v[2];
    auto disc = Disc::open(v[1]);
    const DiscInfo& i = disc->info();
    if (cmd == "info") { std::printf("%s | %s v%s | digest %s | verified %d modified %d | problem '%s' | files %zu\n", i.description.c_str(), i.serial.c_str(), i.version.c_str(), i.digest.c_str(), i.verified, i.modified, i.problem.c_str(), disc->files().size()); return 0; }
    if (cmd == "verify") { // каждый файл прочитан и распакован
        const auto& files = disc->files();
        std::atomic<size_t> next{0}, bad{0}, bytes{0}, packed{0};
        auto work = [&] {
            auto d = Disc::open(v[1]);
            for (size_t k; (k = next++) < files.size();) try {
                const auto* e = d->volume().find(files[k].path);
                if (!e) throw std::runtime_error("not found");
                bytes += d->volume().read(*e).size(); packed += files[k].packed;
            } catch (const std::exception& x) { ++bad; std::printf("BAD %s: %s\n", files[k].path.c_str(), x.what()); }
        };
        std::vector<std::thread> t;
        for (int k = 0; k < 8; ++k) t.emplace_back(work);
        for (auto& x : t) x.join();
        std::printf("verify: files %zu, packed %zu, bytes %zu, bad %zu\n", files.size(), packed.load(), bytes.load(), bad.load());
        return bad ? 1 : 0;
    }
    if (cmd == "courses") { for (const auto& f : disc->files()) if (f.path.rfind("crs/", 0) == 0) std::printf("%s %llu\n", f.path.c_str(), (unsigned long long)f.size); return 0; }
    if (cmd == "demos") return demos(*disc, v[1], c > 3 ? v[3] : "us");
    if (cmd == "music" && c > 4) { write_music(*disc, v[3], std::atoi(v[4])); return 0; }
    if (cmd == "pack" && c > 3) { write_data(*disc, v[3]); return 0; }
    if (cmd == "check" && c > 6) { // check ПАПКА ТРАССА МАШИН ШАГОВ: та же гонка из gt4.dat должна дать тот же hash, что race
#if GT4_HWFLOAT
        gt3r::ee::hw::Scope hw;
#endif
        const std::vector<std::string> cars(head::kCars.begin(), head::kCars.begin() + std::atoi(v[5]));
        RaceSetup r;
        r.open(std::string(v[3]) + "/", v[4], cars, false);
        uint64_t hash = 1469598103934665603ull;
        std::vector<race::CarInput> in(cars.size());
        for (int k = 120; k > 0; --k) r.field->step(*r.session, in, -1, u32(k));
        for (int k = 0; k < std::atoi(v[6]); ++k) {
            r.field->step(*r.session, in);
            for (const race::CarState& s : r.session->cars()) {
                const head::Sample a{s.position.x, s.position.y, s.position.z, s.speed, s.course_v, s.lap};
                uint32_t w[6];
                std::memcpy(w, &a, sizeof w);
                for (uint32_t x : w) hash = (hash ^ x) * 1099511628211ull;
            }
        }
        float far = 0, low = 1e9f, top = 0; // насколько машины уехали от старта и не провалились ли
        int moved = 0;
        for (const race::CarState& s : r.session->cars()) far = std::max(far, s.course_v), low = std::min(low, s.position.y), top = std::max(top, s.speed * 3.6f), moved += s.speed > 3;
        std::printf("%s from gt4.dat, %zu cars, hash %016llx; лучший на %.0f из %.0f м, едут %d, до %.0f км/ч, низ %.1f\n", v[4], cars.size(), (unsigned long long)hash, double(far), double(r.road->length), moved, double(top), double(low));
        return 0;
    }
    if (cmd == "drive" && c > 7) { // drive ПАПКА ТРАССА КАК ШАГОВ машина…: каждая машина одна с автопилотом; КАК 0 – как соперник, 1 – как машина игрока, 2 – руками по заданным нажатиям (сверка hash)
#if GT4_HWFLOAT
        gt3r::ee::hw::Scope hw;
#endif
        for (int m = 7; m < c; ++m) {
            const int how = std::atoi(v[5]);
            RaceSetup r;
            r.open(std::string(v[3]) + "/", v[4], {v[m]}, how != 0);
            std::vector<race::CarInput> in(1);
            for (int k = 180; k > 0; --k) r.field->step(*r.session, in, how == 2 ? 0 : -1, u32(k));
            uint64_t hash = 1469598103934665603ull;
            int k = 0, still = 0, worst = 0;
            const int n = std::atoi(v[6]);
            for (; k < n && r.session->cars()[0].lap < 1; ++k) {
                if (how == 2) in[0].throttle = k % 400 < 300 ? 1.0f : 0.0f, in[0].brake = k % 400 > 340 ? 0.7f : 0.0f, in[0].steer = k % 500 > 350 ? 0.3f : k % 500 > 200 ? -0.3f : 0.0f;
                r.field->step(*r.session, in, how == 2 ? 0 : -1), still = std::abs(r.session->cars()[0].speed) < 3 ? still + 1 : 0, worst = std::max(worst, still);
                const race::CarState& q = r.session->cars()[0];
                const float a[4] = {q.position.x, q.position.y, q.position.z, q.speed};
                uint32_t w[4];
                std::memcpy(w, a, sizeof w);
                for (uint32_t x : w) hash = (hash ^ x) * 1099511628211ull;
            }
            const race::CarState s = r.session->cars()[0];
            std::printf("%s %s %s: %s %.2f с, %.0f из %.0f м, стояла подряд %.1f с, hash %016llx\n", v[4], v[m], how == 2 ? "руками" : how ? "игрок" : "ИИ", s.lap >= 1 ? "круг" : "НЕ ДОЕХАЛА", k / 60.0, double(s.course_v), double(r.road->length), worst / 60.0, (unsigned long long)hash);
        }
        return 0;
    }
    if (cmd == "convert" && c > 4) { // convert ПАПКА трасса… машина… (имя трассы – файл в crs/)
        for (int k = 4; k < c; ++k) try { // ошибка в одном файле не останавливает остальные
            if (disc->volume().find(std::string("crs/") + v[k])) convert_course(*disc, v[k], v[3], 128);
            else convert_car(*disc, v[k], v[3], 128), write_car_sound(*disc, v[3], v[k]);
        } catch (const std::exception& e) { std::printf("FAILED %s: %s\n", v[k], e.what()); }
        return 0;
    }
    if (cmd == "race" && c > 5) {
        head::RaceSpec s;
        s.course = v[3], s.cars.assign(head::kCars.begin(), head::kCars.begin() + std::atoi(v[4])), s.laps = std::atoi(v[5]);
        if (c > 7) s.steps = std::atoi(v[7]);
        const head::RaceResult r = head::race(*disc, s, true, now_us);
        double sum = 0;
        for (uint32_t u : r.step_us) sum += u;
        std::printf("%s lap %.1f m, %zu cars, steps %zu, %.1f us a step, hash %016llx\n", r.course.c_str(), double(r.lap_m), s.cars.size(), r.step_us.size() + 1, sum / double(r.step_us.size()), (unsigned long long)r.hash);
        for (size_t k = 0; k < r.laps.size(); ++k) { std::printf("  %-22s top %5.1f km/h laps", s.cars[k].c_str(), double(r.top_kmh[k])); for (double l : r.laps[k]) std::printf(" %.3f", l); std::puts(""); }
        if (c > 6) if (FILE* f = std::fopen(v[6], "wb")) { const uint32_t n = uint32_t(s.cars.size()); std::fwrite(&n, 4, 1, f); std::fwrite(r.trace.data(), sizeof(head::Sample), r.trace.size(), f); std::fclose(f); }
        return 0;
    }
    return 2;
} catch (const std::exception& e) { std::fprintf(stderr, "error: %s\n", e.what()); return 1; }
#endif
