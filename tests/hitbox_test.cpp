// Mario's collision box follows his form: small / big heights from the style, crouching, a worn costume's own height,
// squeezed by low ceilings; stomps and slopes still work.
// Run: build/mvr_hitbox_tests [data dir ...]   (data dirs only for the 164-costume height sweep)
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "game/player/Costume.h"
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
    TileCollision operator()(int tx, int ty) const {
        if (ty >= 20) return TileCollision::Solid;
        if (ty == ceilingRow && tx >= 0) return TileCollision::Solid;
        return TileCollision::None;
    }
};

static Player settled(const World& w, bool big, float bigH = 28, float costumeH = 0) {
    Player p;
    p.setBigHeight(bigH);
    p.setCostumeHeight(costumeH);
    p.setBig(big);
    p.spawn(100, 320);
    for (int i = 0; i < 3; ++i) p.tick({}, std::cref(w), 0.33f);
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
    CHECK(settled(open, true).height() == 28.0f, "big Mario uses the style's big height (28)");
    CHECK(settled(open, true, 32).height() == 32.0f, "big Mario in a 32 style is 32 tall");
    CHECK(settled(open, true, 29).height() == 29.0f, "big Mario in SMW is 29 tall");
    CHECK(settled(open, true, 28, 30).height() == 30.0f, "a costume 30 tall makes the box 30");
    CHECK(settled(open, false, 28, 30).height() == 16.0f, "the costume height only counts while big");

    // Crouching.
    {
        Player p = settled(open, true);
        PlayerInput d; d.down = true;
        p.tick(d, std::cref(open), 0.33f);
        CHECK(p.crouching() && p.height() == Player::kCrouchBig, "big Mario crouches to 10");
        p.tick({}, std::cref(open), 0.33f);
        CHECK(!p.crouching() && p.height() == 28.0f, "he stands up again with room");
        Player s = settled(open, false);
        s.tick(d, std::cref(open), 0.33f);
        CHECK(s.height() == Player::kCrouchSmall, "small Mario crouches to 7");
    }

    // Low ceiling: row 18 leaves exactly 16 above the floor.
    {
        World low; low.ceilingRow = 18;
        Player s = settled(low, false);
        CHECK(s.height() == 16.0f && !s.crouching(), "small Mario fits under a 16 px ceiling");
        Player b = settled(low, true);
        CHECK(b.crouching() && b.height() == Player::kCrouchBig, "growing under a low ceiling keeps him crouched");
        b.setCostumeHeight(0);
        // Ceiling removed: stands up.
        Player b2 = b;
        b2.tick({}, std::cref(open), 0.33f);
        CHECK(b2.height() == 28.0f, "and he stands once the ceiling is gone");
    }

    // A taller box bonks lower: ceiling row 16 (bottom at y = 272).
    {
        World c; c.ceilingRow = 16;
        const float small = bonkY(settled(c, false), c);
        const float big = bonkY(settled(c, true), c);
        const float tall = bonkY(settled(c, true, 28, 32), c);
        std::printf("      bonk feet y: small %.1f big %.1f tall costume %.1f\n", small, big, tall);
        CHECK(small == 272 + 16 && big == 272 + 28 && tall == 272 + 32, "head hits the ceiling at the box top for each height");
        CHECK(tall > big && big > small, "a taller character's feet stop lower under the same ceiling");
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

    // Costume sweep (needs data).
    if (argc > 1) {
        std::vector<std::string> dirs(argv + 1, argv + argc);
        int n = 0, bad = 0, lo = 99, hi = 0;
        for (int id : costume::available(dirs)) {
            costume::Sheet sh;
            if (!costume::load(dirs, id, sh)) continue;
            const float h = costume::visibleHeight(sh);
            ++n;
            if (h < 16 || h > 32) ++bad; else { lo = std::min(lo, static_cast<int>(h)); hi = std::max(hi, static_cast<int>(h)); }
        }
        std::printf("      %d costumes measured, heights %d..%d, unreadable %d\n", n, lo, hi, bad);
        CHECK(n > 100 && bad == 0, "every costume has a measured box height of 16..32");
    }
    std::printf(failures ? "%d FAILED\n" : "all hitbox tests passed\n", failures);
    return failures ? 1 : 0;
}
