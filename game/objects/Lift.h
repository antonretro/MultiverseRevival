#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "game/objects/OneWayWall.h"
#include "game/objects/TrackRail.h"

namespace mvr {

// 6003 Lift (class "Bridge", v5.22 ctor @ 0x005918d0) and 6010 Sky Lift (class "SkyBridge", ctor @ 0x00597c20): moving
// one-way platforms Mario rides. Status labels: confirmed = read from the decompile, inferred = structure clear.
//
// Properties of a Lift (Bridge::vf2 @ 0x00591b50): BridgeType (default 0), Length (3), IsShortSize (false), MoveDistance
// (104), MoveDuration (6.0 s), AnchorHeight (80)                                                        (confirmed)
//   size      Length * 16 wide, or Length * 8 when IsShortSize; 9 tall (vf232 @ 0x00591f80); X is the centre, Y the
//             BOTTOM row of the deck (box y-8 .. y, GameObjectBase::vfunction230 @004cfad0 [C]), Length < 1 makes no platform (vf49 @ 0x00592950)  (confirmed)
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
//      9       "Fall (stand on)": while ridden, sinks 2 px per tick (vf110 case 8, rider-count > 0, and the Mario flag
//              +0x60 clear); with that flag set it accelerates 0.1 px/tick^2 to 3 px per tick like type 10 (vfunction62,
//              args (0.1, 3.0)); stops when empty                                                       (confirmed; flag meaning [unknown])
//      10      "Fall (after once)": still until something stands on it, then accelerates 0.1 px/tick^2 to 3 px per tick
//              and keeps falling after the rider leaves (Mario78 Bridge::vfunction119 case 10)          (confirmed in v7.8;
//              not in v5.22's switch, which stops at type 9)
//      11..14  "D->U / R->L / U->D / L->R (after once)": Demo 2.1 lift tick FUN_004d7b50 (switch on type - 1, cases
//              10..13) [C]: still until the rider list is non-empty, then flag +0x161 is set, the move clock +0x3a is
//              reset to -1 and the SAME sine as types 3 / 4 / 5 / 6 runs (11 = 3, 12 = 4, 13 = 5, 14 = 6) forever, even
//              after the rider leaves. Not in v5.22 / v7.8 (their switches stop at 9 / 10). Demo draws 10..14 with
//              deck frames 0x86 / 0x87 / 0x88 instead of 8 / 9 / 10 (FUN_004d73a0) [C].
// 6010 Sky Lift: Length * 16 wide, 8 tall; moves right 1 px per tick from the start (SkyBridge::vf49 sets the speed;
// vf36 carries riders)                                                                                   (confirmed; size 8 tall confirmed)
//
// Carrying: every tick the platform moves by its speed and takes its riders along. Mario lands from above only
// (inferred: the deck is a one-way platform). Enemies and items are carried by claimRiders / carryRiders below: a rider
// is an object whose feet are in the deck's band and whose x overlaps it. Rider count (`riders`) includes them, so
// the pulley and type 9-14 rules see them too. Carrying them is a [guess] built from the decomp rider list
// (Mario2019 Bridge +0xf4, Mario78 Bridge::vfunction219 adds any object whose test passes); the per-tick carry code was
// not located in the decomp, so the exact rule is [guess].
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
        int respawnMode = 0;  // 0 = on-screen timer (default), 1 = off-screen, 2 = never (Anthony)
        // Seconds the on-screen timer waits (Revival-only key "RespawnTime"; the original ignores it). Demo 2.1 never respawns
        // a falling lift at all (FUN_004d7b50 case 9 has no reset [C]); our respawn is Anthony's. Default 1 s (was 3 s:
        // Anthony, "they take a bit too long by default"). Stages that store a value keep it.
        float respawnSeconds = 1.0f;
    };
    static constexpr float kDefaultRespawnSeconds = 1.0f, kMinRespawnSeconds = 0.5f, kMaxRespawnSeconds = 10.0f;
    // The on-screen timer in ticks (60 per second), from a stored value clamped to the editor's range.
    static int respawnTicksFor(float seconds) {
        return static_cast<int>(std::lround(std::clamp(seconds, kMinRespawnSeconds, kMaxRespawnSeconds) * 60.0f));
    }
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
    // The object's Y is the deck's BOTTOM row, like every GameObjectBase: box = y - height + 1 .. y (GameObjectBase::vfunction230
    // @004cfad0 [C]; Bridge / SkyBridge only override the size, vf232). Level Y mod 16 is 8 for 83 % of the 551 Lifts in the
    // shipped levels, which puts the 9 px deck's top on a tile edge; read as the top it would straddle tiles.
    float top() const { return y_ - (height() - 1.0f); }
    float prevTop() const { return top() - dy_; }
    bool fallen() const { return fallen_; }
    float anchor() const { return anchor_; }
    float pulleyY() const { return y_ - anchor_; }
    const Params& params() const { return p_; }
    int partner() const { return partner_; }
    void setPartner(int i) { partner_ = i; }
    int riders = 0;  // set by the viewer before step() (Mario + carried enemies / items)

    // Speed from the type (vf110 / FUN_00592xxx), then the move (vf36). `others` is the whole list, for pulley pairs.
    void step(std::vector<Lift>& others, const rail::Network* rails = nullptr) {
        ++age_;
        if (grow_ < kGrowTicks) ++grow_;
        if (track_.on && rails) {  // on a track (ours, TrackRail.h): it goes where the track goes
            const float ox = x_, oy = y_;
            track_.step(*rails, riders > 0);
            x_ = track_.pos.x;
            y_ = track_.pos.y + kTrackY;
            dx_ = x_ - ox;
            dy_ = y_ - oy;
            return;
        }
        if (kind_ == Kind::SkyLift) {
            vx_ = 1.0f;
        } else if (!fallen_) {
            setSpeed(others);
        }
        const float ox = x_, oy = y_;
        if (fallen_) { vx_ = 0; vy_ = kFall; }
        x_ += vx_;
        y_ += vy_;
        // Types 11-14 run type 3-6's sine once triggered (Demo FUN_004d7b50 cases 10-13 [C]); the clock restarts at the trigger.
        const int sineType = p_.type >= 11 && p_.type <= 14 ? p_.type - 8 : p_.type;
        const int clock = p_.type >= 11 && p_.type <= 14 ? (started_ ? age_ - startAge_ : 0) : age_;
        if (!fallen_ && (sineType == 3 || sineType == 4 || sineType == 5 || sineType == 6)) {
            // Closed form of the sine: the position follows (D / 2) * (1 - cos) from the start (phase -90 / +90).
            const float step = 360.0f / (p_.moveDuration * 60.0f), a = p_.moveDistance / 2.0f, k = 3.14159265f / 180.0f;
            const float off = a * (1.0f - std::cos(clock * step * k)) * ((sineType == 3 || sineType == 4) ? 1.0f : -1.0f);
            if (sineType == 3 || sineType == 5) { y_ = startY_ + off; } else { x_ = startX_ + off; }
        }
        if (!fallen_ && (p_.type == 7 || p_.type == 8) && partner_ >= 0) anchor_ += vy_;  // vf36: the rope pays out
        dx_ = x_ - ox;
        dy_ = y_ - oy;
    }

    // A Static lift placed on a track follows it (ours). It starts, and comes back, centred on the track.
    static constexpr float kTrackY = 4.0f;  // the deck's middle row runs on the track; Y is its bottom row
    bool takeTrack(const rail::Network& n, const nlohmann::json& o) {
        if (kind_ != Kind::Lift || p_.type != 0 || !track_.attach(n, {x_, y_ - kTrackY}, o)) return false;
        x_ = startX_ = track_.pos.x;
        y_ = startY_ = track_.pos.y + kTrackY;
        trackStart_ = track_;
        return true;
    }
    const rail::Rider& track() const { return track_; }

    // Both ends of a broken rope fall (vf45(9)); riders are released by the viewer.
    void drop() { fallen_ = true; partner_ = -1; }
    // Falling lifts (type 9 / blue type 10) respawn cleanly so backtracking never soft-locks (Anthony):
    //   respawnMode 0 (default): on-screen timer (respawnSeconds, default 1 s = 60 ticks, counted once it is below the stage bottom)
    //   respawnMode 1: off-screen respawn (once original spawn spot scrolls offscreen)
    //   respawnMode 2: never respawn
    void tryRespawn(float camL, float camR) {
        if (kind_ != Kind::Lift || (p_.type != 9 && p_.type != 10 && !track_.on) || p_.respawnMode == 2) return;
        if (y_ <= stageH_ + 32.0f) { respawnTicks_ = 0; return; }
        bool ready = false;
        if (p_.respawnMode == 0) {
            if (++respawnTicks_ >= respawnTicksFor(p_.respawnSeconds)) ready = true;
        } else if (p_.respawnMode == 1) {
            const float hw = width() * 0.5f;
            if (startX_ + hw < camL - 32.0f || startX_ - hw > camR + 32.0f) ready = true;
        }
        if (ready) {
            x_ = startX_;
            y_ = startY_;
            vx_ = vy_ = dx_ = dy_ = 0;
            started_ = false;
            fallSpeed_ = 0;
            fallen_ = false;
            respawnTicks_ = 0;
            track_ = trackStart_;
            if (p_.type == 9 || p_.type == 10 || track_.on) grow_ = 0;  // both respawning fallers grow back in (Anthony's design choice, b55): no collision until full size
        }
    }
    // Growing back in after a respawn (blue type 10): kGrowTicks = 16 ticks = 0.27 s, an ease-out with a small overshoot "pop".
    // Collision (Mario landing, riders) only exists once it is full size.
    static constexpr int kGrowTicks = 16;
    bool solid() const { return grow_ >= kGrowTicks; }
    float growScale() const {
        if (grow_ >= kGrowTicks) return 1.0f;
        const float t = static_cast<float>(grow_) / kGrowTicks - 1.0f;  // -1 .. 0
        const float c1 = 1.1f, c3 = c1 + 1.0f;                           // ease-out-back
        return std::max(0.05f, 1.0f + c3 * t * t * t + c1 * t * t);
    }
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
            case 10: case 11: case 12: case 13: case 14:
                // Once triggered (a rider touched it) it keeps going, even when the rider leaves (flag +0x161 [C]).
                if (riders > 0 && !started_) { started_ = true; startAge_ = age_ - 1; }  // clock reset to -1, ticks to 0 [I]
                vx_ = vy_ = 0;  // 11-14: positioned by the closed form in step()
                if (!started_) break;
                if (p_.type == 10) {
                    fallSpeed_ = std::min(fallSpeed_ + kFallAccel, kFallMax);
                    vy_ = fallSpeed_;
                }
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
    int age_ = 0, partner_ = -1, startAge_ = 0, respawnTicks_ = 0, grow_ = kGrowTicks;
    bool fallen_ = false;
    bool started_ = false;  // types 10-14: triggered once (Demo +0x161)
    float fallSpeed_ = 0;   // type 10: accumulated fall speed
    rail::Rider track_, trackStart_;  // on a track (ours, TrackRail.h); the second is how it began, for the respawn
    static constexpr float kFallAccel = 0.1f, kFallMax = 3.0f;  // vfunction(0.1, 3.0) [C]

