#include "game/levels/NeoarcImport.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "game/levels/LevelLibrary.h"

namespace mvr {
namespace fs = std::filesystem;
using nlohmann::json;

namespace {
std::string trimLower(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t");
    if (a == std::string::npos) return {};
    std::string t = s.substr(a, s.find_last_not_of(" \t") - a + 1);
    std::transform(t.begin(), t.end(), t.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return t;
}
}  // namespace

bool sameCreator(const std::string& profileName, const std::string& authorName) {
    const std::string a = trimLower(profileName), b = trimLower(authorName);
    return !a.empty() && a == b;
}

int addToLibrary(const std::string& file, const json& entries, const std::string& source, const std::string& level) {
    if (!entries.is_array() || entries.empty()) return 0;
    json lib = json::object();
    {
        std::ifstream f(file, std::ios::binary);
        if (f) {
            std::stringstream ss;
            ss << f.rdbuf();
            lib = json::parse(ss.str(), nullptr, false);
            if (!lib.is_object()) lib = json::object();
        }
    }
    if (!lib.contains("Items") || !lib["Items"].is_array()) lib["Items"] = json::array();
    json& items = lib["Items"];
    int added = 0;
    for (const json& e : entries) {
        if (!e.is_object()) continue;
        const bool have = std::any_of(items.begin(), items.end(), [&](const json& it) { return it.is_object() && it.value("Entry", json()) == e; });
        if (have) continue;
        items.push_back({{"Source", source}, {"Level", level}, {"Entry", e}});
        ++added;
    }
    if (added == 0) return 0;
    std::error_code ec;
    fs::create_directories(fs::path(file).parent_path(), ec);
    std::ofstream f(file, std::ios::binary | std::ios::trunc);
    f << lib.dump(1);
    return f ? added : 0;
}

NeoarcImportResult importAsMine(const std::string& downloadedPath, const std::string& myDir, const std::string& threadId,
                                const std::string& playerName) {
    NeoarcImportResult r;
    try {
        Level lv = loadLevel(downloadedPath);
        if (!lv.raw.is_object()) { r.error = "That level could not be read."; return r; }
        lv.raw["Creator"] = playerName;
        lv.raw["MvrImportedFrom"] = "neoarc:" + threadId;
        lv.creator = playerName;
        std::error_code ec;
        fs::create_directories(myDir, ec);
        std::string stem = sanitizeLevelName(lv.title.empty() ? fs::path(downloadedPath).stem().string() : lv.title);
        if (stem.empty()) stem = "Level";
        r.levelPath = uniqueLevelPath(myDir, stem, ".mmr");  // the player's copy is a new save: .mmr (#122)
        saveLevel(lv, r.levelPath);
        const fs::path lib = fs::path(myDir) / "Library";
        const std::string source = "neoarc:" + threadId;
        r.enemies = addToLibrary((lib / "custom_enemies.json").string(), lv.raw.value("CustomEnemyTemplate", json()), source, stem);
        r.pictures = addToLibrary((lib / "pixel_art.json").string(), lv.raw.value("Texture", json()), source, stem);
        r.ok = true;
    } catch (const std::exception& ex) {
        r.error = std::string("Import failed: ") + ex.what();
    }
    return r;
}

}  // namespace mvr
