// Contact rules (game/player/Contact.h) and the music choice (game/states/BgmChoice.h): stomp chains, Starman kills, combo score,
// Star duration, music resume. Run: build/mvr_contact_tests   (exit code 0 = all passed)
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "game/objects/Enemy.h"
#include "game/player/Contact.h"
#include "game/states/BgmChoice.h"

using namespace mvr;
using namespace mvr::contact;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

// One pass of the enemy loop as LevelViewer::updateEnemies runs it: returns what happened to Mario.
struct Pass { int stomps = 0, kills = 0, hurts = 0, score = 0; bool oneUp = false; };
struct Foe { bool stompable = true, immune = false, hittable = true; };
static Pass runLoop(const std::vector<Foe>& foes, bool star, bool falling, ComboCounter& combo) {
    Pass r;
    bool stomped = false;
    for (const Foe& f : foes) {
        Probe p;
        p.overlap = true;
        p.hittable = f.hittable;
        p.stompable = f.stompable;
        p.starImmune = f.immune;
        p.star = star;
        p.fallingAtStart = falling;  // captured before the loop: a bounce does not change it
        p.feetAbove = true;
        p.stompedThisTick = stomped;
        const Kind k = resolve(p);
        if (k == Kind::Stomp) { ++r.stomps; stomped = true; const Award a = combo.next(100); r.score += a.score; r.oneUp |= a.oneUp; }
        else if (k == Kind::StarKill) { ++r.kills; const Award a = combo.next(100); r.score += a.score; r.oneUp |= a.oneUp; }
        else if (k == Kind::Hurt) ++r.hurts;
    }
    return r;
}

