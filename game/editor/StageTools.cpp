#include "game/editor/StageTools.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include "game/editor/Palette.h"
#include <set>
#include "engine/assets/GroundAutoTile.h"
#include "engine/assets/LevelWriter.h"
#include "engine/audio/Audio.h"
#include "engine/platform/Screen.h"
#include "game/editor/Editor.h"
#include "game/objects/Lift.h"
#include "game/objects/PipeExits.h"
#include "game/objects/PipePlant.h"

namespace mvr {

using nlohmann::json;
static constexpr int T = Level::kTileSize, kPage = Level::kPageTiles;

namespace stagetools {
namespace {
constexpr int kMaxPages = 200;
const char* const kGroups[] = {"MapObject", "Enemy", "EventObject", "Vehicle", "Helmet"};

double num(const json& o, const char* key, double def) {
    const auto it = o.find(key);
    return it != o.end() && it->is_number() ? it->get<double>() : def;
}
int integer(const json& o, const char* key, int def) { return static_cast<int>(num(o, key, def)); }
std::string str(const json& o, const char* key) {
    const auto it = o.find(key);
    return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
}
template <class F> void each(const json& stage, const char* group, F f) {
    const auto it = stage.find(group);
    if (it == stage.end() || !it->is_array()) return;
    for (int i = 0; i < static_cast<int>(it->size()); ++i)
        if ((*it)[static_cast<size_t>(i)].is_object()) f((*it)[static_cast<size_t>(i)], i);
}
}  // namespace

bool insertPage(LevelViewer::Snapshot& s, int col) {
    const int w = s.widthTiles, h = s.heightTiles, nw = w + kPage;
    if (w < 1 || h < 1 || nw > kMaxPages * kPage) return false;
    col = std::clamp(col, 0, w);
    std::vector<uint16_t> tiles(static_cast<size_t>(nw) * h, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) tiles[static_cast<size_t>(y) * nw + (x < col ? x : x + kPage)] = s.tiles[static_cast<size_t>(y) * w + x];
    s.tiles = std::move(tiles);
    s.widthTiles = nw;
    s.raw["MaxPage"] = nw / kPage;
    for (const char* g : kGroups) {
        const auto it = s.raw.find(g);
        if (it == s.raw.end() || !it->is_array()) continue;
        const bool byTile = std::string(g) == "MapObject";
        for (json& o : *it) {
            if (!o.is_object()) continue;
            const double x = num(o, "X", 0);
            if (x < (byTile ? col : col * T)) continue;
            if (byTile) o["X"] = static_cast<int>(x) + kPage;
            else o["X"] = x + kPage * T;
        }
    }
    for (const char* key : {"Item", LevelViewer::kEnemyBlockKey}) {  // by cell number, which counts across the whole width
        const auto it = s.raw.find(key);
        if (it == s.raw.end() || !it->is_array()) continue;
        for (json& o : *it) {
            const int idx = o.is_object() ? integer(o, "Index", -1) : -1;
            if (idx < 0) continue;
            const int x = idx % w, y = idx / w;
            o["Index"] = y * nw + (x < col ? x : x + kPage);
        }
    }
    if (auto it = s.raw.find("MVRHiddenDecorations"); it != s.raw.end() && it->is_array())
        for (json& d : *it)
            if (d.is_array() && d.size() == 2 && d[0].is_number_integer() && d[0].get<int>() >= col) d[0] = d[0].get<int>() + kPage;
    if (auto d = s.raw.find("Design"); d != s.raw.end() && d->is_object())  // the test start
        if (auto p = d->find("PlayBot"); p != d->end() && p->is_object() && num(*p, "X", -1) >= col * T) (*p)["X"] = num(*p, "X", 0) + kPage * T;
    return true;
}

int plantsOnPipes(LevelViewer::Snapshot& s) {
    json& raw = s.raw;
    std::vector<json> add;
    each(raw, "MapObject", [&](const json& p, int) {
        if (!pipeplant::upright(p)) return;
        const int tx = integer(p, "X", 0), ty = integer(p, "Y", 0);
        const double x = tx * 16.0 + 16.0, y = ty * 16.0;
        for (int dx = 0; dx < 2; ++dx) {  // something on the mouth: no room to come out
            const int cx = tx + dx, cy = ty - 1;
            if (cx < 0 || cy < 0 || cx >= s.widthTiles || cy >= s.heightTiles || s.tiles[static_cast<size_t>(cy) * s.widthTiles + cx] != 0) return;
        }
        bool has = false;
        each(raw, "Enemy", [&](const json& e, int) {
            has = has || (isPipePlant(integer(e, "Type", 0)) && std::fabs(num(e, "X", 0) - x) <= 16 && std::fabs(num(e, "Y", 0) - y) < 1);
        });
        if (!has) add.push_back({{"Type", 3003}, {"X", x}, {"Y", y}});
    });
    if (add.empty()) return 0;
    if (!raw["Enemy"].is_array()) raw["Enemy"] = json::array();
    for (json& e : add) raw["Enemy"].push_back(std::move(e));
    return static_cast<int>(add.size());
}

int mushroomsToFlowers(json& stage) {
    int n = 0;
    const auto it = stage.find("Item");
    if (it == stage.end() || !it->is_array()) return 0;
    for (json& o : *it)
        if (o.is_object() && integer(o, "Type", 0) == 2002) { o["Type"] = 2100; ++n; }
    return n;
}

int replaceType(LevelViewer::Snapshot& s, int from, int to) {
    const auto group = groupOfType(from);
    // Paired ramps and special brushes need placement logic. Never leave half a ramp.
    const auto safe = [](int id) {
        return id > 0 && id < 10000 && !(id >= 770 && id <= 773) && paletteEntry(id);
    };
    if (!safe(from) || !safe(to) || group != groupOfType(to) ||
        (group != ObjectGroup::Tile && group != ObjectGroup::Enemy && group != ObjectGroup::Item)) return -1;
    if (from == to) return 0;
    int count = 0;
    if (group == ObjectGroup::Tile) {
        for (auto& tile : s.tiles) if (tile == from) {
            tile = static_cast<uint16_t>(to);
            ++count;
        }
    } else {
        const auto replaceList = [&](const char* key) {
            auto list = s.raw.find(key);
            if (list == s.raw.end() || !list->is_array()) return;
            for (auto& obj : *list) {
                if (!obj.is_object() || integer(obj, "Type", 0) != from) continue;
                obj["Type"] = to;
                ++count;
            }
        };
        replaceList(groupName(group));
        if (group == ObjectGroup::Enemy && LevelViewer::enemyCanHide(to)) replaceList(LevelViewer::kEnemyBlockKey);
    }
    return count;
}

int clearGround(LevelViewer::Snapshot& s) {
    int n = 0;
    for (uint16_t& t : s.tiles)
        if (t == GroundAutoTile::kGround) { t = 0; ++n; }
    return n;
}

int clearStage(LevelViewer::Snapshot& s) {
    int n = 0;
    for (uint16_t& t : s.tiles)
        if (t != 0) { t = 0; ++n; }
    for (const char* g : {"Item", LevelViewer::kEnemyBlockKey, "Enemy", "EventObject", "Vehicle", "Helmet"}) {
        const auto it = s.raw.find(g);
        if (it == s.raw.end() || !it->is_array()) continue;
        n += static_cast<int>(it->size());
        *it = json::array();
    }
    if (auto it = s.raw.find("MapObject"); it != s.raw.end() && it->is_array()) {
        json kept = json::array();
        for (json& o : *it) {
            if (o.is_object() && integer(o, "Type", 0) == 1003) kept.push_back(std::move(o));
            else ++n;
        }
        *it = std::move(kept);
    }
    return n;
}

json bonusRoom(const std::string& name, const std::string& theme, const std::string& backTo, int backExit) {
    constexpr int w = kPage, h = kPage, floor = h - 3;
    std::vector<uint16_t> tiles(static_cast<size_t>(w) * h, 0);
    const auto set = [&](int x, int y, uint16_t id) { tiles[static_cast<size_t>(y) * w + x] = id; };
    for (int y = floor; y < h; ++y)
        for (int x = 0; x < w; ++x) set(x, y, GroundAutoTile::kGround);
    for (int y = 0; y < floor; ++y) set(0, y, 1);           // brick wall
    for (int x = 5; x <= 11; ++x) set(x, 0, 1);             // brick ceiling
    for (int x = 5; x <= 10; ++x) set(x, floor - 2, 1);     // the ledge
    json items = json::array();
    for (int row = 0; row < 3; ++row)                       // 6 + 6 + 4 coins, the top row shorter
        for (int x = row == 2 ? 6 : 5; x <= (row == 2 ? 9 : 10); ++x)
            items.push_back({{"Index", (floor - 3 - 2 * row) * w + x}, {"Type", 2001}});
    json room = {{"Name", name}, {"Version", "Neoarc's Mario Map v2.4"}, {"MaxPage", 1}, {"MaxVerticalPage", 1}, {"Item", items}};
    room["MapObject"] = json::array({{{"Type", 1003}, {"X", 2}, {"Y", floor - 1}},
                                     {{"Type", 1001}, {"X", 2}, {"Y", 1}, {"Direction", 4}, {"Length", 2}, {"Color", 0}, {"UseAsExitIndex", 0}},
                                     {{"Type", 1001}, {"X", w - 3}, {"Y", floor - 2}, {"Direction", 2}, {"Length", 3}, {"Color", 0},
                                      {"PipeType", 4}, {"StageName", backTo}, {"ExitIndex", backExit}}});
    if (!theme.empty()) room["Theme"] = theme;
    room["TileData"] = encodeTileData16(tiles);
    return room;
}

int freeExitIndex(const json& stage) {
    std::set<int> used;
    int n = 0;
    each(stage, "MapObject", [&](const json& o, int) {
        if (const int k = pipeexits::number(o, n); k >= 0) { used.insert(k); ++n; }
    });
    n = 0;
    while (used.count(n)) ++n;
    return n;
}

std::vector<Problem> check(const std::vector<const json*>& stages, const std::string& ownName) {
    std::vector<Problem> out;
    const auto there = [&](int s) { return s >= 0 && s < static_cast<int>(stages.size()) && stages[static_cast<size_t>(s)]; };
    // -2: another level's name (not ours to judge), -1: a sub-stage name with no such stage
    const auto find = [&](const std::string& name) {
        if (LevelViewer::isMainStageName(name) || name == ownName) return 0;
        for (int s = 1; s < LevelViewer::kStageCount; ++s)
            if (name == LevelViewer::stageName(s)) return there(s) ? s : -1;
        return -2;
    };
    const auto hasExit = [&](int s, int n) {
        bool ok = false;
        int before = 0;
        each(*stages[static_cast<size_t>(s)], "MapObject", [&](const json& o, int) {
            if (const int k = pipeexits::number(o, before); k >= 0) { ok = ok || k == n; ++before; }
        });
        return ok;
    };
    bool goal = false, start = false, elsewhere = false;
    for (int s = 0; s < static_cast<int>(stages.size()); ++s) {
        if (!there(s)) continue;
        const json& raw = *stages[static_cast<size_t>(s)];
        for (const char* g : {"Item", "Enemy", "EventObject"})
            each(raw, g, [&](const json& o, int) { goal = goal || integer(o, "Type", 0) == 2050; });  // the Magic Orb ends a level too
        each(raw, "MapObject", [&](const json& o, int i) {
            const int type = integer(o, "Type", 0), kind = integer(o, "PipeType", 0), exit = integer(o, "ExitIndex", 0);
            if (type == 1003 && s == 0) start = true;
            if (type != 1001 && type != 1009) return;
            if (kind == 5) { goal = true; return; }
            const std::string to = str(o, "StageName");
            if (to.empty()) {
                if (kind == 2 && !hasExit(s, exit)) out.push_back({s, "MapObject", i, "This pipe leads to exit " + std::to_string(exit) + ", which is not in this stage"});
                return;
            }
            const int dest = find(to);
            if (dest == -2) { elsewhere = true; return; }
            if (dest == -1) out.push_back({s, "MapObject", i, "This pipe leads to " + to + ", which does not exist"});
        });
        std::vector<std::pair<int, const json*>> lifts;
        each(raw, "EventObject", [&](const json& o, int i) {
            const int type = integer(o, "Type", 0);
            if (type == 6001 || type == 6006 || type == 6007 || type == 6028 || type == 6029) goal = true;
            if (type == 6056 || type == 6023) {  // a boundary warp or door that ends the stage
                const auto end = o.find("IsEndOfStage");
                if (end != o.end() && end->is_boolean() && end->get<bool>()) { goal = true; return; }
            }
            if (type == 6003 && (integer(o, "BridgeType", 0) == 7 || integer(o, "BridgeType", 0) == 8)) lifts.push_back({i, &o});
            if (type != 6023) return;
            const std::string to = str(o, "StageName");
            const int pair = integer(o, "PairIndex", 0);
            const auto doorIn = [&](int stage, bool other, bool back) {  // back: only a door there that leads to this stage
                bool ok = false;
                each(*stages[static_cast<size_t>(stage)], "EventObject", [&](const json& d, int k) {
                    if (integer(d, "Type", 0) != 6023 || integer(d, "PairIndex", 0) != pair || (other && k == i)) return;
                    ok = ok || !back || find(str(d, "StageName")) == s;
                });
                return ok;
            };
            bool ok = false;
            if (!to.empty()) {
                const int dest = find(to);
                if (dest == -2) { elsewhere = true; return; }
                if (dest == -1) { out.push_back({s, "EventObject", i, "This door leads to " + to + ", which does not exist"}); return; }
                ok = doorIn(dest, false, false);
            } else {
                ok = doorIn(s, true, false);
                for (int k = 0; k < static_cast<int>(stages.size()) && !ok; ++k)
                    if (k != s && there(k)) ok = doorIn(k, false, true);
            }
            if (!ok) out.push_back({s, "EventObject", i, "This door has no partner with number " + std::to_string(pair)});
        });
        for (const auto& [i, o] : lifts) {
            const bool left = integer(*o, "BridgeType", 0) == 7;
            const bool ok = std::any_of(lifts.begin(), lifts.end(), [&](const auto& p) {
                const double dx = (num(*p.second, "X", 0) - num(*o, "X", 0)) * (left ? 1 : -1);
                return integer(*p.second, "BridgeType", 0) == (left ? 8 : 7) && dx > 0 && dx <= Lift::kPairRange;
            });
            if (!ok) out.push_back({s, "EventObject", i, std::string("This balanced lift has no partner on its ") + (left ? "right" : "left")});
        }
    }
    if (!goal && !elsewhere) out.insert(out.begin(), {0, "", -1, "Nothing ends the level: it has no goal"});
    if (!start) out.insert(out.begin(), {0, "", -1, "The main stage has no start point"});
    return out;
}

}  // namespace stagetools

// ================================================================ the menu's commands

namespace {
void sfx(UiSfx s) {  // as EditorShell.cpp
    if (const char* n = kit::soundName(s); n && *n) playSE(n);
}
}  // namespace

bool Editor::stageTool(const std::string& id) {
    using LV = LevelViewer;
    const auto plural = [](int n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); };
    const auto apply = [&](LV::Snapshot&& s, const char* what) {
        undoWhat_ = what;
        pushUndo();
        viewer_.restore(s);
        clearSelection();
        region_ = {};
        selItemCell_ = -1;
        markDirty();
    };
    const int middle = std::clamp(static_cast<int>(camX_ + screenLayout().worldW / 2.0) / T, 0, std::max(0, viewer_.level().widthTiles - 1));
    const auto freeStage = [&] {
        for (int s = 1; s < LV::kStageCount; ++s) if (!viewer_.stageExists(s)) return s;
        return -1;
    };
    if (id == "tool:replace") {
        const int to = current_.type;
        const auto group = groupOfType(to);
        if (lockedType(to) || (group == ObjectGroup::Enemy && lockItems_) || *current_.tpl ||
            (group != ObjectGroup::Tile && group != ObjectGroup::Item && group != ObjectGroup::Enemy)) {
            toast("Pick an unlocked tile, item or enemy as the replacement");
            return true;
        }
        const std::string target = current_.name;
        prompt("Replace with " + target + " - find name or ID", "", [this,to,target,group](const std::string& term) {
            if (term.empty()) return;
            const auto lower = [](std::string s) {
                for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
                return s;
            };
            const auto key = lower(term);
            int from = -1;
            for (const auto& tab : paletteTabs())
                for (const auto& panel : tab.panels)
                    for (const auto& button : panel.buttons)
                        for (const auto& entry : button.variants)
                            if (groupOfType(entry.type) == group && !*entry.tpl &&
                                (std::to_string(entry.type) == key || lower(entry.name) == key)) {
                                if (from >= 0 && from != entry.type) { toast("Several matches. Use the type ID"); return; }
                                from = entry.type;
                            }
            if (from < 0 || lockedType(from)) { toast("Use an exact palette name or ID of the same kind"); return; }
            auto preview = viewer_.snapshot();
            const int n = stagetools::replaceType(preview, from, to);
            if (n <= 0) { toast(n < 0 ? "This brush needs manual placement" : "No changes in this area"); return; }
            const std::string detail = std::string(paletteEntry(from)->name) + " to " + target + " in this area";
            ask_ = {true, "Replace " + std::to_string(n) + (n == 1 ? " match?" : " matches?"), detail, {"Replace","Cancel"},
                [this, from, to](int choice) {
                    if (choice != 0) return;
                    auto s = viewer_.snapshot();
                    const int changed = stagetools::replaceType(s, from, to);
                    if (changed <= 0) return;
                    undoWhat_ = "Find and replace";
                    pushUndo();
                    viewer_.restore(s);
                    clearSelection();
                    region_ = {};
                    selItemCell_ = -1;
                    markDirty();
                    toast(std::to_string(changed) + " replaced. Undo to revert");
                }, 1};
        });
    } else if (id == "tool:page") {
        LV::Snapshot s = viewer_.snapshot();
        if (!stagetools::insertPage(s, middle)) { toast("The stage is already at its widest"); return true; }
        apply(std::move(s), "Insert page");
        viewer_.setCamera(camX_, camY_);
        toast("Empty page added in the middle of the view");
    } else if (id == "tool:lift") {
        int ty = static_cast<int>(camY_ + screenLayout().worldH / 2.0) / T;
        ty = std::clamp(ty, 2, std::max(2, viewer_.level().heightTiles - 2));
        const double x = std::clamp((middle - 3) * T + 8.0, 24.0, std::max(24.0, viewer_.level().widthTiles * T - 136.0)), y = ty * T;
        undoWhat_ = "Balanced lift";
        pushUndo();
        json& list = viewer_.levelData()["EventObject"];
        if (!list.is_array()) list = json::array();
        for (int k = 0; k < 2; ++k)  // 7 tiles apart, as in the shipped levels
            list.push_back({{"Type", 6003}, {"X", x + 112.0 * k}, {"Y", y}, {"BridgeType", 7 + k}, {"Length", 3}, {"AnchorHeight", 80.0}});
        const int n = static_cast<int>(list.size());
        viewer_.objectsChanged();
        clearSelection();
        region_ = {};
        selected_ = {"EventObject", n - 2};
        extraSel_ = {{"EventObject", n - 1}};
        tool_ = Tool::Select;
        markDirty();
        toast("Balanced lift added: drag it into place");
    } else if (id == "tool:plants") {
        LV::Snapshot s = viewer_.snapshot();
        const int n = stagetools::plantsOnPipes(s);
        if (n > 0) apply(std::move(s), "Plants on pipes");
        toast(n > 0 ? plural(n, "Piranha Plant added", "Piranha Plants added") : "No free upright pipe here");
    } else if (id == "tool:flowers") {
        LV::Snapshot s = viewer_.snapshot();
        const int n = stagetools::mushroomsToFlowers(s.raw);
        if (n > 0) apply(std::move(s), "Mushrooms to flowers");
        toast(n > 0 ? plural(n, "Mushroom changed", "Mushrooms changed") : "No Mushroom in this stage");
    } else if (id == "tool:ground") {
        LV::Snapshot s = viewer_.snapshot();
        const int n = stagetools::clearGround(s);
        if (n > 0) apply(std::move(s), "Clear ground");
        toast(n > 0 ? "All ground removed" : "No ground in this stage");
    } else if (id == "tool:clear") {
        LV::Snapshot s = viewer_.snapshot();
        const int n = stagetools::clearStage(s);
        if (n > 0) apply(std::move(s), "Clear stage");
        toast(n > 0 ? "Stage cleared (the start point stays)" : "This stage is already empty");
    } else if (id == "tool:copy") {
        const int to = freeStage();
        if (to < 0) { toast("All four sub-stages are in use"); return true; }
        if (viewer_.putSubStage(to, viewer_.stageCopy())) switchStage(to);
        dirty_ = true;
        toast("Copied to sub-stage " + std::to_string(to));
    } else if (id == "tool:bonus") {
        const int from = viewer_.stage(), to = freeStage();
        if (to < 0) { toast("All four sub-stages are in use"); return true; }
        json* pipe = selected_.valid() && selected_.group == "MapObject" ? objectJson(selected_) : nullptr;
        if (pipe && pipe->value("Type", 0) != 1001) pipe = nullptr;
        int back = stagetools::freeExitIndex(viewer_.levelData());
        if (pipe) {  // the selected pipe leads there and Mario comes back out of it
            undoWhat_ = "Bonus room";
            pushUndo();
            if (const int own = pipe->value("UseAsExitIndex", -1); own >= 0) back = own;
            (*pipe)["PipeType"] = 4;
            (*pipe)["StageName"] = LV::stageName(to);
            (*pipe)["ExitIndex"] = 0;
            (*pipe)["UseAsExitIndex"] = back;
            viewer_.objectsChanged();
        }
        const std::vector<std::string> themes = viewer_.themeNames();
        const bool under = std::find(themes.begin(), themes.end(), "Underground") != themes.end();
        // "MainStage" is what the original's editor writes
        if (!viewer_.putSubStage(to, stagetools::bonusRoom(LV::stageName(to), under ? "Underground" : "", from == 0 ? "MainStage" : LV::stageName(from), back))) return true;
        dirty_ = true;
        switchStage(to);
        toast(pipe ? "Bonus room made. Your pipe leads here and back" : "Bonus room made. Set a pipe's Stage name to " + LV::stageName(to));
    } else if (id == "tool:delete") {
        const int s = viewer_.stage();
        if (s == 0) { toast("Open a sub-stage first. The main stage always stays"); return true; }
        ask_ = {true, "Delete sub-stage " + std::to_string(s) + "?", "This can't be undone. Pipes and doors that lead here stop working.", {"Delete", "Cancel"},
                [this, s](int k) {
                    if (k != 0) return;
                    switchStage(0);
                    if (viewer_.stage() != 0 || !viewer_.deleteSubStage(s)) return;
                    stageUndo_[static_cast<size_t>(s)].clear();
                    stageRedo_[static_cast<size_t>(s)].clear();
                    dirty_ = true;
                    toast("Sub-stage " + std::to_string(s) + " deleted");
                }, 1};
        sfx(UiSfx::Move);
    } else if (id == "tool:start" || id == "tool:nostart") {
        newLevelLikeThis(id == "tool:start");
    } else if (id == "tool:check") {
        std::vector<const json*> stages;
        for (int s = 0; s < LV::kStageCount; ++s) stages.push_back(viewer_.stageView(s));
        const std::string path = viewer_.levelCount() ? viewer_.levelPath(viewer_.currentLevel()) : std::string();
        problems_ = stagetools::check(stages, std::filesystem::path(path).stem().string());
        if (problems_.empty()) toast("No problems found");
        else showProblem(0);
    } else return false;
    return true;
}

