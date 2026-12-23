// Behaviour checks for items, head-hits and big Mario.
// Run: build/mvr_item_tests   (exit code 0 = all passed)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "game/objects/Item.h"
#include "game/objects/Enemy.h"
#include "game/player/Player.h"
#include "game/player/PowerUp.h"
#include "game/states/StyleRules.h"
#include "game/player/Character.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, msg)                                                                         \
    do {                                                                                         \
        if (!(cond)) { std::printf("FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
        else std::printf("ok:   %s\n", msg);                                                     \
    } while (0)

// Floor at row 10 (feet y = 160), walls at columns 0 and 30, one block at (10, 6).
static TileCollision room(int tx, int ty) {
    if (tx <= 0 || tx >= 30) return TileCollision::Solid;
    if (ty == 10) return TileCollision::Solid;
    if (tx == 10 && ty == 6) return TileCollision::Solid;
    return TileCollision::None;
}

int main() {
    const float g = 0.33f;
    {
        Item m(Item::Kind::Mushroom, 5, 9);  // comes out of a block whose top is y = 144
        CHECK(m.state() == Item::State::Emerging && !m.collectable(), "Mushroom starts emerging, not collectable yet");
        for (int i = 0; i < 31; ++i) m.tick(room, g);
        CHECK(m.state() == Item::State::Emerging, "Still emerging after 31 ticks (0.5 px/tick for one tile)");
        m.tick(room, g);
        CHECK(m.state() == Item::State::Active && std::fabs(m.y() - 144) < 0.01f, "Fully out after 32 ticks, standing on the block");
        const float x0 = m.x();
        m.tick(room, g);
        CHECK(std::fabs(m.x() - x0 - 1.0f) < 0.01f, "Mushroom walks right at 1 px/tick (original item speed)");
        for (int i = 0; i < 600; ++i) m.tick(room, g);
        CHECK(m.y() == 160, "Mushroom falls off the block onto the floor");
        CHECK(m.collectable(), "Active mushroom can be collected");
    }
    {
        Item c(Item::Kind::Coin, 5, 9);
        CHECK(!c.collectable(), "Block coin is counted, not picked up");
        for (int i = 0; i < 60; ++i) c.tick(room, g);
        CHECK(c.state() == Item::State::Gone, "Block coin pops up and disappears");
    }
    {
        Item f(Item::Kind::FireFlower, 5, 9);
        for (int i = 0; i < 100; ++i) f.tick(room, g);
        CHECK(std::fabs(f.x() - 88) < 0.01f, "Fire Flower stays where it came out");
    }
    {
        Player p;
        p.spawn(10 * 16 + 8, 160);  // under the block at (10, 6)
        PlayerInput in;
        for (int i = 0; i < 2; ++i) p.tick(in, room, g);
        in.jump = true;
        int hx = -1, hy = -1;
        bool hit = false;
        for (int i = 0; i < 40 && !hit; ++i) { p.tick(in, room, g); hit = p.takeHeadHit(hx, hy); }
        CHECK(hit && hx == 10 && hy == 6, "Jumping into a block reports a head-hit on that block");
    }
    {
        Player p;
        CHECK(p.height() == Player::kSmallHeight, "Mario starts small");
        p.setBig(true);
        CHECK(p.height() == Player::kBigHeight, "Mushroom makes Mario 28 px tall");
    }
    {
        // SMB3's settings (v5.22 data): no Boomerang Flower (2042), no Luigi Weird.
        const StyleRules smb3 = StyleRules::from(nlohmann::json{
            {"SupportedPowerUps", "Weird,Raccoon,Frog,Hammer,Tanooki,Shell,Penguin,Propeller,Ice,Cloud,Luigi:Raccoon"},
            {"UnsupportedTypes", "2042,3049"}});
        CHECK(smb3.allows(2022) && smb3.allows(2101), "SMB3 has the Super Leaf (and Leaf-or-Mushroom)");
        CHECK(!smb3.allows(2042) && !smb3.allows(2111), "SMB3 has no Boomerang Flower");
        CHECK(!smb3.allows(2052), "SMB3 has no Bubble Flower (not in its list)");
        CHECK(!smb3.allows(3049), "Unsupported enemy type is blocked");
        CHECK(smb3.allows(2002) && smb3.allows(2004) && smb3.allows(3001), "Mushroom, Fire Flower, Goomba always allowed");
        CHECK(smb3.supportsPowerUp("Raccoon", "Luigi") && !smb3.supportsPowerUp("Weird", "Luigi"), "Per-character lists");
        const StyleRules smbll = StyleRules::from(nlohmann::json{{"SupportedPowerUps", ""}});
        CHECK(!smbll.allows(2022) && smbll.allows(2005), "Empty list: classic items only");
        CHECK(StyleRules::from(nlohmann::json::object()).allows(2042), "No key: everything allowed");
    }
    {
        // R3 (ours): characters. Peach is not in the 2019 default list; a missing key allows all.
        const StyleRules st = StyleRules::from(nlohmann::json{
            {"SupportedCharacters", "Mario,Luigi,Toad"},
            {"SupportedPowerUps", "Raccoon,Luigi:Raccoon,Toad:Ice"}});
        CHECK(st.characterAllowed("Mario") && st.characterAllowed("Luigi") && st.characterAllowed("Toad"),
              "Listed characters are allowed");
        CHECK(!st.characterAllowed("Peach"), "Peach is blocked when the style does not list her");
        CHECK(StyleRules().characterAllowed("Peach"), "No key: every character allowed");
        CHECK(st.allows(2022) && st.allows(2022, "Luigi"), "Mario and Luigi have the Raccoon");
        CHECK(!st.allows(2022, "Toad") && st.allows(2033, "Toad"), "Per-character lists: Toad has Ice only");
        CHECK(!st.allows(2033, "Luigi") && !st.allows(2033), "Ice is not in Mario's or Luigi's list");
        CHECK(st.allows(2002, "Toad") && st.allows(2004, "Toad"), "Mushroom and Fire Flower are for every character");
    }
    {
        // Sheet names: the Mario prefix swapped for the character's (Demo builds: "Luigi%ls", "Toad%ls").
        CHECK(mvr::character::sheetFor("Luigi", "MarioSmall") == "LuigiSmall", "LuigiSmall sheet name");
        CHECK(mvr::character::sheetFor("Toad", "MarioRaccoon") == "ToadRaccoon", "ToadRaccoon sheet name");
        CHECK(mvr::character::normalize("Wario") == "Mario" && mvr::character::normalize("Peach") == "Peach",
              "Unknown characters become Mario");
        CHECK(mvr::character::hudIndex("Toad") == 2 && mvr::character::hudIndex("Peach") == 3,
              "HUD heads: Mario 0, Luigi 1, Toad 2, Peach 3");
        CHECK(mvr::character::kCount == 5 && mvr::character::index("YellowToad") == 3 && mvr::character::index("Peach") == mvr::character::kPeach,
              "Roster: Mario, Luigi, Toad (Blue), YellowToad, Peach");
        CHECK(mvr::character::normalize("YellowToad") == "YellowToad" && mvr::character::isName("YellowToad"), "Yellow Toad is a character name");
        CHECK(mvr::character::sheetFor("YellowToad", "MarioSmall") == "YellowToadSmall", "YellowToadSmall sheet name");
        CHECK(mvr::character::baseName("YellowToad") == "Toad" && mvr::character::baseName("Luigi") == "Luigi", "Yellow Toad plays by Toad's rules");
        CHECK(mvr::character::hudIndex("YellowToad") == 2, "Yellow Toad wears Toad's HUD head");
        CHECK(std::string(mvr::character::displayName("Toad")) == "Blue Toad" && std::string(mvr::character::displayName("YellowToad")) == "Yellow Toad",
              "Display names: Blue Toad, Yellow Toad");
    }

    // ---- Power-up forms (game/player/PowerUp.h): every suit item id, its frame and the sheet it wears ----
    {
        using namespace mvr::powerup;
        CHECK(formForItem(2033) == Form::Ice, "2033 Ice Flower gives the Ice form");
        CHECK(formForItem(2022) == Form::Raccoon && formForItem(2031) == Form::Tanooki,
              "Super Leaf and Tanooki Suit are separate forms");
        CHECK(formForItem(2029) == Form::Frog && formForItem(2030) == Form::Hammer && formForItem(2032) == Form::Penguin,
              "Frog, Hammer and Penguin suits");
        CHECK(formForItem(2021) == Form::Shell && formForItem(2027) == Form::Propeller && formForItem(2034) == Form::Cloud,
              "Blue Shell, Propeller and Cloud");
        CHECK(formForItem(2018) == Form::Giant && formForItem(2026) == Form::Weird && formForItem(2052) == Form::Bubble,
              "Mega, Weird and Bubble");
        CHECK(formForItem(2002) == Form::None && formForItem(2028) == Form::None, "Mushroom and Clock are not suits");
        CHECK(progressiveFormForItem(2109, false) == Form::None && progressiveFormForItem(2109, true) == Form::Ice,
              "Ice Flower or Mushroom: Mushroom while small, Ice while big");
        CHECK(isProgressive(2112) && !isProgressive(2052), "2101-2112 are the progressive ids");
        CHECK(itemFrame(Form::Ice) == 0x2d && itemFrame(Form::Boomerang) == 0x49 && itemFrame(Form::Cloud) == 0x31,
              "Item frames: Ice 0x2d, Boomerang 0x49, Cloud 0x31 (v7.8 class vfunction238)");
        CHECK(itemFrame(Form::Frog) == 0x29 && itemFrame(Form::Hammer) == 0x2a && itemFrame(Form::Tanooki) == 0x2b &&
                  itemFrame(Form::Penguin) == 0x2c,
              "Item frames: Frog 0x29, Hammer 0x2a, Tanooki 0x2b, Penguin 0x2c (SuitItemBase)");
        CHECK(std::string(sheetName(Form::Ice)) == "MarioIce" && std::string(sheetName(Form::Tanooki)) == "MarioTanooki" &&
                  std::string(sheetName(Form::Bubble)) == "MarioBubble",
              "Every form names its own Mario sheet");
        CHECK(info(Form::Ice).flower && !info(Form::Frog).flower, "Flowers stay put; suits walk like a Mushroom");

        Item ice(Item::Kind::Suit, 5, 9);
        ice.setType(2033);
        CHECK(ice.frame(0) == 0x2d, "Ice Flower item draws frame 0x2d");
        Item frog(Item::Kind::Suit, 5, 9);
        frog.setType(2029);
        for (int i = 0; i < 32; ++i) frog.tick(room, g);
        const float fx = frog.x();
        frog.tick(room, g);
        CHECK(std::fabs(frog.x() - fx - 1.0f) < 0.01f, "A Frog Suit item walks out of the block");
        for (int i = 0; i < 32; ++i) ice.tick(room, g);
        const float ix = ice.x();
        ice.tick(room, g);
        CHECK(std::fabs(ice.x() - ix) < 0.01f, "An Ice Flower stays where it came out");
        Item clock(Item::Kind::Clock, 5, 9);
        clock.setType(2028);
        CHECK(clock.frame(0) == 0x24, "Clock item draws frame 0x24");
        // A placed coin follows StaticCoin::vfunction223 (t % 48: frame 1 for 24 ticks, 13 / 14 / 13 for 8 each), not a frame every 4 ticks
        Item coin = Item::placed(Item::Kind::Coin, 5, 9, 2000);
        int changes = 0;
        for (uint64_t t = 1; t <= 96; ++t) changes += coin.frame(t) != coin.frame(t - 1);
        CHECK(coin.frame(0) == 1 && coin.frame(23) == 1 && coin.frame(24) == 13 && coin.frame(32) == 14 && coin.frame(40) == 13 && coin.frame(48) == 1,
              "Placed coin spins by the original timing (24 ticks on frame 1, then 13, 14, 13 for 8 ticks each)");
        CHECK(changes == 8, "Placed coin changes frame 4 times per 48 ticks (it used to change 12 times)");

        Enemy e(Enemy::Kind::Goomba, 5 * 16, 9 * 16);
        e.activate(100.0f);
        e.freeze(10);
        CHECK(e.frozen(), "An Ice Ball freezes an enemy");
        const float ex = e.x();
        for (int i = 0; i < 5; ++i) e.tick(room, g, 100);
        CHECK(std::fabs(e.x() - ex) < 0.01f, "A frozen enemy stands still");
        for (int i = 0; i < 6; ++i) e.tick(room, g, 100);
        CHECK(!e.frozen(), "The freeze wears off");

        // Ice block (Demo 2.1 FrozenIce): box = size + 16, 600-tick life, melts (shake + blink) in the last 60, can be carried
        // and kicked; a kicked block slides and breaks at a wall; on thaw the enemy walks on as before.
        Enemy w(Enemy::Kind::Goomba, 20 * 16, 160);
        w.activate(100.0f);
        const float walkVx = w.vx();
        w.freeze(Enemy::kIceLife);
        CHECK(w.solidHalfWidth() == w.halfWidth() + 8.0f && w.solidHeight() == w.height() + 16.0f, "Ice block is the enemy's size + 16");
        CHECK(!w.iceMelting() && w.canPickUpIce(), "A fresh ice block is not melting and can be picked up");
        w.holdIce(200.0f, 150.0f);
        for (int i = 0; i < 5; ++i) w.tick(room, g, 100);
        CHECK(w.frozen() && w.held() && w.x() == 200.0f, "A carried ice block stays frozen where the carrier puts it");
        w.throwIce(true, false);
        bool broke = false;
        for (int i = 0; i < 200 && !broke; ++i) { w.tick(room, g, 100); broke = w.takeIceBreak(); }
        CHECK(broke && w.x() > 400.0f, "A kicked ice block slides right and breaks at the wall");
        Enemy m(Enemy::Kind::Goomba, 20 * 16, 160);
        m.activate(100.0f);
        m.freeze(Enemy::kIceLife);
        for (int i = 0; i < Enemy::kIceLife - 30; ++i) m.tick(room, g, 100);
        bool blinked = false;
        for (int i = 0; i < 8; ++i) { blinked = blinked || !m.iceVisible(); m.tick(room, g, 100); }
        CHECK(m.iceMelting() && blinked, "The ice block blinks in its last 60 ticks");
        for (int i = 0; i < 30; ++i) m.tick(room, g, 100);
        CHECK(!m.frozen() && m.vx() == walkVx, "Thawed, the enemy walks on at its old speed");

        // A moved block does not thaw into its old motion: a walker set down on Mario's right walks off right, a frozen
        // sliding shell that was carried thaws as a resting shell.
        Enemy p(Enemy::Kind::Goomba, 20 * 16, 160);
        p.activate(100.0f);
        CHECK(p.vx() < 0, "The test Goomba walks left");
        p.freeze(20);
        p.holdIce(200.0f, 150.0f);
        p.placeIce(220.0f, 160.0f, true);
        for (int i = 0; i < 25; ++i) p.tick(room, g, 100);
        CHECK(!p.frozen() && p.vx() > 0, "Set down on the right, a thawed walker walks off to the right");
        Enemy k(Enemy::Kind::GreenKoopa, 20 * 16, 160);
        k.activate(100.0f);
        k.testMakeShell();
        k.releaseKick(true);
        k.freeze(20);
        k.holdIce(200.0f, 150.0f);
        k.placeIce(220.0f, 160.0f, true);
        for (int i = 0; i < 25; ++i) k.tick(room, g, 100);
        CHECK(!k.frozen() && k.state() == Enemy::State::Shell && k.vx() == 0, "A carried frozen sliding shell thaws at rest");

        // Set down in mid-air, the block falls to the floor and rests there.
        Enemy a(Enemy::Kind::Goomba, 20 * 16, 160);
        a.activate(100.0f);
        a.freeze(Enemy::kIceLife);
        a.holdIce(200.0f, 100.0f);
        a.placeIce(200.0f, 100.0f, true);
        for (int i = 0; i < 60; ++i) a.tick(room, g, 100);
        CHECK(a.frozen() && std::fabs(a.y() - 160.0f) < 0.01f && std::fabs(a.x() - 200.0f) < 0.01f && !a.iceThrown() && a.canPickUpIce(),
              "An ice block set down in mid-air falls to the floor and rests");

        // Tossed up under a block, the ice block's top stops at the block (it used to fly through ceilings).
        Enemy u(Enemy::Kind::Goomba, 20 * 16, 160);
        u.activate(100.0f);
        u.freeze(Enemy::kIceLife);
        u.holdIce(160.0f, 150.0f);
        u.throwIce(true, true);
        float minTop = 1e9f;
        for (int i = 0; i < 12; ++i) { u.tick(room, g, 100); minTop = std::min(minTop, u.y() - u.solidHeight()); }
        CHECK(minTop >= 7 * 16 - 0.01f, "A tossed-up ice block stops at the block above (row 6)");
    }

    // B8 Weird form: the Player's jump is higher while the form is on, and back to normal once it is off (a hit
    // clears the form through LevelViewer::setForm(None), which calls setWeird(false)). Demo 2.1 jump state 0x1e [C].
    {
        auto apexAfterJump = [&](bool weird) {
            Player p;
            p.setWeird(weird);
            p.spawn(100, 160);  // the room's floor is tile row 10 (feet y 160)
            PlayerInput in;
            for (int i = 0; i < 2; ++i) p.tick(in, room, g);  // settle on the floor
            in.jump = true;
            float top = p.y();
            for (int t = 0; t < 120; ++t) {
                p.tick(in, room, g);
                in.jump = t < 40;  // hold through the whole rise (the Weird jump rises 33+ ticks), then let go
                top = std::min(top, p.y());
            }
            return 160.0f - top;
        };
        const float plain = apexAfterJump(false), weird = apexAfterJump(true);
        CHECK(plain > 1.0f, "A normal jump leaves the ground");
        // Demo 2.1 state 0x1e: no gravity while rising, so held through the rise it tops a plain jump (the old x1.5 bar
        // came from the guessed x1.25 / x0.78 numbers).
        std::printf("  Weird apex %.1f px, plain apex %.1f px\n", weird, plain);
        CHECK(weird > plain + 8.0f, "The Weird form (held) jumps higher than a plain jump");
        // Review B65 #3: a push (the Up + Jump spin jump's vy -4.0, springs, launchers) is its own state, never the Weird
        // jump, so its height is the same with or without the form (it went ~6 tiles up with no gravity).
        auto apexAfterPush = [&](bool weird) {
            Player p;
            p.setWeird(weird);
            p.spawn(100, 160);
            PlayerInput in;
            for (int i = 0; i < 2; ++i) p.tick(in, room, g);
            in.jump = true;
            p.tick(in, room, g);   // a Weird ground jump starts (state 0x1e) ...
            p.push(p.vx(), -4.0f); // ... and becomes the spin jump the same tick, as LevelViewer does
            float top = p.y();
            for (int t = 0; t < 120; ++t) { p.tick(in, room, g); top = std::min(top, p.y()); }
            return 160.0f - top;
        };
        const float spinPlain = apexAfterPush(false), spinWeird = apexAfterPush(true);
        std::printf("  Up+Jump spin apex: Weird %.1f px, plain %.1f px\n", spinWeird, spinPlain);
        CHECK(std::fabs(spinWeird - spinPlain) < 0.5f, "Weird + Up+Jump spin = the normal spin height (push ends the Weird jump)");
        {  // spawn() clears it too (review nit 7)
            Player p;
            p.setWeird(true);
            p.spawn(100, 160);
            PlayerInput in;
            for (int i = 0; i < 2; ++i) p.tick(in, room, g);
            in.jump = true;
            for (int i = 0; i < 3; ++i) p.tick(in, room, g);
            p.spawn(100, 160);
            CHECK(!p.inWeirdJump(), "spawn() ends the Weird jump state");
        }
        CHECK(std::fabs(apexAfterJump(false) - plain) < 0.01f, "Clearing the Weird form gives the plain jump again");
        Player p;
        p.setWeird(true);
        p.setWeird(false);
        CHECK(!p.weird() && std::fabs(apexAfterJump(false) - plain) < 0.01f, "setWeird(false) restores the plain jump");
        CHECK(Player::kWeirdKick == 0.6f && Player::kWeirdCutVy == -1.0f && Player::kWeirdLateGravity == 0.2f &&
                  Player::kWeirdLateMax == 3.0f && Player::kWeirdFallGravity == 0.5f && Player::kWeirdFallMax == 4.0f &&
                  Player::kWeirdCutCounter == -27 && Player::kWeirdLateTick == 33,
              "Weird jump numbers are Demo 2.1's (FUN_005df630, DAT_00c325ec / 00c329d0)");
        {  // the rise has no gravity: same speed until the first +0.6 kick; JumpWeirdTop once, when vy crosses -1.0
            Player w;
            w.setWeird(true);
            w.spawn(100, 160);
            PlayerInput hold;
            for (int i = 0; i < 2; ++i) w.tick(hold, room, g);
            hold.jump = true;
            w.tick(hold, room, g);
            const float v0 = w.vy();
            w.tick(hold, room, g);
            CHECK(w.vy() == v0 && v0 < 0.0f, "Weird rise: no gravity between kicks");
            int tops = 0;
            for (int t = 0; t < 120; ++t) {
                w.tick(hold, room, g);
                if (w.takeWeirdTop()) ++tops;
            }
            CHECK(tops == 1, "JumpWeirdTop fires once per Weird jump");
        }
    }

    // Rising out of a block: nothing drawn below the block's bottom edge, even while the block is bumped up.
    {
        Item m(Item::Kind::Mushroom, 5, 9);  // block tile (5, 9): bottom edge y = 160
        CHECK(m.blockTx() == 5 && m.blockTy() == 9 && m.emergeFloor() == 160.0f, "Item knows its block");
        const auto noAir = [](int, int) { return TileCollision::None; };
        const float top0 = m.y() - 16;  // 16x16 frame, feet at the bottom
        CHECK(m.hiddenRows(top0, 16) == 0, "Start: bottom on the block's bottom edge, nothing cut");
        CHECK(m.hiddenRows(top0, 16, -4) == 4, "Block bumped up 4 px: the 4 rows under it are cut");
        CHECK(m.hiddenRows(top0 + 20, 16) == 16, "Wholly below the block: all cut");
        CHECK(m.hiddenRows(top0 + 0.5f, 16) == 1, "Half a pixel below: one row cut");
        for (int i = 0; i < 40; ++i) m.tick(noAir, 0.4f);
        CHECK(m.state() == Item::State::Active && m.hiddenRows(m.y() - 16, 16, -4) == 0, "Out of the block: never cut");
    }

    // The kinds that never walk must still get out from under a low ceiling (a Key stuck in it would lock a level).
    for (const auto kind : {Item::Kind::Key, Item::Kind::HeartContainer}) {
        const auto low = [](int tx, int ty) { return ty == 20 || (tx == 5 && ty >= 7 && ty <= 9) ? TileCollision::Solid : TileCollision::None; };
        Item m(kind, 5, 9);
        for (int i = 0; i < 300; ++i) m.tick(low, g);
        CHECK(m.y() > 200.0f, "Low ceiling: a Key / Heart Container is not left inside the ceiling");
    }

    // A-134: a solid tile right above the block: walkers leave it at walking speed, never thrown sideways or up through it.
    for (const auto kind : {Item::Kind::Mushroom, Item::Kind::OneUp, Item::Kind::Star, Item::Kind::RottenMushroom})
        for (const bool winged : {false, true})
            for (int sides = 0; sides < 4; ++sides) {  // bit 0: solid left of the ceiling tile, bit 1: solid right of it
                const auto low = [sides](int tx, int ty) {
                    if (ty == 20) return TileCollision::Solid;
                    if (tx == 5 && ty >= 7 && ty <= 9) return TileCollision::Solid;
                    if ((ty == 7 || ty == 8) && ((tx < 5 && (sides & 1)) || (tx > 5 && (sides & 2)))) return TileCollision::Solid;
                    return TileCollision::None;
                };
                Item m(kind, 5, 9);
                m.setWinged(winged);
                m.setTarget(1000.0f, false);
                float maxStep = 0, minY = 1000, px = m.x();
                for (int i = 0; i < 300; ++i) {
                    m.tick(low, g);
                    maxStep = std::max(maxStep, std::fabs(m.x() - px));
                    px = m.x();
                    if (i < 40) minY = std::min(minY, m.y());
                }
                CHECK(maxStep <= 1.01f, "Low ceiling: the item never jumps sideways");
                CHECK(minY >= 144.0f - 0.01f, "Low ceiling: it does not go up through the ceiling");
                const bool chaserBlocked = kind == Item::Kind::RottenMushroom && (sides & 2);  // it only pushes toward Mario
                if (sides != 3 && !chaserBlocked) CHECK(m.y() > 200.0f, "Low ceiling: it walks out on the open side and falls to the floor");
            }

    {
        // Crates are solid to items (TileCollision.h SolidBox; Demo 2.1: the Crate blocks the shared object sweep) [C].
        // Beta 6 (Turtle Tides): a 1-UP placed on its crate fell through it.
        const std::vector<SolidBox> crate{{48.0f, 112.0f, 96.0f, 160.0f}};  // 3 x 3 crate on the floor, x 48..96
        Item up = Item::placed(Item::Kind::OneUp, 4, 6, 2003);  // feet on y 112 = the crate's top, x 72, moving right
        for (int i = 0; i < 10; ++i) up.tick(room, g, &crate);
        CHECK(up.y() == 112.0f && up.x() > 72.0f, "A 1-UP placed on a crate stays on its top and slides along it");
        for (int i = 0; i < 60; ++i) up.tick(room, g, &crate);
        CHECK(up.y() == 160.0f && up.x() > 96.0f, "...and drops to the floor past the crate's edge");
        Item m = Item::placed(Item::Kind::Mushroom, 2, 9, 2002);  // x 40 on the floor, moving right into the crate's side
        float maxX = 0, lastX = m.x();
        bool back = false;
        for (int i = 0; i < 100; ++i) {
            m.tick(room, g, &crate);
            maxX = std::max(maxX, m.x());
            back = back || m.x() < lastX;
            lastX = m.x();
        }
        CHECK(maxX <= 41.01f && back, "A mushroom bounces off a crate's side like a wall");
        Item none = Item::placed(Item::Kind::OneUp, 4, 6, 2003);
        for (int i = 0; i < 30; ++i) none.tick(room, g);
        CHECK(none.y() == 160.0f, "(control) without the crate box it falls to the floor");
    }

    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
