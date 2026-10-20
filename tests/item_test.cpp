// Behaviour checks for items, head-hits and big Mario.
// Run: build/mvr_item_tests   (exit code 0 = all passed)
#include <cmath>
#include <cstdio>
#include "game/objects/Item.h"
#include "game/player/Player.h"
#include "game/states/StyleRules.h"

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

    std::printf(failures ? "\n%d FAILED\n" : "\nall passed\n", failures);
    return failures ? 1 : 0;
}
