#pragma once
// Свет на машине по месту на трассе, дым и пыль, следы шин.
#include "model.h"
#include "gt4r/formats/course/runway.h"
#include "gt4r/race/simulation.h"
// Свет трассы (Env0) под точкой: днём – солнце и небо с поправкой на тень дороги, ночью – ближайшие фонари (правила car_light движка).
Light light_at(const gt4r::course::Runway& road, const uint8_t* env0, const gt4r::race::Vec3& at, float* shadow);
class Effects {
public:
    Effects();
    ~Effects();
    void step(const std::vector<gt4r::race::CarState>& cars, const std::vector<float>& tire_width, const std::vector<float>& shade, const uint8_t* env0, const Vec3& eye); // один шаг 1/60 с
    void draw_marks();
    void draw_smoke(const Vec3& eye, const Vec3& right, const Vec3& up, const Vec3& forward, C3D_Tex* tex);
private:
    static constexpr int kPuffs = 96, kMarks = 320, kChunk = 32;
    struct Puff { bool live; bool right; uint8_t kind, pic; float strength, weight, size, rot, vy, fade, grow, opacity; Vec3 pos; uint8_t rgb[3]; };
    struct Trail { bool on = false; Vec3 l, r, at; };
    Puff puffs_[kPuffs] = {};
    Trail trail_[6][4];
    Vec3 origin_[kMarks / kChunk];
    int marks_[kMarks / kChunk] = {}, chunk_ = 0, turn_ = 0;
    u32 steps_ = 0, rng_ = 0x12345678;
    G4Vert *smoke_v_, *mark_v_;
    u16* idx_;
    float rnd() { rng_ = rng_ * 1664525u + 1013904223u; return float(rng_ >> 8) / 16777216.0f; }
};
