#ifdef __3DS__
#include "model.h"
#include "scene_shbin.h"
#include "env_shbin.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#define LZ4_STATIC_LINKING_ONLY // распаковка на месте: LZ4_DECOMPRESS_INPLACE_MARGIN
#include "lz4.h"
Stats g_stats;
LoadStats g_load;
// citro3d перед каждым вызовом перебирает всё своё состояние. Поэтому через него идёт только смена состояния, а матрицу,
// текстуру, место вершин и сам вызов пишем в список команд сами (порядок регистров – как в C3D_DrawElements и C3Di_SetTex).
extern "C" void C3Di_UpdateContext(void);
extern "C" u32 __ctru_linear_heap;
constexpr u32 kGpuBase = 0x18000000;
static shaderProgram_s g_prog, g_env_prog;
static DVLB_s *g_dvlb, *g_env_dvlb;
static int uProj, uView, uDir, uAmb, uDif, uFog, uSel, uHalf, uSpec, eProj, eView, eWorld, eFog, eRefl;
static bool g_dirty;               // состояние citro3d изменилось: перед вызовом его надо записать
static bool g_first;               // первый вызов кадра – через citro3d, чтобы он знал, что рисование было
static u32 g_units = 1, g_vert_at; // включённые блоки текстур; какие вершины подключены
static const Model::TexCmd* g_tex_cmd;
static Mat4 g_view;
static bool g_view_new;
static int g_view_reg;
bool g_brake;
static u32* room(u32 words) { // место в списке команд; нет места – не рисуем, но и не падаем
    if (gpuCmdBufOffset + words + 512 > gpuCmdBufSize) return nullptr;
    u32* p = gpuCmdBuf + gpuCmdBufOffset;
    gpuCmdBufOffset += words;
    return p;
}
static void put_matrix(u32* p, int reg, const Mat4& a) { // 16 слов: три строки, в строке порядок w z y x
    float f[12];
    for (int r = 0; r < 3; ++r) f[r * 4] = a.at(r, 3), f[r * 4 + 1] = a.at(r, 2), f[r * 4 + 2] = a.at(r, 1), f[r * 4 + 3] = a.at(r, 0);
    p[0] = 0x80000000u | u32(reg), p[1] = GPUCMD_HEADER(0, 0xF, GPUREG_VSH_FLOATUNIFORM_CONFIG);
    memcpy(p + 2, f, 4), p[3] = GPUCMD_HEADER(0, 0xF, GPUREG_VSH_FLOATUNIFORM_DATA) | 11u << 20, memcpy(p + 4, f + 1, 44), p[15] = 0;
}
static void emit(u32 vert_at, u32 idx_at, u32 count) {
    if (g_dirty) C3Di_UpdateContext(), g_dirty = false;
    u32* p = room(64);
    if (!p) return;
    u32* const start = p;
    if (g_view_new) put_matrix(p, g_view_reg, g_view), p += 16, g_view_new = false;
    if (g_tex_cmd) {
        memcpy(p, g_tex_cmd->w, 32), p += 8; // картинка и её вид
        const u32 cfg = 1u << 12 | g_units;
        *p++ = cfg | 1u << 16, *p++ = 0x000B0080, *p++ = 1u << 16, *p++ = 0x00040080; // включить блоки, сбросить кэш текстур
        g_tex_cmd = nullptr;
    }
    if (vert_at != g_vert_at) *p++ = vert_at, *p++ = GPUCMD_HEADER(0, 0xF, GPUREG_ATTRIBBUFFER0_OFFSET), g_vert_at = vert_at;
    if (g_first) { // те же данные, но вызов – через citro3d
        g_first = false, gpuCmdBufOffset -= 64 - u32(p - start);
        C3D_DrawElements(GPU_TRIANGLES, int(count), C3D_UNSIGNED_SHORT, reinterpret_cast<const void*>(idx_at + kGpuBase - osConvertVirtToPhys(reinterpret_cast<void*>(__ctru_linear_heap)) + __ctru_linear_heap));
        return;
    }
    static const u32 kDraw[] = {0x300, 0x0002025E, 1, 0x000F025F, 0, 0x000F0227, 0, 0x000F0228, 0, 0x000F022A, 0x100, 0x00020229, 0x100, 0x00020253,
                                0, 0x00010245, 1, 0x000F022F, 1, 0x00010245, 0, 0x00020229, 0, 0x00020253, 1, 0x000F0231, 0, 0x0008025E, 0, 0x0008025E};
    memcpy(p, kDraw, sizeof kDraw), p[4] = idx_at | 1u << 31, p[6] = count, p += sizeof kDraw / 4;
    gpuCmdBufOffset -= 64 - u32(p - start);
}
static void bind_verts() { // шаг и вид вершин задаём один раз, место меняем сами
    C3D_BufInfo* b = C3D_GetBufInfo();
    BufInfo_Init(b), BufInfo_Add(b, reinterpret_cast<void*>(__ctru_linear_heap), sizeof(G4Vert), 4, 0x3210);
    g_vert_at = ~0u, g_dirty = true;
}
static Camera g_cam;
static const G4Head* g_course;
static Vec3 g_plane_n[5];
static float g_plane_d[5];
struct Late { float key; const Model* m; const G4Mesh* mesh; const G4Prim* p; };
static std::vector<Late> g_late;
static std::vector<std::pair<uint32_t, const G4Mesh*>> g_queue;

