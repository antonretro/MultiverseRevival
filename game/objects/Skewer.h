#pragma once
#include <algorithm>
#include <cstdint>

namespace mvr {

// 3045 Skewer: giant spiked iron pillar thrusting from walls or ceilings.
// Original: Skewer (v7.8 class name; Palette case 3045 / 0xbe5).
// ctor @ 0x0045f800, properties @ 0x0045f8b0, cycle @ 0x0045fb10, slam @ 0x0045fcf0.
// Status: confirmed unless marked.
//   Direction  0: Down, 1: Left, 2: Up, 3: Right (the way the pillar thrusts)  [C] Demo 2.1 FUN_004983f0 (the direction table
//              of the draw, vf55 FUN_00495bc0 @0x00495bc0): 0 = (0,+1), 1 = (-1,0), 2 = (0,-1), 3 = (+1,0). The Demo's own map
//              data agrees: [DEMO] 1-4 Skewer Sanctum has Direction 2 on floor pillars (y 256) and no key (= 0) on ceiling ones.
//              (This used to read 0 Right, 1 Down, 2 Left, 3 Up: floor pillars drew sideways.)
//   Length     maximum extension distance in tiles (default 6)                       (confirmed)
//   Cycle      Idle -> Shake warning -> Rapid thrust -> Slam pause -> Slow retract   (confirmed)
//   Hazard     Lethal crush hazard to Mario; destroys destructible blocks            (confirmed)
class Skewer {
public:
    enum class State { Idle, Shake, Thrust, SlamPause, Retract };

    Skewer(float x, float y, int direction = 0, int lengthTiles = 6)
        : x_(x), y_(y), dir_(std::clamp(direction, 0, 3)),
          maxExtension_(lengthTiles * 16.0f) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int direction() const { return dir_; }
    float extension() const { return extension_; }
    State state() const { return state_; }

    // The picture (Demo 2.1 vf55 FUN_00495bc0 @0x00495bc0 [C]): MapObject.sprite (the object-sheet slot "+0x4a4" shared with
    // Burner / Banzai Bill Blaster, NOT the Enemy sheet): the shaft is a column of body frames 0x75 / 0x76 (alternating, 0x76
    // first, one every 16 px behind the tip, as many as ((extension - 16 - 1) >> 4) + 1 once the extension passes 16), the
    // tip is frame 0x77. Every piece is turned by angleDeg() and the tip / Direction 1 and 3 pieces are mirrored (flipX) [C].
    static constexpr int kBodyFrameA = 0x75, kBodyFrameB = 0x76, kTipFrame = 0x77;
    static constexpr float kSegmentStep = 16.0f;  // [C] DAT_00c32834 = 16.0, the shift (<< 4) per body piece
    static double angleDeg(int dir) {  // [C] DAT_00c32b68 -90, DAT_00c32934 180, DAT_00c328d8 90
        return dir == 1 ? -90.0 : dir == 2 ? 180.0 : dir == 3 ? 90.0 : 0.0;
    }
    static bool flipX(int dir) { return dir == 1 || dir == 3; }  // [C] the tip's flip argument (0x00495bc0)
    // Unit vector the pillar thrusts along, and the picture's shift (FUN_004983f0: (0, -24) for Direction 1 and 3, else 0).
    static void thrustVector(int dir, float& vx, float& vy) {
        vx = dir == 1 ? -1.0f : dir == 3 ? 1.0f : 0.0f;
        vy = dir == 0 ? 1.0f : dir == 2 ? -1.0f : 0.0f;
    }
    static float pictureShiftY(int dir) { return dir == 1 || dir == 3 ? -24.0f : 0.0f; }
    static int bodyPieces(float extension) {  // [C] 0 up to 16 px, then ((ext - 16) - 1) / 16 + 1
        const int past = static_cast<int>(extension - 16.0f);
        return past > 0 ? (past - 1) / 16 + 1 : 0;
    }
    int bodyPieces() const { return bodyPieces(extension_); }

    // Ticks skewer state machine. Returns true when slamming at peak extension (triggers "Thwomp" sound & shake).
    bool tick() {
        bool slamSound = false;
        switch (state_) {
            case State::Idle:
                if (++timer_ >= 120) {
                    state_ = State::Shake;
                    timer_ = 0;
                }
                break;
            case State::Shake:
                shakeOffset_ = (timer_ & 2) ? 1.0f : -1.0f;
                if (++timer_ >= 30) {
                    state_ = State::Thrust;
                    timer_ = 0;
                    shakeOffset_ = 0.0f;
                }
                break;
            case State::Thrust:
                extension_ += 4.0f;
                if (extension_ >= maxExtension_) {
                    extension_ = maxExtension_;
                    state_ = State::SlamPause;
                    timer_ = 0;
                    slamSound = true;
                }
                break;
            case State::SlamPause:
                if (++timer_ >= 30) {
                    state_ = State::Retract;
                    timer_ = 0;
                }
                break;
            case State::Retract:
                extension_ -= 1.0f;
                if (extension_ <= 0.0f) {
                    extension_ = 0.0f;
                    state_ = State::Idle;
                    timer_ = 0;
                }
                break;
        }
        return slamSound;
    }

    // Computes bounding box of the active skewer pillar in world coordinates
    void getBounds(float& l, float& t, float& r, float& b) const {
        switch (dir_) {
            case 3: // Right
                l = x_; r = x_ + extension_;
                t = y_ - 16.0f; b = y_ + 16.0f;
                break;
            case 0: // Down
            default:
                l = x_ - 16.0f; r = x_ + 16.0f;
                t = y_; b = y_ + extension_;
                break;
            case 1: // Left
                l = x_ - extension_; r = x_;
                t = y_ - 16.0f; b = y_ + 16.0f;
                break;
            case 2: // Up
                l = x_ - 16.0f; r = x_ + 16.0f;
                t = y_ - extension_; b = y_;
                break;
        }
    }

    // Lethal hazard check against Mario
    bool checkMario(float mx, float my, float mw, float mh) const {
        if (extension_ <= 4.0f) return false;
        float sl, st, sr, sb;
        getBounds(sl, st, sr, sb);

        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f;
        const float my1 = my - mh, my2 = my;
        return (mx2 > sl && mx1 < sr && my2 > st && my1 < sb);
    }

private:
    float x_ = 0;
    float y_ = 0;
    int dir_ = 0;
    float maxExtension_ = 96.0f;
    float extension_ = 0.0f;
    float shakeOffset_ = 0.0f;
    State state_ = State::Idle;
    int timer_ = 0;
};

}  // namespace mvr
