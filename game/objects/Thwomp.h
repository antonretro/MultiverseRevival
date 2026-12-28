#pragma once
#include <functional>
#include "game/physics/TileCollision.h"

namespace mvr {

// 3024 Thwomp: a spiked stone block that waits at its post, slams toward Mario when he is near its path, rests and
// climbs back. Direction 0 slams down, 1 left, 2 up, 3 right.
// Original: Thwomp (v5.22 class name; EnemyFactory case 0xbd0). ctor @ 0x005754e0, size vf232 @ 0x00576020, state
// change vf45 @ 0x00575b90, state setters vf46 @ 0x00576d80 / FUN_00577a70, idle check vf49 @ 0x00577110, frame
// vf223 @ 0x00576220, near test FUN_00576a20 @ 0x00576a20. Status: confirmed unless marked.
//   properties    Direction (0..3), Winged, PowerUp                                                        (confirmed; Winged not rebuilt)
//   size          24 x 32 (DAT_007917d0 / DAT_00790e98 x scale), anchored bottom-centre                       (confirmed)
//   trigger       Mario in front of it on the slam side, and the gap between his box and the Thwomp's box
//                 across the slam axis is < 16 px (FUN_00576a20(1): gap < n * 16); at most once the idle
//                 timer passed 48                                                                              (confirmed numbers; the
//                                                                                                               "in front" side inferred)
//   warning       48 ticks standing still (vf50 acts at timer 0x30)                                           (confirmed length; that it is
//                                                                                                               the warning inferred)
//   slam          ApplyGravity(1.0, 4.0): vy += stage gravity, capped at 4; stops on the first solid tile      (confirmed args; use inferred)
//   landed        waits 30 ticks (vf147: timer > 0x1e)                                                        (confirmed number, use inferred)
//   climb back    0.75 px per tick (FUN_00577a70: DAT_007c9a08 = -0.75) until it is at its post again          (confirmed speed)
//   faces         Enemy.sprite 92 calm, 93 Mario within 3 tiles, 94 slamming / landed (the 177 / 178 pair is
//                 used for the sideways ones)                                                                 (frames confirmed, picks inferred)
//   blocks        2019 FUN_005755a0, called for every tile it lands on (tile classes FUN_0048ed90) [C]: a brick or flip block breaks,
//                 and a big one goes on through it from speed 0; a "?" is hit; the big one also breaks used and hard blocks but
//                 stops on them; ON/OFF is pressed; a cloud block breaks. LevelViewer::thwompHits.
//   big           "PowerUp": the size is 24 x 32 times the scale (vf232), the trigger distance stays 16 px        (confirmed)
//   harm          touching it hurts; it cannot be stomped (vf45 case 0x38: "Pressed", no kill)                (confirmed)
class Thwomp {
public:
    enum class State { Idle, Warn, Slam, Landed, Return };
    using CollisionFn = std::function<TileCollision(int tx, int ty)>;
    enum class Hit { Stop, Through };                       // what a tile it slams into does
    using HitFn = std::function<Hit(int tx, int ty)>;

    Thwomp(float feetX, float feetY, int direction = 0, bool big = false);

    // marioL/T/R/B: Mario's box.
    void tick(const CollisionFn& c, float stageGravity, float marioL, float marioT, float marioR, float marioB,
              const HitFn& hit = {});

    float x() const { return x_; }
    float y() const { return y_; }  // feet
    void setPosition(float x, float y) { homeX_ += x - x_; homeY_ += y - y_; x_ = x; y_ = y; }  // a crate lets it out
    State state() const { return state_; }
    int direction() const { return dir_; }
    bool angry() const { return state_ == State::Warn || state_ == State::Slam || state_ == State::Landed; }
    bool nearMario() const { return nearMario_; }
    int frame() const;
    bool big() const { return big_; }
    float scale() const { return big_ ? 2.0f : 1.0f; }
    float halfWidth() const { return kHalfWidth * scale(); }
    float height() const { return kHeight * scale(); }
    static constexpr float kHalfWidth = 12.0f, kHeight = 32.0f;
    static constexpr int kWarnTicks = 48, kLandTicks = 30;
    static constexpr float kReturnSpeed = 0.75f, kMaxFall = 4.0f, kTriggerGap = 16.0f, kNearGap = 48.0f;

    void box(float& l, float& t, float& r, float& b) const;

private:
    bool blocked(const CollisionFn& c, float nx, float ny) const;
    float dx() const { return dir_ == 1 ? -1.0f : dir_ == 3 ? 1.0f : 0.0f; }
    float dy() const { return dir_ == 0 ? 1.0f : dir_ == 2 ? -1.0f : 0.0f; }

    float x_, y_, homeX_, homeY_, speed_ = 0;
    int dir_, timer_ = 0;
    bool big_ = false;
    State state_ = State::Idle;
    bool nearMario_ = false;
};

}  // namespace mvr
