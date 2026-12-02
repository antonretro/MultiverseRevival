// Mario's collision box follows his form: small / big heights from the style, crouching, a worn costume's own height,
// squeezed by low ceilings; stomps and slopes still work.
// Run: build/mvr_hitbox_tests [data dir ...]   (data dirs only for the 164-costume height sweep)
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <SDL.h>
#include <SDL_image.h>
#undef main  // SDL.h renames main to SDL_main; this test links without SDL2main
#include "engine/assets/Codec.h"
#include "engine/assets/Sprite.h"
#include "engine/platform/Vfs.h"
#include "game/player/Costume.h"
#include "game/player/HurtBox.h"
#include "game/player/Player.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                               \
    do {                                                                                \
        if (cond) std::printf("ok:   %s\n", what);                                      \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

// Floor from row 20 (top y = 320); optional ceiling tile row across the whole width.
struct World {
    int ceilingRow = -1;
    int ceilingFromTx = 0;  // the ceiling row starts at this column (a one-tile corridor to walk into)
    TileCollision operator()(int tx, int ty) const {
        if (ty >= 20) return TileCollision::Solid;
        if (ty == ceilingRow && tx >= ceilingFromTx) return TileCollision::Solid;
        return TileCollision::None;
    }
};

static Player settled(const World& w, bool big, float bigH = 32) {
    Player p;
    p.setBigHeight(bigH);
    p.setBig(big);
    p.spawn(100, 320);
    for (int i = 0; i < 3; ++i) p.tick({}, std::cref(w), 0.33f);
    return p;
}

// Into a one-tile gap the original way: run up, duck (Down) to slide in (the crouch state only slides, Demo FUN_005d7be0
// [C]), then let go of Down: the low ceiling keeps him ducked and he walks on (ours, never stuck). `frontX`: the gap's
// left edge.
static Player slideIntoGap(const World& w, float smallH, float bigH, float frontX) {
    Player p;
    p.setSmallHeight(smallH);
    p.setBigHeight(bigH);
    p.setBig(true);
    p.spawn(20, 320);
    PlayerInput run;
    run.right = run.run = true;
    for (int t = 0; t < 300 && p.x() < frontX - 28; ++t) p.tick(run, std::cref(w), 0.33f);
    PlayerInput duck = run;
    duck.down = true;
    for (int t = 0; t < 40; ++t) p.tick(duck, std::cref(w), 0.33f);
    for (int t = 0; t < 160; ++t) p.tick(run, std::cref(w), 0.33f);
    return p;
}

// Jumps with the button held until the head hits something; returns Mario's feet y at that moment (0 if no bonk).
static float bonkY(Player p, const World& w) {
    PlayerInput in;
    in.jump = true;
    for (int t = 0; t < 120; ++t) {
        p.tick(in, std::cref(w), 0.33f);
        int tx, ty;
        if (p.takeHeadHit(tx, ty)) return p.y();
    }
    return 0;
}

int main(int argc, char** argv) {
    World open;
    // Heights by form.
    CHECK(settled(open, false).height() == 16.0f, "small Mario is 16 tall (ControllableObjectSmallHeight, confirmed)");
    {  // Hurt box per style family, from the real games (docs/hitbox_audit.md "Hurt box")
        using namespace hurtbox;
        CHECK(familyFor("SMB", 0) == Family::SMB1 && familyFor("SMBLL", 0) == Family::SMB1 && familyFor("SML2", 0) == Family::SMB1,
              "SMB / Lost Levels / SML styles use the SMB1 box");
        CHECK(familyFor("SMB3", 1) == Family::SMB3 && familyFor("SMW", 2) == Family::SMW && familyFor("NSMBU", 0) == Family::Default,
              "SMB3 / SMW physics pick their game's box; NSMB gets the default");
        const Box sb = forPlayer(Family::SMB1, true, false, 32), ss = forPlayer(Family::SMB1, false, false, 16),
                  sc = forPlayer(Family::SMB1, true, true, 14);
        CHECK(sb.halfWidth == 6 && sb.top == 24, "SMB1 big: 12 x 24 (BoundBoxCtrlData row 0: 2,8,14,32)");
        CHECK(ss.halfWidth == 5 && ss.top == 12, "SMB1 small: 10 x 12 (row 1: 3,20,13,32)");
        CHECK(sc.halfWidth == 6 && sc.top == 12, "SMB1 big crouching: 12 x 12 (row 2: 2,20,14,32)");
        const Box tb = forPlayer(Family::SMB3, true, false, 28), ts = forPlayer(Family::SMB3, false, false, 16);
        CHECK(tb.halfWidth == 5 && tb.top == 27, "SMB3 big: 10 wide, top 27 above the feet (Player_BoundBox 3,10,5,25)");
        CHECK(ts.halfWidth == 4 && ts.top == 15, "SMB3 small / ducking: 8 wide, top 15 (Player_BoundBox 4,8,17,13)");
        const Box wb = forPlayer(Family::SMW, true, false, 29), wd = forPlayer(Family::SMW, true, true, 14);
        CHECK(wb.halfWidth == 6 && wb.top == 26, "SMW big: 12 x 26 (MarioClippingHeight $1A)");
        CHECK(wd.top == 12, "SMW ducking: 12 tall (MarioClippingHeight $0C)");
        CHECK(forPlayer(Family::Default, true, false, 32).top == 26 && forPlayer(Family::Default, false, false, 16).top == 12,
              "default (NSMB / HD): 6 px under a big head, 4 under a small one");
        CHECK(forPlayer(Family::SMB3, true, false, 24).top == 24, "the hurt box is never taller than the terrain box (Toad, Frog)");
        CHECK(forPlayer(Family::SMB1, true, false, 32).top < 32 && forPlayer(Family::SMB1, false, false, 16).top < 16,
              "the hurt box is smaller than the terrain box (Anthony: enemies hit a box smaller than the sprite)");
    }
    CHECK(settled(open, true).height() == 32.0f, "big Mario defaults to 32 (Demo PlayableCharacterDefine)");
    CHECK(settled(open, true, 28).height() == 28.0f, "big Mario in SMB3 is 28 tall");
    CHECK(settled(open, true, 29).height() == 29.0f, "big Mario in SMW is 29 tall");
    CHECK(settled(open, false, 29).height() == 16.0f, "small Mario is 16 whatever the big height");

    // A worn costume (Anthony, final): the box is the costume's measured height, not the style's big height; the duck is its
    // measured crouch (at most 16); clearing it gives the style's numbers back.
    {
        Player p = settled(open, true);
        p.setCostume(20.0f, 12.0f);
        p.tick({}, std::cref(open), 0.33f);
        CHECK(p.height() == 20.0f, "a small-looking costume has a 20 px box, not the style's 32");
        PlayerInput d; d.down = true;
        p.tick(d, std::cref(open), 0.33f);
        CHECK(p.crouching() && p.height() == 12.0f, "its duck box is its measured crouch (12)");
        p.setCostume(20.0f, 30.0f);
        p.tick(d, std::cref(open), 0.33f);
        CHECK(p.height() <= 16.0f, "a costume's duck box never exceeds one tile");
        p.setCostume(20.0f, 12.0f, 14.0f);
        CHECK(p.halfWidth() == 7.0f, "a costume 14 px wide has a 7 px half width");
        // The wider box is what hits walls: a wall from tile 10 (x = 160) stops him at 160 - 7.
        auto wall = [](int tx, int ty) { return ty >= 20 || (tx >= 10 && ty >= 15) ? TileCollision::Solid : TileCollision::None; };
        Player w; w.setBigHeight(32); w.setBig(true); w.setCostume(20.0f, 12.0f, 14.0f); w.spawn(100, 320);
        PlayerInput r; r.right = true;
        for (int t = 0; t < 200; ++t) w.tick(r, wall, 0.33f);
        CHECK(std::fabs(w.x() - (160.0f - 7.0f)) < 0.01f, "the costume's own width stops him at the wall");
        p.setCostume(0, 0);
        p.tick({}, std::cref(open), 0.33f);
        CHECK(p.height() == 32.0f && p.halfWidth() == Player::kHalfWidth, "without the costume the style's big height and the 12 px box are back");
    }

    // A 14 px wide costume (the widest allowed) still drops into a one-tile hole and a one-tile shaft, and a costume that
    // widens against a wall is pushed out of it at once.
    {
        // A hole in the floor at tile column 10 (x 160..175): the floor is solid everywhere else from row 20.
        auto hole = [](int tx, int ty) { return ty >= 20 && tx != 10 ? TileCollision::Solid : TileCollision::None; };
        Player p; p.setBigHeight(32); p.setBig(true); p.setCostume(20.0f, 12.0f, 14.0f); p.spawn(168.0f, 300.0f);
        for (int t = 0; t < 60; ++t) p.tick({}, hole, 0.33f);
        CHECK(p.y() > 400.0f, "a 14 px wide costume falls through a one-tile hole");
        // A one-tile shaft: walls at columns 9 and 11 from row 5 down, floor at row 20.
        auto shaft = [](int tx, int ty) { return ty >= 20 || (ty >= 5 && (tx == 9 || tx == 11)) ? TileCollision::Solid : TileCollision::None; };
        Player q; q.setBigHeight(32); q.setBig(true); q.setCostume(20.0f, 12.0f, 14.0f); q.spawn(168.0f, 60.0f);
        for (int t = 0; t < 200; ++t) q.tick({}, shaft, 0.33f);
        CHECK(q.y() == 320.0f && std::fabs(q.x() - 168.0f) < 0.01f, "...and drops down a one-tile shaft to the floor");
        // Widening against a wall: standing at x = 154 (box edge 160), a wall from tile 10; widen to 14 -> pushed out at once.
        auto wallAt10 = [](int tx, int ty) { return ty >= 20 || (tx >= 10 && ty >= 10) ? TileCollision::Solid : TileCollision::None; };
        Player w; w.setBigHeight(32); w.setBig(true); w.spawn(154.0f, 320.0f);
        for (int t = 0; t < 3; ++t) w.tick({}, wallAt10, 0.33f);
        w.setCostume(20.0f, 12.0f, 14.0f);
        w.tick({}, wallAt10, 0.33f);
        CHECK(w.x() <= 160.0f - 7.0f + 0.01f, "a costume that widens against a wall is pushed out of it at once");
    }

    // Crouching.
    {
        Player p = settled(open, true);
        PlayerInput d; d.down = true;
        p.tick(d, std::cref(open), 0.33f);
        CHECK(p.crouching() && p.height() == Player::kCrouchHeight && p.height() <= 16.0f, "big Mario crouches to the Demo's 14 px duck box (never above 16)");
        p.tick({}, std::cref(open), 0.33f);
        CHECK(!p.crouching() && p.height() == 32.0f, "he stands up again with room");
        Player s = settled(open, false);
        s.tick(d, std::cref(open), 0.33f);
        CHECK(s.height() == Player::kCrouchHeight, "small Mario crouches to 14 too");
    }

    // Low ceiling: row 18 leaves exactly 16 above the floor.
    {
        World low; low.ceilingRow = 18;
        Player s = settled(low, false);
        CHECK(s.height() == 16.0f && !s.crouching(), "small Mario fits under a 16 px ceiling");
        Player b = settled(low, true);
        CHECK(b.crouching() && b.height() == Player::kCrouchHeight, "growing under a low ceiling keeps him crouched");
        // Ceiling removed: stands up.
        Player b2 = b;
        b2.tick({}, std::cref(open), 0.33f);
        CHECK(b2.height() == 32.0f, "and he stands once the ceiling is gone");
    }

    // The exact stand-up rule (Demo FUN_005e7940, [C]): ducked big Mario stands once 13 px are free above the 14 px duck box
    // (27 px clear in all); with less he stays ducked. Ours clamps the box to the free room (it never sits inside a tile).
    {
        // Floor top y = 320. A ceiling made of ONE block row whose bottom edge is `bottom` px above y = 0.
        auto standsUnder = [&](int ceilingRow) {
            World w; w.ceilingRow = ceilingRow;
            Player p = settled(open, true);
            PlayerInput d; d.down = true;
            p.tick(d, std::cref(w), 0.33f);
            for (int i = 0; i < 4; ++i) p.tick({}, std::cref(w), 0.33f);
            return p;
        };
        Player gap16 = standsUnder(18);  // bottom of row 18 = 304: 16 px clear
        CHECK(gap16.crouching() && gap16.height() == Player::kCrouchHeight, "big Mario ducked under a one-tile (16 px) gap stays ducked after Down is released");
        Player gap32 = standsUnder(17);  // bottom of row 17 = 288: 32 px clear
        CHECK(!gap32.crouching() && gap32.height() == 32.0f, "with 32 px clear (a two-tile gap) he stands full height");
        // Tile ceilings sit on 16 px edges, so the 13-px partial stand (27..31 px clear) only happens over slopes; here the two
        // reachable cases: 16 px clear (2 px above the duck box) stays ducked, 32 px clear stands.
    }

    // A one-tile corridor: big Mario slides in from a run (Down + Right from a standstill does not crawl: the crouch
    // state never reads Left / Right [C]); under it, ducked by the ceiling, he walks on and is never stuck.
    {
        World corridor; corridor.ceilingRow = 18; corridor.ceilingFromTx = 10;
        Player still = settled(open, true);
        PlayerInput crawl; crawl.right = true; crawl.down = true;
        const float sx = still.x();
        for (int t = 0; t < 60; ++t) still.tick(crawl, std::cref(corridor), 0.33f);
        CHECK(still.x() == sx && still.crouching(), "Down + Right from a standstill: ducked, no crawl");
        Player p = slideIntoGap(corridor, 16, 32, 160);
        CHECK(p.x() > 200 && p.crouching(), "big Mario slides into a one-tile corridor from a run");
        PlayerInput in; in.right = true;
        float x0 = p.x();
        for (int t = 0; t < 60; ++t) p.tick(in, std::cref(corridor), 0.33f);
        CHECK(p.x() > x0 && p.height() <= 16.0f, "under the corridor he stays ducked and keeps walking (never stuck)");
    }

    // A taller box bonks lower: ceiling row 16 (bottom at y = 272).
    {
        World c; c.ceilingRow = 16;
        const float small = bonkY(settled(c, false), c);
        const float big = bonkY(settled(c, true), c);
        const float tall = bonkY(settled(c, true, 28), c);
        std::printf("      bonk feet y: small %.1f big(32) %.1f big(28) %.1f\n", small, big, tall);
        CHECK(small == 272 + 16 && big == 272 + 32 && tall == 272 + 28, "head hits the ceiling at the box top for each height");
        CHECK(big > tall && tall > small, "a taller box's feet stop lower under the same ceiling");
    }

    // Head bump (Demo FUN_00562a80 [C]): every tile column under the box is hit, Classic only the contact tile, and a corner overlap
    // of 2 px or less slides him past without a bump.
    {
        auto jumpUnder = [&](float x, bool classic, int& hits, float& minY, bool& bumped) {
            World c; c.ceilingRow = 16; c.ceilingFromTx = 8;  // ceiling tiles from column 8 on (x >= 128)
            Player p = settled(open, true);
            p.setClassicPack(classic);
            p.spawn(x, 320);
            for (int i = 0; i < 3; ++i) p.tick({}, std::cref(c), 0.33f);  // land
            PlayerInput in; in.jump = true;
            hits = 0; minY = 1e9f; bumped = false;
            for (int t = 0; t < 60; ++t) {
                p.tick(in, std::cref(c), 0.33f);
                minY = std::min(minY, p.y());
                for (int tx, ty; p.takeHeadHit(tx, ty);) { ++hits; bumped = true; }
            }
        };
        int hits; float minY; bool bumped;
        jumpUnder(128.0f, false, hits, minY, bumped);  // centred on the boundary tile 7 | 8: columns 7 (free) and 8 (solid)
        CHECK(bumped && hits >= 1, "head bump: a ceiling tile centred over Mario is hit");
        // Two solid columns: ceiling from column 7, Mario straddling 7 and 8 (x = 128): both are hit when not Classic.
        {
            World c2; c2.ceilingRow = 16; c2.ceilingFromTx = 7;
            auto count = [&](bool classic) {
                Player p = settled(open, true);
                p.setClassicPack(classic);
                p.spawn(128.0f, 320);
                for (int i = 0; i < 3; ++i) p.tick({}, std::cref(c2), 0.33f);  // land
                PlayerInput in; in.jump = true;
                int n = 0;
                for (int t = 0; t < 60 && n == 0; ++t) {
                    p.tick(in, std::cref(c2), 0.33f);
                    for (int tx, ty; p.takeHeadHit(tx, ty);) ++n;
                }
                return n;
            };
            CHECK(count(false) == 2, "head bump: both tiles under a straddling Mario are hit (non-Classic)");
            CHECK(count(true) == 1, "head bump: Classic hits only the contact tile");
        }
        jumpUnder(124.0f, false, hits, minY, bumped);  // box right edge at 130: 2 px into column 8, centre tile 7 is free
        CHECK(!bumped && minY < 272.0f - 1.0f, "head bump: a 2 px corner overlap slides him past, no bump, he keeps rising");
    }

    // The corner rule counts the velocity once (ours runs after the move; the Demo adds vx to the pre-move x): d = centre - x.
    {
        float slide = 0;
        CHECK(Player::headCorner(136.0f, 124.0f, slide) && slide == -1.0f, "corner: 12 px from the tile centre slides him away (left)");
        CHECK(Player::headCorner(136.0f, 148.0f, slide) && slide == 1.0f, "corner: the same on the other side slides him right (away from the tile)");
        CHECK(!Player::headCorner(136.0f, 125.0f, slide), "corner: 11 px from the centre is a real bump");
        CHECK(Player::headCorner(136.0f, 121.0f, slide) && slide == -1.0f, "corner: 15 px still slides");
        CHECK(Player::headCorner(136.0f, 120.0f, slide) && slide == 0.0f, "corner: 16 px or more is ignored");
        // A bump on the tick of a respawn must not leave tiles behind for the next stage.
        World c; c.ceilingRow = 16;
        Player p = settled(open, true);
        PlayerInput in; in.jump = true;
        for (int t = 0; t < 60; ++t) { p.tick(in, std::cref(c), 0.33f); if (p.vy() == 0 && p.y() < 330) break; }
        p.spawn(100, 320);
        int tx, ty;
        CHECK(!p.takeHeadHit(tx, ty), "spawn clears pending head-hit tiles");
    }

    // Stomp bounce unchanged.
    {
        Player p = settled(open, true);
        p.bounce(true);
        CHECK(p.vy() < 0, "stomp bounce still launches upward");
    }

    // Slope walking: a 45 degree ramp rising to the right starting at tile x = 10 on row 19.
    {
        auto ramp = [](int tx, int ty) {
            if (ty >= 20) return TileCollision::Solid;
            if (ty == 19 && tx >= 10 && tx < 14) return TileCollision::SlopeSteepUp;
            if (ty < 19 && tx >= 14) return TileCollision::Solid;
            return TileCollision::None;
        };
        for (int bigForm = 0; bigForm < 2; ++bigForm) {
            Player p; p.setBig(bigForm); p.spawn(100, 320);
            PlayerInput in; in.right = true;
            float best = 320;
            for (int t = 0; t < 200; ++t) { p.tick(in, ramp, 0.33f); best = std::min(best, p.y()); }
            CHECK(best < 320 - 8, bigForm ? "big Mario still walks up a slope" : "small Mario still walks up a slope");
        }
    }

    // Per style (needs data: a dir that holds Resources/GameThemes): the box is the style's ControllableObjectSmall/BigHeight
    // (fallback 16 / 32), never the drawn sprite; ducking is the fixed 14 px box and fits a one-tile gap.
    if (argc > 1) {
        namespace fs = std::filesystem;
        auto readJson = [](const fs::path& p) {
            nlohmann::json j;
            try {
                auto bytes = codec::readFile(p.string());
                std::string text = codec::isNeoarcEncrypted(bytes) ? codec::decryptNeoarcJson(bytes) : std::string(bytes.begin(), bytes.end());
                if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) text.erase(0, 3);
                j = nlohmann::json::parse(text);
            } catch (...) {}
            return j;
        };
        int styles = 0, bad = 0, tunnelsBig = 0;
        for (const std::string& dir : std::vector<std::string>(argv + 1, argv + argc)) {
            const fs::path themes = fs::path(dir) / "Resources" / "GameThemes";
            if (!fs::exists(themes)) continue;
            for (const auto& e : fs::directory_iterator(themes)) {
                if (!e.is_directory()) continue;
                const nlohmann::json ts = readJson(e.path() / "ThemeSettings.json");
                if (!ts.is_object()) continue;
                const std::string style = e.path().filename().string();
                const float small = static_cast<float>(ts.value("ControllableObjectSmallHeight", 16));
                const float big = static_cast<float>(ts.value("ControllableObjectBigHeight", 32));
                ++styles;
                Player b; b.setSmallHeight(small); b.setBigHeight(big); b.setBig(true); b.spawn(100, 320);
                Player sm; sm.setSmallHeight(small); sm.setBigHeight(big); sm.spawn(100, 320);
                World open;
                for (int i = 0; i < 3; ++i) { b.tick({}, std::cref(open), 0.33f); sm.tick({}, std::cref(open), 0.33f); }
                if (b.height() != big || sm.height() != small) { ++bad; std::printf("FAIL: %s box %.0f / %.0f != style %.0f / %.0f\n", style.c_str(), b.height(), sm.height(), big, small); }
                // Ducking: 14 px, fits a one-tile gap (floor y 320, ceiling bottom y 304); he slides in from a run.
                World gap; gap.ceilingRow = 18; gap.ceilingFromTx = 10;
                const Player q = slideIntoGap(gap, small, big, 160);
                if (q.x() < 200 || q.height() > 16.0f) { ++bad; std::printf("FAIL: %s ducked big Mario cannot enter a one-tile gap (x=%.0f h=%.0f)\n", style.c_str(), q.x(), q.height()); }
                if (big <= 32) {  // fits a two-tile gap standing
                    World gap2; gap2.ceilingRow = 17; gap2.ceilingFromTx = 10;
                    Player w; w.setSmallHeight(small); w.setBigHeight(big); w.setBig(true); w.spawn(100, 320);
                    PlayerInput rr; rr.right = true;
                    for (int t = 0; t < 200; ++t) w.tick(rr, std::cref(gap2), 0.33f);
                    if (w.x() < 200) { ++bad; std::printf("FAIL: %s big Mario cannot enter a two-tile gap (x=%.0f)\n", style.c_str(), w.x()); } else ++tunnelsBig;
                }
            }
        }
        std::printf("      %d styles checked, %d problems\n", styles, bad);
        CHECK(bad == 0 && styles > 20, "every style: box = ControllableObjectSmall/BigHeight, ducked big Mario enters a one-tile gap");
        CHECK(tunnelsBig > 10, "every style: big Mario walks into a two-tile gap");
    }

    std::printf(failures ? "%d FAILED\n" : "all hitbox tests passed\n", failures);
    return failures ? 1 : 0;
}
