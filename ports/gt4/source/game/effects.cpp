#ifdef __3DS__
#include "effects.h"
#include <algorithm>
#include <cmath>
#include <cstring>
using gt3r::render::dot;
using gt3r::render::length;
using gt3r::render::normalize;
static float fl(const uint8_t* e, size_t o) { float v; memcpy(&v, e + o, 4); return v; }
static Vec3 v3(const uint8_t* e, size_t o) { return {fl(e, o), fl(e, o + 4), fl(e, o + 8)}; }

Light light_at(const gt4r::course::Runway& road, const uint8_t* e, const gt4r::race::Vec3& at, float* shadow) {
    Light out{{0, 1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
    auto amb = [&](size_t o, float k) { for (size_t i = 0; i < 3; ++i) out.amb[i] += fl(e, o + 4 * i) * k; };
    amb(0xEF0, 1);
    *shadow = 1;
    float sun = 1, sky = 1;
    const float top = at.y + 2;
    if (road.lamps.empty()) {
        road.light_at(at.x, at.z, top, sun, sky);
        auto part = [&](size_t p1, size_t p2) { const float a = fl(e, p1), b = fl(e, p2); return b + (1 - b) * sky * (1 - (1 - a) * (1 - sun)); };
        const float sa = part(0xAC8, 0xACC), sd = part(0xAB4, 0xABC), ss = part(0xAC0, 0xAC4);
        uint32_t mask;
        memcpy(&mask, e + 0x10, 4);
        for (size_t n = 0; n < 4; ++n) if (mask >> n & 1) amb(0xE0 + 0x80 * n, sa);
        out.dir = normalize(v3(e, 0xD0));
        for (size_t i = 0; i < 3; ++i) out.dif[i] = std::max(0.0f, fl(e, 0xF0 + 4 * i) * sd), out.spec[i] = std::max(0.0f, fl(e, 0x100 + 4 * i) * ss);
        const float shade = fl(e, 0xAB8), lit = fl(e, 0xAB0);
        if (lit > 0) *shadow = std::clamp((shade + (lit - shade) * sun) * sky / lit, 0.0f, 1.0f);
        return out;
    }
    float y = 0, best = 0;
    int t = -1;
    if (!road.height_at(at.x, at.z, top, y, &t) || t < 0) return out;
    const int first = road.vertices[road.triangles[size_t(t)].v[0]].a;
    if (first < 0) return out;
    for (size_t i = 0; i < road.lamps_per_list && size_t(first) + i < road.lamp_lists.size(); ++i) {
        const int k = road.lamp_lists[size_t(first) + i];
        if (k < 0 || size_t(k) >= road.lamps.size()) continue;
        const auto& l = road.lamps[size_t(k)];
        if (l.kind < 0 || l.kind > 3) continue;
        const size_t o = 0xD0 + 0x80 * size_t(l.kind);
        Vec3 dir{l.pos.x, l.pos.y, l.pos.z};
        float w = 1;
        if (l.point) {
            const Vec3 d = dir - Vec3{at.x, at.y, at.z};
            const float dist = std::max(length(d), 1e-4f), den = fl(e, o + 0x4C) + fl(e, o + 0x50) * dist + fl(e, o + 0x54) * dist * dist, cut = fl(e, o + 0x48);
            dir = d * (1 / dist), w = den > 1e-6f ? 1 / den : 0;
            if (cut != 180) { const float along = std::max(dot(dir, Vec3{l.axis.x, l.axis.y, l.axis.z}), 0.0f); w = std::cos(cut * 3.14159265f / 180) <= along ? w * std::pow(along, fl(e, o + 0x44)) : 0; }
        }
        w = std::min(w, 4.0f), amb(o + 0x10, w);
        if (w <= best) { amb(o + 0x20, w * 0.25f); continue; } // слабые фонари – ровной добавкой
        for (size_t c = 0; c < 3; ++c) out.amb[c] += out.dif[c] * 0.25f, out.dif[c] = fl(e, o + 0x20 + 4 * c) * w, out.spec[c] = fl(e, o + 0x30 + 4 * c) * w;
        best = w, out.dir = normalize(dir);
    }
    return out;
}

Effects::Effects() {
    smoke_v_ = static_cast<G4Vert*>(linearAlloc(sizeof(G4Vert) * kPuffs * 4 * 2)), mark_v_ = static_cast<G4Vert*>(linearAlloc(sizeof(G4Vert) * kMarks * 4));
    idx_ = static_cast<u16*>(linearAlloc(2 * 6 * kPuffs));
    if (idx_) { for (int q = 0; q < kPuffs; ++q) { const u16 b = u16(q * 4), s[6] = {b, u16(b + 1), u16(b + 2), b, u16(b + 2), u16(b + 3)}; memcpy(idx_ + q * 6, s, 12); } GSPGPU_FlushDataCache(idx_, 2 * 6 * kPuffs); }
}
Effects::~Effects() { linearFree(smoke_v_), linearFree(mark_v_), linearFree(idx_); }

static int smoke_kind(int s) { return s == 2 ? 1 : s == 3 ? 2 : s == 4 ? 3 : s == 5 ? 4 : s == 6 || s >= 12 ? 5 : 0; }
void Effects::step(const std::vector<gt4r::race::CarState>& cars, const std::vector<float>& width, const std::vector<float>& shade, const uint8_t* env, const Vec3& eye) {
    if (!smoke_v_ || !mark_v_ || !idx_ || !env) return;
    constexpr float dt = 1 / 60.0f;
    static const float kT1[8] = {0.9953f, 0.0044f, 0.1186f, 0.5101f, 0.0353f, 0.7672f, 0.2763f, 0.9419f}, kT2[8] = {0.0066f, 1.0f, 0.7265f, 0.4041f, 0.9955f, 0.177f, 0.6997f, 0.0529f};
    ++steps_;
    for (Puff& p : puffs_) if (p.live) {
        const size_t o = 0x4D0 + 0x44 * size_t(p.kind);
        p.rot += (p.right ? 1.0f : -1.0f) * fl(env, o + 0x1C) * kT2[p.pic] / std::clamp(p.size, 0.1f, 1.0f) * dt;
        p.size += fl(env, o + 0x14) * p.grow * dt, p.strength -= fl(env, o + 0x20) * p.fade * dt, p.vy -= 9.81f * fl(env, o + 0x2C) * dt, p.pos.y += p.vy * dt;
        p.live = p.strength > 0;
    }
    for (size_t c = 0; c < cars.size() && c < 6; ++c) for (int w = 0; w < 4; ++w) {
        const auto& s = cars[c];
        const auto& q = s.wheels[w];
        Trail& t = trail_[c][w];
        if (!q.on_ground) { t.on = false; continue; }
        const Vec3 at{q.center.x, q.ground_given ? q.ground : s.position.y, q.center.z}, away = at - eye;
        const int surface = (q.surface & 2) && !q.material ? 12 : q.material, kind = smoke_kind(surface);
        const size_t o = 0x4D0 + 0x44 * size_t(kind);
        if (q.smoke > 0.03f && ((steps_ + u32(w)) & 1) && fl(env, o + 0x0C) >= 0.01f && dot(away, away) < 90 * 90) {
            Puff* p = &puffs_[0];
            for (Puff& x : puffs_) { if (!x.live) { p = &x; break; } if (x.strength * x.weight < p->strength * p->weight) p = &x; }
            const float mix = fl(env, o + 0x30), floor = fl(env, 0x910), sun = floor + (1 - floor) * shade[c];
            uint32_t n;
            memcpy(&n, env + o + 0x40, 4);
            p->live = true, p->right = w & 1, p->kind = uint8_t(kind), p->pic = uint8_t(rng_ >> 9 & 7);
            p->strength = std::min(1.0f, q.smoke) * kT1[p->pic], p->weight = p->strength + (1 - p->strength) * mix, p->size = fl(env, o + 0x10) * p->strength;
            p->vy = fl(env, o + 0x18) * (1 + (rnd() - 0.2f) * 0.3f), p->rot = rnd() * 360, p->fade = std::min(255.0f, 1 + rnd() * (float(n) + 0.2f)), p->grow = 1 + (rnd() - 0.5f) * 0.2f, p->opacity = fl(env, o + 0x0C), p->pos = at;
            for (size_t k = 0; k < 3; ++k) p->rgb[k] = uint8_t(std::clamp(fl(env, o + 4 * k) * sun, 0.0f, 1.0f) * 255);
        }
        // След: только на твёрдой дороге и только когда шина скользит.
        const bool mark = kind == 0 && q.slip > 0.55f && std::fabs(s.speed) > 1.5f && dot(away, away) < 120 * 120;
        if (!mark) { t.on = false; continue; }
        const float half = width[c * 2 + size_t(w / 2)] * 0.42f;
        const Vec3 side{s.right.x * half, s.right.y * half, s.right.z * half}, l = at - side, r = at + side;
        if (t.on && length(at - t.at) < 0.45f) continue;
        if (t.on && length(at - t.at) < 4) {
            if (marks_[chunk_] == kChunk) chunk_ = (chunk_ + 1) % (kMarks / kChunk), marks_[chunk_] = 0;
            if (!marks_[chunk_]) origin_[chunk_] = at;
            G4Vert* v = mark_v_ + (chunk_ * kChunk + marks_[chunk_]) * 4;
            const Vec3 p[4] = {t.l, t.r, r, l};
            const uint8_t a = uint8_t(60 + 80 * std::min(1.0f, q.slip));
            for (int k = 0; k < 4; ++k) { const Vec3 d = p[k] - origin_[chunk_]; v[k] = {{d.x, d.y + 0.015f, d.z}, {0, 0}, {6, 6, 6, a}, {0, 127, 0, 64}}; }
            GSPGPU_FlushDataCache(v, sizeof(G4Vert) * 4);
            ++marks_[chunk_];
        }
        t.on = true, t.l = l, t.r = r, t.at = at;
    }
}
void Effects::draw_marks() { if (idx_ && mark_v_) for (int c = 0; c < kMarks / kChunk; ++c) draw_dynamic(mark_v_ + c * kChunk * 4, u32(marks_[c] * 6), idx_, origin_[c], nullptr, G4_BLEND); }
void Effects::draw_smoke(const Vec3& eye, const Vec3& right, const Vec3& up, const Vec3& forward, C3D_Tex* tex) {
    if (!smoke_v_ || !idx_) return;
    std::pair<float, const Puff*> order[kPuffs];
    int n = 0;
    for (const Puff& p : puffs_) if (p.live) { const float d = dot(p.pos - eye, forward); if (d > 0.3f && p.size < 1.3f * d) order[n++] = {-d, &p}; } // клуб прямо у камеры не рисуем: закрыл бы экран
    if (!n) return;
    std::sort(order, order + n, [](const auto& a, const auto& b) { return a.first < b.first; });
    turn_ ^= 1;
    G4Vert* const base = smoke_v_ + turn_ * kPuffs * 4;
    for (int i = 0; i < n; ++i) {
        const Puff& p = *order[i].second;
        const float r = p.rot * 3.14159265f / 180, cs = std::cos(r) * p.size, sn = std::sin(r) * p.size, u0 = 0.0039f + 0.25f * float(p.pic & 3), u1 = u0 + 0.2422f;
        const Vec3 x = right * cs + up * sn, y = up * cs - right * sn, at = p.pos - eye;
        const Vec3 c[4] = {at - x - y, at + x - y, at + x + y, at - x + y};
        const uint8_t a = uint8_t(std::clamp(1.99f * p.strength * p.weight * p.opacity, 0.0f, 1.0f) * 255);
        for (int k = 0; k < 4; ++k) base[i * 4 + k] = {{c[k].x, c[k].y, c[k].z}, {k == 0 || k == 3 ? u0 : u1, k < 2 ? 0.9922f : 0.0078f}, {p.rgb[0], p.rgb[1], p.rgb[2], a}, {0, 127, 0, 64}};
    }
    GSPGPU_FlushDataCache(base, u32(n) * 4 * sizeof(G4Vert));
    draw_dynamic(base, u32(n * 6), idx_, eye, tex, G4_BLEND);
}
#endif
