#pragma once
#ifdef __3DS__
#include "../g4a.h"
#include "model.h"
#include "gt4r/formats/model/model_script.h"
#include "gt4r/race/simulation.h"
#include <array>
#include <string>
#include <vector>

class CourseAnim {
public:
    bool load(const std::string& path);
    void unload();
    bool ok() const { return h_ != nullptr; }
    void restart();
    void tick(float seconds, const std::vector<gt4r::race::CarState>& cars);
    void draw(const std::vector<gt4r::race::CarState>& cars, const gt3r::course::Visibility& vis, const Vec3& eye, bool late);
    ~CourseAnim() { unload(); }

private:
    struct Pose {
        int key = -1;
        float weight = 0;
        bool has_move = false;
        bool visible = false;
        u32 vert_at = 0;
        std::array<float, 16> move{};
    };
    float ask(gt4r::u32 id, std::span<const gt4r::u32> cells, const std::vector<gt4r::race::CarState>& cars) const;
    std::array<float, 16> move_matrix(uint32_t first, uint32_t count) const;

    uint8_t* data_ = nullptr;
    const G4AHead* h_ = nullptr;
    const G4AModel* models_ = nullptr;
    const G4AKey* keys_ = nullptr;
    const G4AMove* moves_ = nullptr;
    const G4Prim* prims_ = nullptr;
    const G4AAttr* attrs_ = nullptr;
    const G4APos* pos_ = nullptr;
    const uint16_t* idx_ = nullptr;
    u32 idx_at_ = 0;
    std::vector<Model::TexCmd> tex_;
    gt4r::mdls::Script script_;
    gt4r::mdls::ScriptState state_;
    double time_ = 0;
    std::vector<Pose> poses_;
    std::vector<uint8_t> vis_mark_;
    G4Vert* ring_[2] = {nullptr, nullptr};
    u32 ring_at_[2] = {0, 0};
    u32 ring_cap_ = 0;
    int ri_ = 0;
};
#endif
