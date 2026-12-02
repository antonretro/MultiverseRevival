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
// The roster (Anthony: Mario, Luigi, Blue Toad and Yellow Toad in every style; Peach a 5th choice only in styles that have a real Peach
// sheet). "Toad" is the Blue Toad; "YellowToad" has sheets of its own (YellowToadSmall ...: the style's Toad with the blue turned yellow).
inline constexpr std::array<const char*, 5> kNames = {"Mario", "Luigi", "Toad", "YellowToad", "Peach"};
inline constexpr int kCount = 5;
inline constexpr int kPeach = 4;  // index of Peach in kNames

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

// Position in kNames (Mario 0 ... Peach 4); unknown names give Mario.
inline int index(std::string_view s) {
    for (size_t i = 0; i < kNames.size(); ++i)
        if (s == kNames[i]) return static_cast<int>(i);
    return 0;
}

// The character whose rules and sheets a name plays by: Yellow Toad uses Toad's physics, hitbox, power-up list and style permission.
inline std::string baseName(std::string_view s) { return s == "YellowToad" ? std::string("Toad") : std::string(s); }

// The name the player reads ("Toad" is the Blue Toad).
inline const char* displayName(std::string_view s) {
    if (s == "Toad") return "Blue Toad";
    if (s == "YellowToad") return "Yellow Toad";
    for (const char* n : kNames)
        if (s == n) return n;
    return "Mario";
}

// HudValues::Character index (Mario 0, Luigi 1, Toad 2, Peach 3): Yellow Toad wears Toad's HUD head. Unknown names give Mario.
inline int hudIndex(std::string_view s) {
    if (s == "YellowToad") return 2;
    if (s == "Peach") return 3;
    for (size_t i = 0; i < 3; ++i)
        if (s == kNames[i]) return static_cast<int>(i);
    return 0;
}

}  // namespace mvr::character
