#include "game/levels/LevelLibrary.h"
#include "engine/platform/Vfs.h"
#include "game/profile/Profile.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string_view>
#include <nlohmann/json.hpp>
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "engine/assets/LevelFormat.h"
#include "game/levels/LevelTags.h"
#include "game/levels/DesignFingerprint.h"

namespace mvr {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

bool isLevelFile(const fs::path& p) { return levelfile::isLevelPath(p); }  // .mmr, .sfmb_map, .map (#122)

int64_t toUnix(fs::file_time_type t) {
#ifdef _LIBCPP_VERSION  // libc++ (Android NDK) has no clock_cast: shift by the two clocks' "now"
    const auto sys = std::chrono::system_clock::now() +
                     std::chrono::duration_cast<std::chrono::system_clock::duration>(t - fs::file_time_type::clock::now());
#else
    const auto sys = std::chrono::clock_cast<std::chrono::system_clock>(t);
#endif
    return std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch()).count();
}

int64_t fileTime(const fs::path& p) {
    std::error_code ec;
    const auto t = fs::last_write_time(p, ec);
    return ec ? 0 : toUnix(t);
}

LevelInfo infoFor(const fs::path& p, LevelSource source, std::string group) {
    LevelInfo lv;
    lv.path = p.string();
    lv.name = p.stem().string();
    lv.group = std::move(group);
    lv.source = source;
    std::error_code ec;
    lv.bytes = static_cast<int64_t>(fs::file_size(p, ec));
    lv.mtime = fileTime(p);
    return lv;
}

// From a directory entry: size and time come with the listing on Windows (no extra file opens).
LevelInfo infoFor(const fs::directory_entry& e, LevelSource source, std::string group) {
    LevelInfo lv;
    lv.path = e.path().string();
    lv.name = e.path().stem().string();
    lv.group = std::move(group);
    lv.source = source;
    std::error_code ec;
    lv.bytes = static_cast<int64_t>(e.file_size(ec));
    const auto t = e.last_write_time(ec);
    lv.mtime = ec ? 0 : toUnix(t);
    return lv;
}

// From a packed / merged listing (engine/platform/Vfs.h): packed files have no time.
LevelInfo infoFor(const vfs::Entry& e, LevelSource source, std::string group) {
    std::error_code ec;
    if (!vfs::mounted() || fs::exists(e.path(), ec)) return infoFor(e.path(), source, std::move(group));
    LevelInfo lv;
    lv.path = e.path().string();
    lv.name = e.path().stem().string();
    lv.group = std::move(group);
    lv.source = source;
    lv.bytes = e.file_size();
    return lv;
}

std::vector<LevelInfo> scanFolder(const fs::path& dir, LevelSource source, const std::string& group) {
    std::vector<LevelInfo> out;
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return out;
    for (const auto& e : fs::directory_iterator(dir, ec))
        if (e.is_regular_file() && isLevelFile(e.path())) out.push_back(infoFor(e, source, group));
    // "X.sfmb_map" saved in Revival became "X.mmr" beside it: one card, the .mmr; the old file stays on disk (#122).
    levelfile::dropLegacyTwins(out, [](const LevelInfo& lv) { return fs::path(lv.path); });
    std::sort(out.begin(), out.end(), [](const LevelInfo& a, const LevelInfo& b) {
        return a.mtime != b.mtime ? a.mtime > b.mtime : a.name < b.name;
    });
    return out;
}

}  // namespace

bool containsNoCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    return std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(),
                       [](char a, char b) { return lower(a) == lower(b); }) != haystack.end();
}

namespace {
// Base letters for U+00C0..U+00FF (Latin-1): "" = none (multiplication / division signs), "ss" for the sharp s, ae / AE for the ligatures.
const char* const kLatin1[64] = {"A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I",
                                 "D", "N", "O", "O", "O", "O", "O", "x", "O", "U", "U", "U", "U", "Y", "Th", "ss",
                                 "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
                                 "d", "n", "o", "o", "o", "o", "o", "", "o", "u", "u", "u", "u", "y", "th", "y"};
}  // namespace