// Файл целиком в линейную память. Сжатый (squeeze.py: "G4LZ", размер, размер сжатого, 0, один блок LZ4) читается в хвост того же
// буфера и распаковывается на месте: лишней памяти – доли процента.
uint8_t* load_file_linear(const std::string& path, const char* magic, u32& size) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return nullptr;
    setvbuf(f, nullptr, _IONBF, 0);
    const u64 t0 = svcGetSystemTick();
    u32 h[4], pack = 0;
    if (fread(h, sizeof h, 1, f) != 1) { fclose(f); return nullptr; }
    if (!memcmp(h, "G4LZ", 4)) size = h[1], pack = h[2];
    else fseek(f, 0, SEEK_END), size = u32(ftell(f)), fseek(f, sizeof h, SEEK_SET);
    if (size < sizeof h || size > 64u << 20 || pack > size) { fclose(f); return nullptr; }
    const u32 room = pack ? size + LZ4_DECOMPRESS_INPLACE_MARGIN(pack) : size;
    uint8_t* p = static_cast<uint8_t*>(linearMemAlign(room, 128));
    if (!p) { fclose(f); return nullptr; }
    uint8_t* to = pack ? p + room - pack : p + sizeof h;
    const u32 want = pack ? pack : size - sizeof h;
    if (!pack) memcpy(p, h, sizeof h);
    bool ok = fread(to, 1, want, f) == want;
    fclose(f);
    const u64 t1 = svcGetSystemTick();
    if (ok && pack) ok = LZ4_decompress_safe(reinterpret_cast<const char*>(to), reinterpret_cast<char*>(p), int(pack), int(size)) == int(size);
    g_load.read += t1 - t0, g_load.unpack += svcGetSystemTick() - t1, g_load.disk += want + sizeof h, g_load.memory += size;
    if (!ok || memcmp(p, magic, 4)) { linearFree(p); return nullptr; }
    return p;
}

Model::TexCmd make_tex_cmd(const G4Tex& s, const void* tex_data) {
    C3D_Tex x;
    memset(&x, 0, sizeof x);
    x.data = const_cast<void*>(tex_data), x.fmt = GPU_TEXCOLOR(s.fmt), x.width = s.w, x.height = s.h, x.maxLevel = s.mips;
    x.param = GPU_TEXTURE_MODE(GPU_TEX_2D) | (s.fmt == GPU_ETC1 ? GPU_TEXTURE_ETC1_PARAM : 0);
    C3D_TexSetFilter(&x, GPU_LINEAR, GPU_LINEAR);
    if (s.mips) C3D_TexSetFilterMipmap(&x, GPU_NEAREST), C3D_TexSetLodBias(&x, -0.35f);
    C3D_TexSetWrap(&x, s.clamp_u ? GPU_CLAMP_TO_EDGE : GPU_REPEAT, s.clamp_v ? GPU_CLAMP_TO_EDGE : GPU_REPEAT);
    return {{x.border, 0x800F0081u | 4u << 20, x.dim, x.param, x.lodParam, osConvertVirtToPhys(x.data) >> 3, u32(s.fmt), 0x000F008E, 0, 0}};
}
bool Model::load(const std::string& path) {
    unload();
    u32 size = 0;
    data = load_file_linear(path, "G4M2", size);
    if (!data) return false;
    h = reinterpret_cast<const G4Head*>(data);
    if (size < sizeof *h || h->size > size) { unload(); return false; }
    mesh = reinterpret_cast<const G4Mesh*>(data + h->off_mesh), prim = reinterpret_cast<const G4Prim*>(data + h->off_prim);
    idx = reinterpret_cast<const uint16_t*>(data + h->off_idx), vert = reinterpret_cast<const G4Vert*>(data + h->off_vert);
    const G4Tex* s = reinterpret_cast<const G4Tex*>(data + h->off_tex);
    vert_at = osConvertVirtToPhys(vert) - kGpuBase, idx_at = osConvertVirtToPhys(idx) - kGpuBase;
    tex.resize(h->ntex);
    for (uint32_t i = 0; i < h->ntex; ++i) tex[i] = make_tex_cmd(s[i], data + s[i].off);
    for (uint32_t i = 0; i < h->nmesh; ++i) {
        const int n = mesh[i].node;
        if (n < 0) continue;
        if (size_t(n) >= by_node.size()) by_node.resize(size_t(n) + 1);
        by_node[size_t(n)].push_back(uint16_t(i));
    }
    if (h->vis_size) vis = gt3r::course::Visibility::parse({data + h->off_vis, h->vis_size});
    GSPGPU_FlushDataCache(data, h->size);
    return true;
}
void Model::unload() { if (data) linearFree(data); data = nullptr, h = nullptr; tex.clear(), by_node.clear(), vis = {}; }

