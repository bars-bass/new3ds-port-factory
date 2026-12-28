#ifndef __3DS__
// Конвертер: трасса или машина из своего образа -> модель для 3DS (g4m.h).
#include "g4m.h"
#include "convert.h"
#include "setup.h"
#include "formats/course/course_file.h"
#include "formats/course/course_model.h"
#include "formats/gs_memory.h"
#include "formats/tex1.h"
#include "formats/model/coplanar_overlays.h"
#include "formats/model/gtm1.h"
#include "gt4r/disc/disc.h"
#include "gt4r/formats/course/course_file.h"
#include "gt4r/formats/course/runway.h"
#include "gt4r/formats/model/car_model.h"
#include "gt4r/formats/model/mdls.h"
#include "gt4r/race/car_spec.h"
#include "gt4r/race/drive_camera.h"
#include "gt4r/audio/car_sound.h"
#include "gt4r/formats/sound/sound_index.h"
#include "gt4r/audio/race_tables.h"
#include "disc/core_image.h"
#include "gt4r/sim/ai/run.h"
#include "gt4r/sim/car_spec.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <thread>
using namespace gt4r;
namespace scene = gt3r::scene;
namespace {
// ---- ETC1 ----
struct Img { int w = 0, h = 0; std::vector<uint8_t> p; };                                     // RGBA8
const int kMod[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
struct Half { int err; int cw; uint8_t sel[8]; };
Half fit(const uint8_t (*px)[4], const int* ids, const int base[3]) {
    Half best{1 << 30, 0, {}};
    for (int cw = 0; cw < 8; ++cw) {
        Half h{0, cw, {}};
        for (int k = 0; k < 8 && h.err < best.err; ++k) {
            const uint8_t* q = px[ids[k]];
            int be = 1 << 30;
            for (int m = 0; m < 4; ++m) {
                const int d = (m & 2 ? -1 : 1) * kMod[cw][m & 1];
                const int r = clamp8(base[0] + d) - q[0], g = clamp8(base[1] + d) - q[1], b = clamp8(base[2] + d) - q[2];
                const int e = (3 * r * r + 6 * g * g + b * b) * (q[3] ? 4 : 1);
                if (e < be) be = e, h.sel[k] = uint8_t(m);
            }
            h.err += be;
        }
        if (h.err < best.err) best = h;
    }
    return best;
}
uint64_t etc1(const uint8_t (*px)[4]) { // точки 4x4 по строкам
    uint64_t best = 0;
    int best_err = 1 << 30;
    for (int flip = 0; flip < 2; ++flip) {
        int ids[2][8], n[2] = {0, 0};
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) { const int s = (flip ? y : x) >> 1; ids[s][n[s]++] = y * 4 + x; }
        float avg[2][3];
        for (int s = 0; s < 2; ++s) {
            float w = 0, c[3] = {};
            for (int k : ids[s]) { const float a = px[k][3] ? 1.0f : 0.02f; w += a; for (int i = 0; i < 3; ++i) c[i] += a * px[k][i]; }
            for (int i = 0; i < 3; ++i) avg[s][i] = c[i] / w;
        }
        for (int diff = 0; diff < 2; ++diff) {
            int q[2][3], base[2][3];
            bool ok = true;
            for (int s = 0; s < 2; ++s) for (int i = 0; i < 3; ++i) {
                if (diff) q[s][i] = std::clamp(int(std::lround(avg[s][i] * 31 / 255)), 0, 31), base[s][i] = q[s][i] << 3 | q[s][i] >> 2;
                else q[s][i] = std::clamp(int(std::lround(avg[s][i] * 15 / 255)), 0, 15), base[s][i] = q[s][i] * 17;
            }
            if (diff) for (int i = 0; i < 3; ++i) { const int d = q[1][i] - q[0][i]; ok &= d >= -4 && d <= 3; }
            if (!ok) continue;
            const Half a = fit(px, ids[0], base[0]), b = fit(px, ids[1], base[1]);
            if (a.err + b.err >= best_err) continue;
            best_err = a.err + b.err;
            uint64_t v = 0;
            for (int i = 0; i < 3; ++i) {
                const uint64_t c = diff ? uint64_t(q[0][i]) << 3 | uint64_t((q[1][i] - q[0][i]) & 7) : uint64_t(q[0][i]) << 4 | uint64_t(q[1][i]);
                v |= c << (56 - 8 * i);
            }
            v |= uint64_t(a.cw) << 37 | uint64_t(b.cw) << 34 | uint64_t(diff) << 33 | uint64_t(flip) << 32;
            for (int s = 0; s < 2; ++s) for (int k = 0; k < 8; ++k) {
                const int id = ids[s][k], bit = (id & 3) * 4 + (id >> 2), sel = (s ? b : a).sel[k];
                v |= uint64_t(sel & 1) << bit | uint64_t(sel >> 1) << (16 + bit);
            }
            best = v;
        }
    }
    return best;
}
void encode(const Img& m, bool alpha, std::vector<uint8_t>& out) { // плитки 8x8, картинка снизу вверх
    for (int ty = 0; ty < m.h; ty += 8) for (int tx = 0; tx < m.w; tx += 8) for (int b = 0; b < 4; ++b) {
        uint8_t px[16][4];
        const int x0 = tx + (b & 1) * 4, y0 = ty + (b >> 1) * 4;
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) std::memcpy(px[y * 4 + x], &m.p[size_t((m.h - 1 - (y0 + y)) * m.w + x0 + x) * 4], 4);
        uint64_t v[2] = {0, 0};
        if (alpha) for (int x = 0; x < 4; ++x) for (int y = 0; y < 4; ++y) v[0] |= uint64_t((px[y * 4 + x][3] + 8) / 17) << ((x * 4 + y) * 4);
        else for (auto& q : px) q[3] = 255;
        v[1] = etc1(px);
        const uint8_t* p = reinterpret_cast<const uint8_t*>(alpha ? v : v + 1);
        out.insert(out.end(), p, p + (alpha ? 16 : 8));
    }
}
void encode_565(const Img& m, std::vector<uint8_t>& out) { // небо: плавные переходы ETC1 рвёт на квадраты, а RGB565 с узором дизеринга – нет
    static const int bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    for (int ty = 0; ty < m.h; ty += 8) for (int tx = 0; tx < m.w; tx += 8) for (int n = 0; n < 64; ++n) {
        const int x = tx + ((n & 1) | (n >> 1 & 2) | (n >> 2 & 4)), y = ty + ((n >> 1 & 1) | (n >> 2 & 2) | (n >> 3 & 4)), d = bayer[(y & 3) * 4 + (x & 3)];
        const uint8_t* q = &m.p[size_t((m.h - 1 - y) * m.w + x) * 4];
        auto cut = [&](int v, int top) { return std::min(top, (v * top * 16 + d * 255 + 127) / (255 * 16)); };
        const int v = cut(q[0], 31) << 11 | cut(q[1], 63) << 5 | cut(q[2], 31);
        out.push_back(uint8_t(v)), out.push_back(uint8_t(v >> 8));
    }
}
void encode_a4(const Img& m, std::vector<uint8_t>& out) { // точки 8x8 в порядке Мортона, картинка снизу вверх
    for (int ty = 0; ty < m.h; ty += 8) for (int tx = 0; tx < m.w; tx += 8) for (int i = 0; i < 64; i += 2) {
        int v[2];
        for (int k = 0; k < 2; ++k) {
            const int n = i + k, x = (n & 1) | (n >> 1 & 2) | (n >> 2 & 4), y = (n >> 1 & 1) | (n >> 2 & 2) | (n >> 3 & 4);
            v[k] = (m.p[size_t((m.h - 1 - ty - y) * m.w + tx + x) * 4 + 3] + 8) / 17;
        }
        out.push_back(uint8_t(v[0] | v[1] << 4));
    }
}
Img resize(const Img& s, int w, int h) { // усреднение по площади с весом прозрачности
    if (s.w == w && s.h == h) return s;
    Img o{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4)};
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const int x0 = x * s.w / w, x1 = std::max(x0 + 1, (x + 1) * s.w / w), y0 = y * s.h / h, y1 = std::max(y0 + 1, (y + 1) * s.h / h);
        float c[3] = {}, plain[3] = {}, a = 0, n = 0;
        for (int yy = y0; yy < y1; ++yy) for (int xx = x0; xx < x1; ++xx) {
            const uint8_t* q = &s.p[size_t(yy * s.w + xx) * 4];
            for (int i = 0; i < 3; ++i) c[i] += float(q[i]) * q[3], plain[i] += q[i];
            a += q[3], n += 1;
        }
        uint8_t* d = &o.p[size_t(y * w + x) * 4];
        for (int i = 0; i < 3; ++i) d[i] = uint8_t(std::lround(a > 0 ? c[i] / a : plain[i] / n));
        d[3] = uint8_t(std::lround(a / n));
    }
    return o;
}
float share(const Img& m, int ref) { size_t n = 0; for (size_t i = 3; i < m.p.size(); i += 4) n += m.p[i] >= ref; return float(n) / float(m.p.size() / 4); }
int pow2(int v, int top) { int p = 8; while (p < v && p < top) p *= 2; return p; }

