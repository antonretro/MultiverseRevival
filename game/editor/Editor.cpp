#include "game/editor/Editor.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include "engine/platform/GamePad.h"
#include "engine/platform/Window.h"
#include "engine/render/TextureCache.h"

namespace mvr {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {
constexpr int T = 16;
// Pop-ups (menu, stage settings, open, prompt) are laid out in the 416x240 menu area.
constexpr int W = Window::kVirtualWidth, H = Window::kVirtualHeight;
// The world view (grid and markers are drawn over the level at 416x240).
constexpr int WW = ScreenLayout::kWorldW, WH = ScreenLayout::kWorldH;
// The UI canvas (UI units): ribbon, status bar and property panel span it.
int uiW() { return screenLayout().uiW; }
int uiH() { return screenLayout().uiH; }
constexpr int kScrollSpeed = 4;               // pixels per frame while an arrow key is held
constexpr int kRow = 11;                      // panel row height
constexpr uint64_t kAutoSaveTicks = 60 * 60;  // one minute (the original auto-saves to Resources\Map\.AutoSave)

struct Command { const char* id; const char* label; };
// Home and General tabs: the original ribbon's buttons (docs/editor.md "Ribbon").
const Command kHome[] = {{"new", "New"}, {"open", "Open"}, {"save", "Save"}, {"saveas", "Save as"}, {"undo", "Undo"},
                         {"redo", "Redo"}, {"test", "Start test"}, {"teststart", "From start"}, {"settings", "Stage"},
                         {"exit", "Exit"}};
const Command kGeneral[] = {{"select", "Select"}, {"erase", "Eraser"}, {"fill", "Fill"}, {"playbot", "Test start"},
                            {"locktiles", "Lock T"}, {"lockitems", "Lock I"}, {"lockobj", "Lock O"},
                            {"hidetiles", "Hide T"}, {"hideitems", "Hide I"}, {"hideobj", "Hide O"}, {"grid", "Grid"}};

const char* commandLabel(const std::string& id) {
    for (const Command& c : kHome) if (id == c.id) return c.label;
    for (const Command& c : kGeneral) if (id == c.id) return c.label;
    return "";
}

// Enum labels from the editor's own tables (docs/data/editor_enums.txt).
const std::vector<std::string> kPipeTypes = {"None", "Bonus", "InStage", "WarpZone", "SubStage", "End", "Cannon"};
const std::vector<std::string> kPipeDirs = {"Up to Down", "Left to Right", "Down to Up", "Right to Left"};
const std::vector<int> kPipeDirValues = {1, 2, 4, 5};
const std::vector<std::string> kBridgeTypes = {"Static", "CycleUp", "CycleDown", "Down->Up", "Right->Left", "Up->Down",
                                               "Left->Right", "Balanced (Left)", "Balanced (Right)", "Fall (stand on)",
                                               "Fall (after once)", "D->U (after once)", "R->L (after once)",
                                               "U->D (after once)", "L->R (after once)"};
const std::vector<std::string> kAutoScroll = {"None", "Horz SuperSlow", "Horz VerySlow", "Horz Slow", "Horz Normal",
                                              "Horz Fast", "Horz God", "Vert SuperSlow", "Vert VerySlow", "Vert Slow",
                                              "Vert Normal", "Vert Fast", "Vert God", "Custom", "Dynamic"};
const std::vector<std::string> kLiquid = {"Theme default", "None", "Water", "Poison", "Lava"};
const std::vector<std::string> kEnvironment = {"Normal", "Dark cave", "Lighthouse", "ThunderStorm", "Silhouette",
                                               "ThunderStorm (far)", "Dark cave (less)"};

const char* const kObjectGroups[] = {"EventObject", "Vehicle", "Helmet", "Enemy", "MapObject"};  // topmost first

bool usesTiles(const std::string& group) { return group == "MapObject"; }

void fillRect(SDL_Renderer* r, SDL_Rect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    SDL_RenderFillRect(r, &rc);
}
void outline(SDL_Renderer* r, SDL_Rect rc, uint8_t cr, uint8_t cg, uint8_t cb, uint8_t a = 255) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, a);
    SDL_RenderDrawRect(r, &rc);
}

// Defaults for new objects that need settings to work. Placed by eye where the original's defaults are untraced.
void defaultsFor(int type, json& o) {
    if (type == 1001) { o["Length"] = 2; o["Direction"] = 1; o["Color"] = 0; o["PipeType"] = 0; }
    if (type == 1010) o["Length"] = 2;
    if (type == 6003 || type == 6010) { o["Length"] = 3; o["BridgeType"] = 0; }
    if (type == 1027 || type == 1021 || type == 1013 || type == 1019 || type == 1016 || type == 1026) { o["Width"] = 3; o["Height"] = 1; }
}

// Shown for keys a level/object doesn't have yet (MaxPage 16, MaxVerticalPage 1, Time 300, Gravity 0.33).
json fieldDefault(const std::string& key) {
    if (key == "MaxPage") return 16;
    if (key == "MaxVerticalPage") return 1;
    if (key == "Time") return 300;
    if (key == "Gravity") return 0.33;
    if (key == "Direction") return 1;
    return nullptr;
}
}  // namespace

Editor::Editor(SDL_Renderer* r, LevelViewer& viewer, const UiSkin& skin, std::string saveDir)
    : r_(r), viewer_(viewer), skin_(skin), saveDir_(std::move(saveDir)) {
    for (const char* label : {"Resume", "Start test", "Stage settings", "Save", "Save as", "Open", "New", "Exit editor"})
        menu_.add(label);
    menu_.layoutCentered(skin_.font(), W / 2, 52, 12, 6);
}

// ---------------------------------------------------------------- lifecycle

void Editor::open() {
    viewer_.setPlaying(false);
    viewer_.releaseInput();
    viewer_.setPlaceholderDrawer([this](const PlacedObject& o, int sx, int sy) {
        const PaletteEntry* e = paletteEntry(o.type);
        return e && drawIcon(e->icon, sx, sy);
    });
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    viewer_.setCamera(camX_, camY_);
    mode_ = Mode::Edit;
    undo_.clear();
    redo_.clear();
    selected_ = {};
    region_ = {};
    dirty_ = false;
    leftDown_ = rightDown_ = dragging_ = false;
    scrollX_ = scrollY_ = 0;
    viewer_.setHidden(hideTiles_, hideObjects_);
    toast("Editing: " + viewer_.worldName());
}

void Editor::toast(std::string text) {
    toast_ = std::move(text);
    toastTicks_ = 150;
}

// ---------------------------------------------------------------- undo / files

void Editor::pushUndo() {
    undo_.push_back(viewer_.snapshot());
    if (undo_.size() > 100) undo_.erase(undo_.begin());
    redo_.clear();
    dirty_ = true;
}

void Editor::undo() {
    if (undo_.empty()) { toast("Nothing to undo"); return; }
    redo_.push_back(viewer_.snapshot());
    viewer_.restore(undo_.back());
    undo_.pop_back();
    selected_ = {};
    dirty_ = true;
}

void Editor::redo() {
    if (redo_.empty()) { toast("Nothing to redo"); return; }
    undo_.push_back(viewer_.snapshot());
    viewer_.restore(redo_.back());
    redo_.pop_back();
    selected_ = {};
    dirty_ = true;
}

// Saves into the editor's own folder, never over the original game files. A level that already lives there is
// overwritten by Save; anything else (an original level, a new one) asks for a name first.
void Editor::save(bool askName) {
    const std::string file = viewer_.currentFile();
    const bool ours = !file.empty() && fs::path(file).parent_path() == fs::path(saveDir_);
    if (!askName && ours) {
        saveTo(fs::path(file).stem().string());
        return;
    }
    prompt("Save as (name)", viewer_.worldName(), [this](const std::string& name) {
        if (!name.empty()) saveTo(name);
    });
}

void Editor::saveTo(const std::string& name) {
    try {
        fs::create_directories(saveDir_);
        const fs::path out = fs::path(saveDir_) / (name + ".sfmb_map");
        viewer_.saveLevelAs(out.string());
        viewer_.setCurrentFile(viewer_.addLevelFile(out.string()));
        dirty_ = false;
        toast("Saved " + out.filename().string());
    } catch (const std::exception& ex) {
        toast(std::string("Save failed: ") + ex.what());
    }
}

