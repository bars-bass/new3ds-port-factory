#include "game.h"
#include <cmath>

static float wrap(float a) { while (a > M_PI) a -= 2 * M_PI; while (a < -M_PI) a += 2 * M_PI; return a; }
static float dist2(const V3& a, const V3& b) { float x = a.x - b.x, z = a.z - b.z; return x * x + z * z; }
static void turn(float& yaw, float want, float k) { yaw = wrap(yaw + wrap(want - yaw) * (k > 1 ? 1 : k)); }

// Скорость ходьбы 6.79 ед/с измерена в оригинале (разбор мода aoxxl_coop). Прыжок, гравитация,
// урон и дальность удара пока подобраны на глаз и ждут сверки с игрой.
static const float WALK = 6.79f, GRAVITY = 26.f, JUMP = 10.5f, REACH = 2.4f, KILL_Y = -40.f;

bool Game::start(const char* path) {
    if (!level.load(path)) return false;
    romans.clear(); pickups.clear();
    leader = helmets = kills = 0; potion = time = camYaw = 0; camPitch = 0.38f; over = false;
    spawn[0] = {0, 0, 0}; spawn[1] = {1.5f, 0, 0};
    for (auto& it : level.items) {
        if (it.type == IT_HERO && it.param < 2) { spawn[it.param] = it.pos; if (!it.param) camYaw = it.yaw; }
        else if (it.type == IT_SQUAD) {
            u32 n = it.param * (mod(MOD_DOUBLE) ? 2 : 1);
            if (n > 64) n = 64;
            u32 side = (u32)ceilf(sqrtf((float)n));
            for (u32 i = 0; i < n; i++) {
                Roman r{}; r.pos = {it.pos.x + (i % side - (side - 1) * .5f) * 1.5f, it.pos.y, it.pos.z + (i / side - (side - 1) * .5f) * 1.5f};
                r.home = r.pos; r.yaw = it.yaw; r.hp = 2; r.alive = true; romans.push_back(r);
            }
        } else if (it.type == IT_HELMET || it.type == IT_POTION) pickups.push_back({it.pos, it.type, false});
    }
    for (int i = 0; i < 2; i++) { hero[i] = Hero{}; hero[i].pos = spawn[i]; hero[i].yaw = camYaw; hero[i].hp = maxHp(i); }
    camAt = hero[0].pos;
    return true;
}

void Game::moveBody(V3& p, float& vy, bool& grounded, float vx, float vz, float r, float h, float dt) {
    V3 old = p;
    p.x += vx * dt; p.z += vz * dt;
    level.pushOut(p, r, h);
    vy -= GRAVITY * dt; if (vy < -30) vy = -30;
    float ny = p.y + vy * dt, fy;
    float top = p.y + (grounded ? 0.6f : 0.25f);
    if (level.floorAt(p.x, p.z, top, fy)) {
        if (ny <= fy || (grounded && vy <= 0 && p.y - fy < 0.5f)) { ny = fy; vy = 0; grounded = true; }
        else grounded = false;
    } else {
        // Под ногами ничего нет: с земли за край мира не выпускаем.
        float back;
        if (grounded && level.floorAt(old.x, old.z, top, back)) { p.x = old.x; p.z = old.z; ny = back; vy = 0; }
        else grounded = false;
    }
    p.y = ny;
}

void Game::hit(Hero& h) {
    if (h.hurt > 0 || h.downed) return;
    h.hurt = 1.2f;
    // Как в игре, здоровье общее; мод «Отдельное здоровье» разделяет его.
    Hero& a = hero[0]; Hero& b = hero[1];
    if (mod(MOD_INDIVIDUAL) || mod(MOD_SECOND)) h.hp -= 1;
    else { a.hp -= a.hp > 0; b.hp = a.hp * maxHp(1) / maxHp(0); }
    if (h.hp <= 0) { h.hp = 0; h.downed = true; h.revive = 0; }
}

