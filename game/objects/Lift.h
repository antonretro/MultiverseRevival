#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "game/objects/OneWayWall.h"

namespace mvr {

// 6003 Lift (class "Bridge", v5.22 ctor @ 0x005918d0) and 6010 Sky Lift (class "SkyBridge", ctor @ 0x00597c20): moving
// one-way platforms Mario rides. Status labels: confirmed = read from the decompile, inferred = structure clear.
//
// Properties of a Lift (Bridge::vf2 @ 0x00591b50): BridgeType (default 0), Length (3), IsShortSize (false), MoveDistance
// (104), MoveDuration (6.0 s), AnchorHeight (80)                                                        (confirmed)
//   size      Length * 16 wide, or Length * 8 when IsShortSize; 9 tall (vf232 @ 0x00591f80); X is the centre, Y the
//             top of the deck, Length < 1 makes no platform (vf49 @ 0x00592950)                        (confirmed size; X / Y anchor inferred)
//   BridgeType (vf110 @ 0x005929f0 switch on type - 1):
//      0       stands still (the default branch does nothing)                                         (confirmed)
//      1       rises 1 px per tick forever, wraps from the top edge (-16) to the bottom (FUN_00592df0)   (confirmed; the
//              original wraps at the absolute y 256, we wrap at the stage height + 16, inferred)
//      2       sinks 1 px per tick, wraps from the bottom to the top (FUN_00592db0)                    (confirmed)
//      3 / 5   up-and-down: goes MoveDistance down (3) or up (5) and back, a sine over MoveDuration seconds
//      4 / 6   side to side: MoveDistance right (4) or left (6) and back; FUN_00592e30 / 593060 / 593170 / 592f50 (phase
//              -90 / +90, speed = difference of the sine; confirmed formula, the position closed form is derived)
//      7 / 8   a pulley pair: a 7 and the 8 up to 128 px to its right hang on one rope over a pulley AnchorHeight
//              above them (FUN_00591d90). The one with more riders goes down 2 px per tick and the other up; equal
//              riders: both stop; when a platform reaches the pulley (anchor <= 0) the rope breaks and both fall
//              3 px per tick (vf110, vf36)                                                              (confirmed; "riders" = Mario only)
//      9       sinks 2 px per tick while somebody stands on it, stops when empty (vf110 case 8)        (confirmed)
//      10..14  newer builds, not in the code we have: stands still (guess)
// 6010 Sky Lift: Length * 16 wide, 8 tall; moves right 1 px per tick from the start (SkyBridge::vf49 sets the speed;
// vf36 carries riders)                                                                                   (confirmed; size 8 tall confirmed)
//
// Carrying: every tick the platform moves by its speed and takes its riders along (vf36); Mario lands from above only
// (inferred: the deck is a one-way platform). Enemies / items are not carried yet.
class Lift {
public:
    enum class Kind { Lift, SkyLift };
    struct Params {
        int type = 0;
        bool shortSize = false;
        int length = 3;
        float moveDistance = 104.0f;
        float moveDuration = 6.0f;
        float anchor = 80.0f;
    };
    static constexpr float kHeight = 9.0f, kSkyHeight = 8.0f, kFall = 3.0f, kPulleySpeed = 2.0f;
    static constexpr float kPairRange = 128.0f;

    Lift(Kind kind, float x, float y, const Params& p, float stageHeightPx)
        : kind_(kind), p_(p), x_(x), y_(y), startX_(x), startY_(y), stageH_(stageHeightPx), anchor_(p.anchor) {
        if (p_.moveDuration <= 0) p_.moveDuration = 6.0f;
    }

    Kind kind() const { return kind_; }
    int type() const { return kind_ == Kind::SkyLift ? -1 : p_.type; }
    bool exists() const { return p_.length >= 1; }
    float x() const { return x_; }
    float y() const { return y_; }
    float dx() const { return dx_; }  // movement of the last tick
    float dy() const { return dy_; }
    float width() const { return p_.length * (kind_ == Kind::SkyLift ? 16.0f : p_.shortSize ? 8.0f : 16.0f); }
    float height() const { return kind_ == Kind::SkyLift ? kSkyHeight : kHeight; }
    float left() const { return x_ - width() / 2; }
    float right() const { return x_ + width() / 2; }
    float top() const { return y_; }
    float prevTop() const { return y_ - dy_; }
    bool fallen() const { return fallen_; }
    float anchor() const { return anchor_; }
    float pulleyY() const { return y_ - anchor_; }
    const Params& params() const { return p_; }
    int partner() const { return partner_; }
    void setPartner(int i) { partner_ = i; }
    int riders = 0;  // set by the viewer before step()