public:
    // Demo FUN_004d73a0: types 10-14 draw their deck with frames 0x86 / 0x87 / 0x88 instead of 8 / 9 / 10 [C].
    bool onceDeck() const { return kind_ == Kind::Lift && p_.type >= 10 && p_.type <= 14; }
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



// Riders: any object with x(), y() (feet), halfWidth(), carriable() and carry(dx, feetY) (Enemy, Item).
// claimRiders runs before the lifts move: an object whose feet are 2 px above to 6 px below a deck's top edge, with x
// overlapping the deck, rides that deck (first deck wins). It adds one to that lift's `riders`. carryRiders runs after
// the move: the object gets the deck's per-tick dx and its feet go onto the new top. Falling objects land in one tick
// (Enemy fall is at most 4 px per tick), so the band is enough without per-object state.
template <class T>
void claimRiders(std::vector<Lift>& lifts, const std::vector<T>& objs, std::vector<int>& owner) {
    owner.assign(objs.size(), -1);
    for (size_t i = 0; i < objs.size(); ++i) {
        const T& o = objs[i];
        if (!o.carriable()) continue;
        for (size_t l = 0; l < lifts.size(); ++l) {
            const Lift& k = lifts[l];
            if (!k.exists() || !k.solid()) continue;
            const bool over = o.x() + o.halfWidth() > k.left() && o.x() - o.halfWidth() < k.right();
            if (!over || o.y() < k.top() - 2.0f || o.y() > k.top() + 6.0f) continue;
            owner[i] = static_cast<int>(l);
            lifts[l].riders++;
            break;
        }
    }
}

