#include "engine/audio/SoundLibrary.h"
#include "engine/assets/StyleCatalog.h"
#include "engine/platform/Vfs.h"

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
    std::string text;
    if (!vfs::readText(path, text)) return std::nullopt;
    return parseLoopPoints(text);
}

std::vector<std::string> SoundLibrary::styleDirs(const std::vector<std::string>& roots, const std::string& style,
                                                 const std::string& baseStyle, const std::string& sub) {
    std::vector<std::string> dirs;
    auto add = [&](const fs::path& p) {
        std::error_code ec;
        if (!vfs::isDir(p)) return;
        const std::string s = p.string();
        if (std::find(dirs.begin(), dirs.end(), s) == dirs.end()) dirs.push_back(s);
    };
    for (const std::string& st : {style, baseStyle, std::string("SMB")})
        if (!st.empty())
            for (const fs::path& f : StyleCatalog::styleFolders(roots, st)) add(f / sub);
    for (const auto& root : roots) add(fs::path(root) / "Resources" / sub);
    return dirs;
}

std::vector<std::string> SoundLibrary::bgmFallbacks(const std::string& theme) {
    std::vector<std::string> out;
    auto add = [&](const std::string& n) {
        if (!n.empty() && std::find(out.begin(), out.end(), n) == out.end()) out.push_back(n);
    };
    const std::string l = lower(theme);
    // close names
    std::string base = theme;
    if (l.rfind("classic", 0) == 0 && base.size() > 7) base = base.substr(7);
    while (!base.empty() && std::isdigit(static_cast<unsigned char>(base.back()))) base.pop_back();
    if (base.size() > 5 && lower(base.substr(base.size() - 5)) == "night") base = base.substr(0, base.size() - 5);
    if (base != theme) add(base);
    auto has = [&](const char* k) { return l.find(k) != std::string::npos; };
    // families
    // Airships first: "InsideAirship" / "WoodenAirShip" used to match the sky family on "air" and play the Sky / Overworld track
    // (mvr_bgm_sweep: SMA4 / SMW InsideAirship -> Sky, WL2 InsideAirShip -> Athletic).
    if (has("airship")) { add("InsideAirship"); add("AirShip"); add("Castle"); }
    if (has("bowser") || has("koopa")) add("Castle");
    if (has("pyramid") || has("tomb")) { add("Desert"); add("Underground"); }
    if (has("snow") || has("ice") || has("frozen") || has("winter")) { add("Snow"); add("IceCave"); }
    if (has("sky") || has("cloud") || (has("air") && !has("airship"))) { add("Sky"); add("SkyLand"); add("Athletic"); }
    if (has("water") || has("sea") || has("ocean") || has("beach")) { add("Underwater"); add("Beach"); }
    if (has("cave") || has("underground") || has("mine")) add("Underground");
    if (has("castle") || has("fortress") || has("tower")) add("Castle");
    if (has("ghost") || has("haunt") || has("mansion")) add("GhostHouse");
    if (has("desert") || has("sand")) add("Desert");
    if (has("lava") || has("volcano") || has("fire")) { add("Volcano"); add("Castle"); }
    if (has("forest") || has("jungle") || has("wood")) add("Forest");
    if (has("night") || has("dark")) { add("OverworldDark"); add("Night"); }
    if (has("gray") || has("grey") || has("mushroom") || has("3dworld") || has("athletic") || has("plain")) add("Athletic");
    add("Overworld");
    return out;
}

std::string SoundLibrary::resolveBgm(const std::string& name, const std::vector<std::string>& dirs) {
    if (name.empty()) return {};
    if (!findMusic(name, dirs).empty()) return name;
    std::vector<std::string> own;
    for (const std::string& d : dirs)
        if (StyleCatalog::insideStyleFolder(d)) own.push_back(d);
    const std::vector<std::string> cands = bgmFallbacks(name);
    const std::vector<std::string>* sets[] = {&own, &dirs};
    for (const auto* set : sets)
        for (const std::string& c : cands)
            if (!findMusic(c, *set).empty()) return c;
    // last resort: any track that is not a jingle
    static const char* jingles[] = {"gameover", "levelcomplete", "castlecomplete", "death", "hurryup", "hitgoal", "starman",
                                    "pswitch", "giant", "mute", "appupdate", "title", "ending", "challenge"};
    for (const std::string& d : dirs)
        for (const auto& [low, real] : listing(d)) {
            const size_t dot = low.rfind('.');
            if (dot == std::string::npos) continue;
            const std::string ext = low.substr(dot);
            if (ext != ".ogg" && ext != ".mp3" && ext != ".wav") continue;
            bool jingle = false;
            for (const char* j : jingles) jingle |= low.rfind(j, 0) == 0;
            if (!jingle) return real.substr(0, real.rfind('.'));
        }
    return {};
}

const std::unordered_map<std::string, std::string>& SoundLibrary::listing(const std::string& dir) {
    auto it = listings_.find(dir);
    if (it != listings_.end()) return it->second;
    std::unordered_map<std::string, std::string> files;
    for (const auto& d : vfs::list(dir)) {
        if (!d.is_regular_file()) continue;
        const std::string name = d.path().filename().string();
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
