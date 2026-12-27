// Sub-stages: a level's "SubStage" list (Sub1..Sub4). Each entry is a whole stage stored like a level ("Name",
// "TileData", "MaxPage", "Theme", object lists, "Design", "Version"), seen in 156 of the shipped Demo 2.1 / 2019 levels
// (e.g. [DEMO] 1-4 Skewer Sanctum: a main pipe with PipeType 4 "SubStage", StageName "Sub1", ExitIndex 0; Sub1's pipe
// UseAsExitIndex 0; doors between Sub1 and Sub2 with StageName + PairIndex). Confirmed as data; how the original fills
// keys a sub-stage leaves out (GameTheme, Theme, MaxPage) is inferred: from the main stage / the level defaults.
#include <SDL.h>
#include <algorithm>
#include <filesystem>
#include "engine/assets/GroundAutoTile.h"
#include "engine/assets/LevelWriter.h"
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Loading.h"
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
    hiddenObjects_ = json::object();  // the last level's (setupLevel would put them into this one)
    if (auto it = level_.raw.find("SubStage"); it != level_.raw.end()) {
        if (it->is_array()) subStages_ = *it;
        level_.raw.erase(it);
    }
    for (json& s : subStages_)  // a "Name" that is no text is no name: everything that looks a stage up reads it as a string
        if (auto n = s.is_object() ? s.find("Name") : s.end(); s.is_object() && n != s.end() && !n->is_string()) s.erase(n);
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

json LevelViewer::stageCopy() const {
    json j = subStageJson(openStageLevel());
    for (const char* key : {"Title", "Creator", "SubStage", "CustomEnemyTemplate", "Name"}) j.erase(key);  // the main stage's own
    if (stage_ == 0) return j;
    if (level_.raw.value("GameTheme", std::string()).empty() && !mainStage_.gameTheme.empty()) j.erase("GameTheme");
    return j;
}

bool LevelViewer::putSubStage(int stage, json s) {
    if (stage < 1 || stage >= kStageCount || stageExists(stage) || !s.is_object()) return false;
    s["Name"] = stageName(stage);
    if (!subStages_.is_array()) subStages_ = json::array();
    subStages_.push_back(std::move(s));
    return true;
}

