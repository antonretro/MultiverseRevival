#pragma once
// Text a level carries (Message Block, NPC, Speech Point, the princess's thanks): escapes and wrapping.
//   [C] The 2019 GameStateMessageBlock replaces the two characters "\n" (backslash, n) with a line break before it shows
//       the message (vfunction3 @ 0x005013xx: FUN_004305d0 with L"\\n" -> L"\n", strings at 0x007A7DD4 / 0x007A7DD0).
//   ours: "\r\n" written the same way, "\t" (and real tabs) as a space, real CR LF as one break; word wrap by the font's
//       measured width (a word wider than the line is split), so a long message never runs off the screen.
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace mvr {

class BitmapFont;

// Level text as it should be shown: escape sequences turned into line breaks / spaces.
std::string unescapeLevelText(std::string_view raw);
// Lines that each fit `width` pixels in `font` (hard breaks kept, words wrapped, over-long words split).
std::vector<std::string> wrapLevelText(const BitmapFont& font, std::string_view text, int width);
// One line that fits `width` pixels: cut and ended with "..." when it would not (ours: text never runs out of its box).
std::string fitText(const BitmapFont& font, std::string_view text, int width);

// A speech bubble `width` wide whose ideal left edge is `left`: kept inside a view `viewW` wide (ours: a bubble over a
// speaker near the edge used to run out of the window and cut its text). A bubble wider than the view sits at the margin.
inline int clampBubbleLeft(int left, int width, int viewW, int margin = 2) {
    return std::clamp(left, margin, std::max(margin, viewW - width - margin));
}

}  // namespace mvr
