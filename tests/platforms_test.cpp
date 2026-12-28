// Behaviour checks for the platform objects: Semi Solid 1021, River Bridge 1016, Solid 1027 (tile placement,
// game/objects/Platforms.h) and Lift 6003 / Sky Lift 6010 (game/objects/Lift.h) against the decomp numbers quoted there.
// Run: build/mvr_platforms_tests [game data folder ...]   (exit code 0 = all passed; the folders add the in-game checks)
#include <SDL.h>
#include <SDL_image.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "game/objects/Enemy.h"
#include "game/objects/Item.h"
#include "game/objects/Lift.h"
#include "game/objects/MapObjectTiles.h"
#include "game/objects/Platforms.h"
#include "game/states/LevelViewer.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

static bool nearf(float a, float b, float eps = 0.05f) { return std::fabs(a - b) < eps; }

static const PlatformCell* cellAt(const std::vector<PlatformCell>& v, int tx, int ty) {
    for (const PlatformCell& c : v)
        if (c.tx == tx && c.ty == ty) return &c;
    return nullptr;
}

static void semiSolid() {
    // Ground at row 10 (tile 0x79) under columns 0..9; platform at (2, 4), Width 4.
    auto tileAt = [](int tx, int ty) { return ty >= 10 && tx >= 0 && tx < 10 ? 0x79 : 0; };
    auto v = semiSolidCells(2, 4, 4, 0, 0, false, 20, tileAt);
    int rows = 0;
    for (const PlatformCell& c : v) rows = std::max(rows, c.ty - 4 + 1);
    CHECK(rows == 6, "Semi Solid: the stem runs down to the row above the ground (6 rows)");
    CHECK(cellAt(v, 2, 4)->tile == 0x37 && cellAt(v, 3, 4)->tile == 0x38 && cellAt(v, 5, 4)->tile == 0x39, "Semi Solid: top row 0x37 0x38 0x39");
    CHECK(cellAt(v, 3, 4)->coll == PlatformCell::Coll::Semi && cellAt(v, 3, 5)->coll == PlatformCell::Coll::None, "Semi Solid: only the top row is a floor");
    CHECK(cellAt(v, 2, 9)->tile == 0x67 && cellAt(v, 5, 9)->tile == 0x69, "Semi Solid: bottom row 0x67..0x69");
    CHECK(cellAt(v, 2, 5)->tile == 0x47, "Semi Solid: first body row, left edge, is 0x47");
    CHECK(cellAt(v, 3, 5)->tile == 0x58 && cellAt(v, 3, 6)->tile == 0x48, "Semi Solid: body rows alternate (checker)");
    auto s2 = semiSolidCells(2, 4, 3, 0, 2, false, 20, tileAt);
    CHECK(cellAt(s2, 2, 4)->tile == 0x3D && cellAt(s2, 4, 4)->tile == 0x3F, "Semi Solid: SubType 2 shifts the art by 6");
    CHECK(semiSolidCells(0, 0, 0, 3, 0, false, 20, tileAt).size() == 2 * 3, "Semi Solid: Width below 2 becomes 2; a level's Height wins");
    auto body = semiSolidCells(2, 4, 3, 2, 0, true, 20, tileAt);
    CHECK(body.size() == 6 && cellAt(body, 2, 4)->coll == PlatformCell::Coll::None, "Semi Solid: IsBodyPartOnly has no floor (guess)");
    const auto sewer = semiSolidCells(5, 6, 12, 8, 1, true, 16, tileAt);
    CHECK(cellAt(sewer, 5, 6)->tile == 90 && cellAt(sewer, 6, 6)->tile == 75 && cellAt(sewer, 16, 6)->tile == 76 &&
          cellAt(sewer, 5, 7)->tile == 74 && cellAt(sewer, 6, 7)->tile == 91 && cellAt(sewer, 16, 7)->tile == 92,
          "Sewernamic: a body-only platform starts its checker on row zero");
    CHECK(cellAt(sewer, 5, 13)->tile == 106 && cellAt(sewer, 16, 13)->tile == 108 &&
          semiSolidCells(0, 0, 3, 1, 1, true, 16, tileAt).front().tile == 106,
          "Body-only platforms retain the bottom row even at height one");
    CHECK(tileCollision(0x37) == TileCollision::SemiSolid && tileCollision(0x3F) == TileCollision::SemiSolid, "Semi Solid: the cap tiles are one-way in the tile table");
}

