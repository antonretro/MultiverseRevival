// Behaviour checks for game/objects/Enemy against the values recovered from the original.
// Run: build/mvr_tests   (exit code 0 = all passed)
#include <cmath>
#include <cstdio>
#include <string>
#include "game/objects/Enemy.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

// Room: floor at row 10 (feet y = 160) from column 1 to 29, walls at columns 0 and 30.
static TileCollision room(int tx, int ty) {
    if (tx <= 0 || tx >= 30) return TileCollision::Solid;
    if (ty == 10) return TileCollision::Solid;
    return TileCollision::None;
}
// Shelf: floor only up to column 20 (ledge at x = 336), wall on the left at column 0.
static TileCollision shelf(int tx, int ty) {
    if (tx <= 0) return TileCollision::Solid;
    if (ty == 10 && tx <= 20) return TileCollision::Solid;
    return TileCollision::None;
}

int main() {
    const float g = 0.33f;

    {
        Enemy goomba(Enemy::Kind::Goomba, 160, 160);
        goomba.activate();
        const float x0 = goomba.x();
        for (int i = 0; i < 10; ++i) goomba.tick(room, g);
        CHECK(std::fabs((x0 - goomba.x()) - 5.0f) < 0.01f, "Goomba walks left at 0.5 px/tick (original)");
        CHECK(goomba.y() == 160, "Goomba stays on the floor");
        CHECK(goomba.stomp(150), "Stomping a Goomba bounces Mario");
        CHECK(goomba.state() == Enemy::State::Squashed, "Stomped Goomba is squashed");
        CHECK(!goomba.harmful(), "Squashed Goomba is harmless");
        for (int i = 0; i < 40; ++i) goomba.tick(room, g);
        CHECK(goomba.state() == Enemy::State::Gone, "Squashed Goomba disappears");
    }
    {
        Enemy koopa(Enemy::Kind::GreenKoopa, 160, 160);
        koopa.activate();
        koopa.stomp(150);
        CHECK(koopa.state() == Enemy::State::Shell, "Stomped Koopa becomes a shell");
        CHECK(!koopa.harmful(), "Resting shell is harmless");
        koopa.kick(150);
        CHECK(koopa.state() == Enemy::State::ShellSliding && std::fabs(koopa.vx() - 3.3f) < 0.001f,
              "Kicked shell slides away at 3.3 px/tick (original)");
        CHECK(!koopa.harmful(), "Freshly kicked shell can't hurt the kicker");
        for (int i = 0; i < 12; ++i) koopa.tick(room, g);
        CHECK(koopa.harmful(), "Sliding shell becomes harmful after the grace period");
        for (int i = 0; i < 120; ++i) koopa.tick(room, g);  // 160 -> right wall at 472 takes ~95 ticks
        CHECK(koopa.vx() < 0, "Sliding shell bounces off the wall");
        koopa.stomp(koopa.x() - 10);
        CHECK(koopa.state() == Enemy::State::Shell && koopa.vx() == 0, "Stomping a sliding shell stops it");
    }
    {
        // Red Koopa from x = 320 walks left to the wall (~600 ticks), turns, walks back and must stop at the ledge.
        Enemy red(Enemy::Kind::RedKoopa, 320, 160);
        red.activate();
        bool turned = false;
        float maxX = -1e9f;
        for (int i = 0; i < 1400; ++i) {
            red.tick(shelf, g);
            if (red.vx() > 0) turned = true;
            maxX = std::fmax(maxX, red.x());
        }
        CHECK(turned, "Red Koopa turns around at a wall");
        CHECK(maxX <= 336.0f + 0.01f && red.y() == 160, "Red Koopa turns at the ledge instead of walking off");
    }
    {
        Enemy green(Enemy::Kind::GreenKoopa, 320, 160);
        green.activate();
        green.setLevelBottom(1000);
        for (int i = 0; i < 1400; ++i) green.tick(shelf, g);
        CHECK(green.y() > 160, "Green Koopa walks off ledges");
    }
    {
        Enemy goomba(Enemy::Kind::Goomba, 100, 160);
        goomba.activate();
        goomba.setLevelBottom(256);
        goomba.knockAway(200);
        CHECK(goomba.state() == Enemy::State::KnockedAway && goomba.flipY(), "Knocked-away enemy flips upside down");
        for (int i = 0; i < 400; ++i) goomba.tick(room, g);
        CHECK(goomba.state() == Enemy::State::Gone, "Knocked-away enemy falls out of the level");
    }

    {
        Enemy spiny(Enemy::Kind::Spiny, 160, 160);
        spiny.activate();
        CHECK(!spiny.stomp(150) && spiny.state() == Enemy::State::Walk, "Spiny can't be stomped");
        CHECK(spiny.harmful(), "Spiny hurts Mario");
    }
    {
        Enemy buzzy(Enemy::Kind::Buzzy, 160, 160);
        buzzy.activate();
        CHECK(!buzzy.fireproof(), "Walking Buzzy Beetle can be burned");
        buzzy.stomp(150);
        CHECK(buzzy.state() == Enemy::State::Shell && buzzy.fireproof(), "Buzzy shell ignores fireballs");
    }
    {
        Enemy bill(Enemy::Kind::BulletBill, 300, 100);
        bill.activate(100);  // Mario to the left
        const float x0 = bill.x();
        for (int i = 0; i < 10; ++i) bill.tick(room, g);
        CHECK(std::fabs((x0 - bill.x()) - 15.0f) < 0.01f && bill.y() == 100, "Bullet Bill flies straight toward Mario at 1.5 px/tick (original)");
        CHECK(bill.stomp(300) && bill.state() == Enemy::State::KnockedAway, "Stomping a Bullet Bill knocks it down");
    }
    {
        Enemy piranha(Enemy::Kind::Piranha, 100, 160);
        piranha.activate();
        CHECK(!piranha.harmful(), "Piranha starts hidden inside the pipe");
        float minY = 1e9f;
        for (int i = 0; i < 90; ++i) { piranha.tick(room, g, 1000); minY = std::fmin(minY, piranha.y()); }
        CHECK(std::fabs(minY - 160) < 0.01f && piranha.harmful(), "Piranha rises fully out (0.5 px/tick) in the first half of its cycle");
        for (int i = 0; i < 90; ++i) piranha.tick(room, g, 1000);
        CHECK(!piranha.harmful(), "Piranha is back inside after the 180-tick cycle (original)");
        Enemy shy(Enemy::Kind::Piranha, 100, 160);
        shy.activate();
        for (int i = 0; i < 90; ++i) shy.tick(room, g, 105);  // Mario right next to the pipe
        CHECK(!shy.harmful(), "Piranha stays hidden while Mario stands beside the pipe");
    }
    {
        // Frame numbers from the original frame functions (same for EnemySpriteVersion 1 and 2).
        Enemy bill(Enemy::Kind::BulletBill, 100, 160);
        CHECK(bill.frame(0) == 85, "Bullet Bill is frame 85 (BulletBill::vfunction223 returns 0x55)");
        Enemy gal(Enemy::Kind::Goomba, 100, 160);
        gal.setType(3043);
        CHECK(gal.frame(0) == 168 && gal.frame(16) == 169, "Galoomba walks on 168/169, every 16 ticks");
        gal.stomp(90);
        CHECK(gal.state() == Enemy::State::Shell && gal.flipY() && gal.frame(0) == 170 && gal.frame(16) == 170,
              "Stunned Galoomba: 170 (then 171 after 30 ticks of its stun clock), upside down (Demo 2.1 FUN_004943c0)");
        Enemy goomba(Enemy::Kind::Goomba, 100, 160);
        CHECK(goomba.frame(0) == 0 && goomba.frame(8) == 0 && goomba.frame(16) == 1, "Goomba steps every 16 ticks");
        Enemy koopa(Enemy::Kind::GreenKoopa, 100, 160);
        CHECK(koopa.frame(0) == 5 && koopa.frame(8) == 6, "Koopa walks on 5/6 every 8 ticks");
        koopa.stomp(90);
        CHECK(koopa.frame(0) == 7, "Resting green shell is frame 7");
        koopa.kick(90);
        CHECK(koopa.frame(0) == 9 && koopa.frame(9) == 12, "Kicked green shell spins 9..12");
        Enemy muncher(Enemy::Kind::Piranha, 100, 160);
        muncher.setType(3020);
        CHECK(muncher.frame(0) == 51, "Muncher is 51/52");
        CHECK(Enemy::sheetKey(3001) && std::string(Enemy::sheetKey(3001)) == "E_Goomba" && !Enemy::sheetKey(3009),
              "E_ sheet keys from the skin table (aliases have none)");
        CHECK(Enemy::sheetKey(3025) && std::string(Enemy::sheetKey(3025)) == "E_DryBone",
              "Dry Bones uses E_DryBone (Demo 2.1 skin table 0xbd1), not E_DryBones");
        CHECK(Enemy::sheetKey(3051) && std::string(Enemy::sheetKey(3051)) == "E_PiranhaPlant" && Enemy::sheetKey(3084) &&
                  std::string(Enemy::sheetKey(3084)) == "E_PiranhaPlant",
              "Aggressive / Jumping Piranha draw from the plain plant's E_PiranhaPlant (Demo 2.1 ctor type word 0xbbb)");
        bool animated = false;
        CHECK(std::string(koopa.animation(animated)) == "ShellSpin" && animated, "Kicked shell plays ShellSpin");
    }

    {
        // Facing: every enemy sheet faces right and is mirrored while the enemy faces left (the original draws with the
        // facing flag as "flip", enemies start facing left). Walking right = not mirrored, left = mirrored.
        const Enemy::Kind kinds[] = {Enemy::Kind::Goomba, Enemy::Kind::GreenKoopa, Enemy::Kind::RedKoopa, Enemy::Kind::Buzzy,
                                     Enemy::Kind::Spiny, Enemy::Kind::BulletBill};
        const char* names[] = {"Goomba", "Koopa", "Red Koopa", "Buzzy Beetle", "Spiny", "Bullet Bill"};
        for (int i = 0; i < 6; ++i) {
            Enemy e(kinds[i], 160, 160);
            e.activate();
            e.tick(room, g);
            CHECK(e.flipX() == (e.vx() < 0), (std::string(names[i]) + ": mirrored exactly while heading left").c_str());
            e.launch(0.5f);
            e.tick(room, g);
            CHECK(e.vx() > 0 && !e.flipX(), (std::string(names[i]) + " heading right: drawn as the sheet is (facing right)").c_str());
            e.launch(-0.5f);
            e.tick(room, g);
            CHECK(e.flipX(), (std::string(names[i]) + " heading left: mirrored").c_str());
        }
        Enemy shell(Enemy::Kind::GreenKoopa, 160, 160);
        shell.activate();
        shell.launch(0.5f);
        shell.tick(room, g);
        shell.stomp(150);
        shell.tick(room, g);
        CHECK(shell.vx() == 0 && !shell.flipX(), "A resting shell keeps its last facing (right)");
    }

    {  // Galoomba (b55-enemies): a stomp stuns it upside down for ~5.3 s (320 ticks), it is not removed, then it walks again
        Enemy g3(Enemy::Kind::Goomba, 160, 160);
        g3.setType(3043);
        g3.activate();
        CHECK(g3.stomp(150), "Stomping a Galoomba bounces Mario");
        CHECK(g3.state() == Enemy::State::Shell && g3.flipY() && !g3.harmful(), "Stomped Galoomba lies upside down, harmless");
        for (int i = 0; i < 300; ++i) g3.tick(room, g);
        CHECK(g3.state() == Enemy::State::Shell, "Stunned Galoomba is still there after 5 s");
        for (int i = 0; i < 30; ++i) g3.tick(room, g);
        CHECK(g3.state() == Enemy::State::Walk && !g3.flipY() && g3.harmful(), "Galoomba gets up and walks again");
        Enemy plain(Enemy::Kind::Goomba, 160, 160);
        plain.activate();
        plain.stomp(150);
        CHECK(plain.state() == Enemy::State::Squashed, "A plain Goomba still squashes");
    }
    {
        // Boxed in: a one-block-wide gap (column 10 between walls at 9 and 11). The original flips on every wall contact with no
        // cool-down; Revival stands still after the second hit within 12 ticks instead of flipping the sprite every few ticks.
        auto gap = [](int tx, int ty) {
            if (tx == 9 || tx == 11) return TileCollision::Solid;
            if (ty == 10 && tx >= 0 && tx <= 20) return TileCollision::Solid;
            return TileCollision::None;
        };
        Enemy koopa(Enemy::Kind::GreenKoopa, 168, 160);
        koopa.activate();
        int flips = 0, early = 0;
        bool last = koopa.flipX();
        for (int i = 0; i < 100; ++i) {
            koopa.tick(gap, g);
            if (koopa.flipX() != last) { ++flips; last = koopa.flipX(); }
            if (i == 59) early = flips;
        }
        CHECK(early <= 2, "Boxed-in Koopa (1-block gap): at most 2 sprite flips in the first second (no jitter)");
        CHECK(flips <= 3 && koopa.vx() == 0.0f, "Boxed-in Koopa stands still after bouncing off both walls");
        Enemy open(Enemy::Kind::GreenKoopa, 168, 160);
        open.activate();
        int openFlips = 0;
        bool lastOpen = open.flipX();
        for (int i = 0; i < 400; ++i) {
            open.tick(room, g);
            if (open.flipX() != lastOpen) { ++openFlips; lastOpen = open.flipX(); }
        }
        CHECK(openFlips >= 1 && open.vx() != 0.0f, "A Koopa in an open corridor still turns at walls and keeps walking");
    }

    {
        // Walkers turn on each other (7.8 GameObjectBase::vfunction224): two red Koopas walking at each other in the room.
        // The left one starts at x 40 walking left, bounces off the wall, and meets the right one (x 120, walking left).
        std::vector<Enemy> list;
        list.emplace_back(Enemy::Kind::RedKoopa, 40, 160);
        list.emplace_back(Enemy::Kind::RedKoopa, 120, 160);
        for (Enemy& e : list) e.activate();
        float minGap = 1e9f;
        bool aTurnedBack = false;
        for (int i = 0; i < 300; ++i) {
            for (Enemy& e : list) e.tick(room, g);
            turnWalkersOnEnemies(list);
            minGap = std::min(minGap, list[1].x() - list[0].x());
            if (i > 60 && list[0].vx() < 0) aTurnedBack = true;
        }
        CHECK(minGap > 10.0f && minGap < 16.0f, "Meeting walkers turn when their boxes touch (never overlap into one sprite)");
        CHECK(aTurnedBack && list[0].x() < list[1].x(), "Both walk apart again and keep their order");
        // Standing on another enemy is not a bump: feet less than 1.1 px into its box.
        Enemy low(Enemy::Kind::Goomba, 100, 160), top(Enemy::Kind::Goomba, 104, 160 - low.height() + 1.0f);
        low.activate();
        top.activate();
        CHECK(!top.enemyAhead(low), "A walker standing on another enemy does not turn on it (depth < 1.1)");
        Enemy left(Enemy::Kind::Goomba, 96, 160);
        left.activate();  // walks left: an enemy on its right (behind it) does not turn it
        Enemy right(Enemy::Kind::Goomba, 106, 160);
        right.activate();
        CHECK(!left.enemyAhead(right) && right.enemyAhead(left), "Only the enemy ahead in the walking direction counts");
        // A bubbled enemy and a thrown ice block fly through: walkers do not turn on them.
        Enemy bubbled(Enemy::Kind::Goomba, 96, 160);
        bubbled.activate();
        bubbled.setBubbled(true);
        CHECK(!right.enemyAhead(bubbled), "A walker does not turn on an enemy in a bubble");
        Enemy ice(Enemy::Kind::Goomba, 96, 160);
        ice.activate();
        ice.freeze(600);
        CHECK(right.enemyAhead(ice), "An enemy frozen where it stands still turns a walker");
        ice.throwIce(true, false);
        CHECK(ice.iceThrown() && !right.enemyAhead(ice), "A thrown ice block does not turn a walker");
    }

    {
        // Sideways Piranha Plants (Direction 1 right / 3 left, Demo 2.1 +0x160): they come out of the wall beside them and go
        // back into it, so hidden they sit wholly behind the wall face (X -+ 8), never in the open air under a block.
        Enemy right(Enemy::Kind::Piranha, 104, 120), left(Enemy::Kind::Piranha, 104, 120), up(Enemy::Kind::Piranha, 104, 120);
        right.setPiranhaDirection(1);
        left.setPiranhaDirection(3);
        for (Enemy* p : {&right, &left, &up}) { p->setType(3003); p->activate(); }
        CHECK(right.sidePiranha() && left.sidePiranha() && !up.sidePiranha(), "Direction 1 / 3 are sideways plants, 0 is upright");
        CHECK(right.sideAngle() == 90.0 && left.sideAngle() == -90.0, "Turned 90 (head right) / -90 (head left) as FUN_0046da80");
        // Starts hidden (sink 26): the plant's right edge (middle + 12) is behind the wall face at 96.
        CHECK(right.x() + 12.0f <= 96.0f + 0.01f && left.x() - 12.0f >= 112.0f - 0.01f, "Hidden sideways plants are inside their wall");
        CHECK(right.y() == 128.0f && right.height() == 16.0f, "A sideways plant is one row tall, centred on Y");
        float maxRight = -1e9f;
        for (int i = 0; i < 180; ++i) { right.tick(room, g, 1000.0f); maxRight = std::max(maxRight, right.x() + 12.0f); }
        CHECK(std::fabs(maxRight - 120.0f) < 0.6f, "Fully out it reaches 24 px from the wall face (96 -> 120)");
    }

    {
        // Hidden plants sit wholly inside the solid they come out of, every Direction (Beta 6 #45, "Revamped Mario Land 2"
        // Sub1 Enemy[1]: a Direction 2 plant at Y 96 under a ceiling ending at y 80 hung into the open air while hidden).
        // Placed at (104, 120): 0 on a pipe top at y 120, 1 beside a wall ending at x 96, 2 under a ceiling ending at y 104,
        // 3 beside a wall starting at x 112.
        auto solidFor = [](int dir) {
            return [dir](float px, float py) {
                switch (dir) {
                    case 1: return px <= 96.0f;
                    case 2: return py <= 104.0f;
                    case 3: return px >= 112.0f;
                    default: return py >= 120.0f;
                }
            };
        };
        for (int dir = 0; dir < 4; ++dir) {
            Enemy p(Enemy::Kind::Piranha, 104, 120);
            p.setPiranhaDirection(dir);
            p.setType(3003);
            p.activate();
            const auto solid = solidFor(dir);
            auto inside = [&](const Enemy::Box& b) { return solid(b.l, b.t) && solid(b.r, b.t) && solid(b.l, b.b) && solid(b.r, b.b); };
            char what[96];
            std::snprintf(what, sizeof what, "Direction %d: hidden, its box is wholly inside the solid and nothing is out", dir);
            CHECK(inside(p.box()) && p.piranhaOutBox().empty() && p.behindScenery(), what);
            bool everInsideWhenHidden = true, cameOut = false;
            for (int i = 0; i < 360; ++i) {
                p.tick(room, g, 1000.0f);
                if (p.piranhaSink() >= 24.0f && !inside(p.box())) everInsideWhenHidden = false;
                if (p.piranhaSink() <= 0.0f) cameOut = true;
            }
            std::snprintf(what, sizeof what, "Direction %d: every hidden moment of two cycles stays inside the solid", dir);
            CHECK(everInsideWhenHidden && cameOut, what);
        }
        Enemy ceil(Enemy::Kind::Piranha, 104, 96);
        ceil.setPiranhaDirection(2);
        ceil.setType(3003);
        ceil.activate();
        for (int i = 0; i < 80; ++i) ceil.tick(room, g, 1000.0f);
        const Enemy::Box b = ceil.box();
        CHECK(ceil.piranhaSink() == 0.0f && b.t == 72.0f && b.b == 96.0f, "Direction 2 fully out: the upright box Y-24..Y (FUN_0046da80 turns the picture inside it)");
        CHECK(ceil.piranhaAngle() == 180.0, "Direction 2 is a real 180 turn, not a mirror");
        CHECK(!ceil.behindScenery(), "Fully out: drawn in front of the tiles (46, FUN_0046d530)");
        ceil.tick(room, g, 1000.0f);
        for (int i = 0; i < 20; ++i) ceil.tick(room, g, 1000.0f);
        bool behindWhileMoving = true;
        for (int i = 0; i < 100; ++i) {
            ceil.tick(room, g, 1000.0f);
            if (ceil.piranhaSink() > 0.0f && !ceil.behindScenery()) behindWhileMoving = false;
        }
        CHECK(behindWhileMoving, "Moving in / out: drawn behind the tiles (32)");
    }

    {
        // Sideways plants: the contact box is the drawn 24 x 16, and what is out of the wall (Yoshi's tongue reach) runs along x.
        Enemy right(Enemy::Kind::Piranha, 104, 120), left(Enemy::Kind::Piranha, 104, 120);
        right.setPiranhaDirection(1);
        left.setPiranhaDirection(3);
        for (Enemy* p : {&right, &left}) { p->setType(3003); p->activate(); }
        for (int i = 0; i < 80; ++i) { right.tick(room, g, 1000.0f); left.tick(room, g, 1000.0f); }
        const Enemy::Box rb = right.box(), lb = left.box();
        CHECK(rb.r - rb.l == 24.0f && rb.b - rb.t == 16.0f && lb.r - lb.l == 24.0f, "Sideways plant box is 24 wide, 16 tall (as drawn)");
        const Enemy::Box ro = right.piranhaOutBox(), lo = left.piranhaOutBox();
        CHECK(ro.l == 96.0f && ro.r == 120.0f && lo.l == 88.0f && lo.r == 112.0f, "Fully out: the whole 24 px out of the wall face");
        for (int i = 0; i < 110; ++i) right.tick(room, g, 1000.0f);  // going back in
        const Enemy::Box half = right.piranhaOutBox();
        CHECK(half.empty() || (half.l == 96.0f && half.r - half.l < 24.0f), "Going in: only the part right of the wall face is out");

        // Mario beside the "pipe" keeps a hidden plant in: across its axis (y for a sideways plant, x for upright).
        Enemy side(Enemy::Kind::Piranha, 104, 120), sideFar(Enemy::Kind::Piranha, 104, 120);
        side.setPiranhaDirection(1);
        sideFar.setPiranhaDirection(1);
        for (Enemy* p : {&side, &sideFar}) { p->setType(3003); p->activate(); }
        float sideMin = 1e9f, farMin = 1e9f;
        for (int i = 0; i < 180; ++i) {
            side.tick(room, g, 104.0f, 128.0f);        // level with its row, some way out from the wall
            sideFar.tick(room, g, 104.0f, 40.0f);      // same x, far above: not beside it
            sideMin = std::min(sideMin, side.piranhaSink());
            farMin = std::min(farMin, sideFar.piranhaSink());
        }
        CHECK(sideMin >= 24.0f && farMin == 0.0f, "Sideways plant stays in while Mario is level with its row, not when he is just above in x");
        // Level with its row but far along the floor (review): not beside the wall, so it still comes out.
        Enemy sideAway(Enemy::Kind::Piranha, 104, 120);
        sideAway.setPiranhaDirection(1);
        sideAway.setType(3003);
        sideAway.activate();
        float awayMin = 1e9f;
        for (int i = 0; i < 180; ++i) {
            sideAway.tick(room, g, 400.0f, 128.0f);
            awayMin = std::min(awayMin, sideAway.piranhaSink());
        }
        CHECK(awayMin == 0.0f, "Sideways plant still comes out while Mario walks the same floor far from its wall");

        // Knocked away, a sideways plant starts falling from where it was drawn.
        Enemy pop(Enemy::Kind::Piranha, 104, 120);
        pop.setPiranhaDirection(1);
        pop.setType(3003);
        pop.activate();
        for (int i = 0; i < 80; ++i) pop.tick(room, g, 1000.0f);
        const float drawnX = pop.x(), drawnY = pop.y();
        pop.knockAway(0.0f);
        CHECK(pop.x() == drawnX && pop.y() == drawnY, "A knocked-away sideways plant pops from its drawn position");
    }

    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
