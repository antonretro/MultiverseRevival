#pragma once
#include <string_view>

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

}  // namespace mvr