// "Check level": one problem at a time, with a button that goes to it.
void Editor::showProblem(size_t i) {
    if (i >= problems_.size()) return;
    const stagetools::Problem p = problems_[i];
    const bool more = i + 1 < problems_.size();
    std::vector<std::string> buttons;
    if (!p.group.empty()) buttons.push_back("Show me");
    if (more) buttons.push_back("Next");
    buttons.push_back("Close");
    const std::string count = problems_.size() == 1 ? std::string("1 problem") : "Problem " + std::to_string(i + 1) + " of " + std::to_string(problems_.size());
    ask_ = {true, count + ": " + (p.stage == 0 ? std::string("main stage") : "sub-stage " + std::to_string(p.stage)), p.text, buttons,
            [this, i, p, buttons](int k) {
                const std::string pick = k >= 0 && k < static_cast<int>(buttons.size()) ? buttons[static_cast<size_t>(k)] : std::string();
                if (pick == "Next") showProblem(i + 1);
                if (pick != "Show me") return;
                if (viewer_.stage() != p.stage) switchStage(p.stage);
                const ObjRef ref{p.group, p.index};
                if (viewer_.stage() != p.stage || !objectJson(ref)) return;
                const Box b = extentOf(ref).box;
                viewer_.setCamera(b.x + b.w / 2.0 - screenLayout().worldW / 2.0, b.y + b.h / 2.0 - screenLayout().worldH / 2.0);
                camX_ = viewer_.cameraX();
                camY_ = viewer_.cameraY();
                clearSelection();
                region_ = {};
                selected_ = ref;
                tool_ = Tool::Select;
                showProperties();
            }};
    sfx(UiSfx::Move);
}

}  // namespace mvr
