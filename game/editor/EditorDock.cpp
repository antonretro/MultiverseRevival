// The editor's modern layout (ours, Adobe / Mario Maker style): menu bar, tool strip and a right dock with Objects |
// Props | Layers tabs, drawn at the editor UI scale (ScreenLayout::editorUi) so it stays small and sharp at the
// window's resolution in the game's own font. The classic ribbon (Editor.cpp) stays as View > Classic layout.
// Everything here drives the same editor actions as the ribbon (command(), shownVariants(), handlePanelEvent()).
#include "engine/core/Prof.h"
#include <SDL.h>
#include "engine/platform/Vfs.h"
#include "engine/ui/TrueTypeFont.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include "engine/platform/Screen.h"
#include "game/editor/Editor.h"
#include "game/editor/EditorLook.h"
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

const char* const kMenus[] = {"File", "Edit", "View", "Stage", "Play"};
struct DockItem { const char* id; const char* label; const char* key; };
const std::vector<DockItem> kMenuItems[] = {
    {{"new", "New", "Ctrl+N"}, {"open", "Open...", "Ctrl+O"}, {"save", "Save", "Ctrl+S"},
     {"saveas", "Save as...", "Ctrl+Shift+S"}, {"import", "Import level...", ""}, {"export", "Export level...", ""},
     {"copycode", "Copy level code", ""}, {"uploadcode", "Upload level online", ""}, {"entercode", "Enter level code (clipboard)", ""},
     {"manage", "Manage...", ""}, {"exit", "Exit editor", "Esc"}},
    {{"undo", "Undo", "Ctrl+Z"}, {"redo", "Redo", "Ctrl+Y"}, {"cut", "Cut", "Ctrl+X"}, {"copy", "Copy", "Ctrl+C"},
     {"paste", "Paste", "Ctrl+V"}, {"delete", "Delete", "Del"}, {"objects", "Find object...", "Ctrl+F"},
     {"textedit", "Edit text", "F2"}},
    {{"grid", "Grid", "G"}, {"zoomin", "Zoom in", "="}, {"zoomout", "Zoom out", "-"}, {"zoom100", "Zoom 100%", "Ctrl+0"},
     {"boundary", "Boundary", ""}, {"trail", "Test trail", ""}, {"inputs", "Test inputs", ""},
     {"hidetiles", "Hide tiles", ""}, {"hideitems", "Hide items", ""}, {"hideobj", "Hide objects", ""},
     {"uismall", "UI scale: Small", ""}, {"uimed", "UI scale: Medium", ""}, {"uilarge", "UI scale: Large", ""},
     {"recent", "Recent row", ""}, {"unfinished", "Show unfinished objects", ""}, {"smoothfont", "Smooth UI font", ""}, {"collapse", "Collapse panel", "Tab"}, {"classic", "Classic layout", ""},
     {"look0", "Theme: Dark", ""}, {"look1", "Theme: Light", ""}, {"look2", "Theme: Classic", ""},
     {"look3", "Theme: High Contrast", ""}, {"look4", "Theme: Retro Orange", ""}, {"look5", "Theme: Midnight Blue", ""}, {"keys", "Keyboard shortcuts", "F1"}},
    {{"stage0", "Main stage", "`"}, {"stage1", "Sub-stage 1", "1"}, {"stage2", "Sub-stage 2", "2"},
     {"stage3", "Sub-stage 3", "3"}, {"stage4", "Sub-stage 4", "4"}, {"settings", "Stage settings...", ""},
     {"theme", "Style and theme...", "Ctrl+T"}, {"locktiles", "Lock tiles", ""}, {"lockitems", "Lock items", ""},
     {"lockobj", "Lock objects", ""}},
    {{"test", "Play-test", "F5"}, {"teststart", "Test from start", "Ctrl+F5"}, {"ingame", "Play in game", ""},
     {"playbot", "Set test start", "B"}},
};
// Tool strip, top to bottom.
const DockItem kTools[] = {{"select", "Select", "S"},   {"draw", "Draw", "D"},          {"erase", "Eraser", "E"},
                       {"fill", "Fill", "F"},       {"pick", "Pick (eyedropper)", "I / middle click"},
                       {"pan", "Hand (drag to scroll)", "H"}, {"playbot", "Test start", "B"},
                       {"zoomin", "Zoom in", "="}, {"zoomout", "Zoom out", "-"}, {"test", "Play-test level", "F5"}};
}  // namespace

// ---------------------------------------------------------------- settings

void Editor::loadUiPrefs() {
    try {
        std::ifstream in(fs::path(saveDir_) / "editor_ui.json");
        if (!in) { tab_ = 3; return; }
        const json j = json::parse(in);
        classic_ = j.value("Classic", false);
        if (j.value("Version", 1) >= 2) uiScale_ = std::clamp(j.value("Scale", 2), 1, 3);  // v1 saved the old, too small default
        dockShut_ = j.value("Collapsed", false);
        bottomShut_ = j.value("ThemesCollapsed", false);
        if (j.contains("Favourites")) favs_ = j["Favourites"].get<std::vector<int>>();
        if (j.contains("Recent")) recent_ = j["Recent"].get<std::vector<int>>();
        showRecent_ = j.value("ShowRecent", false);
        showUnfinished_ = j.value("ShowUnfinished", false);
        edlook::set(j.value("Theme", 0));  // View > Theme (EditorLook.h)
        smoothFont_ = j.value("SmoothFont", true);
        if (j.contains("SceneLayers") && j["SceneLayers"].is_array())
            for (size_t i=0;i<9 && i<j["SceneLayers"].size();++i)
                if (j["SceneLayers"][i].is_boolean()) viewer_.setSceneLayerVisible(static_cast<LevelViewer::SceneLayer>(i),j["SceneLayers"][i].get<bool>());
        recentNext_ = j.value("RecentNext", 0);
    } catch (const std::exception&) {
    }
    if (!classic_) tab_ = 3;  // the first palette category
}

