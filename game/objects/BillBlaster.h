#pragma once
#include <functional>
#include <vector>

namespace mvr {

// 1018 Bill Blaster: a stack of cannon tiles that fires an enemy (a Bullet Bill by default) toward Mario now and then.
// Original: MapObjectBillBlaster (MapObjectFactory 1018) ctor @ 0x005f4f50, properties vf2 @ 0x005f5040, height vf6
// @ 0x005f51f0, size vf7 @ 0x005f52e0, placement vf4 @ 0x005f5330, FireType table DAT_00877330 + FUN_005f52b0;
// BillBlaster (EventFactory case 0x177d = 6013) ctor @ 0x00599fc0, size vf232 @ 0x0059a420, fire loop vf50
// @ 0x0059a740, draw vf40 @ 0x0059afb0; BulletBill @ 0x0056fb20. Status: confirmed unless marked.
//   properties   FireType (index into the id table below, default 13 = 3019 Bullet Bill), Interval (10), Chance (100),
//                MaxCount (5), Height (default 2 in the editor; -1 = down to the first non-empty tile, at most 16)    (confirmed)
//   stack        1 + Height tiles, 16 wide: cannon tiles 119 (top), 135 (second), 151 (the rest) of the stage's tile sheet,
//                solid                                                                                                  (confirmed tile ids; solid inferred)
//   fire         when age % (Interval * 24) == 23 (and Interval >= 1) and rand() % 100 <= Chance, if it is within
//                range of the camera, the tile one step toward Mario at the muzzle row holds nothing solid, and
//                fewer than MaxCount of that enemy exist (MaxCount -1 = no limit)                                      (confirmed; the range test of
//                                                                                                                       FUN_0047bed0 is -128 .. +384 around the screen: inferred)
//   muzzle       x = the blaster's centre, feet at the top tile's top + 14; toward Mario: left when Mario x < blaster x (confirmed)
//   shot         a Bullet Bill flies straight at 2.0 (DAT_007899f8; 3.0 for any other FireType); sound "Cannon"           (confirmed)
//   FireType     -1 index 0 (nothing), 1..6 items 2002 2003 2004 2005 2018 2023, 7 3001, 8 3002, 9 3004, 10 3009,
//                11 3017, 12 3018, 13 3019, 14 3022, 15 3047                                                            (confirmed table)
class BillBlaster {
public:
    // The enemy id a FireType index stands for (DAT_00877330), -1 for "none".
    static int fireId(int fireType);

    struct Shot {
        bool fired = false;
        float x = 0, y = 0;  // muzzle: feet position of the new enemy
        int dir = 1;         // -1 left, 1 right
        int id = 3019;
    };
    // "BetterProjectile" (Demo 2.1 +0x150, FUN_004e1840) [C]: the red launcher: a homing Bullet Bill, anything else at 4.0; tiles
    // 112 / 128 / 144; sound "CannonHoming" / "CannonFast". "MaxFireCount" (+0x148, end of FUN_004e0f20) [C]: one less per
    // shot, 0 = it has stopped; -1 (default) never counts, and a value under -1 never reaches 0 either.
    void setOptions(bool better, int maxFire) { better_ = better; fireLeft_ = maxFire; }
    bool better() const { return better_; }
    int fireLeft() const { return fireLeft_; }
    const char* fireSound() const { return !better_ ? "Cannon" : id() == 3019 ? "CannonHoming" : "CannonFast"; }
    float shotSpeed() const { return better_ ? kBetterSpeed : kOtherSpeed; }

    BillBlaster(float centreX, float bottomY, int length = 3, int fireType = 13, int interval = 10, int chance = 100,
                int maxCount = 5, unsigned seed = 1018);

    // blockedAhead: the tile one step toward Mario is solid at the muzzle row. existing: live enemies of the fired id.
    Shot tick(bool inRange, bool blockedAhead, int existing, float marioX);

    // Beta 5.2 (#54): gravity so Bill Blasters fall and ride moving platforms (Lift.h claimRiders/carryRiders).
    void tickGravity(const std::function<bool(int, int)>& solidAt, float gravity, float stageH);
    bool carriable() const { return !fallen_; }
    float y() const { return y_; }
    void setPosition(float x, float y) { x_ = x; y_ = y; }  // a crate lets it out (LevelViewer::releaseCrate)
    float halfWidth() const { return 8.0f; }
    float left() const { return x_ - 8.0f; }
    float right() const { return x_ + 8.0f; }
    float carriedDx() const { return carriedDx_; }
    bool fallen() const { return fallen_; }
    bool onGround() const { return onGround_; }
    void landOn(float topY) { y_ = topY; vy_ = 0.0f; onGround_ = true; }
    void carry(float dx, float topY) { x_ += dx; y_ = topY; vy_ = 0.0f; carriedDx_ = dx; onGround_ = true; }

    float x() const { return x_; }
    float bottom() const { return y_; }
    int length() const { return length_; }
    float top() const { return y_ - length_ * 16.0f; }
    int fireType() const { return fireType_; }
    int id() const { return fireId(fireType_); }
    int maxCount() const { return maxCount_; }
    int age() const { return age_; }
    // Tiles: the sheet id of tile i from the top.
    static int tileId(int i, bool better = false) { return (i == 0 ? 119 : i == 1 ? 135 : 151) - (better ? 7 : 0); }
    float muzzleY() const { return top() + 14.0f; }
    static constexpr float kBillSpeed = 2.0f, kOtherSpeed = 3.0f, kBetterSpeed = 4.0f;

private:
    unsigned rand();
    float x_, y_;
    float vy_ = 0.0f, carriedDx_ = 0.0f;
    bool onGround_ = false, fallen_ = false;
    int length_, fireType_, interval_, chance_, maxCount_, age_ = 0;
    unsigned seed_;
    bool better_ = false;
    int fireLeft_ = -1;
};

}  // namespace mvr
