#include "game/levels/Adventure.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "engine/platform/Vfs.h"

namespace fs = std::filesystem;

namespace mvr::adventure {

namespace {
std::string stemOf(const std::string& path) { return fs::path(path).stem().string(); }

template <class T>
T get(const nlohmann::json& j, const char* key, T def) {
    if (!j.is_object()) return def;
    const auto it = j.find(key);
    if (it == j.end()) return def;
    try {
        return it->get<T>();
    } catch (...) {
        return def;
    }
}

bool readJson(const std::string& file, nlohmann::json& out) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    std::stringstream ss;
    ss << in.rdbuf();
    out = nlohmann::json::parse(ss.str(), nullptr, false);
    return !out.is_discarded() && out.is_object();
}
}  // namespace

bool parseCourseStem(const std::string& stem, int& world, int& level) {
    const size_t dash = stem.find('-');
    if (dash == std::string::npos || dash == 0 || dash + 1 >= stem.size() || dash > 2 || stem.size() - dash - 1 > 2) return false;
    for (size_t i = 0; i < stem.size(); ++i)
        if (i != dash && !std::isdigit(static_cast<unsigned char>(stem[i]))) return false;
    world = std::stoi(stem.substr(0, dash));
    level = std::stoi(stem.substr(dash + 1));
    return world > 0 && level > 0;
}

int Path::indexOf(const std::string& stem) const {
    for (size_t i = 0; i < courses.size(); ++i)
        if (courses[i].stem == stem) return static_cast<int>(i);
    return -1;
}

Path buildPath(const StagePackInfo& pack) {
    Path p;
    p.packName = pack.name;
    p.packDir = pack.dir;
    for (const std::string& s : pack.stages) {
        Course c;
        c.path = s;
        c.stem = c.label = stemOf(s);
        if (parseCourseStem(c.stem, c.world, c.level)) p.courses.push_back(c);
    }
    std::stable_sort(p.courses.begin(), p.courses.end(),
                     [](const Course& a, const Course& b) { return a.world != b.world ? a.world < b.world : a.level < b.level; });
    if (p.courses.empty()) {  // no numbered stages: one world, from the first stage on (ours)
        const std::string first = firstStage(pack);
        bool on = false;
        int n = 0;
        for (const std::string& s : pack.stages) {
            if (s == first) on = true;
            if (!on) continue;
            Course c;
            c.path = s;
            c.stem = c.label = stemOf(s);
            c.level = ++n;
            p.courses.push_back(c);
        }
    }
    for (size_t i = 0; i < p.courses.size(); ++i) {
        const Course& c = p.courses[i];
        if (p.worlds.empty() || p.worlds.back().number != c.world) {
            World w;
            w.number = c.world;
            w.name = "World " + std::to_string(c.world);
            p.worlds.push_back(w);
        }
        p.worlds.back().courses.push_back(static_cast<int>(i));
    }
    return p;
}

bool Slot::hasCleared(const std::string& stem) const { return std::find(cleared.begin(), cleared.end(), stem) != cleared.end(); }
void Slot::markCleared(const std::string& stem) {
    if (!hasCleared(stem)) cleared.push_back(stem);
}

std::string Slot::progressText(const Path& path) const {
    if (finished) return "All clear!";
    const int i = path.indexOf(course);
    if (i < 0) return course.empty() ? "1-1" : course;
    const Course& c = path.courses[static_cast<size_t>(i)];
    return "World " + std::to_string(c.world) + "  " + c.label;
}

Slot newSlot(const profile::Profile& who, const Path& path) {
    Slot s;
    s.used = true;
    s.name = who.name;
    s.avatar = who.avatar;
    s.avatarBg = who.avatarBg;
    s.pack = path.packName;
    s.course = path.courses.empty() ? std::string() : path.courses.front().stem;
    return s;
}

void clearCourse(Slot& s, const Path& path, int index) {
    if (index < 0 || index >= static_cast<int>(path.courses.size())) return;
    s.markCleared(path.courses[static_cast<size_t>(index)].stem);
    if (index + 1 < static_cast<int>(path.courses.size())) {
        // Continue goes on from the furthest course reached: replaying an old course does not move it back.
        const int at = path.indexOf(s.course);
        if (at <= index) s.course = path.courses[static_cast<size_t>(index) + 1].stem;
    } else {
        s.finished = true;
    }
}