void Editor::newLevel() {
    int n = 1;
    while (fs::exists(fs::path(saveDir_) / ("New level " + std::to_string(n) + ".sfmb_map"))) ++n;
    viewer_.newLevel("New level " + std::to_string(n));
    open();
}

void Editor::togglePlaytest(bool fromStart) {
    if (mode_ == Mode::Playtest) {
        viewer_.stopPlaytest();
        viewer_.setCamera(camX_, camY_);
        mode_ = Mode::Edit;
        return;
    }
    leftDown_ = rightDown_ = dragging_ = false;
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    float x = -1, y = -1;
    if (!fromStart)  // "Start test": from the PlayBot position when one is set (Design.PlayBot)
        if (auto d = viewer_.levelData().find("Design"); d != viewer_.levelData().end() && d->is_object())
            if (auto p = d->find("PlayBot"); p != d->end() && p->is_object() && p->contains("X")) {
                x = p->value("X", -1.0f);
                y = p->value("Y", -1.0f);
            }
    viewer_.startPlaytest(x, y);
    mode_ = Mode::Playtest;
}

void Editor::command(const std::string& id) {
    if (id == "new") newLevel();
    else if (id == "open") {
        std::vector<std::string> labels;
        for (size_t i = 0; i < viewer_.levelCount(); ++i) labels.push_back(std::to_string(i + 1) + ". " + viewer_.levelLabel(i));
        openList_.open(std::move(labels), static_cast<int>(viewer_.currentLevel()));
        mode_ = Mode::Open;
    } else if (id == "save") save(false);
    else if (id == "saveas") save(true);
    else if (id == "undo") undo();
    else if (id == "redo") redo();
    else if (id == "test") togglePlaytest(false);
    else if (id == "teststart") togglePlaytest(true);
    else if (id == "settings") { settingsFocus_ = 0; mode_ = Mode::Settings; }
    else if (id == "exit") exit_ = true;
    else if (id == "select") tool_ = Tool::Select;
    else if (id == "erase") tool_ = Tool::Erase;
    else if (id == "fill") tool_ = Tool::Fill;
    else if (id == "playbot") tool_ = Tool::PlayBot;
    else if (id == "locktiles") lockTiles_ = !lockTiles_;
    else if (id == "lockitems") lockItems_ = !lockItems_;
    else if (id == "lockobj") lockObjects_ = !lockObjects_;
    else if (id == "hidetiles") hideTiles_ = !hideTiles_;
    else if (id == "hideitems") hideItems_ = !hideItems_;
    else if (id == "hideobj") hideObjects_ = !hideObjects_;
    else if (id == "grid") grid_ = !grid_;
    viewer_.setHidden(hideTiles_, hideObjects_);
}

// ---------------------------------------------------------------- canvas helpers

int Editor::canvasBottom() const { return uiH() - kStatusH; }

UiRect Editor::propertyRect() const { return {uiW() - 152, canvasTop() + 2, 150, canvasBottom() - canvasTop() - 4}; }
UiRect Editor::settingsRect() const { return {58, 12, W - 116, H - 24}; }

bool Editor::worldAt(int sx, int sy, int& wx, int& wy) const {
    if (sx < 0 || sx >= uiW() || sy < canvasTop() || sy >= canvasBottom()) return false;
    if (selected_.valid() && propertyRect().contains(sx, sy)) return false;
    int px, py;  // the mouse is in UI units; the canvas is the world view under the UI
    if (!screenLayout().uiToWorld(sx, sy, px, py)) return false;
    wx = px + static_cast<int>(camX_);
    wy = py + static_cast<int>(camY_);
    const Level& lv = viewer_.level();
    return wx >= 0 && wy >= 0 && wx < lv.widthTiles * T && wy < lv.heightTiles * T;
}

bool Editor::locked(ObjectGroup g) const {
    if (g == ObjectGroup::Tile) return lockTiles_;
    if (g == ObjectGroup::Item) return lockItems_;
    return lockObjects_;
}

// Topmost object under a world point: map objects by their tile, the rest by the 16x16 box above their feet.
Editor::ObjRef Editor::objectAt(int wx, int wy) const {
    if (lockObjects_ || hideObjects_) return {};
    const json& raw = const_cast<LevelViewer&>(viewer_).levelData();
    for (const char* group : kObjectGroups) {
        auto it = raw.find(group);
        if (it == raw.end() || !it->is_array()) continue;
        for (int i = static_cast<int>(it->size()) - 1; i >= 0; --i) {
            const json& o = (*it)[i];
            if (!o.is_object()) continue;
            const double x = o.value("X", 0.0), y = o.value("Y", 0.0);
            const bool hit = usesTiles(group) ? (static_cast<int>(x) == wx / T && static_cast<int>(y) == wy / T)
                                              : (wx >= x - T / 2 && wx < x + T / 2 && wy >= y - T && wy < y);
            if (hit) return {group, i};
        }
    }
    return {};
}

json* Editor::objectJson(const ObjRef& ref) {
    if (!ref.valid()) return nullptr;
    json& raw = viewer_.levelData();
    auto it = raw.find(ref.group);
    if (it == raw.end() || !it->is_array() || ref.index >= static_cast<int>(it->size())) return nullptr;
    return &(*it)[ref.index];
}

void Editor::applyDraw(int wx, int wy, bool startOfStroke) {
    const int tx = wx / T, ty = wy / T;
    const ObjectGroup g = groupOfType(current_.type);
    if (locked(g)) return;
    if (g == ObjectGroup::Tile) {
        if (viewer_.level().tileAt(tx, ty) == current_.type) return;
        if (startOfStroke) pushUndo();
        viewer_.editTile(tx, ty, static_cast<uint16_t>(current_.type));
        return;
    }
    if (!startOfStroke) return;  // objects and items: one per click, like the original
    pushUndo();
    if (g == ObjectGroup::Item) {
        viewer_.setItemAt(tx, ty, current_.type);
        return;
    }
    const std::string group = groupName(g);
    viewer_.addObject(group, current_.type, wx, wy);
    json& list = viewer_.levelData()[group];
    defaultsFor(current_.type, list.back());
    viewer_.objectsChanged();
    selected_ = {group, static_cast<int>(list.size()) - 1};
    panelFocus_ = 0;
}

void Editor::eraseAt(int wx, int wy) {
    if (ObjRef ref = objectAt(wx, wy); ref.valid()) {
        viewer_.levelData()[ref.group].erase(static_cast<size_t>(ref.index));
        viewer_.objectsChanged();
        if (selected_.group == ref.group) selected_ = {};
        return;
    }
    const int tx = wx / T, ty = wy / T;
    if (!lockItems_ && !hideItems_ && viewer_.itemAt(tx, ty)) {
        viewer_.setItemAt(tx, ty, 0);
        return;
    }
    if (!lockTiles_ && viewer_.level().tileAt(tx, ty) != 0) viewer_.editTile(tx, ty, 0);
}

// "Fill here with selected Tile": flood fill (4-way) of the touching area of the same tile.
void Editor::fillAt(int tx, int ty) {
    if (groupOfType(current_.type) != ObjectGroup::Tile || lockTiles_) { toast("Fill needs a tile"); return; }
    const Level& lv = viewer_.level();
    const uint16_t from = lv.tileAt(tx, ty), to = static_cast<uint16_t>(current_.type);
    if (from == to) return;
    pushUndo();
    std::vector<uint8_t> seen(static_cast<size_t>(lv.widthTiles) * lv.heightTiles, 0);
    std::vector<std::array<int, 3>> edits;
    std::vector<std::pair<int, int>> stack{{tx, ty}};
    while (!stack.empty()) {
        auto [x, y] = stack.back();
        stack.pop_back();
        if (x < 0 || y < 0 || x >= lv.widthTiles || y >= lv.heightTiles) continue;
        const size_t i = static_cast<size_t>(y) * lv.widthTiles + x;
        if (seen[i] || lv.tiles[i] != from) continue;
        seen[i] = 1;
        edits.push_back({x, y, to});
        stack.push_back({x + 1, y});
        stack.push_back({x - 1, y});
        stack.push_back({x, y + 1});
        stack.push_back({x, y - 1});
    }
    viewer_.editTiles(edits);
    toast("Filled " + std::to_string(edits.size()) + " tiles");
}

