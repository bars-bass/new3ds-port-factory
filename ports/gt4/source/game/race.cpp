#ifdef __3DS__
#include "race.h"
#include "base/ee_float.h"
#include "../setup.h"
#include "../sound.h"
#include <algorithm>
#include <cstdio>
#include <malloc.h>
namespace race = gt4r::race; namespace sim = gt4r::sim; 

static bool g_sound = false;
static gt4r::audio::StreamPlayer g_music;
void RaceThread::sound_on(gt4r::audio::StreamPlayer music) { g_sound = true, g_music = std::move(music); }
static double ms_since(u64 t) { return double(svcGetSystemTick() - t) / CPU_TICKS_PER_MSEC; }
void RaceThread::say(const std::string& s) { fprintf(stderr, "%s heap %u KB, top %u KB\n", s.c_str(), unsigned(mallinfo().uordblks) / 1024, unsigned(mallinfo().arena) / 1024); fflush(stderr); LightLock_Lock(&lock_); message_ = s; LightLock_Unlock(&lock_); }
std::string RaceThread::message() { LightLock_Lock(&lock_); std::string s = message_; LightLock_Unlock(&lock_); return s; }
void RaceThread::view(RaceView& out) { LightLock_Lock(&lock_); out = view_; LightLock_Unlock(&lock_); }
void RaceThread::input(const race::CarInput& in, bool autopilot) { LightLock_Lock(&lock_); input_ = in; LightLock_Unlock(&lock_); auto_ = autopilot; }
void RaceThread::entry(void* self) { static_cast<RaceThread*>(self)->run(); }
bool RaceThread::start(const std::string& dir, const std::string& course, const std::vector<std::string>& cars, int laps, bool automatic, const uint8_t* env0) {
    LightLock_Init(&lock_);
    env0_ = env0;
    dir_ = dir, automatic_ = automatic, auto_ = false, paused_ = false, view_ = {}, input_ = {}, course_ = course, cars_ = cars, laps_ = laps, quit_ = false, state_ = Loading;
    ::s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    // Ядро 2 есть только у New 3DS и не при всяком запуске; если не дали – ядро 1, потом общее.
    for (int core : {2, 1, 0}) {
        if (core == 1) APT_SetAppCpuTimeLimit(80);
        thread_ = threadCreate(entry, this, 512 * 1024, core == 0 ? prio - 1 : prio, core, false);
        if (thread_) { core_ = core; return true; }
    }
    return false;
}
void RaceThread::stop() { quit_ = true; if (thread_) threadJoin(thread_, U64_MAX), threadFree(thread_), thread_ = nullptr; }
void RaceThread::run() try {
#if GT4_HWFLOAT
    gt3r::ee::hw::Scope ee_rounding; // округление как у PS2; режим у каждого потока свой
#endif
    static RaceThread* self; // (один сеанс за раз)
    self = this;
    RaceSetup setup;
    setup.open(dir_, course_, cars_, true, automatic_, [](const char* m) { self->say(m); });
    sim::Session& session = *setup.session;
    sim::ai::Field* field = setup.field.get();
    std::unique_ptr<GameSound> sound;
    if (g_sound) try {
        say("Sound");
        sound = std::make_unique<GameSound>(dir_, course_, cars_, setup, g_music);
        sound->race->begin_run(gt4r::audio::RaceMusic::Race, 1);
    } catch (const std::exception& e) { sound.reset(), say(std::string("No sound: ") + e.what()); }
    float sound_ms = 0;
    bool hushed = false;
    say("Ready");
    const size_t n = cars_.size();
    std::vector<race::CarInput> in(n);
    std::vector<int> last(n);
    for (size_t i = 0; i < n; ++i) last[i] = session.cars()[i].lap;
    RaceView v;
    v.cur.assign(session.cars().begin(), session.cars().end()), v.prev = v.cur, v.lap = last, v.place.assign(n, 1), v.total.assign(n, 0);
    v.lap_length = session.ground().road().length, v.hold = 180, v.tick = svcGetSystemTick();
    v.light.resize(n), v.shadow.assign(n, 1);
    auto shine = [&](size_t i, float k) { // свет меняется плавно: у дороги он задан редкими точками
        if (!env0_) return;
        float shadow = 1;
        const Light a = light_at(session.ground().road(), env0_, v.cur[i].position, &shadow);
        Light& l = v.light[i];
        l.dir = k < 1 ? gt3r::render::normalize(l.dir + (a.dir - l.dir) * k) : a.dir, v.shadow[i] += (shadow - v.shadow[i]) * k;
        for (int c = 0; c < 3; ++c) l.amb[c] += (a.amb[c] - l.amb[c]) * k, l.dif[c] += (a.dif[c] - l.dif[c]) * k, l.spec[c] += (a.spec[c] - l.spec[c]) * k;
    };
    for (size_t i = 0; i < n; ++i) shine(i, 1);
    LightLock_Lock(&lock_), view_ = v, LightLock_Unlock(&lock_);
    state_ = Running;
    const u64 period = u64(SYSCLOCK_ARM11) / 60;
    u64 next = svcGetSystemTick() + period;
    ::u32 hold = 180;
    float mean = 0, worst = 0;
    std::vector<size_t> order(n);
    while (!quit_) {
        const u64 now = svcGetSystemTick();
        if (sound && paused_ != hushed) hushed = paused_, sound->race->pause(hushed), sound->mixer.step();
        if (paused_) { next = now + period; svcSleepThread(5'000'000); continue; }
        if (s64(next - now) > 0) { svcSleepThread(s64(double(next - now) * 1e9 / SYSCLOCK_ARM11) + 1000); continue; }
        next += period;
        if (s64(now - next) > s64(period) * 6) next = now; // сильно отстали: не догонять рывком
        LightLock_Lock(&lock_);
        in[0] = input_;
        LightLock_Unlock(&lock_);
        const u64 t = svcGetSystemTick();
        const int keep = auto_ || v.finished ? -1 : 0; // после финиша машину ведёт автопилот
        const ::u32 left = hold;
        const bool was = v.finished;
        if (hold) field->step(session, in, keep, hold--);
        else field->step(session, in, keep);
        const float ms = float(ms_since(t));
        mean += (ms - mean) * 0.05f, worst = std::max(ms, worst * 0.999f);
        std::swap(v.prev, v.cur);
        v.cur.assign(session.cars().begin(), session.cars().end());
        v.hold = hold, v.time = hold ? 0 : session.time(), v.step_ms = mean, v.worst_ms = worst, v.tick = svcGetSystemTick();
        ++v.steps, shine(v.steps % n, 0.4f);
        for (size_t i = 0; i < n; ++i) {
            const int lap = v.cur[i].lap;
            if (lap > last[i]) {
                if (i == 0) {
                    if (last[i] >= 0) { v.last_lap = v.time - v.lap_start; if (v.best_lap <= 0 || v.last_lap < v.best_lap) v.best_lap = v.last_lap; }
                    v.lap_start = v.time;
                    if (lap >= laps_ && !v.finished) v.finished = true;
                }
                if (lap >= laps_ && v.total[i] <= 0) v.total[i] = v.time;
                last[i] = lap;
            }
            v.lap[i] = lap, order[i] = i;
        }
        if (!v.finished) {
            std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return v.cur[a].lap != v.cur[b].lap ? v.cur[a].lap > v.cur[b].lap : v.cur[a].course_v > v.cur[b].course_v; });
            for (size_t k = 0; k < n; ++k) v.place[order[k]] = int(k) + 1;
        }
        if (sound) {
            const u64 t1 = svcGetSystemTick();
            LightLock_Lock(&lock_);
            gt4r::audio::SoundListener ear = ear_;
            LightLock_Unlock(&lock_);
            ear.velocity = v.cur[0].velocity;
            if (left > 1) sound->race->count(int(left) - 1); else if (left == 1) sound->race->start();
            if (v.finished && !was) sound->race->finish();
            sound->update(ear, 0), sound->mixer.step();
            sound_ms += (float(ms_since(t1)) - sound_ms) * 0.05f, v.sound_ms = sound_ms, v.voices = sound->mixer.active_voices(), v.channels = sound->mixer.sounding();
        }
        LightLock_Lock(&lock_), view_ = v, LightLock_Unlock(&lock_);
    }
    if (sound) sound->race->stop(), sound->mixer.stop_all();
} catch (const std::exception& e) { say(std::string("Error: ") + e.what()); state_ = Failed; }
#endif