int main() {
    // --- combo table [C] ---
    {
        ComboCounter c;
        const int want[8] = {100, 200, 400, 500, 1000, 2000, 4000, 8000};
        bool ok = true;
        for (int i = 0; i < 8; ++i) { const Award a = c.next(100); ok = ok && a.score == want[i] && !a.oneUp; }
        CHECK(ok, "combo: 100, 200, 400, 500, 1000, 2000, 4000, 8000");
        CHECK(c.next(100).oneUp, "combo: the ninth kill in a chain is a 1UP");
        c.reset();
        CHECK(c.next(100).score == 100, "combo: landing resets the chain");
        c.reset();
        CHECK(c.next(200).score == 200 && c.next(200).score == 400, "combo: a 200 base starts at the second slot");
    }
    // --- stomp chain [C gate, fix] ---
    {
        ComboCounter c;
        Pass r = runLoop({Foe{}, Foe{}}, false, true, c);
        CHECK(r.stomps == 2 && r.hurts == 0 && r.score == 300, "chain: two overlapping walkers are both stomped (100 + 200), Mario is not hurt");
        c = ComboCounter();
        r = runLoop({Foe{}, Foe{false, false, true}}, false, true, c);  // goomba then a Spiny
        CHECK(r.stomps == 1 && r.hurts == 1, "chain: a Spiny next to a stomped Goomba still hurts, exactly once");
        Probe side;
        side.overlap = true; side.fallingAtStart = false; side.feetAbove = false; side.stompedThisTick = true;
        CHECK(resolve(side) == Kind::None, "chain: a stompable walker touched after a stomp never hurts");
        side.stompedThisTick = false;
        CHECK(resolve(side) == Kind::Hurt, "side touch with no stomp hurts");
        Probe dead;
        dead.overlap = true; dead.hittable = false; dead.fallingAtStart = false;
        CHECK(resolve(dead) == Kind::None, "a stomped / kicked / dying enemy cannot hurt (vfunction167)");
    }
    // --- Starman [C duration, I kill rule] ---
    {
        ComboCounter c;
        Pass r = runLoop({Foe{}, Foe{false}, Foe{}}, true, false, c);  // Goomba, Spiny / Piranha (not stompable), Goomba
        CHECK(r.kills == 3 && r.hurts == 0 && r.score == 100 + 200 + 400, "star: every hittable enemy dies, stompable or not, combo 100/200/400");
        c = ComboCounter();
        r = runLoop({Foe{true, true}}, true, false, c);
        CHECK(r.kills == 0, "star: an immune class (Thwomp / Grinder / boss) is not killed");
        c = ComboCounter();
        r = runLoop({Foe{true, false, false}}, true, false, c);
        CHECK(r.kills == 0 && r.hurts == 0, "star: a dying enemy is ignored");
        CHECK(kStarTicks == 768 && kStarMusicEnds == 192, "star: 768 ticks, music ends with 192 left [C]");
        c = ComboCounter();
        std::vector<Foe> nine(9);
        r = runLoop(nine, true, false, c);
        CHECK(r.kills == 9 && r.oneUp, "star: nine kills in a row end in a 1UP");
        Probe off;
        off.overlap = true; off.fallingAtStart = false; off.star = false;
        CHECK(resolve(off) == Kind::Hurt, "star over: contact hurts again");
    }
    // --- kick-away speed [C] ---
    {
        Enemy e(Enemy::Kind::Goomba, 100, 160);
        e.knockAway(50);
        CHECK(std::fabs(e.vx() - 2.0f) < 0.001f, "kick-away: 2.0 px/tick away from Mario (DAT_007899f8)");
        Enemy f(Enemy::Kind::Goomba, 100, 160);
        f.knockAway(150);
        CHECK(std::fabs(f.vx() + 2.0f) < 0.001f, "kick-away: -2.0 when Mario is on the right");
    }
    // --- shell vs blocks [C v5.22]: a sliding shell bounces off any solid tile and bumps ("HitBlock"); no brick / ? / note block reaction ---
    {
        auto wallAt20 = [](int tx, int ty) { return (tx >= 20 || tx <= 0 || ty >= 10) ? TileCollision::Solid : TileCollision::None; };
        Enemy k(Enemy::Kind::GreenKoopa, 200, 160);
        k.activate();
        for (int i = 0; i < 4; ++i) k.tick(wallAt20, 0.33f);
        k.stomp(200);
        k.kick(150);  // kicked to the right
        int bumps = 0;
        float vxBefore = k.vx();
        for (int i = 0; i < 120; ++i) { k.tick(wallAt20, 0.33f); if (k.takeWallBump()) ++bumps; }
        CHECK(vxBefore > 0 && bumps >= 1 && k.state() == Enemy::State::ShellSliding, "shell: hits the tile side, bumps, keeps sliding");
        CHECK(k.vx() < 0 || bumps >= 2, "shell: reverses off the block");
        CHECK(!k.takeWallBump(), "shell: one bump event per hit");
    }
    // --- music resume: Airship level, area zone, Star, pipe, death ---
    {
        const std::string stage = "Airship", overworld = "Overworld";
        bgm::AreaTrack area;
        CHECK(bgm::loopTrack(0, area.file, stage) == "Airship", "music: the level starts on its own Theme track (Airship)");
        area.update("Zone", "zone.ogg");  // enters a 6050 zone
        CHECK(bgm::loopTrack(0, area.file, stage) == "zone.ogg", "music: a BGM Area zone plays its song");
        area.update("", "");  // walks out of the zone
        CHECK(bgm::loopTrack(0, area.file, stage) == "Airship", "music: leaving the zone puts the stage track back (BgmArea, v7.8 confirmed)");
        area.reset();  // level reload / sub-area load
        CHECK(bgm::loopTrack(0, area.file, stage) == "Airship", "music: a reload returns to the level's Theme track, never the 1-1 default");
        CHECK(bgm::loopTrack(0, area.file, stage) != overworld, "music: the style default is never chosen over the level's track");
        CHECK(bgm::loopTrack(kStarTicks, area.file, stage) == "Starman", "music: Star music while the star runs");
        CHECK(bgm::loopTrack(kStarMusicEnds, area.file, stage) == "Airship", "music: with 192 ticks left the stage track returns (Airship)");
        CHECK(bgm::loopTrack(0, area.file, stage) == "Airship", "music: after the star ends it is still Airship");
        area.update("Zone", "zone.ogg");
        CHECK(bgm::loopTrack(0, area.file, stage) == "zone.ogg", "music: back inside the zone its song plays again");
        area.update("", "");
        CHECK(bgm::loopTrack(0, area.file, stage) == "Airship", "music: after a pipe round trip / respawn outside every zone it is the stage track");
    }
    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