void Editor::pick(int wx, int wy) {
    int type = 0;
    if (ObjRef ref = objectAt(wx, wy); ref.valid()) type = objectJson(ref)->value("Type", 0);
    else if (int item = viewer_.itemAt(wx / T, wy / T)) type = item;
    else type = viewer_.level().tileAt(wx / T, wy / T);
    if (type == 0) return;
    if (const PaletteEntry* e = paletteEntry(type)) current_ = *e;
    else current_ = {type, "Tile", -1};
    tool_ = Tool::Draw;
}

void Editor::moveSelectedTo(int wx, int wy) {
    json* o = objectJson(selected_);
    if (!o) return;
    if (usesTiles(selected_.group)) {
        if ((*o)["X"] == wx / T && (*o)["Y"] == wy / T) return;
        (*o)["X"] = wx / T;
        (*o)["Y"] = wy / T;
    } else {
        (*o)["X"] = static_cast<double>(wx / T * T + T / 2);
        (*o)["Y"] = static_cast<double>((wy / T + 1) * T);
    }
    viewer_.objectsChanged();
}

void Editor::toggleSelectedKey(const char* key) {
    json* o = objectJson(selected_);
    if (!o) { toast("Select an object first (S, then click)"); return; }
    pushUndo();
    const bool on = !(o->contains(key) && (*o)[key].is_boolean() && (*o)[key].get<bool>());
    (*o)[key] = on;
    viewer_.objectsChanged();
    toast(std::string(key) + (on ? " on" : " off"));
}

void Editor::deleteSelection() {
    if (selected_.valid()) {
        pushUndo();
        viewer_.levelData()[selected_.group].erase(static_cast<size_t>(selected_.index));
        viewer_.objectsChanged();
        selected_ = {};
        return;
    }
    if (!region_.valid()) return;
    pushUndo();
    copySelection(true);
}

// Copies the selected object, or everything in the selected tile region (tiles, items, objects). Cut clears it.
void Editor::copySelection(bool cut) {
    clip_ = {};
    if (selected_.valid()) {
        json o = *objectJson(selected_);
        o["X"] = 0;
        o["Y"] = 0;
        clip_.objects[selected_.group] = json::array({o});
        if (cut) {
            viewer_.levelData()[selected_.group].erase(static_cast<size_t>(selected_.index));
            viewer_.objectsChanged();
            selected_ = {};
        }
        toast(cut ? "Cut object" : "Copied object");
        return;
    }
    if (!region_.valid()) { toast("Select something first (S, then drag)"); return; }
    const Level& lv = viewer_.level();
    clip_.w = region_.x1 - region_.x0 + 1;
    clip_.h = region_.y1 - region_.y0 + 1;
    std::vector<std::array<int, 3>> clears;
    for (int y = region_.y0; y <= region_.y1; ++y)
        for (int x = region_.x0; x <= region_.x1; ++x) {
            clip_.tiles.push_back(lv.tileAt(x, y));
            if (cut && !lockTiles_) clears.push_back({x, y, 0});
        }
    json& raw = viewer_.levelData();
    for (const char* group : kObjectGroups) {
        auto it = raw.find(group);
        if (it == raw.end() || !it->is_array()) continue;
        json kept = json::array();
        for (const json& o : *it) {
            const double x = o.value("X", 0.0), y = o.value("Y", 0.0);
            const int tx = usesTiles(group) ? static_cast<int>(x) : static_cast<int>(x) / T;
            const int ty = usesTiles(group) ? static_cast<int>(y) : static_cast<int>(y - 1) / T;
            const bool inside = tx >= region_.x0 && tx <= region_.x1 && ty >= region_.y0 && ty <= region_.y1;
            if (inside) {
                json c = o;
                c["X"] = usesTiles(group) ? json(tx - region_.x0) : json(x - region_.x0 * T);
                c["Y"] = usesTiles(group) ? json(ty - region_.y0) : json(y - region_.y0 * T);
                clip_.objects[group].push_back(c);
            }
            if (!(inside && cut && !lockObjects_)) kept.push_back(o);
        }
        *it = std::move(kept);
    }
    if (auto it = raw.find("Item"); it != raw.end() && it->is_array()) {
        json kept = json::array();
        for (const json& o : *it) {
            const int idx = o.value("Index", -1), x = idx % lv.widthTiles, y = idx / lv.widthTiles;
            const bool inside = idx >= 0 && x >= region_.x0 && x <= region_.x1 && y >= region_.y0 && y <= region_.y1;
            if (inside) clip_.objects["Item"].push_back({{"DX", x - region_.x0}, {"DY", y - region_.y0}, {"Type", o.value("Type", 0)}});
            if (!(inside && cut && !lockItems_)) kept.push_back(o);
        }
        *it = std::move(kept);
    }
    if (cut) {
        viewer_.editTiles(clears);
        viewer_.objectsChanged();
        region_ = {};
    }
    toast(std::string(cut ? "Cut " : "Copied ") + std::to_string(clip_.w) + "x" + std::to_string(clip_.h));
}

void Editor::paste(int tx, int ty) {
    if (clip_.tiles.empty() && clip_.objects.empty()) { toast("Clipboard is empty"); return; }
    pushUndo();
    std::vector<std::array<int, 3>> edits;
    for (int y = 0; y < clip_.h; ++y)
        for (int x = 0; x < clip_.w; ++x) edits.push_back({tx + x, ty + y, clip_.tiles[static_cast<size_t>(y) * clip_.w + x]});
    viewer_.editTiles(edits);
    json& raw = viewer_.levelData();
    const int w = viewer_.level().widthTiles, h = viewer_.level().heightTiles;
    for (auto it = clip_.objects.begin(); it != clip_.objects.end(); ++it) {
        if (it.key() == "Item") {
            json& items = raw["Item"];
            if (!items.is_array()) items = json::array();
            for (const json& c : *it) {
                const int x = tx + c.value("DX", 0), y = ty + c.value("DY", 0);
                if (x >= w || y >= h) continue;
                items.push_back({{"Index", y * w + x}, {"Type", c.value("Type", 0)}});
            }
            continue;
        }
        json& list = raw[it.key()];
        if (!list.is_array()) list = json::array();
        for (json c : *it) {
            if (usesTiles(it.key())) { c["X"] = c.value("X", 0) + tx; c["Y"] = c.value("Y", 0) + ty; }
            else if (clip_.tiles.empty()) { c["X"] = static_cast<double>(tx * T + T / 2); c["Y"] = static_cast<double>((ty + 1) * T); }
            else { c["X"] = c.value("X", 0.0) + tx * T; c["Y"] = c.value("Y", 0.0) + ty * T; }
            list.push_back(c);
        }
    }
    viewer_.objectsChanged();
    toast("Pasted");
}

// ---------------------------------------------------------------- panels