static void riverBridge() {
    auto empty = [](int, int) { return 0; };
    auto v = riverBridgeCells(5, 8, 3, empty);
    CHECK(cellAt(v, 5, 8)->tile == 0x30 && cellAt(v, 6, 8)->tile == 0x31 && cellAt(v, 7, 8)->tile == 0x32, "River Bridge: deck 0x30 0x31 0x32");
    CHECK(cellAt(v, 5, 7)->tile == 0x20 && cellAt(v, 6, 7)->tile == 0x21 && cellAt(v, 7, 7)->tile == 0x22, "River Bridge: rail 0x20 0x21 0x22 above");
    CHECK(cellAt(v, 6, 8)->coll == PlatformCell::Coll::Semi && cellAt(v, 6, 7)->coll == PlatformCell::Coll::None, "River Bridge: the deck is one-way, the rail decoration");
    auto one = riverBridgeCells(0, 1, 1, empty);
    CHECK(one.size() == 2 && cellAt(one, 0, 1)->tile == 0x31, "River Bridge: 1 wide is a single 0x31");
    auto wall = [](int tx, int) { return tx == 4 ? 0x79 : 0; };
    CHECK(riverBridgeCells(0, 3, -1, wall).size() == 8, "River Bridge: Width -1 runs to the first non-empty tile (4 wide)");
    CHECK(riverBridgeCells(0, 3, -1, empty).size() == 32, "River Bridge: auto width stops at 16");
    auto occupied = [](int tx, int) { return tx == 1 ? 0x79 : 0; };
    CHECK(cellAt(riverBridgeCells(0, 3, 3, occupied), 1, 3) == nullptr, "River Bridge: no deck over an occupied tile");
}

static void solid() {
    auto tileAt = [](int tx, int ty) { return tx == 3 && ty == 1 ? 0x79 : 0; };
    auto v = solidCells(2, 0, 4, 3, 0, tileAt);
    // 2.1 FUN_0051f5b0 draws every W x H piece over the tiles: a ground cell under the block gets its piece too (BeginnerBrothers 2 corner).
    CHECK(v.size() == 4 * 3, "Solid: every cell of a 4 x 3 area, ground cell included");
    CHECK(cellAt(v, 2, 0)->tile == 242 && cellAt(v, 5, 0)->tile == 244 && cellAt(v, 2, 2)->tile == 248 && cellAt(v, 5, 2)->tile == 250, "Solid: corners of SubType 0 art 242..250");
    CHECK(cellAt(v, 4, 1)->tile == 246 && cellAt(v, 3, 1) && cellAt(v, 3, 1)->tile == 246 && cellAt(v, 3, 1)->coll == PlatformCell::Coll::Solid,
          "Solid: middle tile 246, also over the ground cell, still solid");
    CHECK(kSolidDrawPriority == 0x22 && kSolidDrawPriority > 15, "Solid: drawn at 2.1's depth 0x22, after the tile layer");
    auto none = [](int, int) { return 0; };
    CHECK(cellAt(solidCells(0, 0, 3, 3, 1, none), 1, 1)->tile == 25, "Solid: SubType 1 centre is tile 25");
    CHECK(solidCells(0, 0, 0, 0, 0, none).size() == 4, "Solid: size is at least 2 x 2");
    CHECK(cellAt(v, 2, 0)->coll == PlatformCell::Coll::Solid && tileCollision(242) == TileCollision::Solid && tileCollision(8) == TileCollision::Solid, "Solid: all cells block");
    // Draw order: Solid cells are main tiles (15), over Semi Solid bodies (14) whatever the placement order.
    auto body = semiSolidCells(0, 0, 4, 3, 0, true, 16, none);
    CHECK(platformCellPriority(*cellAt(v, 2, 0)) == 15 && platformCellPriority(*cellAt(body, 0, 0)) == 14,
          "Solid cells draw at 15, over a body-only Semi Solid (14)");
}

