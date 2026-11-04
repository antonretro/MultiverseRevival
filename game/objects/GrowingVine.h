#pragma once
#include <algorithm>

namespace mvr {

// 2017 Vine (the item): a block that holds it grows a climbable vine upward (Item factory 0x7e1 = 2017 -> class Vine).
// Original: Vine::Vine @ 0x00556200 (v8.3 2019 build), step vfunction33 @ 0x005564e0 (state 0x24 grows, 0x25 holds),
// draw vfunction40 @ 0x005565d0 (cap frame 0xb, body frame 0xc every 16 px), sound L"Vine". Status: structure confirmed,
// growth rate and length ours.
//   spawn state   0x24 = growing, then 0x25 = full (offsets confirmed); Vine_data+0 is the length in px          (confirmed)
//   climb rect    vfunction232 @ 0x00556330: Mario can climb it from the moment he is in the climb state        (confirmed)
//   growth        one 16 px tile every kTicksPerTile ticks                                                       (ours)
//   length        the level's "Length" if the Item entry carries one, else kDefaultTiles                         (ours)
// Once grown it behaves exactly like the placed Vine (6019, VineLadder.h); the viewer swaps the placed copy as it grows.
class GrowingVine {
public:
    GrowingVine(float x, float y, int maxTiles) : x_(x), y_(y), max_(std::max(1, maxTiles)) {}

    // One tick. Returns true on a tick that adds a tile.
    bool tick() {
        if (full()) return false;
        if (++t_ % kTicksPerTile != 0) return false;
        ++tiles_;
        return true;
    }
    bool full() const { return tiles_ >= max_; }
    int tiles() const { return tiles_; }
    int maxTiles() const { return max_; }
    float x() const { return x_; }
    float y() const { return y_; }  // bottom of the vine (the top of the block)

    static constexpr int kTicksPerTile = 6;
    static constexpr int kDefaultTiles = 8;

private:
    float x_, y_;
    int max_;
    int tiles_ = 1;
    int t_ = 0;
};

}  // namespace mvr
