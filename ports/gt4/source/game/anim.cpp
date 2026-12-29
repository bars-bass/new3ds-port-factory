#ifdef __3DS__
#include "anim.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
using Mat = std::array<float, 16>;
constexpr Mat kId{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
Mat mul(const Mat& a, const Mat& b) {
    Mat r{};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 4; ++k) r[size_t(i * 4 + j)] += a[size_t(i * 4 + k)] * b[size_t(k * 4 + j)];
    return r;
}
Mat rot(float ax, float ay, float az, float rad) {
    const float len = std::sqrt(ax * ax + ay * ay + az * az);
    if (!(len > 0)) return kId;
    ax /= len, ay /= len, az /= len;
    const float c = std::cos(rad), s = std::sin(rad), t = 1 - c;
    return {t * ax * ax + c, t * ax * ay + s * az, t * ax * az - s * ay, 0,
            t * ax * ay - s * az, t * ay * ay + c, t * ay * az + s * ax, 0,
            t * ax * az + s * ay, t * ay * az - s * ax, t * az * az + c, 0, 0, 0, 0, 1};
}
float as_f(u32 v) { float f; std::memcpy(&f, &v, 4); return f; }
constexpr u32 kGpuBase = 0x18000000;
} // namespace

bool CourseAnim::load(const std::string& path) {
    unload();
    u32 size = 0;
    data_ = load_file_linear(path, "G4A2", size);
    if (!data_) return false;
    h_ = reinterpret_cast<const G4AHead*>(data_);
    if (size < sizeof *h_ || h_->size > size || !h_->nmodel) { unload(); return false; }
    models_ = reinterpret_cast<const G4AModel*>(data_ + h_->off_model);
    keys_ = reinterpret_cast<const G4AKey*>(data_ + h_->off_key);
    moves_ = reinterpret_cast<const G4AMove*>(data_ + h_->off_move);
    prims_ = reinterpret_cast<const G4Prim*>(data_ + h_->off_prim);
    attrs_ = reinterpret_cast<const G4AAttr*>(data_ + h_->off_attr);
    pos_ = reinterpret_cast<const G4APos*>(data_ + h_->off_pos);
    idx_ = reinterpret_cast<const uint16_t*>(data_ + h_->off_idx);
    idx_at_ = osConvertVirtToPhys(idx_) - kGpuBase;
    const G4Tex* ts = reinterpret_cast<const G4Tex*>(data_ + h_->off_tex);
    tex_.resize(h_->ntex);
    for (uint32_t i = 0; i < h_->ntex; ++i) tex_[i] = make_tex_cmd(ts[i], data_ + ts[i].off);
    // Восстанавливаем скрипт MDLS из заголовка G4A1.
    script_ = {};
    script_.register_cells = h_->scr_reg_cells;
    script_.second_cells = h_->scr_sec_cells;
    const int max_h = std::max(h_->time_cell, h_->step_cell);
    if (max_h >= 0) script_.host.resize(size_t(max_h) + 1);
    script_.models.resize(h_->scr_nmod);
    const G4AScrEntry* se = reinterpret_cast<const G4AScrEntry*>(data_ + h_->off_scr_mod);
    for (uint32_t i = 0; i < h_->scr_nmod; ++i) script_.models[i] = {se[i].setup, se[i].tick, se[i].draw};
    script_.code.assign(data_ + h_->off_scr_code, data_ + h_->off_scr_code + h_->scr_code_bytes);
    GSPGPU_FlushDataCache(data_, h_->size);
    // Двойной буфер в linear для морфинга вершин (хватает с запасом для видимых людей и флагов).
    ring_cap_ = 16384; // 16384 * 28 B = 448 КБ на кадр
    for (int i = 0; i < 2; ++i) {
        ring_[i] = static_cast<G4Vert*>(linearMemAlign(ring_cap_ * sizeof(G4Vert), 128));
        if (ring_[i]) ring_at_[i] = osConvertVirtToPhys(ring_[i]) - kGpuBase;
    }
    poses_.resize(h_->nmodel);
    uint32_t max_node = 0;
    for (uint32_t i = 0; i < h_->nmodel; ++i) max_node = std::max(max_node, models_[i].node);
    vis_mark_.assign(size_t(max_node) + 1, 0);
    restart();
    return true;
}