static void mushroomIsland() {
    auto tileAt = [](int tx, int ty) { return ty >= 10 && tx >= 0 && tx < 10 ? 0x79 : 0; };
    // Odd width = 3, subType = 0
    auto v3 = mushroomIslandCells(2, 4, 3, 0, 20, tileAt);
    CHECK(cellAt(v3, 2, 4)->tile == 0x23 && cellAt(v3, 3, 4)->tile == 0x24 && cellAt(v3, 4, 4)->tile == 0x25,
          "Mushroom Island: cap row 0x23 0x24 0x25 for SubType 0");
    CHECK(cellAt(v3, 3, 4)->coll == PlatformCell::Coll::Semi, "Mushroom Island: cap is one-way SemiSolid");
    CHECK(cellAt(v3, 3, 5)->tile == 0x36 && cellAt(v3, 3, 6)->tile == 0x46,
          "Mushroom Island: odd width stem at middle col (x+w/2), top 0x36, body 0x46");
    CHECK(cellAt(v3, 3, 5)->coll == PlatformCell::Coll::None, "Mushroom Island: stem is decoration");
    CHECK(cellAt(v3, 3, 10) == nullptr, "Mushroom Island: stops above ground");
    const auto stem = mushroomIslandCells(11, 6, 3, 0, 20, tileAt, 4, true);
    CHECK(stem.size() == 4 && stem.front().tx == 12 && stem.front().ty == 6 && stem.front().tile == 0x36 &&
          stem.back().ty == 9 && stem.back().tile == 0x46, "IceBrosCave stem starts at Y and respects Height");
    for (const auto& c : stem) CHECK(c.coll == PlatformCell::Coll::None, "No invisible floor above a stem");
    const auto wide = mushroomIslandCells(2, 4, 4, 0, 20, tileAt, 1, true);
    CHECK(wide.size() == 2 && wide[0].tile == 0x16 && wide[1].tile == 0x17, "Wide stem without cap");
    const auto body = islandCells(2, 4, 3, 20, tileAt, 1, true);
    CHECK(body.size() == 3 && body[0].tile == 0x47 && body[2].coll == PlatformCell::Coll::None, "Island without cap");

    // Even width = 4, subType = 1
    auto v4 = mushroomIslandCells(2, 4, 4, 1, 20, tileAt);
    CHECK(cellAt(v4, 2, 4)->tile == 0x33 && cellAt(v4, 5, 4)->tile == 0x35,
          "Mushroom Island: SubType 1 cap row + 16 (0x33..0x35)");
    CHECK(cellAt(v4, 3, 5)->tile == 0x16 && cellAt(v4, 4, 5)->tile == 0x17,
          "Mushroom Island: even width has 2-col stalk top (0x16, 0x17)");
    CHECK(cellAt(v4, 3, 6)->tile == 0x26 && cellAt(v4, 4, 6)->tile == 0x27,
          "Mushroom Island: even width has 2-col stalk body (0x26, 0x27)");

    // Height (Demo 2.1 keeps it): rows including the cap, the stem stops there (Rolla Koopa Lane: Height 5 over the bridge)
    auto h3 = mushroomIslandCells(2, 4, 3, 0, 20, tileAt, 3);
    CHECK(cellAt(h3, 3, 6) != nullptr && cellAt(h3, 3, 7) == nullptr, "Mushroom Island: Height 3 = cap + 2 stem rows only");
    auto h0 = mushroomIslandCells(2, 4, 3, 0, 20, tileAt, 0);
    CHECK(cellAt(h0, 3, 9) != nullptr, "Mushroom Island: Height 0 / absent = down to the ground");
    // Levels saved by the old editor carry Height 1 on new islands: 2.1 draws those as the cap only (no migration, pinned here).
    auto h1 = mushroomIslandCells(2, 4, 3, 0, 20, tileAt, 1);
    CHECK(h1.size() == 3 && cellAt(h1, 3, 5) == nullptr, "Mushroom Island: Height 1 (old editor default) = the cap only");
    // A set Height is not scanned (2.1 returns it before the ground scan): the stem runs into solid tiles.
    auto h8 = mushroomIslandCells(2, 4, 3, 0, 20, tileAt, 8);
    CHECK(cellAt(h8, 3, 10) != nullptr && cellAt(h8, 3, 11) != nullptr && cellAt(h8, 3, 12) == nullptr,
          "Mushroom Island: Height 8 runs through the ground to row Y+7");
}

static void island() {
    auto tileAt = [](int tx, int ty) { return ty >= 10 && tx >= 0 && tx < 10 ? 0x79 : 0; };
    auto v = islandCells(2, 4, 3, 20, tileAt);
    CHECK(cellAt(v, 2, 4)->tile == 0x37 && cellAt(v, 3, 4)->tile == 0x38 && cellAt(v, 4, 4)->tile == 0x39,
          "Island: cap row 0x37 0x38 0x39 (SemiSolid)");
    CHECK(cellAt(v, 2, 4)->coll == PlatformCell::Coll::Semi, "Island: cap is SemiSolid");
    CHECK(cellAt(v, 2, 5)->tile == 0x47 && cellAt(v, 3, 5)->tile == 0x48 && cellAt(v, 4, 5)->tile == 0x49,
          "Island: body row 0x47 0x48 0x49 (decoration)");
    CHECK(cellAt(v, 2, 5)->coll == PlatformCell::Coll::None, "Island: body is decoration");
    CHECK(cellAt(v, 2, 10) == nullptr, "Island: stops above ground");
    auto h = islandCells(2, 4, 3, 20, tileAt, 2);
    CHECK(cellAt(h, 2, 5) != nullptr && cellAt(h, 2, 6) == nullptr, "Island: Height 2 = cap + 1 body row only");
    auto h1 = islandCells(2, 4, 3, 20, tileAt, 1);
    CHECK(h1.size() == 3 && cellAt(h1, 2, 5) == nullptr, "Island: Height 1 (old editor default) = the cap only");
    auto h8 = islandCells(2, 4, 3, 20, tileAt, 8);
    CHECK(cellAt(h8, 2, 10) != nullptr && cellAt(h8, 2, 11) != nullptr && cellAt(h8, 2, 12) == nullptr,
          "Island: a set Height is not stopped by the ground (2.1 skips the scan)");
}

