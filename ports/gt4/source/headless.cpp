#include "headless.h"
#include "base/ee_float.h"
#include "gt4r/disc/disc.h"
#include "gt4r/sim/ai/run.h"
#include "gt4r/sim/session.h"
#include <cstring>
namespace head {
const std::vector<std::string> kCars = {"nsx_r_02", "lancer_evo8_gsr_03", "integra_r_98", "civic_r_98", "z_act_70", "s500_63"};
struct Enough {};
RaceResult race(gt4r::Disc& disc, const RaceSpec& spec, bool keep, uint64_t (*now)()) {
    using namespace gt4r;
    RaceResult r;
    r.course = spec.course;
    r.hash = 1469598103934665603ull;
    const size_t n = spec.cars.size();
    r.top_kmh.resize(n);
    if (spec.steps) r.step_us.reserve(size_t(spec.steps));
#if GT4_HWFLOAT
    gt3r::ee::hw::Scope ee_rounding; // округление к нулю и без денормалей, как у PS2
#endif
    uint64_t last = 0;
    int step = 0;
    // Время шага – от конца прошлого обратного вызова до начала этого: свои подсчёты в него не входят.
    auto on_step = [&](const sim::Session& s, const sim::ai::Field&) {
        const uint64_t t = now();
        if (last) r.step_us.push_back(uint32_t(t - last));
        for (size_t i = 0; i < n; ++i) {
            const race::CarState& c = s.cars()[i];
            const Sample a{c.position.x, c.position.y, c.position.z, c.speed, c.course_v, c.lap};
            uint32_t w[6];
            std::memcpy(w, &a, sizeof w);
            for (uint32_t v : w) r.hash = (r.hash ^ v) * 1099511628211ull;
            if (c.speed * 3.6f > r.top_kmh[i]) r.top_kmh[i] = c.speed * 3.6f;
            if (keep) r.trace.push_back(a);
        }
        if (++step == spec.steps) throw Enough{};
        last = now();
    };
    try {
        const sim::ai::FieldRun f = sim::ai::run_field(disc, spec.course, spec.cars, spec.laps, {}, 0, on_step);
        r.lap_m = f.lap_length;
        for (const auto& c : f.cars) r.laps.push_back(c.laps);
    } catch (const Enough&) {}
    return r;
}
}
