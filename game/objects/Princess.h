#pragma once
#include <string>

namespace mvr {

// 6007 Princess: touching her ends the stage after she has thanked Mario.
// Original: Princess (EventFactory case 0x1777) ctor @ 0x00595e30, properties vf2 @ 0x00595f00 (IsReal, ThankWord), size
// vf232 @ 0x00596080, touch vf208 @ 0x005960b0, tick vf32 @ 0x005963b0, draw vf40 @ 0x005964f0; GameStateRescuePrincess
// (0x2e?) vf3 / vf4 @ 0x004f0d10. Status: confirmed unless marked.
//   size         16 x 24, frames MapObject.sprite 33 (Toad), 34 (the real princess, IsReal); faces Mario (x >= hers: flag 0)               (confirmed)
//   touch        starts the rescue: the camera runs on to the page edge, ThankWord is shown, the stage ends 256 ticks
//                (0x100) after the rescue began                                                                         (confirmed number; the scroll inferred)
//   IsReal       absent = false: Toad, "ANOTHER CASTLE!"; true: the princess, the last words and the song "Ending"      (confirmed)
struct Princess {
    float x, y;
    bool isReal = false;
    std::string thankWord;
    bool rescued = false;
    bool touches(float l, float t, float r, float b) const { return l <= x + 8 && x - 8 <= r && t <= y && y - 24 <= b; }
    bool facesLeft(float marioX) const { return marioX < x; }
    int frame() const { return isReal ? 34 : 33; }  // Demo 2.1 draw @ 0x4db6b0: (IsReal != 0) + 33 [C]
    static constexpr int kRescueTicks = 0x100;
};

// What the original writes when she has no ThankWord (Demo 2.1 GameStateRescuePrincess, _global.c l.431060-431330; the same in v7.8)
// [C]: plain game font, places in the 256 px page at the right of the screen, 80 px down; ticks from the first word.
namespace rescuewords {
struct Line { int tick, x, y; const char* text; };  // {NAME} = who is played
inline constexpr Line kToad[] = {{0, 0x40, 0, "THANK YOU {NAME}!"}, {0x80, 0x28, 0x20, "BUT OUR PRINCESS IS IN"}, {0x80, 0x28, 0x30, "ANOTHER CASTLE!"}};
inline constexpr Line kReal[] = {{0, 0x40, 0, "THANK YOU {NAME}!"}, {0x80, 0x38, 0x20, "YOUR QUEST IS OVER."},
                                 {0x100, 0x30, 0x30, "ANOTHER QUEST COMING"}, {0x100, 0x6e, 0x40, "SOON..."}};
inline constexpr int kTop = 0x50, kPage = 256;
inline constexpr int kToadEnd = 0x100;                    // Toad: the stage ends
inline constexpr int kEndingSong = 0x200, kRealEnd = 0x280;  // the real one: "Ending" plays, and from here on the stage ends with it
inline constexpr int kRealLimit = 0x280 + 60 * 60;        // ours: a song that never says it is over does not hold the stage for ever
}  // namespace rescuewords

}  // namespace mvr