struct Out {
    std::vector<G4Tex> tex; std::vector<G4Mesh> mesh; std::vector<G4Prim> prim; std::vector<G4Vert> vert; std::vector<uint16_t> idx;
    std::vector<Img> img; std::vector<int> cut; std::vector<bool> keep_alpha, no_mips, weight; std::vector<std::pair<bool, bool>> clamp;
    std::map<const void*, int> known;
};
// Непрозрачные куски сетки с одной текстурой и состоянием – в один вызов рисования; порядок остальных не меняется.
void merge(Out& o, size_t from) {
    std::vector<G4Prim> ps(o.prim.begin() + long(from), o.prim.end()), res;
    if (ps.empty()) return;
    const size_t base = ps[0].idx;
    const std::vector<uint16_t> ix(o.idx.begin() + long(base), o.idx.end());
    std::vector<std::vector<uint16_t>> bins;
    for (const G4Prim& p : ps) {
        size_t at = res.size();
        for (size_t k = res.size(); k-- > 0;) {
            const G4Prim& q = res[k];
            const bool same = q.tex == p.tex && q.mode == p.mode && q.flags == p.flags && q.aref == p.aref;
            if (same && (p.mode == G4_OPAQUE || k + 1 == res.size())) { at = k; break; }
            if (p.flags & q.flags & G4_ENV) { if (same) { at = k; break; } continue; } // отражения складываются в любом порядке
            if (p.mode != G4_OPAQUE || q.mode != G4_OPAQUE || ((p.flags | q.flags) & G4_OVERLAY)) break;
        }
        if (at == res.size()) res.push_back(p), bins.emplace_back();
        bins[at].insert(bins[at].end(), ix.begin() + long(p.idx - base), ix.begin() + long(p.idx - base + p.nidx));
    }
    o.idx.resize(base), o.prim.resize(from);
    for (size_t k = 0; k < res.size(); ++k) { res[k].idx = uint32_t(o.idx.size()), res[k].nidx = uint32_t(bins[k].size()); o.idx.insert(o.idx.end(), bins[k].begin(), bins[k].end()); o.prim.push_back(res[k]); }
}
// Номера вершин на консоли – 16 бит: сетку больше 65535 вершин делим на несколько с тем же узлом.
std::vector<scene::Mesh> split(const scene::Mesh& m) {
    std::vector<scene::Mesh> out;
    std::map<uint32_t, uint32_t> have;
    for (const scene::Primitive& p : m.primitives) for (uint32_t done = 0; done < p.index_count;) {
        const uint32_t n = std::min<uint32_t>(p.index_count - done, 30000);
        if (out.empty() || out.back().vertices.size() + n > 65535) { out.push_back(m); out.back().vertices.clear(), out.back().indices.clear(), out.back().primitives.clear(), have.clear(); }
        scene::Mesh& t = out.back();
        scene::Primitive q = p;
        q.first_index = uint32_t(t.indices.size()), q.index_count = n;
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t v = m.indices[p.first_index + done + i];
            const auto [at, fresh] = have.try_emplace(v, uint32_t(t.vertices.size()));
            if (fresh) t.vertices.push_back(m.vertices[v]);
            t.indices.push_back(at->second);
        }
        t.primitives.push_back(q), done += n;
    }
    return out;
}
void add_model(Out& o, const scene::Model& m, int part, bool course) {
    std::vector<int> map(m.textures.size(), -1);
    std::vector<scene::Mesh> meshes;
    for (const scene::Mesh& x : m.meshes) if (x.vertices.size() > 65535) { auto s = split(x); meshes.insert(meshes.end(), s.begin(), s.end()); } else meshes.push_back(x);
    for (const scene::Mesh& mesh : meshes) {
        if (mesh.vertices.size() > 65535) throw std::runtime_error("convert: mesh too large");
        G4Mesh g{};
        g.node = course ? mesh.node : part | mesh.lod << 8;
        g.prim = uint32_t(o.prim.size()), g.vert = uint32_t(o.vert.size()), g.nvert = uint32_t(mesh.vertices.size());
        const auto& t = mesh.transform;
        const bool identity = t == std::array<float, 16>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        std::vector<uint8_t> twice(mesh.vertices.size(), 0);
        for (const scene::Primitive& p : mesh.primitives) if (p.flags & scene::kVertexColor2x) for (uint32_t i = 0; i < p.index_count; ++i) twice[mesh.indices[p.first_index + i]] = 1;
        std::vector<const scene::Primitive*> of(mesh.vertices.size(), nullptr);
        for (const scene::Primitive& p : mesh.primitives) for (uint32_t i = 0; i < p.index_count; ++i) of[mesh.indices[p.first_index + i]] = &p;
        std::vector<G4Vert> vs;
        for (size_t i = 0; i < mesh.vertices.size(); ++i) {
            const scene::Vertex& v = mesh.vertices[i];
            G4Vert q{};
            float n[3];
            for (int k = 0; k < 3; ++k) {
                q.pos[k] = identity ? v.pos[k] : t[size_t(k)] * v.pos[0] + t[size_t(4 + k)] * v.pos[1] + t[size_t(8 + k)] * v.pos[2] + t[size_t(12 + k)];
                n[k] = identity ? v.normal[k] : t[size_t(k)] * v.normal[0] + t[size_t(4 + k)] * v.normal[1] + t[size_t(8 + k)] * v.normal[2];
            }
            const float len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            for (int k = 0; k < 3; ++k) q.n[k] = int8_t(std::lround(len > 0 ? n[k] / len * 127 : 0));
            q.uv[0] = v.uv[0], q.uv[1] = v.uv[1];
            // Цвет: 128 = 1.0, как у PS2 (на консоли смешивание удваивает).
            const scene::Material* mat = of[i] && !(of[i]->flags & scene::kUnlit) && of[i]->material.valid ? &of[i]->material : nullptr;
            const bool lit = !course && mat;
            float amb = 0, dif = 0, spec = 0;
            if (lit) { for (int k = 0; k < 3; ++k) amb += mat->ambient[k] / 3, dif += mat->diffuse[k] / 3, spec += mat->specular[k] / 3; q.n[3] = int8_t(std::clamp(std::lround(amb > 0.01f ? dif / amb * 64 : 64), 0L, 127L)); }
            for (int k = 0; k < 4; ++k) {
                float c = float((v.color >> (8 * k)) & 255);
                if (k < 3) { if (!twice[i]) c *= 128.0f / 255; if (mat) c *= std::min(2.0f, (lit && amb > 0.01f ? mat->ambient[k] : mat->diffuse[k]) * mat->scale); }
                q.rgba[k] = uint8_t(std::clamp(std::lround(c), 0L, 255L));
            }
            if (lit && !(of[i]->flags & (scene::kAlphaBlend | scene::kAdditive | scene::kMultiplyDest))) q.rgba[3] = uint8_t(std::clamp(std::lround(spec * mat->scale * 127), 0L, 255L)); // у непрозрачного прозрачность не нужна
            vs.push_back(q);
        }
        // UV могут уходить далеко (повторы): вершины у примитивов общие, поэтому сдвигать не нужно – они и так float.
        for (int k = 0; k < 3; ++k) g.lo[k] = 1e9f, g.hi[k] = -1e9f;
        for (const scene::Primitive& p : mesh.primitives) {
            if (!p.index_count || (p.flags & (scene::kAlphaOnly | scene::kDepthOnly))) continue;
            if (course ? p.env_kind != 0 || (p.flags & scene::kDestAlphaAdd) || p.material.specular_local : ((p.flags & scene::kEnvironmentMap) != 0 && (mesh.lod > 1 || p.texture < 0))) continue; // блеск трассы не рисуем, отражения дальних машин тоже
            const bool env = !course && (p.flags & scene::kEnvironmentMap);
            G4Prim q{};
            q.tex = -1;
            q.mode = p.flags & scene::kMultiplyDest ? G4_MULTIPLY : p.flags & scene::kAdditive ? G4_ADD : p.flags & scene::kAlphaBlend ? G4_BLEND : G4_OPAQUE;
            q.flags = uint8_t((p.flags & scene::kAlphaTest ? G4_ALPHATEST : 0) | (p.flags & scene::kNoDepthWrite ? G4_NODEPTH : 0) | (p.flags & scene::kDoubleSided ? G4_TWOSIDED : 0) |
                              (p.flags & scene::kCoplanarOverlay ? G4_OVERLAY : 0) | (!(p.flags & scene::kUnlit) && !course ? G4_LIT : 0) | (p.flags & scene::kGlass ? G4_GLASS : 0) | (env ? G4_ENV : 0));
            const auto& le = p.material.lamp_emission;
            if (!course && !env && p.material.valid && le[0] + le[1] + le[2] > 0) q.flags |= G4_LAMP;
            if (env) q.mode = G4_ADD, q.flags = uint8_t(G4_ENV | (q.flags & (G4_TWOSIDED | G4_GLASS)));
            q.aref = uint8_t(std::clamp(std::lround((p.alpha_ref >= 0 ? p.alpha_ref : 0.5f) * 255), 1L, 254L));
            // Листва, сетки, мачты: на PS2 точки ниже порога всё равно смешиваются с фоном, только не пишут глубину. Здесь один проход от дальних к ближним с низким порогом:
            // с порогом игры (254) после уменьшения картинки от мачт оставались отдельные точки.
            const bool soft = p.flags & scene::kAlphaFailBlend;
            if (soft) q.aref = 32;
            if (p.texture >= 0 && size_t(p.texture) < m.textures.size()) {
                int plain = -1; // сила отражения зависит от прохода: такие картинки ищем среди готовых по содержимому
                int& r = env ? plain : map[size_t(p.texture)];
                if (r < 0) {
                    const scene::Texture& s = m.textures[size_t(p.texture)];
                    Img im{int(s.width), int(s.height), std::vector<uint8_t>(size_t(s.width) * s.height * 4)};
                    if (s.rgba.size() >= size_t(s.width) * s.height && s.width && s.height) std::memcpy(im.p.data(), s.rgba.data(), im.p.size());
                    if (env) {
                        const int ref = p.under_ref >= 0 ? int(p.under_ref * 255 + 0.5f) : -1;
                        for (size_t k = 0; k < im.p.size(); k += 4) { im.p[k] = im.p[k + 1] = im.p[k + 2] = 0; if (im.p[k + 3] <= ref) im.p[k + 3] = uint8_t(std::lround(p.under_alpha * 255)); }
                    }
                    // Одинаковые картинки храним один раз.
                    for (size_t k = 0; k < o.img.size() && r < 0; ++k) if (o.img[k].w == im.w && o.img[k].h == im.h && o.clamp[k] == std::pair(s.clamp_u, s.clamp_v) && o.weight[k] == env && o.img[k].p == im.p) r = int(k);
                    if (r < 0) { r = int(o.img.size()); o.img.push_back(std::move(im)); o.cut.push_back(0); o.keep_alpha.push_back(false); o.no_mips.push_back(s.no_mips); o.weight.push_back(env); o.clamp.push_back({s.clamp_u, s.clamp_v}); }
                }
                q.tex = int16_t(r);
                if ((q.flags & G4_ALPHATEST) && !soft) o.cut[size_t(r)] = std::max(o.cut[size_t(r)], int(q.aref));
                if (q.mode != G4_OPAQUE || (q.flags & G4_ALPHATEST)) o.keep_alpha[size_t(r)] = true;
            }
            if (course && q.mode == G4_OPAQUE && (q.flags & G4_ALPHATEST)) { // проверка смотрит и на прозрачность точек: сплошной проход лучей света она отсекает целиком
                int top = 0;
                for (uint32_t i = 0; i < p.index_count; ++i) top = std::max(top, int(vs[mesh.indices[p.first_index + i]].rgba[3]));
                if (top < q.aref) continue;
            }
            q.idx = uint32_t(o.idx.size()), q.nidx = p.index_count;
            for (uint32_t i = 0; i < p.index_count; ++i) {
                const uint32_t v = mesh.indices[p.first_index + i];
                o.idx.push_back(uint16_t(v));
                for (int k = 0; k < 3; ++k) g.lo[k] = std::min(g.lo[k], vs[v].pos[k]), g.hi[k] = std::max(g.hi[k], vs[v].pos[k]);
            }
            o.prim.push_back(q);
        }
        merge(o, g.prim);
        g.nprim = uint32_t(o.prim.size()) - g.prim;
        if (!g.nprim) continue;
        // Трасса: вершины от середины узла (у видеочипа мантисса 16 бит, вдали от нуля картинка дрожала бы).
        if (course) for (int k = 0; k < 3; ++k) g.org[k] = std::round((g.lo[k] + g.hi[k]) / 2);
        for (G4Vert& v : vs) for (int k = 0; k < 3; ++k) v.pos[k] -= g.org[k];
        // Одинаковые вершины – один раз, ненужные пропущенным проходам – выбросить.
        std::map<std::array<uint8_t, sizeof(G4Vert)>, uint16_t> have;
        std::vector<G4Vert> used;
        for (uint32_t k = 0; k < g.nprim; ++k) for (uint32_t i = 0; i < o.prim[g.prim + k].nidx; ++i) {
            uint16_t& x = o.idx[o.prim[g.prim + k].idx + i];
            std::array<uint8_t, sizeof(G4Vert)> key;
            std::memcpy(key.data(), &vs[x], key.size());
            const auto [at, fresh] = have.try_emplace(key, uint16_t(used.size()));
            if (fresh) used.push_back(vs[x]);
            x = at->second;
        }
        g.nvert = uint32_t(used.size());
        o.vert.insert(o.vert.end(), used.begin(), used.end());
        o.mesh.push_back(g);
    }
}
void write(Out& o, G4Head h, ByteSpan vis, const std::string& path, int top, bool sky = false) {
    std::vector<std::vector<uint8_t>> data(o.img.size());
    o.tex.resize(o.img.size());
    std::atomic<size_t> next{0};
    auto work = [&] {
        for (size_t i; (i = next++) < o.img.size();) {
            const bool weight = o.weight[i];
            const int cap = weight ? top / 2 : top;
            Img m = resize(o.img[i], pow2(o.img[i].w, cap), pow2(o.img[i].h, cap));
            bool alpha = false;
            if (o.keep_alpha[i]) for (size_t k = 3; k < m.p.size() && !alpha; k += 4) alpha = m.p[k] < 250;
            G4Tex& t = o.tex[i];
            t.w = uint16_t(m.w), t.h = uint16_t(m.h), t.fmt = weight ? 11 : alpha ? 13 : sky ? 3 : 12, t.clamp_u = o.clamp[i].first, t.clamp_v = o.clamp[i].second;
            const float want = o.cut[i] ? share(o.img[i], o.cut[i]) : 0; // с исходной картинки: тонкие детали пропадают уже при первом уменьшении
            auto thicken = [&](Img& e) { // вырезы вдали не должны редеть
                const Img plain = e;
                float k = 1;
                for (int tries = 0; tries < 12 && share(e, o.cut[i]) < want; ++tries) { k *= 1.15f; for (size_t j = 3; j < e.p.size(); j += 4) e.p[j] = uint8_t(std::min(255.0f, float(plain.p[j]) * k)); }
            };
            const Img base = m;
            if (alpha && o.cut[i]) thicken(m);
            if (weight) encode_a4(m, data[i]); else if (t.fmt == 3) encode_565(m, data[i]); else encode(m, alpha, data[i]);
            m = base;
            while (!o.no_mips[i] && m.w > 8 && m.h > 8 && m.w / 2 >= 8 && m.h / 2 >= 8) {
                m = resize(m, m.w / 2, m.h / 2);
                Img e = m;
                if (alpha && o.cut[i]) thicken(e);
                if (weight) encode_a4(e, data[i]); else if (t.fmt == 3) encode_565(e, data[i]); else encode(e, alpha, data[i]);
                ++t.mips;
            }
            t.bytes = uint32_t(data[i].size());
        }
    };
    std::vector<std::thread> pool;
    for (int i = 0; i < 6; ++i) pool.emplace_back(work);
    for (auto& t : pool) t.join();
    std::memcpy(h.magic, "G4M2", 4);
    h.ntex = uint32_t(o.tex.size()), h.nmesh = uint32_t(o.mesh.size()), h.nprim = uint32_t(o.prim.size()), h.nvert = uint32_t(o.vert.size()), h.nidx = uint32_t(o.idx.size()), h.vis_size = uint32_t(vis.size());
    auto up = [](uint32_t v) { return (v + 127) & ~127u; };
    h.off_tex = up(sizeof h), h.off_mesh = up(h.off_tex + h.ntex * uint32_t(sizeof(G4Tex))), h.off_prim = up(h.off_mesh + h.nmesh * uint32_t(sizeof(G4Mesh)));
    h.off_vis = up(h.off_prim + h.nprim * uint32_t(sizeof(G4Prim))), h.off_vert = up(h.off_vis + h.vis_size), h.off_idx = up(h.off_vert + h.nvert * uint32_t(sizeof(G4Vert))), h.off_data = up(h.off_idx + h.nidx * 2);
    uint32_t at = h.off_data, etc = 0;
    for (G4Tex& t : o.tex) t.off = at, at = up(at + t.bytes), etc += t.bytes;
    h.size = at;
    for (int k = 0; k < 3; ++k) h.lo[k] = 1e9f, h.hi[k] = -1e9f;
    for (const G4Mesh& m : o.mesh) for (int k = 0; k < 3; ++k) h.lo[k] = std::min(h.lo[k], m.lo[k]), h.hi[k] = std::max(h.hi[k], m.hi[k]);
    std::vector<uint8_t> f(h.size);
    auto put = [&](uint32_t to, const void* p, size_t n) { if (n) std::memcpy(&f[to], p, n); };
    put(0, &h, sizeof h), put(h.off_tex, o.tex.data(), o.tex.size() * sizeof(G4Tex)), put(h.off_mesh, o.mesh.data(), o.mesh.size() * sizeof(G4Mesh)), put(h.off_prim, o.prim.data(), o.prim.size() * sizeof(G4Prim));
    put(h.off_vis, vis.data(), vis.size()), put(h.off_vert, o.vert.data(), o.vert.size() * sizeof(G4Vert)), put(h.off_idx, o.idx.data(), o.idx.size() * 2);
    for (size_t i = 0; i < data.size(); ++i) put(o.tex[i].off, data[i].data(), data[i].size());
    FILE* q = std::fopen(path.c_str(), "wb");
    if (!q) throw std::runtime_error("convert: cannot write " + path);
    std::fwrite(f.data(), 1, f.size(), q), std::fclose(q);
    std::printf("%s: %.2f MB; textures %u (%.2f MB), meshes %u, prims %u, vertices %u (%.2f MB), triangles %u\n", path.c_str(), f.size() / 1048576.0, h.ntex, etc / 1048576.0, h.nmesh, h.nprim, h.nvert, h.nvert * sizeof(G4Vert) / 1048576.0, h.nidx / 3);
}
Bytes file(Disc& d, const std::string& p) { const auto* e = d.volume().find(p); if (!e) throw std::runtime_error("convert: no file " + p); return d.volume().read(*e); }
gt3r::gtm1::Options car_options() { gt3r::gtm1::Options o; o.program_alpha_test = true, o.weighted_reflection = true, o.gs_mip_levels = true, o.program_cull = true; return o; }
// ---- Снимки окружения для отражений ----
struct Baker { // куб 6 x N x N вокруг точки, грубо: ближайшая точка усреднённой текстуры
    static constexpr int N = 48;
    std::vector<Img> small;
    std::vector<float> depth = std::vector<float>(6 * N * N);
    std::vector<std::array<uint8_t, 4>> color = std::vector<std::array<uint8_t, 4>>(6 * N * N);
    static void axes(int f, const float d[3], float o[3]) { // o = (вправо, вниз, вперёд) грани f
        const float s = f & 1 ? -1.0f : 1.0f;
        if (f < 2) o[2] = s * d[0], o[0] = d[2], o[1] = d[1]; else if (f < 4) o[2] = s * d[1], o[0] = d[0], o[1] = d[2]; else o[2] = s * d[2], o[0] = d[0], o[1] = d[1];
    }
    void clear(const float rgb[3]) { std::fill(depth.begin(), depth.end(), 1e9f); for (auto& c : color) c = {uint8_t(std::clamp(rgb[0], 0.0f, 1.0f) * 255), uint8_t(std::clamp(rgb[1], 0.0f, 1.0f) * 255), uint8_t(std::clamp(rgb[2], 0.0f, 1.0f) * 255), 255}; }
    void draw(const Out& o, const std::vector<Img>& tex, const float eye[3], bool sky, float far_) {
        for (const G4Mesh& m : o.mesh) {
            if (!sky) { float d2 = 0; for (int k = 0; k < 3; ++k) { const float a = std::max({m.lo[k] - eye[k], eye[k] - m.hi[k], 0.0f}); d2 += a * a; } if (d2 > far_ * far_) continue; }
            for (uint32_t pi = 0; pi < m.nprim; ++pi) {
                const G4Prim& p = o.prim[m.prim + pi];
                if (p.mode == G4_MULTIPLY) continue;
                const Img* t = p.tex >= 0 ? &tex[size_t(p.tex)] : nullptr;
                for (uint32_t i = 0; i + 2 < p.nidx; i += 3) {
                    const G4Vert* v[3];
                    float w[3][3];
                    for (int k = 0; k < 3; ++k) { v[k] = &o.vert[m.vert + o.idx[p.idx + i + uint32_t(k)]]; for (int a = 0; a < 3; ++a) w[k][a] = v[k]->pos[a] + m.org[a] - (sky ? 0 : eye[a]); }
                    for (int f = 0; f < 6; ++f) tri(f, v, w, p, t, sky);
                }
            }
        }
    }
    void tri(int f, const G4Vert* const v[3], const float w[3][3], const G4Prim& p, const Img* t, bool sky) {
        struct P { float x, y, z, a[6]; } in[4], q[3];
        int n = 0;
        P s[3];
        for (int k = 0; k < 3; ++k) { float o[3]; axes(f, w[k], o); s[k] = {o[0], o[1], o[2], {v[k]->uv[0], v[k]->uv[1], float(v[k]->rgba[0]), float(v[k]->rgba[1]), float(v[k]->rgba[2]), float(v[k]->rgba[3])}}; }
        const float near_ = 0.1f;
        if (s[0].z < near_ && s[1].z < near_ && s[2].z < near_) return;
        for (int side = 0; side < 4; ++side) { bool out = true; for (int k = 0; k < 3; ++k) { const float c = side < 2 ? s[k].x : s[k].y; out &= (side & 1 ? -c : c) > s[k].z; } if (out) return; }
        for (int k = 0; k < 3; ++k) {
            const P &a = s[k], &b = s[(k + 1) % 3];
            if (a.z >= near_) in[n++] = a;
            if ((a.z >= near_) != (b.z >= near_)) { const float u = (near_ - a.z) / (b.z - a.z); P c; c.x = a.x + (b.x - a.x) * u, c.y = a.y + (b.y - a.y) * u, c.z = near_; for (int j = 0; j < 6; ++j) c.a[j] = a.a[j] + (b.a[j] - a.a[j]) * u; in[n++] = c; }
        }
        for (int e = 2; e < n; ++e) {
            q[0] = in[0], q[1] = in[e - 1], q[2] = in[e];
            float X[3], Y[3], iz[3];
            for (int k = 0; k < 3; ++k) iz[k] = 1 / q[k].z, X[k] = (q[k].x * iz[k] + 1) * N / 2, Y[k] = (q[k].y * iz[k] + 1) * N / 2;
            const float area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
            if (std::fabs(area) < 1e-6f) continue;
            const int x0 = int(std::clamp(std::floor(std::min({X[0], X[1], X[2]})), 0.0f, float(N))), x1 = int(std::clamp(std::ceil(std::max({X[0], X[1], X[2]})), 0.0f, float(N)));
            const int y0 = int(std::clamp(std::floor(std::min({Y[0], Y[1], Y[2]})), 0.0f, float(N))), y1 = int(std::clamp(std::ceil(std::max({Y[0], Y[1], Y[2]})), 0.0f, float(N)));
            for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
                const float px = float(x) + 0.5f, py = float(y) + 0.5f;
                const float b1 = ((px - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (py - Y[0])) / area, b2 = ((X[1] - X[0]) * (py - Y[0]) - (px - X[0]) * (Y[1] - Y[0])) / area, b0 = 1 - b1 - b2;
                if (b0 < 0 || b1 < 0 || b2 < 0) continue;
                const float z = 1 / (b0 * iz[0] + b1 * iz[1] + b2 * iz[2]);
                const size_t at = size_t((f * N + y) * N + x);
                if (!sky && z >= depth[at]) continue;
                float a[6];
                for (int j = 0; j < 6; ++j) a[j] = (b0 * q[0].a[j] * iz[0] + b1 * q[1].a[j] * iz[1] + b2 * q[2].a[j] * iz[2]) * z;
                float c[4] = {a[2] / 128, a[3] / 128, a[4] / 128, p.mode == G4_OPAQUE ? 1 : a[5] / 255};
                if (t) {
                    auto wrap = [](float u, int size) { const int i = int(std::floor((u - std::floor(u)) * float(size))); return std::clamp(i, 0, size - 1); };
                    const uint8_t* e4 = &t->p[size_t(wrap(a[1], t->h) * t->w + wrap(a[0], t->w)) * 4];
                    for (int j = 0; j < 3; ++j) c[j] *= float(e4[j]);
                    if ((p.flags & G4_ALPHATEST) || p.mode != G4_OPAQUE) c[3] *= float(e4[3]) / 255;
                } else for (int j = 0; j < 3; ++j) c[j] *= 255;
                if (p.mode == G4_ADD ? c[3] < 0.02f : c[3] < (p.mode == G4_OPAQUE ? 0.4f : 0.02f)) continue;
                const float k = p.mode == G4_OPAQUE ? 1 : std::min(c[3], 1.0f), keep = p.mode == G4_ADD ? 1 : 1 - k;
                for (int j = 0; j < 3; ++j) color[at][size_t(j)] = uint8_t(std::clamp(c[j] * k + float(color[at][size_t(j)]) * keep, 0.0f, 255.0f));
                if (!sky && p.mode == G4_OPAQUE) depth[at] = z;
            }
        }
    }
    void look(const float d[3], float out[3]) const {
        int f = 0;
        const float a[3] = {std::fabs(d[0]), std::fabs(d[1]), std::fabs(d[2])};
        if (a[0] >= a[1] && a[0] >= a[2]) f = d[0] < 0; else if (a[1] >= a[2]) f = 2 + (d[1] < 0); else f = 4 + (d[2] < 0);
        float o[3];
        axes(f, d, o);
        const int x = std::clamp(int((o[0] / o[2] + 1) * N / 2), 0, N - 1), y = std::clamp(int((o[1] / o[2] + 1) * N / 2), 0, N - 1);
        for (int k = 0; k < 3; ++k) out[k] += float(color[size_t((f * N + y) * N + x)][size_t(k)]);
    }
};
std::vector<Img> shrunk(const Out& o) { std::vector<Img> v; for (const Img& m : o.img) v.push_back(resize(m, pow2(std::max(m.w / 4, 1), 16), pow2(std::max(m.h / 4, 1), 16))); return v; }
void bake_env(const Out& world, const Out& sky, const Out& far_, const course::Runway& road, const G4Head& h, ByteSpan env0, ByteSpan smoke, const std::string& path) {
    if (road.checkpoints.empty()) return;
    G4Env e{};
    std::memcpy(e.env0, env0.data(), std::min(env0.size(), sizeof e.env0));
    if (gt3r::Tex1::is_tex1(smoke)) {
        const gt3r::Tex1 t = gt3r::Tex1::parse(smoke);
        gt3r::GsMemory gs;
        t.upload(smoke, gs);
        const gt3r::Tex1::Image q = t.decode(gs, 0);
        Img m{int(q.width), int(q.height), std::vector<uint8_t>(q.rgba.size() * 4)};
        std::memcpy(m.p.data(), q.rgba.data(), m.p.size());
        std::vector<uint8_t> a4;
        encode_a4(resize(m, 128, 64), a4);
        std::memcpy(e.smoke, a4.data(), std::min(a4.size(), sizeof e.smoke));
    }
    std::memcpy(e.magic, "G4E2", 4), e.length = road.length, e.count = uint32_t(std::clamp(int(road.length / 50), 4, 96));
    const std::vector<Img> tw = shrunk(world), ts = shrunk(sky), tf = shrunk(far_);
    std::vector<std::vector<uint8_t>> pics(e.count);
    std::atomic<uint32_t> next{0};
    auto work = [&] {
        Baker b;
        for (uint32_t i; (i = next++) < e.count;) {
            const float at = road.length * float(i) / float(e.count);
            size_t near = 0;
            for (size_t k = 0; k < road.checkpoints.size(); ++k) if (std::fabs(road.checkpoints[k].v - at) < std::fabs(road.checkpoints[near].v - at)) near = k;
            const auto& c = road.checkpoints[near].middle;
            float ground = c.y; // высота ворот – не высота дороги
            for (float up : {2.0f, 10.0f, 1000.0f}) if (road.height_at(c.x, c.z, c.y + up, ground)) break;
            if (std::getenv("GT4_DUMP")) std::printf("env %u: gate %.1f road %.1f\n", i, double(c.y), double(ground));
            const float eye[3] = {c.x, ground + 1.2f, c.z}, zero[3] = {0, 0, 0};
            b.clear(h.fog_rgb), b.draw(sky, ts, zero, true, 0), b.draw(far_, tf, eye, false, 1e6f), b.draw(world, tw, eye, false, 500);
            Img m{kEnvSize, kEnvSize, std::vector<uint8_t>(size_t(kEnvSize) * kEnvSize * 4, 255)};
            for (int y = 0; y < kEnvSize; ++y) for (int x = 0; x < kEnvSize; ++x) {
                float sum[3] = {};
                for (int s = 0; s < 9; ++s) {
                    float px = (float(x) + (float(s % 3) + 0.5f) / 3) / kEnvSize * 2 - 1, pz = (float(y) + (float(s / 3) + 0.5f) / 3) / kEnvSize * 2 - 1, r2 = px * px + pz * pz;
                    if (r2 > 0.999f) { const float k = std::sqrt(0.999f / r2); px *= k, pz *= k, r2 = 0.999f; }
                    const float k = 2 * std::sqrt(1 - r2), d[3] = {px * k, 1 - 2 * r2, pz * k};
                    b.look(d, sum);
                }
                for (int k = 0; k < 3; ++k) m.p[size_t(y * kEnvSize + x) * 4 + size_t(k)] = uint8_t(sum[k] / 9);
            }
            encode(m, false, pics[i]);
        }
    };
    std::vector<std::thread> pool;
    for (int i = 0; i < 6; ++i) pool.emplace_back(work);
    for (auto& t : pool) t.join();
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) throw std::runtime_error("convert: cannot write " + path);
    std::fwrite(&e, sizeof e, 1, f);
    for (auto& p : pics) std::fwrite(p.data(), 1, p.size(), f);
    std::fclose(f);
}
}
void convert_course(Disc& disc, const std::string& name, const std::string& dir, int top) {
    const Bytes data = file(disc, "crs/" + name);
    const course::CourseFile f = course::CourseFile::parse(data);
    const ByteSpan env = f.section(data, course::kSlotEnv);
    auto fl = [&](size_t o) { float v = 0; if (o + 4 <= env.size()) std::memcpy(&v, env.data() + o, 4); return v; };
    G4Head h{};
    for (size_t k = 0; k < 3; ++k) h.fog_rgb[k] = fl(0x60 + 4 * k), h.light_dir[k] = fl(0xD0 + 4 * k), h.ambient[k] = fl(0xE0 + 4 * k) + fl(0xEF0 + 4 * k), h.diffuse[k] = fl(0xF0 + 4 * k), h.specular[k] = fl(0x100 + 4 * k), h.shadow_rgb[k] = fl(0xA60 + 4 * k);
    h.fog_a = fl(0x70), h.fog_b = fl(0x74), h.far_clip = fl(0x20), h.shadow_alpha = fl(0xA6C);
    std::printf("%s: color scale %.2f, fog %.0f %.2f (%.2f %.2f %.2f), far %.0f, light (%.2f %.2f %.2f) ambient %.2f %.2f %.2f diffuse %.2f %.2f %.2f\n", name.c_str(), course::scenery_color_scale(env), h.fog_a, h.fog_b, h.fog_rgb[0], h.fog_rgb[1], h.fog_rgb[2], h.far_clip,
                h.light_dir[0], h.light_dir[1], h.light_dir[2], h.ambient[0], h.ambient[1], h.ambient[2], h.diffuse[0], h.diffuse[1], h.diffuse[2]);
    std::printf("  grade %s: gamma %.2f %.2f %.2f, black %.3f, white %.3f, saturation %.2f; shadow (%.2f %.2f %.2f) alpha %.2f\n", (rd32(env, 0x10) & 0x80) ? "on" : "off", fl(0x980), fl(0x984), fl(0x988), fl(0x98C), fl(0x990), fl(0x994), h.shadow_rgb[0], h.shadow_rgb[1], h.shadow_rgb[2], h.shadow_alpha);
    if (std::getenv("GT4_DUMP")) { std::printf("slots %s:", name.c_str()); for (int k = 0; k < 64; ++k) if (const size_t n = f.section(data, k).size()) std::printf(" %d=%zu", k, n); std::printf("\n"); }
    const ByteSpan snd = f.section(data, course::kSlotSound);
    const ByteSpan rnw = f.section(data, course::kSlotRunway);
    const course::Runway road = course::Runway::parse(rnw);
    h.length = road.length, h.nmap = uint32_t(std::min<size_t>(96, road.checkpoints.size()));
    size_t line = 0; // ворота у линии старта – первая точка карты
    for (size_t i = 0; i < road.checkpoints.size(); ++i) if (std::fabs(road.checkpoints[i].v) < std::fabs(road.checkpoints[line].v)) line = i;
    for (uint32_t i = 0; i < h.nmap; ++i) { const auto& q = road.checkpoints[(line + i * road.checkpoints.size() / h.nmap) % road.checkpoints.size()].middle; h.map[i][0] = q.x, h.map[i][1] = q.z; }
    Pack::write(dir + "/crs/" + name + ".run", {{"road", Bytes(rnw.begin(), rnw.end())}, {"ai", file(disc, "crs/" + name + ".ad")}, {"sound", Bytes(snd.begin(), snd.end())}});
    const struct { int slot; const char* tag; } parts[] = {{course::kSlotWorld, ""}, {course::kSlotSky, "_sky"}, {course::kSlotFar, "_far"}};
    Out outs[3];
    for (const auto& p : parts) {
        const ByteSpan s = f.section(data, p.slot);
        if (!mdls::is_mdls(s)) continue;
        mdls::Scene sc;
        sc.color_scale = course::scenery_color_scale(env);
        const Bytes block = mdls::to_gtm1(s, nullptr, sc);
        gt3r::gtm1::Options o;
        o.reflection = true, o.road_sheen = true, o.course_env_maps = true, o.alpha_test = true, o.gs_state = true; // проходы блеска помечены, add_model их пропускает
        scene::Model m = gt3r::gtm1::build_model(gt3r::gtm1::Gtm1::parse(block), o, name);
        for (scene::Mesh& mesh : m.meshes) gt3r::gtm1::mark_coplanar_overlays(mesh);
        Out& out = outs[&p - parts];
        add_model(out, m, 0, true);
        write(out, h, p.slot == course::kSlotWorld ? f.section(data, course::kSlotWorldVis) : ByteSpan{}, dir + "/crs/" + name + p.tag + ".g4m", top, p.slot == course::kSlotSky);
    }
    bake_env(outs[0], outs[1], outs[2], road, h, env, f.section(data, course::kSlotSmoke), dir + "/crs/" + name + ".env");
}
void convert_car(Disc& disc, const std::string& label, const std::string& dir, int top) {
    db::SpecDb sdb = sim::ai::open_specdb(disc);
    const race::CarSpec spec = race::read_car_spec(sdb, label);
    const auto cars = sdb.cars();
    const auto car = std::find_if(cars.begin(), cars.end(), [&](const db::CarEntry& e) { return e.label == label; });
    if (car == cars.end()) throw std::runtime_error("convert: no car " + label);
    const std::string path = "car/lod/" + car->model;
    const Bytes stored = file(disc, path);
    Bytes pat;
    if (disc.volume().find(path + ".pat")) pat = file(disc, path + ".pat");
    const car::CarFile c = car::CarFile::parse(stored);
    const Bytes painted = c.painted(stored, c.body_table(stored, pat), 0);
    const ByteSpan whole = painted, body = whole.subspan(c.body);
    Out out;
    auto levels = [&](ByteSpan set, const mdls::Scene& s, int model, int from, int to) {
        mdls::Converted conv(set, s);
        scene::Model all;
        for (int lod = from; lod < to; ++lod) {
            gt3r::gtm1::Options o = car_options();
            o.node = model, o.run.lod = lod;
            scene::Model m = conv.build(o, label);
            for (scene::Mesh& mesh : m.meshes) mesh.lod = lod, gt3r::gtm1::mark_coplanar_overlays(mesh);
            gt3r::course::append_model(all, std::move(m));
        }
        return all;
    };
    mdls::Scene bs;
    bs.resolve_callbacks = true, bs.callback_values[0] = 0, bs.callback_values[7] = 0, bs.callback_values[47] = 0;
    for (gt3r::u16 id = 11; id <= 39; ++id) if (id != 19) bs.callback_values[id] = 99;
    add_model(out, levels(body, bs, 0, 0, 3), kPartBody, false);
    if (mdls::read_header(body).models > 1) add_model(out, levels(body, bs, 1, 0, 1), kPartShadow, false);
    const car::TireTops tops = car::tire_tops(whole, c);
    for (int w = 0; w < 4 && c.wheel; ++w) {
        const int axle = w / 2;
        const u32 tire_at = c.tire[axle] ? c.tire[axle] : c.tire[0];
        if (tire_at) {
            const ByteSpan ts = whole.subspan(tire_at);
            mdls::Scene s;
            s.resolve_callbacks = true;
            scene::Model tire = levels(ts, s, mdls::read_header(ts).models > u32(w & 1) ? w & 1 : 0, 0, 2);
            // Общая шина подгоняется под размер (как reshape_tire движка): единица – радиус обода.
            float r_in = 1e9f, r_out = 0, x_max = 0;
            for (const auto& m : tire.meshes) for (const auto& v : m.vertices) { const float d = std::hypot(v.pos[1], v.pos[2]); r_in = std::min(r_in, d), r_out = std::max(r_out, d), x_max = std::max(x_max, std::fabs(v.pos[0])); }
            if (r_out > r_in && x_max > 0) {
                const float rim = spec.rim_radius[axle], kx = spec.tire_width[axle] / rim / x_max, kr = (spec.tire_radius[axle] - rim) / rim / (r_out - r_in);
                for (auto& m : tire.meshes) for (auto& v : m.vertices) { const float d = std::hypot(v.pos[1], v.pos[2]), k = d > 0 ? (1 + (d - r_in) * kr) / d : 1; v.pos[0] *= kx, v.pos[1] *= k, v.pos[2] *= k; }
            }
            add_model(out, tire, kPartWheel + w, false);
        }
        for (int lod = 0; lod < 2; ++lod) {
            mdls::Scene s;
            s.resolve_callbacks = true, s.outside_sets[mdls::kWheelFaceSlot] = mdls::kWheelFaceSet + 2 * lod, s.wheel_face = 0;
            add_model(out, levels(whole.subspan(c.wheel), s, w, lod, lod + 1), kPartWheel + w, false);
        }
    }
    G4Head h{};
    for (const race::CameraMount& m : race::read_camera_mounts(stored)) if (h.nmount < 32) h.mount[h.nmount++] = {{m.pos.x, m.pos.y, m.pos.z}, m.pitch, m.yaw, m.roll, m.zoom, m.flags};
    h.wheelbase = spec.wheelbase, h.red_line = spec.red_line, h.rev_limit = spec.rev_limit;
    for (int a = 0; a < 2; ++a) h.half_track[a] = spec.half_track[a], h.ride_height[a] = spec.ride_height[a], h.tire_width[a] = spec.tire_width[a], h.tire_radius[a] = spec.tire_radius[a], h.rim_radius[a] = spec.rim_radius[a], h.tire_top[a] = tops.top[a];
    std::map<int, uint32_t> tris;
    for (const G4Mesh& m : out.mesh) for (uint32_t i = 0; i < m.nprim; ++i) tris[m.node] += out.prim[m.prim + i].nidx / 3;
    for (auto& [n, t] : tris) std::printf("  part %d level %d: %u triangles\n", n & 255, n >> 8, t);
    write(out, h, {}, dir + "/car/" + label + ".g4m", top);
}
// <машина>.snd – банки мотора и выхлопа машины «как продаётся».
void write_car_sound(Disc& disc, const std::string& dir, const std::string& label) {
    gt3r::Volume& vol = disc.volume();
    db::SpecDb sdb([&](const std::string& p) -> std::optional<Bytes> { const auto* e = vol.find(p); return e ? std::optional<Bytes>(vol.read(*e)) : std::nullopt; }, [&](const std::string& d) { return vol.list_dir(d); }, "american");
    const audio::CarSoundFiles f = audio::car_sound_files(sdb, label);
    std::map<std::string, Bytes> files;
    size_t n = 0;
    for (const std::string& p : {f.engine, f.exhaust, audio::CarSoundFiles::shared_exhaust(f.id, f.variant_index())})
        if (const auto* e = p.empty() ? nullptr : vol.find(p)) files[p] = vol.read(*e), n += files[p].size();
    Pack::write(dir + "/car/" + label + ".snd", files);
    std::printf("%s.snd: %zu files, %.2f MB\n", label.c_str(), files.size(), double(n) / 1048576);
}
// sound.dat: общие банки, указатели и таблицы громкостей из программы диска.
void write_sound(Disc& disc, const std::string& dir) {
    gt3r::Volume& vol = disc.volume();
    std::map<std::string, Bytes> files;
    for (const char* p : {"sound/gt4se.inf", "sound/sdvol.dat", "sound/gt4sys.ins", "sound/gt4race.ins", "sound/gt4race2.ins", "sound/gt4count.ins", "sound/roadnoiz.es", "sound/rn_01.es", "bgm/us/ads.inf", "music/us/mid.inf"})
        if (const auto* e = vol.find(p)) files[p] = vol.read(*e); else std::printf("no %s\n", p);
    const audio::RaceSoundTables t = audio::RaceSoundTables::from_program(disc.program_image()->program);
    Bytes raw(sizeof t);
    std::memcpy(raw.data(), &t, sizeof t);
    files["tables"] = raw;
    size_t n = 0;
    for (auto& [p, b] : files) n += b.size();
    Pack::write(dir + "/sound.dat", files);
    std::printf("sound.dat: %zu files, %.2f MB, tables %zu bytes, found %d\n", files.size(), double(n) / 1048576, sizeof t, t.found());
}
// music/: заставки старта и финиша и первые `songs` гоночных песен (race_*.ads); racing.txt – все гоночные: файл|название|автор.
void write_music(Disc& disc, const std::string& dir, int songs) {
    gt3r::Volume& vol = disc.volume();
    const sound::MusicIndex m = sound::MusicIndex::parse(file(disc, "bgm/us/ads.inf"));
    const int racing = sound::stream_group("racing");
    FILE* list = std::fopen((dir + "/music/racing.txt").c_str(), "wb");
    if (!list) throw std::runtime_error("no folder " + dir + "/music");
    size_t total = 0;
    for (const char* g : {"start", "goal", "racing"}) {
        int n = 0;
        for (const sound::MusicRecord& r : m.groups.at(size_t(sound::stream_group(g)))) {
            const bool song = sound::stream_group(g) == racing;
            std::string name = r.file.find(".ads") == std::string::npos ? r.file + ".ads" : r.file;
            if (song) std::fprintf(list, "%s|%s|%s\n", name.c_str(), r.title.c_str(), r.artist.c_str());
            const auto* e = vol.find("bgm/us/" + name);
            if (!e || (song && (n >= songs || name.find("race") != 0))) continue; // (классика photo_* – для фоторежима)
            const Bytes b = vol.read(*e);
            FILE* f = std::fopen((dir + "/music/" + name).c_str(), "wb");
            std::fwrite(b.data(), 1, b.size(), f), std::fclose(f);
            ++n, total += b.size();
            std::printf("%s %s %.1f MB, format %u rate %u channels %u gap %u: %s\n", g, name.c_str(), double(b.size()) / 1048576, rd32(b, 8), rd32(b, 12), rd32(b, 16), rd32(b, 20), r.title.c_str());
        }
    }
    std::fclose(list);
    std::printf("music: %.1f MB\n", double(total) / 1048576);
}
// Названия трасс: в базе они есть не у всех (игра показывала картинки).
static std::string course_name(const db::CourseEntry& c) {
    static const std::map<std::string, const char*> names{{"yosemite", "El Capitan"}, {"lasvegas", "Las Vegas Drag Strip"}, {"paris_rally", "George V Paris"}, {"paris_tarmac", "Opera Paris"}, {"assisi", "Citta di Aria"}, {"motegi", "Twin Ring Motegi Road"},
        {"motegi_west", "Motegi West"}, {"motegi_east", "Motegi East"}, {"trialmt", "Trial Mountain"}, {"nursnow", "Chamonix"}, {"route5", "Special Stage Route 5"}, {"route5_club", "Clubman Stage Route 5"}, {"grandvalley", "Grand Valley Speedway"},
        {"grandvalley_east", "Grand Valley East"}, {"highspeedring", "High Speed Ring"}, {"midfield", "Mid-Field Raceway"}, {"20r60r", "Skid Pad 20R-60R"}, {"gymkhana", "Gymkhana"}, {"deepforest", "Deep Forest Raceway"}, {"nurburgring", "Nurburgring Nordschleife"},
        {"infineon", "Infineon Raceway"}, {"infineon_nascar", "Infineon Stock Car"}, {"oval", "Super Speedway Test Oval"}, {"apricot", "Apricot Hill"}, {"tahiti_maze", "Tahiti Maze"}, {"testcourse", "Test Course"}, {"mini", "Beginner Course"},
        {"montecarlo", "Cote d'Azur"}, {"seoul", "Seoul Central"}, {"kashiwa", "Motorland"}, {"akasaka", "Tokyo R246"}, {"suzuka", "Suzuka Circuit"}, {"suzuka_east", "Suzuka East"}, {"suzuka_west", "Suzuka West"}, {"seattle", "Seattle Circuit"},
        {"icerace", "Ice Arena"}, {"new_fisco", "Fuji Speedway 2005"}, {"new_fisco_gt", "Fuji Speedway 2005 GT"}, {"fisco", "Fuji Speedway 90's"}, {"fisco_old", "Fuji Speedway 80's"}, {"autumn", "Autumn Ring"}, {"sarthe", "Circuit de la Sarthe I"},
        {"sarthe_old", "Circuit de la Sarthe II"}, {"yosemite_dirt", "Cathedral Rocks I"}, {"yosemite_dirt_short", "Cathedral Rocks II"}, {"smtsouth", "Swiss Alps"}, {"tsukuba", "Tsukuba Circuit"}, {"tsukuba_wet", "Tsukuba Circuit Wet"}, {"laguna", "Laguna Seca"},
        {"capri", "Costa di Amalfi"}, {"newyork", "New York"}, {"hongkong", "Hong Kong"}, {"grandcanyon", "Grand Canyon"}};
    std::string l = c.label;
    const bool back = l.rfind("r_", 0) == 0;
    if (back) l = l.substr(2);
    const auto i = names.find(l);
    std::string n = i != names.end() ? i->second : !c.name.empty() ? c.name : l;
    if (l.rfind("ss_", 0) == 0) { if (n == l) n = l.substr(3), n[0] = char(std::toupper(n[0])); n += " (SS)"; }
    return back ? n + " (обратно)" : n;
}
// gt4.dat: все файлы базы, которые движок читает для любой машины и трассы.
void write_data(Disc& disc, const std::string& dir) {
    std::map<std::string, Bytes> files;
    gt3r::Volume* vol = &disc.volume();
    db::SpecDb sdb([&](const std::string& p) -> std::optional<Bytes> { const auto* e = vol->find(p); if (!e) return std::nullopt; Bytes b = vol->read(*e); files[p] = b; return b; },
                   [&](const std::string& d) { std::vector<std::string> l = vol->list_dir(d); Bytes b; for (auto& x : l) b.insert(b.end(), x.begin(), x.end()), b.push_back('\n'); files["dir:" + d] = b; return l; }, "american");
    const sim::Program program = sim::Program::load(disc);
    size_t cars = 0, ok = 0;
    for (const db::CarEntry& c : sdb.cars()) { sim::Equipment e; ++cars, ok += sim::stock_car(sdb, program, c.label, e); race::read_car_spec(sdb, c.label); }
    sim::course_row(sdb, "tsukuba");
    write_sound(disc, dir);
    Pack::write(dir + "/gt4.dat", files);
    if (FILE* f = std::fopen((dir + "/list.txt").c_str(), "wb")) { // трасса: crs|метка|название|мест на старте; машина: car|метка|название|л.с.|кг – меню показывает те, чьи файлы есть
        for (const db::CourseEntry& c : sdb.courses()) {
            const auto* e = vol->find("crs/" + c.label);
            if (!e || c.label.rfind("ss_", 0) == 0) continue; // ss_* – площадки фоторежима, ездить там негде
            const Bytes data = vol->read(*e);
            const course::Runway road = course::Runway::parse(course::CourseFile::parse(data).section(data, course::kSlotRunway));
            std::fprintf(f, "crs|%s|%s|%zu\n", c.label.c_str(), course_name(c).c_str(), road.grid.size());
        }
        for (const db::CarEntry& c : sdb.cars()) {
            sim::Equipment e;
            sim::Spec spec;
            int ps = 0, kg = 0;
            if (sim::stock_car(sdb, program, c.label, e)) sim::build_spec(sdb, program, e, 0, spec), ps = int(sim::spec_figures(spec).ps + 0.5f), kg = spec.weight_kg();
            std::fprintf(f, "car|%s|%s|%d|%d\n", c.label.c_str(), c.name.c_str(), ps, kg);
        }
        std::fclose(f);
    }
    size_t n = 0;
    for (auto& [p, b] : files) n += b.size();
    std::printf("gt4.dat: %zu files, %.2f MB, cars %zu of %zu\n", files.size(), double(n) / 1048576, ok, cars);
}
#endif
