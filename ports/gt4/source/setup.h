#pragma once
// Данные гонки без образа диска: gt4.dat (база машин и правил) и <трасса>.run (дорога и линии водителей). Пишет «gt4head pack».
#include "gt4r/formats/db/specdb.h"
#include "gt4r/formats/course/runway.h"
#include "gt4r/sim/ai/drivers.h"
#include "gt4r/sim/program.h"
#include "gt4r/sim/session.h"
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>
class Pack { // «GT4P», число записей, записи {смещение, размер, длина имени, имя}, данные
public:
    explicit Pack(const std::string& path);
    ~Pack() { if (f_) std::fclose(f_); }
    std::optional<gt4r::Bytes> read(const std::string& name) const;
    std::vector<std::string> list(const std::string& dir) const; // как list_dir движка
    static void write(const std::string& path, const std::map<std::string, gt4r::Bytes>& files);
private:
    FILE* f_ = nullptr;
    std::map<std::string, std::pair<uint32_t, uint32_t>> at_;
};
struct RaceSetup {
    std::unique_ptr<Pack> pack;
    std::unique_ptr<gt4r::db::SpecDb> db;
    gt4r::sim::Program program;
    std::unique_ptr<gt4r::sim::Session> session;
    std::unique_ptr<gt4r::sim::ai::Field> field;
    std::shared_ptr<const gt4r::course::Runway> road;
    // player_last: игрок (машина 0) стартует последним и едет без помощников водителя-компьютера; иначе всё как в эталоне.
    void open(const std::string& dir, const std::string& course, const std::vector<std::string>& cars, bool player_last, bool automatic = true, void (*say)(const char*) = nullptr);
};
gt4r::sim::Program bare_program(); // таблицы программы – из движка, сам образ программы не нужен
