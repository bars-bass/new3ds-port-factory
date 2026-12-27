#pragma once
// Голоса SPU2 на звуковом чипе 3DS. Интерфейс – как у VoiceMixer движка, но голоса «виртуальные»: 46 штук считаются
// (положение, огибающая), а звучат 22 самых громких – каждый на своём канале ndsp. На ПК те же каналы смешивает mix() – для сверки.
// Всё, кроме конструктора, вызывать из одного потока. Реверберации нет.
#include "base/bytes.h"
#include "audio/spu_reverb.h" // только имена режимов
#include "formats/ps_adpcm.h"
#include <array>
#include <functional>
#include <map>
#include <memory>
#ifdef __3DS__
#include <3ds.h>
#endif
namespace gt3r {
enum class VoiceBus : u8 { Effects, Music };
struct VoiceId { u32 value = 0; bool valid() const { return value != 0; } bool operator==(const VoiceId&) const = default; };
struct VoiceParams {
    std::shared_ptr<const Bytes> data;
    u32 start = 0;
    u16 pitch = 0x1000;
    s16 vol_l = 0x3FFF, vol_r = 0x3FFF;
    u16 adsr1 = 0x000F, adsr2 = 0x0003;
    bool reverb = false;
    u8 priority = 0;
    VoiceBus bus = VoiceBus::Effects;
};

class VoiceMixer {
public:
    static constexpr int kVoices = 46, kMaxVoices = 46, kSpareVoices = 2, kAllVoices = 48, kChannels = 22;
    static constexpr u32 kRate = 48000;
    static constexpr float kOutputTrim = 0.5f;
    ~VoiceMixer();
    VoiceId key_on(const VoiceParams& p);
    VoiceId key_on_spare(int, const VoiceParams&) { return {}; }
    void key_off(VoiceId v);
    void stop(VoiceId v);
    void stop_all();
    void set_pitch(VoiceId v, u16 pitch);
    void set_volume(VoiceId v, s16 l, s16 r);
    void set_volume_ramp(bool) {}
    void set_priority(VoiceId v, u8 p) { if (Voice* x = find(v)) x->priority = p; }
    bool playing(VoiceId v) const { return const_cast<VoiceMixer*>(this)->find(v) != nullptr; }
    int active_voices() const { int n = 0; for (auto& v : voices_) n += v.phase != Phase::Off; return n; }
    int keyed_voices() const { return active_voices(); }
    int voice_limit() const { return kVoices; }
    static u16 hardware_pitch(u16 p) { return u16(std::min<u32>((u32(p) * 0xEB3) >> 12, 0x4000)); }
    void set_surround_cue(bool on) { cue_ = on; }
    bool surround_cue() const { return cue_; }
    void set_reverb(int, s16 l, s16) { reverb_ = l; }
    void set_reverb_depth(s16 l, s16) { reverb_ = l; }
    s16 reverb_depth() const { return reverb_; }
    void set_tick_hook(std::function<void()> hook, u32 samples) { hook_ = std::move(hook), tick_ = samples; }
    void set_master_volume(float v) { master_ = v; }
    // Один шаг 1/60 с: драйвер движка, огибающие, раздача каналов.
    void step();
    int sounding() const { int n = 0; for (auto& c : chan_) n += c.voice >= 0; return n; }
    size_t decoded_bytes() const { return decoded_; }
#ifndef __3DS__
    void mix(s16* out, size_t frames);
#endif
private:
    enum class Phase : u8 { Off, Attack, Decay, Sustain, Release };
    struct Sample { // распакованный звук; loop < 0 – без повтора
        std::shared_ptr<const Bytes> keep;
        s16* pcm = nullptr;
        s32 n = 0, loop = -1;
        ~Sample();
    };
    struct Voice {
        u32 gen = 0;
        Phase phase = Phase::Off;
        std::shared_ptr<const Sample> s;
        double pos = 0;
        u16 pitch = 0x1000, adsr1 = 0, adsr2 = 0;
        s16 l = 0, r = 0;
        u8 priority = 0;
        s32 env = 0;
        u32 count = 0;
        int chan = -1;
    };
    struct Chan {
        int voice = -1, fade = 0; // fade: голос снят, последний шаг тишины перед очисткой
        std::shared_ptr<const Sample> s;
        float gl = 0, gr = 0, rate = 0;
#ifdef __3DS__
        ndspWaveBuf buf[2] = {};
#else
        double pos = 0; float hl = 0, hr = 0;
#endif
    };
    Voice* find(VoiceId v);
    std::shared_ptr<const Sample> decode(const std::shared_ptr<const Bytes>& data, u32 start);
    static bool env_tick(Voice& v, int rate, int mask, bool exponential, bool decrease, int& frames); // frames – сколько отсчётов ещё осталось
    static void envelope(Voice& v, int frames);
    void release_channel(Voice& v);
    void chan_start(int c, const Voice& v);
    void chan_set(int c);
    void chan_clear(int c);
    std::array<Voice, kVoices> voices_;
    std::array<Chan, kChannels> chan_;
    std::map<std::pair<const Bytes*, u32>, std::shared_ptr<const Sample>> cache_;
    std::function<void()> hook_;
    u32 tick_ = 800, until_ = 0, gen_ = 0;
    size_t decoded_ = 0;
    float master_ = kOutputTrim;
    s16 reverb_ = 0;
    bool cue_ = false;
};
}
