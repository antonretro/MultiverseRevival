#pragma once
#include <vector>

namespace mvr {

// 3006 Fire Bar: a row of fireballs turning around the placed point. No centre block is drawn in play.
// Original: FireBar (v5.22 class name; EnemyFactory case 0xbbe). ctor @ 0x00563e10, update vf49 @ 0x00564560,
// positions FUN_00564a00, draw vf40 @ 0x00564be0; each ball is a FireBall (class FireBall, Bullet.sprite). Status: confirmed
// unless marked.
//   properties   Length (int, default 6, clamped to 100), Speed (default 1.7307692 = 45 / 26),
//                InitialAngle (deg, default 45)                                                          (confirmed)
//   turning      Demo 2.1 FUN_0046e310 has continuous and six-tick modes. Classic 5-4 tick 1 and
//                Classic 3-4 tick 2 both use Speed per tick, resetting to zero at 360 degrees.
//   ball i       a = angle * 0.0174532887, d = 6.5 * i (i = 0 .. Length-1),
//                x = X + d (cos a - sin a), y = (Y - 4) + d (sin a + cos a)                                (confirmed, as decoded: that is a
//                                                                                                          bar at angle a + 45 deg, so the
//                                                                                                          default 45 hangs straight down)
//   frame        FireBall::vf223: Bullet.sprite (t % 12) / 3 -> 0..3                                      (confirmed)
//   hitbox       8 x 8 box above the ball point (the frame is 8 x 8, anchored bottom-centre)              (inferred)
//   harm         always (a FireBall of a Fire Bar is a hazard, no stomp)                                   (inferred)
class FireBar {
public:
    struct Ball { float x, y; };
    FireBar(float x, float y, int length = 6, float speed = 1.7307693f, float initialAngle = 45.0f);

    void tick();
    float angle() const { return angle_; }
    const std::vector<Ball>& balls() const { return balls_; }
    int length() const { return length_; }
    // Bullet.sprite frame of the balls.
    int frame(unsigned long long tick) const { return static_cast<int>((tick % 12) / 3); }
    static constexpr float kBallSize = 8.0f;

private:
    void place();
    float x_, y_, speed_, angle_;
    int length_;
    std::vector<Ball> balls_;
};

}  // namespace mvr