std::vector<Editor::Field> Editor::objectFields(const json& o) const {
    const int type = o.value("Type", 0);
    std::vector<Field> f;
    auto add = [&](Field x) { if (x.label.empty()) x.label = x.key; f.push_back(std::move(x)); };
    if (type == 1001 || type == 1009 || type == 1010) {
        add({"Length", "", Field::Int, {}, {}, 1, 1, 64});
        add({"Direction", "", Field::Enum, kPipeDirs, kPipeDirValues});
        add({"Color", "", Field::Int, {}, {}, 1, 0, 3});
        add({"PipeType", "", Field::Enum, kPipeTypes});
        add({"StageName", "", Field::Text});
        add({"ExitIndex", "", Field::Int, {}, {}, 1, 0, 99});
        add({"UseAsExitIndex", "", Field::Int, {}, {}, 1, -1, 99});
    } else if (type == 1006) {
        add({"ExitIndex", "", Field::Int, {}, {}, 1, 0, 99});
    } else if (type == 1022 || type == 6032 || type == 6052 || type == 6043) {
        add({"Message", "", Field::Text});
    } else if (type >= 3000 && type < 4000) {
        add({"Winged", "", Field::Bool});
        add({"PowerUp", "", Field::Bool});
        add({"Direction", "", Field::Int, {}, {}, 1, 0, 3});
        if (type == 3002 || type == 3004 || type == 3017 || type == 3018) add({"IsEmptyShell", "", Field::Bool});
    } else if (type == 6023) {
        add({"PairIndex", "", Field::Int, {}, {}, 1, 0, 99});
        add({"Locked", "", Field::Bool});
        add({"StageName", "", Field::Text});
        add({"ResetStage", "", Field::Bool});
        add({"PSwitchDoor", "", Field::Bool});
        add({"IsEndOfStage", "", Field::Bool});
    } else if (type == 6003 || type == 6010) {
        add({"BridgeType", "", Field::Enum, kBridgeTypes});
        add({"Length", "", Field::Int, {}, {}, 1, 1, 32});
        add({"MoveDistance", "", Field::Int, {}, {}, 1, 0, 999});
        add({"MoveDuration", "", Field::Int, {}, {}, 10, 0, 9999});
        add({"IsShortSize", "", Field::Bool});
    } else if (type == 6009) {
        add({"Text", "", Field::Text});
        add({"Scale", "", Field::Float, {}, {}, 0.1, 0.1, 10});
    } else if (type == 6050) {
        add({"BGM", "", Field::Text});
        add({"WholeStage", "", Field::Bool});
    } else if (type == 6056) {
        add({"Index", "", Field::Int, {}, {}, 1, 0, 99});
        add({"TargetIndex", "", Field::Int, {}, {}, 1, 0, 99});
    } else if (type == 1027 || type == 1021 || type == 1013 || type == 1019 || type == 1016 || type == 1026) {
        add({"Width", "", Field::Int, {}, {}, 1, 1, 64});
        add({"Height", "", Field::Int, {}, {}, 1, 1, 64});
    }
    // Every other key the object already has (levels made with the original editor carry many).
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (it.key() == "Type" || it.key() == "X" || it.key() == "Y") continue;
        if (std::any_of(f.begin(), f.end(), [&](const Field& x) { return x.key == it.key(); })) continue;
        Field x{it.key(), it.key()};
        if (it->is_boolean()) x.kind = Field::Bool;
        else if (it->is_number_float()) { x.kind = Field::Float; x.step = 0.1; }
        else if (it->is_number()) x.kind = Field::Int;
        else if (it->is_string()) x.kind = Field::Text;
        else continue;  // nested data (custom enemy templates…) is not editable here yet
        f.push_back(std::move(x));
    }
    return f;
}

std::vector<Editor::Field> Editor::settingsFields() const {
    std::vector<Field> f;
    f.push_back({"Title", "Title", Field::Text});
    f.push_back({"Creator", "Creator", Field::Text});
    f.push_back({"GameTheme", "Game style", Field::Choice, viewer_.styleNames()});
    f.push_back({"Theme", "Theme", Field::Choice, viewer_.themeNames()});
    f.push_back({"MaxPage", "Width (pages)", Field::Int, {}, {}, 1, 1, 200});
    f.push_back({"MaxVerticalPage", "Height (pages)", Field::Int, {}, {}, 1, 1, 50});
    f.push_back({"Time", "Time (-1 = none)", Field::Int, {}, {}, 10, -1, 999});
    f.push_back({"Gravity", "Gravity", Field::Float, {}, {}, 0.01, 0.01, 2});
    f.push_back({"AutoScroll", "Auto scroll", Field::Enum, kAutoScroll});
    f.push_back({"LiquidLayer", "Liquid", Field::Enum, kLiquid});
    f.push_back({"Environment", "Environment", Field::Enum, kEnvironment});
    f.push_back({"NextStageName", "Next stage", Field::Text});
    f.push_back({"CanGoBack", "Can go back", Field::Bool});
    f.push_back({"HideHUD", "Hide HUD", Field::Bool});
    f.push_back({"InitialLifeCount", "Lives at start", Field::Int, {}, {}, 1, 0, 99});
    f.push_back({"MaxHP", "Max HP", Field::Int, {}, {}, 1, 0, 99});
    return f;
}

std::string Editor::fieldValue(const Field& f, const json& data) const {
    const json v = data.contains(f.key) && !data[f.key].is_null() ? data[f.key] : fieldDefault(f.key);
    switch (f.kind) {
        case Field::Bool: return v.is_boolean() && v.get<bool>() ? "Yes" : "No";
        case Field::Text: case Field::Choice: return v.is_string() ? v.get<std::string>() : "";
        case Field::Float: {
            char buf[32];
            SDL_snprintf(buf, sizeof buf, "%.2f", v.is_number() ? v.get<double>() : 0.0);
            return buf;
        }
        case Field::Enum: {
            const int n = v.is_number() ? v.get<int>() : 0;
            for (size_t i = 0; i < f.options.size(); ++i)
                if ((f.values.empty() ? static_cast<int>(i) : f.values[i]) == n) return f.options[i];
            return std::to_string(n);
        }
        default: return std::to_string(v.is_number() ? v.get<int>() : 0);
    }
}

void Editor::stepField(const Field& f, json& data, int dir, bool big) {
    const json v = data.contains(f.key) && !data[f.key].is_null() ? data[f.key] : fieldDefault(f.key);
    switch (f.kind) {
        case Field::Bool: data[f.key] = !(v.is_boolean() && v.get<bool>()); break;
        case Field::Int: {
            const double n = (v.is_number() ? v.get<int>() : 0) + dir * f.step * (big ? 10 : 1);
            data[f.key] = static_cast<int>(std::clamp(n, f.min, f.max));
            break;
        }
        case Field::Float: {
            const double n = (v.is_number() ? v.get<double>() : 0.0) + dir * f.step * (big ? 10 : 1);
            data[f.key] = std::round(std::clamp(n, f.min, f.max) * 1000.0) / 1000.0;
            break;
        }
        case Field::Enum: {
            if (f.options.empty()) break;
            const int cur = v.is_number() ? v.get<int>() : 0;
            int i = 0;
            for (size_t k = 0; k < f.options.size(); ++k)
                if ((f.values.empty() ? static_cast<int>(k) : f.values[k]) == cur) i = static_cast<int>(k);
            const int n = static_cast<int>(f.options.size());
            i = ((i + dir) % n + n) % n;
            data[f.key] = f.values.empty() ? i : f.values[i];
            break;
        }
        case Field::Choice: {
            if (f.options.empty()) break;
            const std::string cur = v.is_string() ? v.get<std::string>() : "";
            auto it = std::find(f.options.begin(), f.options.end(), cur);
            const int n = static_cast<int>(f.options.size());
            int i = it == f.options.end() ? 0 : static_cast<int>(it - f.options.begin()) + dir;
            i = (i % n + n) % n;
            data[f.key] = f.options[i];
            break;
        }
        case Field::Text: break;
    }
}

void Editor::editField(const Field& f, json* data, std::function<void(const std::string&)> changed) {
    const std::string key = f.key;
    prompt(f.label, fieldValue(f, *data), [this, data, key, changed](const std::string& text) {
        pushUndo();
        (*data)[key] = text;
        changed(key);
    });
}

void Editor::prompt(std::string label, std::string value, std::function<void(const std::string&)> done) {
    promptReturn_ = mode_;
    promptLabel_ = std::move(label);
    promptText_ = std::move(value);
    promptDone_ = std::move(done);
    mode_ = Mode::Prompt;
    SDL_StartTextInput();
}

void Editor::settingsChanged(const std::string& key) {
    json& raw = viewer_.levelData();
    if (key == "MaxPage" || key == "MaxVerticalPage") {
        viewer_.resizeLevel(raw.value("MaxPage", 16), raw.value("MaxVerticalPage", 1));
        selected_ = {};
    } else if (key == "GameTheme" || key == "Theme" || key == "Title") {
        viewer_.applySettings();
    }
    dirty_ = true;
}

// ---------------------------------------------------------------- events

