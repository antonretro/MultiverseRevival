#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include <string_view>
#include "game/levels/LevelLibrary.h"

namespace mvr {

// The bundled Candy Nights adventure includes hub and ending rooms. Only its
// numbered levels (including the Classic variations) work as individual stops.
inline bool challengeCourse(std::string_view group, std::string_view name) {
    const auto split = group.rfind(" / ");
    if (split == std::string_view::npos) return false;
    group.remove_prefix(split + 3);
    if (group == "Single stages") return true;
    if (group != "CandyNights") return false;
    if (name.substr(0, 7) == "Classic") name.remove_prefix(7);
    return name.size() == 3 && name[0] >= '1' && name[0] <= '3' &&
           name[1] == '-' && name[2] >= '1' && name[2] <= '4';
}

// May this level come up? v7.8 leaves out uploads tagged #Broken, #Buggy or #Automatic, and with "ChallengeExcludeHDGameTheme" the
// ones in an HD style [C]. A sub area in an HD style counts too (ours). Tags and styles a level's info does not have yet do not block it.
inline bool challengeAllows(const LevelInfo& lv, bool noHd, const std::function<bool(const std::string&)>& isHd) {
    if (lv.broken) return false;
    for (const char* t : {"Broken", "Buggy", "Automatic"})
        if (std::find(lv.tags.begin(), lv.tags.end(), t) != lv.tags.end()) return false;
    if (!noHd) return true;
    return !isHd(lv.style) && std::none_of(lv.subStyles.begin(), lv.subStyles.end(), isHd);
}

}  // namespace mvr
