#include "game/levels/StageService.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include "engine/assets/GroundAutoTile.h"
#include "engine/assets/Level.h"
#include "engine/assets/LevelWriter.h"
#include "game/levels/LevelLibrary.h"

namespace mvr {

namespace fs = std::filesystem;
using nlohmann::json;

std::string stageSortLabel(StageSort s) {
    static const char* const names[] = {"Uploaded time", "Likes", "Clear rate", "Download count", "Developer's rating"};
    return std::string(names[static_cast<int>(s.key)]) + (s.descending ? "-" : "+");
}

StageSort stepStageSort(StageSort s, int dir) {
    const int n = static_cast<int>(StageSortKey::kCount) * 2;
    int i = static_cast<int>(s.key) * 2 + (s.descending ? 1 : 0);
    i = ((i + dir) % n + n) % n;
    return {static_cast<StageSortKey>(i / 2), (i % 2) == 1};
}

double clearRate(const StageMeta& s) {
    const int played = s.cleared + s.failed;
    return played > 0 ? static_cast<double>(s.cleared) / played : -1.0;
}

std::vector<size_t> queryStages(const std::vector<StageMeta>& list, const std::string& title, const std::string& creator,
                                const std::string& style, StageSort sort) {
    std::vector<size_t> out;
    for (size_t i = 0; i < list.size(); ++i) {
        const StageMeta& s = list[i];
        if (!style.empty() && s.style != style) continue;
        if (!containsNoCase(s.creator, creator)) continue;
        bool hit = containsNoCase(s.title, title);
        for (const std::string& t : s.tags) hit = hit || containsNoCase(t, title);
        if (hit) out.push_back(i);
    }
    auto value = [&](const StageMeta& s) -> double {
        switch (sort.key) {
            case StageSortKey::UploadedTime: return static_cast<double>(s.updatedId);
            case StageSortKey::Likes: return s.likes;
            case StageSortKey::ClearRate: return clearRate(s);
            case StageSortKey::DownloadCount: return s.downloads;
            default: return s.rating;
        }
    };
    std::stable_sort(out.begin(), out.end(), [&](size_t a, size_t b) {
        const double x = value(list[a]), y = value(list[b]);
        if (x != y) return sort.descending ? x > y : x < y;
        return list[a].title < list[b].title;
    });
    return out;
}

std::string downloadedPath(const std::string& downloadDir, const StageMeta& stage) {
    std::string name = sanitizeLevelName(stage.title);
    if (name.empty()) name = "Stage";
    return (fs::path(downloadDir) / (name + " [" + sanitizeLevelName(stage.id) + "].sfmb_map")).string();
}

// --- mock ---

namespace {

StageMeta fromJson(const json& j, const std::string& folder) {
    StageMeta s;
    s.id = j.value("ID", "");
    s.title = j.value("Title", "");
    s.revision = j.value("Revision", 0);
    s.rating = j.value("Rating", 0.0);
    s.ratingCount = j.value("RatingCount", 0);
    s.likes = j.value("Like", 0);
    s.downloads = j.value("Download", 0);
    s.creator = j.value("Creator", "");
    s.creatorId = j.value("CreatorUniqueId", "");
    s.comment = j.value("CreatorComment", "");
    s.cleared = j.value("Cleared", 0);
    s.failed = j.value("Failed", 0);
    s.style = j.value("GameTheme", "");
    s.theme = j.value("Theme", "");
    if (auto t = j.find("Tags"); t != j.end() && t->is_array())
        for (const json& tag : *t)
            if (tag.is_string()) s.tags.push_back(tag.get<std::string>());
    s.updatedId = j.value("UpdatedId", int64_t{0});
    s.uploaded = j.value("Uploaded", int64_t{0});
    const std::string file = j.value("File", "");
    if (!file.empty()) s.previewFile = (fs::path(folder) / file).string();
    return s;
}

bool readIndex(const std::string& folder, json& out, std::string& error) {
    std::ifstream f(fs::path(folder) / "index.json", std::ios::binary);
    if (!f) { error = "No stage list (offline samples missing)"; return false; }
    try {
        out = json::parse(f);
    } catch (const std::exception& ex) {
        error = std::string("Stage list unreadable: ") + ex.what();
        return false;
    }
    if (!out.is_array()) { error = "Stage list unreadable"; return false; }
    return true;
}

bool writeIndex(const std::string& folder, const json& j) {
    std::ofstream f(fs::path(folder) / "index.json", std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << j.dump(1);
    return static_cast<bool>(f);
}

// A small generated stage: ground with a few gaps, brick / ? rows, pipes and a stair at the end. `seed` varies it.
Level sampleLevel(const std::string& title, const std::string& creator, const std::string& style, const std::string& theme,
                  int pages, int seed) {
    Level lv;
    lv.widthTiles = pages * Level::kPageTiles;
    lv.heightTiles = Level::kPageTiles;
    lv.tiles.assign(static_cast<size_t>(lv.widthTiles) * lv.heightTiles, 0);
    auto set = [&](int x, int y, uint16_t id) {
        if (x >= 0 && y >= 0 && x < lv.widthTiles && y < lv.heightTiles) lv.tiles[static_cast<size_t>(y) * lv.widthTiles + x] = id;
    };
    const int top = lv.heightTiles - 3;  // top ground row
    unsigned rnd = 2166136261u ^ static_cast<unsigned>(seed * 7919);
    auto next = [&](int n) { rnd = rnd * 1103515245u + 12345u; return static_cast<int>((rnd >> 16) % static_cast<unsigned>(n)); };
    for (int x = 0; x < lv.widthTiles; ++x) {
        const bool gap = x > 20 && x < lv.widthTiles - 24 && x % 37 >= 34 - (seed % 2);
        if (!gap)
            for (int y = top; y < lv.heightTiles; ++y) set(x, y, GroundAutoTile::kGround);
    }
    for (int x = 12; x < lv.widthTiles - 24; x += 14 + next(8)) {
        switch (next(3)) {
            case 0:  // brick row with a ? block
                for (int i = 0; i < 5; ++i) set(x + i, top - 4, i == 2 ? 2 : 1);
                break;
            case 1: {  // pipe 2..4 tall
                const int h = 2 + next(3);
                set(x, top - h, 14); set(x + 1, top - h, 15);
                for (int y = top - h + 1; y < top; ++y) { set(x, y, 30); set(x + 1, y, 31); }
                break;
            }
            default:  // floating ? blocks
                set(x, top - 4, 2); set(x + 2, top - 4, 2); set(x + 1, top - 8, 2);
                break;
        }
    }
    for (int s = 0; s < 8; ++s)  // end stair
        for (int y = top - 1 - s; y < top; ++y) set(lv.widthTiles - 20 + s, y, 6);
    lv.gameTheme = style;
    lv.theme = theme;
    lv.title = title;
    lv.creator = creator;
    lv.raw = {{"Version", "Neoarc's Mario Map v2.4"}, {"Title", title}, {"Creator", creator}, {"GameTheme", style},
              {"Theme", theme}, {"MaxPage", pages}, {"MaxVerticalPage", 1}, {"Time", 300},
              {"MapObject", json::array({{{"Type", 1003}, {"X", 3}, {"Y", top - 1}}})}};
    refreshObjects(lv);
    return lv;
}

}  // namespace

MockStageService::MockStageService(std::string folder) : folder_(std::move(folder)) {}

bool MockStageService::seed(const std::string& folder) {
    std::error_code ec;
    if (fs::exists(fs::path(folder) / "index.json", ec)) return true;
    fs::create_directories(folder, ec);
    struct Sample { const char* id; const char* title; const char* creator; const char* style; const char* theme; int pages;
                    double rating; int ratingCount, likes, downloads; const char* comment; const char* tags; int64_t uploaded; };
    // Made-up stages and players for testing the tab. The IDs are 20 characters like the original's uids.
    const Sample samples[] = {
        {"RVsample000000000001", "Goomba Gardens", "RevivalTeam", "SMB", "Overworld", 8, 4.6, 31, 52, 410,
         "A gentle first stage. Have fun!", "Easy", 1790000000},
        {"RVsample000000000002", "Pipe Maze Mini", "PipeFan", "SMB", "Underground", 10, 3.9, 18, 21, 233,
         "Which pipe is the right one?", "Puzzle", 1791000000},
        {"RVsample000000000003", "Brick Bridge Dash", "Speedy", "SMB3", "Overworld", 12, 4.2, 25, 40, 388,
         "Run the whole way.", "Speedrun", 1792000000},
        {"RVsample000000000004", "Koopa Keep", "CastleCrafter", "SMB", "Castle", 10, 3.1, 9, 12, 97,
         "Short castle, long fall.", "Castle", 1793000000},
        {"RVsample000000000005", "Coin Heaven", "RevivalTeam", "SMW", "Overworld", 6, 4.8, 44, 77, 640,
         "Grab every coin.", "Easy,Coins", 1794000000},
        {"RVsample000000000006", "Snowy Steps", "Frosty", "SMB3", "Snow", 9, 2.7, 6, 5, 48,
         "Slippery!", "Hard", 1795000000},
        {"RVsample000000000007", "Night Run", "Speedy", "NSMB", "Overworld", 14, 4.0, 12, 19, 150,
         "Fast and dark.", "Speedrun", 1796000000},
        {"RVsample000000000008", "Tiny Trial", "PipeFan", "SMB", "Overworld", 4, 0.0, 0, 0, 3,
         "My first upload.", "", 1797000000},
    };
    json index = json::array();
    int n = 0;
    for (const Sample& s : samples) {
        ++n;
        const std::string file = std::string(s.title) + ".sfmb_map";
        try {
            saveLevel(sampleLevel(s.title, s.creator, s.style, s.theme, s.pages, n), (fs::path(folder) / file).string());
        } catch (const std::exception&) {
            return false;
        }
        json tags = json::array();
        for (std::string t = s.tags; !t.empty();) {
            const size_t c = t.find(',');
            tags.push_back(t.substr(0, c));
            t = c == std::string::npos ? std::string() : t.substr(c + 1);
        }
        index.push_back({{"ID", s.id}, {"Title", s.title}, {"Revision", 1}, {"Rating", s.rating}, {"RatingCount", s.ratingCount},
                         {"Like", s.likes}, {"Download", s.downloads}, {"Creator", s.creator},
                         {"CreatorUniqueId", std::string("RVuser_") + s.creator}, {"CreatorComment", s.comment},
                         {"Cleared", s.downloads / 3}, {"Failed", s.downloads}, {"GameTheme", s.style}, {"Theme", s.theme},
                         {"Tags", tags}, {"UpdatedId", n}, {"Uploaded", s.uploaded}, {"File", file}});
    }
    return writeIndex(folder, index);
}

bool MockStageService::fetchList(std::vector<StageMeta>& out, std::string& error) {
    out.clear();
    json index;
    if (!readIndex(folder_, index, error)) return false;
    for (const json& j : index)
        if (j.is_object()) out.push_back(fromJson(j, folder_));
    return true;
}

bool MockStageService::download(const StageMeta& stage, const std::string& destDir, std::string& outPath, std::string& error) {
    json index;
    if (!readIndex(folder_, index, error)) return false;
    for (json& j : index) {
        if (j.value("ID", "") != stage.id) continue;
        const fs::path src = fs::path(folder_) / j.value("File", "");
        std::error_code ec;
        fs::create_directories(destDir, ec);
        outPath = downloadedPath(destDir, stage);
        fs::copy_file(src, outPath, fs::copy_options::overwrite_existing, ec);
        if (ec) { error = "Download failed: " + ec.message(); return false; }
        j["Download"] = j.value("Download", 0) + 1;  // the server counts downloads (getSingleStageData "from")
        writeIndex(folder_, index);
        return true;
    }
    error = "Stage not found";
    return false;
}

bool MockStageService::update(const std::string& id, int likeDelta, int stars, StageMeta& out, std::string& error) {
    json index;
    if (!readIndex(folder_, index, error)) return false;
    for (json& j : index) {
        if (j.value("ID", "") != id) continue;
        if (likeDelta) j["Like"] = j.value("Like", 0) + likeDelta;
        if (stars > 0) {
            const int count = j.value("RatingCount", 0);
            j["Rating"] = (j.value("Rating", 0.0) * count + stars) / (count + 1);
            j["RatingCount"] = count + 1;
        }
        if (!writeIndex(folder_, index)) { error = "Could not save"; return false; }
        out = fromJson(j, folder_);
        return true;
    }
    error = "Stage not found";
    return false;
}

bool MockStageService::like(const StageMeta& stage, int& newCount, std::string& error) {
    StageMeta s;
    if (!update(stage.id, 1, 0, s, error)) return false;
    newCount = s.likes;
    return true;
}

bool MockStageService::rate(const StageMeta& stage, int stars, double& newRating, std::string& error) {
    if (stars < 1 || stars > 5) { error = "Rating must be 1 to 5"; return false; }
    StageMeta s;
    if (!update(stage.id, 0, stars, s, error)) return false;
    newRating = s.rating;
    return true;
}

}  // namespace mvr
