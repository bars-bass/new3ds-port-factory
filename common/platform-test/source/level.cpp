#include "level.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
struct Reader {
    FILE* f; bool ok = true;
    void raw(void* p, size_t n) { if (ok && n && fread(p, 1, n, f) != n) ok = false; }
    template <class T> T get() { T v{}; raw(&v, sizeof v); return v; }
    u32 count(u32 max) { u32 n = get<u32>(); if (n > max) ok = false; return ok ? n : 0; }
};
}

bool Level::load(const char* path) {
    unload();
    error.clear();
    FILE* f = fopen(path, "rb");
    if (!f) { error = "нет файла"; return false; }
    Reader r{f};
    if (r.get<u32>() != 0x31564C58) { fclose(f); error = "не XLV1"; return false; }

    u32 nt = r.count(1024);
    tex.reserve(nt);
    for (u32 i = 0; i < nt && r.ok; i++) {
        u16 w = r.get<u16>(), h = r.get<u16>(); u32 fmt = r.get<u32>(), size = r.get<u32>();
        C3D_Tex t;
        if (!r.ok || fmt > GPU_ETC1A4 || !(fmt <= GPU_RGB8 ? C3D_TexInitMipmap(&t, w, h, (GPU_TEXCOLOR)fmt) : C3D_TexInit(&t, w, h, (GPU_TEXCOLOR)fmt))) { r.ok = false; break; }
        tex.push_back(t);
        if (t.size != size) { r.ok = false; break; }
        r.raw(t.data, size);
        if (fmt <= GPU_RGB8) C3D_TexGenerateMipmap(&tex.back(), GPU_TEXFACE_2D);
        C3D_TexFlush(&tex.back());
        C3D_TexSetFilter(&tex.back(), GPU_LINEAR, GPU_LINEAR);
        if (fmt <= GPU_RGB8) C3D_TexSetFilterMipmap(&tex.back(), GPU_LINEAR);
        C3D_TexSetWrap(&tex.back(), GPU_REPEAT, GPU_REPEAT);
    }
    numVtx = r.count(2000000); numIdx = r.count(6000000);
    if (r.ok) {
        vtx = (Vtx*)linearAlloc(numVtx * sizeof(Vtx) + 16);
        idx = (u16*)linearAlloc(numIdx * 2 + 16);
        if (!vtx || !idx) r.ok = false;
    }
    if (r.ok) {
        r.raw(vtx, numVtx * sizeof(Vtx)); r.raw(idx, numIdx * 2);
        GSPGPU_FlushDataCache(vtx, numVtx * sizeof(Vtx)); GSPGPU_FlushDataCache(idx, numIdx * 2);
    }
    batches.resize(r.count(20000)); numWorld = r.get<u32>();
    for (auto& b : batches) {
        r.raw(&b, sizeof b);
        if (b.tex >= (s32)tex.size() || b.firstVtx >= numVtx || (u64)b.firstIdx + b.numIdx > numIdx) r.ok = false;
    }
    if (numWorld > batches.size()) r.ok = false;
    grounds.resize(r.count(20000));
    for (auto& g : grounds) {
        if (!r.ok) break;
        g.lo = r.get<V3>(); g.hi = r.get<V3>();
        g.v.resize(r.count(65535)); r.raw(g.v.data(), g.v.size() * sizeof(V3));
        g.tri.resize(r.count(200000) * 3); r.raw(g.tri.data(), g.tri.size() * 2);
        g.walls.resize(r.count(65535)); r.raw(g.walls.data(), g.walls.size() * sizeof(Wall));
        for (u16 t : g.tri) if (t >= g.v.size()) r.ok = false;
        for (auto& w : g.walls) if (w.a >= g.v.size() || w.b >= g.v.size()) r.ok = false;
    }
    models.resize(r.count(4096));
    for (auto& m : models) {
        if (!r.ok) break;
        char name[33] = {}; r.raw(name, 32); m.name = name;
        m.parts.resize(r.count(256)); r.raw(m.parts.data(), m.parts.size() * sizeof(Part));
        for (auto& p : m.parts) if (p.batch >= batches.size()) r.ok = false;
    }
    items.resize(r.count(20000)); r.raw(items.data(), items.size() * sizeof(Item));
    bool ok = r.ok;
    fclose(f);
    if (!ok) { unload(); error = "файл повреждён или не хватило памяти"; }
    return ok;
}

void Level::unload() {
    for (auto& t : tex) C3D_TexDelete(&t);
    if (vtx) linearFree(vtx);
    if (idx) linearFree(idx);
    vtx = nullptr; idx = nullptr; numVtx = numIdx = numWorld = 0;
    tex.clear(); batches.clear(); grounds.clear(); models.clear(); items.clear();
}

const Model* Level::model(const char* name) const {
    for (auto& m : models) if (m.name == name) return &m;
    return nullptr;
}

bool Level::floorAt(float x, float z, float maxY, float& outY) const {
    bool hit = false;
    for (auto& g : grounds) {
        if (x < g.lo.x || x > g.hi.x || z < g.lo.z || z > g.hi.z || g.lo.y > maxY || (hit && g.hi.y <= outY)) continue;
        for (size_t i = 0; i < g.tri.size(); i += 3) {
            const V3 &a = g.v[g.tri[i]], &b = g.v[g.tri[i + 1]], &c = g.v[g.tri[i + 2]];
            float d = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
            if (fabsf(d) < 1e-6f) continue;
            float u = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / d;
            float v = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / d;
            float w = 1 - u - v;
            if (u < -1e-4f || v < -1e-4f || w < -1e-4f) continue;
            float y = u * a.y + v * b.y + w * c.y;
            if (y <= maxY && (!hit || y > outY)) { outY = y; hit = true; }
        }
    }
    return hit;
}

void Level::pushOut(V3& p, float r, float height) const {
    for (auto& g : grounds) {
        if (p.x < g.lo.x - r || p.x > g.hi.x + r || p.z < g.lo.z - r || p.z > g.hi.z + r) continue;
        for (auto& w : g.walls) {
            const V3 &a = g.v[w.a], &b = g.v[w.b];
            float lo = fminf(a.y, b.y) + w.lo, hi = fmaxf(a.y, b.y) + w.hi;
            if (p.y + height < lo || p.y + 0.3f > hi) continue;
            float ex = b.x - a.x, ez = b.z - a.z, l2 = ex * ex + ez * ez;
            float t = l2 > 0 ? ((p.x - a.x) * ex + (p.z - a.z) * ez) / l2 : 0;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            float dx = p.x - (a.x + ex * t), dz = p.z - (a.z + ez * t), d2 = dx * dx + dz * dz;
            if (d2 >= r * r) continue;
            float d = sqrtf(d2);
            if (d < 1e-4f) { d = sqrtf(l2); if (d < 1e-4f) continue; dx = ez; dz = -ex; p.x += dx / d * r; p.z += dz / d * r; }
            else { p.x += dx / d * (r - d); p.z += dz / d * (r - d); }
        }
    }
}
