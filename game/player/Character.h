#pragma once
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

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
inline constexpr int kYellowToad = 3;  // index of Yellow Toad in kNames
inline constexpr int kToad = 2;        // index of the Blue Toad in kNames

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

// The stage intro's character select (Demo 2.1 [C]: StageIntroVisualizerV4 FUN_0065e450 / V3 FUN_00661020, input FUN_0065f6c0,
// recovery/export/MarioDemo21/decomp). 2.1 splits the stage's PlayableCharacters (Stage default "Mario", _global.c:278241) at ",",
// keeps the names the style supports (FUN_005bd440) and takes the first 5. 0 left: Mario (0x1b59 = 7001); 1: that one, no select;
// 2+: the select screen, the FIRST name highlighted, Left / Right wrap around (MenuTok), confirm picks, the intro waits for the
// pick. Only on the first entry: after a death / time-up the intro keeps the hero (GameStateStageIntro FUN_0062eff0 sets the flag
// +0x24 only when the attempt count +0x418 is 0). 2.1's names: Mario 7001, Luigi 7002, Toad 7003, Peach 7004 (FUN_00554b00).
// Test play from the editor picks rand() % n of the same list instead (FUN_0058e700); ours keeps the editor's own hero picker.
// Ours, the roster rule: a listed "Toad" offers the Blue Toad and, right after it, the Yellow Toad; Peach only with a real Peach
// sheet (`playable`); a stage that lists nobody offers every playable hero in kNames order (Mario, Luigi, Blue / Yellow Toad, Peach).
// Returns indices into kNames, never empty (Mario when nothing is playable).
// introListed: the stage's own names after 2.1's filter (known, playable, first 5); its size decides the select (2+).
// A listed "YellowToad" (ours, 2.1 has no such name) counts as its own entry.
template <typename Playable>
inline std::vector<std::string> introListed(const std::vector<std::string>& listed, Playable playable) {
    std::vector<std::string> out;
    for (const std::string& n : listed) {
        if (out.size() >= 5) break;  // 2.1's first 5 supported names
        if (!isName(n) || !playable(n)) continue;  // a repeated name still takes one of the 5 places, as in 2.1
        out.push_back(n);
    }
    return out;
}

template <typename Playable>
inline std::vector<int> introRoster(const std::vector<std::string>& listed, Playable playable) {
    std::vector<int> out;
    auto add = [&](const char* n) {
        const int i = index(n);
        if (std::string_view(kNames[static_cast<size_t>(i)]) == n && playable(std::string(n)) &&
            std::find(out.begin(), out.end(), i) == out.end())
            out.push_back(i);
    };
    if (listed.empty()) {
        for (const char* n : kNames) add(n);
    } else {
        for (const std::string& n : introListed(listed, playable)) {
            add(kNames[static_cast<size_t>(index(n))]);
            if (n == "Toad") add("YellowToad");
        }
    }
    if (out.empty()) out.push_back(0);
    return out;
}

// What the stage intro card does (AppContext::showIntro). The blocking select only when the stage itself lists 2+ playable
// heroes (2.1); a stage that lists nobody keeps the old non-blocking card (150 frames, the Options hero, Anthony: "why do a
// bunch of characters show up?"). After a death / time-up: the hero in play only, no select. `startAs`: the hero to switch to
// before the card opens (2.1 starts on the first listed name), empty to keep the current one; never with Skip Stage Intro on
// (no card to pick on: the Options hero plays when the stage lists it, LevelViewer::stageCharacter).
struct IntroPlan {
    std::vector<int> roster;
    bool selecting = false;
    std::string startAs;
};
template <typename Playable>
inline IntroPlan introPlan(const std::vector<std::string>& listed, Playable playable, std::string_view current, bool afterDeath,
                           bool skipIntro) {
    IntroPlan p;
    p.roster = afterDeath ? std::vector<int>{index(current)} : introRoster(listed, playable);
    p.selecting = !afterDeath && !skipIntro && introListed(listed, playable).size() >= 2 && p.roster.size() > 1;
    if (p.selecting) {
        const std::string first = kNames[static_cast<size_t>(p.roster.front())];
        if (current != first) p.startAs = first;
    }
    return p;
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
