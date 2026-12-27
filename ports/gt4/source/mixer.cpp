#if defined(__3DS__) || defined(GT4_MIX)
#include "audio/voice_mixer.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
namespace gt3r {
constexpr s32 kMax = 0x7FFF;
VoiceMixer::Sample::~Sample() {
#ifdef __3DS__
    linearFree(pcm);
#else
    std::free(pcm);
#endif
}
VoiceMixer::~VoiceMixer() { for (int c = 0; c < kChannels; ++c) chan_clear(c); }
VoiceMixer::Voice* VoiceMixer::find(VoiceId v) {
    if (!v.valid()) return nullptr;
    Voice& x = voices_[(v.value & 0xFF) % kVoices];
    return x.phase != Phase::Off && x.gen == v.value >> 8 ? &x : nullptr;
}
std::shared_ptr<const VoiceMixer::Sample> VoiceMixer::decode(const std::shared_ptr<const Bytes>& data, u32 start) {
    auto& slot = cache_[{data.get(), start}];
    if (slot) return slot;
    // Сначала длина и точка повтора по флагам кадров, потом распаковка.
    u32 end = start;
    s32 loop = -1;
    bool repeat = false;
    while (end + 16 <= data->size()) {
        const u8 f = (*data)[end + 1];
        if (f & 4) loop = s32((end - start) / 16 * 28);
        end += 16;
        if (f & 1) { repeat = (f & 2) != 0; break; }
    }
    auto s = std::make_shared<Sample>();
    s->keep = data, s->n = s32((end - start) / 16 * 28), s->loop = repeat ? std::max(loop, 0) : -1;
    if (!s->n) return nullptr;
    const size_t bytes = size_t(s->n) * 2;
#ifdef __3DS__
    s->pcm = static_cast<s16*>(linearAlloc(bytes));
#else
    s->pcm = static_cast<s16*>(std::malloc(bytes));
#endif
    if (!s->pcm) return nullptr;
    PsAdpcmDecoder d;
    for (u32 a = start, o = 0; a < end; a += 16, o += 28) d.decode_frame(data->data() + a, s->pcm + o);
#ifdef __3DS__
    DSP_FlushDataCache(s->pcm, u32(bytes));
#endif
    decoded_ += bytes;
    return slot = s;
}
VoiceId VoiceMixer::key_on(const VoiceParams& p) {
    if (!p.data) return {};
    int at = -1;
    for (int i = 0; i < kVoices && at < 0; ++i) if (voices_[size_t(i)].phase == Phase::Off) at = i;
    if (at < 0) return {};
    auto s = decode(p.data, p.start);
    if (!s) return {};
    Voice& v = voices_[size_t(at)];
    v = Voice{};
    gen_ = (gen_ + 1) & 0xFFFFFF;
    if (!gen_) gen_ = 1;
    v.gen = gen_, v.phase = Phase::Attack, v.s = std::move(s), v.pitch = hardware_pitch(p.pitch), v.l = p.vol_l, v.r = p.vol_r, v.adsr1 = p.adsr1, v.adsr2 = p.adsr2, v.priority = p.priority;
    return {v.gen << 8 | u32(at)};
}
void VoiceMixer::release_channel(Voice& v) { if (v.chan >= 0) { Chan& c = chan_[size_t(v.chan)]; c.voice = -1, c.fade = 1, c.gl = c.gr = 0, chan_set(v.chan), v.chan = -1; } }
void VoiceMixer::key_off(VoiceId id) { if (Voice* v = find(id)) if (v->phase != Phase::Release) v->phase = Phase::Release, v->count = 0; }
void VoiceMixer::stop(VoiceId id) { if (Voice* v = find(id)) release_channel(*v), v->phase = Phase::Off, v->s.reset(); }
void VoiceMixer::stop_all() { for (Voice& v : voices_) if (v.phase != Phase::Off) release_channel(v), v.phase = Phase::Off, v.s.reset(); }
void VoiceMixer::set_pitch(VoiceId id, u16 pitch) { if (Voice* v = find(id)) v->pitch = hardware_pitch(pitch); }
void VoiceMixer::set_volume(VoiceId id, s16 l, s16 r) { if (Voice* v = find(id)) v->l = l, v->r = r; }
// Огибающая SPU2 – по правилам микшера движка (engine/gt3r/src/audio/voice_mixer.cpp).
bool VoiceMixer::env_tick(Voice& v, int rate, int mask, bool exponential, bool decrease, int& frames) {
    s32 step = decrease ? -8 + (rate & 3) : 7 - (rate & 3);
    u32 inc = 0x8000;
    if (rate < 44) step <<= 11 - (rate >> 2);
    else if (rate >= 48) {
        const int shift = (rate >> 2) - 11;
        inc = shift >= 16 ? 0 : 0x8000u >> shift;
        if ((rate & mask) != mask) inc = std::max<u32>(inc, 1);
    }
    if (exponential) {
        if (decrease) step = s32((s64(step) * v.env) >> 15);
        else if (v.env > 0x6000) { if (rate < 40) step >>= 2; else if (rate >= 44) inc >>= 2; else step >>= 1, inc >>= 1; }
    }
    // До следующей ступени уровень не меняется: такие отсчёты проходим разом.
    if (inc == 0) { frames = 0; return true; }
    if (const int idle = std::min(frames, int((0x7FFF - v.count) / inc)); idle > 0) v.count += inc * u32(idle), frames -= idle;
    if (frames == 0) return true;
    --frames;
    v.count += inc;
    if (v.count & 0x8000) v.count = 0, v.env = std::clamp(v.env + step, 0, kMax);
    return decrease ? v.env > 0 : v.env < kMax;
}
void VoiceMixer::envelope(Voice& v, int frames) {
    while (frames > 0) switch (v.phase) {
        case Phase::Attack: if (!env_tick(v, (v.adsr1 >> 8) & 0x7F, 0x7F, (v.adsr1 & 0x8000) != 0, false, frames)) v.phase = Phase::Decay, v.count = 0; break;
        case Phase::Decay: {
            const s32 sustain = std::min(((v.adsr1 & 0xF) + 1) << 11, kMax);
            if (v.env <= sustain) { v.phase = Phase::Sustain, v.count = 0, --frames; break; }
            env_tick(v, ((v.adsr1 >> 4) & 0xF) << 2, 0xF << 2, true, true, frames);
            break;
        }
        case Phase::Sustain: {
            const bool down = (v.adsr2 & 0x4000) != 0;
            const int rate = (v.adsr2 >> 6) & 0x7F;
            if (rate == 0x7F || v.env == (down ? 0 : kMax)) return; // уровень больше не меняется
            env_tick(v, rate, 0x7F, (v.adsr2 & 0x8000) != 0, down, frames);
            break;
        }
        case Phase::Release: if (!env_tick(v, (v.adsr2 & 0x1F) << 2, 0x1F << 2, (v.adsr2 & 0x20) != 0, true, frames)) v.phase = Phase::Off; break;
        case Phase::Off: return;
    }
}
void VoiceMixer::step() {
    if (hook_) hook_();
    for (int c = 0; c < kChannels; ++c) if (chan_[size_t(c)].fade && --chan_[size_t(c)].fade == 0) chan_clear(c);
    float loud[kVoices];
    int order[kVoices], n = 0;
    for (int i = 0; i < kVoices; ++i) {
        Voice& v = voices_[size_t(i)];
        if (v.phase == Phase::Off) continue;
        envelope(v, int(tick_));
        if (v.phase == Phase::Off) { release_channel(v), v.s.reset(); continue; }
        const float l = float(v.env) * float(std::max(std::abs(int(v.l)), std::abs(int(v.r))));
        loud[i] = v.chan >= 0 ? l * 1.4f : l; // уже звучащий уступает не сразу
        if (l > 32767.0f * 20) order[n++] = i; // тише – не слышно
        else release_channel(v);
    }
    if (n > kChannels) {
        std::nth_element(order, order + kChannels, order + n, [&](int a, int b) { return loud[a] > loud[b]; });
        for (int k = kChannels; k < n; ++k) release_channel(voices_[size_t(order[k])]);
        n = kChannels;
    }
    for (int k = 0; k < n; ++k) {
        Voice& v = voices_[size_t(order[k])];
        const bool fresh = v.chan < 0;
        for (int c = 0; c < kChannels && v.chan < 0; ++c) if (chan_[size_t(c)].voice < 0 && !chan_[size_t(c)].fade) v.chan = c;
        if (v.chan < 0) continue; // канал освободится на следующем шаге
        Chan& c = chan_[size_t(v.chan)];
        const float g = master_ * float(v.env) / 32767.0f / 16383.0f;
        c.voice = order[k], c.gl = g * float(v.l), c.gr = g * float(v.r), c.rate = float(v.pitch) / 4096.0f * float(kRate);
        if (fresh) chan_start(v.chan, v);
        chan_set(v.chan);
    }
    for (Voice& v : voices_) {
        if (v.phase == Phase::Off) continue;
        v.pos += double(tick_) * v.pitch / 4096.0;
        if (v.pos < v.s->n) continue;
        if (v.s->loop >= 0 && v.s->loop < v.s->n) { const double len = v.s->n - v.s->loop; v.pos = v.s->loop + (v.pos - v.s->loop) - len * double(s64((v.pos - v.s->loop) / len)); }
        else { // звук кончился сам: канал доиграет хвост и освободится
            if (v.chan >= 0) chan_[size_t(v.chan)].voice = -1, chan_[size_t(v.chan)].fade = 3, v.chan = -1;
            v.phase = Phase::Off, v.s.reset();
        }
    }
}
#ifdef __3DS__
void VoiceMixer::chan_start(int c, const Voice& v) {
    Chan& x = chan_[size_t(c)];
    x.s = v.s;
    const s32 at = std::clamp(s32(v.pos), 0, v.s->n - 1), loop = v.s->loop;
    ndspChnReset(c), ndspChnSetInterp(c, NDSP_INTERP_LINEAR), ndspChnSetFormat(c, NDSP_FORMAT_MONO_PCM16), ndspChnSetRate(c, x.rate);
    chan_set(c);
    std::memset(x.buf, 0, sizeof x.buf);
    if (loop != 0 || at != 0) x.buf[0].data_vaddr = v.s->pcm + at, x.buf[0].nsamples = u32(v.s->n - at), ndspChnWaveBufAdd(c, &x.buf[0]);
    if (loop >= 0) x.buf[1].data_vaddr = v.s->pcm + loop, x.buf[1].nsamples = u32(v.s->n - loop), x.buf[1].looping = true, ndspChnWaveBufAdd(c, &x.buf[1]);
}
void VoiceMixer::chan_set(int c) {
    float mix[12] = {chan_[size_t(c)].gl, chan_[size_t(c)].gr};
    ndspChnSetMix(c, mix), ndspChnSetRate(c, std::max(chan_[size_t(c)].rate, 100.0f));
}
void VoiceMixer::chan_clear(int c) { ndspChnWaveBufClear(c), chan_[size_t(c)].s.reset(), chan_[size_t(c)].voice = -1; }
#else
void VoiceMixer::chan_start(int c, const Voice& v) { chan_[size_t(c)].s = v.s, chan_[size_t(c)].pos = v.pos, chan_[size_t(c)].hl = chan_[size_t(c)].hr = 0; }
void VoiceMixer::chan_set(int) {}
void VoiceMixer::chan_clear(int c) { chan_[size_t(c)].s.reset(), chan_[size_t(c)].voice = -1; }
void VoiceMixer::mix(s16* out, size_t frames) {
    for (size_t i = 0; i < frames; ++i) {
        if (until_ == 0) step(), until_ = tick_;
        --until_;
        float l = 0, r = 0;
        for (Chan& c : chan_) {
            if (!c.s) continue;
            const Sample& s = *c.s;
            s32 a = s32(c.pos), b = a + 1;
            if (a >= s.n) continue;
            if (b >= s.n) b = s.loop >= 0 ? s.loop : a;
            const float t = float(c.pos - a), x = float(s.pcm[a]) * (1 - t) + float(s.pcm[b]) * t;
            c.hl += (c.gl - c.hl) * 0.02f, c.hr += (c.gr - c.hr) * 0.02f; // чип сглаживает громкость внутри кадра
            l += x * c.hl, r += x * c.hr;
            c.pos += double(c.rate) / kRate;
            if (c.pos >= s.n && s.loop >= 0) c.pos -= s.n - s.loop;
        }
        out[2 * i] = s16(std::clamp(l, -32768.0f, 32767.0f)), out[2 * i + 1] = s16(std::clamp(r, -32768.0f, 32767.0f));
    }
}
#endif
}
#endif
