#pragma once
// Модель g4m на консоли: файл лежит в linear как есть, видеочип читает прямо из него.
#include "../g4m.h"
#include "formats/course/visibility.h"
#include "render/math3d.h"
#include <3ds.h>
#include <citro3d.h>
#include <string>
#include <vector>
using gt3r::render::Mat4;
using gt3r::render::Vec3;
struct Model {
    uint8_t* data = nullptr;
    const G4Head* h = nullptr;
    const G4Mesh* mesh = nullptr;
    const G4Prim* prim = nullptr;
    const uint16_t* idx = nullptr;
    const G4Vert* vert = nullptr;
    struct TexCmd { u32 w[10]; }; // готовые команды: включить картинку в первый блок текстур
    std::vector<TexCmd> tex;
    u32 vert_at = 0, idx_at = 0;  // место вершин и индексов от начала памяти видеочипа
    gt3r::course::Visibility vis;
    std::vector<std::vector<uint16_t>> by_node; // узел -> его сетки
    bool load(const std::string& path);
    void unload();
    ~Model() { unload(); }
};
struct Light { Vec3 dir; float amb[3], dif[3], spec[3] = {0, 0, 0}; };
struct Stats { int draws, tris, meshes; };
extern Stats g_stats;
struct LoadStats { u64 read = 0, unpack = 0; u32 disk = 0, memory = 0; }; // загрузка моделей: тики чтения и распаковки, байты
extern LoadStats g_load;
void gfx_init();
void gfx_exit();
struct Camera { Mat4 view; Vec3 eye; float fovy, aspect, near_, far_; };
void gfx_begin(C3D_RenderTarget* t, const Camera& c, const G4Head& course, bool tilt = true); // цель, матрицы, туман
void draw_background(const Model& m, bool follow_eye);
void draw_course(const Model& m);          // видимые узлы: сначала непрозрачное, прозрачное – в draw_late
void draw_part(const Model& m, int node, const Mat4& place, const Light& light, bool late); // часть машины
void draw_shadow(const Model& m, const Mat4& body, float drop, float alpha); // пятно под машиной на высоте drop от днища
void gfx_end();                            // вернуть состояния перед citro2d
void draw_late();                          // прозрачное трассы
void draw_dynamic(const G4Vert* v, u32 count, const u16* idx, const Vec3& origin, C3D_Tex* tex, int mode); // дым и следы: четырёхугольники от точки origin; текстура A4 или без неё
uint8_t* load_file_linear(const std::string& path, const char* magic, u32& size);
Model::TexCmd make_tex_cmd(const G4Tex& s, const void* tex_data);
bool box_seen(const float lo[3], const float hi[3]);
void draw_anim_prim(const G4Prim& p, const Model::TexCmd* texs, const void* owner, u32 vert_at, u32 idx_at, const float org[3], const float* move_row);
// Отражения: снимки окружения вдоль трассы; рисуются поверх уже нарисованных машин.
struct Env {
    u8* pics = nullptr;
    const G4Env* h = nullptr;
    std::vector<C3D_Tex> tex;
    C3D_Tex smoke;
    bool load(const std::string& path);
    bool studio();                         // зал меню: мягкие лампы сверху, тёмный пол
    float c0 = 1, c1 = 0.8f;               // сила отражения: c0 (1 + c1 min(V.N, 0))
    void unload();
    ~Env() { unload(); }
};
void env_begin(const Env& e);
void env_place(const Env& e, float v);     // место на трассе в метрах: два соседних снимка и доля между ними
void env_part(const Model& m, int node, const Mat4& place);
void env_end();
extern bool g_brake;                       // стоп-сигналы следующих частей горят
