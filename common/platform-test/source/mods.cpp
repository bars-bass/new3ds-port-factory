#include "mods.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <sys/stat.h>

ModInfo g_mods[MOD_COUNT] = {
    {"hero_switch", "Смена героя", "X меняет героя в любой момент", "co-op mod (Qupci)", false},
    {"infinite_potion", "Бесконечное зелье", "Сила зелья не кончается", "QoL (AdrienTD)", false},
    {"wide_fov", "Широкий обзор", "Камера видит больше по бокам", "QoL (AdrienTD)", false},
    {"free_camera", "Камера на C-стике", "Свободное вращение камеры", "QoL (AdrienTD)", false},
    {"double_romans", "Вдвое больше римлян", "Отряды в два раза больше", "co-op mod (Qupci)", false},
    {"individual_hero", "Отдельное здоровье", "У каждого героя свои жизни", "co-op mod (Qupci)", false},
    {"second_chance", "Второй шанс", "Напарник поднимает упавшего", "co-op mod (Qupci)", false},
    {"stereo", "Стерео 3D", "Глубина по ползунку консоли", "3DS", false},
};
std::vector<Pack> g_packs;
std::vector<LevelRef> g_levels;

static std::vector<std::string> list(const std::string& dir) {
    std::vector<std::string> out;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) if (e->d_name[0] != '.') out.push_back(e->d_name);
        closedir(d);
    }
    std::sort(out.begin(), out.end());
    return out;
}
static std::string iniValue(const std::string& path, const char* key) {
    std::string out; char line[256]; size_t n = strlen(key);
    if (FILE* f = fopen(path.c_str(), "r")) {
        while (fgets(line, sizeof line, f)) if (!strncmp(line, key, n) && line[n] == '=') { out = line + n + 1; break; }
        fclose(f);
    }
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r' || out.back() == ' ')) out.pop_back();
    return out;
}

void modsLoad() {
    mkdir("sdmc:/3ds", 0777); mkdir(DATA_DIR, 0777); mkdir(DATA_DIR "/mods", 0777); mkdir(DATA_DIR "/levels", 0777);
    const std::string cfg = DATA_DIR "/settings.ini";
    for (auto& m : g_mods) { std::string v = iniValue(cfg, m.key); if (!v.empty()) m.on = v == "1"; }
    g_packs.clear();
    for (auto& id : list(DATA_DIR "/mods")) {
        std::string ini = std::string(DATA_DIR "/mods/") + id + "/mod.ini", name = iniValue(ini, "name");
        if (name.empty()) continue;
        g_packs.push_back({id, name, iniValue(ini, "author"), iniValue(cfg, ("pack." + id).c_str()) == "1"});
    }
    levelsScan();
}

void modsSave() {
    if (FILE* f = fopen(DATA_DIR "/settings.ini", "w")) {
        for (auto& m : g_mods) fprintf(f, "%s=%d\n", m.key, m.on);
        for (auto& p : g_packs) fprintf(f, "pack.%s=%d\n", p.id.c_str(), p.on);
        fclose(f);
    }
}

static void addLevels(const std::string& dir, const std::string& source) {
    for (auto& f : list(dir)) {
        size_t n = f.size();
        if (n < 5 || f.substr(n - 4) != ".xlv") continue;
        std::string base = f.substr(0, n - 4), title = iniValue(dir + "/" + base + ".ini", "name");
        LevelRef ref{dir + "/" + f, title.empty() ? base : title, source};
        // Уровень мода с тем же именем файла заменяет исходный.
        bool replaced = false;
        for (auto& l : g_levels) if (l.path.substr(l.path.rfind('/') + 1) == f) { l = ref; replaced = true; }
        if (!replaced) g_levels.push_back(ref);
    }
}
void levelsScan() {
    g_levels.clear();
    addLevels("romfs:/levels", "порт");
    addLevels(DATA_DIR "/levels", "игра");
    for (auto& p : g_packs) if (p.on) addLevels(std::string(DATA_DIR "/mods/") + p.id + "/levels", p.name);
}
