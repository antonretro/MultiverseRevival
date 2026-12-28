#pragma once
#include <cstdint>
#include "game/objects/TrackRail.h"

namespace mvr {

// 3048 Grinder (V2; 3027 is GrinderV1): a spinning saw that stays where it is placed.
// Original: Grinder (v7.8 class name; EnemyFactory case 0xbe8, functions @ 0x00492730..0x00492b70: draw vf48,
// messages vf53 @ 0x00492890, vf54, frame vf238, hitbox vf245 @ 0x00492b70).
//   movement     none of its own (vx = vy = 0 from the ctor); no rail / line system in 7.8             (confirmed)
//   on a track   follows it (ours, 2.0: TrackRail.h)
//   gravity      the generic enemy base could pull it down; placed Grinders hang in the air in the
//                levels (NSMBWii Super World), so it is kept in place here                             (inferred)
//   spin         drawn rotated 3 deg per tick (DAT_008ca4c4)                                           (confirmed)
//   hitbox       circle centred at (x, y - 18), 13 x 15 box (DAT_008ca538 / 540) -> radius ~7         (size confirmed,
//                                                                                                        circle inferred)
//   stomp        not hurt by a stomp ("Pressed"); always harmful; ignores fire (msg 0x6f)              (confirmed calls;
//                                                                                                        meaning inferred)
//   frames       Enemy.sprite 0x5f (95); E_Grinder "Idle"                                               (confirmed)
class Grinder {
public:
    Grinder(float feetX, float feetY) : x_(feetX), y_(feetY) {}

    void tick(const rail::Network* rails = nullptr, float stageBottom = 1e9f) {
        ++timer_;
        if (!track_.on || !rails) return;
        track_.step(*rails, false);
        if (track_.airborne() && track_.pos.y > stageBottom + 32.0f) track_ = trackStart_;  // fell out: back to where it began
        x_ = track_.pos.x;
        y_ = track_.pos.y + 18.0f;
    }
    // Placed on a track (ours, 2.0: TrackRail.h) it rides it, its middle on the line.
    bool takeTrack(const rail::Network& n, const nlohmann::json& o) {
        // The editor puts its feet on a tile's bottom and its middle 18 px up: a track through that tile is 10 px off.
        if (!track_.attach(n, {x_, y_ - 8.0f}, o) && !track_.attach(n, {x_, centreY()}, o)) return false;
        track_.wait = false;
        track_.started = true;
        trackStart_ = track_;
        x_ = track_.pos.x;
        y_ = track_.pos.y + 18.0f;
        return true;
    }
    const rail::Rider& track() const { return track_; }
    float x() const { return x_; }
    float y() const { return y_; }
    float centreY() const { return y_ - 18.0f; }
    float angle() const { return timer_ * 3.0f; }
    static constexpr float kRadius = 7.0f;
    static constexpr int kFrame = 0x5f;
    // Does a box (Mario) touch the saw?
    bool touches(float l, float t, float r, float b) const;

private:
    float x_, y_;
    int timer_ = 0;
    rail::Rider track_, trackStart_;
};

}  // namespace mvr
