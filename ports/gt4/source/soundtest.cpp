#if defined(GT4_SOUND) && !defined(__3DS__)
// gt4sound ПАПКА ТРАССА МАШИН СЕКУНД ФАЙЛ.wav – звук гонки в файл: микшером движка или нашим (сборка с --mix).
#include "gt4r/audio/render.h"
#include "headless.h"
#include "sound.h"
#include "base/ee_float.h"
#include <chrono>
#include <cstdio>
namespace audio = gt4r::audio;
int main(int c, char** v) try {
#if GT4_HWFLOAT
    gt3r::ee::hw::Scope hw;
#endif
    const std::vector<std::string> cars(head::kCars.begin(), head::kCars.begin() + std::atoi(v[3]));
    RaceSetup r;
    r.open(std::string(v[1]) + "/", v[2], cars, false);
    GameSound s(std::string(v[1]) + "/", v[2], cars, r, {});
    s.race->begin_run(audio::RaceMusic::Race, 1);
    std::vector<gt4r::race::CarInput> in(cars.size());
    std::vector<gt4r::s16> pcm;
    int peak = 0;
    double ms = 0;
    for (int k = -180; k < std::atoi(v[4]) * 60; ++k) {
        if (k < 0) r.field->step(*r.session, in, -1, gt4r::u32(-k)), s.race->count(-k); else r.field->step(*r.session, in);
        if (k == 0) s.race->start();
        const auto t = std::chrono::steady_clock::now();
        s.update(audio::listener_at(r.session->cars()[0], audio::SoundListener::Kind::Chase), 0);
        pcm.resize(pcm.size() + 1600);
        s.mixer.mix(&pcm[pcm.size() - 1600], 800);
        ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
        peak = std::max(peak, s.mixer.active_voices());
    }
    const auto w = audio::wav_file(pcm);
    if (FILE* f = std::fopen(v[5], "wb")) std::fwrite(w.data(), 1, w.size(), f), std::fclose(f);
    const audio::Level l = audio::measure(pcm);
    std::printf("%s: %.1f s, rms %.4f, peak %d, clipped %zu, voices up to %d, %.3f ms a step, beeps %d starts %d\n", v[5], l.seconds, l.rms, l.peak, size_t(l.clipped), peak, ms * 800 / double(pcm.size() / 2), s.race->report().beeps, s.race->report().starts);
} catch (const std::exception& e) { std::printf("Error: %s\n", e.what()); return 1; }
#endif