bool Editor::handlePanelEvent(const SDL_Event& e, const std::vector<Field>& fields, json& data, int& focus, UiRect rc,
                              const std::function<void(const std::string&)>& changed) {
    if (fields.empty()) return false;
    focus = std::clamp(focus, 0, static_cast<int>(fields.size()) - 1);
    const int top = rc.y + 16;
    if (e.type == SDL_MOUSEBUTTONDOWN && rc.contains(e.button.x, e.button.y)) {
        const int row = (e.button.y - top) / kRow;
        if (e.button.y < top || row >= static_cast<int>(fields.size())) return true;
        focus = row;
        const Field& f = fields[static_cast<size_t>(row)];
        if (f.kind == Field::Text) { editField(f, &data, changed); return true; }
        // Click the left half of the value to go down, the right half (or right-click: down) to go up.
        int dir = e.button.x < rc.x + rc.w - 30 ? -1 : 1;
        if (f.kind == Field::Bool) dir = 1;
        if (e.button.button == SDL_BUTTON_RIGHT) dir = -1;
        pushUndo();
        stepField(f, data, dir, (SDL_GetModState() & KMOD_SHIFT) != 0);
        changed(f.key);
        return true;
    }
    if (e.type != SDL_KEYDOWN) return false;
    const bool big = (SDL_GetModState() & KMOD_SHIFT) != 0;
    const int n = static_cast<int>(fields.size());
    switch (e.key.keysym.sym) {
        case SDLK_UP: focus = (focus + n - 1) % n; return true;
        case SDLK_DOWN: focus = (focus + 1) % n; return true;
        case SDLK_LEFT: case SDLK_RIGHT: {
            const Field& f = fields[static_cast<size_t>(focus)];
            if (f.kind == Field::Text) return true;
            pushUndo();
            stepField(f, data, e.key.keysym.sym == SDLK_LEFT ? -1 : 1, big);
            changed(f.key);
            return true;
        }
        case SDLK_RETURN: case SDLK_KP_ENTER: {
            const Field& f = fields[static_cast<size_t>(focus)];
            if (f.kind == Field::Text) editField(f, &data, changed);
            else { pushUndo(); stepField(f, data, 1, false); changed(f.key); }
            return true;
        }
        default: return false;
    }
}

void Editor::handleEvent(const SDL_Event& event) {
    SDL_Event e = event;  // mouse in UI units; pop-ups get it relative to the menu area
    if (mode_ != Mode::Edit && mode_ != Mode::Playtest) {
        const ScreenLayout& s = screenLayout();
        if (e.type == SDL_MOUSEMOTION) { e.motion.x -= s.menuX; e.motion.y -= s.menuY; }
        if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) { e.button.x -= s.menuX; e.button.y -= s.menuY; }
    }
    const SDL_Keycode key = e.type == SDL_KEYDOWN ? e.key.keysym.sym : 0;
    const bool ctrl = (SDL_GetModState() & KMOD_CTRL) != 0, shift = (SDL_GetModState() & KMOD_SHIFT) != 0;

    switch (mode_) {
        case Mode::Playtest:
            if (e.type == SDL_KEYDOWN && !e.key.repeat && (key == SDLK_F5 || key == SDLK_ESCAPE)) {
                togglePlaytest();
                return;
            }
            viewer_.handleEvent(e);
            return;

        case Mode::Prompt:
            if (e.type == SDL_TEXTINPUT) {
                if (promptText_.size() < 64) promptText_ += e.text.text;
            } else if (e.type == SDL_KEYDOWN) {
                if (key == SDLK_BACKSPACE && !promptText_.empty()) {
                    do promptText_.pop_back();
                    while (!promptText_.empty() && (static_cast<unsigned char>(promptText_.back()) & 0xC0) == 0x80);
                } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE) {
                    SDL_StopTextInput();
                    mode_ = promptReturn_;
                    if (key != SDLK_ESCAPE && promptDone_) promptDone_(promptText_);
                }
            }
            return;

        case Mode::Menu: {
            UiInput in;
            if (e.type == SDL_MOUSEMOTION) {
                if (int i = menu_.hit(e.motion.x, e.motion.y); i >= 0) menu_.setFocus(i);
                return;
            }
            if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                const int i = menu_.hit(e.button.x, e.button.y);
                if (i < 0) return;
                menu_.setFocus(i);
                in.confirm = true;
            } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                if (key == SDLK_UP) in.up = true;
                else if (key == SDLK_DOWN) in.down = true;
                else if (key == SDLK_RETURN || key == SDLK_z || key == SDLK_SPACE) in.confirm = true;
                else if (key == SDLK_ESCAPE || key == SDLK_x) in.cancel = true;
                else return;
            } else {
                return;
            }
            const UiMenu::Event ev = menu_.update(in);
            if (ev == UiMenu::Event::Cancelled) mode_ = Mode::Edit;
            if (ev != UiMenu::Event::Activated) return;
            mode_ = Mode::Edit;
            static const char* const ids[] = {"", "test", "settings", "save", "saveas", "open", "new", "exit"};
            if (menu_.focus() > 0) command(ids[menu_.focus()]);
            return;
        }

        case Mode::Open: {
            if (e.type != SDL_KEYDOWN) return;
            UiInput in;
            if (key == SDLK_UP) in.up = true;
            else if (key == SDLK_DOWN) in.down = true;
            else if (key == SDLK_LEFT) in.left = true;
            else if (key == SDLK_RIGHT) in.right = true;
            else if (key == SDLK_RETURN || key == SDLK_z || key == SDLK_SPACE) in.confirm = true;
            else if (key == SDLK_ESCAPE || key == SDLK_x) in.cancel = true;
            switch (openList_.update(in)) {
                case StageSelectScreen::Action::Play:
                    viewer_.openLevel(static_cast<size_t>(openList_.selected()));
                    open();
                    break;
                case StageSelectScreen::Action::Back: mode_ = Mode::Edit; break;
                default: break;
            }
            return;
        }

        case Mode::Settings: {
            if (e.type == SDL_KEYDOWN && (key == SDLK_ESCAPE || (key == SDLK_x && !ctrl))) { mode_ = Mode::Edit; return; }
            if (e.type == SDL_MOUSEBUTTONDOWN && !settingsRect().contains(e.button.x, e.button.y)) { mode_ = Mode::Edit; return; }
            handlePanelEvent(e, settingsFields(), viewer_.levelData(), settingsFocus_, settingsRect(),
                             [this](const std::string& k) { settingsChanged(k); });
            return;
        }

        case Mode::Edit: break;
    }

    // ---- Edit mode ----
    if (e.type == SDL_KEYDOWN && !e.key.repeat) {
        if (ctrl) {
            switch (key) {
                case SDLK_z: undo(); return;
                case SDLK_y: redo(); return;
                case SDLK_c: copySelection(false); return;
                case SDLK_x: pushUndo(); copySelection(true); return;
                case SDLK_v: {
                    int wx, wy;
                    if (worldAt(mouseX_, mouseY_, wx, wy)) paste(wx / T, wy / T);
                    else {
                        const ScreenLayout& s = screenLayout();  // first world row below the ribbon
                        const int top = std::max(0, (canvasTop() * s.uiScale - s.worldY) / s.worldScale);
                        paste(static_cast<int>(camX_) / T + 2, (static_cast<int>(camY_) + top) / T + 2);
                    }
                    return;
                }
                case SDLK_n: command("new"); return;
                case SDLK_o: command("open"); return;
                case SDLK_s: save(shift); return;
                case SDLK_F5: togglePlaytest(true); return;
                case SDLK_f: toast("Object list: not built yet"); return;
                default: break;
            }
        }
        // Arrow keys belong to the property panel while the mouse is over it.
        if (selected_.valid() && propertyRect().contains(mouseX_, mouseY_))
            if (json* o = objectJson(selected_))
                if (handlePanelEvent(e, objectFields(*o), *o, panelFocus_, propertyRect(),
                                     [this](const std::string&) { viewer_.objectsChanged(); }))
                    return;
        switch (key) {
            case SDLK_F5: case SDLK_SPACE: togglePlaytest(false); return;  // original: F5, Space or double-click
            case SDLK_ESCAPE:
                if (selected_.valid() || region_.valid()) { selected_ = {}; region_ = {}; }
                else { menu_.setFocus(0); mode_ = Mode::Menu; }
                return;
            case SDLK_DELETE: case SDLK_BACKSPACE: deleteSelection(); return;
            case SDLK_e: tool_ = Tool::Erase; return;
            case SDLK_s: tool_ = Tool::Select; return;
            case SDLK_d: tool_ = Tool::Draw; return;
            case SDLK_f: tool_ = Tool::Fill; return;
            case SDLK_b: tool_ = Tool::PlayBot; return;
            case SDLK_w: case SDLK_KP_MULTIPLY: toggleSelectedKey("Winged"); return;
            case SDLK_p: case SDLK_KP_PLUS: case SDLK_EQUALS: toggleSelectedKey("PowerUp"); return;
            case SDLK_g: grid_ = !grid_; return;
            case SDLK_TAB: ribbon_ = !ribbon_; return;
            case SDLK_BACKQUOTE: case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4:
                toast("Sub stages: not built yet");
                return;
            default: break;
        }
    }
    handleEditEvent(e);
}

