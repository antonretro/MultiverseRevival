#include "game/states/GalleryData.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <initializer_list>
#include <map>
#include <set>
#include "engine/platform/Vfs.h"

namespace mvr::gallery {

namespace fs = std::filesystem;

namespace {
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string leaf(const std::string& dir) {
    std::string d = dir;
    while (!d.empty() && (d.back() == '/' || d.back() == '\\')) d.pop_back();
    const std::string n = fs::path(d).filename().string();
    return n.empty() ? d : n;
}
bool hasExt(const fs::path& p, std::initializer_list<const char*> exts) {
    const std::string e = lower(p.extension().string());
    for (const char* x : exts)
        if (e == x) return true;
    return false;
}
}  // namespace

bool naturalLess(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (std::isdigit(static_cast<unsigned char>(a[i])) && std::isdigit(static_cast<unsigned char>(b[j]))) {
            size_t i2 = i, j2 = j;
            while (i2 < a.size() && std::isdigit(static_cast<unsigned char>(a[i2]))) ++i2;
            while (j2 < b.size() && std::isdigit(static_cast<unsigned char>(b[j2]))) ++j2;
            // compare the numbers: strip leading zeros, then length, then text
            std::string na = a.substr(i, i2 - i), nb = b.substr(j, j2 - j);
            na.erase(0, std::min(na.find_first_not_of('0'), na.size()));
            nb.erase(0, std::min(nb.find_first_not_of('0'), nb.size()));
            if (na.size() != nb.size()) return na.size() < nb.size();
            if (na != nb) return na < nb;
            i = i2;
            j = j2;
            continue;
        }
        const char ca = static_cast<char>(std::tolower(static_cast<unsigned char>(a[i])));
        const char cb = static_cast<char>(std::tolower(static_cast<unsigned char>(b[j])));
        if (ca != cb) return ca < cb;
        ++i;
        ++j;
    }
    return (a.size() - i) < (b.size() - j);
}

std::vector<StyleEntry> scanStyles(const std::vector<std::string>& dataDirs) {
    std::map<std::string, StyleEntry> byName;  // lower-case name -> entry
    std::map<std::string, std::set<std::string>> bgm;
    std::set<std::string> sprites;
    for (const std::string& root : dataDirs) {
        const fs::path themes = fs::path(root) / "Resources" / "GameThemes";
        for (const vfs::Entry& e : vfs::list(themes)) {
            if (!e.is_directory()) continue;
            const std::string name = e.path().filename().string();
            StyleEntry& s = byName[lower(name)];
            if (s.name.empty()) s.name = name;
            if (std::find(s.foundIn.begin(), s.foundIn.end(), leaf(root)) == s.foundIn.end()) s.foundIn.push_back(leaf(root));
            for (const vfs::Entry& m : vfs::list(e.path() / "BGM"))
                if (!m.is_directory() && hasExt(m.path(), {".ogg", ".mp3", ".wav"})) bgm[lower(name)].insert(lower(m.path().stem().string()));
            for (const vfs::Entry& p : vfs::list(e.path() / "Sprite"))
                if (!p.is_directory() && hasExt(p.path(), {".png"})) sprites.insert(lower(name) + "/" + lower(p.path().filename().string()));
        }
    }
    std::vector<StyleEntry> out;
    for (auto& [key, s] : byName) {
        s.bgmTracks = static_cast<int>(bgm[key].size());
        for (const std::string& sp : sprites)
            if (sp.compare(0, key.size() + 1, key + "/") == 0) ++s.spriteFiles;
        out.push_back(std::move(s));
    }
    std::sort(out.begin(), out.end(), [](const StyleEntry& a, const StyleEntry& b) { return lower(a.name) < lower(b.name); });
    return out;
}

std::vector<PackEntry> scanPacks(const std::vector<std::string>& dataDirs, const std::string& myStagesDir) {
    std::map<std::string, PackEntry> byName;
    std::map<std::string, std::set<std::string>> seen;
    for (const std::string& root : dataDirs) {
        const fs::path maps = fs::path(root) / "Resources" / "Map";
        for (const vfs::Entry& e : vfs::list(maps)) {
            if (!e.is_directory()) continue;
            const std::string name = e.path().filename().string();
            if (!name.empty() && name[0] == '.') continue;  // .AutoSave and friends
            PackEntry& p = byName[lower(name)];
            if (p.name.empty()) p.name = name;
            for (const vfs::Entry& s : vfs::list(e.path())) {
                if (s.is_directory() || !hasExt(s.path(), {".map", ".sfmb_map"})) continue;
                const std::string stem = s.path().stem().string();
                if (seen[lower(name)].insert(lower(stem)).second) p.stages.push_back(stem);
            }
        }
    }
    std::vector<PackEntry> out;
    for (auto& [key, p] : byName) {
        if (p.stages.empty()) continue;
        std::sort(p.stages.begin(), p.stages.end(), naturalLess);
        out.push_back(std::move(p));
    }
    std::sort(out.begin(), out.end(), [](const PackEntry& a, const PackEntry& b) { return lower(a.name) < lower(b.name); });
    PackEntry mine;
    mine.name = "My stages";
    mine.mine = true;
    if (!myStagesDir.empty())
        for (const vfs::Entry& s : vfs::list(myStagesDir))
            if (!s.is_directory() && hasExt(s.path(), {".map", ".sfmb_map"})) mine.stages.push_back(s.path().stem().string());
    if (!mine.stages.empty()) {
        std::sort(mine.stages.begin(), mine.stages.end(), naturalLess);
        out.push_back(std::move(mine));
    }
    return out;
}

std::vector<ShotEntry> scanShots(const std::string& dir) {
    std::vector<ShotEntry> out;
    for (const vfs::Entry& e : vfs::list(dir))
        if (!e.is_directory() && hasExt(e.path(), {".png"})) out.push_back({e.path().generic_string(), e.path().filename().string(), e.file_size()});
    std::sort(out.begin(), out.end(), [](const ShotEntry& a, const ShotEntry& b) { return a.file > b.file; });
    return out;
}

std::string shotsDir() { return (fs::path(vfs::userDir()) / "Screenshots").generic_string(); }

}  // namespace mvr::gallery