template <class T>
void carryRiders(const std::vector<Lift>& lifts, std::vector<T>& objs, const std::vector<int>& owner) {
    for (size_t i = 0; i < objs.size() && i < owner.size(); ++i) {
        if (owner[i] < 0) continue;
        const Lift& k = lifts[static_cast<size_t>(owner[i])];
        objs[i].carry(k.dx(), k.top());
    }
}

// What the viewer keeps for the moving platforms: the lifts, which one Mario stands on, and where his feet were.
struct PlatformState {
    std::vector<Lift> lifts;
    std::vector<OneWayWall> oneWayWalls;
    rail::Network rails;                          // the level's tracks (ours, TrackRail.h)
    std::vector<std::vector<rail::Run>> railRuns;  // their pixels, one list per track, then the stops
    bool railThin = false;                         // drawn as SMW's 1 px lines
    int standing = -1;
    float prevFeet = 0;
    std::vector<int> enemyOwner, itemOwner, blasterOwner, bossOwner, boomOwner, shoesOwner, helmetsOwner, rugbyBallsOwner, bouldersOwner, pokeysOwner, springsOwner;  // per frame: the lift each enemy / item / blaster / Bowser Jr. rides (-1 none)
    void reset() { lifts.clear(); oneWayWalls.clear(); rails.clear(); railRuns.clear(); standing = -1; prevFeet = 0; enemyOwner.clear(); itemOwner.clear(); blasterOwner.clear(); bossOwner.clear(); }  // the rest are assigned every frame
};

}  // namespace mvr