void gfx_init() {
    g_dvlb = DVLB_ParseFile(reinterpret_cast<u32*>(const_cast<unsigned char*>(scene_shbin)), scene_shbin_size);
    shaderProgramInit(&g_prog), shaderProgramSetVsh(&g_prog, &g_dvlb->DVLE[0]);
    auto u = [](const char* n) { return shaderInstanceGetUniformLocation(g_prog.vertexShader, n); };
    uProj = u("projection"), uView = u("modelView"), uDir = u("lightDir"), uAmb = u("lightAmb"), uDif = u("lightDif"), uFog = u("fogp"), uSel = u("sel"), uHalf = u("lightHalf"), uSpec = u("lightSpec");
    g_env_dvlb = DVLB_ParseFile(reinterpret_cast<u32*>(const_cast<unsigned char*>(env_shbin)), env_shbin_size);
    shaderProgramInit(&g_env_prog), shaderProgramSetVsh(&g_env_prog, &g_env_dvlb->DVLE[0]);
    auto e = [](const char* n) { return shaderInstanceGetUniformLocation(g_env_prog.vertexShader, n); };
    eProj = e("projection"), eView = e("modelView"), eWorld = e("world"), eFog = e("fogp"), eRefl = e("refl");
    g_late.reserve(1024), g_queue.reserve(1024);
}
void gfx_exit() { shaderProgramFree(&g_prog), DVLB_Free(g_dvlb), shaderProgramFree(&g_env_prog), DVLB_Free(g_env_dvlb); }

