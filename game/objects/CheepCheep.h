#pragma once
#include <cstdint>
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// 3011 Cheep Cheep / 3012 Red Cheep Cheep: aquatic swimmers.
// Original: CheepCheep (case 0xbc3), RedCheepCheep (case 0xbc4).
// ctor @ 0x00569dc0 / 0x0056a890, frame vf223 @ 0x00569ec0 / 0x0056aa00,
// swim speed @ 0x0056a960 (DAT_007abdc0 = 0.25 / 0.5).
// Status: confirmed unless marked.
//   frames: 3011 -> 61, 62; 3012 -> 63, 64 (confirmed)
//   swim: steady horizontal patrol at +-0.5 (or +-0.25), reversing at obstacles (confirmed)
class CheepCheep {
public:
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;

    CheepCheep(float feetX, float feetY, int type = 3011);

    void tick(const CollisionFn& c, float stageGravity);
    void knockAway(float fromX);

    float x() const { return x_; }
    float y() const { return y_; }
    float halfWidth() const { return 8.0f; }
    float height() const { return 16.0f; }
    int type() const { return type_; }
    int facing() const { return vx_ < 0 ? -1 : 1; }
    bool knockedAway() const { return knocked_; }
    bool gone() const { return gone_; }
    void setLevelBottom(float y) { levelBottom_ = y; }
    int frame(uint64_t tick) const;

private:
    float x_, y_;
    float vx_ = -0.5f, vy_ = 0.0f;
    float levelBottom_ = 4096.0f;
    int type_ = 3011;
    bool knocked_ = false;
    bool gone_ = false;
};

}  // namespace mvr
