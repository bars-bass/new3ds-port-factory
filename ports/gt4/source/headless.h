#pragma once
// Гонка GT4 без графики: общая часть эталона на ПК и замера на консоли.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
namespace gt4r { class Disc; }
namespace head {
struct Sample { float x, y, z, speed, along; int32_t lap; };          // 24 байта, одна машина за один шаг
struct RaceSpec { std::string course; std::vector<std::string> cars; int laps = 1; int steps = 0; }; // steps 0 – до финиша
struct RaceResult {
    std::string course; float lap_m = 0; std::vector<std::vector<double>> laps; std::vector<float> top_kmh;
    std::vector<Sample> trace;                                         // шаг за шагом, внутри шага – машины по порядку
    std::vector<uint32_t> step_us;                                     // время каждого шага: водители + физика
    uint64_t hash = 0;                                                 // все биты состояния за всю гонку
};
extern const std::vector<std::string> kCars;                           // шесть разных машин, первая – «игрок»
RaceResult race(gt4r::Disc& disc, const RaceSpec& spec, bool keep_trace, uint64_t (*now_us)());
}