int unlockedWorlds(const Slot& s, const Path& path) {
    if (path.worlds.empty()) return 0;
    if (s.finished) return static_cast<int>(path.worlds.size());
    const int at = std::max(0, path.indexOf(s.course));
    for (size_t w = 0; w < path.worlds.size(); ++w)
        for (int c : path.worlds[w].courses)
            if (c == at) return static_cast<int>(w) + 1;
    return 1;
}

std::string formatPlayTime(int64_t seconds) {
    if (seconds < 0) seconds = 0;
    const int64_t h = seconds / 3600, m = (seconds / 60) % 60, sec = seconds % 60;
    char buf[32];
    if (h > 0) std::snprintf(buf, sizeof buf, "%lld:%02lld:%02lld", static_cast<long long>(h), static_cast<long long>(m), static_cast<long long>(sec));
    else std::snprintf(buf, sizeof buf, "%lld:%02lld", static_cast<long long>(m), static_cast<long long>(sec));
    return buf;
}

nlohmann::json toJson(const std::vector<Slot>& slots) {
    nlohmann::ordered_json j;
    j["Version"] = kSaveVersion;
    nlohmann::ordered_json arr = nlohmann::ordered_json::array();
    for (int i = 0; i < kSlots; ++i) {
        const Slot s = i < static_cast<int>(slots.size()) ? slots[static_cast<size_t>(i)] : Slot{};
        if (!s.used) {
            arr.push_back(nullptr);
            continue;
        }
        nlohmann::ordered_json o;
        o["Name"] = s.name;
        o["Avatar"] = pixelart::makeEntry("Avatar", s.avatar);
        o["AvatarBg"] = s.avatarBg;
        o["Pack"] = s.pack;
        o["LastStage"] = s.course;  // StagePackRecord's name [C]
        o["Cleared"] = s.cleared;
        o["Life"] = s.lives;        // [C]
        o["Coin"] = s.coins;        // [C]
        o["Score"] = s.score;       // [C]
        o["Shape"] = {{"Big", s.big}, {"Form", s.form}};  // [C] key; the value layout is ours
        o["PlaySeconds"] = s.playSeconds;
        o["LastPlayed"] = s.lastPlayed;
        o["Finished"] = s.finished;
        o["Map"] = worldmap::progressToJson(s.map);
        o["ShopCoins"] = s.bank;
        nlohmann::ordered_json cards = nlohmann::ordered_json::object();
        for (const auto& [bit, n] : s.cards)
            if (n > 0) cards[std::to_string(bit)] = n;
        o["ShopCards"] = cards;
        o["ArmedCard"] = s.armedCard;
        arr.push_back(o);
    }
    j["Slots"] = arr;
    return nlohmann::json::parse(j.dump());
}

