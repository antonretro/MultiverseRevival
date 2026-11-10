#pragma once
#include <cstdint>

namespace mvr {

// 1017 Enemy Stop: invisible vertical barrier in play that turns enemies while letting Mario pass.
// Original: MapObjectEnemyStop (v7.8 class name; Palette case 1017 / 0x3f9).
// ctor @ 0x006a32c0, vf7/vf8 @ 0x006a3350/0x006a3390, vf12 (editor/debug draw) @ 0x006a33d0.
// Status: confirmed unless marked.
//   type id    1017 (0x3f9)                                                          (confirmed)
//   sprite     Design.sprite, frame 0x3b (59)                                         (confirmed)
//   function   Solid to all enemies (causes walking/sliding turnaround)               (confirmed)
//              Pass-through to player (Mario walks and jumps through unimpeded)       (confirmed)
class EnemyStop {
public:
    EnemyStop(int tx, int ty, int w = 1, int h = 1)
        : tx_(tx), ty_(ty), w_(w > 0 ? w : 1), h_(h > 0 ? h : 1) {}

    int tileX() const { return tx_; }
    int tileY() const { return ty_; }
    int width() const { return w_; }
    int height() const { return h_; }

    static constexpr int kEditorFrame = 0x3b;  // 59

    // Returns true if tile (tx, ty) falls within this enemy stop boundary
    bool contains(int tx, int ty) const {
        return tx >= tx_ && tx < tx_ + w_ && ty >= ty_ && ty < ty_ + h_;
    }
private:
    int tx_ = 0;
    int ty_ = 0;
    int w_ = 1;
    int h_ = 1;
};

}  // namespace mvr