void Editor::saveUiPrefs() const {
    try {
        fs::create_directories(saveDir_);
        json layers=json::array(); for (int i=0;i<9;++i) layers.push_back(viewer_.sceneLayerVisible(static_cast<LevelViewer::SceneLayer>(i)));
        std::ofstream(fs::path(saveDir_) / "editor_ui.json")
            << json{{"Version", 2}, {"SceneLayers", layers}, {"Classic", classic_}, {"Scale", uiScale_}, {"Collapsed", dockShut_}, {"ThemesCollapsed", bottomShut_}, {"Favourites", favs_}, {"Recent", recent_},
                  {"ShowRecent", showRecent_}, {"ShowUnfinished", showUnfinished_}, {"Theme", edlook::index()}, {"SmoothFont", smoothFont_}, {"RecentNext", recentNext_}}.dump(1);
    } catch (const std::exception&) {
    }
}

void Editor::setClassicLayout(bool on) {
    classic_ = on;
    tab_ = on ? 2 : 3;
    menuOpen_ = -1;
    if (searching_) SDL_StopTextInput();
    searching_ = false;
    saveUiPrefs();
    ScreenLayout& s = screenLayout();
    s.editorUi = layoutScale();
    s.update(s.outW, s.outH);
    toast(on ? "Classic layout (Home > New UI goes back)" : "New layout (View > Classic layout goes back)");
}

void Editor::setUiScale(int sc) {
    uiScale_ = std::clamp(sc, 1, 3);
    saveUiPrefs();
    ScreenLayout& s = screenLayout();
    s.editorUi = layoutScale();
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
           (id == "lockobj" && lockObjects_) || (id == "hidetiles" && hideTiles_) || (id == "hideitems" && hideItems_) ||
           (id == "hideobj" && hideObjects_) || (id == "grid" && grid_) || (id == "inputs" && showInputs_) ||
           (id == "trail" && showTrail_) || (id == "boundary" && showBoundary_) ||
           (id == "uismall" && uiScale_ == 1) || (id == "uimed" && uiScale_ == 2) || (id == "uilarge" && uiScale_ == 3) ||
           (id == "recent" && showRecent_) || (id == "unfinished" && showUnfinished_) || (id == "smoothfont" && smoothFont_) || (id == "collapse" && dockShut_) || (id == "classic" && classic_) ||
           (id.size() == 5 && id.rfind("look", 0) == 0 && id[4] - '0' == edlook::index()) ||
           (id.rfind("stage", 0) == 0 && id.size() == 6 && id[5] - '0' == viewer_.stage());
}

