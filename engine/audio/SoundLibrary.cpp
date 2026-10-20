#include "engine/audio/SoundLibrary.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <nlohmann/json.hpp>

namespace mvr {
namespace fs = std::filesystem;

namespace {
std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}
}  // namespace

std::optional<LoopPoints> parseLoopPoints(const std::string& text) {
    std::string t = text;
    if (t.size() >= 3 && static_cast<unsigned char>(t[0]) == 0xEF && static_cast<unsigned char>(t[1]) == 0xBB &&
        static_cast<unsigned char>(t[2]) == 0xBF)
        t.erase(0, 3);  // UTF-8 BOM
    const nlohmann::json j = nlohmann::json::parse(t, nullptr, false);
    if (!j.is_object()) return std::nullopt;
    auto num = [&](const char* key) -> int {
        auto it = j.find(key);
        return it != j.end() && it->is_number() ? it->get<int>() : 0;
    };
    LoopPoints p{num("LoopBegin"), num("LoopEnd")};
    if (!p.valid()) return std::nullopt;
    return p;
}

std::optional<LoopPoints> loadLoopPoints(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return std::nullopt;
    std::stringstream ss;
    ss << f.rdbuf();
    return parseLoopPoints(ss.str());
}

std::vector<std::string> SoundLibrary::styleDirs(const std::vector<std::string>& roots, const std::string& style,
                                                 const std::string& baseStyle, const std::string& sub) {
    std::vector<std::string> dirs;
    auto add = [&](const fs::path& p) {
        std::error_code ec;
        if (!fs::is_directory(p, ec)) return;
        const std::string s = p.string();
        if (std::find(dirs.begin(), dirs.end(), s) == dirs.end()) dirs.push_back(s);
    };
    for (const auto& root : roots)
        for (const std::string& st : {style, baseStyle, std::string("SMB")})
            if (!st.empty()) add(fs::path(root) / "Resources" / "GameThemes" / st / sub);
    for (const auto& root : roots) add(fs::path(root) / "Resources" / sub);
    return dirs;
}

const std::unordered_map<std::string, std::string>& SoundLibrary::listing(const std::string& dir) {
    auto it = listings_.find(dir);
    if (it != listings_.end()) return it->second;
    std::unordered_map<std::string, std::string> files;
    std::error_code ec;
    for (fs::directory_iterator d(dir, ec), end; !ec && d != end; d.increment(ec)) {
        if (!d->is_regular_file(ec)) continue;
        const std::string name = d->path().filename().string();
        files.emplace(lower(name), name);
    }
    return listings_.emplace(dir, std::move(files)).first->second;
}

std::string SoundLibrary::find(const std::string& name, const std::vector<std::string>& dirs,
                               const std::vector<std::string>& exts) {
    if (name.empty()) return {};
    const std::string key = lower(name);
    for (const auto& dir : dirs) {
        const auto& files = listing(dir);
        for (const auto& ext : exts)
            if (auto f = files.find(key + lower(ext)); f != files.end()) return (fs::path(dir) / f->second).string();
    }
    return {};
}

std::string SoundLibrary::loopFileFor(const std::string& musicPath) {
    const fs::path p(musicPath);
    const std::string dir = p.parent_path().string();
    const auto& files = listing(dir);
    if (auto f = files.find(lower(p.stem().string()) + ".bgm"); f != files.end()) return (fs::path(dir) / f->second).string();
    return {};
}

}  // namespace mvr
