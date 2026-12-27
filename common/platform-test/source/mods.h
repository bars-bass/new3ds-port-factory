// Встроенные моды (меняют правила) и папки с модами на SD (добавляют и заменяют уровни).
#pragma once
#include <string>
#include <vector>

enum ModId { MOD_SWITCH, MOD_POTION, MOD_WIDEFOV, MOD_FREECAM, MOD_DOUBLE, MOD_INDIVIDUAL, MOD_SECOND, MOD_STEREO, MOD_COUNT };
struct ModInfo { const char* key; const char* name; const char* desc; const char* origin; bool on; };
extern ModInfo g_mods[MOD_COUNT];
struct Pack { std::string id, name, author; bool on; };
struct LevelRef { std::string path, name, source; };

extern std::vector<Pack> g_packs;
extern std::vector<LevelRef> g_levels;
#define DATA_DIR "sdmc:/3ds/platform-test"

inline bool mod(ModId m) { return g_mods[m].on; }
void modsLoad();
void modsSave();
void levelsScan();   // игра, потом SD, потом включённые моды