static void wall() {
    auto v = wallCells(3, 2, 2);
    CHECK(v.size() == 26, "Wall: 2 wide x 13 tall = 26 cells");
    auto findMapCell = [&](int tx, int ty) -> const MapCell* {
        for (const auto& c : v) if (c.tx == tx && c.ty == ty) return &c;
        return nullptr;
    };
    CHECK(findMapCell(3, 2) && findMapCell(3, 2)->tile == 0x71 && findMapCell(4, 2)->tile == 0x71, "Wall: row 0 is tile 0x71");
    CHECK(findMapCell(3, 3) && findMapCell(3, 3)->tile == 0x72 && findMapCell(3, 14)->tile == 0x72, "Wall: rows 1..12 are tile 0x72");
    CHECK(!findMapCell(3, 2)->solid && !findMapCell(3, 14)->solid, "Wall: passable scenery (tiles 0x71 / 0x72 are not in the solid table)");
}

// A sideways One-Way Wall lets a walker through one way and turns it round the other way (the original asks it for every object).
static void oneWayWallAndEnemies() {
    const auto floor = [](int, int ty) { return ty >= 10 ? TileCollision::Solid : TileCollision::None; };
    for (int dir : {0, 2}) {
        const std::vector<OneWayFace> faces{{dir == 0 ? 116.0f : 84.0f, 128, 160, dir == 0}};
        const auto walk = [&](bool left, float from) {
            Enemy e(Enemy::Kind::Goomba, from, 160);
            e.activate();
            if (!left) e.turnFromEnemy();
            for (int i = 0; i < 160; ++i) e.tick(floor, 0.33f, -1e9f, -1e9f, nullptr, &faces);
            return e.x();
        };
        const float leftward = walk(true, 150), rightward = walk(false, 50);
        CHECK(dir == 0 ? leftward > 116 : leftward < 84, "One-Way Wall: a walker going left is stopped only by the Right kind");
        CHECK(dir == 0 ? rightward > 116 : rightward < 84, "One-Way Wall: a walker going right is stopped only by the Left kind");
    }
}

static void oneWayWall() {
    OneWayWall w(100, 100, 0);  // Facing Right
    CHECK(w.direction() == 0 && w.angle() == 0.0f, "OneWayWall: dir 0 angle 0");
    float l, t, r, b;
    w.box(l, t, r, b);
    CHECK(l == 84 && r == 116 && t == 68 && b == 100, "OneWayWall: 32x32 bounding box");
    CHECK(w.frame(0) == 0x45 && w.frame(39) == 0x49, "OneWayWall: frames 69..73 ((tick%40)/8 + 0x45)");

    // Test Right-facing wall (blocks leftward motion)
    float px = 120, py = 80, vx = -2, vy = 0;
    bool res = w.resolveMario(px, py, vx, vy, 8, 16, 125, 80);
    CHECK(res && px == 116 + 8 && vx == 0, "OneWayWall (Right): blocks moving left into right edge");

    // Test Up-facing wall (blocks falling motion, acts as floor)
    OneWayWall wUp(100, 100, 3);
    px = 100; py = 70; vx = 0; vy = 2;
    res = wUp.resolveMario(px, py, vx, vy, 8, 16, 100, 65);
    CHECK(res && py == 68 && vy == 0, "OneWayWall (Up): lands on top edge as semi-solid");

    for (int dir = 0; dir < 4; ++dir) {
        OneWayWall gate(100, 100, dir);
        const int dx = dir == 0 ? -1 : dir == 2 ? 1 : 0;
        const int dy = dir == 1 ? -1 : dir == 3 ? 1 : 0;
        const float x = 100 - 24 * dx, y = 92 - 24 * dy;
        px = x + dx; py = y + dy; vx = dx; vy = dy;
        const bool blocked = gate.resolveMario(px, py, vx, vy, 8, 16, x, y);
        gate.contact(blocked, dx, dy);
        CHECK(blocked && px == x && py == y && gate.bumpX() == 3 * dx && gate.bumpY() == 3 * dy,
              "GH-34: all four directions bump with the impact and keep the original contact plane");
        for (int tick = 0; tick < 12; ++tick) gate.contact(true, dx, dy);
        CHECK(!gate.bumpX() && !gate.bumpY(), "GH-34: continuous pressure does not repeat the bump");
        gate.contact(false, 0, 0);
        gate.contact(true, dx, dy);
        CHECK(gate.bumpX() || gate.bumpY(), "GH-34: leaving and hitting again restarts the bump");
        OneWayWall pass(100, 100, dir);
        px = 100 + dx * 23; py = 92 + dy * 23; vx = -dx; vy = -dy;
        const bool stopped = pass.resolveMario(px, py, vx, vy, 8, 16, px + dx, py + dy);
        pass.contact(stopped, -dx, -dy);
        CHECK(!stopped && !pass.bumpX() && !pass.bumpY(), "GH-34: allowed passage leaves the wall still");
    }
}