void Editor::cycleTab(int dir) {
    const int n = static_cast<int>(paletteTabs().size()) + 2;  // Home, General, then the palette tabs
    tab_ = ((tab_ + dir) % n + n) % n;
    stripScroll_ = 0;
    ribbon_ = true;
}

std::vector<Editor::HitButton> Editor::layoutStrip() const {
    std::vector<HitButton> out;
    const int y = kTabH + 2;
    int x = 2 - stripScroll_;
    if (tab_ <= 1) {
        const auto addCmds = [&](const Command* list, size_t n) {
            for (size_t i = 0; i < n; ++i) {
                const int w = skin_.font().textWidth(list[i].label) + 6;
                out.push_back({{x, y, w, 15}, -1, -1, -1, list[i].id});
                x += w + 2;
            }
        };
        if (tab_ == 0) addCmds(kHome, std::size(kHome));
        else addCmds(kGeneral, std::size(kGeneral));
        return out;
    }
    const PaletteTab& t = paletteTabs()[static_cast<size_t>(tab_ - 2)];
    for (size_t p = 0; p < t.panels.size(); ++p) {
        for (size_t b = 0; b < t.panels[p].buttons.size(); ++b) {
            if (shownVariants(tab_, static_cast<int>(p), static_cast<int>(b)).empty()) continue;
            out.push_back({{x, y, 16, 16}, tab_, static_cast<int>(p), static_cast<int>(b), ""});
            x += 18;
        }
        x += 6;  // gap between panels, like the ribbon's panel borders
    }
    return out;
}

std::vector<PaletteEntry> Editor::shownVariants(int tab, int panel, int button) const {
    std::vector<PaletteEntry> out;
    const StyleRules& rules = viewer_.styleRules();
    for (const PaletteEntry& v : paletteTabs()[static_cast<size_t>(tab - 2)].panels[static_cast<size_t>(panel)]
                                     .buttons[static_cast<size_t>(button)].variants)
        if (v.type >= 60000 || rules.allows(v.type)) out.push_back(v);  // 6000x: palette group headers
    return out;
}

void Editor::handleEditEvent(const SDL_Event& e) {
    switch (e.type) {
        case SDL_KEYDOWN: case SDL_KEYUP: {
            if (e.key.repeat) return;
            const bool down = e.type == SDL_KEYDOWN;
            const SDL_Keycode k = e.key.keysym.sym;
            if (k == SDLK_LEFT) scrollX_ = down ? -1 : (scrollX_ < 0 ? 0 : scrollX_);
            else if (k == SDLK_RIGHT) scrollX_ = down ? 1 : (scrollX_ > 0 ? 0 : scrollX_);
            else if (k == SDLK_UP) scrollY_ = down ? -1 : (scrollY_ < 0 ? 0 : scrollY_);
            else if (k == SDLK_DOWN) scrollY_ = down ? 1 : (scrollY_ > 0 ? 0 : scrollY_);
            return;
        }
        case SDL_MOUSEWHEEL: {
            const bool shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
            if (ribbon_ && mouseY_ >= 0 && mouseY_ < canvasTop()) {
                const auto buttons = layoutStrip();
                const int total = buttons.empty() ? 0 : buttons.back().rc.x + buttons.back().rc.w + stripScroll_ + 4;
                stripScroll_ = std::clamp(stripScroll_ - (e.wheel.y - e.wheel.x) * 24, 0, std::max(0, total - uiW()));
            } else if (shift) {
                camY_ -= e.wheel.y * T * 2;
            } else {
                camX_ -= (e.wheel.y - e.wheel.x) * T * 2;
            }
            return;
        }
        case SDL_MOUSEMOTION: {
            mouseX_ = e.motion.x;
            mouseY_ = e.motion.y;
            int wx, wy;
            if (!worldAt(mouseX_, mouseY_, wx, wy)) return;
            if (leftDown_) {
                if (tool_ == Tool::Draw) applyDraw(wx, wy, false);
                else if (tool_ == Tool::Erase) eraseAt(wx, wy);
                else if (tool_ == Tool::Select && dragging_) {
                    if (selected_.valid()) moveSelectedTo(wx, wy);
                    else region_ = {std::min(dragStartX_, wx) / T, std::min(dragStartY_, wy) / T,
                                    std::max(dragStartX_, wx) / T, std::max(dragStartY_, wy) / T};
                }
            } else if (rightDown_) {
                eraseAt(wx, wy);
            }
            return;
        }
        case SDL_MOUSEBUTTONUP:
            if (e.button.button == SDL_BUTTON_LEFT) { leftDown_ = false; dragging_ = false; }
            if (e.button.button == SDL_BUTTON_RIGHT) rightDown_ = false;
            return;
        case SDL_MOUSEBUTTONDOWN: break;
        default: return;
    }

    // Mouse button down.
    mouseX_ = e.button.x;
    mouseY_ = e.button.y;
    const int button = e.button.button;
    if (ribbon_ && mouseY_ < canvasTop()) {
        if (mouseY_ < kTabH) {  // tabs
            int x = 2;
            const auto& tabs = paletteTabs();
            for (int t = 0; t < static_cast<int>(tabs.size()) + 2; ++t) {
                const char* name = t == 0 ? "Home" : t == 1 ? "General" : tabs[static_cast<size_t>(t - 2)].name;
                const int w = skin_.font().textWidth(name) + 8;
                if (mouseX_ >= x && mouseX_ < x + w) { tab_ = t; stripScroll_ = 0; return; }
                x += w + 1;
            }
            return;
        }
        for (const HitButton& b : layoutStrip()) {
            if (!b.rc.contains(mouseX_, mouseY_)) continue;
            if (!b.command.empty()) { command(b.command); return; }
            const auto variants = shownVariants(b.tab, b.panel, b.button);
            int& v = variant_[b.tab * 10000 + b.panel * 100 + b.button];
            if (button == SDL_BUTTON_RIGHT && variants.size() > 1) v = (v + 1) % static_cast<int>(variants.size());
            current_ = variants[static_cast<size_t>(std::clamp(v, 0, static_cast<int>(variants.size()) - 1))];
            tool_ = Tool::Draw;
            return;
        }
        return;
    }
    if (selected_.valid() && propertyRect().contains(mouseX_, mouseY_)) {
        if (json* o = objectJson(selected_))
            handlePanelEvent(e, objectFields(*o), *o, panelFocus_, propertyRect(), [this](const std::string&) { viewer_.objectsChanged(); });
        return;
    }
    int wx, wy;
    if (!worldAt(mouseX_, mouseY_, wx, wy)) return;
    if (button == SDL_BUTTON_MIDDLE) { pick(wx, wy); return; }
    if (button == SDL_BUTTON_RIGHT) {  // right button erases in every tool (the original opens a context menu)
        pushUndo();
        rightDown_ = true;
        eraseAt(wx, wy);
        return;
    }
    if (button != SDL_BUTTON_LEFT) return;
    leftDown_ = true;
    switch (tool_) {
        case Tool::Draw: applyDraw(wx, wy, true); break;
        case Tool::Erase: pushUndo(); eraseAt(wx, wy); break;
        case Tool::Fill: fillAt(wx / T, wy / T); break;
        case Tool::PlayBot:
            pushUndo();
            viewer_.levelData()["Design"]["PlayBot"] = {{"X", static_cast<double>(wx)}, {"Y", static_cast<double>((wy / T + 1) * T)}};
            toast("Test starts here (F5 / Space)");
            break;
        case Tool::Select: {
            const ObjRef ref = objectAt(wx, wy);
            selected_ = ref;
            panelFocus_ = 0;
            region_ = {};
            dragging_ = true;
            dragStartX_ = wx;
            dragStartY_ = wy;
            if (ref.valid()) pushUndo();  // the drag may move it
            else region_ = {wx / T, wy / T, wx / T, wy / T};
            break;
        }
    }
}

