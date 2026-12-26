#pragma once
#include <vector>

namespace mvr {

// 3056 Ball 'N' Chain: a spiked ball on a chain that spins (or swings) around the placed point.
// Original: BallNChain (v7.8 class name; EnemyFactory @ 0x00464610 case 0xbf0). v7.8: Update vf57 @ 0x00494470,
// CalcPoints FUN_00494cb0, pendulum FUN_004945a0, hitbox vf245 @ 0x00494b30, draw vf48 @ 0x00493f00.
// Demo 2.1: Update FUN_0049aee0, pendulum FUN_0049aff0, CalcPoints FUN_0049b700.
// Status: confirmed (numbers below), except where marked.
//   properties     Length (int, min 2, default 3), Speed (deg/tick, clamped ±30, default 1.0),
//                  InitialAngle (deg, clamped ±360, default 45), MoveMode 0 Spinning / 1 Pendulum (Wide) /
//                  2 Pendulum (Narrow)                                                              (confirmed)
//   points         point[Length-1-i] = pivot + (cos a, sin a) * 16 i; point[0] = ball            (confirmed)
//   update order   points from last tick's angle, wrap into [-90, 270), move, wrap again          (confirmed)
//   hitbox         ball only, 32x32: x ± 16, y from p0.y - 24 to p0.y + 8                           (confirmed)
//   chain          no hitbox                                                                        (inferred)
//   screen y points down, so a positive Speed turns clockwise on screen                           (inferred)
class BallNChain {
public:
    enum class MoveMode { Spinning = 0, PendulumWide = 1, PendulumNarrow = 2 };
    struct Point { float x, y; };

    // pivotX/pivotY: the placed object's feet position (tile centre, tile bottom).
    BallNChain(float pivotX, float pivotY, int length = 3, float speed = 1.0f, float initialAngle = 45.0f,
               MoveMode mode = MoveMode::Spinning);

    void tick();

    float angle() const { return angle_; }
    // Ball feet position (point[0]): the ball sprite is drawn at (x, y + 8) and its centre is y - 8.
    float ballX() const { return points_.front().x; }
    float ballY() const { return points_.front().y; }
    const std::vector<Point>& points() const { return points_; }  // [0] ball … [Length-1] pivot
    int length() const { return length_; }
    // ThemeSettings "UseChainSpriteSizeForBallNChainGap" (2.1 CalcPoints FUN_0049b700, theme +0x18b [C]): the links sit one
    // chain picture apart instead of 16 px, gap = (width + height) / 2, and as many as fit: Length * 16 / gap. The ball is the
    // first of those points, so it moves with them. A picture with no size changes nothing.
    void setLinkPicture(int width, int height);
    int gap() const { return gap_; }
    // Ball hitbox (left, top, right, bottom).
    void hitbox(float& l, float& t, float& r, float& b) const;

private:
    void calcPoints();
    void pendulum();
    static float wrap(float a);

    float pivotX_, pivotY_;
    int length_;    // the level's Length, then the number of points (setLinkPicture)
    int gap_ = 16;  // px between two points
    float speed_, angle_, angVel_ = 0;
    MoveMode mode_;
    std::vector<Point> points_;
};

}  // namespace mvr