static Lift make(int type, float x = 100, float y = 100, int len = 3, bool shortSz = false) {
    Lift::Params p;
    p.type = type;
    p.length = len;
    p.shortSize = shortSz;
    return Lift(Lift::Kind::Lift, x, y, p, 240);
}

static void lifts() {
    std::vector<Lift> v;
    v.push_back(make(0));
    for (int i = 0; i < 10; ++i) v[0].step(v);
    CHECK(nearf(v[0].y(), 100) && nearf(v[0].x(), 100), "Lift 0: stands still");
    CHECK(nearf(v[0].width(), 48) && nearf(v[0].height(), 9) && nearf(make(0, 0, 0, 3, true).width(), 24), "Lift: Length 3 = 48 wide (24 short), 9 tall");
    CHECK(nearf(v[0].left(), 76) && nearf(v[0].right(), 124), "Lift: X is the centre");
    CHECK(!make(0, 0, 0, 0).exists(), "Lift: Length 0 makes nothing");

    v = {make(1, 100, 10)};
    for (int i = 0; i < 10; ++i) v[0].step(v);
    CHECK(nearf(v[0].y(), 0) && nearf(v[0].dy(), -1), "Lift 1: rises 1 px per tick");
    for (int i = 0; i < 17; ++i) v[0].step(v);
    CHECK(v[0].y() > 200, "Lift 1: wraps from the top edge to the bottom");
    v = {make(2, 100, 250)};
    float lowest = 1e9f;
    for (int i = 0; i < 30; ++i) { v[0].step(v); lowest = std::min(lowest, v[0].y()); }
    CHECK(lowest < 0, "Lift 2: sinks and wraps from the bottom to the top");

    // Vertical sine: 6 s, 104 px: half a period (180 ticks) is the far end, a full one is home again.
    v = {make(3)};
    for (int i = 0; i < 180; ++i) v[0].step(v);
    CHECK(nearf(v[0].y(), 204, 0.1f), "Lift 3: after half the MoveDuration it has gone MoveDistance (104) down");
    for (int i = 0; i < 180; ++i) v[0].step(v);
    CHECK(nearf(v[0].y(), 100, 0.1f), "Lift 3: back at the start after MoveDuration");
    v = {make(5)};
    for (int i = 0; i < 180; ++i) v[0].step(v);
    CHECK(nearf(v[0].y(), -4, 0.1f), "Lift 5: goes up instead");
    v = {make(4)};
    for (int i = 0; i < 180; ++i) v[0].step(v);
    CHECK(nearf(v[0].x(), 204, 0.1f) && nearf(v[0].y(), 100), "Lift 4: goes right");
    v = {make(6)};
    for (int i = 0; i < 180; ++i) v[0].step(v);
    CHECK(nearf(v[0].x(), -4, 0.1f), "Lift 6: goes left");
    Lift::Params fast;
    fast.type = 3;
    fast.moveDistance = 32;
    fast.moveDuration = 1.0f;
    std::vector<Lift> f = {Lift(Lift::Kind::Lift, 0, 0, fast, 240)};
    for (int i = 0; i < 30; ++i) f[0].step(f);
    CHECK(nearf(f[0].y(), 32, 0.1f), "Lift 3: MoveDuration 1 s and MoveDistance 32 reach the end at 30 ticks");

    v = {make(9)};
    v[0].riders = 0;
    for (int i = 0; i < 5; ++i) v[0].step(v);
    CHECK(nearf(v[0].y(), 100), "Lift 9: empty, it does not move");
    v[0].riders = 1;
    for (int i = 0; i < 5; ++i) v[0].step(v);
    CHECK(nearf(v[0].y(), 110), "Lift 9: 2 px per tick while ridden");
    v[0].riders = 0;
    v[0].step(v);
    CHECK(nearf(v[0].y(), 110), "Lift 9: stays where it sank");

    // Pulley pair: 7 on the left, 8 up to 128 px to the right.
    v = {make(7, 100, 100), make(8, 160, 100), make(8, 300, 100)};
    linkPulleys(v);
    CHECK(v[0].partner() == 1 && v[1].partner() == 0 && v[2].partner() == -1, "Pulleys: a 7 pairs with the 8 within 128 px to its right");
    CHECK(nearf(v[0].pulleyY(), 20) && nearf(v[1].pulleyY(), 20), "Pulleys: AnchorHeight 80 above, one shared pulley");
    v[0].riders = 1;
    for (int i = 0; i < 10; ++i) { v[0].step(v); v[1].step(v); }
    CHECK(nearf(v[0].y(), 120) && nearf(v[1].y(), 80), "Pulleys: the ridden one goes down 2 px per tick, the other up");
    v[0].riders = 0;
    v[1].riders = 0;
    v[0].step(v);
    v[1].step(v);
    CHECK(nearf(v[0].y(), 120) && nearf(v[1].y(), 80), "Pulleys: equal riders (none) stop both");
    v[0].riders = 1;
    for (int i = 0; i < 20; ++i) { v[0].step(v); v[1].step(v); }
    CHECK(nearf(v[0].pulleyY(), 20) && nearf(v[1].pulleyY(), 20), "Pulleys: the pulley height stays shared");
    for (int i = 0; i < 45 && !v[1].fallen(); ++i) { v[0].step(v); v[1].step(v); }
    CHECK(v[0].fallen() && v[1].fallen() && v[0].partner() < 0, "Pulleys: the rope breaks when a platform reaches the pulley, both fall");
    const float y0 = v[0].y();
    v[0].step(v);
    CHECK(nearf(v[0].y() - y0, 3), "Pulleys: a fallen platform drops 3 px per tick");

    Lift::Params sp;
    sp.length = 4;
    std::vector<Lift> s = {Lift(Lift::Kind::SkyLift, 50, 60, sp, 240)};
    for (int i = 0; i < 30; ++i) s[0].step(s);
    CHECK(nearf(s[0].x(), 80) && nearf(s[0].width(), 64) && nearf(s[0].height(), 8), "Sky Lift: 1 px per tick to the right, Length * 16 wide, 8 tall");
}

