#pragma once
#include <cstdint>
#include <string>
#include <string_view>

// Button shapes inside UI text (ours): PlayStation's cross / circle / square / triangle are drawn as shapes, not words.
// They travel in strings as private-use characters (U+E100..U+E103, 3 UTF-8 bytes); BitmapFont (pixel text) and the
// kit's smooth text measure and draw them like any letter. engine/platform/GamePad.cpp uses them for PadStyle::PlayStation.
namespace mvr::glyph {

constexpr unsigned kCross = 0xE100, kCircle = 0xE101, kSquare = 0xE102, kTriangle = 0xE103;
// The coin icon of the original's text (Demo 2.1 text renderer @0060df00 [C]: '$' draws Font.png glyph 3, the coin):
// a level's text turns '$' into this (fillDialogueTokens).
constexpr unsigned kCoin = 0xE104;

constexpr bool isGlyph(unsigned cp) { return cp >= kCross && cp <= kCoin; }

// UTF-8 of a glyph character ("\xEE\x84\x80" for the cross).
inline std::string utf8(unsigned cp) {
    return std::string{static_cast<char>(0xE0 | (cp >> 12)), static_cast<char>(0x80 | ((cp >> 6) & 0x3F)), static_cast<char>(0x80 | (cp & 0x3F))};
}
// The glyph at s[i] (0 when none); its byte length is 3.
inline unsigned at(const std::string_view s, size_t i) {
    if (i + 2 >= s.size() || static_cast<unsigned char>(s[i]) != 0xEE || static_cast<unsigned char>(s[i + 1]) != 0x84) return 0;
    const unsigned cp = 0xE100 | (static_cast<unsigned char>(s[i + 2]) & 0x3F);
    return isGlyph(cp) ? cp : 0;
}
// PlayStation's own colours (0xAARRGGBB): blue cross, red circle, pink square, green triangle.
constexpr uint32_t colour(unsigned cp) {
    return cp == kCross ? 0xFF7CB2E8u : cp == kCircle ? 0xFFFF6B6Bu : cp == kSquare ? 0xFFE89AD6u : cp == kCoin ? 0xFFF8C030u
                                                                                                                : 0xFF4FD9A8u;
}

}  // namespace mvr::glyph