static void set_view(const Mat4& a) { g_view = a, g_view_new = true; }
static u32 g_fog_color;
static C3D_Mtx g_proj;
static int g_state = -1, g_tex = -2, g_aref = -1; // что уже включено
static const void* g_tex_of;
static void unlit() { C3D_FVUnifSet(GPU_VERTEX_SHADER, uDir, 0, 0, 0, 0), C3D_FVUnifSet(GPU_VERTEX_SHADER, uAmb, 1, 1, 1, 1), C3D_FVUnifSet(GPU_VERTEX_SHADER, uDif, 0, 0, 0, 0), C3D_FVUnifSet(GPU_VERTEX_SHADER, uHalf, 0, 0, 0, 0), C3D_FVUnifSet(GPU_VERTEX_SHADER, uSpec, 0, 0, 0, 0), g_dirty = true; }
void gfx_begin(C3D_RenderTarget* t, const Camera& c, const G4Head& course, bool) {
    g_cam = c, g_course = &course;
    C3D_FrameDrawOn(t);
    C3D_BindProgram(&g_prog);
    C3D_AttrInfo* a = C3D_GetAttrInfo();
    AttrInfo_Init(a), AttrInfo_AddLoader(a, 0, GPU_FLOAT, 3), AttrInfo_AddLoader(a, 1, GPU_FLOAT, 2), AttrInfo_AddLoader(a, 2, GPU_UNSIGNED_BYTE, 4), AttrInfo_AddLoader(a, 3, GPU_BYTE, 4);
    g_first = true, g_units = 1, g_tex_cmd = nullptr, g_view_reg = uView, g_view_new = false, bind_verts();
    C3D_Mtx& p = g_proj;
    Mtx_PerspTilt(&p, c.fovy, c.aspect, c.near_, c.far_, false);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &p);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, course.fog_a, 1 - course.fog_b, course.fog_b, 0);
    auto b = [](float v) { return u32(std::clamp(v, 0.0f, 1.0f) * 255); };
    g_fog_color = b(course.fog_rgb[0]) | b(course.fog_rgb[1]) << 8 | b(course.fog_rgb[2]) << 16 | 0xFF000000u;
    for (int i = 0; i < 6; ++i) C3D_TexEnvInit(C3D_GetTexEnv(i));
    g_state = -1, g_tex = -2, g_aref = -1, g_tex_of = nullptr;
    unlit();
    // Плоскости обзора в координатах трассы: четыре боковых и ближняя.
    const float ty = std::tan(c.fovy / 2), tx = ty * c.aspect;
    const Vec3 r{c.view.at(0, 0), c.view.at(0, 1), c.view.at(0, 2)}, u{c.view.at(1, 0), c.view.at(1, 1), c.view.at(1, 2)}, f{-c.view.at(2, 0), -c.view.at(2, 1), -c.view.at(2, 2)};
    const Vec3 n[5] = {f * tx + r, f * tx - r, f * ty + u, f * ty - u, f};
    for (int i = 0; i < 5; ++i) g_plane_n[i] = n[i], g_plane_d[i] = -gt3r::render::dot(n[i], c.eye);
    g_late.clear(), g_stats = {};
}
bool box_seen(const float lo[3], const float hi[3]) {
    for (int i = 0; i < 5; ++i) {
        const Vec3& n = g_plane_n[i];
        if (n.x * (n.x > 0 ? hi[0] : lo[0]) + n.y * (n.y > 0 ? hi[1] : lo[1]) + n.z * (n.z > 0 ? hi[2] : lo[2]) + g_plane_d[i] < 0) return false;
    }
    return true;
}
static bool seen(const G4Mesh& m) { return box_seen(m.lo, m.hi); }
static void set_state_raw(const G4Prim& p, const Model::TexCmd* texs, const void* owner, bool fog) {
    const int st = p.mode | (p.flags & (G4_ALPHATEST | G4_NODEPTH | G4_TWOSIDED | G4_OVERLAY)) << 2 | (p.tex < 0) << 8 | fog << 9;
    if (st != g_state) {
        g_state = st;
        const bool solid = p.mode == G4_OPAQUE;
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uSel, solid ? 0 : 1, solid ? 1 : 0, 0, 0);
        C3D_TexEnv* e = C3D_GetTexEnv(0);
        C3D_TexEnvInit(e);
        if (p.tex >= 0) {
            C3D_TexEnvSrc(e, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR), C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE), C3D_TexEnvFunc(e, C3D_Alpha, solid ? GPU_REPLACE : GPU_MODULATE);
        } else C3D_TexEnvSrc(e, C3D_Both, GPU_PRIMARY_COLOR), C3D_TexEnvFunc(e, C3D_Both, GPU_REPLACE);
        C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_2);
        e = C3D_GetTexEnv(1);
        C3D_TexEnvInit(e);
        if (solid && fog) {
            C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_PRIMARY_COLOR), C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
            C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE), C3D_TexEnvColor(e, g_fog_color);
        }
        if (p.mode == G4_ADD) C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ZERO, GPU_ONE);
        else if (p.mode == G4_MULTIPLY) C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ZERO, GPU_SRC_ALPHA, GPU_ZERO, GPU_ONE);
        else if (p.mode == G4_BLEND) C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ZERO, GPU_ONE);
        else C3D_ColorLogicOp(GPU_LOGICOP_COPY);
        C3D_DepthTest(true, GPU_GEQUAL, p.flags & G4_NODEPTH ? GPU_WRITE_COLOR : GPU_WRITE_ALL);
        C3D_CullFace(p.flags & G4_TWOSIDED ? GPU_CULL_NONE : GPU_CULL_BACK_CCW);
        C3D_DepthMap(true, -1.0f, p.flags & G4_OVERLAY ? 0.00002f : 0.0f);
        g_aref = -1, g_dirty = true;
    }
    const int ar = p.flags & G4_ALPHATEST ? p.aref : p.mode == G4_OPAQUE ? 0 : 1;
    if (ar != g_aref) g_aref = ar, C3D_AlphaTest(ar > 0, GPU_GEQUAL, ar), g_dirty = true;
    if (p.tex >= 0 && texs && (p.tex != g_tex || owner != g_tex_of)) g_tex = p.tex, g_tex_of = owner, g_tex_cmd = &texs[size_t(p.tex)];
}
static void set_state(const Model& m, const G4Prim& p, bool fog) { set_state_raw(p, m.tex.data(), &m, fog); }
void draw_anim_prim(const G4Prim& p, const Model::TexCmd* texs, const void* owner, u32 vert_at, u32 idx_at, const float org[3], const float* mv) {
    if (!mv) {
        Mat4 v = g_cam.view;
        const Vec3 d = Vec3{org[0], org[1], org[2]} - g_cam.eye;
        for (int r = 0; r < 3; ++r) v.at(r, 3) = v.at(r, 0) * d.x + v.at(r, 1) * d.y + v.at(r, 2) * d.z;
        set_view(v);
    } else {
        // mv – строковая матрица v' = v * mv (G4Vert в локальных координатах относительно org).
        Mat4 w = gt3r::render::scale({1, 1, 1});
        for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) w.at(r, c) = mv[c * 4 + r];
        const float tx = org[0] * mv[0] + org[1] * mv[4] + org[2] * mv[8] + mv[12] - g_cam.eye.x;
        const float ty = org[0] * mv[1] + org[1] * mv[5] + org[2] * mv[9] + mv[13] - g_cam.eye.y;
        const float tz = org[0] * mv[2] + org[1] * mv[6] + org[2] * mv[10] + mv[14] - g_cam.eye.z;
        w.at(0, 3) = tx, w.at(1, 3) = ty, w.at(2, 3) = tz;
        Mat4 turn = g_cam.view;
        for (int r = 0; r < 3; ++r) turn.at(r, 3) = 0;
        set_view(turn * w);
    }
    set_state_raw(p, texs, owner, true);
    emit(vert_at, idx_at, p.nidx);
    ++g_stats.draws, g_stats.tris += int(p.nidx / 3);
}
static void draw(const Model& m, const G4Mesh& mesh, const G4Prim& p, bool fog = true) {
    set_state(m, p, fog);
    emit(m.vert_at + mesh.vert * u32(sizeof(G4Vert)), m.idx_at + p.idx * 2, p.nidx);
    ++g_stats.draws, g_stats.tris += int(p.nidx / 3);
}
// Матрица узла трассы: сдвиг от камеры считается на процессоре, чтобы числа были малы.
static Mat4 node_view(const G4Mesh& m) {
    Mat4 v = g_cam.view;
    const Vec3 d = Vec3{m.org[0], m.org[1], m.org[2]} - g_cam.eye;
    for (int r = 0; r < 3; ++r) v.at(r, 3) = v.at(r, 0) * d.x + v.at(r, 1) * d.y + v.at(r, 2) * d.z;
    return v;
}
// Небо едет вместе с камерой и глубину не пишет. Дальний фон (горы, город) закрывает сам себя по глубине, поэтому пишет её, а потом она сбрасывается:
// всё остальное рисуется поверх, где бы ни стоял фон. Он уменьшен вдесятеро вместе с расстоянием – на экране то же, но дальняя плоскость его не режет.
void draw_background(const Model& m, bool follow) {
    if (!follow) C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, g_course->fog_a * 0.1f, 1 - g_course->fog_b, g_course->fog_b, 0), g_dirty = true; // дымка – как у всей трассы, но расстояние меньше вдесятеро
    for (uint32_t i = 0; i < m.h->nmesh; ++i) {
        const G4Mesh& s = m.mesh[i];
        Mat4 v = node_view(s);
        if (follow) for (int r = 0; r < 3; ++r) v.at(r, 3) = v.at(r, 0) * s.org[0] + v.at(r, 1) * s.org[1] + v.at(r, 2) * s.org[2];
        else for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) v.at(r, c) *= 0.1f;
        set_view(v);
        for (uint32_t k = 0; k < s.nprim; ++k) { G4Prim p = m.prim[s.prim + k]; if (follow) p.flags |= G4_NODEPTH | G4_TWOSIDED; draw(m, s, p, !follow); }
    }
    if (follow) return;
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, g_course->fog_a, 1 - g_course->fog_b, g_course->fog_b, 0), g_dirty = true;
    static G4Vert* quad;
    static u16* order;
    if (!quad) {
        quad = static_cast<G4Vert*>(linearAlloc(4 * sizeof(G4Vert))), order = static_cast<u16*>(linearAlloc(12));
        if (!quad || !order) return;
        memset(quad, 0, 4 * sizeof(G4Vert));
        const u16 o[6] = {0, 1, 2, 2, 1, 3};
        memcpy(order, o, sizeof o);
        for (int k = 0; k < 4; ++k) quad[k].pos[0] = k & 1 ? 8.0f : -8.0f, quad[k].pos[1] = k & 2 ? 8.0f : -8.0f, quad[k].pos[2] = -1;
        GSPGPU_FlushDataCache(quad, 4 * sizeof(G4Vert)), GSPGPU_FlushDataCache(order, 12);
    }
    set_view(gt3r::render::scale({1, 1, 1}));
    C3D_AlphaTest(false, GPU_ALWAYS, 0), C3D_CullFace(GPU_CULL_NONE), C3D_DepthTest(true, GPU_ALWAYS, GPU_WRITE_DEPTH), C3D_DepthMap(true, 0, 0), g_dirty = true;
    emit(osConvertVirtToPhys(quad) - kGpuBase, osConvertVirtToPhys(order) - kGpuBase, 6);
    g_state = -1, g_aref = -1;
}
void draw_course(const Model& m) {
    g_queue.clear();
    auto add = [&](const G4Mesh& s) {
        if (!seen(s)) return;
        const float x = (s.lo[0] + s.hi[0]) / 2 - g_cam.eye.x, z = (s.lo[2] + s.hi[2]) / 2 - g_cam.eye.z;
        g_queue.push_back({uint32_t(x * x + z * z), &s});
    };
    if (const std::vector<uint16_t>* list = m.vis.visible(g_cam.eye.x, g_cam.eye.y, g_cam.eye.z)) {
        for (uint16_t n : *list) if (n < m.by_node.size()) for (uint16_t i : m.by_node[n]) add(m.mesh[i]);
    } else for (uint32_t i = 0; i < m.h->nmesh; ++i) add(m.mesh[i]);
    std::sort(g_queue.begin(), g_queue.end()); // ближнее раньше: дальнее закрытое отсекается по глубине
    for (int cut = 0; cut < 2; ++cut) for (auto& [d, s] : g_queue) { // сплошное, потом с вырезами: реже меняется состояние
        bool set = false;
        for (uint32_t k = 0; k < s->nprim; ++k) {
            const G4Prim& p = m.prim[s->prim + k];
            if (p.mode != G4_OPAQUE) { if (!cut) g_late.push_back({float(d), &m, s, &p}); continue; }
            if (((p.flags & G4_ALPHATEST) != 0) != cut) continue;
            if (!set) set_view(node_view(*s)), set = true;
            draw(m, *s, p);
        }
        g_stats.meshes += !cut;
    }
}
void draw_shadow(const Model& m, const Mat4& body, float drop, float alpha) {
    if (m.by_node.size() <= kPartShadow || m.by_node[kPartShadow].empty()) return;
    Mat4 at = body * gt3r::render::translate({0, drop, 0}) * gt3r::render::scale({1, 0, 1});
    at.at(0, 3) -= g_cam.eye.x, at.at(1, 3) -= g_cam.eye.y, at.at(2, 3) -= g_cam.eye.z;
    Mat4 turn = g_cam.view;
    for (int r = 0; r < 3; ++r) turn.at(r, 3) = 0;
    set_view(turn * at);
    C3D_TexEnv* e = C3D_GetTexEnv(0);
    C3D_TexEnvInit(e), C3D_TexEnvSrc(e, C3D_Both, GPU_CONSTANT), C3D_TexEnvColor(e, u32(alpha * 255) << 24);
    C3D_TexEnvInit(C3D_GetTexEnv(1));
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ZERO, GPU_ONE);
    C3D_AlphaTest(false, GPU_ALWAYS, 0), C3D_CullFace(GPU_CULL_NONE), C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_COLOR), C3D_DepthMap(true, -1.0f, 0.00004f);
    // Каждая точка темнеет один раз, сколько бы частей кузова над ней ни было.
    C3D_StencilTest(true, GPU_EQUAL, 0, 0xFF, 0xFF), C3D_StencilOp(GPU_STENCIL_KEEP, GPU_STENCIL_KEEP, GPU_STENCIL_INCR), g_dirty = true;
    for (uint16_t i : m.by_node[kPartShadow]) for (uint32_t k = 0; k < m.mesh[i].nprim; ++k) {
        const G4Prim& p = m.prim[m.mesh[i].prim + k];
        emit(m.vert_at + m.mesh[i].vert * u32(sizeof(G4Vert)), m.idx_at + p.idx * 2, p.nidx);
        ++g_stats.draws;
    }
    C3D_StencilTest(false, GPU_ALWAYS, 0, 0xFF, 0), g_dirty = true;
    g_state = -1, g_aref = -1;
}
void gfx_end() {
    for (int i = 0; i < 6; ++i) C3D_TexEnvInit(C3D_GetTexEnv(i));
    C3D_AlphaTest(false, GPU_ALWAYS, 0), C3D_StencilTest(false, GPU_ALWAYS, 0, 0xFF, 0), C3D_DepthMap(true, -1.0f, 0), C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}