void CourseAnim::unload() {
    for (int i = 0; i < 2; ++i) { if (ring_[i]) linearFree(ring_[i]); ring_[i] = nullptr, ring_at_[i] = 0; }
    if (data_) linearFree(data_);
    data_ = nullptr, h_ = nullptr, models_ = nullptr, keys_ = nullptr, moves_ = nullptr, prims_ = nullptr, attrs_ = nullptr, pos_ = nullptr, idx_ = nullptr;
    tex_.clear(), poses_.clear(), vis_mark_.clear(), script_ = {}, state_ = {};
}

float CourseAnim::ask(gt4r::u32 id, std::span<const gt4r::u32> cells, const std::vector<gt4r::race::CarState>& cars) const {
    if (cells.size() < 3 || id > 2) return 0;
    const float x = as_f(cells[0]), y = as_f(cells[1]), z = as_f(cells[2]);
    if (id == 1) {
        float soonest = 1e9f;
        for (const auto& c : cars) {
            const float dx = x - c.position.x, dy = y - c.position.y, dz = z - c.position.z;
            const float closing = c.velocity.x * dx + c.velocity.y * dy + c.velocity.z * dz;
            if (std::fabs(closing) > 1e-3f) {
                const float t = (dx * dx + dy * dy + dz * dz) / closing;
                if (std::fabs(t) < std::fabs(soonest)) soonest = t;
            }
        }
        return soonest;
    }
    float best_d2 = 1e18f, bdx = 0, bdz = 0;
    bool found = false;
    for (const auto& c : cars) {
        const float dx = x - c.position.x, dy = y - c.position.y, dz = z - c.position.z;
        const float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 < best_d2) best_d2 = d2, bdx = dx, bdz = dz, found = true;
    }
    if (id == 0) return found ? std::sqrt(best_d2) : 1e9f;
    if (found && cells.size() >= 6) {
        const float fc = as_f(cells[3]), fs = as_f(cells[5]);
        return std::atan2(-bdx * fs + bdz * fc, -bdx * fc - bdz * fs);
    }
    return 0.0f;
}

void CourseAnim::restart() {
    if (!h_) return;
    state_ = gt4r::mdls::ScriptState(script_);
    time_ = 0;
    const gt4r::mdls::ScriptCallback none = [](gt4r::u32, std::span<const gt4r::u32>) { return 1e9f; };
    for (const auto& e : script_.models)
        if (e.setup >= 0) gt4r::mdls::run_script(script_, e.setup, state_, none);
}

void CourseAnim::tick(float seconds, const std::vector<gt4r::race::CarState>& cars) {
    if (!h_) return;
    time_ += std::trunc(double(seconds) * 1000.0);
    state_.set_host(h_->time_cell, u32(s32(time_)));
    state_.set_host_f(h_->step_cell, seconds);
    const gt4r::mdls::ScriptCallback cb = [&](gt4r::u32 id, std::span<const gt4r::u32> cells) { return ask(id, cells, cars); };
    for (const auto& e : script_.models)
        if (e.tick >= 0) gt4r::mdls::run_script(script_, e.tick, state_, cb);
}

