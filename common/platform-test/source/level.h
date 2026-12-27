// Уровень в формате XLV1. Готовит его конвертер на ПК, поэтому консоль ничего не разбирает.
#pragma once
#include <3ds.h>
#include <citro3d.h>
#include <string>
#include <vector>

struct V3 { float x, y, z; };
struct Vtx { float x, y, z; u8 r, g, b, a; float u, v; };          // 24 байта
struct Batch { s32 tex; u32 firstVtx, firstIdx, numIdx; V3 lo, hi; u32 flags; }; // индексы от firstVtx
enum { BATCH_ALPHA = 1 };
// Повторяет CGround оригинала: треугольники пола + вертикальные стены по рёбрам.
struct Wall { u16 a, b; float lo, hi; };
struct Ground { V3 lo, hi; std::vector<V3> v; std::vector<u16> tri; std::vector<Wall> walls; };
struct Part { u32 batch; V3 pivot; u32 kind; };                    // часть фигуры и точка вращения
struct Model { std::string name; std::vector<Part> parts; };
struct Item { u32 type; V3 pos; float yaw; u32 param; };
enum ItemType { IT_HERO = 1, IT_SQUAD = 2, IT_HELMET = 3, IT_POTION = 4, IT_CRATE = 5 };

struct Level {
    std::vector<C3D_Tex> tex;
    std::vector<Batch> batches;       // сначала мир (numWorld штук), дальше части моделей
    u32 numWorld = 0;
    std::vector<Ground> grounds;
    std::vector<Model> models;
    std::vector<Item> items;
    Vtx* vtx = nullptr; u16* idx = nullptr;
    u32 numVtx = 0, numIdx = 0;
    std::string error;

    bool load(const char* path);
    void unload();
    const Model* model(const char* name) const;
    // Самый высокий пол не выше maxY под точкой (x,z).
    bool floorAt(float x, float z, float maxY, float& outY) const;
    // Выталкивает круг радиуса r из стен.
    void pushOut(V3& p, float r, float height) const;
};
