#pragma once
// Звук гонки: RaceSound движка (моторы, шины, ветер, трасса, отсчёт, музыка) на своём наборе файлов – sound.dat и <машина>.snd.
#include "gt4r/audio/race_sound.h"
#include "gt4r/audio/sim_sound_state.h"
#include "gt4r/audio/sound_driver.h"
#include "gt4r/audio/sound_library.h"
#include "audio/voice_mixer.h"
#include "setup.h"
#include "vfs/vfs.h"
class GameSound {
public:
    // Файлов нет – исключение; гонка тогда идёт без звука.
    GameSound(const std::string& dir, const std::string& course, const std::vector<std::string>& cars, RaceSetup& setup, gt4r::audio::StreamPlayer music);
    void update(const gt4r::audio::SoundListener& at, int target); // раз в шаг физики
    gt3r::VoiceMixer mixer;
    std::unique_ptr<gt4r::audio::RaceSound> race;
private:
    std::vector<std::unique_ptr<Pack>> packs_;
    std::unique_ptr<gt3r::Vfs> vfs_;
    std::shared_ptr<gt4r::audio::SoundLibrary> library_;
    std::unique_ptr<gt4r::audio::SoundDriver> driver_;
    gt4r::audio::RaceSoundTables tables_;
    RaceSetup& setup_;
};
