#pragma once
// Модель для 3DS: конвертер на ПК (convert.cpp) пишет файл, консоль читает его одним куском и ничего не пересчитывает.
// Порядок в файле: G4Head, G4Tex[], G4Mesh[], G4Prim[], списки видимости (Vls0), вершины, индексы u16, текстуры.
#include <cstdint>
struct G4Head {
    char magic[4];                                   // "G4M2"
    uint32_t ntex, nmesh, nprim, nvert, nidx, vis_size;
    uint32_t off_tex, off_mesh, off_prim, off_vis, off_vert, off_idx, off_data, size;
    float fog_rgb[3], fog_a, fog_b, far_clip;        // туман: видимость = b + (1 - b) min(1, a / z)
    float light_dir[3], ambient[3], diffuse[3], specular[3]; // свет машин (Env0)
    float shadow_rgb[3], shadow_alpha;
    // Машина: размеры для расстановки колёс (race::CarSpec) и места камер.
    float wheelbase, half_track[2], ride_height[2], tire_width[2], tire_radius[2], rim_radius[2], tire_top[2], red_line, rev_limit;
    float lo[3], hi[3];
    float map[96][2]; uint32_t nmap; float length;                                             // трасса сверху (x, z) для карты; длина круга
    uint32_t nmount; struct Mount { float pos[3], pitch, yaw, roll, zoom; uint32_t flags; } mount[32];
};
struct G4Tex { uint16_t w, h; uint8_t fmt, mips, clamp_u, clamp_v; uint32_t off, bytes; };  // fmt: 11 A4, 12 ETC1, 13 ETC1A4 (GPU_TEXCOLOR); mips – номер последней
struct G4Mesh { int32_t node; uint32_t prim, nprim, vert, nvert; float org[3], lo[3], hi[3]; }; // вершины – от org, коробка – в координатах трассы      // node: узел трассы или часть машины (kPart*), уровень << 8
enum : uint8_t { G4_OPAQUE, G4_BLEND, G4_ADD, G4_MULTIPLY };
enum : uint8_t { G4_ALPHATEST = 1, G4_NODEPTH = 2, G4_TWOSIDED = 4, G4_OVERLAY = 8, G4_LIT = 16, G4_ENV = 32, G4_GLASS = 64, G4_LAMP = 128 }; // ENV – отражение поверх кузова (tex – сила, A4), LAMP – стоп-сигнал
struct G4Prim { uint32_t idx, nidx; int16_t tex; uint8_t mode, flags, aref, pad[3]; };
// Машина под светом: rgb – доля окружающего света (128 = 1), n[3] – доля рассеянного от него (64 = 1), у непрозрачного a – сила блика (127 = 1).
struct G4Vert { float pos[3], uv[2]; uint8_t rgba[4]; int8_t n[4]; };                       // 28 байт
// <трасса>.env: снимки окружения вдоль трассы для отражений. Направление (x, y, z) -> uv = 0,5 + 0,5 (x, z) / sqrt(2 (1 + y)).
struct G4Env { char magic[4]; uint32_t count; float length; uint32_t pad[29]; uint8_t env0[0x1000]; uint8_t smoke[4096]; }; // "G4E2"; env0 – блок света трассы как на диске, smoke – четыре клуба 32x64 A4; дальше count картинок kEnvSize x kEnvSize ETC1
constexpr int kEnvSize = 64, kEnvBytes = kEnvSize * kEnvSize / 2;
enum { kPartBody = 0, kPartWheel = 1, kPartShadow = 5 };                                     // колёса 1..4: ПЛ, ПП, ЗЛ, ЗП
