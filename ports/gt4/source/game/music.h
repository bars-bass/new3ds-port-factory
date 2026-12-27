#pragma once
// Музыка с карты: файлы .ads игры (PS-ADPCM стерео) из music/, свой поток и канал ndsp 23.
#include "gt4r/audio/menu_sound.h"
#include <3ds.h>
#include <atomic>
#include <cstdio>
#include <string>
#include <vector>
class Music {
public:
    bool start(const std::string& dir); // ложь – звук недоступен
    void stop();
    gt4r::audio::StreamPlayer player();
    size_t played() const { return played_; } // байт отдано чипу
private:
    static void entry(void* p) { static_cast<Music*>(p)->run(); }
    void run();
    bool open(const std::string& path);
    bool fill(ndspWaveBuf& w); // ложь – конец
    static constexpr int kCh = 23, kBuf = 4, kFrames = 28 * 256;
    std::string dir_, want_;
    std::vector<std::string> have_, songs_, racing_; // всё на карте; гоночные на карте; гоночные в игре
    LightLock lock_;
    LightEvent wake_;
    Thread thread_ = nullptr;
    std::atomic<bool> quit_{false}, playing_{false}, paused_{false}, change_{false};
    std::atomic<float> level_{0};
    size_t next_ = 0;
    std::atomic<size_t> played_{0};
    FILE* f_ = nullptr;
    unsigned rate_ = 48000, chans_ = 2, gap_ = 0x200, left_ = 0;
    std::vector<unsigned char> raw_;
    size_t at_ = 0;
    int hist_[2][2] = {};
    s16* pcm_ = nullptr;
    ndspWaveBuf buf_[kBuf] = {};
};