std::array<float, 16> CourseAnim::move_matrix(uint32_t first, uint32_t count) const {
    auto f = [&](int32_t cell) { return cell >= 0 && size_t(cell) < state_.registers.size() ? state_.register_f(u32(cell)) : 0.0f; };
    constexpr float kRad = 3.14159265f / 180.0f;
    Mat out = kId;
    for (uint32_t i = 0; i < count; ++i) {
        const G4AMove& mv = moves_[first + i];
        Mat r = kId;
        switch (mv.op) {
        case 0x44: for (int k = 0; k < 16; ++k) r[size_t(k)] = f(mv.cell + k); break;
        case 0x45: r[12] = f(mv.cell), r[13] = f(mv.cell + 1), r[14] = f(mv.cell + 2); break;
        case 0x46: r[0] = f(mv.cell), r[5] = f(mv.cell + 1), r[10] = f(mv.cell + 2); break;
        case 0x48: r = rot(f(mv.cell + 1), f(mv.cell + 2), f(mv.cell + 3), f(mv.cell) * kRad); break;
        case 0x49: r = rot(1, 0, 0, f(mv.cell) * kRad); break;
        case 0x4A: r = rot(0, 1, 0, f(mv.cell) * kRad); break;
        case 0x4B: r = rot(0, 0, 1, f(mv.cell) * kRad); break;
        default: break;
        }
        out = mul(r, out);
    }
    return out;
}

