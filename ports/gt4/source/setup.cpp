#include "setup.h"
#include "disc/core_image.h"
#include "gt4r/formats/course/course_file.h"
#include "gt4r/formats/course/runway.h"
#include "gt4r/sim/car_spec.h"
#include <cstring>
#include <stdexcept>
using gt4r::Bytes;
using gt4r::ByteSpan;
Pack::Pack(const std::string& path) {
    f_ = std::fopen(path.c_str(), "rb");
    uint32_t h[3];
    if (!f_ || std::fread(h, 12, 1, f_) != 1 || std::memcmp(h, "GT4P", 4)) throw std::runtime_error("cannot read " + path);
    Bytes t(h[2]);
    if (std::fread(t.data(), 1, t.size(), f_) != t.size()) throw std::runtime_error("short " + path);
    for (size_t o = 0, i = 0; i < h[1]; ++i) {
        uint32_t e[3];
        std::memcpy(e, &t.at(o), 12), o += 12;
        at_[std::string(reinterpret_cast<const char*>(&t.at(o)), e[2])] = {e[0], e[1]}, o += e[2];
    }
}
std::optional<Bytes> Pack::read(const std::string& name) const {
    const auto i = at_.find(name);
    if (i == at_.end()) return std::nullopt;
    Bytes b(i->second.second);
    if (std::fseek(f_, long(i->second.first), SEEK_SET) || std::fread(b.data(), 1, b.size(), f_) != b.size()) return std::nullopt;
    return b;
}
std::vector<std::string> Pack::list(const std::string& dir) const {
    std::vector<std::string> out;
    if (const auto b = read("dir:" + dir)) for (size_t i = 0, s = 0; i < b->size(); ++i) if ((*b)[i] == '\n') out.emplace_back(reinterpret_cast<const char*>(b->data()) + s, i - s), s = i + 1;
    return out;
}
void Pack::write(const std::string& path, const std::map<std::string, Bytes>& files) {
    uint32_t table = 0, at = 0;
    for (auto& [n, b] : files) table += 12 + uint32_t(n.size());
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) throw std::runtime_error("cannot write " + path);
    const uint32_t count = uint32_t(files.size());
    std::fwrite("GT4P", 4, 1, f), std::fwrite(&count, 4, 1, f), std::fwrite(&table, 4, 1, f);
    at = 12 + table;
    for (auto& [n, b] : files) { const uint32_t e[3] = {at, uint32_t(b.size()), uint32_t(n.size())}; std::fwrite(e, 12, 1, f), std::fwrite(n.data(), 1, n.size(), f), at += e[1]; }
    for (auto& [n, b] : files) std::fwrite(b.data(), 1, b.size(), f);
    std::fclose(f);
}
gt4r::sim::Program bare_program() { return gt4r::sim::Program::from_core(std::make_shared<gt3r::CoreImage>()); }
void RaceSetup::open(const std::string& dir, const std::string& course, const std::vector<std::string>& cars, bool player_last, bool automatic, void (*say)(const char*)) {
    namespace sim = gt4r::sim;
    auto tell = [&](const char* s) { if (say) say(s); };
    tell("Course");
    std::optional<gt4r::course::AiData> lines;
    {
        const Pack run(dir + "crs/" + course + ".run");
        const auto r = run.read("road"), a = run.read("ai");
        if (!r || !a) throw std::runtime_error("bad " + course + ".run");
        road = std::make_shared<const gt4r::course::Runway>(gt4r::course::Runway::parse(*r));
        lines = gt4r::course::AiData::parse(*a);
    }
    tell("Cars");
    pack = std::make_unique<Pack>(dir + "gt4.dat");
    const Pack* p = pack.get();
    db = std::make_unique<gt4r::db::SpecDb>([p](const std::string& n) { return p->read(n); }, [p](const std::string& d) { return p->list(d); }, "american");
    program = bare_program();
    std::vector<sim::Entry> entries(cars.size());
    for (size_t i = 0; i < cars.size(); ++i) {
        if (!sim::stock_car(*db, program, cars[i], entries[i].equipment)) throw std::runtime_error("no car " + cars[i]);
        if (i == 0) entries[i].automatic = automatic;
        if (player_last) entries[i].grid_place = i == 0 ? int(cars.size()) - 1 : int(i) - 1;
    }
    tell("Session");
    sim::Session::Options options;
    options.hold_steps = 0;
    session = std::make_unique<sim::Session>(*db, program, road, entries, sim::course_row(*db, course), &options);
    tell("Drivers");
    std::vector<size_t> drivers(cars.size());
    for (size_t i = 0; i < drivers.size(); ++i) drivers[i] = i;
    field = std::make_unique<sim::ai::Field>(*session, *lines, program, drivers, sim::ai::Pace{});
    field->apply_start_delays(*session);
    // Помощь и сцепление ИИ – всем машинам: пока едет человек, движок их не берёт, а под автопилотом без них мощные машины застревают.
    for (size_t car = 0; car < cars.size(); ++car) session->set_driver_aids(car, field->params(car).aids, field->params(car).grip);
}
