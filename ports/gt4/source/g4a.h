#pragma once
// Компактные анимированные модели трассы для New 3DS (<трасса>_anim.g4a, G4A2, сжимается squeeze.py через LZ4).
// Позиции хранятся в int16 (6 байт/вершина), UV+цвет и индексы дедуплицируются между ключевыми позами.
#include "g4m.h"
#include <cstdint>

struct G4AHead {
    char magic[4]; // "G4A2"
    uint32_t size; // полный размер без сжатия
    uint32_t ntex, nmodel, nkey, nmove, nprim, nattr, npos, nidx;
    uint32_t off_tex, off_model, off_key, off_move, off_prim, off_attr, off_pos, off_idx, off_data;
    // Скрипт MDLS: регистры, две переменные хоста (time, deltaT), точки входа моделей, байткод.
    uint32_t scr_reg_cells, scr_sec_cells, scr_nmod, scr_code_bytes;
    int32_t time_cell, step_cell;
    uint32_t off_scr_mod, off_scr_code; // scr_mod: G4AScrEntry[scr_nmod]
};

struct G4AScrEntry { int32_t setup, tick, draw; };
struct G4AMove { uint8_t op, pad[3]; int32_t cell; };
struct G4AAttr { float u, v; uint8_t rgba[4]; };   // 12 байт: общие между позами
struct G4APos { int16_t x, y, z; };                // 6 байт: локальная позиция = pos * scale

struct G4AModel {
    uint32_t node; // узел трассы (совпадает со списком видимости Vls0)
    int32_t switch_cell, weight_cell, switch2_cell, cases2;
    uint32_t key_first, key_count;
    uint32_t move_first, move_count;
    float pivot[16], pivot_inv[16];
    uint8_t alpha_anim, pad[3];
};

struct G4AKey {
    uint32_t prim_first, prim_count;
    uint32_t attr_first, attr_second; // attr_second == attr_first если цвет не анимируется
    uint32_t pos_first, pos_second, nvert; // pos_second == pos_first если поза статична
    float org[3], scale, lo[3], hi[3];
};
