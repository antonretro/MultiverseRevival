// Sub-stages: a level's "SubStage" list (Sub1..Sub4). Each entry is a whole stage stored like a level ("Name",
// "TileData", "MaxPage", "Theme", object lists, "Design", "Version"), seen in 156 of the shipped Demo 2.1 / 2019 levels
// (e.g. [DEMO] 1-4 Skewer Sanctum: a main pipe with PipeType 4 "SubStage", StageName "Sub1", ExitIndex 0; Sub1's pipe
// UseAsExitIndex 0; doors between Sub1 and Sub2 with StageName + PairIndex). Confirmed as data; how the original fills
// keys a sub-stage leaves out (GameTheme, Theme, MaxPage) is inferred: from the main stage / the level defaults.
#include <SDL.h>
#include <filesystem>
#include "engine/assets/GroundAutoTile.h"
#include "engine/assets/LevelWriter.h"
#include "engine/audio/Audio.h"
#include "game/states/LevelViewer.h"

namespace mvr {

namespace fs = std::filesystem;
using nlohmann::json;
static constexpr int T = Level::kTileSize;

static const json* findSub(const json& list, const std::string& name) {
    if (!list.is_array()) return nullptr;
    for (const json& s : list)
        if (s.is_object() && s.value("Name", std::string()) == name) return &s;
    return nullptr;
}

bool LevelViewer::isMainStageName(const std::string& name) {
    std::string s;
    for (const char c : name)
        if (c != ' ' && c != '_' && c != '-') s += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s == "main" || s == "mainstage";
}

void LevelViewer::takeSubStages() {
    stage_ = 0;
    mainStage_ = Level{};
    subStages_ = json::array();
    if (auto it = level_.raw.find("SubStage"); it != level_.raw.end()) {
        if (it->is_array()) subStages_ = *it;
        level_.raw.erase(it);
    }
}

bool LevelViewer::stageExists(int stage) const {
    if (stage == 0) return true;
    if (stage < 0 || stage >= kStageCount) return false;
    return stage_ == stage || findSub(subStages_, stageName(stage)) != nullptr;
}

Level LevelViewer::openStageLevel() const {
    Level lv = level_;
    lv.raw = withHiddenObjects(lv.raw);  // objects the style has no art for stay in the level
    if (!pristineTiles_.empty() && pristineTiles_.size() == lv.tiles.size()) lv.tiles = pristineTiles_;
    return lv;
}

// A sub-stage as the original stores it: like a level, but only the keys it has (MaxPage / MaxVerticalPage when not
// the defaults or already there), empty lists as null, "SubStage": null.
json LevelViewer::subStageJson(const Level& lv) const {
    json j = lv.raw.is_object() ? lv.raw : json::object();
    j["TileData"] = encodeTileData16(lv.tiles);
    const int pagesX = lv.widthTiles / Level::kPageTiles, pagesY = lv.heightTiles / Level::kPageTiles;
    if (pagesX != 16 || j.contains("MaxPage")) j["MaxPage"] = pagesX;
    if (pagesY != 1 || j.contains("MaxVerticalPage")) j["MaxVerticalPage"] = pagesY;
    for (const char* list : {"Enemy", "EventObject", "Helmet", "Item", "MapObject", "SubStage", "Vehicle"}) {
        auto it = j.find(list);
        if (it == j.end() || (it->is_array() && it->empty())) j[list] = nullptr;
    }
    if (!j.contains("Version")) j["Version"] = "Neoarc's Mario Map v2.4";
    return j;
}

void LevelViewer::storeSubStage(json& list, const Level& lv) const {
    if (!list.is_array()) list = json::array();
    const std::string name = lv.raw.value("Name", stageName(stage_));
    json j = subStageJson(lv);
    j["Name"] = name;
    for (json& s : list)
        if (s.is_object() && s.value("Name", std::string()) == name) { s = std::move(j); return; }
    list.push_back(std::move(j));
}

json LevelViewer::documentJson() const {
    json subs = subStages_;
    Level main = stage_ == 0 ? openStageLevel() : mainStage_;
    if (stage_ != 0) storeSubStage(subs, openStageLevel());
    main.raw["SubStage"] = subs.empty() ? json(nullptr) : subs;
    return levelToJson(main);
}

void LevelViewer::inheritMainSettings() {
    if (stage_ == 0) return;
    if (level_.raw.value("GameTheme", std::string()).empty()) level_.gameTheme = mainStage_.gameTheme;
    if (!level_.raw.contains("Theme")) { level_.theme = mainStage_.theme; level_.themeSet = mainStage_.themeSet; }
}

void LevelViewer::switchStage(int stage) {
    if (stage < 0 || stage >= kStageCount || stage == stage_) return;
    // Keep the open stage (as edited, not as played).
    if (stage_ == 0) mainStage_ = openStageLevel();
    else storeSubStage(subStages_, openStageLevel());

    if (stage == 0) {
        level_ = mainStage_;
        mainStage_ = Level{};
    } else {
        const std::string name = stageName(stage);
        Level lv;
        bool ok = false;
        if (const json* s = findSub(subStages_, name)) {
            try {
                lv = levelFromJson(*s, name);
                ok = true;
            } catch (const std::exception& ex) {
                SDL_Log("%s: %s", name.c_str(), ex.what());
            }
        }
        if (!ok) {  // a new sub-stage: one screen-high, 16 pages, ground, the main stage's theme (placed by eye)
            lv = Level{};
            lv.widthTiles = 16 * Level::kPageTiles;
            lv.heightTiles = Level::kPageTiles;
            lv.tiles.assign(static_cast<size_t>(lv.widthTiles) * lv.heightTiles, 0);
            for (int y = lv.heightTiles - 3; y < lv.heightTiles; ++y)
                for (int x = 0; x < lv.widthTiles; ++x) lv.tiles[static_cast<size_t>(y) * lv.widthTiles + x] = GroundAutoTile::kGround;
            const Level& main = mainStage_;  // set above from the open stage when it was the main one
            lv.raw = {{"Name", name}, {"Version", "Neoarc's Mario Map v2.4"}};
            if (!main.theme.empty()) lv.raw["Theme"] = main.theme;
            lv.theme = main.theme;
            refreshObjects(lv);
        }
        level_ = std::move(lv);
    }
    stage_ = stage;
    if (stage_ != 0) {
        level_.gameTheme = level_.raw.value("GameTheme", std::string());
        inheritMainSettings();
    }
    pristineTiles_.clear();
    setupLevel();
}

// Play: a pipe or door whose StageName is a sub-stage ("Sub1"), "Main" or this level's own name opens that stage and
// puts Mario at the exit with that index. Returns false for other names (another level file).
bool LevelViewer::isOwnStage(const std::string& stage) const {
    if (stage.empty()) return false;
    for (int s = 0; s < kStageCount; ++s)
        if (stage == stageName(s) && stageExists(s)) return true;
    return stage_ != 0 && current_ < levelFiles_.size() && fs::path(levelFiles_[current_]).stem().string() == stage;
}

bool LevelViewer::goToSubStage(const std::string& stage, int exitIndex) {
    int target = -1;
    for (int s = 0; s < kStageCount; ++s)
        if (stage == stageName(s) && stageExists(s)) target = s;
    if (target < 0 && isMainStageName(stage)) target = 0;  // "MainStage" (what the editor writes), "Main", ...
    if (target < 0 && stage_ != 0 && current_ < levelFiles_.size() && fs::path(levelFiles_[current_]).stem().string() == stage)
        target = 0;
    if (target < 0) return false;
    const bool big = player_.big();
    const powerup::Form form = form_;
    keepPower_ = true;
    if (target != stage_) switchStage(target);
    spawnAtPipeExit(exitIndex, big, form);
    return true;
    if (auto e = pipeExits_.find(exitIndex); e != pipeExits_.end()) {
        spawnX_ = static_cast<float>(e->second.x * T + T);
        spawnY_ = static_cast<float>((e->second.y + 1) * T);
    }
    keepPower_ = true;
    player_.setBig(big);
    setForm(form);
    respawn();
    player_.setBig(big);
    setForm(form);
    return true;
}

}  // namespace mvr