std::vector<Slot> fromJson(const nlohmann::json& j, int* fromVersion) {
    std::vector<Slot> out(kSlots);
    const int version = get<int>(j, "Version", 0);
    if (fromVersion) *fromVersion = version;
    if (!j.is_object() || !j.contains("Slots") || !j["Slots"].is_array()) return out;
    const nlohmann::json& arr = j["Slots"];
    for (size_t i = 0; i < arr.size() && i < static_cast<size_t>(kSlots); ++i) {
        const nlohmann::json& o = arr[i];
        if (!o.is_object()) continue;
        Slot s;
        s.used = true;
        s.name = profile::cleanName(get<std::string>(o, "Name", profile::kDefaultName));
        if (o.contains("Avatar"))
            if (auto bmp = pixelart::decodeEntry(o["Avatar"]); bmp && bmp->w == profile::kAvatarSide && bmp->h == profile::kAvatarSide)
                s.avatar = *bmp;
        s.avatarBg = std::clamp(get<int>(o, "AvatarBg", 0), 0, static_cast<int>(profile::kAvatarBgs.size()) - 1);
        s.pack = get<std::string>(o, "Pack", "");
        if (version <= 1) {
            // Version 1 (first draft): "World" / "Level" numbers instead of "LastStage", no "Shape" object.
            const int w = get<int>(o, "World", 1), l = get<int>(o, "Level", 1);
            s.course = std::to_string(std::max(1, w)) + "-" + std::to_string(std::max(1, l));
            s.big = get<bool>(o, "Big", false);
        } else {
            s.course = get<std::string>(o, "LastStage", "");
            if (o.contains("Shape") && o["Shape"].is_object()) {
                s.big = get<bool>(o["Shape"], "Big", false);
                s.form = std::max(0, get<int>(o["Shape"], "Form", 0));
            }
        }
        if (o.contains("Cleared") && o["Cleared"].is_array())
            for (const auto& c : o["Cleared"])
                if (c.is_string()) s.markCleared(c.get<std::string>());
        s.lives = std::clamp(get<int>(o, "Life", kStartLives), 0, 99);
        s.coins = std::clamp(get<int>(o, "Coin", 0), 0, 99);
        s.score = std::max(0, get<int>(o, "Score", 0));
        s.playSeconds = std::max<int64_t>(0, get<int64_t>(o, "PlaySeconds", 0));
        s.lastPlayed = std::max<int64_t>(0, get<int64_t>(o, "LastPlayed", 0));
        s.finished = get<bool>(o, "Finished", false);
        if (o.contains("Map") && o["Map"].is_object()) s.map = worldmap::progressFromJson(o["Map"]);
        s.bank = std::clamp(get<int>(o, "ShopCoins", 0), 0, 999999);
        if (o.contains("ShopCards") && o["ShopCards"].is_object())
            for (auto it = o["ShopCards"].begin(); it != o["ShopCards"].end(); ++it) {
                int bit = 0;
                try { bit = std::stoi(it.key()); } catch (...) { continue; }
                if (bit > 0 && it->is_number_integer() && it->get<int>() > 0) s.cards[bit] = std::min(99, it->get<int>());
            }
        s.armedCard = std::max(0, get<int>(o, "ArmedCard", 0));
        if (s.armedCard && (s.cards.count(s.armedCard) == 0 || s.cards[s.armedCard] <= 0)) s.armedCard = 0;
        out[i] = s;
    }
    return out;
}

SaveStore::SaveStore(std::string dir) : dir_(std::move(dir)) {}

std::string SaveStore::file() const { return (fs::path(dir_) / "adventure_saves.json").string(); }
std::string SaveStore::backupFile() const { return (fs::path(dir_) / "adventure_saves.bak.json").string(); }

bool SaveStore::load() {
    fromBackup_ = false;
    loadedVersion_ = 0;
    nlohmann::json j;
    if (readJson(file(), j)) {
        slots_ = fromJson(j, &loadedVersion_);
        return true;
    }
    if (readJson(backupFile(), j)) {
        slots_ = fromJson(j, &loadedVersion_);
        fromBackup_ = true;
        return true;
    }
    slots_ = std::vector<Slot>(kSlots);
    return false;
}

bool SaveStore::save() {
    std::error_code ec;
    if (!dir_.empty()) fs::create_directories(dir_, ec);
    // The shared safe save (Vfs.h): only a file that still reads becomes the backup (a damaged main file must not replace
    // a good one), then tmp + flush to the disk + rename over the main file.
    const auto good = [](std::string_view s) { return nlohmann::json::parse(s.begin(), s.end(), nullptr, false).is_object(); };
    if (!vfs::writeFileSafe(file(), toJson(slots_).dump(1, '\t'), good, backupFile())) return false;
    loadedVersion_ = kSaveVersion;
    return true;
}

bool SaveStore::erase(int i) {
    if (i < 0 || i >= kSlots) return false;
    slots_[static_cast<size_t>(i)] = Slot{};
    return save();
}

int SaveStore::lastPlayedSlot() const {
    int best = -1;
    for (int i = 0; i < kSlots; ++i) {
        const Slot& s = slots_[static_cast<size_t>(i)];
        if (s.used && (best < 0 || s.lastPlayed > slots_[static_cast<size_t>(best)].lastPlayed)) best = i;
    }
    return best;
}

}  // namespace mvr::adventure
