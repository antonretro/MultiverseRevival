// Behaviour checks for game/objects/Enemy against the values recovered from the original.
// Run: build/mvr_tests   (exit code 0 = all passed)
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "game/objects/Enemy.h"
#include "game/objects/Fireball.h"
#include "game/objects/ExtendedEnemies.h"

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
    {
        Enemy crab(Enemy::Kind::Goomba, 150, 160);
        crab.setType(3991);
        crab.activate();
        crab.tick(room, 0.33f);
        const float speed = crab.walkSpeed();
        CHECK(crab.stomp(150) && crab.angryCrab() && crab.walkSpeed() > speed, "First hit enrages Sidestepper");
        CHECK(crab.stomp(150) && crab.state() == Enemy::State::Squashed, "Second hit defeats Sidestepper");
        auto ball = Fireball::superBall(474, 152, 1);
        ball.tick(room, 0.33f);
        CHECK(ball.alive() && ball.vx() < 0, "Super Ball bounces from a wall");
        for (int i = 1; i < 180; ++i) ball.tick(room, 0.33f);
        CHECK(!ball.alive(), "Ricochets expire even in a closed room");
    }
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
        CHECK(buzzy.fireproof(), "Walking Buzzy Beetle ignores fireballs too (2.1 FUN_00478690 has no kind 2, row 172)");
        CHECK(!buzzy.roadmapTough(), "World map: a walking Buzzy can still be eaten / slid into (old rule kept)");
        Enemy spinyF(Enemy::Kind::Spiny, 200, 160);
        CHECK(!spinyF.fireproof(), "Spiny burns (2.1 table takes kind 2)");
        buzzy.stomp(150);
        CHECK(buzzy.state() == Enemy::State::Shell && buzzy.fireproof(), "Buzzy shell ignores fireballs");
        CHECK(buzzy.roadmapTough(), "World map: a Buzzy shell is tough");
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
        // Demo 2.1's cycle (GroundBody.h PlantCycle [C]): out for 60 ticks, in for 120, out for 120, in for 120, ...
        const auto run = [&](Enemy& p, int n, float marioX = 1000.0f) { for (int i = 0; i < n; ++i) p.tick(room, g, marioX); };
        CHECK(piranha.harmful() && piranha.y() == 160.0f, "Piranha starts out, standing on its pipe");
        run(piranha, 60);
        CHECK(piranha.piranhaSink() == 0.0f, "Piranha stands out for 60 ticks");
        run(piranha, 60);
        CHECK(!piranha.harmful() && piranha.piranhaSink() == 30.0f, "Piranha goes 30 px down at 0.5 px a tick");
        run(piranha, 60);
        CHECK(!piranha.harmful(), "Piranha waits until tick 120 of going in");
        run(piranha, 60);
        CHECK(piranha.harmful() && piranha.piranhaSink() == 0.0f, "Piranha is out again 60 ticks later");
        run(piranha, 120);
        CHECK(!piranha.harmful(), "Piranha goes back in after its 120 ticks out");
        Enemy shy(Enemy::Kind::Piranha, 100, 160);
        shy.activate();
        run(shy, 600, 124.0f);  // Mario right next to the pipe
        CHECK(!shy.harmful(), "Piranha stays in while Mario is within 25 px of the pipe");
        run(shy, 61, 126.0f);
        CHECK(shy.harmful(), "Piranha comes out again once he is further away");

        // Off a pipe (FUN_0046ba60 [C]): out for good; without a floor it falls. Placed on the ground it used to sink into it.
        Enemy ground(Enemy::Kind::Piranha, 100, 100);
        ground.setType(3020);
        ground.activate();
        ground.setInPipe(false);
        bool everIn = false;
        for (int i = 0; i < 500; ++i) { run(ground, 1); everIn = everIn || ground.piranhaSink() > 0.0f; }
        CHECK(!everIn && ground.harmful() && ground.y() == 160.0f, "Muncher off a pipe: falls to the floor and never goes in");

        // The Fire Piranha spits at tick 91 of every 180 it stands (FUN_0046c060 [C]).
        Enemy fire(Enemy::Kind::Piranha, 100, 160);
        fire.setType(3026);
        fire.activate();
        fire.setInPipe(false);
        int shots = 0, first = 0;
        Enemy::Shot sh, nearShot;
        for (int i = 1; i <= 540; ++i) {
            fire.tick(room, g, i <= 180 ? 130.0f : 300.0f, i <= 180 ? 160.0f : 60.0f);
            if (Enemy::Shot now; fire.takeShot(now)) { if (++shots == 1) { first = i; nearShot = now; } sh = now; }
        }
        CHECK(shots == 3 && first == 91, "Fire Piranha: one fireball every 180 ticks, the first at 91");
        CHECK(nearShot.vx == 1.0f && nearShot.vy == 1.0f && nearShot.y == 148.0f, "Fire Piranha: Mario near and below: 1 px a tick right and down");
        CHECK(sh.vx == 1.25f && sh.vy == -0.75f, "Fire Piranha: Mario far and above: 1.25 right, 0.75 up");
        Fireball ball = Fireball::straight(100, 100, 1.0f, 1.0f);
        for (int i = 0; i < 20; ++i) ball.tick(room, g);
        CHECK(ball.x() == 120.0f && ball.y() == 120.0f, "Its fireball flies straight, no gravity");
        for (int i = 0; i < 60; ++i) ball.tick(room, g);
        CHECK(!ball.alive(), "and is gone when it hits the floor");
        // From a pipe (columns 22-23, mouth at y 144) at Mario far off and below: it clears the rim of its own pipe.
        const auto onPipe = [](int tx, int ty) { return (tx == 22 || tx == 23) && ty >= 9 ? TileCollision::Solid : TileCollision::None; };
        for (const float side : {-1.0f, 1.0f}) {
            Fireball out = Fireball::straight(368, 132, 1.25f * side, 0.75f);
            for (int i = 0; i < 60; ++i) out.tick(onPipe, g);
            CHECK(out.alive(), "Fire Piranha: the far shot clears its own pipe");
        }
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
        CHECK(std::string(Enemy::sheetKey(3051)) == "E_AggressivePiranhaPlant" && std::string(Enemy::spareSheetKey(3051)) == "E_PiranhaPlant" &&
                  std::string(Enemy::spareSheetKey(3084)) == "E_PiranhaPlant" && std::string(Enemy::sheetKey(3078)) == "E_HeavyFireBros" &&
                  std::string(Enemy::spareSheetKey(3078)) == "E_SledgeBros" && !Enemy::spareSheetKey(3001),
              "Enemies with a sheet of their own use it, and the plain one where a style has none");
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
        for (Enemy* p : {&right, &left}) for (int i = 0; i < 125; ++i) p->tick(room, g, 1000.0f);  // out 60 ticks, then in
        // Hidden: the plant's right edge (middle + 12) is behind the wall face at 96.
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
            for (int i = 0; i < 125; ++i) p.tick(room, g, 1000.0f);  // out 60 ticks, then in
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
        for (int i = 0; i < 255; ++i) ceil.tick(room, g, 1000.0f);  // in at 60, out again from 180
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
        for (int i = 0; i < 255; ++i) { right.tick(room, g, 1000.0f); left.tick(room, g, 1000.0f); }  // in at 60, out from 180
        const Enemy::Box rb = right.box(), lb = left.box();
        CHECK(rb.r - rb.l == 24.0f && rb.b - rb.t == 16.0f && lb.r - lb.l == 24.0f, "Sideways plant box is 24 wide, 16 tall (as drawn)");
        const Enemy::Box ro = right.piranhaOutBox(), lo = left.piranhaOutBox();
        CHECK(ro.l == 96.0f && ro.r == 120.0f && lo.l == 88.0f && lo.r == 112.0f, "Fully out: the whole 24 px out of the wall face");
        for (int i = 0; i < 65; ++i) right.tick(room, g, 1000.0f);  // going back in (from 300 on)
        const Enemy::Box half = right.piranhaOutBox();
        CHECK(half.empty() || (half.l == 96.0f && half.r - half.l < 24.0f), "Going in: only the part right of the wall face is out");

        // Mario's place never keeps a sideways plant in (FUN_0046c950 returns 26 > 25 for Direction 1..3 [C]).
        Enemy side(Enemy::Kind::Piranha, 104, 120);
        side.setPiranhaDirection(1);
        side.setType(3003);
        side.activate();
        for (int i = 0; i < 245; ++i) side.tick(room, g, 104.0f, 128.0f);
        CHECK(side.piranhaSink() == 0.0f, "Sideways plant comes out also while Mario is level with it");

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

    {
        // Demo 2.1 walker-vs-walker rule (FUN_0056c470, read from the exe): only the walker's OWN direction counts.
        std::vector<Enemy> pair;
        pair.emplace_back(Enemy::Kind::Goomba, 100, 160);  // front
        pair.emplace_back(Enemy::Kind::Goomba, 108, 160);  // rear, 8 px behind; both walk left
        for (Enemy& e : pair) e.activate();
        turnWalkersOnEnemies(pair);
        CHECK(pair[0].vx() < 0 && pair[1].vx() > 0, "2.1: two walkers going the same way 8 px apart: the rear one turns, the front walks on");
        // Spiny and Buzzy Beetle share the Koopa walk state (FUN_00467300 -> slot 0x498): they turn on an enemy ahead too.
        for (Enemy::Kind k : {Enemy::Kind::Spiny, Enemy::Kind::Buzzy}) {
            std::vector<Enemy> l;
            l.emplace_back(Enemy::Kind::Goomba, 100, 160);
            l.emplace_back(k, 110, 160);
            for (Enemy& e : l) e.activate();
            turnWalkersOnEnemies(l);
            CHECK(l[1].vx() > 0 && l[0].vx() < 0, k == Enemy::Kind::Spiny ? "2.1: a Spiny turns on a Goomba ahead" : "2.1: a Buzzy Beetle turns on a Goomba ahead");
        }
        // Slot 0x454: the Muncher (3020) is a body, a Piranha Plant (3003) and a Bullet Bill are not.
        Enemy muncher(Enemy::Kind::Piranha, 96, 160), plant(Enemy::Kind::Piranha, 96, 160), bill(Enemy::Kind::BulletBill, 96, 150);
        muncher.setType(3020);
        plant.setType(3003);
        for (Enemy* e : {&muncher, &plant, &bill}) e->activate();
        CHECK(muncher.bumpable() && !plant.bumpable() && !bill.bumpable(), "2.1 slot 0x454: Muncher is a body; Piranha Plant and Bullet Bill are not");
    }

    {
        // Across classes (Beta 6 "Goombrat walks through Rex"): Goombrat's walk state FUN_00465290 and Rex's FUN_004ac240 both
        // call slot 0x498, and Rex's 0x454 says yes [C 2.1]. A Rex bounces off the left wall and walks back into a Goombrat.
        auto solid = [](int tx, int ty) { return room(tx, ty) == TileCollision::Solid; };
        RexEnemy rex(40, 160);          // walks left, turns at the wall
        VariantEnemy brat(3060, 120, 160);  // walks left
        std::vector<WalkerBody> b;
        float minGap = 1e9f;
        bool bratTurned = false, rexTurned = false;
        for (int i = 0; i < 300; ++i) {
            rex.tick(solid, 400.0f);
            brat.tick(solid, 400.0f);
            b.clear();
            b.push_back({rex.x(), rex.y(), rex.bodyHalfWidth(), rex.bodyHeight(), rex.vx(), !rex.defeated(), !rex.defeated(), false});
            b.push_back({brat.x, brat.y, brat.halfWidth(), brat.boxHeight(), brat.faceLeft() ? -brat.walkSpeed() : brat.walkSpeed(),
                         brat.walking(), brat.walking(), false});
            decideWalkerTurns(b);
            if (b[0].turn) { rex.turnFromEnemy(); rexTurned = true; }
            if (b[1].turn) { brat.turnFromEnemy(); bratTurned = true; }
            if (i > 20) minGap = std::min(minGap, brat.x - rex.x());
        }
        CHECK(rexTurned && bratTurned, "Goombrat and Rex turn when they meet (they used to walk through each other)");
        CHECK(minGap > 10.0f, "Goombrat and Rex never overlap into one sprite");
        CHECK(rex.x() < brat.x, "Rex and Goombrat keep their order");
    }
    {
        // Compare the crowded-level path to the direct rule, including equal
        // positions, mixed widths, inactive entries and reused scratch storage.
        std::vector<size_t> order;
        unsigned seed = 37;
        auto roll = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
        bool same = true;
        for (int n : {0, 1, 31, 32, 33, 80, 512, 40, 2}) {
            for (int trial = 0; trial < 20; ++trial) {
                std::vector<WalkerBody> bodies;
                for (int i = 0; i < n; ++i) {
                    const float x = static_cast<float>(roll() % (trial % 2 ? 64 : 2048));
                    bodies.push_back({x, static_cast<float>(roll() % 80), 4.f + roll() % 16, 8.f + roll() % 32,
                                      static_cast<float>(roll() % 3) - 1, roll() % 3 != 0, roll() % 2 != 0, true});
                }
                auto reference = bodies;
                decideWalkerTurns(reference);
                decideWalkerTurns(bodies, order);
                for (size_t i = 0; i < bodies.size(); ++i)
                    same &= bodies[i].turn == reference[i].turn && bodies[i].x == reference[i].x;
            }
        }
        CHECK(same, "GH-37: sorted neighbour checks preserve every walker decision and the original list order");
    }

    {
        // Winged (Enemy.h setWinged), Demo 2.1 numbers [C]. Paragoomba: hops -1, -1, then -3 and turns to face Mario.
        Enemy pg(Enemy::Kind::Goomba, 160, 160);
        pg.setWinged(true);
        pg.activate();
        std::vector<float> hops;
        bool wasStanding = false;
        float vxAfterBig = 0;
        for (int i = 0; i < 400 && hops.size() < 7; ++i) {
            pg.tick(room, g, 400.0f);  // Mario to the right
            if (wasStanding && pg.vy() < 0) {
                hops.push_back(pg.vy() - g);  // the hop speed (gravity is added the same tick)
                if (hops.size() == 4) vxAfterBig = pg.vx();  // the landing after the first big hop
            }
            wasStanding = pg.standing();
        }
        CHECK(hops.size() >= 6 && std::fabs(hops[0] + 1.0f) < 0.01f && std::fabs(hops[1] + 1.0f) < 0.01f &&
                  std::fabs(hops[2] + 3.0f) < 0.01f && std::fabs(hops[3] + 1.0f) < 0.01f && std::fabs(hops[5] + 3.0f) < 0.01f,
              "Paragoomba hops vy -1.0, -1.0, -3.0, repeating (2.1 FUN_00463ca0 state 7)");
        CHECK(vxAfterBig > 0, "Paragoomba: after its big hop it lands facing Mario (to its right) and walks his way");
        CHECK(pg.stomp(300.0f) && !pg.winged() && pg.state() == Enemy::State::Walk && pg.vy() == 0.0f,
              "Stomping a Paragoomba knocks its wings off: it stays a walking Goomba (2.1 event 0x48: vy 0, state 4)");
        for (int i = 0; i < 60; ++i) pg.tick(room, g, 400.0f);
        CHECK(pg.y() == 160.0f && pg.standing(), "A Goomba that lost its wings walks on the floor (no more hops)");

        // Parakoopa (and winged Buzzy / Spiny): vy -4.0 on every landing (FUN_00466b40 case 7).
        for (Enemy::Kind k : {Enemy::Kind::GreenKoopa, Enemy::Kind::Buzzy, Enemy::Kind::Spiny}) {
            Enemy pk(k, 160, 160);
            pk.setWinged(true);
            pk.activate();
            int n = 0;
            bool all4 = true;
            wasStanding = false;
            for (int i = 0; i < 300; ++i) {
                pk.tick(room, g, 400.0f);
                if (wasStanding && pk.vy() < 0) { ++n; all4 = all4 && std::fabs(pk.vy() - g + 4.0f) < 0.01f; }
                wasStanding = pk.standing();
            }
            CHECK(n >= 3 && all4, k == Enemy::Kind::GreenKoopa ? "Parakoopa hops vy -4.0 on every landing (2.1 FUN_00466b40 case 7)"
                                  : k == Enemy::Kind::Buzzy  ? "Winged Buzzy Beetle hops vy -4.0 (its state entry passes 7 on)"
                                                             : "Winged Spiny hops vy -4.0 (FUN_00477420 passes 7 on)");
        }

        // Red Koopa: flies a patrol (FUN_004697f0). Vertical: from the placed spot down MoveDistance and back in 360 ticks.
        auto air = [](int, int) { return TileCollision::None; };
        Enemy rk(Enemy::Kind::RedKoopa, 200, 100);
        rk.setWinged(true);
        rk.setFlight(104, 0);
        rk.activate();
        CHECK(rk.flying() && !rk.turnsOnEnemies(), "Flying Red Koopa (state 0x55) does not take part in the walker turn");
        float maxY = 0;
        for (int i = 0; i < 180; ++i) { rk.tick(air, g); maxY = std::max(maxY, rk.y()); }
        CHECK(std::fabs(rk.y() - 204.0f) < 0.5f && rk.x() == 200.0f, "Red Koopa (Vertical): 180 ticks take it MoveDistance (104) down, x fixed");
        for (int i = 0; i < 180; ++i) rk.tick(air, g);
        CHECK(std::fabs(rk.y() - 100.0f) < 0.5f && maxY < 204.5f, "Red Koopa (Vertical): back at the placed spot after 360 ticks, never past the end");
        Enemy rh(Enemy::Kind::RedKoopa, 200, 100);
        rh.setWinged(true);
        rh.setFlight(64, 1);
        rh.activate();
        bool faceRightOut = true;
        float minY = 1e9f, maxY2 = -1e9f;
        for (int i = 0; i < 180; ++i) {
            rh.tick(air, g);
            if (i > 2 && i < 178) faceRightOut = faceRightOut && !rh.facingLeft();
            minY = std::min(minY, rh.y());
            maxY2 = std::max(maxY2, rh.y());
        }
        CHECK(std::fabs(rh.x() - 264.0f) < 0.5f && faceRightOut, "Red Koopa (Horizontal): out MoveDistance to the right, facing its way");
        CHECK(minY > 99.5f && maxY2 < 116.5f, "Red Koopa (Horizontal): bobs 0..16 px (8 * sin of 3 deg a tick)");
        CHECK(rh.stomp(0.0f) && !rh.winged() && !rh.flying() && std::fabs(rh.vx()) == 0.5f, "Stomped Red Koopa loses its wings and walks");
        rh.tick(air, g);
        CHECK(rh.vy() > 0, "...and falls (gravity again)");
        Enemy galoomba(Enemy::Kind::Goomba, 160, 160);
        galoomba.setType(3043);
        galoomba.setWinged(true);
        galoomba.activate();
        bool galoombaHopped = false;
        for (int i = 0; i < 120; ++i) {
            const bool was = galoomba.standing();
            galoomba.tick(room, g, 400.0f);
            galoombaHopped = galoombaHopped || (was && galoomba.vy() < 0);
        }
        // Beta 6 #121: a Demo 2.1 run with "Winged" on a Galoomba shows two side wings and the Paragoomba hops [T].
        // The blue and yellow Koopas (SMW): faster; the blue one is the kind that turns at edges.
        for (const int type : {3062, 3063}) {
            Enemy k(type == 3062 ? Enemy::Kind::RedKoopa : Enemy::Kind::GreenKoopa, 160, 160);
            k.setType(type);
            k.activate();
            k.tick(room, g);
            CHECK(std::fabs(k.vx()) == 0.75f, "Blue / yellow Koopa walks at 12/16");
            CHECK(Enemy::sheetKey(type) && k.stomp(0.0f) && k.isShell(), "...has its own sheet and its shell");
        }
        CHECK(galoomba.winged() && galoombaHopped, "Winged Galoomba: keeps its wings and hops like the Paragoomba (2.1 run)");
    }

    {
        // Crates are solid to enemies (TileCollision.h SolidBox; Demo 2.1 Crate FUN_00503db0 in the object sweep) [C].
        const std::vector<SolidBox> crate{{48.0f, 112.0f, 96.0f, 160.0f}};  // a 3 x 3 crate on the room floor
        Enemy gw(Enemy::Kind::Goomba, 160, 160);
        gw.activate();
        float minX = 1e9f;
        for (int i = 0; i < 200; ++i) { gw.tick(room, g, -1e9f, -1e9f, &crate); minX = std::min(minX, gw.x()); }
        CHECK(minX >= 96.0f + gw.halfWidth() - 0.01f && gw.vx() > 0, "A Goomba walking into a crate turns at its side");
        Enemy fall(Enemy::Kind::Goomba, 72, 60);
        fall.activate();
        for (int i = 0; i < 30; ++i) fall.tick(room, g, -1e9f, -1e9f, &crate);
        CHECK(fall.y() == 112.0f && fall.standing(), "An enemy falling onto a crate lands on its top");
        Enemy red(Enemy::Kind::RedKoopa, 72, 112);  // Beta 6: the red Koopa fell through its crate
        red.activate();
        bool stayed = true;
        for (int i = 0; i < 400; ++i) {
            red.tick(room, g, -1e9f, -1e9f, &crate);
            stayed = stayed && red.y() == 112.0f && red.x() > 44.0f && red.x() < 100.0f;
        }
        CHECK(stayed, "A red Koopa on a crate walks its top and turns at both edges (never falls through)");
        Enemy noBox(Enemy::Kind::Goomba, 72, 112);
        noBox.activate();
        for (int i = 0; i < 30; ++i) noBox.tick(room, g);
        CHECK(noBox.y() == 160.0f, "(control) without the crate box it drops to the floor");
    }
    {  // Clock stop: only living enemies stand still; a killed one plays its death (Anthony's bug: it hung in place)
        Enemy live(Enemy::Kind::Goomba, 160, 160);
        live.activate();
        live.stopForClock(600);
        const float x0 = live.x();
        for (int i = 0; i < 40; ++i) live.tick(room, g);
        CHECK(live.x() == x0 && live.clockStopped(), "(control) a Clock-stopped Goomba stands still");
        CHECK(live.stomp(150) && live.state() == Enemy::State::Squashed && !live.clockStopped(),
              "Stomping a Clock-stopped Goomba squashes it and ends its stop");
        for (int i = 0; i < 40; ++i) live.tick(room, g);
        CHECK(live.state() == Enemy::State::Gone, "A squashed Goomba vanishes during the Clock stop");
        Enemy hit(Enemy::Kind::GreenKoopa, 160, 160);
        hit.activate();
        hit.stopForClock(600);
        hit.knockAway(100);
        const float y0 = hit.y();
        for (int i = 0; i < 10; ++i) hit.tick(room, g);
        CHECK(hit.state() == Enemy::State::KnockedAway && hit.y() != y0, "A knocked-away enemy flies during the Clock stop");
        hit.setLevelBottom(300);
        for (int i = 0; i < 200; ++i) hit.tick(room, g);
        CHECK(hit.state() == Enemy::State::Gone, "...and falls off the stage (Gone)");
    }

    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
