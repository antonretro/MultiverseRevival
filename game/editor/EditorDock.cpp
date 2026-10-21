// The editor's modern layout (ours, Adobe / Mario Maker style): menu bar, tool strip and a right dock with Objects |
// Props | Layers tabs, drawn at the editor UI scale (ScreenLayout::editorUi) so it stays small and sharp at the
// window's resolution in the game's own font. The classic ribbon (Editor.cpp) stays as View > Classic layout.
// Everything here drives the same editor actions as the ribbon (command(), shownVariants(), handlePanelEvent()).
#include <SDL.h>
#include "engine/platform/Vfs.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include "engine/platform/Screen.h"
#include "game/editor/Editor.h"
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

// Colours (ours): dark neutral panels, one blue accent.
constexpr uint32_t kPanel = 0x2A2E37, kPanelDark = 0x1C1F25, kLine = 0x3E4452, kAccent = 0x4C8DFF, kHover = 0x3A404D;
void fill(SDL_Renderer* r, UiRect rc, uint32_t rgb, uint8_t a = 0xFF) {
    SDL_SetRenderDrawColor(r, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, a);
    const SDL_Rect s{rc.x, rc.y, rc.w, rc.h};
    SDL_RenderFillRect(r, &s);
}
void frame(SDL_Renderer* r, UiRect rc, uint32_t rgb) {
    SDL_SetRenderDrawColor(r, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 0xFF);
    const SDL_Rect s{rc.x, rc.y, rc.w, rc.h};
    SDL_RenderDrawRect(r, &s);
}
void line(SDL_Renderer* r, int x0, int y0, int x1, int y1) { SDL_RenderDrawLine(r, x0, y0, x1, y1); }
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

const char* const kMenus[] = {"File", "Edit", "View", "Stage", "Play"};
struct DockItem { const char* id; const char* label; const char* key; };
const std::vector<DockItem> kMenuItems[] = {
    {{"new", "New", "Ctrl+N"}, {"open", "Open...", "Ctrl+O"}, {"save", "Save", "Ctrl+S"},
     {"saveas", "Save as...", "Ctrl+Shift+S"}, {"manage", "Manage...", ""}, {"exit", "Exit editor", "Esc"}},
    {{"undo", "Undo", "Ctrl+Z"}, {"redo", "Redo", "Ctrl+Y"}, {"cut", "Cut", "Ctrl+X"}, {"copy", "Copy", "Ctrl+C"},
     {"paste", "Paste", "Ctrl+V"}, {"delete", "Delete", "Del"}, {"objects", "Find object...", "Ctrl+F"},
     {"textedit", "Edit text", "F2"}},
    {{"grid", "Grid", "G"}, {"zoomin", "Zoom in", "="}, {"zoomout", "Zoom out", "-"}, {"zoom100", "Zoom 100%", "Ctrl+0"},
     {"boundary", "Boundary", ""}, {"trail", "Test trail", ""}, {"inputs", "Test inputs", ""},
     {"hidetiles", "Hide tiles", ""}, {"hideitems", "Hide items", ""}, {"hideobj", "Hide objects", ""},
     {"uismall", "UI scale: Small", ""}, {"uimed", "UI scale: Medium", ""}, {"uilarge", "UI scale: Large", ""},
     {"recent", "Recent row", ""}, {"unfinished", "Show unfinished objects", ""}, {"collapse", "Collapse panel", "Tab"}, {"classic", "Classic layout", ""}},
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
                       {"zoomin", "Zoom in", "="}, {"zoomout", "Zoom out", "-"}};
const char* const kDockTabs[] = {"Objects", "Props", "Layers"};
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
        if (j.contains("Favourites")) favs_ = j["Favourites"].get<std::vector<int>>();
        if (j.contains("Recent")) recent_ = j["Recent"].get<std::vector<int>>();
        showRecent_ = j.value("ShowRecent", false);
        showUnfinished_ = j.value("ShowUnfinished", false);
        recentNext_ = j.value("RecentNext", 0);
    } catch (const std::exception&) {
    }
    if (!classic_) tab_ = 3;  // the first palette category
}