    // Speed from the type (vf110 / FUN_00592xxx), then the move (vf36). `others` is the whole list, for pulley pairs.
    void step(std::vector<Lift>& others) {
        ++age_;
        if (kind_ == Kind::SkyLift) {
            vx_ = 1.0f;
        } else if (!fallen_) {
            setSpeed(others);
        }
        const float ox = x_, oy = y_;
        if (fallen_) { vx_ = 0; vy_ = kFall; }
        x_ += vx_;
        y_ += vy_;
        if (!fallen_ && (p_.type == 3 || p_.type == 4 || p_.type == 5 || p_.type == 6)) {
            // Closed form of the sine: the position follows (D / 2) * (1 - cos) from the start (phase -90 / +90).
            const float step = 360.0f / (p_.moveDuration * 60.0f), a = p_.moveDistance / 2.0f, k = 3.14159265f / 180.0f;
            const float off = a * (1.0f - std::cos(age_ * step * k)) * ((p_.type == 3 || p_.type == 4) ? 1.0f : -1.0f);
            if (p_.type == 3 || p_.type == 5) { y_ = startY_ + off; } else { x_ = startX_ + off; }
        }
        if (!fallen_ && (p_.type == 7 || p_.type == 8) && partner_ >= 0) anchor_ += vy_;  // vf36: the rope pays out
        dx_ = x_ - ox;
        dy_ = y_ - oy;
    }

    // Both ends of a broken rope fall (vf45(9)); riders are released by the viewer.
    void drop() { fallen_ = true; partner_ = -1; }
    // The partner shares the pulley: its rope is as long as ours plus the height difference (FUN_00591d90).
    void syncAnchor(const Lift& a) { anchor_ = a.anchor_ - (a.y_ - y_); }

private:
    void setSpeed(std::vector<Lift>& all) {
        switch (p_.type) {
            case 1:
                if (y_ <= -16.0f) y_ = stageH_ + 16.0f;
                vx_ = 0; vy_ = -1.0f;
                break;
            case 2:
                if (y_ > stageH_ + 16.0f) y_ = -16.0f;
                vx_ = 0; vy_ = 1.0f;
                break;
            case 3: case 4: case 5: case 6:
                vx_ = vy_ = 0;  // positioned by the closed form in step()
                break;
            case 7: case 8:
                if (partner_ < 0) { vx_ = vy_ = 0; break; }
                {
                    Lift& other = all[static_cast<size_t>(partner_)];
                    if (riders > 0 && riders > other.riders) {
                        vy_ = kPulleySpeed;
                        other.vy_ = -kPulleySpeed;
                    } else if (riders == other.riders) {
                        vy_ = 0;
                        other.vy_ = 0;
                    }
                    vx_ = 0;
                    if (anchor_ <= 0.0f) { other.drop(); drop(); }
                }
                break;
            case 9:
                vx_ = 0;
                vy_ = riders > 0 ? kPulleySpeed : 0.0f;
                break;
            default:
                vx_ = vy_ = 0;
                break;
        }
    }

    Kind kind_;
    Params p_;
    float x_, y_, startX_, startY_, stageH_, anchor_;
    float vx_ = 0, vy_ = 0, dx_ = 0, dy_ = 0;
    int age_ = 0, partner_ = -1;
    bool fallen_ = false;
};

// Pairs every type 7 with the next type 8 whose X is greater by at most 128 (FUN_00591d90), sharing one pulley height.
inline void linkPulleys(std::vector<Lift>& v) {
    for (size_t i = 0; i < v.size(); ++i) {
        if (v[i].kind() != Lift::Kind::Lift || v[i].type() != 7 || v[i].partner() >= 0) continue;
        for (size_t j = 0; j < v.size(); ++j) {
            if (j == i || v[j].kind() != Lift::Kind::Lift || v[j].type() != 8 || v[j].partner() >= 0) continue;
            if (std::fabs(v[j].x() - v[i].x()) > Lift::kPairRange || !(v[j].x() > v[i].x())) continue;
            v[i].setPartner(static_cast<int>(j));
            v[j].setPartner(static_cast<int>(i));
            v[j].syncAnchor(v[i]);
            break;
        }
    }
}



// What the viewer keeps for the moving platforms: the lifts, which one Mario stands on, and where his feet were.
struct PlatformState {
    std::vector<Lift> lifts;
    std::vector<OneWayWall> oneWayWalls;
    int standing = -1;
    float prevFeet = 0;
    void reset() { lifts.clear(); oneWayWalls.clear(); standing = -1; prevFeet = 0; }
};

}  // namespace mvr