// Types 10-14 (Lift.h): still until something stands on it, then they keep going after the rider leaves.
// 10 "Fall (after once)" is decomp-backed (v7.8 case 10); 11-14 are [guess] speeds (1 px per tick).
static void afterOnce() {
    std::vector<Lift> v = {make(10)};
    v[0].riders = 0;
    for (int i = 0; i < 5; ++i) v[0].step(v);
    CHECK(nearf(v[0].y(), 100), "Type 10: still until something stands on it");
    v[0].riders = 1;
    v[0].step(v);
    CHECK(nearf(v[0].dy(), 0.1f, 0.01f), "Type 10: the first ridden tick falls 0.1 px");
    for (int i = 0; i < 60; ++i) v[0].step(v);
    CHECK(nearf(v[0].dy(), 3.0f, 0.01f), "Type 10: accelerates to 3 px per tick");
    const float y1 = v[0].y();
    v[0].riders = 0;
    for (int i = 0; i < 5; ++i) v[0].step(v);
    CHECK(v[0].y() > y1 + 10 && nearf(v[0].dy(), 3.0f, 0.01f), "Type 10: keeps falling after the rider leaves");

    // 11-14 = the sine of types 3-6 once ridden (Demo FUN_004d7b50 cases 10-13 [C]): after the trigger, the lift traces
    // exactly the path a type 3-6 lift traces from its first tick, and never stops.
    for (int t = 11; t <= 14; ++t) {
        std::vector<Lift> u = {make(t)}, ref = {make(t - 8)};
        const float x0 = u[0].x(), y0 = u[0].y();
        u[0].riders = 0;
        for (int i = 0; i < 30; ++i) u[0].step(u);
        CHECK(nearf(u[0].x(), x0) && nearf(u[0].y(), y0), "Type 11-14: still until something stands on it");
        u[0].riders = 1;
        u[0].step(u);
        ref[0].step(ref);
        u[0].riders = 0;  // rider leaves: keeps going
        bool same = true;
        for (int i = 0; i < 500; ++i) {
            u[0].step(u);
            ref[0].step(ref);
            if (!nearf(u[0].x(), ref[0].x(), 0.01f) || !nearf(u[0].y(), ref[0].y(), 0.01f)) same = false;
        }
        CHECK(same, "Type 11-14: once ridden, follows type 3-6's sine and keeps going after the rider leaves");
        CHECK(u[0].onceDeck() && !ref[0].onceDeck(), "Type 11-14: drawn with the after-once deck frames 0x86-0x88");
    }
}

