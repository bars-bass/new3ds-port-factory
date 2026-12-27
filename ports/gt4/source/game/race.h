#pragma once
// Гонка в своём потоке: физика и водители GT4 60 раз в секунду, наружу – два последних состояния машин.
#include "gt4r/race/car_spec.h"
#include "gt4r/race/simulation.h"
#include "gt4r/audio/car_sound.h"
#include "gt4r/audio/menu_sound.h"
#include "effects.h"
#include <3ds.h>
#include <atomic>
#include <string>
#include <vector>
struct RaceView {
    std::vector<gt4r::race::CarState> prev, cur;
    u64 tick = 0;                 // когда посчитан последний шаг
    u32 steps = 0, hold = 0;      // hold – сколько шагов осталось до старта
    std::vector<int> lap;         // завершено кругов каждой машиной
    std::vector<int> place;       // место каждой машины, с 1
    double time = 0, lap_start = 0, last_lap = 0, best_lap = 0;
    float lap_length = 0;
    bool finished = false;
    std::vector<double> total;    // время финиша каждой машины, 0 – ещё едет
    float step_ms = 0, worst_ms = 0, sound_ms = 0;
    std::vector<Light> light;     // свет на каждой машине
    std::vector<float> shadow;    // сила её тени
    int voices = 0, channels = 0; // звук: голосов считается / звучит
};
class RaceThread {
public:
    enum State { Loading, Running, Failed };
    bool start(const std::string& dir, const std::string& course, const std::vector<std::string>& cars, int laps, bool automatic, const uint8_t* env0);
    void stop();
    State state() const { return State(state_.load()); }
    std::string message();
    void view(RaceView& out);                         // копия последнего состояния
    void input(const gt4r::race::CarInput& in, bool autopilot);
    void listener(const gt4r::audio::SoundListener& at) { LightLock_Lock(&lock_), ear_ = at, LightLock_Unlock(&lock_); }
    static void sound_on(gt4r::audio::StreamPlayer music); // ndsp запущен
    void pause(bool on) { paused_ = on; }
    int core() const { return core_; }
private:
    static void entry(void* self);
    void run();
    void say(const std::string& s);
    std::string dir_, course_, message_;
    std::vector<std::string> cars_;
    const uint8_t* env0_ = nullptr;
    int laps_ = 1, core_ = -1;
    bool automatic_ = true;
    Thread thread_ = nullptr;
    LightLock lock_;
    std::atomic<int> state_{Loading};
    std::atomic<bool> quit_{false}, paused_{false}, auto_{false};
    gt4r::race::CarInput input_;
    RaceView view_;
    gt4r::audio::SoundListener ear_;
};
