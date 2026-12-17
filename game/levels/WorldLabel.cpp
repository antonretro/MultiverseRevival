#include "game/levels/WorldLabel.h"
#include <cctype>
#include <filesystem>
#include "game/levels/PlayModes.h"

namespace mvr::worldlabel {

namespace {
bool digit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool alnum(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; }
}  // namespace

bool isWorldNumber(const std::string& s) {
    const size_t dash = s.find('-');
    if (dash == std::string::npos || dash == 0 || dash + 1 >= s.size()) return false;
    for (size_t i = 0; i < s.size(); ++i)
        if (i != dash && !digit(s[i])) return false;
    return true;
}

std::string fromTitle(const std::string& title) {
    for (size_t i = 0; i < title.size(); ++i) {
        if (!digit(title[i]) || (i > 0 && alnum(title[i - 1]))) continue;
        size_t j = i;
        while (j < title.size() && digit(title[j])) ++j;
        if (j + 1 >= title.size() || title[j] != '-' || !digit(title[j + 1])) continue;
        size_t k = j + 1;
        while (k < title.size() && digit(title[k])) ++k;
        if (k < title.size() && alnum(title[k])) continue;  // "1-4a" is no world number
        return title.substr(i, k - i);
    }
    return {};
}

int packPosition(const StagePackInfo& pack, const std::string& file, const std::function<std::string(const std::string&)>& nextNameOf) {
    namespace fs = std::filesystem;
    // Lexical only: fs::equivalent asks the OS, which knows nothing of the 3DS .pak VFS (review).
    const std::string key = fs::path(file).lexically_normal().generic_string();
    auto same = [&](const std::string& a) { return a == file || fs::path(a).lexically_normal().generic_string() == key; };
    std::string cur = firstStage(pack);
    for (int n = 1; !cur.empty() && n <= static_cast<int>(pack.stages.size()); ++n) {
        if (same(cur)) return n;
        cur = nextStage(pack, cur, nextNameOf ? nextNameOf(cur) : std::string());
    }
    return 0;
}

std::string packLabel(const std::string& fileStem, int position) {
    if (isWorldNumber(fileStem)) return fileStem;
    return position > 0 ? "1-" + std::to_string(position) : std::string();
}

std::string hudWorld(const std::string& placeLabel, const std::string& fileStem, const std::string& title) {
    if (!placeLabel.empty()) return placeLabel;
    if (isWorldNumber(fileStem)) return fileStem;
    if (std::string t = fromTitle(title); !t.empty()) return t;
    return fileStem;
}

Lines layout21(const std::string& name) {
    Lines l;
    if (name.size() <= 3) { l.top = name; l.indentHalves = 2; }
    else if (name.size() == 4) { l.top = name; l.indentHalves = 1; }
    else { l.top = name.substr(0, 5); l.bottom = name.substr(5); }
    return l;
}

}  // namespace mvr::worldlabel
