// «Своя музыка игрока» из GT4 Revisited: порт её не включает (RaceSound держит нулевой указатель), нужны только имена.
#include "gt4r/audio/your_music.h"
namespace gt3r::race {
const CustomSong* MusicLibrary::find(u64) const { return nullptr; }
void MusicLibrary::racing() {}
}
namespace gt4r::audio {
bool YourMusic::can_play(const RaceSong&, const RacePlaylist*) const { return false; }
float YourMusic::gain(u64) const { return 1; }
RaceSong YourMusic::next(RacePlaylist*, int) { return {}; }
void YourMusic::started(const RaceSong&) {}
}
