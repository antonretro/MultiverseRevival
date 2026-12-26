#pragma once
// A level's tags and the maker's comment.
//
// "Tags" is the original's own key on the main stage: a comma list ("Traditional,Speedrun,PixelArtX,Short", the Demo 2.1
// levels). The names and rules are the original editor's [C] (demo2.1 MarioMapEditor.exe, table @0xec870, dialog
// 0x4ec3f6 .. 0x4ecedc, notes 1-3):
//   - at most 4; "Exclude from challenge" and the forced tags do not count
//   - Long / Short, For beginners / Extreme hell + Troll, and Automatic / Traditional + Puzzle + Action + Speedrun +
//     Adventure + Tutorial + Troll switch each other off
//   - PixelArtX, Custom life and Custom enemy are set by the editor itself. When exactly is ours: the level holds pixel
//     art, its own number of lives, or a custom enemy [I].
// Contest No.1-3, CTL, Official, Broken and Buggy are given by a moderator: kept when a file has them, never offered.
//
// "MVRComment" (ours): the maker's comment, one of kComments. Never free text (no moderation): any other text in a file is
// not shown.
#include <algorithm>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr::leveltags {

inline constexpr int kMax = 4;
inline constexpr const char* kKey = "Tags";
inline constexpr const char* kCommentKey = "MVRComment";
inline constexpr const char* kExclude = "Exclude from challenge";

// The tags a maker picks, in the original's order.
inline constexpr const char* kPickable[] = {
    "Traditional", "Puzzle", "Action", "Speedrun", "Automatic", "Adventure", "For beginners", "Tutorial", "Extreme hell", "Autoscroll",
    "Vertical", "Long", "Short", "Troll", "Remake", "Technical", "Shell", "Precision", "Music", kExclude};
inline constexpr const char* kForced[] = {"PixelArtX", "Custom life", "Custom enemy"};
inline constexpr const char* kGiven[] = {"Contest No.1", "Contest No.2", "Contest No.3", "CTL", "Official", "Broken", "Buggy"};

inline constexpr const char* kComments[] = {
    "", "Good luck!", "Have fun!", "My first level!", "Thanks for playing!", "Look for the secrets!", "Take your time!", "Can you beat my time?",
    "Hard, but fair!", "Easy and relaxing", "Watch your step!", "Turn the music up!", "Try to get every coin!", "Made with friends"};

template <size_t N>
inline bool in(const char* const (&list)[N], const std::string& t) {
    return std::any_of(std::begin(list), std::end(list), [&](const char* s) { return t == s; });
}
inline bool known(const std::string& t) { return in(kPickable, t) || in(kForced, t) || in(kGiven, t); }
inline bool counts(const std::string& t) { return in(kPickable, t) && t != kExclude; }

inline std::vector<std::string> split(const std::string& s) {
    std::vector<std::string> out;
    for (size_t a = 0; a <= s.size();) {
        const size_t b = std::min(s.find(',', a), s.size());
        size_t x = a, y = b;
        while (x < y && s[x] == ' ') ++x;
        while (y > x && s[y - 1] == ' ') --y;
        std::string t = s.substr(x, y - x);
        if (!t.empty() && std::find(out.begin(), out.end(), t) == out.end()) out.push_back(std::move(t));
        a = b + 1;
    }
    return out;
}
inline std::string join(const std::vector<std::string>& tags) {
    std::string s;
    for (const std::string& t : tags) s += (s.empty() ? "" : ",") + t;
    return s;
}
inline std::vector<std::string> read(const nlohmann::json& level) {
    const auto it = level.is_object() ? level.find(kKey) : level.end();
    return level.is_object() && it != level.end() && it->is_string() ? split(it->get<std::string>()) : std::vector<std::string>{};
}
// Only names of the table: a file's own words never reach the screen.
inline std::vector<std::string> shown(const nlohmann::json& level) {
    std::vector<std::string> v = read(level);
    v.erase(std::remove_if(v.begin(), v.end(), [](const std::string& t) { return !known(t) || t == kExclude; }), v.end());
    return v;
}
inline std::string comment(const nlohmann::json& level) {
    const auto it = level.is_object() ? level.find(kCommentKey) : level.end();
    const std::string s = level.is_object() && it != level.end() && it->is_string() ? it->get<std::string>() : std::string();
    return in(kComments, s) ? s : std::string();
}
inline void write(nlohmann::json& level, const std::vector<std::string>& tags) {
    if (tags.empty()) level.erase(kKey);
    else level[kKey] = join(tags);
}
inline int count(const std::vector<std::string>& tags) {
    return static_cast<int>(std::count_if(tags.begin(), tags.end(), [](const std::string& t) { return counts(t); }));
}

// The tags `t` switches off when it is picked.
inline bool against(const std::string& a, const std::string& b) {
    const auto one = [](const std::string& x, const std::string& y) {
        if (x == "Long") return y == "Short";
        if (x == "For beginners") return y == "Extreme hell" || y == "Troll";
        if (x == "Automatic")
            return y == "Traditional" || y == "Puzzle" || y == "Action" || y == "Speedrun" || y == "Adventure" || y == "Tutorial" || y == "Troll";
        return false;
    };
    return one(a, b) || one(b, a);
}

// Picks or drops a tag. False: there are 4 already (nothing changes).
inline bool toggle(std::vector<std::string>& tags, const std::string& t) {
    if (const auto it = std::find(tags.begin(), tags.end(), t); it != tags.end()) {
        tags.erase(it);
        return true;
    }
    std::vector<std::string> next = tags;
    next.erase(std::remove_if(next.begin(), next.end(), [&](const std::string& o) { return against(o, t); }), next.end());
    next.push_back(t);
    if (counts(t) && count(next) > kMax) return false;
    tags = std::move(next);
    return true;
}

// The level's tags with the forced ones set from what it holds (a save in the editor). `level`: the whole file, sub-stages too.
inline std::vector<std::string> withForced(const nlohmann::json& level) {
    if (!level.is_object()) return {};
    const auto holds = [&](const char* key) {
        const auto has = [&](const nlohmann::json& s) {
            const auto it = s.find(key);
            return it != s.end() && it->is_array() && !it->empty();
        };
        if (has(level)) return true;
        if (const auto subs = level.find("SubStage"); subs != level.end() && subs->is_array())
            for (const auto& s : *subs)
                if (s.is_object() && has(s)) return true;
        return false;
    };
    const auto lives = level.find("InitialLifeCount");
    const bool on[] = {holds("Texture"), lives != level.end() && lives->is_number_integer(), holds("CustomEnemyTemplate")};
    std::vector<std::string> tags = read(level);
    for (size_t i = 0; i < std::size(kForced); ++i) {
        const auto it = std::find(tags.begin(), tags.end(), kForced[i]);
        if (on[i] && it == tags.end()) tags.push_back(kForced[i]);
        else if (!on[i] && it != tags.end()) tags.erase(it);
    }
    return tags;
}

}  // namespace mvr::leveltags