// ---------------------------------------------------------------- tick / draw

Editor::Action Editor::tick() {
    ++ticks_;
    if (toastTicks_ > 0) --toastTicks_;
    if (exit_) {
        exit_ = false;
        viewer_.setPlaceholderDrawer(nullptr);
        viewer_.setHidden(false, false);
        return Action::Exit;
    }
    if (mode_ == Mode::Playtest) {
        viewer_.tick();
        return Action::None;
    }
    if (mode_ == Mode::Edit) {
        camX_ += scrollX_ * kScrollSpeed;
        camY_ += scrollY_ * kScrollSpeed;
    }
    viewer_.setCamera(camX_, camY_);
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    if (dirty_ && ticks_ - lastAutoSave_ > kAutoSaveTicks) {  // auto-save, silently, into MyLevels/.AutoSave
        lastAutoSave_ = ticks_;
        try {
            const fs::path dir = fs::path(saveDir_) / ".AutoSave";
            fs::create_directories(dir);
            viewer_.saveLevelAs((dir / (viewer_.worldName() + ".sfmb_map")).string());
        } catch (const std::exception&) {
        }
    }
    return Action::None;
}

bool Editor::drawIcon(int icon, int x, int y, int size, uint8_t alpha) {
    if (icon < 0) return false;
    TextureCache* tex = viewer_.textures();
    SDL_Texture* sheet = tex ? tex->get("DesignPalette") : nullptr;
    if (!sheet) return false;
    SDL_Rect src{(icon % 16) * 32, (icon / 16) * 32, 32, 32};
    SDL_Rect dst{x, y, size, size};
    SDL_SetTextureAlphaMod(sheet, alpha);
    SDL_RenderCopy(r_, sheet, &src, &dst);
    SDL_SetTextureAlphaMod(sheet, 255);
    return true;
}

void Editor::drawRibbon() {
    fillRect(r_, {0, 0, uiW(), kTabH + kStripH}, 0, 0, 0, 0xD0);
    int x = 2;
    const auto& tabs = paletteTabs();
    for (int t = 0; t < static_cast<int>(tabs.size()) + 2; ++t) {
        const char* name = t == 0 ? "Home" : t == 1 ? "General" : tabs[static_cast<size_t>(t - 2)].name;
        const int w = skin_.font().textWidth(name) + 8;
        if (t == tab_) fillRect(r_, {x, 0, w, kTabH}, 0x50, 0x50, 0x70, 0xFF);
        skin_.text(r_, name, x + 4, 2, t == tab_ ? UiColor::TextFocus : UiColor::Text, BitmapFont::Align::Left, false);
        x += w + 1;
    }
    SDL_SetRenderDrawColor(r_, 0x50, 0x50, 0x70, 255);
    SDL_RenderDrawLine(r_, 0, kTabH, uiW(), kTabH);

    hoverName_.clear();
    auto isOn = [&](const std::string& id) {
        return (id == "select" && tool_ == Tool::Select) || (id == "erase" && tool_ == Tool::Erase) ||
               (id == "fill" && tool_ == Tool::Fill) || (id == "playbot" && tool_ == Tool::PlayBot) ||
               (id == "locktiles" && lockTiles_) || (id == "lockitems" && lockItems_) || (id == "lockobj" && lockObjects_) ||
               (id == "hidetiles" && hideTiles_) || (id == "hideitems" && hideItems_) || (id == "hideobj" && hideObjects_) ||
               (id == "grid" && grid_);
    };
    for (const HitButton& b : layoutStrip()) {
        if (b.rc.x > uiW() || b.rc.x + b.rc.w < 0) continue;
        const bool hover = b.rc.contains(mouseX_, mouseY_);
        if (!b.command.empty()) {
            const bool on = isOn(b.command);
            fillRect(r_, {b.rc.x, b.rc.y, b.rc.w, b.rc.h}, on ? 0x70 : 0x30, on ? 0x58 : 0x30, on ? 0x10 : 0x48, 0xFF);
            if (hover) outline(r_, {b.rc.x, b.rc.y, b.rc.w, b.rc.h}, 0xFF, 0xD8, 0x00);
            skin_.text(r_, commandLabel(b.command), b.rc.x + 3, b.rc.y + 4, UiColor::Text, BitmapFont::Align::Left, false);
            continue;
        }
        const auto variants = shownVariants(b.tab, b.panel, b.button);
        auto vit = variant_.find(b.tab * 10000 + b.panel * 100 + b.button);
        const int vi = vit == variant_.end() ? 0 : std::clamp(vit->second, 0, static_cast<int>(variants.size()) - 1);
        const PaletteEntry& entry = variants[static_cast<size_t>(vi)];
        const bool chosen = tool_ == Tool::Draw && entry.type == current_.type;
        if (chosen) fillRect(r_, {b.rc.x - 1, b.rc.y - 1, 18, 18}, 0x70, 0x58, 0x10, 0xFF);
        if (!drawIcon(entry.icon, b.rc.x, b.rc.y)) outline(r_, {b.rc.x, b.rc.y, 16, 16}, 0x80, 0x80, 0x80);
        if (variants.size() > 1) fillRect(r_, {b.rc.x + 13, b.rc.y + 13, 3, 3}, 0xFF, 0xD8, 0x00, 0xFF);  // drop-down mark
        if (hover) {
            outline(r_, {b.rc.x - 1, b.rc.y - 1, 18, 18}, 0xFF, 0xD8, 0x00);
            hoverName_ = std::string(entry.name) + (variants.size() > 1 ? "  (right-click: next)" : "");
        }
    }
}

void Editor::drawStatus() {
    const int y = uiH() - kStatusH;
    fillRect(r_, {0, y, uiW(), kStatusH}, 0, 0, 0, 0xD0);
    static const char* const toolNames[] = {"SELECT", "DRAW", "ERASE", "FILL", "TEST START"};
    std::string s = toolNames[static_cast<int>(tool_)];
    if (!hoverName_.empty()) s += ": " + hoverName_;
    else if (tool_ == Tool::Draw || tool_ == Tool::Fill) s += ": " + std::string(current_.name);
    else if (json* o = objectJson(selected_)) {
        const PaletteEntry* e = paletteEntry(o->value("Type", 0));
        s += ": " + (e ? std::string(e->name) : std::to_string(o->value("Type", 0)));
    }
    int wx, wy;
    if (worldAt(mouseX_, mouseY_, wx, wy))
        s += "   GAME " + std::to_string(wx) + "," + std::to_string(wy) + "   TILE " + std::to_string(wx / T) + "," + std::to_string(wy / T);
    s += "   Main   CAM " + std::to_string(static_cast<int>(camX_)) + "," + std::to_string(static_cast<int>(camY_));
    if (dirty_) s += "   *";
    skin_.text(r_, s, 3, y + 1, UiColor::Text, BitmapFont::Align::Left, false);
}