void CourseAnim::draw(const std::vector<gt4r::race::CarState>& cars, const gt3r::course::Visibility& vis, const Vec3& eye, bool late) {
    if (!h_) return;
    if (!late) {
        const std::vector<uint16_t>* list = vis.visible(eye.x, eye.y, eye.z);
        if (list) {
            std::fill(vis_mark_.begin(), vis_mark_.end(), 0);
            for (uint16_t n : *list) if (n < vis_mark_.size()) vis_mark_[n] = 1;
        }
        const gt4r::mdls::ScriptCallback cb = [&](gt4r::u32 id, std::span<const gt4r::u32> cells) { return ask(id, cells, cars); };
        auto get_w = [&](int32_t cell) { return cell >= 0 ? std::clamp(state_.register_f(u32(cell)), 0.0f, 1.0f) : 0.0f; };
        ri_ ^= 1;
        u32 used = 0;
        G4Vert* dst_base = ring_[ri_];
        for (uint32_t i = 0; i < h_->nmodel; ++i) {
            const G4AModel& m = models_[i];
            Pose& p = poses_[i];
            p.visible = false;
            p.key = -1;
            if (m.node < script_.models.size() && script_.models[m.node].draw >= 0)
                gt4r::mdls::run_script(script_, script_.models[m.node].draw, state_, cb);
            if (list && (m.node >= vis_mark_.size() || !vis_mark_[m.node])) continue;
            int k = m.switch_cell >= 0 ? state_.register_i(u32(m.switch_cell)) : 0;
            if (m.switch2_cell >= 0) {
                const int kb = state_.register_i(u32(m.switch2_cell));
                if (k < 0 || kb < 0 || kb >= m.cases2 || uint32_t(k) >= m.key_count / uint32_t(m.cases2)) continue;
                k = k * m.cases2 + kb;
            }
            if (k < 0 || uint32_t(k) >= m.key_count) continue;
            const G4AKey& key = keys_[m.key_first + uint32_t(k)];
            if (!key.nvert || !key.prim_count) continue;
            // Дальние анимированные люди/флаги (> 240 м) пропускаем ради скорости 3DS.
            const float cx = (key.lo[0] + key.hi[0]) * 0.5f - eye.x, cz = (key.lo[2] + key.hi[2]) * 0.5f - eye.z;
            if (!m.move_count && (cx * cx + cz * cz > 240.0f * 240.0f || !box_seen(key.lo, key.hi))) continue;
            p.key = k;
            p.weight = get_w(m.weight_cell);
            p.has_move = m.move_count > 0;
            if (p.has_move) {
                Mat piv, inv;
                std::memcpy(piv.data(), m.pivot, 64);
                std::memcpy(inv.data(), m.pivot_inv, 64);
                p.move = mul(mul(inv, move_matrix(m.move_first, m.move_count)), piv);
                // Проверяем расстояние и обзор для движущихся моделей (люди на icerace, знаки seoul/lasvegas).
                const float mx = (key.lo[0] + key.hi[0]) * 0.5f, my = (key.lo[1] + key.hi[1]) * 0.5f, mz = (key.lo[2] + key.hi[2]) * 0.5f;
                const float wx = mx * p.move[0] + my * p.move[4] + mz * p.move[8] + p.move[12] - eye.x;
                const float wz = mx * p.move[2] + my * p.move[6] + mz * p.move[10] + p.move[14] - eye.z;
                if (wx * wx + wz * wz > 240.0f * 240.0f) continue;
            }
            if (!dst_base || used + key.nvert > ring_cap_) continue;
            const G4AAttr* a1 = attrs_ + key.attr_first;
            const G4APos* p1 = pos_ + key.pos_first;
            G4Vert* o = dst_base + used;
            const float w = p.weight;
            const bool pos_morph = key.pos_second != key.pos_first && w > 0.002f;
            const bool col_morph = key.attr_second != key.attr_first && w > 0.002f;
            if (pos_morph) {
                const G4APos* p2 = pos_ + key.pos_second;
                const float s1 = (1.0f - w) * key.scale, s2 = w * key.scale;
                for (uint32_t v = 0; v < key.nvert; ++v) {
                    o[v].pos[0] = float(p1[v].x) * s1 + float(p2[v].x) * s2;
                    o[v].pos[1] = float(p1[v].y) * s1 + float(p2[v].y) * s2;
                    o[v].pos[2] = float(p1[v].z) * s1 + float(p2[v].z) * s2;
                    o[v].uv[0] = a1[v].u, o[v].uv[1] = a1[v].v;
                    std::memcpy(o[v].rgba, a1[v].rgba, 4);
                    o[v].n[0] = o[v].n[1] = o[v].n[2] = o[v].n[3] = 0;
                }
            } else {
                const float s = key.scale;
                for (uint32_t v = 0; v < key.nvert; ++v) {
                    o[v].pos[0] = float(p1[v].x) * s;
                    o[v].pos[1] = float(p1[v].y) * s;
                    o[v].pos[2] = float(p1[v].z) * s;
                    o[v].uv[0] = a1[v].u, o[v].uv[1] = a1[v].v;
                    std::memcpy(o[v].rgba, a1[v].rgba, 4);
                    o[v].n[0] = o[v].n[1] = o[v].n[2] = o[v].n[3] = 0;
                }
            }
            if (col_morph) {
                const G4AAttr* a2 = attrs_ + key.attr_second;
                const float iw = 1.0f - w;
                for (uint32_t v = 0; v < key.nvert; ++v)
                    for (int c = 0; c < 4; ++c) o[v].rgba[c] = uint8_t(float(a1[v].rgba[c]) * iw + float(a2[v].rgba[c]) * w + 0.5f);
            }
            p.vert_at = ring_at_[ri_] + used * u32(sizeof(G4Vert));
            used += key.nvert;
            p.visible = true;
        }
        if (used && dst_base) GSPGPU_FlushDataCache(dst_base, used * u32(sizeof(G4Vert)));
    }
    for (uint32_t i = 0; i < h_->nmodel; ++i) {
        const Pose& p = poses_[i];
        if (!p.visible || p.key < 0) continue;
        const G4AModel& m = models_[i];
        const G4AKey& key = keys_[m.key_first + uint32_t(p.key)];
        for (uint32_t k = 0; k < key.prim_count; ++k) {
            const G4Prim& pr = prims_[key.prim_first + k];
            if ((pr.mode != G4_OPAQUE) != late) continue;
            draw_anim_prim(pr, tex_.data(), this, p.vert_at, idx_at_ + pr.idx * 2, key.org, p.has_move ? p.move.data() : nullptr);
        }
    }
}
#endif
