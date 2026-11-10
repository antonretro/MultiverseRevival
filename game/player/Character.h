#pragma once
#include <array>
#include <string>
#include <string_view>

namespace mvr::character {

// Playable characters (R3, ours): the Options > Character choice. The original's selection names are "Mario", "Luigi",
// "Toad" and "Peach" (Demo 2.1 FUN_00554dd0 looks them up in that order; confirmed as strings). The 2019 build also
// has "NyleLuigi" (a separate sheet set, not offered here).
//
// Sprites: Mario's sheets are Resources/Sprite/Mario<Form>.sprite. Other characters use the same names with the prefix
// swapped: LuigiSmall, ToadBig, ... (the 2019 / Demo builds build "Luigi%ls" and "Toad%ls" the same way; confirmed).
// The Demo 2.1 data has Peach sheets (PeachSmall, PeachBig, ...); v5.22 has none, so Peach falls back to Mario's there.
inline constexpr std::array<const char*, 4> kNames = {"Mario", "Luigi", "Toad", "Peach"};

inline bool isName(std::string_view s) {
    for (const char* n : kNames)
        if (s == n) return true;
    return false;
}

// The name when it is one of kNames, else "Mario".
inline std::string normalize(std::string_view s) { return isName(s) ? std::string(s) : std::string("Mario"); }

// Mario's sheet name with the character's prefix: sheetFor("Luigi", "MarioSmall") == "LuigiSmall".
// Every Mario sheet name starts with "Mario"; anything shorter is returned unchanged.
inline std::string sheetFor(std::string_view character, std::string_view marioSheet) {
    if (marioSheet.size() < 5) return std::string(marioSheet);
    return std::string(character) + std::string(marioSheet.substr(5));
}

// HudValues::Character index (Mario 0, Luigi 1, Toad 2, Peach 3). Unknown names give Mario.
inline int hudIndex(std::string_view s) {
    for (size_t i = 0; i < kNames.size(); ++i)
        if (s == kNames[i]) return static_cast<int>(i);
    return 0;
}

}  // namespace mvr::character