void Editor::saveUiPrefs() const {
    try {
        fs::create_directories(saveDir_);
        std::ofstream(fs::path(saveDir_) / "editor_ui.json")
            << json{{"Version", 2}, {"Classic", classic_}, {"Scale", uiScale_}, {"Collapsed", dockShut_}, {"Favourites", favs_}, {"Recent", recent_},
                  {"ShowRecent", showRecent_}, {"ShowUnfinished", showUnfinished_}, {"RecentNext", recentNext_}}.dump(1);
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
    return (id == "select" && tool_ == Tool::Select) || (id == "draw" && tool_ == Tool::Draw) ||
           (id == "erase" && tool_ == Tool::Erase) || (id == "fill" && tool_ == Tool::Fill) ||
           (id == "playbot" && tool_ == Tool::PlayBot) || (id == "pick" && tool_ == Tool::Pick) ||
           (id == "pan" && tool_ == Tool::Pan) || (id == "locktiles" && lockTiles_) || (id == "lockitems" && lockItems_) ||
           (id == "lockobj" && lockObjects_) || (id == "hidetiles" && hideTiles_) || (id == "hideitems" && hideItems_) ||
           (id == "hideobj" && hideObjects_) || (id == "grid" && grid_) || (id == "inputs" && showInputs_) ||
           (id == "trail" && showTrail_) || (id == "boundary" && showBoundary_) ||
           (id == "uismall" && uiScale_ == 1) || (id == "uimed" && uiScale_ == 2) || (id == "uilarge" && uiScale_ == 3) ||
           (id == "recent" && showRecent_) || (id == "unfinished" && showUnfinished_) || (id == "collapse" && dockShut_) || (id == "classic" && classic_) ||
           (id.rfind("stage", 0) == 0 && id.size() == 6 && id[5] - '0' == viewer_.stage());
}

void Editor::modernCommand(const std::string& id) {
    if (id == "cut") { pushUndo(); copySelection(true); }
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
    else if (id == "unfinished") {
        showUnfinished_ = !showUnfinished_;
        saveUiPrefs();
        toast(showUnfinished_ ? "Unfinished objects can be placed (testing)" : "Unfinished objects are greyed out");
    }
    else if (id == "classic") setClassicLayout(!classic_);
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
    for (int m = 0; m < menu; ++m) x += skin_.font().textWidth(kMenus[m]) + 10;
    return {x, 0, skin_.font().textWidth(kMenus[menu]) + 10, kMenuH};
}

std::vector<Editor::MenuItem> Editor::menuItems(int menu) const {
    std::vector<MenuItem> out;
    for (const DockItem& i : kMenuItems[menu]) out.push_back({i.id, i.label, i.key});
    return out;
}

UiRect Editor::menuDropRect(int menu) const {
    int w = 60;
    for (const DockItem& i : kMenuItems[menu])
        w = std::max(w, skin_.font().textWidth(i.label) + skin_.font().textWidth(i.key) + 30);
    const UiRect t = menuTitleRect(menu);
    return {t.x, kMenuH, w, static_cast<int>(kMenuItems[menu].size()) * kRow + 4};
}

UiRect Editor::dockRect() const {
    const int w = dockShut_ ? kDockShutW : kDockW;
    return {uiW() - w, kMenuH, w, canvasBottom() - kMenuH};
}

std::vector<Editor::DockHit> Editor::layoutTools() const {
    std::vector<DockHit> out;
    int y = kMenuH + 2;
    for (const DockItem& t : kTools) {
        DockHit h;
        h.rc = {1, y, 16, 16};
        h.cmd = t.id;
        out.push_back(h);
        y += t.id == std::string("playbot") ? 22 : 18;  // a gap before the zoom buttons
    }
    return out;
}

// Every clickable (and every heading, cmd "label:...") of the open dock tab, in UI units, scrolled.
std::vector<Editor::DockHit> Editor::layoutDock() const {
    std::vector<DockHit> out;
    const UiRect d = dockRect();
    auto add = [&](UiRect rc, std::string cmd) {
        DockHit h;
        h.rc = rc;
        h.cmd = std::move(cmd);
        out.push_back(h);
    };
    if (dockShut_) { add({d.x, d.y, d.w, kDockTabH}, "shut"); return out; }
    int tx = d.x;
    for (int t = 0; t < 3; ++t) {
        const int w = (d.w - kDockShutW) / 3;
        add({tx, d.y, w, kDockTabH}, "dock:" + std::to_string(t));
        tx += w;
    }
    add({d.x + d.w - kDockShutW, d.y, kDockShutW, kDockTabH}, "shut");
    if (dockTab_ == 1) return out;  // Props: rows (handlePanelEvent)

    const int top = d.y + kDockTabH + 3, x0 = d.x + 4, x1 = d.x + d.w - 4;
    const int scroll = dockTab_ == 0 ? dockScroll_ : layerScroll_;
    int y = top - scroll;
    const auto& tabs = paletteTabs();
    auto label = [&](const std::string& s) {
        add({x0, y, x1 - x0, 9}, "label:" + s);
        y += 11;
    };
    auto chips = [&](const std::vector<std::pair<std::string, std::string>>& list) {  // {text, cmd}
        int x = x0;
        for (const auto& [text, cmd] : list) {
            const int w = skin_.font().textWidth(text) + 6;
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

    if (dockTab_ == 0) {
        add({x0, top, x1 - x0, 12}, "search");  // fixed above the scrolled part
        y = top + 15 - scroll;
        std::vector<std::pair<std::string, std::string>> cats;
        for (int t = 3; t < static_cast<int>(tabs.size()) + 3; ++t) cats.push_back({tabs[static_cast<size_t>(t - 3)].name, "cat:" + std::to_string(t)});
        cats.push_back({"Themes", "cat:2"});
        chips(cats);
        if (!search_.empty()) {
            label("Results");
            std::vector<int> found;
            const std::string q = lower(search_);
            const StyleRules& rules = viewer_.styleRules();
            for (const auto& tab : tabs)
                for (const auto& p : tab.panels)
                    for (const auto& b : p.buttons)
                        for (const auto& v : b.variants)
                            if (v.type < 60000 && rules.allows(v.type) && lower(v.name).find(q) != std::string::npos &&
                                std::find(found.begin(), found.end(), v.type) == found.end())
                                found.push_back(v.type);
            if (found.empty()) label("(nothing)");
            grid(entryCells(found));
        }
        if (showRecent_) {  // one fixed row (9 slots), reserved even while empty, so the grid below never shifts
            label("Recent");
            const int y0 = y;
            grid(entryCells(recent_));
            y = y0 + kCell + 3;
        }
        label("Favourites");
        if (favs_.empty()) { label("(middle-click to pin)"); y += 2; }
        grid(entryCells(favs_));
        const int cat = tab_ < 2 ? 3 : tab_;
        if (cat == 2) {  // Themes: the style picker, then a picture per theme of the open style
            label("Themes");
            const std::string sel = "Style: " + (viewer_.styleName().empty() ? std::string("SMB") : viewer_.styleName());
            add({x0, y, skin_.font().textWidth(sel) + 6, 11}, "style");
            y += 14;
            int x = x0;
            for (const std::string& th : viewer_.themeNames()) {
                if (x + kThemeBtnW > x1) { x = x0; y += 20; }
                add({x, y, kThemeBtnW, 18}, "theme:" + th);
                x += kThemeBtnW + 2;
            }
            y += 20;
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
    } else {  // Layers
        label("Stages");
        std::vector<std::pair<std::string, std::string>> st{{"Main", "stage0"}};
        for (int i = 1; i <= 4; ++i) st.push_back({"Sub" + std::to_string(i), "stage" + std::to_string(i)});
        chips(st);
        label("Lock");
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
    }
    // Only what is inside the scrolled area can be hit (the tab row and search box stay).
    const int clipTop = dockTab_ == 0 ? top + 15 : top;
    out.erase(std::remove_if(out.begin(), out.end(),
                             [&](const DockHit& h) {
                                 const bool fixed = h.cmd.rfind("dock:", 0) == 0 || h.cmd == "shut" || h.cmd == "search";
                                 return !fixed && (h.rc.y < clipTop || h.rc.y + h.rc.h > d.y + d.h);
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
    if (off) fill(r_, {x, y, 16, 16}, 0x1C1F25, 0x70);  // greyed: not in the game yet
    else if (e.type >= 1000 && objectStatus(e.type) == ObjectStatus::Partial) fill(r_, {x, y + 13, 3, 3}, 0xFF8C1A);  // partly built
    else if (unfinished(e.type)) fill(r_, {x, y + 13, 3, 3}, 0xE04040);  // unfinished, placeable for testing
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
            if (mouseY_ < kMenuH || (mouseX_ < kToolW && mouseY_ < canvasBottom())) return true;
            if (!dockRect().contains(mouseX_, mouseY_)) return false;
            if (dockTab_ == 0) dockScroll_ = std::max(0, dockScroll_ - e.wheel.y * kCell);
            else if (dockTab_ == 2) layerScroll_ = std::max(0, layerScroll_ - e.wheel.y * kListRow * 3);
            return true;
        }
        case SDL_MOUSEBUTTONDOWN: break;
        case SDL_KEYDOWN:
            // Arrow keys work the stage settings in Props while the mouse is over them (objects: Editor::handleEvent).
            if (dockTab_ == 1 && !dockShut_ && !selected_.valid() && propertyRect().contains(mouseX_, mouseY_))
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
    if (x < kToolW && y < canvasBottom()) {
        for (const DockHit& t : layoutTools())
            if (t.rc.contains(x, y)) modernCommand(t.cmd);
        return true;
    }
    if (!dockRect().contains(x, y)) return false;
    const bool pin = button == SDL_BUTTON_MIDDLE || (SDL_GetModState() & KMOD_CTRL) != 0;
    for (const DockHit& h : layoutDock()) {
        if (!h.rc.contains(x, y)) continue;
        const std::string& c = h.cmd;
        if (c.rfind("dock:", 0) == 0) dockTab_ = c[5] - '0';
        else if (c == "shut") { dockShut_ = !dockShut_; saveUiPrefs(); }
        else if (c == "search") { searching_ = true; SDL_StartTextInput(); }
        else if (c.rfind("cat:", 0) == 0) { tab_ = std::stoi(c.substr(4)); dockScroll_ = 0; }
        else if (c == "pal") {
            if (pin) toggleFavourite(h.entry.type);
            else armEntry(h.entry, true);
        } else if (h.tab >= 3) {
            if (pin) {
                const auto vs = shownVariants(h.tab, h.panel, h.button);
                auto it = variant_.find(h.tab * 10000 + h.panel * 100 + h.button);
                const int vi = it == variant_.end() ? 0 : std::clamp(it->second, 0, static_cast<int>(vs.size()) - 1);
                toggleFavourite(vs[static_cast<size_t>(vi)].type);
            } else {
                pickVariant(h, button);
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
    if (dockTab_ == 1 && !dockShut_) {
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
    SDL_SetRenderDrawColor(r_, 0xFF, 0xFF, 0xFF, on ? 0xFF : 0xD0);
    const int x = rc.x, y = rc.y;
    switch (i) {
        case 0:  // select: an arrow
            for (int k = 0; k < 8; ++k) line(r_, x + 4, y + 3 + k, x + 4 + k * 6 / 8, y + 3 + k);
            line(r_, x + 7, y + 10, x + 10, y + 13);
            line(r_, x + 8, y + 10, x + 11, y + 13);
            break;
        case 1:  // draw: a pencil
            for (int k = 0; k < 3; ++k) line(r_, x + 4 + k, y + 13, x + 12 + k, y + 5 - 0);
            line(r_, x + 3, y + 13, x + 4, y + 13);
            break;
        case 2:  // eraser
            frame(r_, {x + 3, y + 6, 10, 6}, 0xFFFFFF);
            fill(r_, {x + 3, y + 6, 4, 6}, 0xFFFFFF);
            break;
        case 3:  // fill: a bucket and a drop
            frame(r_, {x + 3, y + 5, 8, 8}, 0xFFFFFF);
            fill(r_, {x + 4, y + 9, 6, 3}, 0xFFFFFF);
            fill(r_, {x + 12, y + 9, 2, 3}, 0xFFFFFF);
            break;
        case 4:  // pick: an eyedropper
            line(r_, x + 3, y + 13, x + 10, y + 6);
            line(r_, x + 4, y + 13, x + 11, y + 6);
            fill(r_, {x + 10, y + 3, 4, 4}, 0xFFFFFF);
            break;
        case 5:  // hand
            for (int k = 0; k < 4; ++k) line(r_, x + 4 + k * 2, y + 3 + (k == 0 || k == 3), x + 4 + k * 2, y + 8);
            fill(r_, {x + 4, y + 8, 8, 5}, 0xFFFFFF);
            break;
        case 6:  // test start: a flag
            line(r_, x + 4, y + 3, x + 4, y + 13);
            fill(r_, {x + 5, y + 3, 7, 5}, 0x30D060);
            break;
        default: {  // zoom + / -
            frame(r_, {x + 3, y + 3, 8, 8}, 0xFFFFFF);
            line(r_, x + 10, y + 10, x + 13, y + 13);
            line(r_, x + 5, y + 7, x + 9, y + 7);
            if (i == 7) line(r_, x + 7, y + 5, x + 7, y + 9);
            break;
        }
    }
}

void Editor::drawTooltip() {
    if (hoverName_.empty() || menuOpen_ >= 0) return;
    if (mouseX_ >= canvasLeft() && mouseX_ < canvasRight() && mouseY_ >= canvasTop() && mouseY_ < canvasBottom()) return;
    const int w = skin_.font().textWidth(hoverName_) + 6;
    int x = mouseX_ + 10, y = mouseY_ + 12;
    if (x + w > uiW()) x = std::max(0, mouseX_ - w - 4);
    if (y + 11 > uiH()) y = mouseY_ - 14;
    fill(r_, {x, y, w, 11}, 0x000000, 0xE8);
    frame(r_, {x, y, w, 11}, kLine);
    skin_.text(r_, hoverName_, x + 3, y + 2, UiColor::Text, BitmapFont::Align::Left, false);
}

void Editor::drawModern() {
    hoverName_.clear();
    const auto& f = skin_.font();
    // --- menu bar ---
    fill(r_, {0, 0, uiW(), kMenuH}, kPanel);
    fill(r_, {0, kMenuH - 1, uiW(), 1}, kLine);
    for (int m = 0; m < 5; ++m) {
        const UiRect t = menuTitleRect(m);
        if (m == menuOpen_) fill(r_, t, kAccent);
        else if (t.contains(mouseX_, mouseY_)) fill(r_, t, kHover);
        skin_.text(r_, kMenus[m], t.x + 5, 2, UiColor::Text, BitmapFont::Align::Left, false);
    }
    {
        std::string info = viewer_.worldName() + "  " + LevelViewer::stageName(viewer_.stage()) + "  " +
                           (viewer_.styleName().empty() ? std::string("SMB") : viewer_.styleName());
        if (!viewer_.themeName().empty()) info += " " + viewer_.themeName();
        if (dirty_) info += " *";
        skin_.text(r_, info, uiW() - 4, 2, UiColor::TextDisabled, BitmapFont::Align::Right, false);
    }
    // --- tool strip ---
    fill(r_, {0, kMenuH, kToolW, canvasBottom() - kMenuH}, kPanel);
    fill(r_, {kToolW - 1, kMenuH, 1, canvasBottom() - kMenuH}, kLine);
    {
        int i = 0;
        for (const DockHit& t : layoutTools()) {
            const bool on = commandOn(t.cmd), hover = t.rc.contains(mouseX_, mouseY_);
            if (on) fill(r_, t.rc, kAccent);
            else if (hover) fill(r_, t.rc, kHover);
            drawToolGlyph(i, t.rc, on);
            if (hover) hoverName_ = std::string(kTools[i].label) + "  [" + kTools[i].key + "]";
            ++i;
        }
    }
    // --- dock ---
    const UiRect d = dockRect();
    fill(r_, d, kPanel);
    fill(r_, {d.x, d.y, 1, d.h}, kLine);
    const auto hits = layoutDock();
    const std::vector<ListEntry> list = dockTab_ == 2 && !dockShut_ ? listEntries() : std::vector<ListEntry>{};
    const SDL_Rect clip{d.x, d.y + kDockTabH, d.w, d.h - kDockTabH};
    for (const DockHit& h : hits) {
        const bool hover = h.rc.contains(mouseX_, mouseY_);
        const std::string& c = h.cmd;
        if (c == "shut") {
            if (hover) { fill(r_, h.rc, kHover); hoverName_ = dockShut_ ? "Open panel  [Tab]" : "Collapse panel  [Tab]"; }
            skin_.text(r_, dockShut_ ? "<" : ">", h.rc.x + h.rc.w / 2, h.rc.y + 2, UiColor::Text, BitmapFont::Align::Center, false);
            continue;
        }
        if (c.rfind("dock:", 0) == 0) {
            const int t = c[5] - '0';
            if (hover) fill(r_, h.rc, kHover);
            if (t == dockTab_) fill(r_, {h.rc.x, h.rc.y + h.rc.h - 2, h.rc.w, 2}, kAccent);
            skin_.text(r_, kDockTabs[t], h.rc.x + h.rc.w / 2, h.rc.y + 2, t == dockTab_ ? UiColor::Text : UiColor::TextDisabled,
                       BitmapFont::Align::Center, false);
            continue;
        }
        if (c == "search") {
            fill(r_, h.rc, kPanelDark);
            frame(r_, h.rc, searching_ ? kAccent : kLine);
            std::string s = search_.empty() && !searching_ ? std::string("Search objects...") : search_;
            if (searching_ && (ticks_ / 20) % 2) s += "_";
            const int maxC = (h.rc.w - 6) / 8;
            if (static_cast<int>(s.size()) > maxC) s = s.substr(s.size() - static_cast<size_t>(maxC));
            skin_.text(r_, s, h.rc.x + 3, h.rc.y + 2, search_.empty() && !searching_ ? UiColor::TextDisabled : UiColor::Text,
                       BitmapFont::Align::Left, false);
            continue;
        }
        SDL_RenderSetClipRect(r_, &clip);
        if (c.rfind("label:", 0) == 0) {
            skin_.text(r_, c.substr(6), h.rc.x, h.rc.y + 1, UiColor::TextDisabled, BitmapFont::Align::Left, false);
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
            fill(r_, {h.rc.x - 1, h.rc.y - 1, 18, 18}, chosen ? kAccent : kPanelDark);
            if (!drawEntryIcon(entry, h.rc.x, h.rc.y)) frame(r_, h.rc, 0x808080);
            if (nVariants > 1) fill(r_, {h.rc.x + 13, h.rc.y + 13, 3, 3}, 0xFFD800);  // more types: right-click
            if (std::find(favs_.begin(), favs_.end(), entry.type) != favs_.end()) fill(r_, {h.rc.x, h.rc.y, 3, 3}, 0xFFD800);
            if (hover) {
                frame(r_, {h.rc.x - 1, h.rc.y - 1, 18, 18}, 0xFFFFFF);
                hoverName_ = std::string(entry.name) + statusNote(entry.type) + (nVariants > 1 ? "  (right-click: next type)" : "");
            }
        } else if (c.rfind("theme:", 0) == 0) {
            const std::string style = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
            const std::string name = c.substr(6);
            const SDL_Rect rc{h.rc.x, h.rc.y, h.rc.w, h.rc.h};
            if (SDL_Texture* tex = previewFor(style, name)) SDL_RenderCopy(r_, tex, nullptr, &rc);
            else fill(r_, h.rc, kPanelDark);
            if (name == viewer_.themeName()) frame(r_, h.rc, kAccent);
            if (hover) { frame(r_, h.rc, 0xFFFFFF); hoverName_ = "Theme: " + name; }
        } else if (c.rfind("obj:", 0) == 0) {
            const size_t i = std::stoul(c.substr(4));
            if (i < list.size()) {
                const bool sel = list[i].ref.valid() && list[i].ref == selected_;
                if (sel) fill(r_, h.rc, kAccent);
                else if (hover) fill(r_, h.rc, kHover);
                skin_.text(r_, list[i].name, h.rc.x + 2, h.rc.y + 1, UiColor::Text, BitmapFont::Align::Left, false);
                skin_.text(r_, std::to_string(list[i].tx) + "," + std::to_string(list[i].ty), h.rc.x + h.rc.w - 2, h.rc.y + 1,
                           UiColor::TextDisabled, BitmapFont::Align::Right, false);
            }
        } else {  // a chip: category, stage, toggle, style
            bool on = commandOn(c);
            if (c.rfind("cat:", 0) == 0) on = std::stoi(c.substr(4)) == (tab_ < 2 ? 3 : tab_);
            const bool absent = c.rfind("stage", 0) == 0 && c.size() == 6 && !viewer_.stageExists(c[5] - '0');
            fill(r_, h.rc, on ? kAccent : hover ? kHover : kPanelDark);
            std::string text = c == "style" ? "Style: " + (viewer_.styleName().empty() ? std::string("SMB") : viewer_.styleName()) : "";
            if (text.empty()) {  // chips keep their text in the layout order: recompute from the command
                static const std::pair<const char*, const char*> names[] = {
                    {"stage0", "Main"}, {"stage1", "Sub1"}, {"stage2", "Sub2"}, {"stage3", "Sub3"}, {"stage4", "Sub4"},
                    {"locktiles", "Tiles"}, {"lockitems", "Items"}, {"lockobj", "Objects"}, {"hidetiles", "Tiles"},
                    {"hideitems", "Items"}, {"hideobj", "Objects"}, {"grid", "Grid"}, {"boundary", "Boundary"}};
                for (const auto& [id, n] : names) if (c == id) text = n;
                if (c.rfind("cat:", 0) == 0) {
                    const int t = std::stoi(c.substr(4));
                    text = t == 2 ? "Themes" : paletteTabs()[static_cast<size_t>(t - 3)].name;
                }
            }
            skin_.text(r_, text, h.rc.x + 3, h.rc.y + 2, absent ? UiColor::TextDisabled : UiColor::Text, BitmapFont::Align::Left, false);
            if (hover) {
                if (c == "style") hoverName_ = "Pick a style and theme  [Ctrl+T]";
                else if (absent) hoverName_ = "Empty: click to make it";
                else if (c.rfind("cat:", 0) == 0) hoverName_ = text;
            }
        }
        SDL_RenderSetClipRect(r_, nullptr);
    }
    if (!dockShut_ && dockTab_ == 1) {  // Props: the selected object's settings, else the stage's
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
        skin_.text(r_, title, rc.x + 4, rc.y + 4, UiColor::TextFocus, BitmapFont::Align::Left, false);
        const int top = rc.y + 16;
        for (size_t i = 0; i < fields.size(); ++i) {
            const int y = top + static_cast<int>(i) * kRow;
            if (y + kRow > rc.y + rc.h) break;
            const UiRect row{rc.x + 2, y - 1, rc.w - 4, kRow};
            if (static_cast<int>(i) == focus) fill(r_, row, kHover);
            if (row.contains(mouseX_, mouseY_)) frame(r_, row, kLine);
            std::string v = fieldValue(fields[i], data);
            const bool arrows = fields[i].kind != Field::Text || !fields[i].options.empty();
            const int room = rc.w - 16 - f.textWidth(fields[i].label) - (arrows ? f.textWidth("<>") : 0);
            if (f.textWidth(v) > room) {
                while (!v.empty() && f.textWidth(v + "~") > room) v.pop_back();
                v += "~";
            }
            if (arrows) v = "<" + v + ">";
            skin_.text(r_, fields[i].label, rc.x + 5, y, UiColor::TextDisabled, BitmapFont::Align::Left, false);
            skin_.text(r_, v, rc.x + rc.w - 5, y, UiColor::Text, BitmapFont::Align::Right, false);
        }
        if (fields.empty()) skin_.text(r_, "No settings", rc.x + 5, top, UiColor::TextDisabled, BitmapFont::Align::Left, false);
    }
    // --- open drop-down (on top) ---
    if (menuOpen_ >= 0) {
        const UiRect drop = menuDropRect(menuOpen_);
        fill(r_, drop, kPanel);
        frame(r_, drop, kLine);
        const auto& items = kMenuItems[menuOpen_];
        for (size_t i = 0; i < items.size(); ++i) {
            const int y = drop.y + 2 + static_cast<int>(i) * kRow;
            const UiRect row{drop.x + 1, y, drop.w - 2, kRow};
            if (row.contains(mouseX_, mouseY_)) fill(r_, row, kAccent);
            if (commandOn(items[i].id)) skin_.text(r_, "*", drop.x + 4, y + 2, UiColor::TextFocus, BitmapFont::Align::Left, false);
            skin_.text(r_, items[i].label, drop.x + 12, y + 2, UiColor::Text, BitmapFont::Align::Left, false);
            skin_.text(r_, items[i].key, drop.x + drop.w - 5, y + 2, UiColor::TextDisabled, BitmapFont::Align::Right, false);
        }
    }
}

}  // namespace mvr
