#ifdef __3DS__
#include "music.h"
#include "formats/ps_adpcm.h"
#include <algorithm>
#include <cstring>
#include <dirent.h>
bool Music::start(const std::string& dir) {
    dir_ = dir + "music/";
    if (::DIR* d = opendir(dir_.c_str())) { while (dirent* e = readdir(d)) if (strstr(e->d_name, ".ads")) have_.push_back(e->d_name); closedir(d); }
    std::sort(have_.begin(), have_.end());
    for (const auto& h : have_) if (h.find("race") == 0) songs_.push_back(h);
    if (FILE* f = fopen((dir_ + "racing.txt").c_str(), "r")) { char l[256]; while (fgets(l, sizeof l, f)) l[strcspn(l, "|\r\n")] = 0, racing_.push_back(l); fclose(f); }
    next_ = songs_.empty() ? 0 : size_t(osGetTime()) % songs_.size();
    LightLock_Init(&lock_), LightEvent_Init(&wake_, RESET_ONESHOT);
    pcm_ = static_cast<s16*>(linearAlloc(kBuf * kFrames * 4));
    if (!pcm_) return false;
    ::s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    thread_ = threadCreate(entry, this, 16 * 1024, prio - 2, 0, false);
    return thread_ != nullptr;
}
void Music::stop() {
    quit_ = true, LightEvent_Signal(&wake_);
    if (thread_) threadJoin(thread_, U64_MAX), threadFree(thread_), thread_ = nullptr;
    if (pcm_) linearFree(pcm_), pcm_ = nullptr;
}
gt4r::audio::StreamPlayer Music::player() {
    gt4r::audio::StreamPlayer p;
    p.play = [this](const std::string& path, bool, float level) {
        std::string name = path.substr(path.find_last_of('/') + 1);
        // Гоночные играют по кругу из тех, что есть на карте, начиная со случайной.
        if (std::find(racing_.begin(), racing_.end(), name) != racing_.end()) {
            if (songs_.empty()) return false;
            name = songs_[next_++ % songs_.size()];
        } else if (std::find(have_.begin(), have_.end(), name) == have_.end()) return false;
        LightLock_Lock(&lock_), want_ = dir_ + name, LightLock_Unlock(&lock_);
        level_ = level, playing_ = true, paused_ = false, change_ = true, LightEvent_Signal(&wake_);
        return true;
    };
    p.stop = [this] { LightLock_Lock(&lock_), want_.clear(), LightLock_Unlock(&lock_), playing_ = false, change_ = true, LightEvent_Signal(&wake_); };
    p.pause = [this](bool on) { paused_ = on, ndspChnSetPaused(kCh, on); };
    p.playing = [this] { return playing_.load(); };
    return p;
}
bool Music::open(const std::string& path) {
    if (f_) fclose(f_), f_ = nullptr;
    if (path.empty()) return false;
    f_ = fopen(path.c_str(), "rb");
    unsigned h[10]; // SShd, размер, формат, частота, каналы, чередование, повтор ×2, SSbd, размер данных
    if (!f_ || fread(h, 40, 1, f_) != 1 || memcmp(h, "SShd", 4) || memcmp(&h[8], "SSbd", 4) || h[2] != 0x10 || h[4] < 1 || h[4] > 2 || h[5] % 16 || h[5] == 0 || h[5] > 0x8000) return false;
    rate_ = h[3], chans_ = h[4], gap_ = h[5], left_ = h[9], raw_.assign(gap_ * chans_, 0), at_ = gap_, memset(hist_, 0, sizeof hist_);
    return true;
}
bool Music::fill(ndspWaveBuf& w) {
    s16* out = const_cast<s16*>(w.data_pcm16);
    int n = 0;
    s16 t[28];
    for (; n < kFrames; n += 28) {
        if (at_ >= gap_) {
            if (left_ < raw_.size() || fread(raw_.data(), 1, raw_.size(), f_) != raw_.size()) break;
            left_ -= unsigned(raw_.size()), at_ = 0;
        }
        for (unsigned c = 0; c < chans_; ++c) {
            gt3r::PsAdpcmDecoder d;
            d.hist1 = hist_[c][0], d.hist2 = hist_[c][1];
            d.decode_frame(&raw_[gap_ * c + at_], t);
            hist_[c][0] = d.hist1, hist_[c][1] = d.hist2;
            for (int i = 0; i < 28; ++i) out[(n + i) * 2 + int(c)] = t[i];
        }
        if (chans_ == 1) for (int i = 0; i < 28; ++i) out[(n + i) * 2 + 1] = out[(n + i) * 2];
        at_ += 16;
    }
    if (!n) return false;
    played_ += size_t(n) * 4, w.nsamples = ::u32(n), DSP_FlushDataCache(out, ::u32(n) * 4), ndspChnWaveBufAdd(kCh, &w);
    return true;
}
void Music::run() {
    bool live = false;
    while (!quit_) {
        if (change_.exchange(false)) {
            LightLock_Lock(&lock_);
            const std::string p = want_;
            LightLock_Unlock(&lock_);
            ndspChnWaveBufClear(kCh);
            live = open(p);
            if (!live) playing_ = false;
            else {
                ndspChnReset(kCh), ndspChnSetInterp(kCh, NDSP_INTERP_LINEAR), ndspChnSetFormat(kCh, NDSP_FORMAT_STEREO_PCM16), ndspChnSetRate(kCh, float(rate_));
                float mix[12] = {level_ * 0.5f, level_ * 0.5f}; // как у движка: эффекты и музыка через один множитель
                ndspChnSetMix(kCh, mix);
                for (int i = 0; i < kBuf; ++i) memset(&buf_[i], 0, sizeof buf_[i]), buf_[i].data_pcm16 = pcm_ + i * kFrames * 2, buf_[i].status = NDSP_WBUF_DONE;
            }
        }
        if (live && !paused_) {
            bool any = false, more = true;
            for (auto& w : buf_) { if (more && w.status == NDSP_WBUF_DONE) more = fill(w); any |= w.status != NDSP_WBUF_DONE; }
            if (!any) live = false, playing_ = false;
        }
        LightEvent_WaitTimeout(&wake_, 40'000'000);
    }
    ndspChnWaveBufClear(kCh);
    if (f_) fclose(f_), f_ = nullptr;
}
#endif