void Editor::drawOverlays() {
    const int cx = static_cast<int>(camX_), cy = static_cast<int>(camY_);
    const Level& lv = viewer_.level();
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    if (grid_) {
        SDL_SetRenderDrawColor(r_, 255, 255, 255, 36);
        for (int x = -(cx % T); x < WW; x += T) SDL_RenderDrawLine(r_, x, 0, x, WH);
        for (int y = -(cy % T); y < WH; y += T) SDL_RenderDrawLine(r_, 0, y, WW, y);
        SDL_SetRenderDrawColor(r_, 255, 255, 255, 110);  // page borders (16 tiles), like the original's page system
        for (int x = -(cx % (T * Level::kPageTiles)); x < WW; x += T * Level::kPageTiles) SDL_RenderDrawLine(r_, x, 0, x, WH);
        for (int y = -(cy % (T * Level::kPageTiles)); y < WH; y += T * Level::kPageTiles) SDL_RenderDrawLine(r_, 0, y, WW, y);
    }
    const json& raw = viewer_.levelData();
    // Items in their cells (inside a block they are hidden in play, so the editor shows a small icon on the block).
    if (!hideItems_)
        if (auto it = raw.find("Item"); it != raw.end() && it->is_array())
            for (const json& o : *it) {
                const int idx = o.value("Index", -1);
                if (idx < 0) continue;
                const int x = (idx % lv.widthTiles) * T - cx, y = (idx / lv.widthTiles) * T - cy;
                if (x < -T || x > WW || y < -T || y > WH) continue;
                const PaletteEntry* e = paletteEntry(o.value("Type", 0));
                const bool inBlock = lv.tileAt(idx % lv.widthTiles, idx / lv.widthTiles) != 0;
                if (!e || !drawIcon(e->icon, x + (inBlock ? 4 : 0), y + (inBlock ? 4 : 0), inBlock ? 8 : 16, inBlock ? 230 : 255))
                    outline(r_, {x + 4, y + 4, 8, 8}, 255, 200, 0);
            }
    // Map objects the game draws from other data: start point (palette icon), pipe exits (index).
    if (!hideObjects_)
        if (auto it = raw.find("MapObject"); it != raw.end() && it->is_array())
            for (const json& o : *it) {
                const int type = o.value("Type", 0), x = o.value("X", 0) * T - cx, y = o.value("Y", 0) * T - cy;
                if (type == 1003) drawIcon(16, x, y);
                else if (type == 1006) {
                    outline(r_, {x, y, T, T}, 0x40, 0xC0, 0xFF);
                    skin_.text(r_, std::to_string(o.value("ExitIndex", 0)), x + 8, y + 4, UiColor::Text, BitmapFont::Align::Center);
                }
            }
    // Test start (PlayBot)
    if (auto d = raw.find("Design"); d != raw.end() && d->is_object())
        if (auto p = d->find("PlayBot"); p != d->end() && p->is_object()) {
            const int x = static_cast<int>(p->value("X", 0.0)) - cx, y = static_cast<int>(p->value("Y", 0.0)) - cy;
            outline(r_, {x - 6, y - 16, 12, 16}, 0xFF, 0xD8, 0x00, 200);
            skin_.text(r_, "T", x, y - 13, 0xFFFFD800, BitmapFont::Align::Center);
        }
    if (selected_.valid())
        if (json* o = objectJson(selected_)) {
            const bool tiles = usesTiles(selected_.group);
            const int x = tiles ? o->value("X", 0) * T - cx : static_cast<int>(o->value("X", 0.0)) - T / 2 - cx;
            const int y = tiles ? o->value("Y", 0) * T - cy : static_cast<int>(o->value("Y", 0.0)) - T - cy;
            const bool blink = (ticks_ / 15) % 2 == 0;
            outline(r_, {x - 1, y - 1, T + 2, T + 2}, 0xFF, blink ? 0xFF : 0xD8, blink ? 0xFF : 0x00);
        }
    if (region_.valid()) {
        SDL_Rect rc{region_.x0 * T - cx, region_.y0 * T - cy, (region_.x1 - region_.x0 + 1) * T, (region_.y1 - region_.y0 + 1) * T};
        fillRect(r_, rc, 0x40, 0x80, 0xFF, 0x40);
        outline(r_, rc, 0x80, 0xC0, 0xFF);
    }
    int wx, wy;
    if (mode_ == Mode::Edit && worldAt(mouseX_, mouseY_, wx, wy)) {
        const int x = wx / T * T - cx, y = wy / T * T - cy;
        if (tool_ == Tool::Draw || tool_ == Tool::Fill) {
            if (groupOfType(current_.type) == ObjectGroup::Tile) viewer_.drawTile(static_cast<uint16_t>(current_.type), x, y);
            else drawIcon(current_.icon, x, y, 16, 180);
            outline(r_, {x, y, T, T}, 255, 255, 255, 200);
        } else if (tool_ == Tool::Erase) {
            outline(r_, {x, y, T, T}, 255, 60, 60);
        } else {
            outline(r_, {x, y, T, T}, 255, 255, 255, 140);
        }
    }
}

void Editor::drawPanel(const char* title, const std::vector<Field>& fields, const json& data, int focus, UiRect rc) {
    drawWindow(r_, skin_, rc, title);
    const int top = rc.y + 16;
    for (size_t i = 0; i < fields.size(); ++i) {
        const int y = top + static_cast<int>(i) * kRow;
        if (y + kRow > rc.y + rc.h) break;
        const bool f = static_cast<int>(i) == focus;
        if (f) fillRect(r_, {rc.x + 3, y - 1, rc.w - 6, kRow}, 0x50, 0x50, 0x70, 0xC0);
        skin_.text(r_, fields[i].label, rc.x + 6, y, f ? UiColor::TextFocus : UiColor::Text, BitmapFont::Align::Left, false);
        std::string v = fieldValue(fields[i], data);
        if (v.size() > 18) v = v.substr(0, 17) + "~";
        if (fields[i].kind != Field::Text) v = "< " + v + " >";
        skin_.text(r_, v, rc.x + rc.w - 6, y, UiColor::Text, BitmapFont::Align::Right, false);
    }
}

void Editor::renderWorld(double alpha) {
    viewer_.render(mode_ == Mode::Playtest ? alpha : 1.0);
    if (mode_ != Mode::Playtest) drawOverlays();
}

void Editor::renderUi() {
    if (mode_ == Mode::Playtest) {
        viewer_.renderHud();
        const std::string back = PadPrompts::active ? std::string(padButtonLabel(PadButton::Start, PadPrompts::style)) + ": back to editor"
                                                    : "F5 / Esc: back to editor";
        skin_.text(r_, back, uiW() - 4, uiH() - 12, UiColor::Text, BitmapFont::Align::Right);
        return;
    }
    if (ribbon_) drawRibbon();
    else hoverName_.clear();
    if (selected_.valid() && mode_ == Mode::Edit)
        if (json* o = objectJson(selected_)) {
            const PaletteEntry* e = paletteEntry(o->value("Type", 0));
            const std::string title = e ? e->name : std::to_string(o->value("Type", 0));
            drawPanel(title.c_str(), objectFields(*o), *o, panelFocus_, propertyRect());
        }
    drawStatus();

    // Pop-ups: a dim over the whole canvas, then the 416x240 menu area.
    const ScreenLayout& s = screenLayout();
    const SDL_Rect area{s.menuX, s.menuY, W, H};
    if (mode_ != Mode::Edit) {
        skin_.dim(r_, uiW(), uiH());
        SDL_RenderSetViewport(r_, &area);
    }
    switch (mode_) {
        case Mode::Menu: {
            const UiRect b = menu_.bounds();
            drawWindow(r_, skin_, {b.x - 16, b.y - 22, b.w + 32, b.h + 32}, "Editor");
            menu_.draw(r_, skin_);
            break;
        }
        case Mode::Settings:
            drawPanel("Stage settings", settingsFields(), viewer_.levelData(), settingsFocus_, settingsRect());
            break;
        case Mode::Open:
            openList_.draw(r_, skin_);
            break;
        case Mode::Prompt: {
            const UiRect rc{60, 88, W - 120, 52};
            drawWindow(r_, skin_, rc, promptLabel_);
            const std::string shown = promptText_ + ((ticks_ / 20) % 2 ? "_" : " ");
            skin_.text(r_, shown, rc.x + 10, rc.y + 22);
            skin_.text(r_, PadPrompts::active ? std::string(padButtonLabel(PadButton::A, PadPrompts::style)) + " = OK   " +
                               padButtonLabel(PadButton::B, PadPrompts::style) + " = cancel"
                                              : std::string("Enter = OK   Esc = cancel"), rc.x + rc.w / 2, rc.y + 38, UiColor::TextDisabled, BitmapFont::Align::Center, false);
            break;
        }
        default: break;
    }
    SDL_RenderSetViewport(r_, nullptr);
    if (toastTicks_ > 0) skin_.text(r_, toast_, uiW() / 2, canvasTop() + 4, UiColor::Text, BitmapFont::Align::Center);
}

}  // namespace mvr