std::string cleanForFont(std::string_view text) {
    std::string out;
    bool space = true;  // swallow leading and repeated spaces
    auto put = [&](const char* s) {
        for (const char* p = s; *p; ++p) {
            if (*p == ' ') {
                if (!space) out += ' ';
                space = true;
            } else {
                out += *p;
                space = false;
            }
        }
    };
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        unsigned cp = c;
        size_t len = 1;
        if (c >= 0xF0 && i + 3 < text.size() + 0 && (c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; }
        else if (c >= 0xE0 && (c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; }
        else if (c >= 0xC0 && (c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; }
        else if (c >= 0x80) { ++i; continue; }  // a stray continuation byte: drop
        if (i + len > text.size()) break;
        bool bad = false;
        for (size_t k = 1; k < len; ++k) {
            const unsigned char cc = static_cast<unsigned char>(text[i + k]);
            if ((cc & 0xC0) != 0x80) { bad = true; break; }
            cp = (cp << 6) | (cc & 0x3F);
        }
        i += bad ? 1 : len;
        if (bad) continue;
        if (cp == 0x1B && i < text.size() && text[i] == '[') {  // an ANSI colour / cursor sequence: ESC [ ... final byte, all dropped
            ++i;
            while (i < text.size() && !(static_cast<unsigned char>(text[i]) >= 0x40 && static_cast<unsigned char>(text[i]) <= 0x7E)) ++i;
            if (i < text.size()) ++i;
            continue;
        }
        if (cp == '\t' || cp == '\n' || cp == '\r') put(" ");
        else if (cp >= 0x20 && cp < 0x7F) { const char one[2] = {static_cast<char>(cp), 0}; put(one); }
        else if (cp >= 0xC0 && cp <= 0xFF) put(kLatin1[cp - 0xC0]);
        else if (cp == 0xA0) put(" ");
        else if (cp == 0x2018 || cp == 0x2019 || cp == 0x2032) put("'");
        else if (cp == 0x201C || cp == 0x201D) put("\"");
        else if (cp >= 0x2010 && cp <= 0x2015) put("-");
        else if (cp == 0x2026) put("...");
        // everything else (control codes, escape bytes, CJK, emoji, private use) is dropped
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

bool looksNumeric(const std::string& s) {
    bool digit = false;
    for (unsigned char c : s) {
        if (std::isdigit(c)) digit = true;
        else if (c != '-' && c != '.' && c != '_' && c != ' ') return false;
    }
    return digit;
}

std::string stripOnlineId(const std::string& name) {
    const size_t a = name.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return std::string();
    std::string n = name.substr(a, name.find_last_not_of(" \t\r\n") - a + 1);
    const size_t at = n.rfind(" [");
    if (at != std::string::npos && at > 0 && n.size() > at + 3 && n.back() == ']' &&
        n.find_first_not_of("0123456789", at + 2) == n.size() - 1)
        n.resize(n.find_last_not_of(' ', at) + 1);
    return n;
}

std::string displayNameFor(const std::string& fileStem, const std::string& title) {
    const std::string t = cleanForFont(stripOnlineId(title)), stem = cleanForFont(stripOnlineId(fileStem));
    if (!t.empty() && !looksNumeric(t)) return t;
    if (!stem.empty() && !looksNumeric(stem)) return stem;
    const std::string num = !stem.empty() ? stem : t;
    if (num.empty()) return "Untitled level";
    // "8-13": a world-stage number, the way the Classic packs name their stages.
    const size_t dash = num.find('-');
    if (dash != std::string::npos && dash > 0 && dash + 1 < num.size() && num.find_first_not_of("0123456789") == dash &&
        num.find_first_not_of("0123456789", dash + 1) == std::string::npos)
        return "World " + num;
    std::string digits = num;
    if (digits.find_first_not_of("0123456789") == std::string::npos && digits.size() < 4) digits.insert(0, 4 - digits.size(), '0');
    return "Level " + digits;
}

bool matches(const LevelInfo& lv, const LevelFilter& f) {
    if (!f.group.empty() && lv.group != f.group) return false;
    if (!f.style.empty() && lv.style != f.style) return false;
    if (!f.theme.empty() && lv.theme != f.theme) return false;
    // A level whose theme is not known (not read yet, or none in the file) stays in the list under a Theme type filter.
    if (!f.themeType.empty() && !lv.theme.empty() && themeTypeOf(lv.theme) != f.themeType) return false;
    if (!containsNoCase(lv.creator, f.creator)) return false;
    if (std::any_of(lv.tags.begin(), lv.tags.end(), [&](const std::string& t) { return !f.title.empty() && containsNoCase(t, f.title); })) return true;
    return containsNoCase(lv.name, f.title) || containsNoCase(lv.title, f.title) || containsNoCase(displayName(lv), f.title);
}

std::string themeTypeOf(const std::string& theme) {
    if (theme.empty()) return {};
    // Whole words only ("Waterfall" is not water, "Start" not star, "Thousand" not sand): the name split at spaces, '_' / '-',
    // digits and CamelCase humps ("SnowNightNSMBU" -> snow night nsmbu), lower case. Two neighbours joined count as a word too
    // ("AirShip" -> airship, "GhostHouse" -> ghosthouse).
    std::vector<std::string> words;
    {
        std::string cur;
        auto flush = [&] { if (!cur.empty()) { words.push_back(cur); cur.clear(); } };
        for (size_t i = 0; i < theme.size(); ++i) {
            const char c = theme[i];
            const bool up = c >= 'A' && c <= 'Z', low = c >= 'a' && c <= 'z', dig = c >= '0' && c <= '9';
            if (!up && !low && !dig) { flush(); continue; }
            const char p = i ? theme[i - 1] : ' ';
            const bool pUp = p >= 'A' && p <= 'Z', pLow = p >= 'a' && p <= 'z', pDig = p >= '0' && p <= '9';
            const bool nLow = i + 1 < theme.size() && theme[i + 1] >= 'a' && theme[i + 1] <= 'z';
            if (!cur.empty() && ((up && (pLow || pDig || (pUp && nLow))) || (dig != pDig))) flush();
            cur += lower(c);
        }
        flush();
        const size_t n = words.size();
        for (size_t i = 0; i + 1 < n; ++i) words.push_back(words[i] + words[i + 1]);
    }
    auto has = [&](std::initializer_list<const char*> list) {
        for (const char* w : list)
            if (std::find(words.begin(), words.end(), w) != words.end()) return true;
        return false;
    };
    // First match wins, in kThemeTypes order ("UndergroundDesert" is Underground, "SunkenShip" Underwater, "DesertCave" Underground).
    if (has({"underground", "cave", "caves", "mine", "mines", "sewer", "sewers"})) return "Underground";
    if (has({"underwater", "water", "sunken", "ocean", "sea", "seaside", "beach", "bay"})) return "Underwater";
    if (has({"castle", "fortress", "palace", "tower", "bowser"})) return "Castle";
    if (has({"ghost", "ghose", "ghosthouse", "haunted", "spooky"})) return "Ghost house";
    if (has({"airship", "ship", "tank"})) return "Airship";
    if (has({"snow", "ice", "frozen", "winter"})) return "Snow";
    if (has({"volcano", "lava", "fire"})) return "Volcano";
    if (has({"desert", "sand"})) return "Desert";
    if (has({"forest", "jungle", "wood", "woods", "autumn"})) return "Forest";
    if (has({"sky", "athletic", "cloud", "clouds", "space", "star"})) return "Sky";
    return "Overworld";
}

std::string levelSortLabel(LevelSort s) {
    const char* key = s.by == 1 ? "Game style" : s.by == 2 ? "Theme" : s.byTime ? "Saved time" : "Name";
    return std::string(key) + (s.descending ? "-" : "+");
}

// Name+, Name-, Saved time+, Saved time-, Game style+, Game style-, Theme+, Theme- (wraps).
LevelSort stepLevelSort(LevelSort s, int dir) {
    int i = (s.by == 1 ? 4 : s.by == 2 ? 6 : s.byTime ? 2 : 0) + (s.descending ? 1 : 0);
    i = ((i + dir) % 8 + 8) % 8;
    LevelSort out;
    out.byTime = i == 2 || i == 3;
    out.descending = (i % 2) == 1;
    out.by = i >= 6 ? 2 : i >= 4 ? 1 : 0;
    return out;
}

void sortLevels(const std::vector<LevelInfo>& levels, std::vector<size_t>& idx, LevelSort s) {
    std::stable_sort(idx.begin(), idx.end(), [&](size_t a, size_t b) {
        const LevelInfo &x = levels[a], &y = levels[b];
        if (s.by == 1 || s.by == 2) {  // by game style / theme, then by name; an unknown (not read yet) one goes last
            const std::string& kx = s.by == 1 ? x.style : x.theme;
            const std::string& ky = s.by == 1 ? y.style : y.theme;
            if (kx.empty() != ky.empty()) return ky.empty();
            std::string lx = kx, ly = ky;
            for (char& c : lx) c = lower(c);
            for (char& c : ly) c = lower(c);
            if (lx != ly) return s.descending ? lx > ly : lx < ly;
            std::string nx = x.name, ny = y.name;
            for (char& c : nx) c = lower(c);
            for (char& c : ny) c = lower(c);
            return nx < ny;
        }
        if (s.byTime) {
            if (x.mtime == y.mtime) return false;
            return s.descending ? x.mtime > y.mtime : x.mtime < y.mtime;
        }
        std::string nx = x.name, ny = y.name;
        for (char& c : nx) c = lower(c);
        for (char& c : ny) c = lower(c);
        if (nx == ny) return false;
        return s.descending ? nx > ny : nx < ny;
    });
}

std::vector<size_t> filterLevels(const std::vector<LevelInfo>& levels, const LevelFilter& f) {
    std::vector<size_t> out;
    out.reserve(levels.size());
    for (size_t i = 0; i < levels.size(); ++i)
        if (matches(levels[i], f)) out.push_back(i);
    return out;
}

std::vector<std::string> distinctStyles(const std::vector<LevelInfo>& levels) {
    std::set<std::string> s;
    for (const LevelInfo& lv : levels)
        if (!lv.style.empty()) s.insert(lv.style);
    return {s.begin(), s.end()};
}

std::vector<std::string> distinctThemes(const std::vector<LevelInfo>& levels, const std::string& style) {
    std::set<std::string> s;
    for (const LevelInfo& lv : levels)
        if (!lv.theme.empty() && (style.empty() || lv.style == style)) s.insert(lv.theme);
    return {s.begin(), s.end()};
}

std::vector<std::string> distinctGroups(const std::vector<LevelInfo>& levels) {
    std::vector<std::string> out;  // list order (already grouped), not alphabetical
    for (const LevelInfo& lv : levels)
        if (!lv.group.empty() && (out.empty() || out.back() != lv.group) &&
            std::find(out.begin(), out.end(), lv.group) == out.end())
            out.push_back(lv.group);
    return out;
}

std::vector<LevelInfo> scanMyLevels(const std::string& myDir) {
    std::vector<LevelInfo> out = scanFolder(myDir, LevelSource::Mine, "My levels");
    std::vector<LevelInfo> dl = scanFolder(fs::path(myDir) / "Downloaded", LevelSource::Downloaded, "Downloaded");
    for (LevelInfo& lv : dl) {  // "<Title> [<ID>]" (downloadedPath) shows as the title
        const size_t at = lv.name.rfind(" [");
        if (at != std::string::npos && at > 0 && lv.name.back() == ']') lv.name.resize(at);
    }
    out.insert(out.end(), std::make_move_iterator(dl.begin()), std::make_move_iterator(dl.end()));
    return out;
}

std::vector<LevelInfo> scanGameLevels(const std::vector<std::string>& dataDirs) {
    std::vector<LevelInfo> out;
    for (const std::string& root : dataDirs) {
        const fs::path mapDir = fs::path(root) / "Resources" / "Map";
        if (!vfs::isDir(mapDir)) continue;
        std::string folder = fs::path(root).filename().string();
        if (folder.empty()) folder = fs::path(root).parent_path().filename().string();
        std::vector<LevelInfo> here;
        for (const vfs::Entry& e : vfs::listRecursive(mapDir)) {
            if (!isLevelFile(e.path())) continue;
            const fs::path rel = e.path().lexically_relative(mapDir);
            const std::string pack = rel.has_parent_path() ? rel.begin()->string() : std::string("Single stages");
            here.push_back(infoFor(e, LevelSource::Game, folder + " / " + pack));
        }
        levelfile::dropLegacyTwins(here, [](const LevelInfo& lv) { return fs::path(lv.path); });  // #122
        std::sort(here.begin(), here.end(), [](const LevelInfo& a, const LevelInfo& b) {
            return a.group != b.group ? a.group < b.group : a.path < b.path;
        });
        out.insert(out.end(), std::make_move_iterator(here.begin()), std::make_move_iterator(here.end()));
    }
    return out;
}

LevelInfo levelInfoFor(const std::string& path, LevelSource source, const std::string& group) {
    return infoFor(fs::path(path), source, group);
}

std::string creditedCreator(const std::string& levelPath) {
    std::ifstream f(levelPath + ".credit.json", std::ios::binary);
    if (!f) return {};
    std::stringstream ss;
    ss << f.rdbuf();
    const nlohmann::json j = nlohmann::json::parse(ss.str(), nullptr, false);
    return j.is_object() && j.contains("author_name") && j["author_name"].is_string() ? j["author_name"].get<std::string>() : std::string();
}

std::string creditedTitle(const std::string& levelPath) {
    std::ifstream f(levelPath + ".credit.json", std::ios::binary);
    if (!f) return {};
    std::stringstream ss;
    ss << f.rdbuf();
    const nlohmann::json j = nlohmann::json::parse(ss.str(), nullptr, false);
    return j.is_object() && j.contains("title") && j["title"].is_string() ? j["title"].get<std::string>() : std::string();
}

bool loadMeta(LevelInfo& lv) {
    lv.metaLoaded = true;
    try {
        const Level level = loadLevel(lv.path);
        lv.title = level.title;
        lv.creator = level.creator;
        if (std::string c = creditedCreator(lv.path); !c.empty()) lv.creator = c;  // from the Discord server: credit its forum author
        lv.style = level.gameTheme.empty() ? "SMB" : level.gameTheme;  // the viewer's default style
        lv.theme = level.theme;
        lv.subStyles.clear();
        if (auto subs = level.raw.find("SubStage"); subs != level.raw.end() && subs->is_array())
            for (const auto& s : *subs)
                if (s.is_object())
                    if (auto g = s.find("GameTheme"); g != s.end() && g->is_string()) {
                        const std::string st = g->get<std::string>();
                        if (!st.empty() && st != lv.style && std::find(lv.subStyles.begin(), lv.subStyles.end(), st) == lv.subStyles.end())
                            lv.subStyles.push_back(st);
                    }
        lv.tags = leveltags::shown(level.raw);
        lv.comment = leveltags::comment(level.raw);
        lv.pagesW = level.widthTiles / Level::kPageTiles;
        lv.pagesH = level.heightTiles / Level::kPageTiles;
        lv.broken = false;
        return true;
    } catch (const std::exception&) {
        lv.broken = true;
        return false;
    }
}

// --- meta cache ---

void LevelMetaCache::load(const std::string& file) {
    file_ = file;
    entries_.clear();
    dirty_ = false;
    std::ifstream f(file, std::ios::binary);
    if (!f) return;
    try {
        const json j = json::parse(f);
        for (const auto& [path, e] : j.items()) {
            Entry en;
            en.bytes = e.value("bytes", int64_t{0});
            en.mtime = e.value("mtime", int64_t{0});
            en.title = e.value("title", "");
            en.creator = e.value("creator", "");
            en.style = e.value("style", "");
            en.theme = e.value("theme", "");
            en.pagesW = e.value("w", 0);
            en.pagesH = e.value("h", 0);
            en.broken = e.value("broken", false);
            if (auto s = e.find("subs"); s != e.end() && s->is_array()) {
                en.hasSubs = true;
                for (const auto& v : *s)
                    if (v.is_string()) en.subStyles.push_back(v.get<std::string>());
            }
            if (auto t = e.find("tags"); t != e.end() && t->is_array()) {
                en.hasTags = true;
                for (const auto& v : *t)
                    if (v.is_string()) en.tags.push_back(v.get<std::string>());
                en.comment = e.value("comment", "");
            }
            entries_[path] = std::move(en);
        }
    } catch (const std::exception&) {
        entries_.clear();  // a damaged cache is rebuilt
    }
}

bool LevelMetaCache::save() const {
    if (!dirty_ || file_.empty()) return true;
    json j = json::object();
    for (const auto& [path, e] : entries_)
        j[path] = {{"bytes", e.bytes}, {"mtime", e.mtime}, {"title", e.title}, {"creator", e.creator}, {"style", e.style},
                   {"theme", e.theme}, {"w", e.pagesW}, {"h", e.pagesH}, {"broken", e.broken}, {"subs", e.subStyles}, {"tags", e.tags}, {"comment", e.comment}};
    std::error_code ec;
    fs::create_directories(fs::path(file_).parent_path(), ec);
    std::ofstream f(file_, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << j.dump();
    if (!f) return false;
    const_cast<LevelMetaCache*>(this)->dirty_ = false;
    return true;
}

bool LevelMetaCache::fill(LevelInfo& lv) const {
    const auto it = entries_.find(lv.path);
    if (it == entries_.end() || it->second.bytes != lv.bytes || it->second.mtime != lv.mtime || !it->second.hasSubs || !it->second.hasTags) return false;
    const Entry& e = it->second;
    lv.subStyles = e.subStyles;
    lv.tags = e.tags;
    lv.comment = e.comment;
    lv.title = e.title;
    lv.creator = e.creator;
    lv.style = e.style;
    lv.theme = e.theme;
    lv.pagesW = e.pagesW;
    lv.pagesH = e.pagesH;
    lv.broken = e.broken;
    lv.metaLoaded = true;
    return true;
}

void LevelMetaCache::store(const LevelInfo& lv) {
    entries_[lv.path] = Entry{lv.bytes, lv.mtime, lv.title, lv.creator, lv.style, lv.theme, lv.pagesW, lv.pagesH, lv.broken, lv.subStyles, true,
                              lv.tags, lv.comment, true};
    dirty_ = true;
}

// --- file operations ---

std::string validUtf8(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const auto at = [&](size_t k) { return k < s.size() ? static_cast<unsigned char>(s[k]) : 0u; };
        const unsigned a = at(i), b = at(i + 1);
        size_t n = a < 0x80 ? 1 : a >= 0xC2 && a <= 0xDF ? 2 : (a & 0xF0) == 0xE0 ? 3 : a >= 0xF0 && a <= 0xF4 ? 4 : 0;
        for (size_t k = 1; k < n; ++k)
            if ((at(i + k) & 0xC0) != 0x80) { n = 0; break; }
        // Overlong forms, surrogates and anything above U+10FFFF: Windows refuses those too.
        if ((a == 0xE0 && b < 0xA0) || (a == 0xED && b > 0x9F) || (a == 0xF0 && b < 0x90) || (a == 0xF4 && b > 0x8F)) n = 0;
        if (n) out.append(s, i, n);
        else out += '_';
        i += n ? n : 1;
    }
    return out;
}

std::string sanitizeLevelName(const std::string& raw) {
    const std::string name = validUtf8(raw);
    std::string out;
    for (char c : name) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 32 || std::string_view("\\/:*?\"<>|").find(c) != std::string_view::npos) continue;
        out += c;
    }
    while (!out.empty() && (out.front() == ' ' || out.front() == '.')) out.erase(out.begin());
    if (out.size() > 64) {  // never through the middle of a character: Windows cannot make a path from half of one
        size_t n = 64;
        while (n > 0 && (static_cast<unsigned char>(out[n]) & 0xC0) == 0x80) --n;
        out.resize(n);
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    return out;
}

std::string uniqueLevelPath(const std::string& dir, const std::string& stem, const std::string& ext) {
    // A level name is taken by a level of ANY kind (#122): a new "X.mmr" beside an unrelated "X.sfmb_map" would hide it.
    const bool level = levelfile::isLevelExt(ext);
    auto taken = [&](const std::string& s) { return level ? levelfile::stemTaken(dir, s) : fs::exists(fs::path(dir) / (s + ext)); };
    std::string s = stem;
    for (int n = 2; taken(s); ++n) s = stem + " (" + std::to_string(n) + ")";
    return (fs::path(dir) / (s + ext)).string();
}

// An .mmr hides its legacy twin "<stem>.sfmb_map" / ".map" in the same folder (levelfile::dropLegacyTwins). When the .mmr
// moves (rename, delete to the trash), the twin moves with it to "<new stem><its ext>", with its backup, so it never pops
// back up in the lists under the old name. Nothing happens for a legacy file or a level without a twin.
static void moveLegacyTwins(const fs::path& from, const fs::path& to) {
    if (!levelfile::isMmrPath(from)) return;
    std::error_code ec;
    for (const char* ext : {levelfile::kClassicExt, levelfile::kOldMapExt}) {
        const fs::path twin = from.parent_path() / (from.stem().string() + ext);
        if (!fs::exists(twin, ec)) continue;
        const fs::path dst = to.parent_path() / (fs::path(to).stem().string() + ext);
        if (fs::exists(dst, ec) && !fs::equivalent(twin, dst, ec)) continue;  // never over another file
        fs::rename(twin, dst, ec);
        if (ec) continue;
        if (fs::exists(vfs::backupPathOf(twin), ec)) fs::rename(vfs::backupPathOf(twin), vfs::backupPathOf(dst), ec);
    }
}

FileResult renameLevel(const std::string& path, const std::string& newName) {
    FileResult r;
    const std::string name = sanitizeLevelName(newName);
    if (name.empty()) { r.error = "Name is empty"; return r; }
    const fs::path src(path);
    const fs::path dst = src.parent_path() / (name + src.extension().string());
    if (dst == src) { r.ok = true; r.path = path; return r; }
    std::error_code ec;
    // A case-only rename on Windows sees the file itself as "taken".
    if (fs::exists(dst, ec) && !fs::equivalent(src, dst, ec)) { r.error = "A level called " + name + " already exists"; return r; }
    // Any kind counts (#122): "Y.mmr" would hide a different "Y.sfmb_map" (a case-only rename is the level itself).
    const std::string was = src.stem().string();
    const bool caseOnly = was.size() == name.size() &&
                          std::equal(was.begin(), was.end(), name.begin(), [](char a, char b) { return lower(a) == lower(b); });
    if (!caseOnly && levelfile::isLevelPath(src) && levelfile::stemTaken(src.parent_path(), name)) {
        r.error = "A level called " + name + " already exists";
        return r;
    }
    fs::rename(src, dst, ec);
    if (ec) { r.error = "Rename failed: " + ec.message(); return r; }
    // Its backup (vfs::writeFileSafe) goes with it; a leftover backup under the new name is never the level's.
    std::error_code ec2;
    if (!fs::equivalent(src, dst, ec2)) fs::remove(vfs::backupPathOf(dst), ec2);
    if (fs::exists(vfs::backupPathOf(src), ec2)) fs::rename(vfs::backupPathOf(src), vfs::backupPathOf(dst), ec2);
    moveLegacyTwins(src, dst);  // a hidden "<old>.sfmb_map" goes with it, or it would reappear under the old name (#122)
    r.ok = true;
    r.path = dst.string();
    return r;
}

FileResult duplicateLevel(const std::string& path) {
    FileResult r;
    const fs::path src(path);
    // A level copy is a new save, so it is an .mmr (#122); a legacy file is converted, an .mmr copied byte for byte.
    const bool convert = levelfile::isLevelPath(src) && !levelfile::isMmrPath(src);
    const std::string dst = uniqueLevelPath(src.parent_path().string(), src.stem().string() + " (copy)",
                                            convert ? std::string(levelfile::kMmrExt) : src.extension().string());
    std::error_code ec;
    if (convert) {
        try {
            saveLevel(loadLevel(src.string()), dst);
        } catch (const std::exception& ex) {
            r.error = std::string("Copy failed: ") + ex.what();
            return r;
        }
    } else {
        fs::copy_file(src, dst, ec);
        if (ec) { r.error = "Copy failed: " + ec.message(); return r; }
    }
    fs::remove(vfs::backupPathOf(dst), ec);  // a fresh copy: no backup left from a deleted level of the same name
    r.ok = true;
    r.path = dst;
    return r;
}

FileResult deleteLevel(const std::string& path, const std::string& trashDir) {
    FileResult r;
    const fs::path src(path);
    std::error_code ec;
    fs::create_directories(trashDir, ec);
    const std::string dst = uniqueLevelPath(trashDir, src.stem().string(), src.extension().string());
    fs::rename(src, dst, ec);
    if (ec) { r.error = "Delete failed: " + ec.message(); return r; }
    std::error_code ec2;  // its credit file goes with it (neoarc's server downloads)
    if (fs::exists(path + ".credit.json", ec2)) fs::rename(path + ".credit.json", dst + ".credit.json", ec2);
    // ... and its backup (vfs::writeFileSafe): a deleted level never comes back through loadLevel's .bak fallback.
    if (fs::exists(vfs::backupPathOf(src), ec2)) fs::rename(vfs::backupPathOf(src), vfs::backupPathOf(dst), ec2);
    moveLegacyTwins(src, dst);  // ... and a hidden legacy twin: it is the same level, so it goes to the same trash (#122)
    r.ok = true;
    r.path = dst;
    return r;
}

FileResult copyToMyLevels(const std::string& src, const std::string& myDir) {
    FileResult r;
    try {
        Level lv = loadLevel(src);
        std::error_code ec;
        fs::create_directories(myDir, ec);
        const std::string stem = sanitizeLevelName(fs::path(src).stem().string());
        r.path = uniqueLevelPath(myDir, stem.empty() ? std::string("Level") : stem, levelfile::kMmrExt);
        saveLevel(lv, r.path);
        r.ok = true;
    } catch (const std::exception& ex) {
        r.error = std::string("Copy failed: ") + ex.what();
        r.path.clear();
    }
    return r;
}

std::string copyLevelPath(const std::string& dir, const std::string& stem, const std::string& ext) {
    std::error_code ec;
    const std::string base = stem.empty() ? std::string("Level") : stem;
    for (int n = 1;; ++n) {
        const std::string name = base + (n == 1 ? std::string(" (copy)") : " (copy " + std::to_string(n) + ")");
        const fs::path p = fs::path(dir) / (name + ext);
        if (levelfile::isLevelExt(ext) ? !levelfile::stemTaken(dir, name) : !fs::exists(p, ec)) return p.string();
    }
}

FileResult copyForEditing(const std::string& src, const std::string& myDir, const std::string& sourceId) {
    FileResult r;
    try {
        Level lv = loadLevel(src);  // the source is only read
        const nlohmann::json source = lv.raw;
        design::markCopy(lv.raw, sourceId, source);
        if (auto& m = lv.raw[design::kCopiedFromKey]; m.is_object() && m.value("title", std::string()).empty())
            m["title"] = fs::path(src).stem().string();  // a level without a Title: credit it by its file name
        // The copy is the player's: its Creator is the player (the original's is kept in the MvrCopiedFrom credit).
        lv.raw["Creator"] = profile::current().name != profile::kDefaultName ? profile::current().name : std::string();
        std::error_code ec;
        fs::create_directories(myDir, ec);
        r.path = copyLevelPath(myDir, sanitizeLevelName(fs::path(src).stem().string()), levelfile::kMmrExt);
        saveLevel(lv, r.path);
        r.ok = true;
    } catch (const std::exception& ex) {
        r.error = std::string("Copy failed: ") + ex.what();
        r.path.clear();
    }
    return r;
}

bool isInFolder(const std::string& file, const std::string& dir) {
    std::error_code ea, eb;
    const fs::path a = fs::weakly_canonical(fs::path(file).parent_path(), ea);
    const fs::path b = fs::weakly_canonical(fs::path(dir), eb);
    if (ea || eb) return fs::path(file).parent_path().lexically_normal() == fs::path(dir).lexically_normal();
    return a == b;
}

std::string formatDate(int64_t t) {
    if (t <= 0) return "-";
    const std::time_t tt = static_cast<std::time_t>(t);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &tt);
#else
    gmtime_r(&tt, &tm);
#endif
    char buf[16];
    std::snprintf(buf, sizeof buf, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    return buf;
}

std::string formatBytes(int64_t b) {
    char buf[32];
    if (b < 1024) std::snprintf(buf, sizeof buf, "%lld B", static_cast<long long>(b));
    else if (b < 1024 * 1024) std::snprintf(buf, sizeof buf, "%.1f KB", b / 1024.0);
    else std::snprintf(buf, sizeof buf, "%.1f MB", b / (1024.0 * 1024.0));
    return buf;
}

}  // namespace mvr
