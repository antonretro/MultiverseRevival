#pragma once
#include <string>

namespace mvr {

// 6007 Princess: touching her ends the stage after she has thanked Mario.
// Original: Princess (EventFactory case 0x1777) ctor @ 0x00595e30, properties vf2 @ 0x00595f00 (IsReal, ThankWord), size
// vf232 @ 0x00596080, touch vf208 @ 0x005960b0, tick vf32 @ 0x005963b0, draw vf40 @ 0x005964f0; GameStateRescuePrincess
// (0x2e?) vf3 / vf4 @ 0x004f0d10. Status: confirmed unless marked.
//   size         16 x 24, frames MapObject.sprite 33 (34 when toggled); faces Mario (x >= hers: flag 0)               (confirmed)
//   touch        starts the rescue: the camera runs on to the page edge, ThankWord is shown, the stage ends 256 ticks
//                (0x100) after the rescue began                                                                         (confirmed number; the scroll inferred)
//   IsReal       true: the ending that ends the stage; false: the same scene here                                      (property confirmed; difference inferred away)
struct Princess {
    float x, y;
    bool isReal = true;
    std::string thankWord;
    bool rescued = false;
    bool touches(float l, float t, float r, float b) const { return l <= x + 8 && x - 8 <= r && t <= y && y - 24 <= b; }
    bool facesLeft(float marioX) const { return marioX < x; }
    int frame() const { return 33; }
    static constexpr int kRescueTicks = 0x100;
};

}  // namespace mvr