// Riders: enemies and items standing on a deck are carried with it (Lift.h claimRiders / carryRiders).
// Per frame: claim (before the lifts move), step, carry; the enemy / item AI is not ticked here.
static void frameRide(std::vector<Lift>& v, std::vector<Enemy>& e, std::vector<Item>& it, std::vector<int>& oe, std::vector<int>& oi) {
    for (Lift& l : v) l.riders = 0;
    claimRiders(v, e, oe);
    claimRiders(v, it, oi);
    for (Lift& l : v) l.step(v);
    carryRiders(v, e, oe);
    carryRiders(v, it, oi);
}

static void riders() {
    // A Goomba and a mushroom on a Sky Lift (1 px per tick right): both go right with it, a Goomba off the deck stays.
    Lift::Params sp;
    sp.length = 3;
    std::vector<Lift> v = {Lift(Lift::Kind::SkyLift, 100, 100, sp, 240)};  // Y = the deck's bottom row: top 93
    std::vector<Enemy> e;
    e.emplace_back(Enemy::Kind::Goomba, 100, 93);
    e.back().activate();
    e.emplace_back(Enemy::Kind::Goomba, 200, 93);
    e.back().activate();
    std::vector<Item> it;
    it.emplace_back(Item::Kind::Mushroom, 6, 7);
    for (int i = 0; i < 80 && it.back().state() != Item::State::Active; ++i) it.back().tick([](int, int) { return TileCollision::None; }, 0.33f);
    it.back().carry(110 - it.back().x(), 93);  // place it on the deck (test setup)
    std::vector<int> oe, oi;
    for (int i = 0; i < 10; ++i) frameRide(v, e, it, oe, oi);
    CHECK(oe.size() == 2 && oe[0] == 0 && oe[1] == -1, "Riders: a Goomba on the deck is claimed, one off it is not");
    CHECK(nearf(e[0].x(), 110) && nearf(e[0].y(), 93), "Riders: a Goomba on a Sky Lift moves with it (1 px per tick)");
    CHECK(nearf(e[1].x(), 200), "Riders: a Goomba off the deck is not carried");
    CHECK(nearf(it[0].x(), 120) && nearf(it[0].y(), 93), "Riders: an item on a Sky Lift moves with it");
    CHECK(v[0].riders == 2, "Riders: the counter holds this frame's riders only (the Goomba and the item), not ten frames of them");

    // A rising lift (type 1, 1 px per tick up): a Goomba standing on it goes up, its feet on the top edge.
    std::vector<Lift> r = {make(1)};  // Y 100 = the deck's bottom row: top 92
    std::vector<Enemy> re;
    re.emplace_back(Enemy::Kind::Goomba, 100, 92);
    re.back().activate();
    std::vector<Item> ri;
    std::vector<int> roe, roi;
    for (int i = 0; i < 10; ++i) frameRide(r, re, ri, roe, roi);
    CHECK(nearf(r[0].y(), 90) && nearf(re[0].y(), 82) && nearf(re[0].x(), 100), "Riders: a Goomba on a rising lift goes up with its feet on the top");
}

// --- Inside the game: a blank level (ground top at y = 208) ---
static void put(LevelViewer& v, const char* group, nlohmann::json o) {
    nlohmann::json& list = v.levelData()[group];
    if (!list.is_array()) list = nlohmann::json::array();
    list.push_back(std::move(o));
    v.objectsChanged();
}

static void key(LevelViewer& v, SDL_Keycode k, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.keysym.sym = k;
    e.key.keysym.scancode = SDL_GetScancodeFromKey(k);
    v.handleEvent(e);
}