void draw_late() {
    std::stable_sort(g_late.begin(), g_late.end(), [](const Late& a, const Late& b) { return a.key > b.key; });
    const G4Mesh* last = nullptr;
    for (const Late& l : g_late) { if (l.mesh != last) set_view(node_view(*l.mesh)), last = l.mesh; draw(*l.m, *l.mesh, *l.p); }
}
void draw_part(const Model& m, int node, const Mat4& place, const Light& light, bool late) {
    if (size_t(node) >= m.by_node.size()) return;
    Mat4 at = place;
    for (int r = 0; r < 3; ++r) at.at(r, 3) -= r == 0 ? g_cam.eye.x : r == 1 ? g_cam.eye.y : g_cam.eye.z;
    Mat4 turn = g_cam.view;
    for (int r = 0; r < 3; ++r) turn.at(r, 3) = 0;
    set_view(turn * at);
    int lit = -1;
    for (uint16_t i : m.by_node[size_t(node)]) for (uint32_t k = 0; k < m.mesh[i].nprim; ++k) {
        const G4Prim& p = m.prim[m.mesh[i].prim + k];
        if ((p.mode != G4_OPAQUE) != late || (p.flags & G4_ENV)) continue;
        if (const int l = (p.flags & G4_LIT) == 0 ? 0 : (p.flags & G4_LAMP) && g_brake ? 2 : 1; l != lit) {
            lit = l;
            if (l) {
                const Vec3& d = light.dir;
                C3D_FVUnifSet(GPU_VERTEX_SHADER, uDir, turn.at(0, 0) * d.x + turn.at(0, 1) * d.y + turn.at(0, 2) * d.z, turn.at(1, 0) * d.x + turn.at(1, 1) * d.y + turn.at(1, 2) * d.z, turn.at(2, 0) * d.x + turn.at(2, 1) * d.y + turn.at(2, 2) * d.z, 0);
                C3D_FVUnifSet(GPU_VERTEX_SHADER, uAmb, light.amb[0], light.amb[1], light.amb[2], 1), C3D_FVUnifSet(GPU_VERTEX_SHADER, uDif, light.dif[0], light.dif[1], light.dif[2], 0);
                // Блик: середина между светом и осью взгляда. Половина – потому что 0,5 в цвете точки значит «как есть».
                const Vec3 v{turn.at(0, 0) * d.x + turn.at(0, 1) * d.y + turn.at(0, 2) * d.z, turn.at(1, 0) * d.x + turn.at(1, 1) * d.y + turn.at(1, 2) * d.z, turn.at(2, 0) * d.x + turn.at(2, 1) * d.y + turn.at(2, 2) * d.z};
                const Vec3 half = gt3r::render::normalize(v + Vec3{0, 0, 1});
                C3D_FVUnifSet(GPU_VERTEX_SHADER, uHalf, half.x, half.y, half.z, 0), C3D_FVUnifSet(GPU_VERTEX_SHADER, uSpec, light.spec[0], light.spec[1], light.spec[2], 0), g_dirty = true;
                if (l == 2) C3D_FVUnifSet(GPU_VERTEX_SHADER, uAmb, 2.0f, 2.0f, 2.0f, 1);
            } else unlit();
        }
        draw(m, m.mesh[i], p);
    }
    if (lit > 0) unlit();
}
void draw_dynamic(const G4Vert* v, u32 count, const u16* idx, const Vec3& origin, C3D_Tex* tex, int mode) {
    if (!count) return;
    Mat4 at = g_cam.view;
    const Vec3 d = origin - g_cam.eye;
    for (int r = 0; r < 3; ++r) at.at(r, 3) = at.at(r, 0) * d.x + at.at(r, 1) * d.y + at.at(r, 2) * d.z;
    set_view(at);
    G4Prim p{};
    p.tex = -1, p.mode = uint8_t(mode), p.flags = G4_NODEPTH | G4_TWOSIDED | G4_OVERLAY;
    static const Model none;
    set_state(none, p, true);
    if (tex) { // у картинки только прозрачность, цвет – от точек
        C3D_TexEnv* e = C3D_GetTexEnv(0);
        C3D_TexEnvInit(e), C3D_TexEnvSrc(e, C3D_RGB, GPU_PRIMARY_COLOR), C3D_TexEnvFunc(e, C3D_RGB, GPU_REPLACE), C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, GPU_PRIMARY_COLOR), C3D_TexEnvFunc(e, C3D_Alpha, GPU_MODULATE);
        static Model::TexCmd c;
        c = {{tex->border, 0x800F0081u | 4u << 20, tex->dim, tex->param, tex->lodParam, osConvertVirtToPhys(tex->data) >> 3, u32(tex->fmt), 0x000F008E, 0, 0}};
        g_tex_cmd = &c, g_tex = -2, g_dirty = true;
    }
    emit(osConvertVirtToPhys(v) - kGpuBase, osConvertVirtToPhys(idx) - kGpuBase, count);
    g_state = -1, g_aref = -1;
    ++g_stats.draws, g_stats.tris += int(count / 3);
}

