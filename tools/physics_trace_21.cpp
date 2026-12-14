// Physics parity trace (Demo 2.1 audit): runs Revival's real Player through the jump scenarios that
// docs/data/phys_reference_21.json predicts from the Demo 2.1 formulas, and prints one JSON line per scenario.
// Read by tools/physics_parity_21.py. Not part of the game build: compile it against an existing build's libs, e.g.
//   g++ -std=gnu++20 -O2 -I. tools/physics_trace_21.cpp build/libmvr_game.a build/libmvr_engine.a <SDL libs> -o trace.exe
#include "game/player/Player.h"
#include "game/physics/Physics.h"
#include <cstdio>
#include <algorithm>
#include <cmath>

using namespace mvr;

static TileCollision floorAt(int, int ty) { return ty >= 20 ? TileCollision::Solid : TileCollision::None; }

static void run(const char* name, const char* character, float initVx, int holdFrames) {
    Player p;
    p.setProperties(PhysicalProperties::forCharacter(character));
    p.spawn(100, 320);
    PlayerInput in;
    for (int i = 0; i < 3; ++i) p.tick(in, floorAt, 0.33f);  // settle on the floor
    in.right = initVx > 0;
    in.run = initVx > 1.5f;
    p.slide(initVx);
    const float x0 = p.x(), y0 = p.y();
    float apex = 0; int apexTick = 0, air = 0;
    std::printf("{\"name\":\"%s\",\"frames\":[", name);
    for (int t = 1; t <= 400; ++t) {
        in.jump = t <= std::max(1, holdFrames);
        p.tick(in, floorAt, 0.33f);
        const float h = y0 - p.y();
        std::printf("%s[%.4f,%.4f,%.4f]", t > 1 ? "," : "", p.x() - x0, -h, p.vy());
        if (h > apex) { apex = h; apexTick = t; }
        if (t > 2 && p.onGround()) { air = t - 1; break; }  // ticks in the air, landing tick not counted (as the predictions)
    }
    std::printf("],\"apex_height_px\":%.4f,\"apex_tick\":%d,\"airtime_ticks\":%d,\"horizontal_distance_px\":%.4f}\n",
                apex, apexTick, air, p.x() - x0);
}

// Per PhysicsMode (Classic / SMB3 / SMW): effective first-tick values the 2.1 formulas give exactly.
static Player modePlayer(int mode, bool water) {
    Player p;
    p.setPhysicsMode(static_cast<Player::PhysicsMode>(mode));
    if (water) p.setWater([](float, float) { return true; });
    p.spawn(100, 320);
    PlayerInput none;
    for (int i = 0; i < 3; ++i) p.tick(none, floorAt, 0.33f);
    return p;
}

static void modes() {
    const char* names[3] = {"Classic", "SMB3", "SMW"};
    for (int m = 0; m < 3; ++m) {
        PlayerInput in;
        // 1. ground decel: walking right at 1.0, let go
        Player a = modePlayer(m, false);
        in = {}; in.right = true; a.tick(in, floorAt, 0.33f); a.slide(1.0f);
        in = {}; a.tick(in, floorAt, 0.33f);
        const float decel = 1.0f - a.vx();
        // 2. skid: running right at 3.125, hold left; skid push = delta on the 3rd tick
        Player b = modePlayer(m, false);
        in = {}; in.right = true; in.run = true; b.tick(in, floorAt, 0.33f); b.slide(3.125f);
        in = {}; in.left = true; in.run = true;
        b.tick(in, floorAt, 0.33f); b.tick(in, floorAt, 0.33f);
        const float before = b.vx(); b.tick(in, floorAt, 0.33f);
        const float skid = b.vx() - before;
        // 3. air max (no run): jump from standing, hold right + jump
        Player c = modePlayer(m, false);
        in = {}; in.right = true; in.jump = true;
        float airMax = 0;
        for (int t = 0; t < 50; ++t) { c.tick(in, floorAt, 0.33f); if (!c.onGround()) airMax = std::max(airMax, c.vx()); }
        // 4. air reverse: jump moving right at 1.0, press left on tick 5; delta that tick
        Player d = modePlayer(m, false);
        in = {}; in.right = true; in.jump = true; d.slide(1.0f);
        for (int t = 0; t < 4; ++t) d.tick(in, floorAt, 0.33f);
        const float vBack = d.vx();
        in = {}; in.left = true; in.jump = true; d.tick(in, floorAt, 0.33f);
        const float back = d.vx() - vBack;
        // 5. water walk max: walk right on the floor under water
        Player e = modePlayer(m, true);
        in = {}; in.right = true;
        float waterMax = 0;
        for (int t = 0; t < 200; ++t) e.tick(in, floorAt, 0.33f);
        waterMax = e.vx();  // settled speed after 200 ticks
        // 6. swim stroke vy (neutral, from standing on the bottom with no Up: 2.1 gives -1.43 for SMB3/SMW, -2.0 Classic)
        Player f = modePlayer(m, true);
        in = {}; in.jump = true; f.tick(in, floorAt, 0.33f);
        const float stroke = f.vy();
        std::printf("{\"mode\":\"%s\",\"decel\":%.5f,\"skid\":%.5f,\"air_max\":%.5f,\"air_back_v\":%.5f,"
                    "\"air_back\":%.5f,\"water_walk_max\":%.5f,\"stroke_vy\":%.5f}\n",
                    names[m], decel, skid, airMax, vBack, back, waterMax, stroke);
    }
}

int main() {
    run("mario_jump_standing_full_hold", "Mario", 0.0f, 60);
    run("mario_jump_walking_full_hold", "Mario", 1.5f, 60);
    run("mario_jump_running_full_hold", "Mario", 3.125f, 60);
    run("mario_jump_standing_short_hop", "Mario", 0.0f, 0);
    run("luigi_jump_standing_full_hold", "Luigi", 0.0f, 60);
    run("toad_jump_standing_full_hold", "Toad", 0.0f, 60);
    modes();
    return 0;
}
