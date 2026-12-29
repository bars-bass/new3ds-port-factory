#ifndef __3DS__
// Конвертер: трасса или машина из своего образа -> модель для 3DS (g4m.h).
#include "g4m.h"
#include "g4a.h"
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
#include "gt4r/formats/model/model_script.h"
#include "gt4r/race/car_spec.h"
#include "gt4r/race/drive_camera.h"
#include "gt4r/race/gadgets.h"
#include "gt4r/race/gadget_bodies.h"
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
#include <set>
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
void encode_textures(Out& o, std::vector<std::vector<uint8_t>>& data, int top, bool sky) {
    data.assign(o.img.size(), {});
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
            t = {};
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
}
void write(Out& o, G4Head h, ByteSpan vis, const std::string& path, int top, bool sky = false) {
    std::vector<std::vector<uint8_t>> data;
    encode_textures(o, data, top, sky);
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
// ---- CLUT-анимации барьеров, конусы/щиты (GDGT) и анимированные люди/флаги (G4A1) ----
static int bake_cluts(scene::Model& m, std::vector<gt3r::gtm1::ClutSet>& sets) {
    // На 45 из 110 трасс стрелки-барьеры перекрытых развилок и знаки хранят прозрачную палитру и видны только в CLUT-анимации.
    // Прогоняем анимации группы 0 и берём самый яркий/непрозрачный кадр, чтобы все перекрытия на развилках были чётко видны.
    int lit = 0;
    for (gt3r::gtm1::ClutSet& cs : sets) {
        const std::vector<u32> recs = cs.textures.records();
        if (recs.empty()) continue;
        std::map<u32, std::pair<double, std::vector<u32>>> best;
        cs.textures.player().reset();
        auto sample = [&] {
            cs.textures.refresh();
            for (u32 r : recs) {
                const std::vector<u32>* px = cs.textures.rgba(r);
                if (!px || px->empty()) continue;
                double sc = 0;
                for (u32 c : *px) {
                    const double a = double((c >> 24) & 255);
                    sc += a * (double(c & 255) + double((c >> 8) & 255) + double((c >> 16) & 255) + 64.0);
                }
                auto& b = best[r];
                if (b.second.empty() || sc > b.first) b = {sc, *px};
            }
        };
        sample();
        for (int k = 0; k < 24; ++k) {
            cs.textures.player().update(0.1f, 0);
            sample();
        }
        for (auto& [r, b] : best) {
            const size_t ti = size_t(cs.first) + size_t(r);
            if (ti < m.textures.size() && b.second.size() == m.textures[ti].rgba.size()) {
                m.textures[ti].rgba = std::move(b.second);
                ++lit;
            }
        }
    }
    return lit;
}

using AnimMat = std::array<float, 16>;
constexpr AnimMat kAnimId{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
static AnimMat anim_mul(const AnimMat& a, const AnimMat& b) {
    AnimMat r{};
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) for (int k = 0; k < 4; ++k) r[size_t(i * 4 + j)] += a[size_t(i * 4 + k)] * b[size_t(k * 4 + j)];
    return r;
}
static AnimMat anim_rot(float ax, float ay, float az, float rad) {
    const float len = std::sqrt(ax * ax + ay * ay + az * az);
    if (!(len > 0)) return kAnimId;
    ax /= len, ay /= len, az /= len;
    const float c = std::cos(rad), s = std::sin(rad), t = 1 - c;
    return {t * ax * ax + c, t * ax * ay + s * az, t * ax * az - s * ay, 0,
            t * ax * ay - s * az, t * ay * ay + c, t * ay * az + s * ax, 0,
            t * ax * az + s * ay, t * ay * az - s * ax, t * az * az + c, 0, 0, 0, 0, 1};
}
static AnimMat anim_inv(const AnimMat& m) {
    const float a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
    const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (std::fabs(det) < 1e-12f) return kAnimId;
    AnimMat r = kAnimId;
    r[0] = (e * i - f * h) / det, r[1] = (c * h - b * i) / det, r[2] = (b * f - c * e) / det;
    r[4] = (f * g - d * i) / det, r[5] = (a * i - c * g) / det, r[6] = (c * d - a * f) / det;
    r[8] = (d * h - e * g) / det, r[9] = (b * g - a * h) / det, r[10] = (a * e - b * d) / det;
    for (int j = 0; j < 3; ++j) r[size_t(12 + j)] = -(m[12] * r[size_t(j)] + m[13] * r[size_t(4 + j)] + m[14] * r[size_t(8 + j)]);
    return r;
}

struct AnimUse {
    int switch_cell = -1, weight_cell = -1, cases = 0;
    int switch2_cell = -1, cases2 = 0;
    bool other = false, calls = false, drawn = false;
    std::set<u32> texture_sets;
    std::vector<G4AMove> moves;
    AnimMat pivot = kAnimId;
};
static AnimUse scan_anim_prog(ByteSpan b, size_t start) {
    AnimUse use;
    std::set<size_t> seen;
    std::vector<size_t> work{start};
    std::vector<AnimMat> stack{kAnimId};
    bool several = false, third = false;
    auto rd16u = [&](size_t o) { return u16(b[o] | u16(b[o + 1]) << 8); };
    auto s16_at = [&](size_t o) { return s32(s16(rd16u(o))); };
    auto op_sz = [](u8 op) -> int {
        switch (op) {
        case 0x01: case 0x0B: case 0x0C: case 0x0D: case 0x17: case 0x18: case 0x1A: case 0x1B: case 0x1D: case 0x1E: case 0x22: case 0x23: case 0x25: case 0x26:
        case 0x2D: case 0x2E: case 0x30: case 0x38: case 0x39: case 0x3A: case 0x3B: case 0x3C: case 0x3D: case 0x3E: case 0x3F: case 0x40: case 0x43: case 0x47:
        case 0x4E: case 0x4F: case 0x56: case 0x57: case 0x58: return 0;
        case 0x02: case 0x04: case 0x0E: case 0x19: case 0x1F: case 0x29: case 0x2A: case 0x2B: case 0x2F: case 0x50: case 0x59: return 1;
        case 0x03: case 0x05: case 0x1C: case 0x20: case 0x2C: case 0x44: case 0x45: case 0x46: case 0x48: case 0x49: case 0x4A: case 0x4B: case 0x4C: case 0x51: case 0x5A: return 2;
        case 0x41: case 0x42: return 3;
        case 0x14: case 0x15: case 0x16: case 0x21: case 0x24: case 0x27: case 0x32: case 0x34: case 0x35: case 0x36: return 4;
        case 0x54: case 0x55: return 8;
        case 0x11: case 0x12: case 0x31: return 12;
        case 0x13: case 0x28: case 0x33: case 0x37: case 0x52: case 0x53: return 16;
        case 0x0F: case 0x10: return 64;
        default: return -1;
        }
    };
    while (!work.empty()) {
        size_t pc = work.back();
        work.pop_back();
        while (pc < b.size() && seen.insert(pc).second) {
            const u8 op = b[pc];
            const size_t a = pc + 1;
            if (op == 0x00) break;
            if (op == 0x06 || op == 0x4D) {
                if (a + 3 > b.size()) return use;
                const u32 n = b[a + 2];
                const size_t tab = a + 3;
                if (tab + 2 * size_t(n) > b.size()) return use;
                for (u32 k = 0; k < n; ++k) work.push_back(size_t(s64(tab + 2 * k) + s16_at(tab + 2 * k)));
                if (op == 0x4D) {
                    const int cell = int(rd16u(a));
                    if (use.switch_cell < 0) use.switch_cell = cell, use.cases = int(n);
                    else if (use.switch_cell != cell) {
                        if (use.switch2_cell < 0) use.switch2_cell = cell, use.cases2 = int(n);
                        else if (use.switch2_cell != cell) third = true;
                    }
                }
                pc = tab + 2 * size_t(n);
                continue;
            }
            if (op == 0x07) {
                if (a + 17 > b.size()) return use;
                const u32 n = b[a + 16];
                for (u32 k = 0; k < n && a + 19 + 2 * k <= b.size(); ++k) work.push_back(size_t(s64(a + 17 + 2 * k) + s16_at(a + 17 + 2 * k)));
                if (n) break;
                pc = a + 17;
                continue;
            }
            if (op == 0x08) { if (a + 1 > b.size()) return use; pc = size_t(s64(a) + std::int8_t(b[a])); continue; }
            if (op == 0x09) { if (a + 2 > b.size()) return use; pc = size_t(s64(a) + s16_at(a)); continue; }
            if (op == 0x0A) {
                if (a + 1 > b.size()) return use;
                const size_t skip = a + 1 + 12 * size_t(b[a]);
                if (skip + 2 > b.size()) return use;
                work.push_back(size_t(s64(skip) + s16_at(skip)));
                pc = skip + 2;
                continue;
            }
            const int n = op_sz(op);
            if (n < 0 || a + size_t(n) > b.size()) { use.other = true; return use; }
            if (op == 0x4C) {
                if (use.weight_cell < 0) use.weight_cell = int(rd16u(a));
                else if (use.weight_cell != int(rd16u(a))) several = true;
            }
            if (op >= 0x02 && op <= 0x05) use.drawn = true;
            use.calls |= op == 0x02 || op == 0x03;
            if (use.moves.empty() && !use.drawn) {
                auto f = [&](size_t o) { float v; std::memcpy(&v, b.data() + o, 4); return v; };
                AnimMat& top = stack.back();
                if (op == 0x0C) stack.push_back(top);
                else if (op == 0x0D && stack.size() > 1) stack.pop_back();
                else if (op == 0x0F || op == 0x10) { AnimMat m; for (int k = 0; k < 16; ++k) m[size_t(k)] = f(a + 4 * size_t(k)); top = op == 0x0F ? m : anim_mul(m, top); }
                else if (op == 0x11) { for (int j = 0; j < 4; ++j) top[size_t(12 + j)] += f(a) * top[size_t(j)] + f(a + 4) * top[size_t(4 + j)] + f(a + 8) * top[size_t(8 + j)]; }
                else if (op == 0x12) { for (int r = 0; r < 3; ++r) for (int j = 0; j < 4; ++j) top[size_t(r * 4 + j)] *= f(a + 4 * size_t(r)); }
                else if (op == 0x13) top = anim_mul(anim_rot(f(a), f(a + 4), f(a + 8), f(a + 12)), top);
                else if (op >= 0x14 && op <= 0x16) top = anim_mul(anim_rot(op == 0x14, op == 0x15, op == 0x16, f(a) * 3.14159265f / 180.0f), top);
            }
            if (op >= 0x44 && op <= 0x4B && op != 0x47) {
                G4AMove mv{op, {}, int32_t(rd16u(a))};
                bool known = false;
                for (const G4AMove& have : use.moves) known |= have.op == mv.op && have.cell == mv.cell;
                if (use.drawn) use.other = true;
                else if (!known) { if (use.moves.empty()) use.pivot = stack.back(); use.moves.push_back(mv); }
            }
            if (op == 0x54 || op == 0x55) use.other = true;
            if (op == 0x2B) use.texture_sets.insert(b[a]);
            if (op == 0x2C) use.texture_sets.insert(rd16u(a));
            pc = a + size_t(n);
        }
    }
    use.other |= several || third;
    return use;
}

static std::vector<u32> export_anim(ByteSpan set, float color_scale, const gt3r::gtm1::Options& decode, const std::string& path, int top) {
    std::vector<u32> moved_nodes;
    if (!mdls::is_mdls(set)) return moved_nodes;
    const mdls::Header mh = mdls::read_header(set);
    const mdls::Script script = mdls::Script::parse(set);
    if (script.empty()) return moved_nodes;
    struct AItem {
        u32 model = 0;
        int switch_cell = -1, weight_cell = -1, switch2_cell = -1, cases2 = 1;
        std::vector<G4AMove> moves;
        AnimMat pivot = kAnimId, pivot_inv = kAnimId;
        struct KPair { scene::Mesh first, second; };
        std::vector<KPair> keys;
        bool alpha_anim = false;
    };
    std::vector<AItem> items;
    std::set<u32> used_sets, calling;
    int most_cases = 1;
    bool any_weight = false;
    for (u32 i = 0; i < mh.models && i < script.models.size(); ++i) {
        if (script.models[i].draw < 0 && script.models[i].tick < 0) continue;
        const u32 prog = rd32(set, mh.model_table + 0x28 * size_t(i) + 0x18);
        if (!prog || prog >= mh.size) continue;
        const AnimUse use = scan_anim_prog(set.first(mh.size), prog);
        if (use.other || (use.switch_cell < 0 && use.weight_cell < 0 && use.moves.empty())) continue;
        if (use.switch2_cell >= 0 && use.cases * use.cases2 > 256) continue;
        AItem a;
        a.model = i, a.switch_cell = use.switch_cell, a.weight_cell = use.weight_cell, a.moves = use.moves;
        if (use.switch2_cell >= 0) a.switch2_cell = use.switch2_cell, a.cases2 = std::max(use.cases2, 1);
        a.pivot = use.pivot, a.pivot_inv = anim_inv(use.pivot);
        a.keys.resize(size_t(use.switch_cell >= 0 ? std::max(use.cases, 1) : 1) * size_t(a.cases2));
        if (a.switch2_cell < 0) most_cases = std::max(most_cases, int(a.keys.size()));
        any_weight |= use.weight_cell >= 0;
        used_sets.insert(use.texture_sets.begin(), use.texture_sets.end());
        if (use.calls) calling.insert(i);
        items.push_back(std::move(a));
    }
    if (items.empty()) return moved_nodes;
    Bytes trimmed(set.begin(), set.begin() + mh.size);
    for (u32 l = 0; l < mh.texture_lists; ++l) {
        const u32 list = rd32(set, mh.texture_table + 4 * size_t(l));
        for (u32 t = 0; t < mh.texture_sets && list && list + 4 * size_t(t) + 4 <= mh.size; ++t)
            if (!used_sets.count(t)) std::memset(trimmed.data() + list + 4 * size_t(t), 0, 4);
    }
    struct Decode { const AItem* model = nullptr; int end = 0; std::vector<std::pair<u32, u32>> regs; scene::Mesh* out = nullptr; };
    struct Batch { bool alone = false; int end = 0; std::set<u32> models; std::map<u32, u32> regs; std::vector<Decode> decodes; };
    std::vector<Batch> batches;
    auto add_dec = [&](Decode d) {
        const bool alone = calling.count(d.model->model) != 0;
        auto takes = [&](const Batch& b) {
            if (b.alone || b.end != d.end || b.models.count(d.model->model)) return false;
            for (const auto& [c, v] : d.regs) if (auto it = b.regs.find(c); it != b.regs.end() && it->second != v) return false;
            return true;
        };
        auto it = alone ? batches.end() : std::find_if(batches.begin(), batches.end(), takes);
        if (it == batches.end()) it = batches.insert(it, Batch{}), it->alone = alone, it->end = d.end;
        it->models.insert(d.model->model);
        it->regs.insert(d.regs.begin(), d.regs.end());
        it->decodes.push_back(std::move(d));
    };
    const int ends = any_weight ? 2 : 1;
    for (int end = 0; end < ends; ++end)
        for (int k = 0; k < most_cases; ++k)
            for (AItem& a : items) {
                if (a.switch2_cell >= 0 || size_t(k) >= a.keys.size()) continue;
                Decode d{&a, end, {}, end ? &a.keys[size_t(k)].second : &a.keys[size_t(k)].first};
                if (a.switch_cell >= 0) d.regs.push_back({u32(a.switch_cell), u32(k)});
                add_dec(std::move(d));
            }
    for (AItem& a : items) {
        if (a.switch2_cell < 0) continue;
        for (size_t key = 0; key < a.keys.size(); ++key)
            for (int end = 0; end < ends; ++end) {
                Decode d{&a, end, {{u32(a.switch_cell), u32(key / size_t(a.cases2))}, {u32(a.switch2_cell), u32(key % size_t(a.cases2))}}, end ? &a.keys[key].second : &a.keys[key].first};
                add_dec(std::move(d));
            }
    }
    scene::Model tex_holder;
    for (const Batch& b : batches) {
        mdls::Scene sc;
        sc.color_scale = color_scale;
        sc.only_models.assign(b.models.begin(), b.models.end());
        sc.others_empty = !b.alone;
        sc.registers.assign(script.register_cells, 0);
        for (const auto& [c, v] : b.regs) if (c < sc.registers.size()) sc.registers[c] = v;
        sc.morph_weight = float(b.end);
        const Bytes block = mdls::to_gtm1(trimmed, nullptr, sc);
        const gt3r::gtm1::Gtm1 g = gt3r::gtm1::Gtm1::parse(block);
        gt3r::gtm1::Options o = decode;
        o.textures = true;
        if (b.alone) o.node = int(*b.models.begin());
        scene::Model built = gt3r::gtm1::build_model(g, o, "anim");
        std::set<u32> adds;
        for (u32 model : b.models) for (const gt3r::gtm1::Draw& dr : g.run(model)) if (dr.alpha_mode == 0x48) adds.insert(model);
        std::vector<int> to(built.textures.size(), -1);
        std::map<int, scene::Mesh*> by_node;
        for (scene::Mesh& mesh : built.meshes) by_node.try_emplace(mesh.node, &mesh);
        for (const Decode& d : b.decodes) {
            scene::Mesh mesh;
            if (auto it = by_node.find(int(d.model->model)); it != by_node.end()) mesh = std::move(*it->second);
            for (scene::Primitive& p : mesh.primitives) {
                if (adds.count(d.model->model) && (p.flags & scene::kAlphaBlend)) p.flags = (p.flags & ~u32(scene::kAlphaBlend)) | scene::kAdditive | scene::kNoDepthWrite;
                if (p.texture < 0 || size_t(p.texture) >= to.size()) continue;
                int& at = to[size_t(p.texture)];
                if (at < 0) {
                    scene::Texture& t = built.textures[size_t(p.texture)];
                    auto same = [&](const scene::Texture& hv) { return hv.width == t.width && hv.height == t.height && hv.clamp_u == t.clamp_u && hv.clamp_v == t.clamp_v && hv.rgba == t.rgba; };
                    auto ti = std::find_if(tex_holder.textures.begin(), tex_holder.textures.end(), same);
                    at = int(ti - tex_holder.textures.begin());
                    if (ti == tex_holder.textures.end()) tex_holder.textures.push_back(std::move(t));
                }
                p.texture = at;
            }
            *d.out = std::move(mesh);
        }
    }
    if (ends == 1) for (AItem& a : items) for (auto& k : a.keys) k.second = k.first;
    // Конвертируем в компактный формат G4A2: общие текстуры, дедуплицированные G4AAttr (12 Б), G4APos (6 Б) и индексы u16.
    Out o;
    std::vector<int> tmap(tex_holder.textures.size(), -1);
    auto get_tex = [&](int idx, bool alpha_test, bool soft, uint8_t aref, uint8_t mode) -> int16_t {
        if (idx < 0 || size_t(idx) >= tex_holder.textures.size()) return -1;
        int& r = tmap[size_t(idx)];
        if (r < 0) {
            const scene::Texture& s = tex_holder.textures[size_t(idx)];
            Img im{int(s.width), int(s.height), std::vector<uint8_t>(size_t(s.width) * s.height * 4)};
            if (s.rgba.size() >= size_t(s.width) * s.height && s.width && s.height) std::memcpy(im.p.data(), s.rgba.data(), im.p.size());
            for (size_t k = 0; k < o.img.size() && r < 0; ++k) if (o.img[k].w == im.w && o.img[k].h == im.h && o.clamp[k] == std::pair(s.clamp_u, s.clamp_v) && o.img[k].p == im.p) r = int(k);
            if (r < 0) { r = int(o.img.size()); o.img.push_back(std::move(im)); o.cut.push_back(0); o.keep_alpha.push_back(false); o.no_mips.push_back(s.no_mips); o.weight.push_back(false); o.clamp.push_back({s.clamp_u, s.clamp_v}); }
        }
        if (alpha_test && !soft) o.cut[size_t(r)] = std::max(o.cut[size_t(r)], int(aref));
        if (mode != G4_OPAQUE || alpha_test) o.keep_alpha[size_t(r)] = true;
        return int16_t(r);
    };
    auto to_attrs = [](const scene::Mesh& mesh) -> std::vector<G4AAttr> {
        std::vector<uint8_t> twice(mesh.vertices.size(), 0);
        for (const scene::Primitive& p : mesh.primitives) if (p.flags & scene::kVertexColor2x) for (uint32_t i = 0; i < p.index_count; ++i) twice[mesh.indices[p.first_index + i]] = 1;
        std::vector<const scene::Primitive*> of(mesh.vertices.size(), nullptr);
        for (const scene::Primitive& p : mesh.primitives) for (uint32_t i = 0; i < p.index_count; ++i) of[mesh.indices[p.first_index + i]] = &p;
        std::vector<G4AAttr> as(mesh.vertices.size());
        for (size_t i = 0; i < mesh.vertices.size(); ++i) {
            const scene::Vertex& v = mesh.vertices[i];
            G4AAttr& q = as[i];
            q.u = v.uv[0], q.v = v.uv[1];
            const scene::Material* mat = of[i] && !(of[i]->flags & scene::kUnlit) && of[i]->material.valid ? &of[i]->material : nullptr;
            for (int k = 0; k < 4; ++k) {
                float c = float((v.color >> (8 * k)) & 255);
                if (k < 3) { if (!twice[i]) c *= 128.0f / 255; if (mat) c *= std::min(2.0f, mat->diffuse[k] * mat->scale); }
                q.rgba[k] = uint8_t(std::clamp(std::lround(c), 0L, 255L));
            }
        }
        return as;
    };
    auto hash_bytes = [](const void* p, size_t n) -> uint64_t {
        uint64_t h = 1469598103934665603ull;
        const uint8_t* b = static_cast<const uint8_t*>(p);
        for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ull;
        return h;
    };
    std::vector<G4AAttr> gattrs;
    std::vector<G4APos> gpos;
    std::map<std::pair<uint64_t, uint32_t>, std::vector<uint32_t>> attr_pool, pos_pool, idx_pool;
    auto intern_attr = [&](const std::vector<G4AAttr>& v) -> uint32_t {
        const uint64_t hk = hash_bytes(v.data(), v.size() * sizeof(G4AAttr));
        auto& bucket = attr_pool[{hk, uint32_t(v.size())}];
        for (uint32_t off : bucket) if (std::memcmp(gattrs.data() + off, v.data(), v.size() * sizeof(G4AAttr)) == 0) return off;
        const uint32_t off = uint32_t(gattrs.size());
        gattrs.insert(gattrs.end(), v.begin(), v.end());
        bucket.push_back(off);
        return off;
    };
    auto intern_pos = [&](const std::vector<G4APos>& v) -> uint32_t {
        const uint64_t hk = hash_bytes(v.data(), v.size() * sizeof(G4APos));
        auto& bucket = pos_pool[{hk, uint32_t(v.size())}];
        for (uint32_t off : bucket) if (std::memcmp(gpos.data() + off, v.data(), v.size() * sizeof(G4APos)) == 0) return off;
        const uint32_t off = uint32_t(gpos.size());
        gpos.insert(gpos.end(), v.begin(), v.end());
        bucket.push_back(off);
        return off;
    };
    auto intern_idx = [&](const std::vector<uint16_t>& v) -> uint32_t {
        const uint64_t hk = hash_bytes(v.data(), v.size() * 2);
        auto& bucket = idx_pool[{hk, uint32_t(v.size())}];
        for (uint32_t off : bucket) if (std::memcmp(o.idx.data() + off, v.data(), v.size() * 2) == 0) return off;
        const uint32_t off = uint32_t(o.idx.size());
        o.idx.insert(o.idx.end(), v.begin(), v.end());
        bucket.push_back(off);
        return off;
    };
    std::vector<G4AModel> gmodels;
    std::vector<G4AKey> gkeys;
    std::vector<G4AMove> gmoves;
    for (AItem& a : items) {
        G4AModel gm{};
        gm.node = a.model;
        gm.switch_cell = a.switch_cell, gm.weight_cell = a.weight_cell, gm.switch2_cell = a.switch2_cell, gm.cases2 = a.cases2;
        gm.key_first = uint32_t(gkeys.size()), gm.key_count = uint32_t(a.keys.size());
        gm.move_first = uint32_t(gmoves.size()), gm.move_count = uint32_t(a.moves.size());
        std::memcpy(gm.pivot, a.pivot.data(), 64);
        std::memcpy(gm.pivot_inv, a.pivot_inv.data(), 64);
        gmoves.insert(gmoves.end(), a.moves.begin(), a.moves.end());
        // Общие org и scale для всей модели, чтобы смежные позы (key[k].second == key[k+1].first) квантовались в ОДИНАКОВЫЕ int16 и дедуплицировались!
        float mlo[3] = {1e9f, 1e9f, 1e9f}, mhi[3] = {-1e9f, -1e9f, -1e9f};
        for (auto& kp : a.keys) {
            for (const scene::Vertex& v : kp.first.vertices) for (int k = 0; k < 3; ++k) mlo[k] = std::min(mlo[k], v.pos[k]), mhi[k] = std::max(mhi[k], v.pos[k]);
            for (const scene::Vertex& v : kp.second.vertices) for (int k = 0; k < 3; ++k) mlo[k] = std::min(mlo[k], v.pos[k]), mhi[k] = std::max(mhi[k], v.pos[k]);
        }
        float morg[3] = {}, mext = 0.01f;
        for (int k = 0; k < 3; ++k) { morg[k] = std::round((mlo[k] + mhi[k]) * 0.5f); mext = std::max({mext, std::fabs(mhi[k] - morg[k]), std::fabs(mlo[k] - morg[k])}); }
        const float mscale = mext / 32000.0f;
        auto pack_pos = [&](const scene::Mesh& mesh) -> std::vector<G4APos> {
            std::vector<G4APos> pv(mesh.vertices.size());
            const float inv = 1.0f / mscale;
            for (size_t i = 0; i < mesh.vertices.size(); ++i) {
                const scene::Vertex& v = mesh.vertices[i];
                pv[i] = {int16_t(std::clamp(std::lround((v.pos[0] - morg[0]) * inv), -32767L, 32767L)),
                         int16_t(std::clamp(std::lround((v.pos[1] - morg[1]) * inv), -32767L, 32767L)),
                         int16_t(std::clamp(std::lround((v.pos[2] - morg[2]) * inv), -32767L, 32767L))};
            }
            return pv;
        };
        bool any_valid = false;
        for (auto& kp : a.keys) {
            G4AKey gk{};
            const scene::Mesh& m1 = kp.first;
            const bool same_topo = kp.second.vertices.size() == m1.vertices.size() && kp.second.indices.size() == m1.indices.size();
            const scene::Mesh& m2 = same_topo ? kp.second : m1;
            if (m1.vertices.empty() || m1.vertices.size() > 65535) { gkeys.push_back(gk); continue; }
            for (int k = 0; k < 3; ++k) gk.lo[k] = 1e9f, gk.hi[k] = -1e9f, gk.org[k] = morg[k];
            gk.scale = mscale;
            for (const scene::Vertex& v : m1.vertices) for (int k = 0; k < 3; ++k) gk.lo[k] = std::min(gk.lo[k], v.pos[k]), gk.hi[k] = std::max(gk.hi[k], v.pos[k]);
            for (const scene::Vertex& v : m2.vertices) for (int k = 0; k < 3; ++k) gk.lo[k] = std::min(gk.lo[k], v.pos[k]), gk.hi[k] = std::max(gk.hi[k], v.pos[k]);
            gk.prim_first = uint32_t(o.prim.size());
            for (const scene::Primitive& p : m1.primitives) {
                if (!p.index_count || (p.flags & (scene::kAlphaOnly | scene::kDepthOnly))) continue;
                if (p.env_kind != 0 || (p.flags & scene::kDestAlphaAdd) || p.material.specular_local) continue;
                G4Prim q{};
                q.mode = p.flags & scene::kMultiplyDest ? G4_MULTIPLY : p.flags & scene::kAdditive ? G4_ADD : p.flags & scene::kAlphaBlend ? G4_BLEND : G4_OPAQUE;
                q.flags = uint8_t((p.flags & scene::kAlphaTest ? G4_ALPHATEST : 0) | (p.flags & scene::kNoDepthWrite ? G4_NODEPTH : 0) | (p.flags & scene::kDoubleSided ? G4_TWOSIDED : 0) | (p.flags & scene::kCoplanarOverlay ? G4_OVERLAY : 0));
                q.aref = uint8_t(std::clamp(std::lround((p.alpha_ref >= 0 ? p.alpha_ref : 0.5f) * 255), 1L, 254L));
                const bool soft = p.flags & scene::kAlphaFailBlend;
                if (soft) q.aref = 32;
                q.tex = get_tex(p.texture, (q.flags & G4_ALPHATEST) != 0, soft, q.aref, q.mode);
                std::vector<uint16_t> pidx;
                const uint32_t end = std::min<uint32_t>(p.first_index + p.index_count, uint32_t(m1.indices.size()));
                for (uint32_t i = p.first_index; i + 2 < end; i += 3) {
                    const u32 i0 = m1.indices[i], i1 = m1.indices[i + 1], i2 = m1.indices[i + 2];
                    if (i0 < m1.vertices.size() && i1 < m1.vertices.size() && i2 < m1.vertices.size()) pidx.insert(pidx.end(), {uint16_t(i0), uint16_t(i1), uint16_t(i2)});
                }
                if (!pidx.empty()) { q.idx = intern_idx(pidx), q.nidx = uint32_t(pidx.size()); o.prim.push_back(q); }
            }
            gk.prim_count = uint32_t(o.prim.size()) - gk.prim_first;
            if (!gk.prim_count) { gkeys.push_back(gk); continue; }
            gk.nvert = uint32_t(m1.vertices.size());
            const std::vector<G4AAttr> a1 = to_attrs(m1);
            gk.attr_first = intern_attr(a1);
            bool col_diff = false;
            if (&m2 != &m1) for (size_t v = 0; v < m1.vertices.size(); ++v) if (m2.vertices[v].color != m1.vertices[v].color) { col_diff = true; break; }
            if (col_diff) { a.alpha_anim = true; gk.attr_second = intern_attr(to_attrs(m2)); } else gk.attr_second = gk.attr_first;
            const std::vector<G4APos> p1 = pack_pos(m1);
            gk.pos_first = intern_pos(p1);
            if (&m2 != &m1) {
                const std::vector<G4APos> p2 = pack_pos(m2);
                gk.pos_second = (std::memcmp(p1.data(), p2.data(), p1.size() * sizeof(G4APos)) == 0) ? gk.pos_first : intern_pos(p2);
            } else gk.pos_second = gk.pos_first;
            any_valid = true;
            gkeys.push_back(gk);
        }
        gm.alpha_anim = a.alpha_anim ? 1 : 0;
        if (any_valid) { gmodels.push_back(gm); moved_nodes.push_back(a.model); }
    }
    if (gmodels.empty()) return moved_nodes;
    std::vector<std::vector<uint8_t>> tdata;
    encode_textures(o, tdata, top, false);
    std::vector<G4AScrEntry> smods(script.models.size());
    for (size_t i = 0; i < script.models.size(); ++i) smods[i] = {script.models[i].setup, script.models[i].tick, script.models[i].draw};
    auto up = [](uint32_t v) { return (v + 127) & ~127u; };
    G4AHead h{};
    std::memcpy(h.magic, "G4A2", 4);
    h.ntex = uint32_t(o.tex.size()), h.nmodel = uint32_t(gmodels.size()), h.nkey = uint32_t(gkeys.size()), h.nmove = uint32_t(gmoves.size());
    h.nprim = uint32_t(o.prim.size()), h.nattr = uint32_t(gattrs.size()), h.npos = uint32_t(gpos.size()), h.nidx = uint32_t(o.idx.size());
    h.scr_reg_cells = script.register_cells, h.scr_sec_cells = script.second_cells, h.scr_nmod = uint32_t(smods.size()), h.scr_code_bytes = uint32_t(script.code.size());
    h.time_cell = script.host_cell("time"), h.step_cell = script.host_cell("deltaT");
    h.off_tex = up(sizeof h);
    h.off_model = up(h.off_tex + h.ntex * uint32_t(sizeof(G4Tex)));
    h.off_key = up(h.off_model + h.nmodel * uint32_t(sizeof(G4AModel)));
    h.off_move = up(h.off_key + h.nkey * uint32_t(sizeof(G4AKey)));
    h.off_prim = up(h.off_move + h.nmove * uint32_t(sizeof(G4AMove)));
    h.off_scr_mod = up(h.off_prim + h.nprim * uint32_t(sizeof(G4Prim)));
    h.off_scr_code = up(h.off_scr_mod + h.scr_nmod * uint32_t(sizeof(G4AScrEntry)));
    h.off_attr = up(h.off_scr_code + h.scr_code_bytes);
    h.off_pos = up(h.off_attr + h.nattr * uint32_t(sizeof(G4AAttr)));
    h.off_idx = up(h.off_pos + h.npos * uint32_t(sizeof(G4APos)));
    h.off_data = up(h.off_idx + h.nidx * 2);
    uint32_t at = h.off_data;
    for (G4Tex& t : o.tex) t.off = at, at = up(at + t.bytes);
    h.size = at;
    std::vector<uint8_t> buf(h.size);
    auto put = [&](uint32_t to, const void* p, size_t n) { if (n) std::memcpy(&buf[to], p, n); };
    put(0, &h, sizeof h);
    put(h.off_tex, o.tex.data(), o.tex.size() * sizeof(G4Tex));
    put(h.off_model, gmodels.data(), gmodels.size() * sizeof(G4AModel));
    put(h.off_key, gkeys.data(), gkeys.size() * sizeof(G4AKey));
    put(h.off_move, gmoves.data(), gmoves.size() * sizeof(G4AMove));
    put(h.off_prim, o.prim.data(), o.prim.size() * sizeof(G4Prim));
    put(h.off_scr_mod, smods.data(), smods.size() * sizeof(G4AScrEntry));
    put(h.off_scr_code, script.code.data(), script.code.size());
    put(h.off_attr, gattrs.data(), gattrs.size() * sizeof(G4AAttr));
    put(h.off_pos, gpos.data(), gpos.size() * sizeof(G4APos));
    put(h.off_idx, o.idx.data(), o.idx.size() * 2);
    for (size_t i = 0; i < tdata.size(); ++i) put(o.tex[i].off, tdata[i].data(), tdata[i].size());
    FILE* q = std::fopen(path.c_str(), "wb");
    if (!q) throw std::runtime_error("convert: cannot write " + path);
    std::fwrite(buf.data(), 1, buf.size(), q), std::fclose(q);
    std::printf("%s: %.2f MB; anim models %u, keys %u, attrs %u, pos %u, idx %u, tex %u\n", path.c_str(), buf.size() / 1048576.0, h.nmodel, h.nkey, h.nattr, h.npos, h.nidx, h.ntex);
    std::sort(moved_nodes.begin(), moved_nodes.end());
    return moved_nodes;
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
    const float cscale = course::scenery_color_scale(env);
    const struct { int slot; const char* tag; } parts[] = {{course::kSlotWorld, ""}, {course::kSlotSky, "_sky"}, {course::kSlotFar, "_far"}};
    Out outs[3];
    for (const auto& p : parts) {
        const ByteSpan s = f.section(data, p.slot);
        if (!mdls::is_mdls(s)) continue;
        mdls::Scene sc;
        sc.color_scale = cscale;
        const Bytes block = mdls::to_gtm1(s, nullptr, sc);
        gt3r::gtm1::Options o;
        o.reflection = true, o.road_sheen = true, o.course_env_maps = true, o.alpha_test = true, o.gs_state = true; // проходы блеска помечены, add_model их пропускает
        std::vector<gt3r::gtm1::ClutSet> clut_sets;
        if (p.slot == course::kSlotWorld) o.clut_sets = &clut_sets;
        scene::Model m = gt3r::gtm1::build_model(gt3r::gtm1::Gtm1::parse(block), o, name);
        o.clut_sets = nullptr;
        if (p.slot == course::kSlotWorld) {
            const int lit = bake_cluts(m, clut_sets);
            if (lit) std::printf("  %s: CLUT-анимации барьеров/знаков: %d текстур\n", name.c_str(), lit);
            try {
                const std::vector<u32> moving = export_anim(s, cscale, o, dir + "/crs/" + name + "_anim.g4a", top);
                if (!moving.empty()) std::erase_if(m.meshes, [&](const scene::Mesh& mesh) { return mesh.node >= 0 && std::binary_search(moving.begin(), moving.end(), u32(mesh.node)); });
            } catch (const std::exception& e) { std::printf("  %s: anim skip (%s)\n", name.c_str(), e.what()); }
        }
        for (scene::Mesh& mesh : m.meshes) gt3r::gtm1::mark_coplanar_overlays(mesh);
        Out& out = outs[&p - parts];
        add_model(out, m, 0, true);
        write(out, h, p.slot == course::kSlotWorld ? f.section(data, course::kSlotWorldVis) : ByteSpan{}, dir + "/crs/" + name + p.tag + ".g4m", top, p.slot == course::kSlotSky);
    }
    // Конусы, щиты, перегородки шикан (slot 47 GDGT) и объекты поверх трассы (slot 17) -> _gad.g4m
    {
        Out gad;
        int ngad = 0;
        try {
            const race::Gadgets g = race::Gadgets::parse(f.section(data, course::kSlotGadgets), rnw, -1);
            if (!g.models.empty() && !g.placements.empty() && mdls::is_mdls(g.models)) {
                mdls::Scene sc;
                sc.color_scale = cscale;
                const Bytes block = mdls::to_gtm1(g.models, nullptr, sc);
                gt3r::gtm1::Options o;
                o.alpha_test = true, o.gs_state = true;
                const scene::Model gm = gt3r::gtm1::build_model(gt3r::gtm1::Gtm1::parse(block), o, name + "/gad");
                race::GadgetBodies bodies;
                bodies.reset(g, road);
                scene::Model placed;
                placed.textures = gm.textures;
                for (size_t i = 0; i < g.placements.size() && i < bodies.bodies().size(); ++i) {
                    const int want_node = 2 * g.placements[i].kind;
                    const auto& b = bodies.bodies()[i];
                    std::array<float, 16> tr{b.rot[0], b.rot[3], b.rot[6], 0, b.rot[1], b.rot[4], b.rot[7], 0, b.rot[2], b.rot[5], b.rot[8], 0, b.pos.x, b.pos.y, b.pos.z, 1};
                    for (const scene::Mesh& sm : gm.meshes) {
                        if (sm.node != want_node) continue;
                        scene::Mesh copy = sm;
                        copy.node = -1;
                        copy.transform = tr;
                        placed.meshes.push_back(std::move(copy));
                        ++ngad;
                    }
                }
                if (!placed.meshes.empty()) add_model(gad, placed, 0, true);
            }
        } catch (const std::exception&) {}
        const ByteSpan after = f.section(data, course::kSlotAfter);
        if (mdls::is_mdls(after)) {
            mdls::Scene sc;
            sc.color_scale = cscale;
            const Bytes block = mdls::to_gtm1(after, nullptr, sc);
            gt3r::gtm1::Options o;
            o.alpha_test = true, o.gs_state = true;
            scene::Model am = gt3r::gtm1::build_model(gt3r::gtm1::Gtm1::parse(block), o, name + "/after");
            for (scene::Mesh& mesh : am.meshes) mesh.node = -1, gt3r::gtm1::mark_coplanar_overlays(mesh);
            if (!am.meshes.empty()) add_model(gad, am, 0, true);
        }
        if (!gad.mesh.empty()) {
            write(gad, h, ByteSpan{}, dir + "/crs/" + name + "_gad.g4m", top, false);
            std::printf("  %s: конусы/щиты/барьеры: %d шт.\n", name.c_str(), ngad);
        }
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