static void inGame(const std::vector<std::string>& dirs) {
    SDL_Init(SDL_INIT_VIDEO);
    IMG_Init(IMG_INIT_PNG);
    SDL_Window* win = SDL_CreateWindow("platforms test", 0, 0, 416, 240, SDL_WINDOW_HIDDEN);
    SDL_Renderer* r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    {
        LevelViewer v(r, dirs);
        v.setStopAtGoal(true);

        // Semi Solid: Mario drops onto it and stands on top.
        v.newLevel("platsemi");
        put(v, "MapObject", {{"Type", 1021}, {"X", 5}, {"Y", 9}, {"Width", 4}});
        v.startPlaytest(5 * 16 + 24, 100);
        for (int i = 0; i < 80; ++i) v.tick();
        CHECK(std::fabs(v.playerY() - 9 * 16) < 0.5f, "In game: Mario lands on top of a Semi Solid (y = 144)");
        // From below: jump through it (platform at y = 176, Mario's jump rises about 64).
        v.newLevel("platsemi2");
        put(v, "MapObject", {{"Type", 1021}, {"X", 5}, {"Y", 11}, {"Width", 4}});
        v.startPlaytest(5 * 16 + 24, 208);
        for (int i = 0; i < 10; ++i) v.tick();
        key(v, SDLK_z, true);
        float minY = 1e9f;
        for (int i = 0; i < 60; ++i) { v.tick(); minY = std::min(minY, v.playerY()); }
        key(v, SDLK_z, false);
        for (int i = 0; i < 60; ++i) v.tick();
        CHECK(minY < 11 * 16 - 8 && std::fabs(v.playerY() - 11 * 16) < 0.5f, "In game: Mario jumps up through a Semi Solid from below and lands on it");

        // Solid: blocks from the side.
        v.newLevel("platsolid");
        put(v, "MapObject", {{"Type", 1027}, {"X", 8}, {"Y", 10}, {"Width", 3}, {"Height", 3}});
        v.startPlaytest(60, 208);
        key(v, SDLK_RIGHT, true);
        for (int i = 0; i < 200; ++i) v.tick();
        key(v, SDLK_RIGHT, false);
        CHECK(v.playerX() < 8 * 16, "In game: a Solid area stops Mario from walking through");

        // Solid over a ? block: 2.1 wrote the Solid's piece over the tile (FUN_0051f430), so a head bump does nothing.
        v.newLevel("platsolidq");
        put(v, "MapObject", {{"Type", 1027}, {"X", 4}, {"Y", 10}, {"Width", 2}, {"Height", 2}});
        v.startPlaytest(5 * 16 + 8, 208);
        v.setTileForTests(5, 11, 2);
        key(v, SDLK_z, true);
        for (int i = 0; i < 30; ++i) v.tick();
        key(v, SDLK_z, false);
        for (int i = 0; i < 60; ++i) v.tick();
        CHECK(v.level().tileAt(5, 11) == 2 && v.items().empty(), "In game: a ? block under a Solid gives nothing when hit (2.1 overwrote it)");

        // River Bridge: one-way deck.
        v.newLevel("platbridge");
        put(v, "MapObject", {{"Type", 1016}, {"X", 6}, {"Y", 9}, {"Width", 4}});
        v.startPlaytest(6 * 16 + 20, 100);
        for (int i = 0; i < 80; ++i) v.tick();
        CHECK(std::fabs(v.playerY() - 9 * 16) < 0.5f, "In game: Mario stands on a River Bridge deck");

        // Lift 4 (right): Mario lands and is carried.
        v.newLevel("platlift");
        put(v, "EventObject", {{"Type", 6003}, {"X", 100.0}, {"Y", 150.0}, {"BridgeType", 4}, {"Length", 3}, {"MoveDistance", 104}, {"MoveDuration", 6.0}});
        v.startPlaytest(100, 100);
        for (int i = 0; i < 60; ++i) v.tick();
        CHECK(v.platforms().lifts.size() == 1 && v.platforms().standing == 0, "In game: Mario lands on a Lift");
        CHECK(std::fabs(v.playerY() - v.platforms().lifts[0].top()) < 0.5f, "In game: feet on the deck");
        const float x0 = v.playerX();
        for (int i = 0; i < 60; ++i) v.tick();
        CHECK(v.playerX() > x0 + 5 && v.platforms().standing == 0, "In game: a side-to-side Lift carries Mario along");
        key(v, SDLK_z, true);
        for (int i = 0; i < 6; ++i) v.tick();
        CHECK(v.playerY() < v.platforms().lifts[0].top() - 4 && v.platforms().standing == -1, "In game: Mario can jump off the Lift");
        key(v, SDLK_z, false);

        // Lift 9 sinks while ridden; Sky Lift moves right.
        v.newLevel("platlift9");
        put(v, "EventObject", {{"Type", 6003}, {"X", 100.0}, {"Y", 100.0}, {"BridgeType", 9}});
        put(v, "EventObject", {{"Type", 6010}, {"X", 250.0}, {"Y", 100.0}, {"Length", 3}});
        v.startPlaytest(100, 60);
        for (int i = 0; i < 40; ++i) v.tick();
        CHECK(v.platforms().lifts[0].top() > 110.0f, "In game: a type 9 Lift sinks under Mario");
        CHECK(v.platforms().lifts[1].x() > 250.0f + 30, "In game: the Sky Lift moves right on its own");
    }
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
}

int main(int argc, char** argv) {
    semiSolid();
    riverBridge();
    solid();
    mushroomIsland();
    island();
    wall();
    oneWayWall();
    oneWayWallAndEnemies();
    lifts();
    afterOnce();
    riders();
    if (argc > 1) inGame(std::vector<std::string>(argv + 1, argv + argc));
    std::printf("\n%s (%d failures)\n", failures ? "FAILED" : "all passed", failures);
    return failures ? 1 : 0;
}