void Game::step(const Input& in, float dt) {
    if (over) { if (in.down & KEY_A) { for (int i = 0; i < 2; i++) { hero[i] = Hero{}; hero[i].pos = spawn[i]; hero[i].hp = maxHp(i); } over = false; } return; }
    time += dt;
    if (mod(MOD_POTION)) potion = 10; else if (potion > 0) potion -= dt;
    if ((in.down & KEY_X) && mod(MOD_SWITCH) && !hero[1 - leader].downed) leader = 1 - leader;

    Hero& me = hero[leader]; Hero& pal = hero[1 - leader];
    if (mod(MOD_FREECAM)) { camYaw = wrap(camYaw - in.cx * 2.6f * dt); camPitch += in.cy * 1.4f * dt; camPitch = fminf(1.1f, fmaxf(0.1f, camPitch)); }
    float mag = fminf(1.f, sqrtf(in.mx * in.mx + in.my * in.my));
    if (in.down & KEY_L) camYaw = me.yaw;

    // Герой игрока
    float vx = 0, vz = 0;
    if (!me.downed) {
        if (mag > 0.15f) {
            float want = wrap(camYaw + atan2f(-in.mx, in.my));
            turn(me.yaw, want, 12 * dt);
            float s = WALK * mag * (potion > 0 ? 1.35f : 1.f);
            vx = -sinf(want) * s; vz = -cosf(want) * s; me.walk += s * dt;
            if (!mod(MOD_FREECAM) || fabsf(in.cx) < 0.1f) turn(camYaw, want, 0.5f * dt * fabsf(in.mx));
        }
        if ((in.down & KEY_B) && me.grounded) { me.vy = JUMP; me.grounded = false; }
        if ((in.down & KEY_Y) && me.attack <= 0) {
            me.attack = 0.35f;
            float reach = leader ? REACH * 1.25f : REACH;
            for (auto& r : romans) {
                if (!r.alive || dist2(r.pos, me.pos) > reach * reach || fabsf(r.pos.y - me.pos.y) > 2) continue;
                if (fabsf(wrap(atan2f(me.pos.x - r.pos.x, me.pos.z - r.pos.z) - me.yaw)) > 1.3f) continue;
                r.hp -= (potion > 0 || leader) ? 2 : 1; r.stun = 0.6f; r.vy = 4;
                if (r.hp <= 0) { r.alive = false; kills++; pickups.push_back({r.pos, IT_HELMET, false}); }
            }
        }
    }
    moveBody(me.pos, me.vy, me.grounded, vx, vz, 0.45f, 1.7f, dt);

    // Напарник идёт следом, а с модом «Второй шанс» поднимает упавшего
    vx = vz = 0;
    // Место напарника сбоку от камеры, чтобы он не закрывал героя
    V3 goal = me.pos;
    if (!me.downed) { goal.x += cosf(camYaw) * 1.7f + sinf(camYaw) * 0.3f; goal.z += -sinf(camYaw) * 1.7f + cosf(camYaw) * 0.3f; }
    float d = sqrtf(dist2(goal, pal.pos)), stop = me.downed ? 1.2f : 0.7f;
    if (!pal.downed && d > stop) {
        float want = atan2f(pal.pos.x - goal.x, pal.pos.z - goal.z), s = fminf(WALK * 1.25f, (d - stop) * 5 + 1);
        turn(pal.yaw, want, 10 * dt); vx = -sinf(want) * s; vz = -cosf(want) * s; pal.walk += s * dt;
        if (d > 30 || pal.pos.y < me.pos.y - 8) { pal.pos = {me.pos.x, me.pos.y + 0.5f, me.pos.z}; pal.vy = 0; }
    }
    moveBody(pal.pos, pal.vy, pal.grounded, vx, vz, 0.45f, 1.7f, dt);

    for (int i = 0; i < 2; i++) {
        Hero& h = hero[i];
        if (h.attack > 0) h.attack -= dt;
        if (h.hurt > 0) h.hurt -= dt;
        if (h.pos.y < KILL_Y) { h.pos = spawn[i]; h.vy = 0; hit(h); }
        if (h.downed && mod(MOD_SECOND) && !hero[1 - i].downed && dist2(h.pos, hero[1 - i].pos) < 4) {
            h.revive += dt / 3;
            if (h.revive >= 1) { h.downed = false; h.hp = maxHp(i) * 0.5f; h.hurt = 2; }
        }
    }
    bool shared = !mod(MOD_INDIVIDUAL) && !mod(MOD_SECOND);
    if ((hero[0].downed && hero[1].downed) || (shared && (hero[0].downed || hero[1].downed))) over = true;
    else if (me.downed && mod(MOD_INDIVIDUAL) && !mod(MOD_SECOND)) leader = 1 - leader;

    // Римляне: замечают, догоняют, бьют
    for (size_t i = 0; i < romans.size(); i++) {
        Roman& r = romans[i];
        if (!r.alive) continue;
        if (r.cool > 0) r.cool -= dt;
        vx = vz = 0;
        if (r.stun > 0) r.stun -= dt;
        else {
            Hero* t = !me.downed ? &me : &pal;
            if (!pal.downed && dist2(r.pos, pal.pos) < dist2(r.pos, t->pos)) t = &pal;
            float dd = sqrtf(dist2(r.pos, t->pos));
            bool chase = dd < 14 && !t->downed;
            V3 goal = chase ? t->pos : r.home;
            float gd = sqrtf(dist2(r.pos, goal));
            if (gd > (chase ? 1.4f : 0.4f)) {
                float want = atan2f(r.pos.x - goal.x, r.pos.z - goal.z), s = chase ? 4.2f : 2.f;
                turn(r.yaw, want, 8 * dt); vx = -sinf(want) * s; vz = -cosf(want) * s; r.walk += s * dt;
            } else if (chase && r.cool <= 0 && fabsf(t->pos.y - r.pos.y) < 1.5f) { r.cool = 1.6f; hit(*t); }
        }
        for (size_t j = 0; j < romans.size(); j++) if (j != i && romans[j].alive) {   // не слипаться
            float q = dist2(r.pos, romans[j].pos);
            if (q < 1.f && q > 1e-4f) { q = sqrtf(q); vx += (r.pos.x - romans[j].pos.x) / q * 2; vz += (r.pos.z - romans[j].pos.z) / q * 2; }
        }
        bool gr = true;
        if (vx || vz || r.vy) moveBody(r.pos, r.vy, gr, vx, vz, 0.4f, 1.7f, dt);
        if (r.pos.y < KILL_Y) r.alive = false;
    }
    for (auto& p : pickups) if (!p.taken && dist2(p.pos, me.pos) < 1.7f && fabsf(p.pos.y - me.pos.y) < 2) {
        p.taken = true;
        if (p.type == IT_POTION) potion = 10; else helmets++;
    }

    // Камера не проходит под пол
    float k = fminf(1, 9 * dt);
    camAt.x += (me.pos.x - camAt.x) * k; camAt.y += (me.pos.y - camAt.y) * k; camAt.z += (me.pos.z - camAt.z) * k;
    float dst = 8.5f, fy;
    camPos = {camAt.x + sinf(camYaw) * cosf(camPitch) * dst, camAt.y + 1.4f + sinf(camPitch) * dst, camAt.z + cosf(camYaw) * cosf(camPitch) * dst};
    if (level.floorAt(camPos.x, camPos.z, camPos.y + 3, fy) && camPos.y < fy + 0.6f) camPos.y = fy + 0.6f;
}
