// The editor's menus, commands and preferences shared by the D7 shell (EditorShell.cpp: title bar, docking panels,
// hotbar, inventory) and the classic ribbon (Editor.cpp, View > Classic layout): menu items, commandOn() /
// modernCommand(), armEntry(), favourites, palette icons, the F1 key sheet and editor_ui.json.
#include "engine/core/Prof.h"
#include "engine/platform/GamePad.h"
#include "game/editor/BotSwitch.h"
#include <SDL.h>
#include "engine/platform/Vfs.h"
#include "engine/ui/TrueTypeFont.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include "engine/platform/Screen.h"
#include "engine/ui/Kit.h"
#include "engine/ui/Lang.h"
#include "game/editor/Editor.h"
#include "game/editor/EditorLook.h"
#include "game/objects/Platforms.h"
#include "game/physics/TileCollision.h"
#include "game/player/Costume.h"

namespace mvr {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {
constexpr int T = 16;
constexpr int kRow = 11;      // property rows (same as the classic panel: handlePanelEvent)
constexpr int kCell = 18;     // icon grid pitch (16 px icons)
constexpr int kListRow = 10;  // Layers object list row
int uiW() { return screenLayout().uiW; }
int uiH() { return screenLayout().uiH; }

// Colours: Anthony's SMW Studio palette (app/src/App.css): deep navy panels, Mario red accent, coin gold readouts.
// Colours: the editor theme's tokens (game/editor/EditorLook.h).
const EditorLook& L() { return edlook::cur(); }
void fill(SDL_Renderer* r, UiRect rc, uint32_t rgb, uint8_t a = 0xFF) { edlook::fill(r, rc, rgb, a); }
void frame(SDL_Renderer* r, UiRect rc, uint32_t rgb) { edlook::frame(r, rc, rgb); }
void line(SDL_Renderer* r, int x0, int y0, int x1, int y1) { SDL_RenderDrawLine(r, x0, y0, x1, y1); }
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

const char* const kMenus[] = {"File", "Edit", "View", "Stage", "Play", "Window"};
static_assert(sizeof(kMenus) / sizeof(kMenus[0]) == Editor::kTitleMenus);
struct DockItem { const char* id; const char* label; const char* key; };
const std::vector<DockItem> kMenuItems[] = {
    {{"new", "New", "Ctrl+N"}, {"open", "Open...", "Ctrl+O"}, {"save", "Save", "Ctrl+S"},
     {"saveas", "Save as...", "Ctrl+Shift+S"}, {"savepack", "Save to stage pack...", ""}, {"import", "Import level...", ""}, {"export", "Export level...", ""}, {"exportclassic", "Export for classic (2.1)...", ""}, {"exportoldmap", "Export for older versions (.map)...", ""},
     {"copycode", "Copy level code", ""}, {"uploadcode", "Upload level online", ""}, {"entercode", "Enter level code (clipboard)", ""},
     // Editor UX piece 1: the menus are the complete list, each command in one menu (the Home / General / View tabs keep
     // the everyday buttons, each in one tab)
     {"manage", "Pixel art and enemy templates...", ""}, {"customblocks", "Custom blocks...", ""},
     {"themesettings", "Theme settings...", ""},
     {"prefs", "Preferences...", ""}, {"about", "About", ""}, {"exit", "Exit editor", ""}},  // #84: Esc clears the selection / opens the menu, it never exits
    {{"undo", "Undo", "Ctrl+Z"}, {"redo", "Redo", "Ctrl+Y"}, {"cut", "Cut", "Ctrl+X"}, {"copy", "Copy", "Ctrl+C"},
     {"paste", "Paste", "Ctrl+V"}, {"duplicate", "Duplicate", "Ctrl+D"}, {"delete", "Delete", "Del"}, {"objects", "Find object...", "Ctrl+F"},
     {"textedit", "Edit text", "F2"}},
    {{"grid", "Grid", "G"}, {"zoomin", "Zoom in", "="}, {"zoomout", "Zoom out", "-"}, {"zoom100", "Zoom 100%", "Ctrl+0"},
     {"boundary", "Boundary", ""}, {"trail", "Test trail", ""}, {"inputs", "Test inputs", ""},
     {"hidetiles", "Hide tiles", ""}, {"hideitems", "Hide items", ""}, {"hideobj", "Hide objects", ""},
     {"hidesemi", "Hide platforms", ""}, {"hidepixel", "Hide pixel art", ""}, {"hidewater", "Hide rivers", ""},
     {"keys", "Keyboard shortcuts", "F1"}},  // Preferences: File only
    {{"stage0", "Main stage", "`"}, {"stage1", "Sub-stage 1", "1"}, {"stage2", "Sub-stage 2", "2"},
     {"stage3", "Sub-stage 3", "3"}, {"stage4", "Sub-stage 4", "4"}, {"pagew+", "Wider (+1 page)", ""}, {"pagew-", "Narrower", ""},
     {"pageh+", "Taller (+1 page)", ""}, {"pageh-", "Shorter", ""}, {"settings", "Stage settings...", ""}, {"toolsmenu", "Stage tools...", ""},  // Replay: Play only
     {"theme", "Style and theme...", "Ctrl+T"}, {"locktiles", "Lock tiles", ""}, {"lockitems", "Lock items", ""},
     {"lockobj", "Lock objects", ""}, {"locksemi", "Lock platforms", ""}, {"lockpixel", "Lock pixel art", ""},
     {"lockwater", "Lock rivers", ""}},
    {{"test", "Play test", "F5"}, {"fromcursor", "Play from cursor", "Ctrl+Enter"}, {"teststart", "Play from start point", "F6"}, {"ingame", "Play in game", ""},
     {"replay", "Replay last test", ""}, {"playbot", "Set test start point", ""}, {"botcheck", "Can this be beaten? (bot)", ""}, {"botwatch", "Watch bot play", ""},
     {"botsettings", "Bot settings...", ""}},
    {{"resetlayout", "Reset layout", ""}, {"hotbar", "Mario Maker toolbar", ""},
     {"inventory", "Inventory", "Ctrl+K"},
     {"win:Palette", "Palette", ""}, {"win:Properties", "Properties", ""}, {"win:Layers", "Layers", ""},
     {"win:Objects", "Objects list", ""}, {"win:Minimap", "Minimap", ""}, {"win:History", "History", ""}},
    // kPrefsMenu: File > Preferences (Beta 6, Anthony: "where is settings of the editor? Why isn't it in File >
    // Preferences?"). The editor's own settings in one short list, the size first; it drops down under File. The View
    // menu kept only what changes the view (it was 29 rows: "the view thing is horrible, it's this massive long thing").
    {{"uiminus", "Editor size: smaller (-5%)", ""}, {"uiplus", "Editor size: bigger (+5%)", ""}, {"uidefault", "Editor size: default (100%)", ""},
     {"uismall", "Editor size: Small (85%)", ""}, {"uimed", "Editor size: Medium (100%)", ""}, {"uilarge", "Editor size: Large (120%)", ""},
     {"smoothfont", "Smooth UI font", ""}, {"recent", "Recent row", ""}, {"unfinished", "Show unfinished objects", ""},
     {"unavailable", "Show objects with no art in this style", ""}, 
     {"lookmenu", "Colour theme...", ""}},
    // kLookMenu: Preferences > Colour theme (app-wide, Options > UI theme too).
    {{"look0", "Dark", ""}, {"look1", "Light", ""}, {"look2", "Original editor", ""}, {"look3", "High Contrast", ""},
     {"look4", "Retro Orange", ""}, {"look5", "Midnight Blue", ""}, {"look6", "Navy", ""}, {"look7", "Red", ""},
     {"look8", "Green", ""}, {"look9", "Purple", ""}},
    // kToolsMenu: Stage > Stage tools, the batch tools of the original's right-click menu (StageTools.cpp).
    {{"tool:check", "Check level", ""}, {"tool:replace", "Find & Replace...", "Ctrl+H"}, {"tool:page", "Insert empty page here", ""}, {"tool:lift", "Add balanced lift", ""},
     {"tool:plants", "Piranha Plants on all pipes", ""}, {"tool:flowers", "Mushrooms to Mushroom/Flower", ""},
     {"tool:bonus", "Build bonus room", ""}, {"tool:copy", "Copy to a new sub-stage", ""}, {"tool:ground", "Remove all ground", ""},
     {"tool:clear", "Clear this stage", ""}, {"tool:delete", "Delete this sub-stage...", ""},
     {"tool:start", "New levels start like this one", ""}, {"tool:nostart", "New levels: normal start", ""}},
};
}  // namespace

// ---------------------------------------------------------------- settings

void Editor::loadUiPrefs() {
    // Every key is read on its own: one key of the wrong type (an old or hand-edited file) never skips the others.
    if (!dock_) { dock_ = std::make_unique<dock::Layout>(); dock_->pro(screenLayout().uiW > 0 ? screenLayout().uiW : 640); }
    tab_ = 3;  // the first palette category
    json j;
    {   // an editor file from an earlier version: the player is updating
        std::error_code ec;
        news_.load(fs::path(saveDir_) / ".new_things.json", fs::exists(fs::path(saveDir_) / "editor_ui.json", ec));
        meetObjects();
    }
    try {
        std::ifstream in(fs::path(saveDir_) / "editor_ui.json");
        if (!in) return;
        j = json::parse(in);
    } catch (const std::exception&) {
        return;
    }
    if (!j.is_object()) return;
    auto get = [&](const char* key, auto def) {
        try { return j.value(key, def); } catch (const std::exception&) { return def; }
    };
    const int version = get("Version", 1);
    // Migrate the previous pixel-layout preference to the original-style ribbon.
    originalEditor_ = get("OriginalEditor", get("Classic", false));
    // The size is a percentage now (Beta 6.5 #1, GameConfig "EditorScalePercent" in the app; "ScalePercent" here only
    // without the app's hooks). The old Small / Medium / Large "Scale" (v6 and older) becomes its preset once (85 / 100 /
    // 120%, review of Beta 6.5 #1): legacyEditorPercent() hands it to the app, which saves it as EditorScalePercent
    // only when the config has none yet.
    if (version >= 7) {
        editorPct_ = std::clamp(get("ScalePercent", ScreenLayout::kEditorPercentDefault),
                                ScreenLayout::kEditorPercentMin, ScreenLayout::kEditorPercentMax);
    } else {
        const int oldScale = get("Scale", 0);
        if (oldScale >= 1 && oldScale <= 3) {
            legacyPct_ = oldScale == 1 ? kSizeSmall : oldScale == 3 ? kSizeLarge : kSizeMedium;
            editorPct_ = legacyPct_;
        }
    }
    try { if (j.contains("Favourites")) favs_ = j["Favourites"].get<std::vector<int>>(); } catch (const std::exception&) {}
    try { if (j.contains("Recent")) recent_ = j["Recent"].get<std::vector<int>>(); } catch (const std::exception&) {}
    showRecent_ = get("ShowRecent", false);
    showUnfinished_ = get("ShowUnfinished", false);
    // View > Theme: the UI theme is app-wide now (Options > UI theme, config.json UiTheme); the editor file no longer
    // overrides it when the editor opens. Picking one here still applies everywhere (AppFrame saves it).
    // One-time move (review): a theme picked before the app-wide setting existed is applied once, then AppFrame saves it
    // as the UI theme; "ThemeMoved" stops it from overriding a later Options choice.
    if (!get("ThemeMoved", false) && get("Theme", 0) != 0) edlook::set(get("Theme", 0));
    smoothFont_ = get("SmoothFont", true);
    try {
        if (j.contains("SceneLayers") && j["SceneLayers"].is_array())
            for (size_t i = 0; i < 9 && i < j["SceneLayers"].size(); ++i)
                if (j["SceneLayers"][i].is_boolean())
                    viewer_.setSceneLayerVisible(static_cast<LevelViewer::SceneLayer>(i), j["SceneLayers"][i].get<bool>());
    } catch (const std::exception&) {}
    recentNext_ = get("RecentNext", 0);
    savedZoom_ = std::clamp(get("Zoom", 0), 0, 200);
    showUnavailable_ = get("ShowUnavailable", false);
    showBoundary_ = get("ShowBoundary", true);
    showTrail_ = get("ShowTrail", true);
    themeList_ = get("ThemeList", false);
    viewer_.setNewLevelStart(get("NewLevel", json::object()));
    try {  // the level bot's viewing choices (the rest of its settings are saved with each level, Design.Bot)
        if (j.contains("Bot") && j["Bot"].is_object()) {
            const float sp = j["Bot"].value("Speed", 1.0f);
            for (float k : kBotSpeeds) if (k == sp) botSet_.speed = sp;
            botSet_.showPath = j["Bot"].value("ShowPath", true);
            botSet_.ghost = j["Bot"].value("Ghost", true);
        }
    } catch (const std::exception&) {}
    if (version >= 4) {  // the D7 layout (v3 was a first try with other panels)
        shellPreset_ = std::clamp(get("Preset", 0), 0, 1);
        try { if (j.contains("Dock")) dock_->load(j["Dock"]); } catch (const std::exception&) {}
        hotbarOn_ = get("HotbarOn", false);
        try { if (j.contains("Hotbar")) hotbar_.load(j["Hotbar"]); } catch (const std::exception&) {}
        if (!classic_) tab_ = std::clamp(get("RibbonTab", 3), 0, static_cast<int>(paletteTabs().size()) + 2);
    }
    if (classic_) tab_ = 2;
}

void Editor::meetObjects() {
    std::vector<std::string> types;
    for (const PaletteTab& tab : paletteTabs())
        for (const PalettePanel& p : tab.panels)
            for (const PaletteButton& b : p.buttons)
                for (const PaletteEntry& v : b.variants)
                    if (!*v.tpl && v.type < 60000) types.push_back(std::to_string(v.type));
    news_.meet("o", types);
}

void Editor::newTag(const std::string& key, kit::FRect rc, bool pointed) {
    if (key.empty() || !news_.isNew(key)) return;
    if (pointed) { news_.seen(key); return; }
    const float w = kit::textW("NEW", 11.0f / 3, kit::Weight::Heavy) + 3;
    kit::badge(r_, {rc.x - 1, rc.y - 1, w, 6}, "NEW", kit::look().warn, kit::argb(0x1A1A1A));
}

void Editor::saveUiPrefs() const {
    try {
        fs::create_directories(saveDir_);
        json layers=json::array(); for (int i=0;i<9;++i) layers.push_back(viewer_.sceneLayerVisible(static_cast<LevelViewer::SceneLayer>(i)));
        std::ofstream(fs::path(saveDir_) / "editor_ui.json")
            << json{{"Version", 7}, {"SceneLayers", layers}, {"Classic", false}, {"OriginalEditor", originalEditor_}, {"ScalePercent", editorPct_}, {"Collapsed", dockShut_}, {"ThemesCollapsed", bottomShut_}, {"Favourites", favs_}, {"Recent", recent_},
                  {"ShowRecent", showRecent_}, {"ShowUnfinished", showUnfinished_}, {"Theme", edlook::baseIndex()}, {"ThemeMoved", true}, {"SmoothFont", smoothFont_}, {"RecentNext", recentNext_}, {"Zoom", savedZoom_},
                  {"ShowUnavailable", showUnavailable_}, {"ShowBoundary", showBoundary_}, {"ShowTrail", showTrail_}, {"ThemeList", themeList_},
                  {"Bot", {{"Speed", botSet_.speed}, {"ShowPath", botSet_.showPath}, {"Ghost", botSet_.ghost}}},
                  {"NewLevel", viewer_.newLevelStart()},
                  {"Preset", shellPreset_}, {"HotbarOn", hotbarOn_}, {"Hotbar", hotbar_.save()}, {"RibbonTab", tab_},
                  {"Dock", !focusSaved_.is_null() ? focusSaved_ : dock_ ? dock_->save() : json()}}.dump(1);
    } catch (const std::exception&) {
    }
}

void Editor::setOriginalEditor(bool on) {
    originalEditor_ = on;
    // A previous release stored Original as global theme 2. Its menu fallback was Dark.
    if (!on && edlook::baseIndex() == edlook::Classic) edlook::set(edlook::Dark);
    edlook::showOriginal(on);
    menuOpen_ = -1;
    saveUiPrefs();
}

void Editor::setClassicLayout(bool on) {
    if (classic_ == on) return;
    classic_ = on;
    ribbon_ = true;
    ribbonDrop_ = -1;
    stripScroll_ = 0;
    tab_ = on ? 2 : 3;
    menuOpen_ = -1;
    if (searching_) SDL_StopTextInput();
    searching_ = false;
    saveUiPrefs();
    applySavedUiSize();
    toast(on ? "Classic layout. Use Modern at the bottom right to return." : "Modern layout. Use Classic on the top bar to return.");
}

void Editor::setEditorPercent(int pct) {
    const int step = ScreenLayout::kEditorPercentStep;
    pct = std::clamp((pct + step / 2) / step * step, ScreenLayout::kEditorPercentMin, ScreenLayout::kEditorPercentMax);
    if (setEditorPct_) setEditorPct_(pct);
    editorPct_ = pct;
    saveUiPrefs();
    applySavedUiSize();
}

void Editor::syncLayout() {
    ScreenLayout& s = screenLayout();
    if (s.editorUi == layoutScale() && s.editorPercent == editorPercent() &&
        s.editorFitMenu == (layoutScale() > 0 && fitMenuMode()))
        return;  // already laid out at the saved size (Options > Editor size may have changed it while the editor was shut)
    applySavedUiSize();
}

// THE one place the editor's size is written (#83 / #46, Anthony: it kept falling back to Large). The size is the saved percentage
// (editorPercent() -> ScreenLayout::finishUi: 2.25 px per unit at 1080p and 100%); every entry path (open, setZoom, the classic toggle, the size
// buttons, each tick) comes through here, so the game's own UI percent can never be what the editor lays out with.
void Editor::applySavedUiSize() {
    ScreenLayout& s = screenLayout();
    s.editorUi = layoutScale();
    s.editorPercent = editorPercent();
    s.editorFitMenu = s.editorUi > 0 && fitMenuMode();
    s.update(s.outW, s.outH);
}

// ---------------------------------------------------------------- commands

bool Editor::commandOn(const std::string& id) const {
    if (id.rfind("layer:",0) == 0) {
        const int i = std::stoi(id.substr(6));
        return i >= 0 && i < 9 && viewer_.sceneLayerVisible(static_cast<LevelViewer::SceneLayer>(i));
    }
    return (id == "select" && tool_ == Tool::Select) || (id == "draw" && tool_ == Tool::Draw) ||
           (id == "erase" && tool_ == Tool::Erase) || (id == "fill" && tool_ == Tool::Fill) ||
           (id == "playbot" && tool_ == Tool::PlayBot) || (id == "pick" && tool_ == Tool::Pick) ||
           (id == "pan" && tool_ == Tool::Pan) || (id == "locktiles" && lockTiles_) || (id == "lockitems" && lockItems_) ||
           (id == "lockobj" && lockObjects_) || (id == "locksemi" && lockSemi_) || (id == "lockpixel" && lockPixel_) ||
           (id == "lockwater" && lockWater_) || (id == "hidetiles" && hideTiles_) || (id == "hideitems" && hideItems_) ||
           (id == "hideobj" && hideObjects_) || (id == "hidesemi" && (hideKinds_ & LevelViewer::HidePlatforms)) ||
           (id == "hidepixel" && (hideKinds_ & LevelViewer::HidePixelArt)) || (id == "hidewater" && (hideKinds_ & LevelViewer::HideRivers)) || (id == "grid" && grid_) || (id == "inputs" && showInputs_) ||
           (id == "trail" && showTrail_) || (id == "boundary" && showBoundary_) ||
           (id == "uismall" && uiScale() == 1) || (id == "uimed" && uiScale() == 2) || (id == "uilarge" && uiScale() == 3) ||
           (id == "uidefault" && editorPercent() == ScreenLayout::kEditorPercentDefault) ||
           (id == "recent" && showRecent_) || (id == "unavailable" && showUnavailable_) || (id == "unfinished" && showUnfinished_) || (id == "smoothfont" && smoothFont_) || (id == "classic" && edlook::index() == edlook::Classic) ||
           (id.size() == 5 && id.rfind("look", 0) == 0 && id[4] - '0' == edlook::index()) ||
           (id.rfind("stage", 0) == 0 && id.size() == 6 && id[5] - '0' == viewer_.stage());
}

void Editor::modernCommand(const std::string& id) {
    if (id.rfind("layer:",0) == 0) {
        const int i = std::stoi(id.substr(6));
        if (i >= 0 && i < 9) { const auto l = static_cast<LevelViewer::SceneLayer>(i); viewer_.setSceneLayerVisible(l,!viewer_.sceneLayerVisible(l)); saveUiPrefs(); }
    }
    else if (id == "about") toast("Multiverse Revival editor - based on neoarc's SFMB MapEditor v8.3 (Demo 2.1)");  // File > About
    else if (id == "layersreset") { for (int i=0;i<9;++i) viewer_.setSceneLayerVisible(static_cast<LevelViewer::SceneLayer>(i),true); saveUiPrefs(); }
    else if (id == "cut") { pushUndo(); copySelection(true); }
    else if (id == "copy") copySelection(false);
    else if (id == "paste") pasteHere();
    else if (id == "delete") deleteSelection();
    else if (id == "textedit") liveTextEdit();
    else if (id == "zoom100") setZoom(100);
    else if (id == "uismall") setUiScale(1);
    else if (id == "uimed") setUiScale(2);
    else if (id == "uilarge") setUiScale(3);
    else if (id == "uiminus" || id == "uiplus" || id == "uidefault") {  // View > Editor size (Beta 6.5 #1)
        const int step = ScreenLayout::kEditorPercentStep;
        setEditorPercent(id == "uidefault" ? ScreenLayout::kEditorPercentDefault : editorPercent() + (id == "uiplus" ? step : -step));
        toast("Editor size " + std::to_string(editorPercent()) + "%");
    }
    else if (id == "prefs" && !classic_) menuOpen_ = kPrefsMenu;  // File / View > Preferences: drops down under that title (menuFrom_)
    else if (id == "lookmenu" && !classic_) menuOpen_ = kLookMenu;
    else if (id == "toolsmenu" && !classic_) menuOpen_ = kToolsMenu;
    else if (id.rfind("tool:", 0) == 0) stageTool(id);
    else if (id == "duplicate") duplicateSelection();
    else if (id == "fromcursor") playFromCursor();
    else if (id == "teststart") togglePlaytest(true);
    else if (id == "recent") { showRecent_ = !showRecent_; saveUiPrefs(); }
    else if (id.size() == 5 && id.rfind("look", 0) == 0) {  // View > Theme: applied at once, saved
        const int theme = id[4] - '0';
        if (theme != edlook::Classic) edlook::set(theme);
        setOriginalEditor(theme == edlook::Classic);
        toast(std::string("Editor theme: ") + edlook::cur().name);
    } else if (id == "unfinished") {
        showUnfinished_ = !showUnfinished_;
        saveUiPrefs();
        toast(showUnfinished_ ? "Unfinished objects can be placed (testing)" : "Unfinished objects are greyed out");
    }
    else if (id == "smoothfont") {
        smoothFont_ = !smoothFont_;
        saveUiPrefs();
        toast(smoothFont_ ? "Smooth UI font" : "Pixel UI font");
    }
    else if (id == "classic") setOriginalEditor(edlook::index() != edlook::Classic);
    else if (id == "keys") keysOpen_ = true;
    else if (id == "draw") tool_ = Tool::Draw;
    else if (id == "pick") tool_ = Tool::Pick;
    else if (id == "pan") tool_ = Tool::Pan;
    else command(id);
}

// Ctrl+V: at the mouse when it is over the level, else near the top-left of the view.
void Editor::pasteHere() {
    int wx, wy;
    if (worldAt(mouseX_, mouseY_, wx, wy)) { paste(wx / T, wy / T); return; }
    const ScreenLayout& s = screenLayout();  // first world column / row inside the bars
    const int left = std::max(0, static_cast<int>((canvasLeft() * s.uiScale - s.worldX) / s.worldPx));
    const int top = std::max(0, static_cast<int>((canvasTop() * s.uiScale - s.worldY) / s.worldPx));
    paste((static_cast<int>(camX_) + left) / T + 2, (static_cast<int>(camY_) + top) / T + 2);
}

void Editor::armEntry(const PaletteEntry& e, bool fromPalette) {
    if (!placeable(e.type)) {
        toast(std::string(e.name) + ": not in the game yet (File > Preferences > Show unfinished objects)");
        return;
    }
    const PaletteEntry before = current_;
    current_ = e;
    tool_ = Tool::Draw;
    if (std::find(recent_.begin(), recent_.end(), e.type) == recent_.end()) {  // fixed slots: never reorders
        constexpr size_t kSlots = 9;
        if (recent_.size() < kSlots) recent_.push_back(e.type);
        else recent_[static_cast<size_t>(recentNext_++ % static_cast<int>(kSlots))] = e.type;
        recentNext_ %= static_cast<int>(kSlots);
        saveUiPrefs();
    }
    if (fromPalette && costume::isCostumeItem(current_.type)) {  // the armed Mystery shroom clicked again picks a costume
        if (costume::isCostumeItem(before.type)) { current_ = before; openCostumePicker(-1); }
        else toast("Mystery shroom: click again or C to pick a costume");
    }
}

// A palette button in the grid: right-click steps to its next type (the original's drop-down), like the ribbon.
void Editor::pickVariant(const DockHit& b, int mouseButton) {
    const auto variants = shownVariants(b.tab, b.panel, b.button);
    if (variants.empty()) return;
    int& v = variant_[b.tab * 10000 + b.panel * 100 + b.button];
    if (mouseButton == SDL_BUTTON_RIGHT && variants.size() > 1) v = (v + 1) % static_cast<int>(variants.size());
    else if (mouseButton == SDL_BUTTON_RIGHT && editCustomTile(variants[0])) return;  // right-click: Edit custom enemy
    armEntry(variants[static_cast<size_t>(std::clamp(v, 0, static_cast<int>(variants.size()) - 1))], true);
}

void Editor::toggleFavourite(int type) {
    auto it = std::find(favs_.begin(), favs_.end(), type);
    const PaletteEntry* e = editorEntry(type);
    const std::string name = e ? e->name : std::to_string(type);
    if (it != favs_.end()) { favs_.erase(it); toast("Unpinned " + name); }
    else { favs_.push_back(type); toast("Pinned " + name + " to Favourites"); }
    saveUiPrefs();
}

// ---------------------------------------------------------------- layout

UiRect Editor::menuTitleRect(int menu) const {
    // Preferences and its Colour theme list have no title: they drop down under the menu they came from (File, View)
    if (menu >= kTitleMenus) menu = std::clamp(menuFrom_, 0, kTitleMenus - 1);
    int x = 22;  // after the brand
    for (int m = 0; m < menu; ++m) x += static_cast<int>(std::ceil(kit::textW(kMenus[m], 6.0f))) + 10;
    return {x, 2, static_cast<int>(std::ceil(kit::textW(kMenus[menu], 6.0f))) + 10, 16};
}

std::vector<Editor::MenuItem> Editor::menuItems(int menu) const {
    std::vector<MenuItem> out;
    for (const DockItem& i : kMenuItems[menu]) {
        if (!levelBotUiOn() && isLevelBotCommand(i.id)) continue;  // hidden unless Settings > Experimental: Level Bot (#85)
        out.push_back({i.id, lang::tr(i.label), i.key});  // UI language (Lang.h)
    }
    return out;
}

UiRect Editor::menuDropRect(int menu) const {
    int w = 70;
    int rows = 0;
    for (const DockItem& i : kMenuItems[menu]) {
        if (!levelBotUiOn() && isLevelBotCommand(i.id)) continue;
        ++rows;
        w = std::max(w, static_cast<int>(kit::textW(i.label, 6.0f) + kit::textW(i.key, 5.0f)) + 30);
    }
    const UiRect t = menuTitleRect(menu);
    return {std::min(t.x, std::max(0, screenLayout().uiW - w - 2)), 20, w, rows * kRow + 4};
}

// Mario Maker's group names for the palette tabs (ours); the rest keep the original's names.
std::string Editor::tabLabel(const char* name) {
    const std::string n = name;
    if (n == "Blocks") return "Terrain";
    if (n == "Enemy") return "Enemies";
    return n;
}

std::string Editor::styleThemeText() const {
    const std::string style = viewer_.styleName().empty() ? std::string("SMB") : viewer_.styleName();
    return viewer_.themeName().empty() ? style : style + " / " + viewer_.themeName();
}

// Icons follow the level's style and theme: tiles are drawn from the level's own tile sheet (what gets placed), other
// types from the open style's DesignPalette (paletteSheet reloads on a style / theme change).
bool Editor::drawEntryIcon(const PaletteEntry& e, int x, int y) {
    const std::string tpl = e.tpl;  // a custom enemy tile shows its own picture
    if (tpl.rfind("lib:", 0) == 0 ? drawLibraryIcon(tpl.substr(4), {x, y, 16, 16}) : !tpl.empty() && viewer_.drawCustomIcon(tpl, {x, y, 16, 16}))
        return true;
    if (groupOfType(e.type) == ObjectGroup::Tile && e.type > 0 && viewer_.drawTile(static_cast<uint16_t>(e.type), x, y)) return true;
    const bool off = !placeable(e.type);
    if (!off && drawTrackIcon(e.type, static_cast<float>(x), static_cast<float>(y), 16.0f)) return true;
    if ((e.type == 6055 || e.type == 6058 || e.type == 6991 || e.type == 3991 || e.type == 2991) && !off) { LevelViewer::drawAreaIcon(r_, e.type, x, y); return true; }
    if (e.type == 6046 && !off) {
        // The old palette has no snow cell. Draw a flake in the 16px picker.
        fill(r_, {x + 1, y + 1, 14, 14}, 0x2878AA, 255);
        fill(r_, {x + 7, y + 2, 2, 12}, 0xFFFFFF, 255);
        for (int i = 0; i < 5; ++i) {
            fill(r_, {x + 3 + 2*i, y + 3 + 2*i, 2, 2}, 0xFFFFFF, 255);
            fill(r_, {x + 3 + 2*i, y + 11 - 2*i, 2, 2}, 0xFFFFFF, 255);
        }
        return true;
    }
    if (e.type == 1027 && !off) {  // Solid: where the style's palette cell is blank, the icon is the tile the game draws
        paletteSheet();
        if (e.icon >= 0 && static_cast<size_t>(e.icon) < paletteSlotEmpty_.size() && paletteSlotEmpty_[static_cast<size_t>(e.icon)]) {
            bool darker = false;
            const int art = viewer_.solidArtTile(242, true, darker);
            if (art >= 0 && viewer_.drawTile(static_cast<uint16_t>(art), x, y)) return true;
        }
    }
    // Island / Mushroom Island (Beta 6.5 row 154, Anthony: NSMBWii's Mushroom Island icon was the SNES mushroom while the
    // placed one is NSMBWii's): the icon is a 3 x 2 sample of the platform's own tiles from the level's sheet, the art that
    // gets placed (rule: platform art = icon). The DesignPalette cell stays the fallback.
    // Row 159: Lift / Sky Lift / Boss Bridge / River Bridge whose palette cell shows other art than the style draws
    // (paletteArtIcon_, set by paletteSheet): the icon is the drawn art, MapObject frames or (River Bridge) its tiles below.
    const bool artIcon = !off && (e.type == 6003 || e.type == 6010 || e.type == 6005 || e.type == 1016) &&
                         (paletteSheet(), paletteArtIcon_.count(e.type) > 0);
    if (artIcon && e.type != 1016 && viewer_.drawPlatformArtIcon(e.type, static_cast<float>(x), static_cast<float>(y), 16.0f)) return true;
    if ((e.type == 1019 || e.type == 1013 || (artIcon && e.type == 1016)) && !off) {
        const std::vector<PlatformCell> cells = viewer_.platformIconCells(e.type);
        if (!cells.empty()) {
            int x0 = cells[0].tx, x1 = x0, y0 = cells[0].ty, y1 = y0;
            for (const PlatformCell& c : cells) {
                x0 = std::min(x0, c.tx); x1 = std::max(x1, c.tx);
                y0 = std::min(y0, c.ty); y1 = std::max(y1, c.ty);
            }
            const int w = (x1 - x0 + 1) * 16, h = (y1 - y0 + 1) * 16, side = std::max(w, h);
            float sx = 1, sy = 1;
            SDL_RenderGetScale(r_, &sx, &sy);
            const float k = 16.0f / static_cast<float>(side);
            SDL_RenderSetScale(r_, sx * k, sy * k);
            const int ox = static_cast<int>(std::lround(x / k)) + (side - w) / 2, oy = static_cast<int>(std::lround(y / k)) + (side - h) / 2;
            bool any = false;
            for (const PlatformCell& c : cells)
                if (c.tile > 0) any = viewer_.drawTile(static_cast<uint16_t>(c.tile), ox + (c.tx - x0) * 16, oy + (c.ty - y0) * 16) || any;
            SDL_RenderSetScale(r_, sx, sy);
            if (any) return true;
        }
    }
    SDL_Texture* frameTex = nullptr;
    SDL_Rect frameSrc{};
    bool drawn = false;
    if (e.type == kFallingLiftType && !off && drawFallingLiftIcon(static_cast<float>(x), static_cast<float>(y), 16.0f)) {
        drawn = true;  // the blue deck (#106)
    } else if ((e.type == 9500 || e.type == 9501) && !off && viewer_.typeIconFrame(e.type, frameTex, frameSrc)) {  // Pumpkin Head: its own sprite (cell 173 is the Buzzy shell)
        const SDL_Rect dst{x + (16 - frameSrc.w) / 2, y + (16 - frameSrc.h) / 2, frameSrc.w, frameSrc.h};
        drawTexture(r_, frameTex, &frameSrc, &dst);
        drawn = true;
    } else {
        drawn = drawIcon(e.icon, x, y, 16, off ? 90 : 255);
    }
    if (off) fill(r_, {x, y, 16, 16}, L().bg, 0x90);  // greyed: not in the game yet
    else if (e.type >= 1000 && objectStatus(e.type) == ObjectStatus::Partial) fill(r_, {x, y + 13, 3, 3}, L().marker);  // partly built
    else if (unfinished(e.type)) fill(r_, {x, y + 13, 3, 3}, L().danger);  // unfinished, placeable for testing
    return drawn;
}

std::string Editor::statusNote(int type) const {
    if (type < 1000) return "";
    switch (objectStatus(type)) {
        case ObjectStatus::Todo: return showUnfinished_ ? "  (unfinished: testing only)" : "  - Not in the game yet";
        case ObjectStatus::Partial: return "  (partly built)";
        default: return "";
    }
}

std::string Editor::iconSource(int type) const {
    const std::string style = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
    if (groupOfType(type) == ObjectGroup::Tile) return "tiles:" + style + "/" + viewer_.themeName();
    std::vector<std::string> dirs = viewer_.styleSpriteDirs();  // paletteSheet's search order
    for (const auto& d : viewer_.spriteDirs())
        if (std::find(dirs.begin(), dirs.end(), d) == dirs.end()) dirs.push_back(d);
    std::error_code ec;
    for (const std::string& name : {"DesignPalette" + viewer_.themeName(), std::string("DesignPalette")})
        for (const auto& d : dirs)
            if (vfs::exists(fs::path(d) / (name + ".png"))) return (fs::path(d) / (name + ".png")).string();
    return "";
}

// ---------------------------------------------------------------- drawing

void Editor::drawToolGlyph(int i, UiRect rc, bool on) {
    if (i < 0 || i >= static_cast<int>(toolIcons_.size())) return;
    if (modern()) {  // the kit look: the same Phosphor set as everything else (D7 C4c)
        static const kit::Icon kTool[] = {kit::Icon::Cursor, kit::Icon::Pencil, kit::Icon::Eraser,  kit::Icon::Bucket, kit::Icon::Eyedropper,
                                          kit::Icon::Hand,   kit::Icon::Runner, kit::Icon::ZoomIn, kit::Icon::ZoomOut, kit::Icon::Play};
        if (i < static_cast<int>(sizeof(kTool) / sizeof(kTool[0])))
            kit::icon(r_, kTool[i], rc.x + rc.w / 2.0f, rc.y + rc.h / 2.0f, std::min(rc.w, rc.h) * 0.9f,
                      on ? kit::look().accentText : kit::look().icon, on);
        return;
    }
    if (!toolIcons_[static_cast<size_t>(i)]) {
        // Original vector artwork, rasterized once at high resolution with coverage AA.
        // Tool art is independent of the nearest-neighbour game sprite renderer.
        using P = SDL_FPoint;
        std::vector<std::pair<P,P>> segments;
        std::vector<std::vector<P>> fills;
        bool circle = i == 7 || i == 8;
        auto path = [&](std::initializer_list<P> points, bool closed = false, bool filled = false) {
            std::vector<P> v(points);
            for (size_t n=1;n<v.size();++n) segments.push_back({v[n-1],v[n]});
            if (closed && v.size()>1) segments.push_back({v.back(),v.front()});
            if (filled) fills.push_back(std::move(v));
        };
        switch (i) {
            case 0: path({{5,3},{5,19},{9,15},{12,21},{15,19.5f},{12,14},{18,14}},true); break;
            case 1:
                path({{4,20},{5,15},{16,4},{20,8},{9,19}},true);
                path({{14,6},{18,10}}); path({{5,15},{9,19}}); break;
            case 2:
                path({{4,14},{13,5},{21,13},{14,20},{10,20}},true);
                path({{9,9},{17,17}}); path({{13,20},{21,20}}); break;
            case 3:
                path({{3,11},{11,3},{19,11},{11,19}},true);
                path({{7,7},{4,4},{4,2}}); path({{4,12},{18,12}});
                path({{21,13},{19,17},{19.4f,19},{21,20},{22.6f,19},{23,17}},true,true); break;
            case 4:
                path({{4,20},{5,16},{15,6},{18,9},{8,19}},true);
                path({{13,4},{20,11}}); path({{15,6},{18,3},{21,6},{18,9}},true); break;
            case 5:
                path({{8,12},{8,5},{10.5f,5},{10.5f,11},{10.5f,3},{13,3},{13,11},{13,4},{15.5f,4},{15.5f,12},{15.5f,6},{18,6},{18,15},{16,21},{9,21},{4,14},{4,12},{6,11},{8,14}},true); break;
            case 6:
                path({{5,21},{5,3}}); path({{5,4},{12,4},{15,6},{21,6},{21,15},{14,15},{11,13},{5,13}},true,true); break;
            case 7: case 8:
                path({{16,16},{21,21}}); path({{6,10},{14,10}});
                if(i==7) path({{10,6},{10,14}}); break;
            case 9: path({{7,4},{20,12},{7,20}},true,true); break;
        }
        auto distance = [](P p,P a,P b) {
            const float dx=b.x-a.x,dy=b.y-a.y;
            const float length=dx*dx+dy*dy;
            const float t=length>0?std::clamp(((p.x-a.x)*dx+(p.y-a.y)*dy)/length,0.0f,1.0f):0.0f;
            return std::hypot(p.x-a.x-t*dx,p.y-a.y-t*dy);
        };
        auto inside = [](P p,const std::vector<P>& poly) {
            bool yes=false;
            for(size_t a=0,b=poly.size()-1;a<poly.size();b=a++) {
                if((poly[a].y>p.y)!=(poly[b].y>p.y) && p.x<(poly[b].x-poly[a].x)*(p.y-poly[a].y)/(poly[b].y-poly[a].y)+poly[a].x) yes=!yes;
            }
            return yes;
        };
        constexpr int size=192;
        std::vector<Uint32> pixels(size*size,0x00FFFFFFu);
        for(int y=0;y<size;++y) for(int x=0;x<size;++x) {
            const P p{(x+0.5f)*24/size,(y+0.5f)*24/size};
            float d=100;
            for(const auto& [a,b]:segments) d=std::min(d,distance(p,a,b));
            if(circle) d=std::min(d,std::abs(std::hypot(p.x-10,p.y-10)-7));
            float coverage=std::clamp((0.85f-d)*size/24+0.5f,0.0f,1.0f);
            for(const auto& poly:fills) if(inside(p,poly)) coverage=1;
            const Uint32 rgb=i==6&&p.x>6?0x0057DE8Au:0x00FFFFFFu;
            pixels[static_cast<size_t>(y)*size+x]=(static_cast<Uint32>(coverage*255)<<24)|rgb;
        }
        SDL_Texture* icon=SDL_CreateTexture(r_,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,size,size);
        if(icon) {
            SDL_UpdateTexture(icon,nullptr,pixels.data(),size*4);
            SDL_SetTextureBlendMode(icon,SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(icon,SDL_ScaleModeLinear);
            toolIcons_[static_cast<size_t>(i)]=icon;
        }
    }
    if(SDL_Texture* icon=toolIcons_[static_cast<size_t>(i)]) {
        SDL_SetTextureAlphaMod(icon,on?255:225);
        const uint32_t tint = on ? L().accentText : L().text;
        SDL_SetTextureColorMod(icon, (tint >> 16) & 0xFF, (tint >> 8) & 0xFF, tint & 0xFF);
        const float size=static_cast<float>(std::min(rc.w,rc.h))-2;
        const SDL_FRect dst{rc.x+(rc.w-size)/2,rc.y+(rc.h-size)/2,size,size};
        SDL_RenderCopyF(r_,icon,nullptr,&dst);
    }
}

// F1 / ? cheat sheet (ours): every editor key, grouped, flowing into as many columns as the screen fits.
void Editor::drawKeySheet() {
    struct Key { std::string keys, what; };
    struct Group { std::string name; std::vector<Key> keys; };
    static const std::vector<Group> kKeyboard = {
        {"File", {{"Ctrl+N", "New"}, {"Ctrl+O", "Open"}, {"Ctrl+S", "Save"}, {"Ctrl+Shift+S", "Save as"}}},
        // #84: checked against the real handlers (Editor.cpp keyDown, EditorShell.cpp handleShellEvent); text only.
        {"Edit", {{"Ctrl+Z", "Undo"}, {"Ctrl+Y, Ctrl+Shift+Z", "Redo"}, {"Ctrl+X / C / V", "Cut / copy / paste"},
                  {"Ctrl+D", "Duplicate"}, {"Ctrl+A", "Select all"}, {"Del, Backspace", "Delete"}, {"F2", "Edit text"},
                  {"Ctrl+F", "Object list"}, {"Ctrl+K", "Inventory: every object"}, {"/", "Search the palette"},
                  {"Arrows (selection)", "Move it (Shift: 8 tiles)"}, {"Esc", "Clear selection / menu"}}},
        {"Tools", {{"S, V", "Select"}, {"D", "Draw"}, {"E", "Eraser"}, {"F", "Fill"}, {"I", "Pick (eyedropper)"},
                   {"H", "Hand"}, {"B", "Test start point"}, {"Middle click, Alt+click", "Pick"}, {"Click an object", "Its Properties"},
                   {"Double-click", "Quick edit"}, {"Right click", "Object menu / delete a tile"},
                   {"Right drag", "Erase"}, {"Shift+click (Select)", "Add to selection"}, {"Shift+drag", "Box select"},
                   {"Ctrl+drag", "Filled rectangle (Draw / Eraser)"}, {"Ctrl+Shift+drag", "Straight line (Draw / Eraser)"},
                   {"Alt+drag", "Move without snapping"}}},
        {"View", {{"Ctrl+= / =", "Zoom in"}, {"Ctrl+- / -", "Zoom out"}, {"Ctrl+0", "Zoom 100%"},
                  {"Ctrl+wheel", "Zoom"}, {"Space+drag", "Pan"}, {"Middle drag", "Pan"},
                  {"Arrows, wheel", "Scroll"}, {"Shift+wheel", "Scroll up / down"}, {"G, Ctrl+G", "Grid"},
                  {"Tab", "Hide / show the panels"}, {"PgUp / PgDn", "Palette category"}, {"T, Ctrl+T", "Theme picker"}}},
        {"Stage", {{"`, Alt+`", "Main stage"}, {"1 - 4, Alt+1 - 4", "Sub-stages"}, {"Ctrl+Tab", "Next stage"},
                   {"Ctrl+Shift+Tab", "Previous stage"}}},
        {"Objects", {{"W", "Winged"}, {"P", "Power-up"}, {"C", "Shroom costume"},
                     {"Ctrl+1 - 9", "Recent item"}, {"1 - 0 (hotbar on)", "Hotbar slot"}}},
        {"Play", {{"F5, Space", "Test (from the Test start if placed)"}, {"F6, Ctrl+F5", "Test from START"},
                  {"Ctrl+Enter", "Test from the cursor"}, {"F5, Esc", "Back to the editor"}}},
        {"Anywhere", {{"F11, Alt+Enter", "Full screen"}, {"F12", "Screenshot"}, {"Shift+F12", "Report a bug"}}},
        {"Help", {{"F1, ?", "This sheet"}}},
    };
    // The pad (game/screens/AppInput.cpp onEditorPad / Editor::padPopup), with the connected pad's own buttons.
    static const std::vector<Group> kPadSheet = {
        {"Cursor", {{"Left stick", "Move the cursor"}, {"{OK}", "Place / click (hold: drag)"}, {"{OK} {OK}", "Double-click: quick edit"},
                    {"{BACK}", "Erase / object menu"}, {"{X}", "Object menu"}, {"{SELECT}", "Box select"}, {"{LS}", "Pick"}}},
        {"View", {{"D-Pad, right stick", "Scroll"}, {"{LT} / {RT}", "Zoom out / in"}}},
        {"Items", {{"{LB} / {RB}", "Hotbar slot"}, {"{RS}", "Inventory"}}},
        {"Play", {{"{Y}", "Play-test / back"}, {"{START}", "Editor menu"}}},
        {"Windows", {{"D-Pad", "Move"}, {"{OK}", "Choose"}, {"{BACK}", "Close"}}},
    };
    std::vector<Group> kGroups = PadPrompts::active ? kPadSheet : kKeyboard;
    for (Group& g : kGroups)
        for (Key& k : g.keys) k.keys = Prompt::fmt(k.keys);
    // Column widths from the text itself (the smooth UI font is wider than the pixel font).
    int keyW = 0, whatW = 0;
    for (const Group& g : kGroups)
        for (const Key& k : g.keys) {
            keyW = std::max(keyW, uiTextW(k.keys));
            whatW = std::max(whatW, uiTextW(k.what));
        }
    constexpr int kRowH = 11, kPad = 10;
    const int kKeyW = keyW + 10, kColW = keyW + whatW + 24;
    // As many columns as the width allows, groups flowed to even column heights; taller than the window: it scrolls.
    int totalH = 0, groupMax = 0;
    for (const Group& g : kGroups) {
        const int h = (static_cast<int>(g.keys.size()) + 1) * kRowH + 6;
        totalH += h;
        groupMax = std::max(groupMax, h);
    }
    const int fitCols = std::max(1, (uiW() - 24 - 2 * kPad) / kColW);
    const int target = std::max(groupMax, (totalH + fitCols - 1) / fitCols);
    struct Placed { const Group* g; int col, y; };
    std::vector<Placed> placed;
    int col = 0, y = 0, tallest = 0;
    for (const Group& g : kGroups) {
        const int h = (static_cast<int>(g.keys.size()) + 1) * kRowH + 6;
        if (y > 0 && y + h > target + kRowH && col + 1 < fitCols) { ++col; y = 0; }
        placed.push_back({&g, col, y});
        y += h;
        tallest = std::max(tallest, y);
    }
    const int cols = col + 1;
    const int maxWinH = uiH() - 24;
    const int winH = std::min(tallest + 2 * kPad + 12, maxWinH);
    keysMaxScroll_ = std::max(0, tallest + 2 * kPad + 12 - winH);
    keysScroll_ = std::clamp(keysScroll_, 0, keysMaxScroll_);
    const UiRect win{(uiW() - cols * kColW - 2 * kPad) / 2, std::max(14, (uiH() - winH) / 2), cols * kColW + 2 * kPad, winH};
    edlook::dim(r_, uiW(), uiH());
    edlook::window(r_, skin_, win, PadPrompts::active ? "Pad controls" : "Keyboard shortcuts");
    const SDL_Rect clip{win.x, win.y + 4, win.w, win.h - 18};
    SDL_RenderSetClipRect(r_, &clip);
    for (const Placed& p : placed) {
        const int x = win.x + kPad + p.col * kColW;
        int ry = win.y + kPad + 6 + p.y - keysScroll_;
        uiText(p.g->name, x, ry, edlook::focus(), BitmapFont::Align::Left, false);
        ry += kRowH;
        for (const Key& k : p.g->keys) {
            uiText(k.keys, x + 4, ry, edlook::text(), BitmapFont::Align::Left, false);
            uiText(k.what, x + 4 + kKeyW, ry, edlook::textDim(), BitmapFont::Align::Left, false);
            ry += kRowH;
        }
    }
    SDL_RenderSetClipRect(r_, nullptr);
    if (keysMaxScroll_ > 0) {  // slim scrollbar
        const int track = win.h - 30, th = std::max(10, track * (win.h - 18) / (win.h - 18 + keysMaxScroll_));
        edlook::fill(r_, {win.x + win.w - 6, win.y + 8, 2, track}, edlook::cur().border);
        edlook::fill(r_, {win.x + win.w - 7, win.y + 8 + (track - th) * keysScroll_ / keysMaxScroll_, 4, th}, edlook::cur().scrollbar);
    }
    uiText(PadPrompts::active ? Prompt::fmt(keysMaxScroll_ > 0 ? "D-Pad: scroll    {BACK}: close" : "{BACK} closes this")
                              : std::string(keysMaxScroll_ > 0 ? "Wheel / arrows / PgUp PgDn: scroll    any other key: close" : "Any key or click closes this"),
           win.x + win.w / 2, win.y + win.h - 12, edlook::textDim(), BitmapFont::Align::Center, false);
}

// Smooth (anti-aliased) text for the modern layout. The pixel font stays available as View > Smooth UI font off and
// for the Classic ribbon / in-game menus.
void Editor::uiText(std::string_view s, int x, int y, unsigned argb, BitmapFont::Align a, bool shadow, int size) {
    if ((argb & 0xFF000000u) == 0) argb |= 0xFF000000u;
    if (smoothFont_ && uiFont_ && uiFont_->valid()) {
        const int w = uiFont_->width(s, size);
        if (a == BitmapFont::Align::Center) x -= w / 2;
        else if (a == BitmapFont::Align::Right) x -= w;
        uiFont_->draw(r_, s, x, y - 1, size, argb, shadow);
        return;
    }
    skin_.text(r_, s, x, y, argb, a, shadow);
}

int Editor::uiTextW(std::string_view s, int size) const {
    if (smoothFont_ && uiFont_ && uiFont_->valid()) return uiFont_->width(s, size);
    return skin_.font().textWidth(std::string(s));
}

}  // namespace mvr