bool LevelViewer::deleteSubStage(int stage) {
    if (stage < 1 || stage == stage_ || !subStages_.is_array()) return false;
    const std::string name = stageName(stage);
    for (size_t i = 0; i < subStages_.size(); ++i)
        if (subStages_[i].is_object() && subStages_[i].value("Name", std::string()) == name) {
            subStages_.erase(i);
            return true;
        }
    return false;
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

bool LevelViewer::switchStage(int stage) {
    if (stage < 0 || stage >= kStageCount || stage == stage_) return stage == stage_;
    const int from = stage_;
#if defined(__3DS__) || defined(__WII__)
    // Row 173 (Anthony, playing on 3DS: sub-areas "take a while to load, feeling frozen"): a sub-area is a full stage set-up on the
    // main thread, seconds on the 3DS; the "Loading" card goes up at once (one presented frame) and setupLevel's loading::pump()
    // keeps it turning. PC sets a sub-area up in a few frames, so it stays as it was there.
    std::unique_ptr<LoadingScope> wait;
    if (!previewOnly_ && !quietLoad_ && !scenery_) wait = std::make_unique<LoadingScope>("Loading", true);
#endif
    // Keep the open stage (as edited, not as played).
    if (stage_ == 0) mainStage_ = openStageLevel();
    else storeSubStage(subStages_, openStageLevel());

    try {
        enterStage(stage);
        return true;
    } catch (const std::exception& ex) {
        // A sub-stage with a value of the wrong kind (a damaged or hand-edited file) threw out of the set-up and ended the game.
        // The stage that was open comes back instead; the damaged one stays in subStages_ as it is, so a save keeps it.
        SDL_Log("%s not opened: %s", stageName(stage).c_str(), ex.what());
        hopNotice_ = "Could not open " + stageName(stage) + ": this part of the level is damaged";
    }
    if (stage == 0) mainStage_ = openStageLevel();  // enterStage had taken it out
    enterStage(from);
    return false;
}

// Sets up a stage from mainStage_ / subStages_ as the open one. Throws on a value of the wrong kind.
void LevelViewer::enterStage(int stage) {
    hiddenObjects_ = json::object();  // stored with the stage that was open (openStageLevel); never moves into this one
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
    donuts_.clear();  // their tiles come back with the stored stage; never written into another one
    flipBlocks_.clear();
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
    const int clouds = cloudsLeft();
    keepPower_ = true;
    if (!switchStage(target)) {  // damaged: Mario starts this stage again (toast), never an empty stage or a crash
        player_.setBig(big);
        setForm(form);
        setClouds(clouds);
        return true;
    }
    spawnAtPipeExit(exitIndex, big, form);
    setClouds(clouds);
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

// Stage key EntranceType (PARITY #13). Stage+0x2dc, default 0 [C v5.22 Stage::vfunction2, Stage.c:346]. Read by
// GameStateStageIntro::vfunction16 @ GameStateStageIntro.c:415, only when the previous state was not Die / TimeUp [C]: a lost life
// starts plainly, so here it runs once, on the first play tick after a stage is opened fresh (openLevel), not on respawns.
//   1  FUN_00441600 opens the stage "CommonEntrance" (chained to this one, Stage+0x45c) and goes to GameStateEnterStage [C].
//      Classic 1-2 / 4-2: CommonEntrance.map is the short walk into a side pipe. EnterStage sets the player's control mode 1 on
//      enter and 5 on a key press (FUN_00445b00(0x20)) [C]; that mode 1 is "walks right by itself" and the press skips is [I].
//      Through its pipe Mario goes back to the real stage, at its start point [I: the return through +0x45c is not traced].
//   2  FUN_004690b0(0) = GameStateBase::FindPipeExit(0) [C, its log string]: found -> GameStateExitPipe (out of that pipe),
//      not found -> plain start [C]. Classic 8-4Underwater, CommonExit.
//   3  (sky stages) plain start from StageIntro [C]; only GameStateEnterSky and the fall-out check read it.
//   0 / other: plain start [C].
void LevelViewer::startEntrance() {
    const int type = entranceType();
    if (type == 2) {
        if (pipeExits_.count(0) == 0) return;
        const float sx = spawnX_, sy = spawnY_;
        spawnAtPipeExit(0, player_.big(), form_);
        spawnX_ = sx;  // a lost life starts at the start point (the death path skips the entrance) [C]
        spawnY_ = sy;
        return;
    }
    if (type != 1 || levelFiles_.empty()) return;
    const fs::path dir = fs::path(levelFiles_[current_]).parent_path();
    size_t idx = levelFiles_.size();
    for (size_t i = 0; i < levelFiles_.size(); ++i)
        if (fs::path(levelFiles_[i]).parent_path() == dir && fs::path(levelFiles_[i]).stem() == "CommonEntrance") { idx = i; break; }
    if (idx == levelFiles_.size()) {
        std::error_code ec;
        const fs::path p = dir / "CommonEntrance.map";
        if (!fs::exists(p, ec)) { SDL_Log("EntranceType 1: no CommonEntrance next to %s, plain start", levelFiles_[current_].c_str()); return; }
        idx = addLevelFile(p.string());
    }
    if (!hopTargetOk(levelFiles_[idx])) return;  // damaged CommonEntrance: a plain start in this stage (toast)
    const size_t from = current_;
    openNextStage(idx);
    entrancePending_ = false;
    entranceFrom_ = static_cast<int>(from);
    entranceJumpHeld_ = true;  // the press that started the stage does not skip
}

// The walk-in: Mario walks right on his own (no player control) into CommonEntrance's pipe [I]. A fresh Jump skips it [I].
bool LevelViewer::tickEntranceStage() {
    const bool jump = input_.jump;
    const bool skip = jump && !entranceJumpHeld_;
    entranceJumpHeld_ = jump;
    if (skip && pipeEnterTicks_ == 0) { leaveEntranceStage(); return true; }
    entranceRealInput_ = input_;
    entranceForced_ = {};
    entranceForced_.right = true;
    input_ = entranceForced_;
    entranceOverride_ = true;
    return false;
}

// Start of each tick: the player's keys come back, with every key event since the walk-in's tick applied to them.
void LevelViewer::restoreEntranceInput() {
    if (!entranceOverride_) return;
    entranceOverride_ = false;
    PlayerInput real = entranceRealInput_;
    const PlayerInput& now = input_;
    const PlayerInput& was = entranceForced_;
    if (now.left != was.left) real.left = now.left;
    if (now.right != was.right) real.right = now.right;
    if (now.up != was.up) real.up = now.up;
    if (now.run != was.run) real.run = now.run;
    if (now.jump != was.jump) real.jump = now.jump;
    if (now.down != was.down) real.down = now.down;
    if (now.item != was.item) real.item = now.item;
    input_ = real;
}

// Sky stages (rules and evidence: game/objects/SkyExit.h SkyStage). EnterSky and SkyIntro replace Mario's own tick; the
// rest of the stage keeps running, as GameStateEnterSky / GameStateSkyIntro::vfunction4 tick the stage objects [C].
bool LevelViewer::tickSky() {
    const bool vineOk = skyVine_ >= 0 && skyVine_ < static_cast<int>(b1_.vines.size());
    if (skyEnterTicks_ > 0) {
        // GameStateEnterSky: Mario climbs on by himself beside the vine (state 0x2d, vy -1), off the top of the screen.
        const float x = vineOk ? SkyStage::sideX(b1_.vines[static_cast<size_t>(skyVine_)].x(), player_.facing() < 0) : player_.x();
        player_.spawn(x, player_.y() + SkyStage::kClimbVy);
        b1_.climbMoving = true;
        if (++skyEnterTicks_ > SkyStage::kEnterTicks) {  // vfunction4: the sky stage opens at tick 0x3c
            skyEnterTicks_ = 0;
            openSkyStage();
        }
        return true;
    }
    if (skyIntroTicks_ >= 0) {
        // GameStateSkyIntro: he climbs the grown vine by himself, holds it at 200, the stage plays on from 0xe0.
        const int t = skyIntroTicks_++;
        if (SkyStage::introClimbing(t)) {
            player_.spawn(vineOk ? b1_.vines[static_cast<size_t>(skyVine_)].x() : player_.x(), player_.y() + SkyStage::kClimbVy);
            b1_.climbMoving = true;
        } else {
            b1_.climbMoving = false;
        }
        if (SkyStage::introDone(t)) {
            skyIntroTicks_ = -1;
            // Holding the vine (msg 0x22) [C]: the player climbs it from here. Above its top (it grows by tiles) he lets go [I].
            if (vineOk && player_.y() >= b1_.vines[static_cast<size_t>(skyVine_)].top()) b1_.vine = skyVine_;
            skyVine_ = -1;
            prevJumpHeld_ = input_.jump;
            return false;
        }
        return true;
    }
    return false;
}

// GameStateEnterSky at tick 0x3c: open the level file SkyStageName next to this one, keeping the power-up. A sky stage
// (EntranceType 3) starts with its block's vine grown and Mario on it (SkyIntro); any other stage starts plainly [C].
void LevelViewer::openSkyStage() {
    const std::string name = level_.raw.value("SkyStageName", std::string());
    if (name.empty() || levelFiles_.empty() || current_ >= levelFiles_.size()) return;
    const fs::path dir = fs::path(levelFiles_[current_]).parent_path();
    size_t idx = levelFiles_.size();
    for (size_t i = 0; i < levelFiles_.size(); ++i)
        if (fs::path(levelFiles_[i]).parent_path() == dir && fs::path(levelFiles_[i]).stem() == name) { idx = i; break; }
    if (idx == levelFiles_.size()) {
        std::error_code ec;
        for (const char* ext : {".mmr", ".sfmb_map", ".map"})  // a stage saved in Revival is the .mmr (#122)
            if (fs::exists(dir / (name + ext), ec)) { idx = addLevelFile((dir / (name + ext)).string()); break; }
    }
    if (idx == levelFiles_.size()) { SDL_Log("SkyStageName %s: no such level next to %s", name.c_str(), levelFiles_[current_].c_str()); return; }
    if (!hopTargetOk(levelFiles_[idx])) return;  // damaged sky stage: Mario stays in this stage (toast)
    const int from = static_cast<int>(current_);
    const bool hasExit = fin_.hasSkyExit;  // the Sky Exit is in this (the sending) stage [C, level data]
    const float exitX = fin_.skyExit.exitX;
    openNextStage(idx);
    entrancePending_ = false;
    skyFrom_ = from;
    skyHasExit_ = hasExit;
    skyExitX_ = exitX;
    ++skyEntries_;
    if (entranceType() != SkyStage::kEntranceSky) return;
    // FUN_005ec970: the first item of type 0x7e1 (2017, the vine) in the stage; it grows out of its block [C].
    const int w = std::max(1, level_.widthTiles);
    for (const auto& [index, type] : blockContents_) {
        if (type != SkyStage::kVineItem) continue;
        const int tx = index % w, ty = index / w;
        blockContents_.erase(index);
        growVine(tx, ty, ty);  // grows to the top of the stage, so the 200-tick climb stays on it [I; the original sets 0x60]
        skyVine_ = static_cast<int>(b1_.vines.size()) - 1;
        const VineLadder& v = b1_.vines.back();
        player_.setFacing(1);  // +0xcc = 0: facing right [C]
        player_.spawn(v.x(), v.y() + SkyStage::kRiderY);
        skyIntroTicks_ = 0;
        followCamera(true);
        break;
    }
}

// Fell out of the bottom of a sky stage: back to the stage that sent him, at its Sky Exit column, top of the stage,
// camera at exit - 80, no life lost (ProcessFallOutOfStage, SkyExit.h) [C consumer; I gate].
bool LevelViewer::skyFallBack() {
    if (skyFrom_ < 0 || entranceType() != SkyStage::kEntranceSky) return false;
    const size_t back = static_cast<size_t>(skyFrom_);
    const bool hasExit = skyHasExit_;
    const float exitX = skyExitX_;
    skyFrom_ = -1;
    if (back >= levelFiles_.size()) return false;
    openNextStage(back);
    entrancePending_ = false;
    if (!hasExit) return true;  // no Sky Exit in that stage: its start point [I]
    player_.spawn(exitX, SkyExit::kReturnY);
    const double maxCam = std::max(0.0, static_cast<double>(level_.widthTiles * T - screenLayout().worldW));
    camX_ = prevCamX_ = std::clamp(static_cast<double>(exitX - 80.0f), 0.0, maxCam);
    camStepX_ = 0;
    ++fin_.skyReturns;
    return true;
}

void LevelViewer::leaveEntranceStage() {
    if (entranceFrom_ < 0) return;
    const size_t back = static_cast<size_t>(entranceFrom_);
    entranceFrom_ = -1;
    if (back >= levelFiles_.size()) return;
    openNextStage(back);  // keeps Mario's power-up
    entrancePending_ = false;
}

}  // namespace mvr
