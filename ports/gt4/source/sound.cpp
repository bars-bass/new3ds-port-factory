#if defined(__3DS__) || defined(GT4_SOUND)
#include "sound.h"
#include <cstring>
namespace audio = gt4r::audio;
GameSound::GameSound(const std::string& dir, const std::string& course, const std::vector<std::string>& cars, RaceSetup& setup, audio::StreamPlayer music) : setup_(setup) {
    packs_.push_back(std::make_unique<Pack>(dir + "sound.dat"));
    for (const std::string& c : cars) packs_.push_back(std::make_unique<Pack>(dir + "car/" + c + ".snd"));
    vfs_ = std::make_unique<gt3r::Vfs>([this](const std::string& n) -> std::optional<gt4r::Bytes> { for (auto& p : packs_) if (auto b = p->read(n)) return b; return std::nullopt; });
    const auto t = packs_[0]->read("tables");
    if (!t || t->size() != sizeof tables_) throw std::runtime_error("bad sound.dat");
    std::memcpy(&tables_, t->data(), sizeof tables_);
    audio::with_levels_at_once(mixer), audio::with_surround_cue(mixer);
    library_ = std::make_shared<audio::SoundLibrary>(*vfs_, "us");
    driver_ = std::make_unique<audio::SoundDriver>(mixer);
    mixer.set_tick_hook([this] { driver_->update(); }, audio::SoundDriver::kSamplesPerUpdate);
    race = std::make_unique<audio::RaceSound>(*vfs_, mixer, *driver_, library_, tables_, std::move(music));
    for (const std::string& c : cars) race->add_car(*setup.db, c);
    const Pack run(dir + "crs/" + course + ".run");
    if (const auto s = run.read("sound")) race->set_course(*s, setup.road);
}
void GameSound::update(const audio::SoundListener& at, int target) {
    std::vector<audio::CarSoundState> s;
    for (size_t i = 0; i < setup_.session->cars().size(); ++i) s.push_back(audio::sound_state(*setup_.session, i, &tables_));
    race->update(s, at, target); // (перегрузка с самим сеансом копит запись для повтора – память)
}
#endif