bool Env::load(const std::string& path) {
    unload();
    u32 size = 0;
    pics = load_file_linear(path, "G4E2", size);
    if (!pics) return false;
    h = reinterpret_cast<const G4Env*>(pics);
    if (size < sizeof *h || !h->count || h->count > 256 || size < sizeof *h + h->count * u32(kEnvBytes)) { unload(); return false; }
    auto make = [](C3D_Tex& x, void* data, int w, int hgt, GPU_TEXCOLOR fmt) {
        memset(&x, 0, sizeof x);
        x.data = data, x.fmt = fmt, x.width = u16(w), x.height = u16(hgt), x.size = u32(w * hgt / 2), x.param = GPU_TEXTURE_MODE(GPU_TEX_2D) | (fmt == GPU_ETC1 ? GPU_TEXTURE_ETC1_PARAM : 0);
        C3D_TexSetFilter(&x, GPU_LINEAR, GPU_LINEAR), C3D_TexSetWrap(&x, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    };
    tex.resize(h->count);
    for (u32 i = 0; i < h->count; ++i) make(tex[i], pics + sizeof(G4Env) + i * kEnvBytes, kEnvSize, kEnvSize, GPU_ETC1);
    make(smoke, pics + offsetof(G4Env, smoke), 128, 64, GPU_A4);
    float k[2]; // Env0 +0x30 – C1, +0x34 – C0
    memcpy(k, h->env0 + 0x30, 8);
    c1 = std::isfinite(k[0]) ? std::clamp(k[0], 0.0f, 1.0f) : 0.8f, c0 = std::isfinite(k[1]) && k[1] > 0 ? std::min(k[1], 2.0f) : 1;
    GSPGPU_FlushDataCache(pics, size);
    return true;
}
void Env::unload() { if (pics) linearFree(pics); pics = nullptr, h = nullptr, tex.clear(); }

static float g_env_mix = -1;
static const C3D_Tex* g_env_of;
bool Env::studio() {
    unload();
    pics = static_cast<u8*>(linearMemAlign(kEnvSize * kEnvSize * 2, 128));
    if (!pics) return false;
    u16* o = reinterpret_cast<u16*>(pics);
    for (int y = 0; y < kEnvSize; ++y) for (int x = 0; x < kEnvSize; ++x) {
        const float a = (float(x) + 0.5f) / kEnvSize * 2 - 1, b = (float(y) + 0.5f) / kEnvSize * 2 - 1, q = std::min(a * a + b * b, 1.0f), up = 1 - 2 * q, k = 2 * std::sqrt(1 - q);
        const float dx = a * k, dz = b * k; // направление по точке снимка
        float s = up > 0 ? 0.10f + 0.10f * up : 0.10f + 0.10f * up;
        if (up > 0.15f) { const float px = dx / up, pz = dz / up, e = std::max(std::fabs(std::fabs(px) - 0.95f) / 0.45f, std::fabs(pz) / 2.2f); s += std::clamp((1.15f - e) * 4, 0.0f, 1.0f) * 0.8f; } // две длинные лампы над машиной
        s += std::max(0.0f, 1 - std::fabs(up) * 6) * 0.12f; // светлая полоса у горизонта
        const int v = int(std::min(s, 1.0f) * 31);
        int m = 0;
        for (int i = 0; i < 3; ++i) m |= (x >> i & 1) << (2 * i) | ((kEnvSize - 1 - y) >> i & 1) << (2 * i + 1);
        o[((kEnvSize - 1 - y) / 8 * (kEnvSize / 8) + x / 8) * 64 + m] = u16(v << 11 | (v * 2) << 5 | std::min(31, v + 1));
    }
    GSPGPU_FlushDataCache(pics, kEnvSize * kEnvSize * 2);
    static const G4Env one = [] { G4Env t{}; t.count = 1, t.length = 1; return t; }();
    h = &one, tex.resize(1), c0 = 1.3f, c1 = 1.1f / 1.3f;
    C3D_Tex& t = tex[0];
    memset(&t, 0, sizeof t);
    t.data = pics, t.fmt = GPU_RGB565, t.width = t.height = kEnvSize, t.size = kEnvSize * kEnvSize * 2, t.param = GPU_TEXTURE_MODE(GPU_TEX_2D);
    C3D_TexSetFilter(&t, GPU_LINEAR, GPU_LINEAR), C3D_TexSetWrap(&t, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    return true;
}
void env_begin(const Env& e) {
    C3D_BindProgram(&g_env_prog);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, eProj, &g_proj);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, eFog, g_course->fog_a, 1 - g_course->fog_b, g_course->fog_b, 0);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, eRefl, e.c0, e.c0 * e.c1, 0, 0);
    C3D_TexEnvInit(C3D_GetTexEnv(1));
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ZERO, GPU_ONE);
    C3D_AlphaTest(true, GPU_GREATER, 4), C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_COLOR), C3D_DepthMap(true, -1.0f, 0.00002f);
    g_view_reg = eView, g_units = 7, g_tex = -2, g_env_mix = -1, g_env_of = nullptr, g_state = -1, g_aref = -1, g_dirty = true;
}
void env_place(const Env& e, float v) {
    const float n = float(e.tex.size()), at = v / std::max(e.h->length, 1.0f) * n, base = std::floor(at);
    const int a = ((int(base) % int(n)) + int(n)) % int(n), b = (a + 1) % int(n);
    const float mix = std::round((at - base) * 32) / 32;
    if (&e.tex[size_t(a)] == g_env_of && mix == g_env_mix) return;
    g_env_of = &e.tex[size_t(a)], g_env_mix = mix;
    C3D_TexBind(1, const_cast<C3D_Tex*>(&e.tex[size_t(a)])), C3D_TexBind(2, const_cast<C3D_Tex*>(&e.tex[size_t(b)]));
    C3D_TexEnv* t = C3D_GetTexEnv(0);
    C3D_TexEnvInit(t), C3D_TexEnvColor(t, u32(mix * 255) << 24);
    C3D_TexEnvSrc(t, C3D_RGB, GPU_TEXTURE2, GPU_TEXTURE1, GPU_CONSTANT), C3D_TexEnvOpRgb(t, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA), C3D_TexEnvFunc(t, C3D_RGB, GPU_INTERPOLATE);
    C3D_TexEnvSrc(t, C3D_Alpha, GPU_TEXTURE0, GPU_PRIMARY_COLOR), C3D_TexEnvFunc(t, C3D_Alpha, GPU_MODULATE);
    g_tex = -2, g_dirty = true; // citro3d перепишет включённые блоки: первую текстуру подключить снова
}
void env_part(const Model& m, int node, const Mat4& place) {
    if (size_t(node) >= m.by_node.size()) return;
    Mat4 at = place;
    at.at(0, 3) -= g_cam.eye.x, at.at(1, 3) -= g_cam.eye.y, at.at(2, 3) -= g_cam.eye.z;
    Mat4 turn = g_cam.view;
    for (int r = 0; r < 3; ++r) turn.at(r, 3) = 0;
    bool set = false;
    for (uint16_t i : m.by_node[size_t(node)]) for (uint32_t k = 0; k < m.mesh[i].nprim; ++k) {
        const G4Prim& p = m.prim[m.mesh[i].prim + k];
        if (!(p.flags & G4_ENV)) continue;
        if (!set) {
            if (g_dirty) C3Di_UpdateContext(), g_dirty = false;
            if (u32* w = room(16)) put_matrix(w, eWorld, at);
            set_view(turn * at), set = true;
        }
        const int two = (p.flags & G4_TWOSIDED) != 0;
        if (g_state != two) g_state = two, C3D_CullFace(two ? GPU_CULL_NONE : GPU_CULL_BACK_CCW), g_dirty = true;
        if (p.tex != g_tex || &m != g_tex_of) g_tex = p.tex, g_tex_of = &m, g_tex_cmd = &m.tex[size_t(p.tex)];
        emit(m.vert_at + m.mesh[i].vert * u32(sizeof(G4Vert)), m.idx_at + p.idx * 2, p.nidx);
        ++g_stats.draws, g_stats.tris += int(p.nidx / 3);
    }
}
void env_end() { C3D_BindProgram(&g_prog), g_view_reg = uView, g_units = 1, g_tex = -2, g_state = -1, g_aref = -1, g_dirty = true; }
#endif
