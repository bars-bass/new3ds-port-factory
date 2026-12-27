#pragma once
#include "level.h"
#include "mods.h"

struct Input { float mx, my, cx, cy; u32 down, held; };           // mx,my — ход; cx,cy — камера
struct Hero { V3 pos; float yaw, vy, hp, attack, hurt, walk; bool grounded, downed; float revive; };
struct Roman { V3 pos, home; float yaw, vy, hp, cool, stun, walk; bool alive; };
struct Pickup { V3 pos; u32 type; bool taken; };

struct Game {
    Level level;
    Hero hero[2];          // 0 — Астерикс, 1 — Обеликс
    int leader = 0;
    std::vector<Roman> romans;
    std::vector<Pickup> pickups;
    int helmets = 0, kills = 0;
    float potion = 0, camYaw = 0, camPitch = 0.38f, time = 0;
    V3 camPos{}, camAt{};
    bool over = false;

    bool start(const char* path);
    void step(const Input& in, float dt);
    float maxHp(int h) const { return h ? 6.f : 4.f; }
private:
    void moveBody(V3& p, float& vy, bool& grounded, float vx, float vz, float r, float h, float dt);
    void hit(Hero& h);
    V3 spawn[2];
};
