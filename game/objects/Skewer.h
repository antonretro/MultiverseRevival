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
    float maxExtension() const { return maxExtension_; }
    State state() const { return state_; }

    // The picture (Demo 2.1 vf55 FUN_00495bc0 @0x00495bc0 [C]): MapObject.sprite (the object-sheet slot "+0x4a4" shared with
    // Burner / Banzai Bill Blaster, NOT the Enemy sheet): the shaft is a column of body frames 0x75 / 0x76 (alternating, 0x76
    // first, one every 16 px behind the tip, as many as ((extension - 16 - 1) >> 4) + 1 once the extension passes 16), the
    // tip is frame 0x77. Every piece is turned by angleDeg() and the tip / Direction 1 and 3 pieces are mirrored (flipX) [C].
    static constexpr int kBodyFrameA = 0x75, kBodyFrameB = 0x76, kTipFrame = 0x77;
    // The riveted base plate (MapObject 0x74, 64x16), from 2.1's draw queue, before pictureShiftY: Down (X, Y-48), Up (X, Y),
    // Left (X+24, Y), Right (X-24, Y). Turned like the shaft.
    static constexpr int kPlateFrame = 0x74;
    static float plateOffsetX(int dir) { return dir == 1 ? 24.0f : dir == 3 ? -24.0f : 0.0f; }
    static float plateOffsetY(int dir) { return dir == 0 ? -48.0f : 0.0f; }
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
    // [C] The count is made from the object's field +0x154 (the BASE coordinate: y for Direction 0 / 2, x for 1 / 3; the same
    // field FUN_00498500 and vf328 / vf332 use as the rest position): 0 up to 16, then ((base - 16) - 1) >> 4) + 1 pieces behind
    // the tip, enough to reach back into the wall (which hides them: the shaft is drawn behind the tiles).
    // CORRECTION (re-review, 2.1's real draw queue): the count is NOT from the base coordinate. `len` is the pillar's drawn length
    // (extension + 48): at rest 48 -> 2 pieces; 0 up to 16, then ((len - 16) - 1) / 16 + 1.
    static int bodyPieces(float len) {
        const int past = static_cast<int>(len - 16.0f);
        return past > 0 ? (past - 1) / 16 + 1 : 0;
    }
    int bodyPieces() const { return bodyPieces(extension_ + 48.0f); }
    // [C] FUN_00498500: the tip (the object's own x / y) at rest and when thrust by `travel` px (0 .. max). Direction 0 rests
    // 16 px below the placed y; 1, 2, 3 rest on it; the thrust adds to Down / Right and subtracts for Left / Up.
    void tip(float& tx, float& ty) const { tipAt(dir_, x_, y_, extension_, tx, ty); }
    static void tipAt(int dir, float x, float y, float travel, float& tx, float& ty) {
        // Measured from 2.1's draw queue (before pictureShiftY): Down (X, Y+t), Up (X, Y-48-t), Left (X-24-t, Y), Right (X+24+t, Y).
        tx = dir == 1 ? x - 24.0f - travel : dir == 3 ? x + 24.0f + travel : x;
        ty = dir == 0 ? y + travel : dir == 2 ? y - 48.0f - travel : y;
    }
    // The pillar's length ("ext" of vf332 FUN_00498940) and its thickness (48 = DAT_00c328a8, scale 1).
    float length() const { return extension_ + 16.0f; }
    static constexpr float kThickness = 48.0f;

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
                extension_ += kThrustStep;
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

    // Beta 6.5 #39: the thrust stops where the tip meets a solid tile. Demo 2.1 FUN_00497050 (state 0x57) [C]: when the tip's
    // check (vf 0x50) finds something it can't break (FUN_004975c0 breaks what it can with attack 7 and goes on), the tip is
    // put against it, the screen shakes (0x18) and the pillar goes on to its slam pause (state 2). The caller finds the tile
    // (LevelViewerBatch3.cpp) and gives the extension that just touches it.
    void stopAt(float extension) {
        extension_ = std::clamp(extension, 0.0f, maxExtension_);
        state_ = State::SlamPause;
        timer_ = 0;
    }
    static constexpr float kThrustStep = 4.0f;  // px per tick while thrusting (State::Thrust below)

    // Computes bounding box of the active skewer pillar in world coordinates
    // [C] Demo 2.1 vf328 FUN_004987b0 (rect) with vf332 FUN_00498940 (size: 48 across, length = travel + 16) and FUN_00483ed0 (the
    // default rect: x - w/2 .. x + w/2 - 1, y - h + 1 .. y): Down / Up are 48 wide (x - 24 .. x + 23) and run from the base to the
    // tip; Left / Right are the default rect moved UP 8 (y - 55 .. y - 8) and run from the base (+7 / -8) to the tip (-8 / +8).
    void getBounds(float& l, float& t, float& r, float& b) const {
        // From the art (2.1 draw queue, t = extension): Down x X-24..X+24, y Y-48..Y+t; Up y Y-64-t..Y-16; Right x X-16..X+32+t,
        // y Y-60..Y-4; Left x X-32-t..X+16.
        const float e = extension_;
        switch (dir_) {
            case 3: // Right
                l = x_ - 16.0f; r = x_ + 32.0f + e;
                t = y_ - 60.0f; b = y_ - 4.0f;
                break;
            case 0: // Down
            default:
                l = x_ - 24.0f; r = x_ + 24.0f;
                t = y_ - 48.0f; b = y_ + e;
                break;
            case 1: // Left
                l = x_ - 32.0f - e; r = x_ + 16.0f;
                t = y_ - 60.0f; b = y_ - 4.0f;
                break;
            case 2: // Up
                l = x_ - 24.0f; r = x_ + 24.0f;
                t = y_ - 64.0f - e; b = y_ - 16.0f;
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