void Editor::modernCommand(const std::string& id) {
    if (id.rfind("layer:",0) == 0) {
        const int i = std::stoi(id.substr(6));
        if (i >= 0 && i < 9) { const auto l = static_cast<LevelViewer::SceneLayer>(i); viewer_.setSceneLayerVisible(l,!viewer_.sceneLayerVisible(l)); saveUiPrefs(); }
    }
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
    else if (id == "collapse") { dockShut_ = !dockShut_; saveUiPrefs(); }
    else if (id == "recent") { showRecent_ = !showRecent_; saveUiPrefs(); }
    else if (id.size() == 5 && id.rfind("look", 0) == 0) {  // View > Theme: applied at once, saved
        edlook::set(id[4] - '0');
        saveUiPrefs();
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
    else if (id == "classic") setClassicLayout(!classic_);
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
        toast(std::string(e.name) + ": not in the game yet (View > Show unfinished objects)");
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
    int x = 2;
    for (int m = 0; m < menu; ++m) x += uiTextW(kMenus[m]) + 10;
    return {x, 0, uiTextW(kMenus[menu]) + 10, kMenuH};
}

std::vector<Editor::MenuItem> Editor::menuItems(int menu) const {
    std::vector<MenuItem> out;
    for (const DockItem& i : kMenuItems[menu]) out.push_back({i.id, i.label, i.key});
    return out;
}

UiRect Editor::menuDropRect(int menu) const {
    int w = 60;
    for (const DockItem& i : kMenuItems[menu])
        w = std::max(w, uiTextW(i.label) + uiTextW(i.key) + 30);
    const UiRect t = menuTitleRect(menu);
    return {t.x, kMenuH, w, static_cast<int>(kMenuItems[menu].size()) * kRow + 4};
}

int Editor::paletteW() const { return std::clamp(uiW() * 28 / 100, 48, 176); }

int Editor::inspectorW() const {
    if (dockShut_) return kShutW;
    return std::clamp(uiW() * 26 / 100, 48, 168);
}

int Editor::bottomH() const { return bottomShut_ ? kPanelTabH : std::clamp(uiH() / 8, 30, 54); }

UiRect Editor::paletteRect() const {
    return {0, kMenuH + kToolbarH, paletteW(), uiH() - kStatusH - kMenuH - kToolbarH};
}

UiRect Editor::inspectorRect() const {
    const int w = inspectorW();
    return {uiW() - w, kMenuH + kToolbarH, w, uiH() - kStatusH - kMenuH - kToolbarH};
}

UiRect Editor::bottomRect() const {
    const int h = bottomH();
    return {paletteW(), uiH() - kStatusH - h, uiW() - paletteW() - inspectorW(), h};
}

UiRect Editor::dockRect() const { return inspectorRect(); }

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

// Toolbar, left of the zoom %: the open style / theme, a button that opens the picker panel.
UiRect Editor::themeLabelRect() const {
    const int w = uiTextW(styleThemeText()) + 10;
    return {uiW() - 44 - w, kMenuH + 1, w, kToolbarH - 2};
}

std::vector<Editor::DockHit> Editor::layoutTools() const {
    std::vector<DockHit> out;
    int x = 3;
    for (const DockItem& t : kTools) {
        DockHit h;
        h.rc = {x, kMenuH + 1, 16, kToolbarH - 2};
        h.cmd = t.id;
        out.push_back(h);
        x += 17;
        if (t.id == std::string("pan")) x += 4;  // gap before test start
    }
    return out;
}

// Every clickable (and every heading, cmd "label:...") of the Studio layout, in UI units, scrolled: the left palette
// (Objects), the right inspector (Props / Layers) and the bottom Themes strip.
std::vector<Editor::DockHit> Editor::layoutDock() const {
    std::vector<DockHit> out;
    auto add = [&](UiRect rc, std::string cmd) {
        DockHit h;
        h.rc = rc;
        h.cmd = std::move(cmd);
        out.push_back(h);
    };
    const auto& tabs = paletteTabs();

    // ---------------------------------------------------------------- left palette
    {
        const UiRect p = paletteRect();
        const int x0 = p.x + 3, x1 = p.x + p.w - 3;
        const int top = p.y + kPanelTabH + 2;
        add({x0, p.y + 1, x1 - x0, kPanelTabH - 2}, "label:Objects");
        add({x0, top, x1 - x0, 12}, "search");  // fixed above the scrolled part
        int y = top + 15 - dockScroll_;
        auto label = [&](const std::string& s) {
            add({x0, y, x1 - x0, 9}, "label:" + s);
            y += 11;
        };
        auto chips = [&](const std::vector<std::pair<std::string, std::string>>& list) {  // {text, cmd}
            int x = x0;
            for (const auto& [text, cmd] : list) {
                const int w = uiTextW(text) + 6;
                if (x + w > x1 && x > x0) { x = x0; y += 13; }
                add({x, y, w, 11}, cmd);
                x += w + 2;
            }
            y += 15;
        };
        auto grid = [&](const std::vector<DockHit>& cells) {
            int x = x0;
            for (const DockHit& c : cells) {
                if (x + 16 > x1) { x = x0; y += kCell; }
                DockHit h = c;
                h.rc = {x, y, 16, 16};
                out.push_back(h);
                x += kCell;
            }
            y += cells.empty() ? 0 : kCell + 3;
        };
        auto entryCells = [&](const std::vector<int>& types) {
            std::vector<DockHit> cells;
            for (int type : types)
                if (const PaletteEntry* e = editorEntry(type)) {
                    DockHit h;
                    h.cmd = "pal";
                    h.entry = *e;
                    cells.push_back(h);
                }
            return cells;
        };

        std::vector<std::pair<std::string, std::string>> cats;
        for (int t = 3; t < static_cast<int>(tabs.size()) + 3; ++t)
            cats.push_back({tabLabel(tabs[static_cast<size_t>(t - 3)].name), "cat:" + std::to_string(t)});
        chips(cats);
        if (!search_.empty()) {
            label("Results");
            std::vector<int> found;
            const std::string q = lower(search_);
            // Aliases (ours): what people type for an object, mapped to words in the palette names.
            static const std::pair<const char*, const char*> kAliases[] = {
                {"?", "item"},          {"question", "item"}, {"qblock", "item"},   {"shroom", "mushroom"},
                {"1up", "1up"},         {"star", "star"},      {"flower", "flower"}, {"plant", "piranha"},
                {"turtle", "koopa"},    {"shell", "koopa"},    {"cannon", "bill"},   {"fireball", "fire"},
                {"spring", "spring"},   {"lift", "lift"},      {"platform", "lift"}, {"ground", "ground"},
                {"block", "brick"},     {"flag", "goal"},      {"door", "door"},     {"warp", "pipe"},
                {"tube", "pipe"},       {"vine", "vine"},      {"key", "key"},       {"bowser", "bowser"}};
            std::vector<std::string> words{q};
            for (const auto& [a, w] : kAliases)
                if (std::string(a).rfind(q, 0) == 0 && q.size() >= std::min<size_t>(2, std::string(a).size())) words.push_back(w);
            auto matches = [&](const char* name) {
                const std::string n = lower(name);
                for (const std::string& w : words)
                    if (n.find(w) != std::string::npos) return true;
                return false;
            };
            const StyleRules& rules = viewer_.styleRules();
            for (const auto& tab : tabs)
                for (const auto& p : tab.panels)
                    for (const auto& b : p.buttons)
                        for (const auto& v : b.variants)
                            if (v.type < 60000 && rules.allows(v.type) && matches(v.name) &&
                                std::find(found.begin(), found.end(), v.type) == found.end())
                                found.push_back(v.type);
            if (found.empty()) label("(nothing)");
            grid(entryCells(found));
        }
        if (showRecent_) {  // one fixed row, reserved even while empty, so the grid below never shifts
            label("Recent");
            const int y0 = y;
            grid(entryCells(recent_));
            y = y0 + kCell + 3;
        }
        label("Favourites");
        if (favs_.empty()) { label("(middle-click to pin)"); y += 2; }
        grid(entryCells(favs_));
        const int cat = tab_ < 2 ? 3 : tab_;
        if (cat == 2) {  // Themes live in the bottom strip now
            label("Themes are in the bottom strip");
        } else {
            const PaletteTab& t = tabs[static_cast<size_t>(cat - 3)];
            label(t.longName);
            std::vector<DockHit> cells;
            for (size_t p = 0; p < t.panels.size(); ++p)
                for (size_t b = 0; b < t.panels[p].buttons.size(); ++b) {
                    if (shownVariants(cat, static_cast<int>(p), static_cast<int>(b)).empty()) continue;
                    DockHit h;
                    h.tab = cat;
                    h.panel = static_cast<int>(p);
                    h.button = static_cast<int>(b);
                    cells.push_back(h);
                }
            grid(cells);
        }
        // Only what is inside the scrolled area can be hit (the tab row and search box stay).
        const int clipTop = top + 15;
        out.erase(std::remove_if(out.begin(), out.end(),
                                 [&](const DockHit& h) {
                                     const bool fixed = h.cmd == "search" || h.cmd.rfind("label:Objects", 0) == 0;
                                     return !fixed && p.contains(h.rc.x, h.rc.y) &&
                                            (h.rc.y < clipTop || h.rc.y + h.rc.h > p.y + p.h);
                                 }),
                  out.end());
    }

    // ---------------------------------------------------------------- bottom themes strip
    {
        const UiRect b = bottomRect();
        add({b.x, b.y, b.w, kPanelTabH}, "btoggle");
        add({b.x + b.w - 12, b.y, 12, kPanelTabH}, "btoggle");
        if (!bottomShut_) {
            const int x0 = b.x + 4, x1 = b.x + b.w - 4;
            int y = b.y + kPanelTabH + 3 - themeScroll_;
            // One button: the theme picker panel (styles left, preview cards right). The old row of theme buttons
            // made people click through themes one by one (Anthony, Beta 4).
            const std::string sel = "Change style / theme...  [T]";
            add({x0, y, std::min(x1 - x0, uiTextW(sel) + 10), 13}, "style");
            const int clipTop = b.y + kPanelTabH;
            out.erase(std::remove_if(out.begin(), out.end(),
                                     [&](const DockHit& h) {
                                         return h.cmd != "btoggle" && b.contains(h.rc.x, h.rc.y) &&
                                                (h.rc.y < clipTop || h.rc.y + h.rc.h > b.y + b.h);
                                     }),
                      out.end());
        }
    }

    // ---------------------------------------------------------------- right inspector
    const UiRect d = inspectorRect();
    if (dockShut_) {
        add({d.x, d.y, d.w, kPanelTabH}, "shut");
        return out;
    }
    const int tab = dockTab_ == 2 ? 2 : 1;
    const int tw = (d.w - kShutW) / 2;
    add({d.x, d.y, tw, kPanelTabH}, "dock:1");
    add({d.x + tw, d.y, tw, kPanelTabH}, "dock:2");
    add({d.x + d.w - kShutW, d.y, kShutW, kPanelTabH}, "shut");
    if (tab == 1) return out;  // Props: rows (handlePanelEvent)

    const int top = d.y + kPanelTabH + 3, x0 = d.x + 4, x1 = d.x + d.w - 4;
    int y = top - layerScroll_;
    auto label = [&](const std::string& s) {
        add({x0, y, x1 - x0, 9}, "label:" + s);
        y += 11;
    };
    auto chips = [&](const std::vector<std::pair<std::string, std::string>>& list) {  // {text, cmd}
        int x = x0;
        for (const auto& [text, cmd] : list) {
            const int w = uiTextW(text) + 6;
            if (x + w > x1 && x > x0) { x = x0; y += 13; }
            add({x, y, w, 11}, cmd);
            x += w + 2;
        }
        y += 15;
    };
    label("Stages");
    std::vector<std::pair<std::string, std::string>> st{{"Main", "stage0"}};
    for (int i = 1; i <= 4; ++i) st.push_back({"Sub" + std::to_string(i), "stage" + std::to_string(i)});
    chips(st);
    label("Scene layers - front to back");
    for (int i = 8; i >= 0; --i) { add({x0,y,x1-x0,11},"layer:"+std::to_string(i)); y += 12; }
    add({x0,y,x1-x0,11},"layersreset"); y += 15;
    label("Selection locks");
    chips({{"Tiles", "locktiles"}, {"Items", "lockitems"}, {"Objects", "lockobj"}});
    label("Hide");
    chips({{"Tiles", "hidetiles"}, {"Items", "hideitems"}, {"Objects", "hideobj"}});
    chips({{"Grid", "grid"}, {"Boundary", "boundary"}});
    const auto list = listEntries();
    label("Objects (" + std::to_string(list.size()) + ")");
    for (size_t i = 0; i < list.size(); ++i) {
        add({x0, y, x1 - x0, kListRow}, "obj:" + std::to_string(i));
        y += kListRow;
    }
    out.erase(std::remove_if(out.begin(), out.end(),
                             [&](const DockHit& h) {
                                 const bool fixed = h.cmd.rfind("dock:", 0) == 0 || h.cmd == "shut";
                                 return !fixed && d.contains(h.rc.x, h.rc.y) && (h.rc.y < top || h.rc.y + h.rc.h > d.y + d.h);
                             }),
              out.end());
    return out;
}

bool Editor::findButton(const std::string& id, int& x, int& y) const {
    auto at = [&](UiRect rc) { x = rc.x + rc.w / 2; y = rc.y + rc.h / 2; return true; };
    if (ctx_.open) {  // right-click menu actions: "ctx:<id>" (rows below the settings and a 3-unit gap)
        const UiRect rc = contextRect();
        const int nf = static_cast<int>(contextFields().size());
        const auto acts = contextActions();
        for (size_t i = 0; i < acts.size(); ++i)
            if (id == "ctx:" + acts[i].first)
                return at({rc.x, rc.y + 16 + nf * kRow + (nf ? 3 : 0) + static_cast<int>(i) * kRow, rc.w, kRow - 2});
    }
    for (int m = 0; m < 5; ++m)
        if (id == "menu:" + std::to_string(m)) return at(menuTitleRect(m));
    if (menuOpen_ >= 0) {
        const UiRect drop = menuDropRect(menuOpen_);
        const auto& items = kMenuItems[menuOpen_];
        for (size_t i = 0; i < items.size(); ++i)
            if (id == std::string("item:") + items[i].id) return at({drop.x, drop.y + 2 + static_cast<int>(i) * kRow, drop.w, kRow});
    }
    for (const DockHit& t : layoutTools())
        if (id == "tool:" + t.cmd) return at(t.rc);
    int cell = 0;
    for (const DockHit& h : layoutDock()) {
        const std::string key = h.cmd == "pal" ? "pal:" + std::to_string(h.entry.type) : h.tab >= 3 ? "cell:" + std::to_string(cell++) : h.cmd;
        if (key == id) return at(h.rc);
    }
    return false;
}

// Icons follow the level's style and theme: tiles are drawn from the level's own tile sheet (what gets placed), other
// types from the open style's DesignPalette (paletteSheet reloads on a style / theme change).
bool Editor::drawEntryIcon(const PaletteEntry& e, int x, int y) {
    if (groupOfType(e.type) == ObjectGroup::Tile && e.type > 0 && viewer_.drawTile(static_cast<uint16_t>(e.type), x, y)) return true;
    const bool off = !placeable(e.type);
    const bool drawn = drawIcon(e.icon, x, y, 16, off ? 90 : 255);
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

// ---------------------------------------------------------------- input

bool Editor::handleModernEvent(const SDL_Event& e) {
    if (searching_) {
        if (e.type == SDL_TEXTINPUT) {
            if (skipSlash_ && std::string(e.text.text) == "/") { skipSlash_ = false; return true; }
            skipSlash_ = false;
            if (search_.size() < 40) search_ += e.text.text;
            dockScroll_ = 0;
            return true;
        }
        if (e.type == SDL_KEYDOWN) {
            const SDL_Keycode k = e.key.keysym.sym;
            if (k == SDLK_BACKSPACE && !search_.empty()) search_.pop_back();
            else if (k == SDLK_ESCAPE || k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                if (k == SDLK_ESCAPE) search_.clear();
                searching_ = false;
                SDL_StopTextInput();
            }
            return true;  // typing never reaches the tool keys
        }
        if (e.type == SDL_KEYUP) return true;
        if (e.type == SDL_MOUSEBUTTONDOWN) { searching_ = false; SDL_StopTextInput(); }
    }
    switch (e.type) {
        case SDL_MOUSEMOTION:
            mouseX_ = e.motion.x;
            mouseY_ = e.motion.y;
            if (menuOpen_ >= 0 && mouseY_ < kMenuH)
                for (int m = 0; m < 5; ++m)
                    if (menuTitleRect(m).contains(mouseX_, mouseY_)) menuOpen_ = m;
            return menuOpen_ >= 0;
        case SDL_MOUSEWHEEL: {
            if (menuOpen_ >= 0) return true;
            if (mouseY_ < kMenuH) return true;
            if (paletteRect().contains(mouseX_, mouseY_)) {
                dockScroll_ = std::max(0, dockScroll_ - e.wheel.y * kCell);
                return true;
            }
            if (bottomRect().contains(mouseX_, mouseY_)) {
                themeScroll_ = std::max(0, themeScroll_ - e.wheel.y * 20);
                return true;
            }
            if (!inspectorRect().contains(mouseX_, mouseY_)) return false;
            if (dockTab_ == 2) layerScroll_ = std::max(0, layerScroll_ - e.wheel.y * kListRow * 3);
            return true;
        }
        case SDL_MOUSEBUTTONDOWN: break;
        case SDL_KEYDOWN:
            // Arrow keys work the stage settings in Props while the mouse is over them (objects: Editor::handleEvent).
            if (dockTab_ != 2 && !dockShut_ && !selected_.valid() && propertyRect().contains(mouseX_, mouseY_))
                return handlePanelEvent(e, settingsFields(), viewer_.levelData(), settingsFocus_, propertyRect(),
                                        [this](const std::string& k) { settingsChanged(k); });
            if (menuOpen_ >= 0 && e.key.keysym.sym == SDLK_ESCAPE) { menuOpen_ = -1; return true; }
            return false;
        default: return false;
    }

    const int x = e.button.x, y = e.button.y, button = e.button.button;
    mouseX_ = x;
    mouseY_ = y;
    if (menuOpen_ >= 0) {
        const UiRect drop = menuDropRect(menuOpen_);
        if (drop.contains(x, y)) {
            const auto& items = kMenuItems[menuOpen_];
            const int row = (y - drop.y - 2) / kRow;
            if (row >= 0 && row < static_cast<int>(items.size())) {
                const std::string id = items[static_cast<size_t>(row)].id;
                menuOpen_ = -1;
                modernCommand(id);
            }
            return true;
        }
        const int was = menuOpen_;
        menuOpen_ = -1;
        if (y < kMenuH)
            for (int m = 0; m < 5; ++m)
                if (menuTitleRect(m).contains(x, y) && m != was) menuOpen_ = m;
        return true;  // a click outside only closes the menu
    }
    if (y < kMenuH) {
        for (int m = 0; m < 5; ++m)
            if (menuTitleRect(m).contains(x, y)) menuOpen_ = m;
        return true;
    }
    if (y < kMenuH + kToolbarH) {
        for (const DockHit& t : layoutTools())
            if (t.rc.contains(x, y)) modernCommand(t.cmd);
        if (themeLabelRect().contains(x, y)) openThemeMenu();
        return true;
    }
    if (!paletteRect().contains(x, y) && !inspectorRect().contains(x, y) && !bottomRect().contains(x, y)) return false;
    const bool pin = button == SDL_BUTTON_MIDDLE || (SDL_GetModState() & KMOD_CTRL) != 0;
    for (const DockHit& h : layoutDock()) {
        if (!h.rc.contains(x, y)) continue;
        const std::string& c = h.cmd;
        if (c.rfind("dock:", 0) == 0) dockTab_ = c[5] - '0';
        else if (c == "shut") { dockShut_ = !dockShut_; saveUiPrefs(); }
        else if (c == "btoggle") { bottomShut_ = !bottomShut_; saveUiPrefs(); }
        else if (c == "search") { searching_ = true; SDL_StartTextInput(); }
        else if (c.rfind("cat:", 0) == 0) { tab_ = std::stoi(c.substr(4)); dockScroll_ = 0; }
        else if (c == "pal") {
            if (pin) toggleFavourite(h.entry.type);
            else { armEntry(h.entry, true); paletteDrag_ = button == SDL_BUTTON_LEFT; dragFromX_ = x; dragFromY_ = y; }
        } else if (h.tab >= 3) {
            if (pin) {
                const auto vs = shownVariants(h.tab, h.panel, h.button);
                auto it = variant_.find(h.tab * 10000 + h.panel * 100 + h.button);
                const int vi = it == variant_.end() ? 0 : std::clamp(it->second, 0, static_cast<int>(vs.size()) - 1);
                toggleFavourite(vs[static_cast<size_t>(vi)].type);
            } else {
                pickVariant(h, button);
                paletteDrag_ = button == SDL_BUTTON_LEFT;  // drag it onto the level, a block or an enemy
                dragFromX_ = x;
                dragFromY_ = y;
            }
        } else if (c == "style") openThemeMenu();
        else if (c.rfind("theme:", 0) == 0) applyTheme(viewer_.styleName().empty() ? "SMB" : viewer_.styleName(), c.substr(6));
        else if (c.rfind("obj:", 0) == 0) {
            const auto list = listEntries();
            const size_t i = std::stoul(c.substr(4));
            if (i < list.size()) jumpTo(list[i]);
        } else if (c.rfind("label:", 0) != 0) {
            modernCommand(c);
        }
        return true;
    }
    if (dockTab_ != 2 && !dockShut_) {
        if (json* o = objectJson(selected_))
            handlePanelEvent(e, objectFields(*o), *o, panelFocus_, propertyRect(), [this](const std::string&) { viewer_.objectsChanged(); });
        else
            handlePanelEvent(e, settingsFields(), viewer_.levelData(), settingsFocus_, propertyRect(),
                             [this](const std::string& k) { settingsChanged(k); });
    }
    return true;
}

// ---------------------------------------------------------------- drawing

void Editor::drawToolGlyph(int i, UiRect rc, bool on) {
    if (i < 0 || i >= static_cast<int>(toolIcons_.size())) return;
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
    struct Key { const char* keys; const char* what; };
    struct Group { const char* name; std::vector<Key> keys; };
    static const Group kGroups[] = {
        {"File", {{"Ctrl+N", "New"}, {"Ctrl+O", "Open"}, {"Ctrl+S", "Save"}, {"Ctrl+Shift+S", "Save as"}}},
        {"Edit", {{"Ctrl+Z", "Undo"}, {"Ctrl+Y, Ctrl+Shift+Z", "Redo"}, {"Ctrl+X / C / V", "Cut / copy / paste"},
                  {"Ctrl+A", "Select all"}, {"Del", "Delete"}, {"F2", "Edit text"},
                  {"Ctrl+F", "Find an object"}, {"Esc", "Cancel / menu"}}},
        {"Tools", {{"S", "Select"}, {"D", "Draw"}, {"E", "Eraser"}, {"F", "Fill"}, {"I", "Pick (eyedropper)"},
                   {"H", "Hand"}, {"B", "Test start point"}, {"Middle click", "Pick"}, {"Right click", "Object menu"},
                   {"Right drag", "Erase"}, {"Shift+click", "Add to selection"}}},
        {"View", {{"Ctrl+= / Ctrl++", "Zoom in"}, {"Ctrl+-", "Zoom out"}, {"Ctrl+0", "Zoom 100%"},
                  {"Ctrl+wheel", "Zoom"}, {"Space+drag", "Pan"}, {"Middle drag", "Pan"},
                  {"Arrows, wheel", "Scroll"}, {"G", "Grid"}, {"Tab", "Collapse panel"},
                  {"PgUp / PgDn", "Palette category"}, {"T, Ctrl+T", "Theme picker"}}},
        {"Stage", {{"`", "Main stage"}, {"1 - 4", "Sub-stages"}, {"Ctrl+Tab", "Next stage"}}},
        {"Objects", {{"W", "Winged"}, {"P", "Power-up"}, {"C", "Shroom costume"},
                     {"Ctrl+1 - 9", "Recent item"}}},
        {"Play", {{"F5, Space", "Play-test"}, {"Ctrl+F5", "From the start"}, {"F5, Esc", "Back to the editor"}}},
        {"Help", {{"F1, ?", "This sheet"}}},
    };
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
    edlook::window(r_, skin_, win, "Keyboard shortcuts");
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
    uiText(keysMaxScroll_ > 0 ? "Wheel / arrows / PgUp PgDn: scroll    any other key: close" : "Any key or click closes this",
           win.x + win.w / 2, win.y + win.h - 12, edlook::textDim(), BitmapFont::Align::Center, false);
}

void Editor::drawTooltip() {
    if (paletteDrag_ && (std::abs(mouseX_ - dragFromX_) > 4 || std::abs(mouseY_ - dragFromY_) > 4)) {  // the dragged icon
        drawEntryIcon(current_, mouseX_ - 8, mouseY_ - 8);
        return;
    }
    if (hoverName_.empty() || menuOpen_ >= 0) return;
    if (mouseX_ >= canvasLeft() && mouseX_ < canvasRight() && mouseY_ >= canvasTop() && mouseY_ < canvasBottom()) return;
    const int w = uiTextW(hoverName_) + 6;
    int x = mouseX_ + 10, y = mouseY_ + 12;
    if (x + w > uiW()) x = std::max(0, mouseX_ - w - 4);
    if (y + 11 > uiH()) y = mouseY_ - 14;
    fill(r_, {x, y, w, 11}, L().panelAlt, 0xF4);
    frame(r_, {x, y, w, 11}, L().border);
    uiText(hoverName_, x + 3, y + 1, edlook::text());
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

void Editor::drawModern() {
    hoverName_.clear();

    // ---------------------------------------------------------------- menu bar
    MVR_PROF_BEGIN(16, "ed:bars");
    fill(r_, {0, 0, uiW(), kMenuH}, L().panel);
    fill(r_, {0, kMenuH - 1, uiW(), 1}, L().border);
    for (int m = 0; m < 5; ++m) {
        const UiRect t = menuTitleRect(m);
        if (m == menuOpen_) fill(r_, t, L().accent);
        else if (t.contains(mouseX_, mouseY_)) fill(r_, t, L().hover);
        uiText(kMenus[m], t.x + 5, 2, m == menuOpen_ ? edlook::accentText() : edlook::text(), BitmapFont::Align::Left, false);
    }
    {
        std::string info = viewer_.worldTitle() + "  " + LevelViewer::stageName(viewer_.stage()) + "  " +
                           (viewer_.styleName().empty() ? std::string("SMB") : viewer_.styleName());
        if (!viewer_.themeName().empty()) info += " " + viewer_.themeName();
        if (dirty_) info += " *";
        uiText(info, uiW() - 42, 2, edlook::textDim(), BitmapFont::Align::Right, false);
    }

    // ---------------------------------------------------------------- toolbar
    fill(r_, {0, kMenuH, uiW(), kToolbarH}, L().bg);
    fill(r_, {0, kMenuH + kToolbarH - 1, uiW(), 1}, L().border);
    {
        int i = 0;
        for (const DockHit& t : layoutTools()) {
            const bool on = commandOn(t.cmd), hover = t.rc.contains(mouseX_, mouseY_);
            if (on) fill(r_, t.rc, L().accent);
            else if (hover) fill(r_, t.rc, L().hover);
            drawToolGlyph(i, t.rc, on);  // tinted: accent text on the chosen tool, else the theme's text
            if (hover) hoverName_ = std::string(kTools[i].label) + "  [" + kTools[i].key + "]";
            ++i;
        }
        uiText(std::to_string(zoom_) + "%", uiW() - 4, kMenuH + 3, edlook::focus(), BitmapFont::Align::Right, false);
        const UiRect tl = themeLabelRect();
        const bool hover = tl.contains(mouseX_, mouseY_);
        edlook::rowBack(r_, tl, false, hover);
        uiText(styleThemeText(), tl.x + 5, kMenuH + 3, edlook::text(), BitmapFont::Align::Left, false);
        if (hover) hoverName_ = "Change style / theme  [T]";
    }

    MVR_PROF_END(16);
    // ---------------------------------------------------------------- panel backgrounds
    const UiRect p = paletteRect();      // left: Objects
    const UiRect d = inspectorRect();    // right: Props / Layers
    const UiRect b = bottomRect();       // bottom: Themes
    fill(r_, p, L().panel);
    fill(r_, {p.x + p.w - 1, p.y, 1, p.h}, L().border);
    fill(r_, d, L().panel);
    fill(r_, {d.x, d.y, 1, d.h}, L().border);
    fill(r_, b, L().bg);
    fill(r_, {b.x, b.y, b.w, 1}, L().border);
    uiText("Objects", p.x + 4, p.y + 2, edlook::text(), BitmapFont::Align::Left, false);
    uiText("Themes", b.x + 4, b.y + 2, edlook::text(), BitmapFont::Align::Left, false);
    uiText(bottomShut_ ? "+" : "-", b.x + b.w - 8, b.y + 2, edlook::textDim(), BitmapFont::Align::Right, false);

    // ---------------------------------------------------------------- panel contents
    MVR_PROF_BEGIN(17, "ed:dock");
    const auto hits = layoutDock();
    const std::vector<ListEntry> list = (dockTab_ == 2 && !dockShut_) ? listEntries() : std::vector<ListEntry>{};
    for (const DockHit& h : hits) {
        const bool hover = h.rc.contains(mouseX_, mouseY_);
        const std::string& c = h.cmd;
        if (c == "shut") {
            if (hover) { fill(r_, h.rc, L().hover); hoverName_ = dockShut_ ? "Open inspector  [Tab]" : "Collapse inspector  [Tab]"; }
            uiText(dockShut_ ? "<" : ">", h.rc.x + h.rc.w / 2, h.rc.y + 2, edlook::text(), BitmapFont::Align::Center, false);
            continue;
        }
        if (c == "btoggle") {
            if (hover) { fill(r_, h.rc, L().hover); hoverName_ = bottomShut_ ? "Open themes" : "Collapse themes"; }
            continue;
        }
        if (c.rfind("dock:", 0) == 0) {
            const int t = c[5] - '0';
            const int cur = dockTab_ == 2 ? 2 : 1;
            if (hover) fill(r_, h.rc, L().hover);
            if (t == cur) fill(r_, {h.rc.x, h.rc.y + h.rc.h - 2, h.rc.w, 2}, L().accent);
            uiText(t == 2 ? "Layers" : "Props", h.rc.x + h.rc.w / 2, h.rc.y + 2,
                       t == cur ? edlook::text() : edlook::textDim(), BitmapFont::Align::Center, false);
            continue;
        }
        if (c == "search") {
            fill(r_, h.rc, L().bg);
            frame(r_, h.rc, searching_ ? L().accent : L().border);
            std::string s = search_.empty() && !searching_ ? std::string("Search objects...") : search_;
            if (searching_ && (ticks_ / 20) % 2) s += "_";
            const int maxC = (h.rc.w - 6) / 8;
            if (static_cast<int>(s.size()) > maxC) s = s.substr(s.size() - static_cast<size_t>(maxC));
            uiText(s, h.rc.x + 3, h.rc.y + 2, search_.empty() && !searching_ ? edlook::textDim() : edlook::text(),
                       BitmapFont::Align::Left, false);
            continue;
        }
        if (c == "label:Objects") continue;  // the panel header already drew it

        // Clip content to its own panel (below the tab row).
        SDL_Rect clip{0, 0, uiW(), uiH()};
        if (p.contains(h.rc.x, h.rc.y)) clip = {p.x, p.y + kPanelTabH, p.w, p.h - kPanelTabH};
        else if (b.contains(h.rc.x, h.rc.y)) clip = {b.x, b.y + kPanelTabH, b.w, b.h - kPanelTabH};
        else if (d.contains(h.rc.x, h.rc.y)) clip = {d.x, d.y + kPanelTabH, d.w, d.h - kPanelTabH};
        SDL_RenderSetClipRect(r_, &clip);

        if (c.rfind("label:", 0) == 0) {
            uiText(c.substr(6), h.rc.x, h.rc.y + 1, edlook::textDim(), BitmapFont::Align::Left, false);
        } else if (c == "pal" || h.tab >= 3) {
            PaletteEntry entry = h.entry;
            size_t nVariants = 1;
            if (h.tab >= 3) {
                const auto vs = shownVariants(h.tab, h.panel, h.button);
                auto it = variant_.find(h.tab * 10000 + h.panel * 100 + h.button);
                entry = vs[static_cast<size_t>(it == variant_.end() ? 0 : std::clamp(it->second, 0, static_cast<int>(vs.size()) - 1))];
                nVariants = vs.size();
            }
            const bool chosen = tool_ == Tool::Draw && entry.type == current_.type;
            fill(r_, {h.rc.x - 1, h.rc.y - 1, 18, 18}, chosen ? L().accent : L().bg);
            if (!drawEntryIcon(entry, h.rc.x, h.rc.y)) frame(r_, h.rc, L().border);
            if (nVariants > 1) fill(r_, {h.rc.x + 13, h.rc.y + 13, 3, 3}, L().marker);
            if (std::find(favs_.begin(), favs_.end(), entry.type) != favs_.end()) fill(r_, {h.rc.x, h.rc.y, 3, 3}, L().marker);
            if (hover) {
                frame(r_, {h.rc.x - 1, h.rc.y - 1, 18, 18}, L().text);
                hoverName_ = std::string(entry.name) + statusNote(entry.type) + (nVariants > 1 ? "  (right-click: next type)" : "");
            }
        } else if (c.rfind("theme:", 0) == 0) {
            const std::string style = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
            const std::string name = c.substr(6);
            const SDL_Rect rc{h.rc.x, h.rc.y, h.rc.w, h.rc.h};
            if (SDL_Texture* tex = previewFor(style, name)) SDL_RenderCopy(r_, tex, nullptr, &rc);
            else fill(r_, h.rc, L().bg);
            if (name == viewer_.themeName()) frame(r_, h.rc, L().accent);
            if (hover) { frame(r_, h.rc, L().text); hoverName_ = "Theme: " + name; }
        } else if (c.rfind("layer:",0) == 0) {
            const int i = std::stoi(c.substr(6)); const bool visible = commandOn(c);
            if (hover) fill(r_,h.rc,L().hover);
            frame(r_,{h.rc.x+2,h.rc.y+2,6,6},visible ? L().accent : L().border);
            if (visible) fill(r_,{h.rc.x+4,h.rc.y+4,2,2},L().text);
            uiText(LevelViewer::sceneLayerNames[static_cast<size_t>(i)],h.rc.x+12,h.rc.y+1,visible?edlook::text():edlook::textDim(),BitmapFont::Align::Left,false);
            if (hover) hoverName_ = "Show / hide this editor layer (play-test shows all layers)";
        } else if (c == "layersreset") {
            if (hover) fill(r_,h.rc,L().hover);
            uiText("Show all layers",h.rc.x+3,h.rc.y+1,edlook::focus(),BitmapFont::Align::Left,false);
        } else if (c.rfind("obj:", 0) == 0) {
            const size_t i = std::stoul(c.substr(4));
            if (i < list.size()) {
                const bool sel = list[i].ref.valid() && list[i].ref == selected_;
                if (sel) fill(r_, h.rc, L().accent);
                else if (hover) fill(r_, h.rc, L().hover);
                uiText(list[i].name, h.rc.x + 2, h.rc.y + 1, sel ? edlook::accentText() : edlook::text(), BitmapFont::Align::Left, false);
                uiText(std::to_string(list[i].tx) + "," + std::to_string(list[i].ty), h.rc.x + h.rc.w - 2, h.rc.y + 1,
                           sel ? edlook::accentText() : edlook::focus(), BitmapFont::Align::Right, false);
            }
        } else {  // a chip: category, stage, toggle, style
            bool on = commandOn(c);
            if (c.rfind("cat:", 0) == 0) on = std::stoi(c.substr(4)) == (tab_ < 2 ? 3 : tab_);
            const bool absent = c.rfind("stage", 0) == 0 && c.size() == 6 && !viewer_.stageExists(c[5] - '0');
            fill(r_, h.rc, on ? L().accent : hover ? L().hover : L().bg);
            std::string text = c == "style" ? "Style: " + (viewer_.styleName().empty() ? std::string("SMB") : viewer_.styleName()) : "";
            if (text.empty()) {  // chips keep their text in the layout order: recompute from the command
                static const std::pair<const char*, const char*> names[] = {
                    {"stage0", "Main"}, {"stage1", "Sub1"}, {"stage2", "Sub2"}, {"stage3", "Sub3"}, {"stage4", "Sub4"},
                    {"locktiles", "Tiles"}, {"lockitems", "Items"}, {"lockobj", "Objects"}, {"hidetiles", "Tiles"},
                    {"hideitems", "Items"}, {"hideobj", "Objects"}, {"grid", "Grid"}, {"boundary", "Boundary"}};
                for (const auto& [id, n] : names) if (c == id) text = n;
                if (c.rfind("cat:", 0) == 0) text = tabLabel(paletteTabs()[static_cast<size_t>(std::stoi(c.substr(4)) - 3)].name);
            }
            uiText(text, h.rc.x + 3, h.rc.y + 2, on ? edlook::accentText() : absent ? edlook::textDim() : edlook::text(), BitmapFont::Align::Left, false);
            if (hover) {
                if (c == "style") hoverName_ = "Pick a style and theme  [Ctrl+T]";
                else if (absent) hoverName_ = "Empty: click to make it";
                else if (c.rfind("cat:", 0) == 0) hoverName_ = text;
            }
        }
        SDL_RenderSetClipRect(r_, nullptr);
    }

    // ---------------------------------------------------------------- inspector: Props rows
    MVR_PROF_END(17);
    MVR_PROF(18, "ed:props");
    if (!dockShut_ && dockTab_ != 2) {  // the selected object's settings, else the stage's
        const UiRect rc = propertyRect();
        const json* o = objectJson(selected_);
        std::string title;
        std::vector<Field> fields;
        int focus = 0;
        if (o) {
            const PaletteEntry* e = paletteEntry(o->value("Type", 0));
            title = e ? e->name : std::to_string(o->value("Type", 0));
            if (!extraSel_.empty()) title += " +" + std::to_string(extraSel_.size());
            fields = objectFields(*o);
            focus = panelFocus_;
        } else {
            title = "Stage: " + LevelViewer::stageName(viewer_.stage());
            fields = settingsFields();
            focus = settingsFocus_;
        }
        const json& data = o ? *o : viewer_.levelData();
        uiText(title, rc.x + 4, rc.y + 4, edlook::focus(), BitmapFont::Align::Left, false);
        const int top = rc.y + 16;
        for (size_t i = 0; i < fields.size(); ++i) {
            const int y = top + static_cast<int>(i) * kRow;
            if (y + kRow > rc.y + rc.h) break;
            const UiRect row{rc.x + 2, y - 1, rc.w - 4, kRow};
            if (static_cast<int>(i) == focus) fill(r_, row, L().hover);
            if (row.contains(mouseX_, mouseY_)) frame(r_, row, L().border);
            std::string v = fieldValue(fields[i], data);
            const bool arrows = (fields[i].kind != Field::Text && fields[i].kind != Field::Music) || !fields[i].options.empty();
            const int room = rc.w - 16 - uiTextW(fields[i].label) - (arrows ? uiTextW("<>") : 0);
            if (uiTextW(v) > room) {
                while (!v.empty() && uiTextW(v + "~") > room) v.pop_back();
                v += "~";
            }
            if (arrows) v = "<" + v + ">";
            uiText(fields[i].label, rc.x + 5, y, edlook::textDim(), BitmapFont::Align::Left, false);
            uiText(v, rc.x + rc.w - 5, y, edlook::text(), BitmapFont::Align::Right, false);
        }
        if (fields.empty()) uiText("No settings", rc.x + 5, top, edlook::textDim(), BitmapFont::Align::Left, false);
    }

    // ---------------------------------------------------------------- open drop-down (on top)
    if (menuOpen_ >= 0) {
        const UiRect drop = menuDropRect(menuOpen_);
        fill(r_, drop, L().panel);
        frame(r_, drop, L().border);
        const auto& items = kMenuItems[menuOpen_];
        for (size_t i = 0; i < items.size(); ++i) {
            const int y = drop.y + 2 + static_cast<int>(i) * kRow;
            const UiRect row{drop.x + 1, y, drop.w - 2, kRow};
            const bool rowOn = row.contains(mouseX_, mouseY_);
            if (rowOn) fill(r_, row, L().accent);
            if (commandOn(items[i].id)) uiText("*", drop.x + 4, y + 2, rowOn ? edlook::accentText() : edlook::focus(), BitmapFont::Align::Left, false);
            uiText(items[i].label, drop.x + 12, y + 2, rowOn ? edlook::accentText() : edlook::text(), BitmapFont::Align::Left, false);
            uiText(items[i].key, drop.x + drop.w - 5, y + 2, rowOn ? edlook::accentText() : edlook::textDim(), BitmapFont::Align::Right, false);
        }
    }
}

}  // namespace mvr
