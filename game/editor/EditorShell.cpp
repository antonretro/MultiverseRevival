// The level editor's shell (1.0 list D7 / D7b, ours): rebuilt from scratch on the D1 UI kit (engine/ui/Kit.h) per
// docs/ui_design_system.md sections 11.9, 14, 15 and 17 and the mockup site/mockups/editor.html.
//
//   title bar   brand, File / Edit / View / Stage / Play / Window menus, the document tab, Undo / Redo, Play from
//               here, the layout switch (Simple / Pro / Classic) and Find anything (Ctrl+K)
//   dock        panels (Palette, Properties, Layers, Objects, Minimap, History) in a tree of splits and tab groups
//               around the canvas (game/editor/shell/DockLayout.h): drag a tab to any edge, onto another group (tab
//               them together), or away (float); drag splitters to resize; the chevron collapses; double-click a
//               header to float / dock. Saved in MyLevels/editor_ui.json ("Dock").
//   canvas      the level; a floating tool rail (Simple) or a fixed one (Pro), the Mario Maker hotbar across the top,
//               a trash bin bottom-left, zoom and snap chips bottom-right, toasts with Undo
//   status bar  Main / Sub 1-4 stage tabs, tool, cursor tile, selection, style / theme, zoom
//
// Everything is in the editor's UI units (ScreenLayout::editorUi: about 360 lines tall at Medium, so one unit is two
// mockup pixels at 720p). The editor's actions (command(), armEntry(), handlePanelEvent() ...) are unchanged: only the
// shell and the feel are new. Platform layouts (planned, docs/editor_shell.md): the 3DS bottom screen and the Wii U
// GamePad get the hotbar + inventory + a touch canvas (D17); Android tablets the same with bottom sheets (D18).
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include "engine/assets/LevelFormat.h"
#include <filesystem>
#include <fstream>
#include "engine/audio/Audio.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "game/editor/Editor.h"

#include "game/editor/EditorRuler.h"
#include "engine/assets/Level.h"
#include "game/editor/EditorLook.h"

namespace mvr {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {
constexpr int T = 16;
constexpr int kTitleH = 16;   // 32 px at Medium
constexpr int kTop = 16 + 13 + 46;  // title bar + ribbon tabs + ribbon body (EditorRibbon.cpp)
constexpr int kSbarH = 12;    // 24 px
constexpr int kRailW = 22;    // 44 px
constexpr int kSlot = 28;     // hotbar slot, 56 px
constexpr int kSlotGap = 3;
constexpr int kPalCell = 22;  // palette grid cell (44 px)
constexpr int kRow = 11;      // property rows (handlePanelEvent's pitch)
constexpr int kListRow = 10;
constexpr float kTxt = 6.0f, kSmall = 5.5f, kTiny = 5.0f;
int uiW() { return screenLayout().uiW; }
int uiH() { return screenLayout().uiH; }
kit::FRect F(UiRect r) { return {static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w), static_cast<float>(r.h)}; }
UiRect U(dock::Rect r) { return {r.x, r.y, r.w, r.h}; }
const kit::Look& K() { return kit::look(); }
uint32_t hashId(const std::string& s) {
    uint32_t h = 2166136261u;
    for (char c : s) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    return h;
}
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
bool usesTiles(const std::string& group) { return group == "MapObject"; }  // as in Editor.cpp
kit::Icon panelIcon(dock::Panel p) {
    switch (p) {
        case dock::Panel::Palette: return kit::Icon::Build;
        case dock::Panel::Properties: return kit::Icon::Gear;
        case dock::Panel::Layers: return kit::Icon::Eye;
        case dock::Panel::Objects: return kit::Icon::Search;
        case dock::Panel::Minimap: return kit::Icon::Picture;
        case dock::Panel::History: return kit::Icon::Undo;
        default: return kit::Icon::None;
    }
}
int tw(const std::string& s, float size = kTxt) { return static_cast<int>(std::ceil(kit::textW(s, size))); }
void sfx(UiSfx s) {
    if (const char* n = kit::soundName(s); n && *n) playSE(n);
}

const char* const kMenus[] = {"File", "Edit", "View", "Stage", "Play", "Window"};
// Tool rail, top to bottom: {id, label, key, drawToolGlyph index}
struct RailTool { const char* id; const char* label; const char* key; int glyph; };
const RailTool kRail[] = {{"draw", "Paint", "B", 1},          {"select", "Select / box", "V", 0}, {"erase", "Eraser", "X", 2},
                          {"fill", "Fill", "F", 3},           {"pick", "Eyedropper", "I, Alt+click", 4},
                          {"pan", "Hand", "H, Space+drag", 5}, {"playbot", "Test start point", "", 6}};
const char* const kLayoutNames[] = {"Simple", "Pro", "Original"};
}  // namespace

// ================================================================ geometry

UiRect Editor::titleRect() const { return {0, 0, uiW(), kTitleH}; }
UiRect Editor::statusRect() const { return {0, uiH() - kSbarH, uiW(), kSbarH}; }

dock::Rect Editor::shellArea() const {
    return {0, kTop, std::max(1, uiW()), std::max(1, uiH() - kTop - kSbarH)};
}

void Editor::shellRelayout() const {
    if (!dock_) return;
    dock_->layout(shellArea());
    dockW_ = uiW();
    dockH_ = uiH();
    dockDirty_ = false;
}

UiRect Editor::canvasRect() const {
    if (!dock_) return {0, kTop, uiW(), uiH() - kTop - kSbarH};
    shellRelayout();
    return U(dock_->canvas());
}

UiRect Editor::hotbarRect() const {
    if (!hotbarOn_) return {};
    const UiRect c = canvasRect();
    const int n = hotbar_.shown();
    const int w = 6 + n * (kSlot + kSlotGap) + 6 + kSlot + 4 + 6;  // slots, gap, Inventory, bar dots
    return {c.x + (c.w - w) / 2, c.y + 4, w, kSlot + 15};
}

UiRect Editor::hotbarSlotRect(int i) const {
    const UiRect b = hotbarRect();
    return {b.x + 6 + i * (kSlot + kSlotGap), b.y + 4, kSlot, kSlot};
}

UiRect Editor::hotbarInvRect() const {
    const UiRect b = hotbarRect();
    return {b.x + 6 + hotbar_.shown() * (kSlot + kSlotGap) + 4, b.y + 4, kSlot, kSlot};
}

bool Editor::shellCovers(int x, int y) const {
    if (!modern()) return false;
    if (y < kTop || statusRect().contains(x, y)) return true;
    if (ribbonDrop_ >= 0 || propDrop_.open) return true;
    if (hotbarOn_ && hotbarRect().contains(x, y)) return true;
    if (pop_.open && popoverRect().contains(x, y)) return true;
    if (!canvasRect().contains(x, y)) return true;
    for (const dock::Node* g : dock_->groups())
        if (dock_->isFloating(g) && dock::Rect{g->rc}.contains(x, y)) return true;
    return false;
}

UiRect Editor::panelContent(const dock::Node* g) const {
    return {g->rc.x, g->rc.y + dock::Layout::kHeader, g->rc.w, std::max(0, g->rc.h - dock::Layout::kHeader)};
}

// ================================================================ hits

std::vector<Editor::DockHit> Editor::titleHits() const {
    std::vector<DockHit> out;
    auto add = [&](UiRect rc, std::string id) {
        DockHit h;
        h.rc = rc;
        h.cmd = std::move(id);
        out.push_back(h);
    };
    add({4, 2, 12, 12}, "home");  // Home (title screen)
    for (int m = 0; m < 6; ++m) add(menuTitleRect(m), "menu:" + std::to_string(m));
    const int menusEnd = menuTitleRect(5).x + menuTitleRect(5).w + 6;
    // right side, from the right edge: play, redo, undo
    int x = uiW() - 4;
    const bool roomy = uiW() >= 480;
    const int playW = roomy ? 96 : 16;
    x -= playW;
    add({x, 2, playW, 12}, "play");
    x -= 6;
    add({x - 13, 2, 13, 12}, "redo");
    add({x - 27, 2, 13, 12}, "undo");
    // Keep the layout switch reachable even when the document title is elided.
    const int layoutW = roomy ? 65 : 38;
    const int docRight = x - 32 - layoutW - 3;
    add({docRight + 3, 2, layoutW, 12}, "classic");
    const std::string doc = viewer_.worldTitle().empty() ? std::string("Untitled") : viewer_.worldTitle();
    const int docW = std::clamp(tw(doc) + 22, 30, std::max(30, docRight - menusEnd));
    if (menusEnd + 30 <= docRight) add({menusEnd, 3, docW, kTitleH - 3}, "doc");
    return out;
}
std::vector<Editor::DockHit> Editor::statusHits() const {
    std::vector<DockHit> out;
    const UiRect s = statusRect();
    int x = s.x + 4;
    // The stage tabs stop before the style chip (a narrow window, the 400x240 3DS size, ran them under it).
    const int zw0 = 44, styleLeft = s.x + s.w - 4 - 11 - zw0 - 11 - 3 - (tw(styleThemeText()) + 12) - 4;
    for (int i = 0; i < LevelViewer::kStageCount && i < 5; ++i) {
        const std::string label = i == 0 ? "Main" : "Sub " + std::to_string(i);
        const int w = tw(label) + 10;
        if (i > 0 && x + w > styleLeft) break;
        DockHit h;
        h.rc = {x, s.y + 1, w, s.h - 2};
        h.cmd = "stage" + std::to_string(i);
        out.push_back(h);
        x += w + 1;
    }
    const std::string st = styleThemeText();
    const int zw = 44, sw = tw(st) + 12;
    DockHit zp;
    zp.rc = {s.x + s.w - 4 - 11, s.y + 1, 11, s.h - 2};
    zp.cmd = "sbzoom+";
    out.push_back(zp);
    DockHit z;
    z.rc = {zp.rc.x - zw, s.y + 1, zw, s.h - 2};
    z.cmd = "zoomchip";
    out.push_back(z);
    DockHit zm;
    zm.rc = {z.rc.x - 11, s.y + 1, 11, s.h - 2};
    zm.cmd = "sbzoom-";
    out.push_back(zm);
    DockHit t;
    t.rc = {zm.rc.x - 3 - sw, s.y + 1, sw, s.h - 2};
    t.cmd = "style";
    out.push_back(t);
    return out;
}

std::vector<Editor::DockHit> Editor::headerHits() const {
    std::vector<DockHit> out;
    for (const dock::Node* g : dock_->groups()) {
        const UiRect rc = U(g->rc);
        const bool strip = g->collapsed && !dock_->isFloating(g) && g->rc.h > dock::Layout::kHeader;
        if (strip) {  // a folded side strip: vertical icon rail, one icon button per panel top to bottom (Anthony)
            for (size_t i = 0; i < g->tabs.size(); ++i) {
                DockHit h;
                h.rc = {rc.x + 1, rc.y + 2 + static_cast<int>(i) * 16, rc.w - 2, 15};
                h.cmd = "ptab:" + std::string(dock::panelName(g->tabs[i]));
                h.panel = static_cast<int>(g->id);
                out.push_back(h);
            }
            continue;
        }
        int x = rc.x + 8;  // after the grip
        int natural = 0;
        for (dock::Panel p : g->tabs) natural += tw(dock::panelName(p), kSmall) + 8;
        const int room = rc.w - 8 - 34;  // room for collapse + float + close buttons
        const bool squeeze = natural > room;
        // Squeezed: icon tabs, the active one named. In a very narrow panel the icons shrink too, so the tabs never run under
        // the collapse / float / close buttons (a tab click used to land on "float" and tear the panel off: B5.5).
        int iconW = 13;
        if (squeeze && g->tabs.size() > 1) {
            const int active = g->active >= 0 && g->active < static_cast<int>(g->tabs.size())
                                   ? tw(dock::panelName(g->tabs[static_cast<size_t>(g->active)]), kSmall) + 8 : 0;
            const int others = static_cast<int>(g->tabs.size()) - 1;
            iconW = std::clamp((room - active - static_cast<int>(g->tabs.size())) / others, 5, 13);
        }
        for (size_t i = 0; i < g->tabs.size(); ++i) {
            const std::string name = dock::panelName(g->tabs[i]);
            const bool active = static_cast<int>(i) == g->active;
            int w = squeeze && !active ? iconW : tw(name, kSmall) + 8;
            DockHit h;
            h.rc = {x, rc.y + 1, w, dock::Layout::kHeader - 2};
            h.cmd = "ptab:" + name;
            h.panel = static_cast<int>(g->id);
            out.push_back(h);
            x += w + 1;
        }
        DockHit c;
        c.rc = {rc.x + rc.w - 33, rc.y + 1, 10, dock::Layout::kHeader - 2};
        c.cmd = "pcol:" + std::to_string(g->id);
        c.panel = static_cast<int>(g->id);
        out.push_back(c);
        DockHit m;
        m.rc = {rc.x + rc.w - 22, rc.y + 1, 10, dock::Layout::kHeader - 2};
        m.cmd = "pmenu:" + std::to_string(g->id);
        m.panel = static_cast<int>(g->id);
        out.push_back(m);
        DockHit cl;
        cl.rc = {rc.x + rc.w - 11, rc.y + 1, 10, dock::Layout::kHeader - 2};
        cl.cmd = "pclose:" + std::to_string(g->id);
        cl.panel = static_cast<int>(g->id);
        out.push_back(cl);
    }
    return out;
}

// Every clickable of one panel, laid out in its content rect (scrolled; what is outside is dropped).
std::vector<Editor::DockHit> Editor::panelHits(dock::Panel p, UiRect rc) const {
    std::vector<DockHit> out;
    if (rc.w <= 8 || rc.h <= 8) return out;
    auto add = [&](UiRect r, std::string cmd) {
        DockHit h;
        h.rc = r;
        h.cmd = std::move(cmd);
        out.push_back(h);
    };
    const auto sc = panelScroll_.find(static_cast<int>(p));
    const int scroll = sc == panelScroll_.end() ? 0 : sc->second;
    const int x0 = rc.x + 5, x1 = rc.x + rc.w - 5;
    int y = rc.y + 4;
    auto label = [&](const std::string& s) {
        add({x0, y, x1 - x0, 9}, "label:" + s);
        y += 11;
    };
    auto chips = [&](const std::vector<std::pair<std::string, std::string>>& list) {  // {text, cmd}
        int x = x0;
        for (const auto& [text, cmd] : list) {
            const int w = tw(text) + 10;
            if (x + w > x1 && x > x0) { x = x0; y += 13; }
            add({x, y, w, 11}, cmd);
            x += w + 3;
        }
        y += 15;
    };
    const int fixedTop = rc.y;
    int clipTop = rc.y;
    switch (p) {
        case dock::Panel::Palette: {
            const auto& tabs = paletteTabs();
            add({x0, y, x1 - x0, 14}, "search");  // fixed above the scrolled part
            y += 18;
            clipTop = y;
            y -= scroll;
            std::vector<std::pair<std::string, std::string>> cats;
            for (int t = 3; t < static_cast<int>(tabs.size()) + 3; ++t)
                cats.push_back({tabLabel(tabs[static_cast<size_t>(t - 3)].name), "cat:" + std::to_string(t)});
            chips(cats);
            auto grid = [&](const std::vector<DockHit>& cells) {
                int x = x0;
                for (const DockHit& c : cells) {
                    if (x + kPalCell > x1 + 1) { x = x0; y += kPalCell + 2; }
                    DockHit h = c;
                    h.rc = {x, y, kPalCell, kPalCell};
                    out.push_back(h);
                    x += kPalCell + 2;
                }
                y += cells.empty() ? 0 : kPalCell + 6;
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
            if (!search_.empty()) {
                label("RESULTS");
                std::vector<int> found;
                const std::string q = lower(search_);
                static const std::pair<const char*, const char*> kAliases[] = {
                    {"?", "item"},       {"question", "item"}, {"qblock", "item"},   {"shroom", "mushroom"},
                    {"1up", "1up"},      {"star", "star"},     {"flower", "flower"}, {"plant", "piranha"},
                    {"turtle", "koopa"}, {"shell", "koopa"},   {"cannon", "bill"},   {"fireball", "fire"},
                    {"spring", "spring"}, {"lift", "lift"},    {"platform", "lift"}, {"ground", "ground"},
                    {"block", "brick"},  {"flag", "goal"},     {"door", "door"},     {"warp", "pipe"},
                    {"tube", "pipe"},    {"vine", "vine"},     {"key", "key"},       {"bowser", "bowser"}};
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
                    for (const auto& pn : tab.panels)
                        for (const auto& b : pn.buttons)
                            for (const auto& v : b.variants)
                                if (v.type < 60000 && rules.allows(v.type) && matches(v.name) &&
                                    std::find(found.begin(), found.end(), v.type) == found.end())
                                    found.push_back(v.type);
                if (found.empty()) label("Nothing found");
                grid(entryCells(found));
            }
            if (showRecent_) {
                label("RECENT");
                const int y0 = y;
                grid(entryCells(recent_));
                y = y0 + kPalCell + 6;
            }
            label("FAVOURITES");
            if (favs_.empty()) label("Middle-click an icon to pin it");
            grid(entryCells(favs_));
            const int cat = tab_ < 3 ? 3 : tab_;
            const PaletteTab& t = tabs[static_cast<size_t>(std::min<int>(cat - 3, static_cast<int>(tabs.size()) - 1))];
            label(lower(t.longName) == "blocks, platforms" ? "TERRAIN" : std::string(t.longName));
            std::vector<DockHit> cells;
            for (size_t pi = 0; pi < t.panels.size(); ++pi)
                for (size_t b = 0; b < t.panels[pi].buttons.size(); ++b) {
                    if (shownVariants(cat, static_cast<int>(pi), static_cast<int>(b)).empty()) continue;
                    DockHit h;
                    h.tab = cat;
                    h.panel = static_cast<int>(pi);
                    h.button = static_cast<int>(b);
                    cells.push_back(h);
                }
            grid(cells);
            break;
        }
        case dock::Panel::Layers: {
            y -= scroll;
            label("STAGES");
            std::vector<std::pair<std::string, std::string>> st{{"Main", "stage0"}};
            for (int i = 1; i <= 4; ++i) st.push_back({"Sub " + std::to_string(i), "stage" + std::to_string(i)});
            chips(st);
            label("SCENE LAYERS - FRONT TO BACK");
            for (int i = 8; i >= 0; --i) { add({x0, y, x1 - x0, 11}, "layer:" + std::to_string(i)); y += 12; }
            add({x0, y, x1 - x0, 11}, "layersreset");
            y += 15;
            label("LOCK");
            chips({{"Tiles", "locktiles"}, {"Items", "lockitems"}, {"Objects", "lockobj"}});
            chips({{"Platforms", "locksemi"}, {"Pixel art", "lockpixel"}, {"Rivers", "lockwater"}});
            label("HIDE");
            chips({{"Tiles", "hidetiles"}, {"Items", "hideitems"}, {"Objects", "hideobj"}});
            chips({{"Platforms", "hidesemi"}, {"Pixel art", "hidepixel"}, {"Rivers", "hidewater"}});
            label("VIEW");
            chips({{"Grid", "grid"}, {"Boundary", "boundary"}, {"Trail", "trail"}});
            break;
        }
        case dock::Panel::Objects: {
            y -= scroll;
            const auto list = listEntries();
            label("OBJECTS (" + std::to_string(list.size()) + ") - CLICK TO JUMP");
            for (size_t i = 0; i < list.size(); ++i) {
                add({x0, y, x1 - x0, kListRow}, "obj:" + std::to_string(i));
                y += kListRow;
            }
            break;
        }
        case dock::Panel::History: {
            y -= scroll;
            label("CLICK TO GO BACK");
            const int n = static_cast<int>(undo_.size());
            for (int i = n - 1; i >= 0; --i) {
                add({x0, y, x1 - x0, kListRow}, "hist:" + std::to_string(i));
                y += kListRow;
            }
            for (size_t i = 0; i < redo_.size(); ++i) {
                add({x0, y, x1 - x0, kListRow}, "redo:" + std::to_string(i));
                y += kListRow;
            }
            break;
        }
        case dock::Panel::Minimap: add({rc.x + 3, rc.y + 3, rc.w - 6, rc.h - 6}, "minimap"); break;
        default: break;  // Properties: rows (handlePanelEvent)
    }
    (void)fixedTop;
    out.erase(std::remove_if(out.begin(), out.end(),
                             [&](const DockHit& h) {
                                 const bool fixed = h.cmd == "search" || h.cmd == "minimap";
                                 return !fixed && (h.rc.y < clipTop || h.rc.y + h.rc.h > rc.y + rc.h);
                             }),
              out.end());
    return out;
}

bool Editor::findButton(const std::string& id, int& x, int& y) const {
    const EditorRuler ruler(r_, screenLayout().uiScale, modern() ? screenLayout().editorTextScale : 0.0f);  // measures like the drawing
    auto at = [&](UiRect rc) { x = rc.x + rc.w / 2; y = rc.y + rc.h / 2; return true; };
    if (ctx_.open) {  // right-click menu actions: "ctx:<id>" (rows below the settings and a 3-unit gap)
        const UiRect rc = contextRect();
        const int nf = static_cast<int>(contextFields().size());
        const auto acts = contextActions();
        for (size_t i = 0; i < acts.size(); ++i)
            if (id == "ctx:" + acts[i].first)
                return at({rc.x, rc.y + 16 + nf * kRow + (nf ? 3 : 0) + static_cast<int>(i) * kRow, rc.w, kRow - 2});
    }
    if (botOpen_) {  // the body scrolls: bring the row into view first, so the point is one a click can reach
        const std::vector<DockHit> hs = botHits();
        for (size_t i = 0; i < hs.size(); ++i)
            if (hs[i].cmd == id) {
                botReveal(static_cast<int>(i));
                return at(botHits()[i].rc);
            }
    }
    if (botBusy() && id == "botstop") return at(botStopRect());
    if (!modern()) return false;
    if (menuOpen_ >= 0) {
        const UiRect drop = menuDropRect(menuOpen_);
        const auto items = menuItems(menuOpen_);
        for (size_t i = 0; i < items.size(); ++i)
            if (id == "item:" + items[i].id) return at({drop.x, drop.y + 2 + static_cast<int>(i) * kRow, drop.w, kRow});
    }
    if (invOpen_) {
        int cell = 0;
        for (const DockHit& h : invHits()) {
            const std::string key = h.cmd == "inv" ? "inv:" + std::to_string(h.entry.type) : h.cmd;
            if (key == id || (h.cmd == "inv" && id == "invcell:" + std::to_string(cell))) return at(h.rc);
            if (h.cmd == "inv") ++cell;
        }
        return false;
    }
    if (pop_.open) {
        const UiRect p = popoverRect();
        if (id == "pop:all") return at({p.x + 6, p.y + p.h - 16, p.w - 12, 12});
        if (id == "pop:close") return at({p.x + p.w - 12, p.y + 2, 10, 10});
        if (id.rfind("pop:row:", 0) == 0) return at({p.x, p.y + 16 + std::stoi(id.substr(8)) * kRow, p.w, kRow});
    }
    {  // the ribbon: "rtab:N", "search", "cmd:<id>", "cell:N" (palette buttons of the open tab), "pal:<type>" (results)
        int cell = 0;
        for (const DockHit& h : ribbonHits()) {
            const std::string key = h.cmd == "pal" ? "pal:" + std::to_string(h.entry.type) : h.tab >= 3 ? "cell:" + std::to_string(cell++) : h.cmd;
            if (key == id || (h.cmd.rfind("cmd:", 0) == 0 && id.rfind("cmd:", 0) == 0 && h.cmd.substr(0, h.cmd.find('#')) == id)) return at(h.rc);
        }
    }
    if (id == "psearch" && dock_->visible(dock::Panel::Properties)) {
        const UiRect pr = panelContent(dock_->groupOf(dock::Panel::Properties));
        return at({pr.x + 4, pr.y + 13, pr.w - 8, 11});
    }
    if (propDrop_.open && id.rfind("pdrop:", 0) == 0) {  // entry N of an open property value list (the pick's own math)
        const int k = std::atoi(id.c_str() + 6) - propDrop_.scroll;
        if (k < 0 || 2 + (k + 1) * kRow > propDrop_.rc.h) return false;  // scrolled out
        return at({propDrop_.rc.x + 2, propDrop_.rc.y + 2 + k * kRow, propDrop_.rc.w - 4, kRow});
    }
    if ((id.rfind("prop:", 0) == 0 || id.rfind("card:", 0) == 0) && dock_->visible(dock::Panel::Properties)) {  // a property row's value: "prop:<key>"; an ability card tile: "card:<bit>"
        const UiRect pr = panelContent(dock_->groupOf(dock::Panel::Properties));
        json* o = const_cast<Editor*>(this)->objectJson(selected_);
        const auto fields = o ? objectFields(*o) : settingsFields();
        const int split = pr.x + static_cast<int>(pr.w * propSplit_);
        for (const PropRow& row : propRows(fields, !o, pr)) {
            if (row.rc.y < pr.y + kPropTop || row.rc.y + row.rc.h > pr.y + pr.h - kPropFoot) continue;  // scrolled out
            if (row.field < 0 && id == "prop:cat:" + row.category) return at(row.rc);
            if (row.field >= 0 && fields[static_cast<size_t>(row.field)].kind == Field::Bit && !fields[static_cast<size_t>(row.field)].values.empty() &&
                id == "card:" + std::to_string(fields[static_cast<size_t>(row.field)].values[0]))
                return at(row.rc);  // an ability card tile ("card:<bit>")
            if (row.field >= 0 && id == "prop:" + fields[static_cast<size_t>(row.field)].key)
                return at({split + 2, row.rc.y, 20, row.rc.h});
        }
        return false;
    }
    for (const auto& list : {titleHits(), statusHits(), headerHits()})
        for (const DockHit& h : list)
            if (h.cmd == id) return at(h.rc);
    if (hotbarOn_) {
        for (int i = 0; i < hotbar_.shown(); ++i)
            if (id == "slot:" + std::to_string(i)) return at(hotbarSlotRect(i));
        if (id == "inv") return at(hotbarInvRect());
    }
    int cell = 0;
    for (dock::Node* g : dock_->groups()) {
        if (g->collapsed || g->tabs.empty()) continue;
        const dock::Panel p = g->tabs[static_cast<size_t>(g->active)];
        for (const DockHit& h : panelHits(p, panelContent(g))) {
            const std::string key = h.cmd == "pal" ? "pal:" + std::to_string(h.entry.type) : h.tab >= 3 ? "cell:" + std::to_string(cell++) : h.cmd;
            if (key == id) return at(h.rc);
        }
    }
    return false;
}

// ================================================================ commands

void Editor::setShellPreset(int preset) {
    if (preset == 2) { setOriginalEditor(true); return; }
    focusSaved_ = json();  // a preset replaces any focus-mode layout
    pdrag_ = {};
    splitDragId_ = 0;
    if (classic_) setClassicLayout(false);
    shellPreset_ = std::clamp(preset, 0, 1);
    if (!dock_) dock_ = std::make_unique<dock::Layout>();
    dock_->pro(uiW());  // the ribbon layout: Properties right, Objects / History / Minimap / Layers below

    dockDirty_ = true;
    saveUiPrefs();
}

void Editor::shellCommand(const std::string& id) {
    if (id == "simple") setShellPreset(0);
    else if (id == "pro") setShellPreset(1);
    else if (id == "resetlayout") setShellPreset(shellPreset_);
    else if (id == "hotbar") { hotbarOn_ = !hotbarOn_; saveUiPrefs(); }
    else if (id == "pagew+" || id == "pagew-" || id == "pageh+" || id == "pageh-") {  // Home > Stage size
        json& raw = viewer_.levelData();
        const bool w = id[4] == 'w';
        const char* key = w ? "MaxPage" : "MaxVerticalPage";
        const int cur = raw.value(key, w ? 16 : 1), next = std::clamp(cur + (id.back() == '+' ? 1 : -1), 1, w ? 200 : 50);
        if (next == cur) return;
        const int lost = next < cur ? contentOutside(w ? next * 16 : viewer_.level().widthTiles, w ? viewer_.level().heightTiles : next * 16) : 0;
        undoWhat_ = w ? "Stage width" : "Stage height";
        pushUndo();
        raw[key] = next;
        settingsChanged(key);
        if (lost > 0) toast("Deleted a page with " + std::to_string(lost) + " things on it");  // (Undo on the toast)
        else toast(std::string(w ? "Width: " : "Height: ") + std::to_string(next) + (next == 1 ? " page" : " pages"));
    } else if (id == "unavailable") {
        showUnavailable_ = !showUnavailable_;
        saveUiPrefs();
        toast(showUnavailable_ ? "Objects with no art in this style are shown (greyed)" : "Objects with no art in this style are hidden");
    }
    else if (id == "inventory") toggleInventory();
    else if (id.rfind("win:", 0) == 0) {  // Window > a panel: show it (docked where it fits) or close it
        dock::Panel p;
        if (!dock::panelFromName(id.substr(4), p)) return;
        if (dock_->shown(p)) dock_->remove(p);
        else if (p == dock::Panel::Palette) dock_->dockEdge(p, dock::Side::Left, std::max(120, uiW() * 18 / 100));
        else if (p == dock::Panel::Minimap || p == dock::Panel::Objects) dock_->dockEdge(p, dock::Side::Bottom, std::max(60, uiH() * 26 / 100));
        else dock_->dockEdge(p, dock::Side::Right, std::max(60, uiW() * 22 / 100));
        dockDirty_ = true;
        sfx(UiSfx::Dock);
        saveUiPrefs();
    } else modernCommand(id);
}

void Editor::showProperties() {
    if (!modern() || !dock_) return;
    if (!focusSaved_.is_null()) { dock_->load(focusSaved_); focusSaved_ = json(); }  // out of focus mode
    if (!dock_->shown(dock::Panel::Properties)) dock_->dockEdge(dock::Panel::Properties, dock::Side::Right, std::clamp(uiW() * 26 / 100, 120, 170));
    dock_->activate(dock::Panel::Properties);  // in front of its tabs, unfolded
    dockDirty_ = true;
}

// Dev only (screenshot checks of the D7 follow-ups): stages one scene on the open level without any input.
void Editor::runDemoScene(const std::string& scene) {
    const ScreenLayout& sl = screenLayout();
    auto toUi = [&](double wxp, double wyp, int& ux, int& uy) {
        ux = static_cast<int>((sl.worldX + (wxp - std::floor(camX_)) * sl.worldPx) / sl.uiScale);
        uy = static_cast<int>((sl.worldY + (wyp - std::floor(camY_)) * sl.worldPx) / sl.uiScale);
    };
    json& raw = viewer_.levelData();
    if (scene == "ctx") {  // right-click menu on the first enemy in view
        if (auto it = raw.find("Enemy"); it != raw.end() && it->is_array())
            for (const json& o : *it) {
                int ux, uy;
                toUi(o.value("X", 0.0), o.value("Y", 0.0) - 8, ux, uy);
                if (canvasRect().contains(ux, uy)) {
                    mouseX_ = ux;
                    mouseY_ = uy;
                    openContext(ux, uy);
                    return;
                }
            }
    } else if (scene == "multi") {  // a box selection over the start area: tiles + objects
        const Level& lv = viewer_.level();
        const int x0 = std::max(0, static_cast<int>(camX_) / T + 6), y0 = std::max(0, lv.heightTiles - 9);
        region_ = {x0, y0, x0 + 9, std::min(lv.heightTiles - 1, y0 + 6)};
        tool_ = Tool::Select;
    } else if (scene == "markers") {  // START, a TEST flag, a trail arc, the yellow boundary, a selected platform
        float sx = -1, sy = -1;
        if (auto it = raw.find("MapObject"); it != raw.end() && it->is_array())
            for (const json& o : *it)
                if (o.value("Type", 0) == 1003) { sx = o.value("X", 0) * T + T / 2.0f; sy = (o.value("Y", 0) + 1) * T; }
        if (sx < 0) return;
        raw["Design"]["PlayBot"] = {{"X", static_cast<double>(sx + 7 * T)}, {"Y", static_cast<double>(sy)}};
        trail_.clear();
        trailStage_ = viewer_.stage();
        for (int i = 0; i <= 120; ++i) {  // a run and two jumps
            const float t = i / 120.0f, x = sx + t * 12 * T;
            const float j1 = t > 0.15f && t < 0.45f ? std::sin((t - 0.15f) / 0.3f * 3.14159f) * 3.5f * T : 0;
            const float j2 = t > 0.6f && t < 0.85f ? std::sin((t - 0.6f) / 0.25f * 3.14159f) * 2.5f * T : 0;
            trail_.push_back({x, sy - j1 - j2});
        }
        showBoundary_ = showTrail_ = true;
        if (auto it = raw.find("MapObject"); it != raw.end() && it->is_array())
            for (int i = 0; i < static_cast<int>(it->size()); ++i)
                if (extentOf({"MapObject", i}).resizable) {
                    const Box b = extentOf({"MapObject", i}).box;
                    int ux, uy;
                    toUi(b.x, b.y, ux, uy);
                    if (canvasRect().contains(ux, uy)) { selected_ = {"MapObject", i}; showProperties(); break; }
                }
    }
}

void Editor::toggleInventory() {
    if (!modern()) return;
    invOpen_ = !invOpen_;
    menuOpen_ = -1;
    pop_.open = false;
    if (invOpen_) {
        anim::snapId(0x1A2B3C4D, 0);  // EditorInventory.cpp kInvAnim: slides up + fades in
        invQuery_.clear();
        invScroll_ = invFocus_ = 0;
        // Typing anywhere searches. Only where text input costs nothing (a PC keyboard): on Android / Wii U it would pop the
        // system keyboard over the inventory every time it opens (Beta 5). The shared on-screen keyboard covers search there.
        if (!SDL_HasScreenKeyboardSupport()) SDL_StartTextInput();
        sfx(UiSfx::Pop);
    } else {
        SDL_StopTextInput();
        sfx(UiSfx::Back);
    }
}

void Editor::hotbarCycle(int dir) {
    if (!modern()) { cycleTab(dir); return; }
    hotbar_.cycle(dir);
    armType(hotbar_.currentType());
    sfx(UiSfx::Move);
}

void Editor::armType(int type) {
    if (type == 0) return;
    if (const PaletteEntry* e = editorEntry(type)) armEntry(*e, false);
    else { current_ = {type, "Tile", -1}; tool_ = Tool::Draw; }
}

void Editor::playFromCursor() {
    int wx, wy;
    if (mode_ == Mode::Edit && worldAt(mouseX_, mouseY_, wx, wy)) {
        // Find a floor at or below the cursor tile (Mario stands on it).
        const Level& lv = viewer_.level();
        const int tx = wx / T;
        for (int ty = wy / T; ty < lv.heightTiles - 1; ++ty)
            if (lv.tileAt(tx, ty) == 0 && lv.tileAt(tx, ty + 1) != 0) {
                leftDown_ = rightDown_ = false;
                drag_ = Drag::None;
                camX_ = viewer_.cameraX();
                camY_ = viewer_.cameraY();
                screenLayout().setZoom(100);
                editStage_ = viewer_.stage();
                trail_.clear();
                trailStage_ = editStage_;
                replay_.clear();  // Replay (#85b): this run
                replayPos_ = -1;
                ctx_.open = false;
                pop_.open = false;
                viewer_.setStopAtGoal(true);
                viewer_.startPlaytest(static_cast<float>(tx * T + T / 2), static_cast<float>((ty + 1) * T));
                mode_ = Mode::Playtest;
                fx_.start(SceneTransition::Kind::CircleOpen, 20);
                return;
            }
    }
    togglePlaytest(false);
}

void Editor::padSelectToggle() {
    if (!modern()) return;
    int wx, wy;
    if (!worldAt(mouseX_, mouseY_, wx, wy)) return;
    if (!padSelect_) {
        padSelect_ = true;
        boxX0_ = wx;
        boxY0_ = wy;
        region_ = {wx / T, wy / T, wx / T, wy / T};
        toast("Box select: move, then Select again");
    } else {
        padSelect_ = false;
        region_ = {std::min(boxX0_, wx) / T, std::min(boxY0_, wy) / T, std::max(boxX0_, wx) / T, std::max(boxY0_, wy) / T};
        clearSelection();
    }
}

void Editor::popoverAtMouse() {
    int wx, wy;
    if (!worldAt(mouseX_, mouseY_, wx, wy)) return;
    const ObjRef ref = objectAt(wx, wy);
    if (ref.valid()) openPopover(ref, wx / T, wy / T);
    else openContext(mouseX_, mouseY_);
}

void Editor::openPopover(const ObjRef& ref, int tx, int ty) {
    pop_ = {};
    pop_.open = true;
    pop_.ref = ref;
    pop_.tx = tx;
    pop_.ty = ty;
    selected_ = ref;
    extraSel_.clear();
    panelFocus_ = 0;
    anim::snapId(hashId("popover"), 0);
    sfx(UiSfx::Pop);
}

void Editor::addFx(int kind, int wx, int wy, int w, int h) {
    if (reduceMotion_) return;
    if (kind == 2) std::erase_if(edFx_, [](const EdFx& f) { return f.kind == 2; });
    if (edFx_.size() >= 64) edFx_.erase(edFx_.begin());
    edFx_.push_back({kind, wx, wy, w, h, 0});
}

// Place: a marimba note per category (terrain C, items E, enemies G, the rest A); a paint drag climbs the scale.
void Editor::placeSound(int type) {
    static const char* const kNotes[] = {"MarimbaC", "MarimbaD", "MarimbaE", "MarimbaF", "MarimbaG", "MarimbaA", "MarimbaB"};
    int base = 5;
    switch (groupOfType(type)) {
        case ObjectGroup::Tile: base = 0; break;
        case ObjectGroup::Item: base = 2; break;
        case ObjectGroup::Enemy: base = 4; break;
        default: break;
    }
    ++placeSoundCount_;
    playSE(kNotes[base % 7]);
}

void Editor::duplicateSelection() {
    if (region_.valid()) {
        copySelection(false);
        pushUndo();
        const int w = region_.x1 - region_.x0 + 1;
        paste(region_.x0 + w, region_.y0, false);
        region_ = {region_.x0 + w, region_.y0, region_.x1 + w, region_.y1};
        toast("Duplicated");
        return;
    }
    if (!selected_.valid()) { toast(Prompt::pick("Select something to duplicate (Ctrl+D)", "Select something to duplicate")); return; }
    json* o = objectJson(selected_);
    if (!o) return;
    pushUndo();
    json copy = *o;
    if (usesTiles(selected_.group)) copy["X"] = copy.value("X", 0) + 1;
    else copy["X"] = copy.value("X", 0.0) + T;
    json& list = viewer_.levelData()[selected_.group];
    list.push_back(copy);
    viewer_.objectsChanged();
    selected_ = {selected_.group, static_cast<int>(list.size()) - 1};
    extraSel_.clear();
    const Extent ex = extentOf(selected_);
    addFx(0, ex.box.x, ex.box.y, std::max(16, ex.box.w), std::max(16, ex.box.h));
    placeSound(copy.value("Type", 0));
}

void Editor::nudgeSelection(int dx, int dy) {
    if (region_.valid()) {
        moveRegion(dx, dy);  // moves region_ with its contents
        return;
    }
    if (!selected_.valid()) return;
    std::vector<ObjRef> all{selected_};
    all.insert(all.end(), extraSel_.begin(), extraSel_.end());
    {  // stays inside the level
        const Level& lv = viewer_.level();
        for (const ObjRef& ref : all)
            if (const json* o = objectJson(ref)) {
                const int ox = usesTiles(ref.group) ? o->value("X", 0) : static_cast<int>(o->value("X", 0.0)) / T;
                const int oy = usesTiles(ref.group) ? o->value("Y", 0) : static_cast<int>(o->value("Y", 0.0) - 1) / T;
                dx = std::clamp(dx, -ox, lv.widthTiles - 1 - ox);
                dy = std::clamp(dy, -oy, lv.heightTiles - 1 - oy);
            }
        if (dx == 0 && dy == 0) return;
    }
    undoWhat_ = "Nudge";
    pushUndo();
    for (const ObjRef& ref : all)
        if (json* o = objectJson(ref)) {
            if (usesTiles(ref.group)) {
                (*o)["X"] = o->value("X", 0) + dx;
                (*o)["Y"] = o->value("Y", 0) + dy;
            } else {
                (*o)["X"] = o->value("X", 0.0) + dx * T;
                (*o)["Y"] = o->value("Y", 0.0) + dy * T;
            }
        }
    viewer_.objectsChanged();
}

// ================================================================ drawing

// Palette icons at any size from the style's own art: an enemy / item / object sprite frame when the style has one
// (Anthony: HD styles' DesignPalette icons looked low-res), tiles from the level's tile sheet, else DesignPalette.
// HD is on while drawing, so the sheets' @2x pictures are used (NSMBU, NSMBWii...).
// The Falling Lift's icon: its blue deck as the game draws it (MapObject frames 0x86 left cap, 0x88 right cap), centred in the box.
bool Editor::drawFallingLiftIcon(float x, float y, float size) {
    SDL_Texture *t1 = nullptr, *t2 = nullptr;
    SDL_Rect a{}, b{};
    if (!viewer_.typeIconFrame(kFallingLiftType, t1, a) || !viewer_.typeIconFrame(kFallingLiftType + 1, t2, b)) return false;
    const float fit = size / static_cast<float>(std::max(a.w + b.w, std::max(a.h, b.h)));
    const int wa = std::max(1, static_cast<int>(std::lround(a.w * fit))), wb = std::max(1, static_cast<int>(std::lround(b.w * fit)));
    const int h = std::max(1, static_cast<int>(std::lround(std::max(a.h, b.h) * fit)));
    const int x0 = static_cast<int>(std::lround(x + (size - wa - wb) / 2)), y0 = static_cast<int>(std::lround(y + (size - h) / 2));
    const SDL_Rect da{x0, y0, wa, h}, db{x0 + wa, y0, wb, h};
    drawTexture(r_, t1, &a, &da);
    drawTexture(r_, t2, &b, &db);
    return true;
}

void Editor::drawEntryIconAt(const PaletteEntry& e, float x, float y, float size) {
    float sx = 1, sy = 1;
    SDL_RenderGetScale(r_, &sx, &sy);
    const int hdWas = worldHdScale();
    setWorldHdScale(2);
    SDL_Texture* tex = nullptr;
    SDL_Rect src{};
    if (e.type == 3991 || e.type == 2991 || e.type == 6991) {
        const float scale = size / 16;
        SDL_RenderSetScale(r_, sx * scale, sy * scale);
        LevelViewer::drawAreaIcon(r_, e.type, int(x / scale), int(y / scale));
        SDL_RenderSetScale(r_, sx, sy);
    } else if (drawTrackIcon(e.type, x, y, size)) {
        // (a piece of track: EditorTracks.cpp)
    } else if (e.type == kFallingLiftType && drawFallingLiftIcon(x, y, size)) {
        // (the blue deck, two caps: #106)
    } else if (customBlockEmpty(e.type)) {
        // Row 153: an empty Custom Block slot is a "+" in a frame (click: Custom blocks on this slot)
        kit::roundFrame(r_, {x + size * 0.08f, y + size * 0.08f, size * 0.84f, size * 0.84f}, size * 0.12f, std::max(0.6f, size / 18), K().iconOff);
        kit::icon(r_, kit::Icon::Plus, x + size / 2, y + size / 2, size * 0.6f, K().accent);
    } else if (groupOfType(e.type) != ObjectGroup::Tile && placeable(e.type) && viewer_.typeIconFrame(e.type, tex, src)) {
        // fit the frame in the box (keep its shape), on a 64-step grid so small frames stay crisp
        const float k = size / 64.0f;
        SDL_RenderSetScale(r_, sx * k, sy * k);
        const float fit = std::min(64.0f / src.w, 64.0f / src.h);
        const int w = std::max(1, static_cast<int>(src.w * fit)), h = std::max(1, static_cast<int>(src.h * fit));
        const SDL_Rect dst{static_cast<int>(std::lround(x / k)) + (64 - w) / 2, static_cast<int>(std::lround(y / k)) + (64 - h) / 2, w, h};
        drawTexture(r_, tex, &src, &dst);
    } else {
        const float k = size / 16.0f;
        SDL_RenderSetScale(r_, sx * k, sy * k);
        drawEntryIcon(e, static_cast<int>(std::lround(x / k)), static_cast<int>(std::lround(y / k)));
    }
    setWorldHdScale(hdWas);
    SDL_RenderSetScale(r_, sx, sy);
}

namespace {
// The kit base for an editor look: Dark is the kit's own AntonCut look; the others carry their EditorLook colours
// over (bg / panels / text / hover / focus), the rest derived from them.
kit::Look kitLookFor(int id) {
    if (id == edlook::Dark) return kit::baseLook();
    const EditorLook& e = edlook::at(id);
    auto a = [](uint32_t rgb) { return kit::argb(rgb); };
    kit::Look l = kit::baseLook();
    l.bg = a(e.bg);
    l.panel = a(e.panel);
    l.panelAlt = a(e.panelAlt);
    l.window = kit::mix(a(e.panel), a(e.panelAlt), 0.5f);
    l.border = a(e.border);
    l.button = a(e.panelAlt);
    l.buttonTop = a(e.panelAlt);
    l.hover = a(e.hover);
    l.hoverTop = a(e.hover);
    l.press = kit::mix(a(e.hover), a(e.text), 0.15f);
    l.text = a(e.text);
    l.textBright = a(e.text);
    l.textDim = a(e.textDim);
    l.textSoft = a(e.textDim);
    l.icon = kit::mix(a(e.text), a(e.textDim), 0.3f);
    // Review (contrast): light looks mix less panel in, so a disabled icon stays readable: Classic 2.4:1 at 0.5, 4.7:1 at
    // 0.2 (Light 4.1:1). The mix is with the panel here (the menus' applyToKit mixes with bg, hence 0.3 there).
    const bool light = 0.2126 * ((e.panel >> 16) & 255) + 0.7152 * ((e.panel >> 8) & 255) + 0.0722 * (e.panel & 255) > 0.4 * 255;
    l.iconOff = kit::mix(a(e.textDim), a(e.panel), light ? 0.2f : 0.5f);
    l.focus = a(e.focus);
    l.danger = a(e.danger);
    return l;
}
// The accent each look asks for (Dark follows the level's style, as before).
int kitAccentFor(int id) {
    switch (id) {
        case edlook::Light: case edlook::Classic: case edlook::MidnightBlue: return kit::AntonBlue;
        case edlook::HighContrast: return kit::SmwGold;
        case edlook::RetroOrange: return kit::ArcadeOrange;
        default: return kit::FollowStyle;
    }
}
}  // namespace

void Editor::syncKitLook() {
    const int id = edlook::index();
    const std::string style = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
    // Review: something else may have set the kit since (the menus' theme while Theme Packs was open over the editor:
    // AppFrame's applyToKit): then the editor's look is set again, keeping the game's look saved at the first sync.
    const kit::Look& now = kit::theme();
    const bool kitChanged = kitLook_ >= 0 && (now.button != kitSet_.button || now.window != kitSet_.window || now.iconOff != kitSet_.iconOff ||
                                              now.panel != kitSet_.panel || now.text != kitSet_.text);
    if (id == kitLook_ && style == kitStyle_ && !kitChanged) return;
    if (kitLook_ < 0) savedKitBase_ = kit::theme();  // the game's look, given back by restoreKitLook
    if (id != kitLook_ || kitChanged) {
        kitSet_ = kitLookFor(id);
        kit::setTheme(kitSet_);
    }
    kit::setStyle(style, 0, kitAccentFor(id));
    kitLook_ = id;
    kitStyle_ = style;
}

void Editor::restoreKitLook() {
    if (kitLook_ < 0) return;
    kit::setTheme(savedKitBase_);
    kit::setStyle("", 0, kit::FollowStyle);
    kitLook_ = -1;
    kitStyle_ = "?";
}

void Editor::pressHome() {
    askLeave([this] { goHome_ = exit_ = true; });
}

void Editor::askLeave(std::function<void()> then) {
    if (mode_ == Mode::Playtest) {  // closing the window mid-test: back to the editor first, then ask (never a silent quit)
        togglePlaytest();  // at once (no fade): a pending fade's afterFx_ checks the mode first
    }
    if (!dirty_) { then(); return; }
    autoSaveNow();  // a crash or a wrong click never loses the edits
    mode_ = Mode::Edit;
    menuOpen_ = -1;
    const std::string name = viewer_.worldTitle().empty() ? std::string("this level") : viewer_.worldTitle();
    const fs::path autosave = autoSavePath();
    ask_ = {true, "Save changes to " + name + "?", "Your edits are also kept in MyLevels/.AutoSave.", {"Save", "Don't save", "Cancel"},
            [this, then, autosave](int k) {
                if (k == 0) save(false, then);  // a new level asks its name first
                else if (k == 1) {
                    // Don't save: the auto-save is set aside (never deleted), so opening the level again offers no restore.
                    std::error_code ec;
                    if (fs::exists(autosave, ec)) fs::rename(autosave, fs::path(autosave).replace_extension(".discarded.mmr"), ec);
                    dirty_ = false;
                    then();
                }
            }};
    sfx(UiSfx::Move);
}

fs::path Editor::autoSavePath() const {
    return fs::path(saveDir_) / ".AutoSave" / (viewer_.worldName() + levelfile::kMmrExt);  // .mmr (#122)
}

UiRect Editor::homeAskRect() const {
    const int w = 200, h = 56;
    return {(uiW() - w) / 2, (uiH() - h) / 2, w, h};
}
UiRect Editor::homeAskButton(int k) const {
    const UiRect d = homeAskRect();
    const int n = std::max(1, static_cast<int>(ask_.labels.size())), bw = 58;
    return {d.x + d.w - 6 - (n - k) * (bw + 4) + 4, d.y + d.h - 20, bw, 14};
}

void Editor::drawHomeAsk() {
    kit::scrim(r_, 0.5f);
    const UiRect d = homeAskRect();
    kit::window(r_, F(d));
    kit::text(r_, kit::fit(ask_.title, kTxt, d.w - 12.0f, kit::Weight::Bold), d.x + 6.0f, d.y + 6.0f, kTxt, K().text, kit::Align::Left,
              kit::Weight::Bold);
    kit::text(r_, kit::fit(ask_.line, kTiny, d.w - 12.0f), d.x + 6.0f, d.y + 17.0f, kTiny, K().textDim);
    for (int k = 0; k < static_cast<int>(ask_.labels.size()); ++k) {
        const UiRect b = homeAskButton(k);
        kit::Interact st;
        st.hover = b.contains(mouseX_, mouseY_);
        st.focused = k == ask_.focus;  // N-34: the focus ring shows which one Enter / A / OK picks
        kit::button(r_, 0x40AE0000u + static_cast<uint32_t>(k), F(b), ask_.labels[static_cast<size_t>(k)], k == 0, st, kit::Icon::None, kSmall);
    }
}

bool Editor::handleHomeAsk(const SDL_Event& e) {
    const int n = static_cast<int>(ask_.labels.size());
    auto pick = [&](int k) {
        ask_.open = false;
        auto done = std::move(ask_.done);
        ask_.done = nullptr;
        if (done) done(k);
    };
    if (e.type == SDL_MOUSEMOTION) { mouseX_ = e.motion.x; mouseY_ = e.motion.y; return true; }
    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
        for (int k = 0; k < n; ++k)
            if (homeAskButton(k).contains(e.button.x, e.button.y)) { pick(k); return true; }
        return true;  // outside: nothing (a stray click never decides)
    }
    if (e.type == SDL_KEYDOWN) {
        switch (e.key.keysym.sym) {
            // N-34 (TV box): Left / Right (a remote's D-pad, a pad's d-pad, Tab) move the focus; Enter / A / the remote's OK
            // pick the focused button (the first, Save / Restore, until moved).
            case SDLK_LEFT: if (n > 0) ask_.focus = (ask_.focus + n - 1) % n; break;
            case SDLK_RIGHT: if (n > 0) ask_.focus = (ask_.focus + 1) % n; break;
            case SDLK_TAB:  // Tab forward, Shift+Tab back (review)
                if (n > 0) ask_.focus = (e.key.keysym.mod & KMOD_SHIFT) ? (ask_.focus + n - 1) % n : (ask_.focus + 1) % n;
                break;
            case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SELECT: pick(std::clamp(ask_.focus, 0, std::max(0, n - 1))); break;
            case SDLK_n: case SDLK_d: if (n == 3) pick(1); break;  // Don't save
            case SDLK_ESCAPE: pick(n - 1); break;                  // pad B arrives as Esc: the last (Cancel / Discard)
            default: break;
        }
    }
    return true;
}

// An auto-save of this level newer than its file (a crash, or a "Don't save" by mistake): offer it back.
void Editor::offerRestore() {
    std::error_code ec;
    fs::path autosave = autoSavePath();
    if (!fs::exists(autosave, ec)) autosave.replace_extension(levelfile::kClassicExt);  // one made before .mmr (#122)
    if (!fs::exists(autosave, ec)) return;
    const std::string file = viewer_.currentFile();
    // A level with no file yet (File > New) has nothing to restore over: its auto-save would always look newer.
    if (file.empty() || !fs::exists(file, ec) || fs::last_write_time(autosave, ec) <= fs::last_write_time(file, ec)) return;
    ask_ = {true, "Restore unsaved changes?", "An auto-save of this level is newer than its file.", {"Restore", "Discard"},
            [this, autosave](int k) {
                std::error_code e2;
                if (k == 0) {
                    try {
                        const Level lv = loadLevel(autosave.string());
                        viewer_.restore({lv.tiles, lv.raw, lv.widthTiles, lv.heightTiles});
                        dirty_ = true;
                        toast("Unsaved changes restored (save to keep them)");
                    } catch (const std::exception& ex) {
                        toast(std::string("Restore failed: ") + ex.what());
                    }
                } else {  // kept aside, never deleted
                    fs::rename(autosave, fs::path(autosave).replace_extension(".discarded" + autosave.extension().string()), e2);
                }
            }};
}

int Editor::levelEdgeAt(int x, int y) const {
    if (!canvasRect().contains(x, y) || pop_.open || menuOpen_ >= 0) return 0;
    const ScreenLayout& sl = screenLayout();
    const Level& lv = viewer_.level();
    auto ui = [&](double wxp, double wyp, float& ux, float& uy) {
        ux = static_cast<float>((sl.worldX + (wxp - std::floor(camX_)) * sl.worldPx) / sl.uiScale);
        uy = static_cast<float>((sl.worldY + (wyp - std::floor(camY_)) * sl.worldPx) / sl.uiScale);
    };
    float rx, ry, tx, ty;
    ui(lv.widthTiles * T, lv.heightTiles * T / 2.0, rx, ry);
    ui(std::min(lv.widthTiles * T / 2.0, camX_ + sl.worldW / 2.0), 0, tx, ty);
    return (x >= rx - 2 && x <= rx + 10 && std::abs(y - ry) <= 12) ? 1
         : (std::abs(x - tx) <= 12 && y <= ty + 2 && y >= ty - 10) ? 2 : 0;
}

void Editor::updateResizeCursor(bool active) {
    // The system cursor that says what a drag here does: the hand to pan (Space / Pan tool), <-> over a left/right
    // divider or edge, up-down over a top/bottom one, diagonal over an object's corner handle (Anthony: "why doesnt the
    // mouse do the like <-> when hovering over a thing").
    enum C { Arrow, Hand, WE, NS, NWSE, NESW, All, kCount };
    static SDL_Cursor* cur[kCount] = {};
    static const SDL_SystemCursor ids[kCount] = {SDL_SYSTEM_CURSOR_ARROW,    SDL_SYSTEM_CURSOR_HAND,     SDL_SYSTEM_CURSOR_SIZEWE,
                                                 SDL_SYSTEM_CURSOR_SIZENS,   SDL_SYSTEM_CURSOR_SIZENWSE, SDL_SYSTEM_CURSOR_SIZENESW,
                                                 SDL_SYSTEM_CURSOR_SIZEALL};
    static int was = Arrow;
    auto edgesCursor = [](int e) {  // kL 1, kR 2, kT 4, kB 8, kPath 16 (Editor.cpp)
        if (e & 16) return All;
        const bool h = e & 3, v = e & 12;
        if (h && v) return ((e & 1) != 0) == ((e & 4) != 0) ? NWSE : NESW;
        return h ? WE : v ? NS : Arrow;
    };
    auto splitCursor = [](const dock::Splitter& s) { return s.split && s.split->column ? NS : WE; };  // column: a bar across
    int want = Arrow;  // !active (play-test, Theme, classic, leaving): back to the arrow
    if (!active) {
    } else if (spaceHeld_ || panning_ || tool_ == Tool::Pan) want = Hand;
    else if (splitDragId_) {
        for (const dock::Splitter& s : dock_->splitters())
            if (s.split && s.split->id == splitDragId_) want = splitCursor(s);
    } else if (levelDrag_) want = levelDrag_ == 1 ? WE : NS;
    else if (drag_ == Drag::Resize) want = edgesCursor(resizeEdge_);
    else if (mouseX_ >= 0) {
        for (const dock::Splitter& s : dock_->splitters())
            if (U(s.rc).contains(mouseX_, mouseY_)) want = splitCursor(s);
        if (want == Arrow && !shellCovers(mouseX_, mouseY_)) {  // not through a floating panel / the hotbar
            if (const int le = levelEdgeAt(mouseX_, mouseY_)) want = le == 1 ? WE : NS;
        }
        int wx, wy;  // every tool grabs a selected object's handles (Select included: Editor.cpp onMouseDown)
        if (want == Arrow && modern() && selected_.valid() && worldAt(mouseX_, mouseY_, wx, wy))
            want = edgesCursor(handleEdges(selected_, wx, wy));
    }
    if (want == was) return;
    if (!cur[want]) cur[want] = SDL_CreateSystemCursor(ids[want]);
    if (cur[want]) { SDL_SetCursor(cur[want]); was = want; }
}

void Editor::drawShell() {
    if (!dock_) dock_ = std::make_unique<dock::Layout>();
    syncKitLook();  // View > Theme and the level's style (the accent follows it, section 1.3)
    shellRelayout();
    hoverName_.clear();
    updateResizeCursor(mode_ == Mode::Edit);  // a menu / popup on top: mouseX_ may be in menu-area units, keep the arrow
    kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
    {
        const int fit = (canvasRect().w - 6 - 6 - kSlot - 4 - 6 - 12) / (kSlot + kSlotGap);
        const int want = uiH() >= 500 ? 12 : 10;
        if (std::clamp(std::min(want, fit), 6, 12) != hotbar_.shown()) hotbar_.setShown(std::clamp(std::min(want, fit), 6, 12));
    }
    drawCanvasChrome();
    drawGroups();
    if (hotbarOn_) drawHotbar();
    drawTitleBar();
    drawRibbonBar();
    drawStatusBar();
    if (pop_.open) drawPopover();
    drawPropDrop();
    if (pdrag_.lifted) drawDockDrag();
    if (ask_.open) drawHomeAsk();
    if (menuOpen_ >= 0) {  // the open drop-down (on top of everything but the inventory)
        const UiRect d = menuDropRect(menuOpen_);
        kit::shadow(r_, F(d), kit::rCard, 3);
        kit::roundFill(r_, F(d), kit::rCard, K().window);
        kit::roundFrame(r_, F(d), kit::rCard, 0.5f, K().rim);
        const auto items = menuItems(menuOpen_);
        for (size_t i = 0; i < items.size(); ++i) {
            const UiRect row{d.x + 2, d.y + 2 + static_cast<int>(i) * kRow, d.w - 4, kRow};
            const bool hover = row.contains(mouseX_, mouseY_);
            if (hover) kit::roundFill(r_, F(row), kit::rSmall, K().hover);
            const bool on = commandOn(items[i].id) || (items[i].id == "simple" && shellPreset_ == 0) ||
                            (items[i].id == "pro" && shellPreset_ == 1) || (items[i].id == "hotbar" && hotbarOn_) ||
                            (items[i].id.rfind("win:", 0) == 0 && [&] { dock::Panel p; return dock::panelFromName(items[i].id.substr(4), p) && dock_->shown(p); }());
            if (on) kit::icon(r_, kit::Icon::Check, row.x + 6, row.y + kRow / 2.0f, 6, K().accent);
            kit::textMid(r_, items[i].label, row.x + 13, row.y, kRow, kTxt, K().text);
            if (!items[i].key.empty() && !PadPrompts::active) kit::textMid(r_, items[i].key, row.x + row.w - 5, row.y, kRow, kSmall, K().textDim, kit::Align::Right);
        }
    }
    if (invOpen_) drawInventory();
    if (botOpen_ && mode_ == Mode::Edit) drawBotSettings();  // Play > Bot settings
    toasts_.update(anim::lastDt());
    {
        const UiRect c = canvasRect();
        toasts_.draw(r_, static_cast<float>(c.x + c.w - 6), static_cast<float>(c.y + c.h - 6));
    }
    // Dragging an item or slot: its icon follows the pointer.
    const int dragging = dragType_ ? dragType_ : slotDrag_ >= 0 ? hotbar_.slot(slotDrag_).type : 0;
    if (dragging && (std::abs(mouseX_ - dragX0_) > 3 || std::abs(mouseY_ - dragY0_) > 3))
        if (const PaletteEntry* e = editorEntry(dragging)) {
            kit::shadow(r_, {mouseX_ - 11.0f, mouseY_ - 11.0f, 22, 22}, kit::rCard, 3);
            kit::roundFill(r_, {mouseX_ - 11.0f, mouseY_ - 11.0f, 22, 22}, kit::rCard, K().panelAlt);
            drawEntryIconAt(*e, mouseX_ - 9.0f, mouseY_ - 9.0f, 18);
        }
    if (!hoverName_.empty() && menuOpen_ < 0 && !pdrag_.lifted && ticks_ - hoverSince_ > 20) {
        const std::string tipText = Prompt::tip(hoverName_);  // keyboard shortcuts ("[Ctrl+Z]") only while keys are in use
        const float w = kit::textW(tipText, kSmall) + 8;
        float x = static_cast<float>(mouseX_ + 8), y = static_cast<float>(mouseY_ + 12);
        if (x + w > uiW()) x = std::max(0.0f, mouseX_ - w - 4);
        if (y + 12 > uiH()) y = mouseY_ - 16.0f;
        kit::shadow(r_, {x, y, w, 11}, kit::rSmall, 2);
        kit::roundFill(r_, {x, y, w, 11}, kit::rSmall, K().bubble);
        kit::textMid(r_, tipText, x + 4, y, 11, kSmall, K().bubbleInk);
    }
    kit::end(r_);
}

void Editor::drawTitleBar() {
    const UiRect t = titleRect();
    kit::fill(r_, F(t), K().panelAlt);
    kit::fill(r_, {0, static_cast<float>(t.h - 0.5f), static_cast<float>(t.w), 0.5f}, K().border);
    const auto hits = titleHits();
    for (const DockHit& h : hits) {
        const bool hover = h.rc.contains(mouseX_, mouseY_);
        const std::string& c = h.cmd;
        if (c == "home") {  // Home: the house in the accent slot the "M" had
            kit::roundFill(r_, F(h.rc), 2.5f, hover ? kit::mix(K().accent, 0xFFFFFFFF, 0.12f) : K().accent);
            kit::icon(r_, kit::Icon::Home, h.rc.x + h.rc.w / 2.0f, h.rc.y + h.rc.h / 2.0f, 8, K().accentText, true);
            if (hover) hoverName_ = "Home (title screen)";
        } else if (c.rfind("menu:", 0) == 0) {
            const int m = c[5] - '0';
            const bool lit = m == menuOpen_ || (menuOpen_ >= kTitleMenus && m == menuFrom_);  // Preferences: its title stays lit
            if (lit) kit::roundFill(r_, F(h.rc), kit::rSmall, K().accent);
            else if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
            kit::textMid(r_, kMenus[m], h.rc.x + h.rc.w / 2.0f, h.rc.y, h.rc.h, kTxt, lit ? K().accentText : K().text, kit::Align::Center);
        } else if (c == "doc") {
            const kit::FRect r = F(h.rc);
            kit::roundFill(r_, {r.x, r.y, r.w, r.h + 3}, 3, K().bg);
            kit::fill(r_, {r.x + 2, r.y, r.w - 4, 1}, K().accent);
            std::string doc = viewer_.worldTitle().empty() ? std::string("Untitled") : viewer_.worldTitle();
            doc = kit::fit(doc, kTxt, r.w - 18);
            kit::textMid(r_, doc, r.x + 7, r.y, r.h, kTxt, K().text);
            if (dirty_) kit::circle(r_, r.x + r.w - 7, r.y + r.h / 2, 1.6f, K().accent);
            if (hover) hoverName_ = viewer_.worldTitle() + "  -  " + LevelViewer::stageName(viewer_.stage()) + (dirty_ ? "  (unsaved)" : "");
        } else if (c == "classic") {
            kit::roundFill(r_, F(h.rc), 3, hover ? K().accent : K().button);
            kit::roundFrame(r_, F(h.rc), 3, 0.75f, hover ? K().focus : K().accent);
            const bool original = edlook::index() == edlook::Classic;
            const char* label = original ? (h.rc.w > 40 ? "Use Revival" : "Revival") : (h.rc.w > 40 ? "Use Original" : "Original");
            kit::textMid(r_, label, h.rc.x + h.rc.w / 2.f, h.rc.y, h.rc.h,
                         kTxt, hover ? K().accentText : K().text, kit::Align::Center, kit::Weight::Bold);
            if (hover) hoverName_ = original ? "Switch to the Revival editor" : "Switch to the original MapEditor ribbon";
        } else if (c == "undo" || c == "redo") {
            const bool can = c == "undo" ? !undo_.empty() : !redo_.empty();
            if (hover && can) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
            const kit::Argb col = can ? K().icon : K().iconOff;
            kit::icon(r_, c == "undo" ? kit::Icon::Undo : kit::Icon::Redo, h.rc.x + h.rc.w / 2.0f, h.rc.y + h.rc.h / 2.0f, 8, col);
            if (hover) hoverName_ = c == "undo" ? "Undo  [Ctrl+Z]" : "Redo  [Ctrl+Y]";
        } else if (c == "play") {
            const kit::FRect r = F(h.rc);
            const float press = hover && (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) ? 0.5f : 0;
            kit::shadow(r_, r, kit::rSmall, 1);
            kit::roundFill(r_, r.moved(0, press), kit::rSmall, hover ? kit::mix(K().accent, 0xFFFFFFFF, 0.12f) : K().accent);
            kit::icon(r_, kit::Icon::Play, r.x + 8, r.y + r.h / 2 + press, 6, K().accentText);
            if (r.w > 30) {
                kit::textMid(r_, "Play test", r.x + 14, r.y + press, r.h, kTxt, K().accentText, kit::Align::Left, kit::Weight::Bold);
                kit::textMid(r_, Prompt::pick("F5", "{Y}"), r.x + r.w - 4, r.y + press, r.h, kTiny, kit::withAlpha(K().accentText, 0.75f), kit::Align::Right);
            }
            if (hover) hoverName_ = Prompt::pick("Play test  [F5]   from the start point: F6   from the cursor: Ctrl+Enter", "Play test from the start point ({Y})");
        } else if (c.rfind("lay:", 0) == 0) {
            const int i = c[4] - '0';
            const int sel = edlook::index() == edlook::Classic ? 2 : shellPreset_;
            if (i == 0) {  // the track behind the three
                const UiRect a = h.rc, b = hits[static_cast<size_t>(&h - hits.data() + 2)].rc;
                kit::roundFill(r_, {a.x - 2.0f, a.y - 1.0f, static_cast<float>(b.x + b.w - a.x + 4), a.h + 2.0f}, kit::rSmall, K().bg);
            }
            const float glide = anim::ease(hashId("layseg"), static_cast<float>(sel), anim::kSnappy);
            if (i == 0) {
                const float x = h.rc.x + glide * h.rc.w;
                kit::roundFill(r_, {x, static_cast<float>(h.rc.y), static_cast<float>(h.rc.w), static_cast<float>(h.rc.h)}, kit::rSmall, K().accent);
            }
            const std::string label = h.rc.w > 26 ? kLayoutNames[i] : std::string(1, kLayoutNames[i][0]);
            kit::textMid(r_, label, h.rc.x + h.rc.w / 2.0f, h.rc.y, h.rc.h, kSmall, i == sel ? K().accentText : K().textDim, kit::Align::Center, kit::Weight::Bold);
            if (hover) hoverName_ = std::string("Layout: ") + kLayoutNames[i];
        } else if (c == "qsearch") {
            const kit::FRect r = F(h.rc);
            kit::roundFill(r_, r, 3, K().bg);
            kit::roundFrame(r_, r, 3, 0.5f, hover ? K().focus : K().border);
            kit::icon(r_, kit::Icon::Search, r.x + 7, r.y + r.h / 2, 6, K().textDim);
            if (r.w > 30) {
                kit::textMid(r_, "Find anything", r.x + 13, r.y, r.h, kSmall, K().textDim);
                kit::textMid(r_, "Ctrl K", r.x + r.w - 4, r.y, r.h, kTiny, K().textDim, kit::Align::Right);
            }
            if (hover) hoverName_ = "Find any object  [Ctrl+K]";
        }
    }
}

void Editor::drawStatusBar() {
    const UiRect s = statusRect();
    kit::fill(r_, F(s), K().panelAlt);
    kit::fill(r_, {0, static_cast<float>(s.y), static_cast<float>(s.w), 0.5f}, K().border);
    int x = 0;
    for (const DockHit& h : statusHits()) {
        const bool hover = h.rc.contains(mouseX_, mouseY_);
        if (h.cmd.rfind("stage", 0) == 0 && h.cmd.size() == 6) {
            const int st = h.cmd[5] - '0';
            const bool on = st == viewer_.stage();
            const bool exists = st == 0 || viewer_.stageExists(st);
            if (on) kit::roundFill(r_, F(h.rc), kit::rSmall, K().bg);
            else if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
            if (on) kit::fill(r_, {h.rc.x + 2.0f, h.rc.y + h.rc.h - 1.0f, h.rc.w - 4.0f, 1}, K().accent);
            kit::textMid(r_, st == 0 ? "Main" : "Sub " + std::to_string(st), h.rc.x + h.rc.w / 2.0f, h.rc.y, h.rc.h, kSmall,
                         on ? K().text : exists ? K().textDim : kit::withAlpha(K().textDim, 0.5f), kit::Align::Center);
            if (hover) hoverName_ = exists || st == 0 ? LevelViewer::stageName(st) : LevelViewer::stageName(st) + " (empty: click to make it)";
            x = h.rc.x + h.rc.w + 6;
        } else if (h.cmd == "style") {
            if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
            kit::textMid(r_, styleThemeText(), h.rc.x + h.rc.w / 2.0f, h.rc.y, h.rc.h, kSmall, K().text, kit::Align::Center);
            if (hover) hoverName_ = "Change style / theme  [T]";
        } else if (h.cmd == "zoomchip") {
            if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
            const double px = screenLayout().worldPx;  // screen pixels per game pixel
            char mult[16];
            SDL_snprintf(mult, sizeof mult, std::abs(px - std::round(px)) < 0.05 ? "%.0fx" : "%.1fx", px);
            kit::textMid(r_, std::to_string(zoom_) + "%  " + mult, h.rc.x + h.rc.w / 2.0f, h.rc.y, h.rc.h, kSmall, K().text, kit::Align::Center, kit::Weight::Bold);
            if (hover) hoverName_ = "Zoom: click for 100%  [wheel, = / -]";
        } else if (h.cmd == "sbzoom-" || h.cmd == "sbzoom+") {
            if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
            const float cx = h.rc.x + h.rc.w / 2.0f, cy = h.rc.y + h.rc.h / 2.0f;
            kit::line(r_, cx - 2.5f, cy, cx + 2.5f, cy, 1, K().icon);
            if (h.cmd == "sbzoom+") kit::line(r_, cx, cy - 2.5f, cx, cy + 2.5f, 1, K().icon);
            if (hover) hoverName_ = h.cmd == "sbzoom+" ? "Zoom in  [=, wheel]" : "Zoom out  [-, wheel]";
        }
    }
    // Middle: tool, cursor tile, selection.
    std::string info;
    for (const RailTool& t : kRail)
        if (commandOn(t.id)) info = t.label;
    if (tool_ == Tool::Draw) info += ": " + std::string(current_.name);
    int wx, wy;
    if (worldAt(mouseX_, mouseY_, wx, wy))
        info += "    GAME " + std::to_string(wx) + ", " + std::to_string(wy) + "    TILE " + std::to_string(wx / T) + ", " + std::to_string(wy / T);
    info += "    Camera " + std::to_string(static_cast<int>(camX_)) + ", " + std::to_string(static_cast<int>(camY_));
    if (region_.valid()) info += "    Selection " + std::to_string(region_.x1 - region_.x0 + 1) + " x " + std::to_string(region_.y1 - region_.y0 + 1);
    else if (selected_.valid()) info += "    " + std::to_string(extraSel_.size() + 1) + " selected";
    // The info line ends where the right-hand chips (style, zoom) begin: at 400x240 it ran under them.
    float rightEdge = static_cast<float>(s.w) - 2;
    for (const DockHit& h : statusHits())
        if (!(h.cmd.rfind("stage", 0) == 0 && h.cmd.size() == 6) && h.rc.x > x) rightEdge = std::min(rightEdge, static_cast<float>(h.rc.x));
    kit::textMid(r_, kit::fit(info, kSmall, std::max(10.0f, std::min(uiW() * 0.45f, rightEdge - static_cast<float>(x) - 6))), static_cast<float>(x), s.y, s.h, kSmall, K().textDim);
}

void Editor::drawHotbar() {
    const UiRect b = hotbarRect();
    const float rise = anim::ease(hashId("hotbarIn"), 0, anim::kGentle);
    (void)rise;
    kit::shadow(r_, F(b), kit::rWindow, 2);
    kit::roundFill(r_, F(b), kit::rWindow, kit::withAlpha(K().panel, 0.95f));
    kit::roundFrame(r_, F(b), kit::rWindow, 0.5f, K().rim);
    const int cur = hotbar_.current();
    // the accent rim glides to the current slot
    const float rx = anim::ease(hashId("hotbarRim"), static_cast<float>(hotbarSlotRect(cur).x), anim::kSnappy);
    for (int i = 0; i < hotbar_.shown(); ++i) {
        const UiRect s = hotbarSlotRect(i);
        const Hotbar::Slot& slot = hotbar_.slot(i);
        const bool hover = s.contains(mouseX_, mouseY_);
        const float scale = anim::ease(hashId("slot" + std::to_string(i)), i == cur ? 1.08f : hover ? 1.03f : 1.0f, anim::kSnappy);
        const kit::FRect fr = F(s).scaled(scale);
        kit::roundFill(r_, fr, kit::rCard, i == cur ? kit::mix(K().bg, K().accent, 0.15f) : hover ? K().hover : K().bg);
        kit::roundFrame(r_, fr, kit::rCard, 0.5f, K().border);
        if (slot.type)
            if (const PaletteEntry* e = editorEntry(slot.type)) {
                drawEntryIconAt(*e, fr.x + (fr.w - 20) / 2, fr.y + (fr.h - 20) / 2, 20);
                if (hover) hoverName_ = std::string(e->name) + statusNote(e->type) + "  [" + std::to_string((i + 1) % 10) + "]";
            }
        kit::text(r_, std::to_string((i + 1) % 10), fr.x + 2, fr.y + 0.5f, kTiny, K().textDim, kit::Align::Left, kit::Weight::Bold);
        if (hotbar_.isRecentSlot(i)) {  // Recent: a small clock badge
            kit::ring(r_, fr.x + fr.w - 4, fr.y + 4, 2.2f, 0.6f, K().textDim);
            kit::line(r_, fr.x + fr.w - 4, fr.y + 4, fr.x + fr.w - 4, fr.y + 2.6f, 0.5f, K().textDim);
        }
        // the name under the slot
        std::string name = slot.type ? (editorEntry(slot.type) ? editorEntry(slot.type)->name : std::string("Tile")) : std::string();
        name = kit::fit(name, kTiny, kSlot + 2.0f);
        kit::text(r_, name, s.x + s.w / 2.0f, s.y + s.h + 1.5f, kTiny, i == cur ? K().text : K().textDim, kit::Align::Center);
    }
    {
        const UiRect s = hotbarSlotRect(cur);
        kit::roundFrame(r_, {rx, static_cast<float>(s.y), static_cast<float>(s.w), static_cast<float>(s.h)}, kit::rCard, 1, K().accent, 0.5f);
    }
    // Inventory button
    const UiRect iv = hotbarInvRect();
    const bool ih = iv.contains(mouseX_, mouseY_);
    kit::roundFill(r_, F(iv), kit::rCard, ih ? kit::mix(K().accent, 0xFFFFFFFF, 0.12f) : K().accent);
    {  // a chest: lid + body + latch
        const float cx = iv.x + iv.w / 2.0f, cy = iv.y + iv.h / 2.0f - 2;
        kit::roundFrame(r_, {cx - 6, cy - 4, 12, 4}, 1, 1, K().accentText);
        kit::roundFrame(r_, {cx - 6, cy, 12, 6}, 1, 1, K().accentText);
        kit::fill(r_, {cx - 1, cy - 1, 2, 3}, K().accentText);
    }
    kit::text(r_, "Inventory", iv.x + iv.w / 2.0f, iv.y + iv.h - 7.5f, kTiny, K().accentText, kit::Align::Center, kit::Weight::Bold);
    if (ih) hoverName_ = "Inventory: every object  [Ctrl+K]";  // #84: E is the Eraser
    // saved bars: four dots
    for (int i = 0; i < Hotbar::kBars; ++i) {
        const float x = static_cast<float>(iv.x + iv.w + 5), y = iv.y + 4 + i * 6.0f;
        kit::circle(r_, x, y, 1.6f, i == hotbar_.bar() ? K().accent : K().iconOff);
        if (std::abs(mouseX_ - x) < 3 && std::abs(mouseY_ - y) < 3) hoverName_ = "Hotbar " + std::to_string(i + 1) + "  [Shift+" + std::to_string(i + 1) + "]";
    }
}

void Editor::drawGroups() {
    // splitters under the pointer glow
    for (const dock::Splitter& s : dock_->splitters())
        if ((splitDragId_ && s.split && s.split->id == splitDragId_) || U(s.rc).contains(mouseX_, mouseY_))
            kit::fill(r_, F(U(s.rc)), kit::withAlpha(K().accent, 0.6f));
    for (dock::Node* g : dock_->groups()) {
        const UiRect rc = U(g->rc);
        const bool floating = dock_->isFloating(g);
        if (floating) {
            kit::shadow(r_, F(rc), kit::rWindow, 3);
            kit::roundFill(r_, F(rc), kit::rWindow, K().panel);
        } else {
            kit::fill(r_, F(rc), K().panel);
        }
        const bool strip = g->collapsed && !floating && rc.h > dock::Layout::kHeader;
        if (strip) {  // a folded side strip: vertical icon rail (replaces truncated "Ob Mi La" text, Anthony)
            for (const DockHit& h : headerHits())
                if (h.panel == static_cast<int>(g->id)) {
                    const bool hover = h.rc.contains(mouseX_, mouseY_);
                    if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
                    const std::string name = h.cmd.substr(5);
                    dock::Panel tp{};
                    dock::panelFromName(name, tp);
                    kit::icon(r_, panelIcon(tp), h.rc.x + h.rc.w / 2.0f, h.rc.y + h.rc.h / 2.0f, 8.0f, hover ? K().accent : K().icon);
                    if (hover) hoverName_ = name + " (click to open)";
                }
            continue;
        }
        // header
        const UiRect hr{rc.x, rc.y, rc.w, dock::Layout::kHeader};
        kit::fill(r_, F(hr), K().panelAlt);
        for (int dy = 0; dy < 3; ++dy)  // the 6-dot grip
            for (int dx = 0; dx < 2; ++dx) kit::circle(r_, hr.x + 3.0f + dx * 2.5f, hr.y + 4.0f + dy * 2.5f, 0.55f, K().textDim);
        for (const DockHit& h : headerHits()) {
            if (h.panel != static_cast<int>(g->id)) continue;
            const bool hover = h.rc.contains(mouseX_, mouseY_);
            if (h.cmd.rfind("ptab:", 0) == 0) {
                const std::string name = h.cmd.substr(5);
                const bool on = g->tabs[static_cast<size_t>(g->active)] == [&] { dock::Panel p{}; dock::panelFromName(name, p); return p; }();
                if (on && g->tabs.size() > 1) kit::roundFill(r_, F(h.rc).inset(0, 1), kit::rSmall, K().bg);
                dock::Panel tp{};
                dock::panelFromName(name, tp);
                if (h.rc.w <= 13) kit::icon(r_, panelIcon(tp), h.rc.x + h.rc.w / 2.0f, h.rc.y + h.rc.h / 2.0f, 7, hover ? K().text : K().textDim);
                else kit::textMid(r_, kit::fit(name, kSmall, h.rc.w - 6.0f), h.rc.x + 4.0f, h.rc.y, h.rc.h, kSmall, on ? K().text : K().textDim, kit::Align::Left, kit::Weight::Bold);
                if (hover) hoverName_ = name + ": drag to move, double-click to float";
            } else if (h.cmd.rfind("pcol:", 0) == 0) {
                if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
                const float cx = h.rc.x + h.rc.w / 2.0f, cy = h.rc.y + h.rc.h / 2.0f;
                if (g->collapsed) kit::triangle(r_, cx - 2, cy - 2.5f, cx + 2, cy, cx - 2, cy + 2.5f, K().icon);
                else kit::triangle(r_, cx - 2.5f, cy - 1.2f, cx + 2.5f, cy - 1.2f, cx, cy + 1.8f, K().icon);
                if (hover) hoverName_ = g->collapsed ? "Open" : "Collapse";
            } else if (h.cmd.rfind("pmenu:", 0) == 0) {
                if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
                for (int k = -1; k <= 1; ++k) kit::circle(r_, h.rc.x + h.rc.w / 2.0f + k * 2.4f, h.rc.y + h.rc.h / 2.0f, 0.7f, K().icon);
                if (hover) hoverName_ = floating ? "Dock it (right)" : "Float it";
            } else if (h.cmd.rfind("pclose:", 0) == 0) {
                if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, kit::argb(0xCC3333, 0xCC));
                kit::icon(r_, kit::Icon::Close, h.rc.x + h.rc.w / 2.0f, h.rc.y + h.rc.h / 2.0f, 6.0f, hover ? kit::argb(0xFFFFFF) : K().icon);
                if (hover) hoverName_ = "Close tab";
            }
        }
        if (g->collapsed || g->tabs.empty()) continue;
        const UiRect body = panelContent(g);
        const SDL_Rect clip{body.x, body.y, body.w, body.h};
        SDL_RenderSetClipRect(r_, &clip);
        drawPanelBody(g->tabs[static_cast<size_t>(g->active)], body);
        SDL_RenderSetClipRect(r_, nullptr);
        if (!floating) {  // the divider against the canvas side
            kit::fill(r_, {static_cast<float>(rc.x), static_cast<float>(rc.y), 0.5f, static_cast<float>(rc.h)}, K().border);
            kit::fill(r_, {static_cast<float>(rc.x + rc.w) - 0.5f, static_cast<float>(rc.y), 0.5f, static_cast<float>(rc.h)}, K().border);
            kit::fill(r_, {static_cast<float>(rc.x), static_cast<float>(rc.y + rc.h) - 0.5f, static_cast<float>(rc.w), 0.5f}, K().border);
        } else {
            kit::roundFrame(r_, F(rc), kit::rWindow, 0.5f, K().rim);
        }
    }
}

void Editor::drawPropGrid(const std::string& title, const std::vector<Field>& fields, const json& data, int focus, UiRect rc) {
    kit::textMid(r_, kit::fit(title, kTxt, rc.w - 10.0f), rc.x + 6.0f, rc.y + 2.0f, 12, kTxt, K().text, kit::Align::Left, kit::Weight::Bold);
    const int top = rc.y + 16;  // handlePanelEvent's rows
    for (size_t i = 0; i < fields.size(); ++i) {
        const int y = top + static_cast<int>(i) * kRow;
        if (y + kRow > rc.y + rc.h) break;
        const UiRect row{rc.x + 2, y - 1, rc.w - 4, kRow};
        const bool f = static_cast<int>(i) == focus && panelHasKeys_;
        const bool hover = row.contains(mouseX_, mouseY_);
        if (hover || f) kit::roundFill(r_, F(row), kit::rSmall, K().hover);
        const Field& fd = fields[i];
        kit::textMid(r_, kit::fit(fd.label, kSmall, rc.w * 0.48f), row.x + 4.0f, row.y, row.h, kSmall, f ? K().text : K().textDim);
        const float vx = row.x + row.w - 4.0f;
        if (fd.kind == Field::Bool) {
            const bool on = fieldValue(fd, data) == "Yes";
            kit::toggle(r_, hashId(title + fd.key), vx - 12, row.y + (row.h - 7) / 2.0f, on);
            continue;
        }
        std::string v = fieldValue(fd, data);
        v = kit::fit(v, kSmall, rc.w * 0.46f);
        const bool steps = (fd.kind != Field::Text && fd.kind != Field::Music) || !fd.options.empty();
        if (steps && hover) {
            kit::textMid(r_, "<", row.x + row.w * 0.5f, row.y, row.h, kSmall, K().textDim);
            kit::textMid(r_, ">", vx, row.y, row.h, kSmall, K().textDim, kit::Align::Right);
            kit::textMid(r_, v, vx - 6, row.y, row.h, kSmall, K().text, kit::Align::Right);
        } else {
            kit::textMid(r_, v, vx, row.y, row.h, kSmall, K().text, kit::Align::Right);
        }
    }
    if (fields.empty()) kit::textMid(r_, "Nothing to set here", rc.x + rc.w / 2.0f, top, 12, kSmall, K().textDim, kit::Align::Center);
}

void Editor::drawPanelBody(dock::Panel p, UiRect rc) {
    if (p == dock::Panel::Properties) { drawPropertyGrid(rc); return; }
    if (p == dock::Panel::Minimap) { drawMinimap(rc); return; }
    const auto list = p == dock::Panel::Objects ? listEntries() : std::vector<ListEntry>{};
    for (const DockHit& h : panelHits(p, rc)) {
        const bool hover = h.rc.contains(mouseX_, mouseY_);
        const std::string& c = h.cmd;
        if (c.rfind("label:", 0) == 0) {
            kit::textMid(r_, kit::fit(c.substr(6), kTiny, h.rc.w, kit::Weight::Bold), static_cast<float>(h.rc.x), h.rc.y, h.rc.h, kTiny, K().textDim, kit::Align::Left, kit::Weight::Bold);
            continue;
        }
        if (c == "search") {
            kit::roundFill(r_, F(h.rc), 3, K().bg);
            kit::roundFrame(r_, F(h.rc), 3, searching_ ? 1.0f : 0.5f, searching_ ? K().accent : hover ? K().focus : K().border);
            kit::icon(r_, kit::Icon::Search, h.rc.x + 7.0f, h.rc.y + h.rc.h / 2.0f, 6, K().textDim);
            const std::string shown = search_.empty() && !searching_ ? std::string("Search objects  /") : search_ + (searching_ && (ticks_ / 30) % 2 ? "|" : "");
            kit::textMid(r_, shown, h.rc.x + 13.0f, h.rc.y, h.rc.h, kSmall, search_.empty() ? K().textDim : K().text);
            continue;
        }
        const bool pal = c == "pal" || h.tab >= 3;
        if (pal) {
            PaletteEntry e = h.entry;
            if (h.tab >= 3) {
                const auto vs = shownVariants(h.tab, h.panel, h.button);
                auto it = variant_.find(h.tab * 10000 + h.panel * 100 + h.button);
                const int vi = it == variant_.end() ? 0 : std::clamp(it->second, 0, static_cast<int>(vs.size()) - 1);
                e = vs[static_cast<size_t>(vi)];
                if (vs.size() > 1) kit::triangle(r_, h.rc.x + h.rc.w - 1.0f, h.rc.y + h.rc.h - 4.0f, h.rc.x + h.rc.w - 1.0f, h.rc.y + h.rc.h - 1.0f, h.rc.x + h.rc.w - 4.0f, h.rc.y + h.rc.h - 1.0f, K().textDim);
                if (hover) hoverName_ = std::string(e.name) + statusNote(e.type) + (vs.size() > 1 ? "  (right-click: next)" : e.type == 3068 && *e.tpl ? "  (right-click: edit)" : "");
            } else if (hover) {
                hoverName_ = std::string(e.name) + statusNote(e.type) + "  (middle-click: pin)";
            }
            const bool on = e.type == current_.type && std::string(e.tpl) == current_.tpl && tool_ == Tool::Draw;
            kit::roundFill(r_, F(h.rc), kit::rCard, on ? kit::mix(K().bg, K().accent, 0.15f) : hover ? K().hover : K().bg);
            kit::roundFrame(r_, F(h.rc), kit::rCard, on ? 1.0f : 0.5f, on ? K().accent : K().border);
            drawEntryIconAt(e, h.rc.x + 3.0f, h.rc.y + 3.0f, 16);
            newTag(newKey(e), F(h.rc), hover);
            continue;
        }
        if (c.rfind("cat:", 0) == 0 || c.rfind("stage", 0) == 0 || c == "locktiles" || c == "lockitems" || c == "lockobj" ||
            c == "locksemi" || c == "lockpixel" || c == "lockwater" || c == "hidesemi" || c == "hidepixel" || c == "hidewater" ||
            c == "hidetiles" || c == "hideitems" || c == "hideobj" || c == "grid" || c == "boundary" || c == "trail") {
            const bool on = c.rfind("cat:", 0) == 0 ? std::stoi(c.substr(4)) == std::max(3, tab_) : commandOn(c);
            std::string text;
            if (c.rfind("cat:", 0) == 0) text = tabLabel(paletteTabs()[static_cast<size_t>(std::stoi(c.substr(4)) - 3)].name);
            else if (c.rfind("stage", 0) == 0) text = c == "stage0" ? "Main" : "Sub " + c.substr(5);
            else if (c.size() > 4 && (c.substr(4) == "semi" || c.substr(4) == "pixel" || c.substr(4) == "water")) text = c.substr(4) == "semi" ? "Platforms" : c.substr(4) == "pixel" ? "Pixel art" : "Rivers";
            else if (c.rfind("lock", 0) == 0 || c.rfind("hide", 0) == 0) text = c.substr(4) == "obj" ? "Objects" : c.substr(4) == "tiles" ? "Tiles" : "Items";
            else text = c == "grid" ? "Grid" : c == "boundary" ? "Boundary" : "Trail";
            kit::roundFill(r_, F(h.rc), h.rc.h / 2.0f, on ? K().accent : hover ? K().hover : K().panelAlt);
            kit::textMid(r_, text, h.rc.x + h.rc.w / 2.0f, h.rc.y, h.rc.h, kTiny, on ? K().accentText : K().textDim, kit::Align::Center, kit::Weight::Bold);
            continue;
        }
        if (c.rfind("layer:", 0) == 0 || c == "layersreset") {
            if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
            if (c == "layersreset") { kit::textMid(r_, "Show every layer", h.rc.x + 4.0f, h.rc.y, h.rc.h, kSmall, K().textDim); continue; }
            static const char* const kLayerNames[] = {"Far background", "Background", "Back decorations", "Tiles", "Items",
                                                      "Objects", "Enemies", "Front decorations", "Foreground"};
            const int i = std::stoi(c.substr(6));
            const bool vis = commandOn(c);
            kit::icon(r_, kit::Icon::Eye, h.rc.x + 5.0f, h.rc.y + h.rc.h / 2.0f, 6, vis ? K().icon : K().iconOff);
            kit::textMid(r_, i >= 0 && i < 9 ? kLayerNames[i] : "Layer", h.rc.x + 12.0f, h.rc.y, h.rc.h, kSmall, vis ? K().text : K().textDim);
            continue;
        }
        if (c.rfind("obj:", 0) == 0) {
            const size_t i = std::stoul(c.substr(4));
            if (i >= list.size()) continue;
            const ListEntry& le = list[i];
            const bool sel = le.ref.valid() && le.ref == selected_;
            if (sel) kit::roundFill(r_, F(h.rc), kit::rSmall, kit::mix(K().bg, K().accent, 0.25f));
            else if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
            if (const PaletteEntry* e = editorEntry(le.type)) drawEntryIconAt(*e, h.rc.x + 1.0f, h.rc.y + 1.0f, 8);
            kit::textMid(r_, kit::fit(le.name, kSmall, h.rc.w - 40.0f), h.rc.x + 11.0f, h.rc.y, h.rc.h, kSmall, K().text);
            kit::textMid(r_, std::to_string(le.tx) + "," + std::to_string(le.ty), h.rc.x + h.rc.w - 2.0f, h.rc.y, h.rc.h, kTiny, K().textDim, kit::Align::Right);
            continue;
        }
        if (c.rfind("hist:", 0) == 0 || c.rfind("redo:", 0) == 0) {
            const bool isRedo = c[0] == 'r';
            const size_t i = std::stoul(c.substr(5));
            std::string what = isRedo ? (i < redoNames_.size() ? redoNames_[redoNames_.size() - 1 - i] : "Edit")
                                      : (i < undoNames_.size() ? undoNames_[i] : "Edit");
            if (hover) kit::roundFill(r_, F(h.rc), kit::rSmall, K().hover);
            kit::circle(r_, h.rc.x + 4.0f, h.rc.y + h.rc.h / 2.0f, 1.5f, isRedo ? K().iconOff : K().accent);
            kit::textMid(r_, kit::fit(what, kSmall, std::max(0, h.rc.w - 10)), h.rc.x + 9.0f, h.rc.y, h.rc.h, kSmall, isRedo ? K().textDim : K().text);
            continue;
        }
    }
    if (p == dock::Panel::History && undo_.empty() && redo_.empty())
        kit::textMid(r_, kit::fit("No changes yet", kSmall, std::max(0, rc.w - 4)), rc.x + rc.w / 2.0f, rc.y + 18.0f, 12, kSmall, K().textDim, kit::Align::Center);
}

void Editor::drawMinimap(UiRect rc) {
    const Level& lv = viewer_.level();
    if (lv.widthTiles <= 0 || lv.heightTiles <= 0 || rc.w < 8 || rc.h < 8) return;
    const float s = std::min((rc.w - 6.0f) / lv.widthTiles, (rc.h - 6.0f) / lv.heightTiles);
    const float ox = rc.x + (rc.w - lv.widthTiles * s) / 2, oy = rc.y + (rc.h - lv.heightTiles * s) / 2;
    kit::fill(r_, {ox, oy, lv.widthTiles * s, lv.heightTiles * s}, kit::mix(K().bg, 0xFF5C94FC, 0.35f));  // sky
    // Tiles: runs of solid cells per row as one rect each (cheap enough every frame).
    for (int y = 0; y < lv.heightTiles; ++y) {
        int run = -1;
        for (int x = 0; x <= lv.widthTiles; ++x) {
            const bool solid = x < lv.widthTiles && lv.tileAt(x, y) != 0;
            if (solid && run < 0) run = x;
            if (!solid && run >= 0) {
                kit::fill(r_, {ox + run * s, oy + y * s, (x - run) * s, s}, 0xFFB86F32);
                run = -1;
            }
        }
    }
    const json& raw = viewer_.levelData();
    if (auto it = raw.find("Enemy"); it != raw.end() && it->is_array())
        for (const json& o : *it) kit::fill(r_, {ox + static_cast<float>(o.value("X", 0.0) / T * s), oy + static_cast<float>(o.value("Y", 0.0) / T * s) - s, std::max(1.0f, s), std::max(1.0f, s)}, 0xFFE04040);
    // the view
    const ScreenLayout& sl = screenLayout();
    const kit::FRect view{ox + static_cast<float>(camX_ / T * s), oy + static_cast<float>(camY_ / T * s), sl.worldW / static_cast<float>(T) * s, sl.worldH / static_cast<float>(T) * s};
    kit::roundFrame(r_, view, 1, 0.8f, K().accent);
    if (rc.contains(mouseX_, mouseY_)) hoverName_ = "Minimap: click or drag to move the view";
}

void Editor::drawCanvasChrome() {
    const UiRect c = canvasRect();
    int wx = 0, wy = 0;
    const bool over = mode_ == Mode::Edit && !invOpen_ && worldAt(mouseX_, mouseY_, wx, wy);
    const ScreenLayout& s = screenLayout();
    auto toUi = [&](double worldX, double worldY, float& ux, float& uy) {
        ux = static_cast<float>((s.worldX + (worldX - std::floor(camX_)) * s.worldPx) / s.uiScale);
        uy = static_cast<float>((s.worldY + (worldY - std::floor(camY_)) * s.worldPx) / s.uiScale);
    };
    const float tile = static_cast<float>(T * s.worldPx / s.uiScale);
    // Box select marquee: accent 1 px, 10% fill.
    if (boxSelecting_ || padSelect_) {
        float ax, ay, bx, by;
        int ex = wx, ey = wy;
        if (!over) { ex = boxX0_; ey = boxY0_; }
        toUi(std::min(boxX0_, ex) / T * T, std::min(boxY0_, ey) / T * T, ax, ay);
        toUi((std::max(boxX0_, ex) / T + 1) * T, (std::max(boxY0_, ey) / T + 1) * T, bx, by);
        kit::fill(r_, {ax, ay, bx - ax, by - ay}, kit::withAlpha(K().accent, 0.12f));
        kit::roundFrame(r_, {ax, ay, bx - ax, by - ay}, 0, 0.5f, K().accent);
    }
    // A moving platform's path: a dotted line to where it travels, the end handle sets the distance.
    if (int ex, ey; selected_.valid() && mode_ == Mode::Edit && const_cast<Editor*>(this)->pathEnd(selected_, ex, ey)) {
        const Box b = const_cast<Editor*>(this)->extentOf(selected_).box;
        float ax, ay, bx, by;
        toUi(b.x + b.w / 2.0, b.y + b.h / 2.0, ax, ay);
        toUi(ex, ey, bx, by);
        const float len = std::hypot(bx - ax, by - ay);
        for (float t = 0; t < len; t += 4) kit::circle(r_, ax + (bx - ax) * t / len, ay + (by - ay) * t / len, 0.7f, K().accent);
        const float bw = b.w * tile / T, bh = b.h * tile / T;
        if (len > 0.5f) kit::roundFrame(r_, {bx - bw / 2, by - bh / 2, bw, bh}, 0, 0.5f, kit::withAlpha(K().accent, 0.7f));
    }
    // The selected object's resize handles (every side it can grow from).
    if (selected_.valid() && mode_ == Mode::Edit)
        for (const auto& [edges, p] : const_cast<Editor*>(this)->handlePoints(selected_)) {
            float hx, hy;
            toUi(p[0], p[1], hx, hy);
            const bool hot = std::abs(mouseX_ - hx) < 5 && std::abs(mouseY_ - hy) < 5;
            kit::circle(r_, hx, hy, hot ? 3.4f : 2.6f, 0xFFFFFFFF);
            kit::ring(r_, hx, hy, hot ? 3.4f : 2.6f, 0.8f, K().accent);
            if (hot) hoverName_ = edges == 16 ? "Drag: how far it travels" : edges == kTrackEnd || edges == kTrackStart ? "Drag this end of the track" : edges == kTrackSize ? "Drag: how big the circle is" : "Drag to resize";
        }
    // Stage size handles on the level's right and top edges (drag: more / fewer pages).
    {
        const Level& lv = viewer_.level();
        float rx, ry, tx, ty;
        toUi(lv.widthTiles * T, lv.heightTiles * T / 2.0, rx, ry);
        toUi(std::min(lv.widthTiles * T / 2.0, camX_ + s.worldW / 2.0), 0, tx, ty);
        const kit::FRect rh{rx + 1, ry - 9, 5, 18}, th{tx - 9, ty - 6, 18, 5};  // outside the edge
        for (int k = 0; k < 2; ++k) {
            const kit::FRect h = k == 0 ? rh : th;
            if (!c.contains(static_cast<int>(h.cx()), static_cast<int>(h.cy()))) continue;
            const bool hot = h.contains(static_cast<float>(mouseX_), static_cast<float>(mouseY_)) || levelDrag_ == k + 1;
            kit::roundFill(r_, h, 2, hot ? K().accent : kit::withAlpha(0xFFFFD800, 0.9f));
            if (hot) hoverName_ = k == 0 ? "Drag: make the stage wider or narrower" : "Drag: make the stage taller or shorter";
        }
        if (levelDrag_) {
            const std::string t = (levelDrag_ == 1 ? "Width: " : "Height: ") + std::to_string(levelDragPages_) + (levelDragPages_ == 1 ? " page" : " pages");
            const float w = kit::textW(t, kTiny) + 10;
            const kit::FRect chip{mouseX_ + 10.0f, mouseY_ - 14.0f, w, 10};
            kit::roundFill(r_, chip, kit::rSmall, K().accent);
            kit::textMid(r_, t, chip.x + 5, chip.y, chip.h, kTiny, K().accentText, kit::Align::Left, kit::Weight::Bold);
        } else if (over && wy < T) {
            hoverName_ = "The top of the stage: drag the yellow handle up (or Home > Taller) to make it taller";
        }
    }
    if (region_.valid() && mode_ == Mode::Edit) {  // the selection: its objects outlined, a count chip
        int tiles = 0;
        std::vector<ObjRef> objs;
        regionContents(tiles, objs);
        for (const ObjRef& ref : objs) {
            const Box b = const_cast<Editor*>(this)->extentOf(ref).box;
            float ax, ay;
            toUi(b.x, b.y, ax, ay);
            const kit::FRect ob{ax, ay, std::max(1, b.w) * tile / T, std::max(1, b.h) * tile / T};
            kit::roundFrame(r_, ob, 0, 1, K().accent, 0.5f);
        }
        float ax, ay;
        toUi(region_.x0 * T, region_.y0 * T, ax, ay);
        std::string what = std::to_string(tiles) + (tiles == 1 ? " tile" : " tiles");
        if (!objs.empty()) what += ", " + std::to_string(objs.size()) + (objs.size() == 1 ? " object" : " objects");
        what += Prompt::pick("   drag to move - Del - Ctrl+C / D", "   hold {OK} to move - {X} menu");
        const float w = kit::textW(what, kTiny) + 10;
        const kit::FRect chip{std::max(static_cast<float>(c.x + 2), ax), std::max(static_cast<float>(c.y + 2), ay - 12), w, 10};
        kit::shadow(r_, chip, kit::rSmall, 2);
        kit::roundFill(r_, chip, kit::rSmall, K().accent);
        kit::textMid(r_, what, chip.x + 5, chip.y, chip.h, kTiny, K().accentText, kit::Align::Left, kit::Weight::Bold);
    }
    if (over && !leftDown_ && !rightDown_ && !panning_ && !spaceHeld_) {
        // Hover outline on what a click would hit: 1 px white + 1 px black, corner ticks.
        const ObjRef ref = objectAt(wx, wy);
        kit::FRect box;
        if (ref.valid() && tool_ == Tool::Draw && const_cast<Editor*>(this)->onBodyBorder(ref, wx, wy))
            hoverName_ = "Drag its edge to move it (inside, the brush paints)";
        if (ref.valid()) {
            const Extent ex = const_cast<Editor*>(this)->extentOf(ref);
            float ax, ay;
            toUi(ex.box.x, ex.box.y, ax, ay);
            box = {ax, ay, std::max(1, ex.box.w) * tile / T, std::max(1, ex.box.h) * tile / T};
            if (const json* o = const_cast<Editor*>(this)->objectJson(ref))
                if (const PaletteEntry* e = editorEntryOf(*o)) hoverName_ = std::string(e->name) + "  (click: Properties, right-click: menu)";
        } else {
            float ax, ay;
            toUi(wx / T * T, wy / T * T, ax, ay);
            box = {ax, ay, tile, tile};
        }
        const bool somethingThere = ref.valid() || viewer_.level().tileAt(wx / T, wy / T) != 0 || viewer_.itemAt(wx / T, wy / T) != 0;
        if (ref.valid() || viewer_.itemAt(wx / T, wy / T) != 0) {  // the "Edit" pencil (click opens Properties)
            const float px = box.r() + 1, py = box.y - 7;
            kit::circle(r_, px, py, 4.2f, K().accent);
            kit::icon(r_, kit::Icon::Pencil, px, py, 6, K().accentText);
        }
        if (somethingThere || tool_ != Tool::Draw) {
            kit::roundFrame(r_, box, 0, 0.5f, 0xFF000000, 0.5f);
            kit::roundFrame(r_, box, 0, 0.5f, 0xFFFFFFFF);
            const float a = std::min(4.0f, box.w / 3);
            for (int k = 0; k < 4; ++k) {  // corner ticks
                const float x = k % 2 ? box.r() + 1.5f : box.x - 1.5f, y = k / 2 ? box.b() + 1.5f : box.y - 1.5f;
                const float dx = k % 2 ? -a : a, dy = k / 2 ? -a : a;
                kit::line(r_, x, y, x + dx, y, 1, 0xFFFFFFFF);
                kit::line(r_, x, y, x, y + dy, 1, 0xFFFFFFFF);
            }
        }
        // Readout chip by the cursor: the tile.
        const std::string ro = std::to_string(wx / T) + ", " + std::to_string(wy / T);
        const float w = kit::textW(ro, kTiny) + 8;
        const kit::FRect chip{mouseX_ + 10.0f, mouseY_ + 10.0f, w, 10};
        kit::shadow(r_, chip, kit::rSmall, 2);
        kit::roundFill(r_, chip, kit::rSmall, kit::withAlpha(0xFF0B0B0D, 0.85f));
        kit::textMid(r_, ro, chip.x + 4, chip.y, chip.h, kTiny, 0xFFFFFFFF, kit::Align::Left, kit::Weight::Bold);
    }
}

// World pass (after the level): place pops, delete puffs, undo flashes. Coordinates are world pixels in the view.
void Editor::drawEdFx() {
    const int cx = static_cast<int>(std::floor(camX_)), cy = static_cast<int>(std::floor(camY_));
    if (reduceMotion_ || edFx_.empty()) return;
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    for (const EdFx& f : edFx_) {
        const float x = static_cast<float>(f.wx - cx), y = static_cast<float>(f.wy - cy);
        if (f.kind == 0) {  // place: a white square springs 0 -> 1.15 -> 1 and fades, 4 dust pixels fly out
            const float t = std::min(1.0f, f.t / 0.22f);
            const float sc = t < 0.6f ? 1.15f * t / 0.6f : 1.15f - 0.15f * (t - 0.6f) / 0.4f;
            const float a = (1 - t) * 0.55f;
            const SDL_FRect r{x + f.w * (1 - sc) / 2, y + f.h * (1 - sc) / 2, f.w * sc, f.h * sc};
            SDL_SetRenderDrawColor(r_, 255, 255, 255, static_cast<Uint8>(a * 255));
            SDL_RenderFillRectF(r_, &r);
            const float d = 2 + t * 7;
            SDL_SetRenderDrawColor(r_, 240, 230, 210, static_cast<Uint8>((1 - t) * 255));
            for (int k = 0; k < 4; ++k) {
                const SDL_FRect p{x + f.w / 2.0f + (k % 2 ? d : -d) - 1, y + f.h - 1 - t * 4 - (k / 2) * 2, 2, 2};
                SDL_RenderFillRectF(r_, &p);
            }
        } else if (f.kind == 1) {  // delete: a white puff of 6 squares
            const float t = std::min(1.0f, f.t / 0.26f);
            SDL_SetRenderDrawColor(r_, 255, 255, 255, static_cast<Uint8>((1 - t) * 230));
            for (int k = 0; k < 6; ++k) {
                const float ang = k * 1.047f + 0.4f, d = 2 + t * 10, sz = 5 * (1 - t) + 1;
                const SDL_FRect p{x + f.w / 2.0f + std::cos(ang) * d - sz / 2, y + f.h / 2.0f + std::sin(ang) * d - sz / 2, sz, sz};
                SDL_RenderFillRectF(r_, &p);
            }
        } else {  // flash
            const float t = std::min(1.0f, f.t / 0.12f);
            SDL_SetRenderDrawColor(r_, 255, 255, 255, static_cast<Uint8>((1 - t) * 160));
            const SDL_FRect r{x, y, static_cast<float>(f.w), static_cast<float>(f.h)};
            SDL_RenderFillRectF(r_, &r);
        }
    }
}

UiRect Editor::popoverRect() const {
    const json* o = const_cast<Editor*>(this)->objectJson(pop_.ref);
    const int rows = o ? std::min(6, static_cast<int>(objectFields(*o).size())) : 0;
    const int w = 140, h = 16 + std::max(1, rows) * kRow + 22;
    const ScreenLayout& s = screenLayout();
    const int ax = static_cast<int>((s.worldX + ((pop_.tx + 1) * T - std::floor(camX_)) * s.worldPx) / s.uiScale) + 6;
    const int ay = static_cast<int>((s.worldY + (pop_.ty * T - std::floor(camY_)) * s.worldPx) / s.uiScale) - 8;
    const UiRect c = canvasRect();
    int x = ax, y = ay;
    if (x + w > c.x + c.w - 4) x = static_cast<int>((s.worldX + (pop_.tx * T - std::floor(camX_)) * s.worldPx) / s.uiScale) - 6 - w;
    x = std::clamp(x, c.x + 4, std::max(c.x + 4, c.x + c.w - 4 - w));
    y = std::clamp(y, c.y + 4, std::max(c.y + 4, c.y + c.h - 4 - h));
    return {x, y, w, h};
}

void Editor::drawPopover() {
    json* o = objectJson(pop_.ref);
    if (!o) { pop_.open = false; return; }
    const UiRect p = popoverRect();
    const float open = anim::ease(hashId("popover"), 1, anim::kSnappy);
    kit::window(r_, F(p), std::clamp(open, 0.0f, 1.0f));
    // tail toward the object
    const ScreenLayout& s = screenLayout();
    const float objX = static_cast<float>((s.worldX + ((pop_.tx + 0.5) * T - std::floor(camX_)) * s.worldPx) / s.uiScale);
    const float ty = p.y + 14.0f;
    if (objX > p.x + p.w) kit::triangle(r_, p.x + p.w - 0.5f, ty - 4, p.x + p.w + 4.0f, ty, p.x + p.w - 0.5f, ty + 4, K().window);
    else if (objX < p.x) kit::triangle(r_, p.x + 0.5f, ty - 4, p.x - 4.0f, ty, p.x + 0.5f, ty + 4, K().window);
    auto fields = objectFields(*o);
    if (fields.size() > 6) fields.resize(6);
    const int type = o->value("Type", 0);
    const PaletteEntry* e = editorEntryOf(*o);
    drawPropGrid(e ? e->name : std::to_string(type), fields, *o, pop_.focus, {p.x, p.y, p.w, p.h - 20});
    {  // close X
        const UiRect x{p.x + p.w - 12, p.y + 2, 10, 10};
        const bool h = x.contains(mouseX_, mouseY_);
        if (h) kit::roundFill(r_, F(x), kit::rSmall, K().hover);
        kit::icon(r_, kit::Icon::Close, x.x + 5.0f, x.y + 5.0f, 6, h ? K().text : K().textDim);
    }
    const UiRect all{p.x + 6, p.y + p.h - 16, p.w - 12, 12};
    const bool hover = all.contains(mouseX_, mouseY_);
    kit::roundFill(r_, F(all), kit::rSmall, hover ? K().hover : K().button);
    kit::textMid(r_, "All properties...", all.x + all.w / 2.0f, all.y, all.h, kSmall, K().text, kit::Align::Center, kit::Weight::Bold);
}

void Editor::drawDockDrag() {
    // Every compass of the group under the pointer and the edge targets; the hovered one's preview rectangle.
    const dock::DropTarget& t = pdrag_.target;
    for (const auto& [side, rc] : dock_->edgeTargets()) {
        const bool on = t.kind == dock::DropTarget::Edge && t.side == side;
        kit::roundFill(r_, F(U(rc)), kit::rSmall, on ? K().accent : kit::withAlpha(K().panelAlt, 0.9f));
        kit::roundFrame(r_, F(U(rc)), kit::rSmall, 0.5f, K().accent);
    }
    uint32_t under = 0;
    bool anyUnder = false;
    const uint32_t moving = pdrag_.moveWindow ? pdrag_.group : 0;  // the window under the pointer is the one moving
    for (const dock::Node* g : dock_->groups())
        if (g->id != moving && g->rc.contains(mouseX_, mouseY_)) { under = g->id; anyUnder = true; }
    if (anyUnder || dock_->canvas().contains(mouseX_, mouseY_))
        for (const auto& [side, rc] : dock_->compass(under)) {
            const bool on = t.kind == dock::DropTarget::OnGroup && t.side == side;
            kit::shadow(r_, F(U(rc)), kit::rSmall, 2);
            kit::roundFill(r_, F(U(rc)), kit::rSmall, on ? K().accent : kit::withAlpha(K().panelAlt, 0.95f));
            const float cx = rc.x + rc.w / 2.0f, cy = rc.y + rc.h / 2.0f;
            const kit::Argb ink = on ? K().accentText : K().accent;
            switch (side) {  // a little block on that side
                case dock::Side::Left: kit::fill(r_, {rc.x + 2.0f, rc.y + 2.0f, 3, rc.h - 4.0f}, ink); break;
                case dock::Side::Right: kit::fill(r_, {rc.x + rc.w - 5.0f, rc.y + 2.0f, 3, rc.h - 4.0f}, ink); break;
                case dock::Side::Top: kit::fill(r_, {rc.x + 2.0f, rc.y + 2.0f, rc.w - 4.0f, 3}, ink); break;
                case dock::Side::Bottom: kit::fill(r_, {rc.x + 2.0f, rc.y + rc.h - 5.0f, rc.w - 4.0f, 3}, ink); break;
                case dock::Side::Centre: kit::roundFrame(r_, {cx - 3, cy - 3, 6, 6}, 1, 1, ink); break;
            }
        }
    if (t.kind == dock::DropTarget::OnGroup || t.kind == dock::DropTarget::Edge) {
        // the preview glides between targets
        const float x = anim::ease(hashId("dockpx"), static_cast<float>(t.preview.x), anim::kSnappy);
        const float y = anim::ease(hashId("dockpy"), static_cast<float>(t.preview.y), anim::kSnappy);
        const float w = anim::ease(hashId("dockpw"), static_cast<float>(t.preview.w), anim::kSnappy);
        const float h = anim::ease(hashId("dockph"), static_cast<float>(t.preview.h), anim::kSnappy);
        kit::roundFill(r_, {x, y, w, h}, kit::rCard, kit::withAlpha(K().accent, 0.25f));
        kit::roundFrame(r_, {x, y, w, h}, kit::rCard, 1, K().accent);
    }
    if (pdrag_.moveWindow) return;  // the window itself follows the pointer
    // the ghost: 60% opacity, e3, held at the grab point (its header stays under the pointer, however wide the panel)
    const int gw = std::min(pdrag_.w, 120), gh = std::min(pdrag_.h, 90);
    const kit::FRect ghost{static_cast<float>(mouseX_ - std::min(pdrag_.offX, gw - 12)),
                           static_cast<float>(mouseY_ - std::min(pdrag_.offY, dock::Layout::kHeader - 2)), static_cast<float>(gw),
                           static_cast<float>(gh)};
    kit::Opacity op(0.6f);
    kit::shadow(r_, ghost, kit::rWindow, 3);
    kit::roundFill(r_, ghost.scaled(0.98f), kit::rWindow, K().panel);
    kit::fill(r_, {ghost.x, ghost.y, ghost.w, static_cast<float>(dock::Layout::kHeader)}, K().panelAlt);
    kit::textMid(r_, dock::panelName(pdrag_.panel), ghost.x + 8, ghost.y, dock::Layout::kHeader, kSmall, K().text, kit::Align::Left, kit::Weight::Bold);
}

// ================================================================ input

bool Editor::handlePanelClick(const DockHit& h, int button, int x, int y) {
    const std::string& c = h.cmd;
    const bool pin = button == SDL_BUTTON_MIDDLE || (SDL_GetModState() & KMOD_CTRL) != 0;
    if (c.rfind("label:", 0) == 0) return true;
    if (c == "search") { searching_ = true; SDL_StartTextInput(); return true; }
    if (c.rfind("cat:", 0) == 0) { tab_ = std::stoi(c.substr(4)); panelScroll_[static_cast<int>(dock::Panel::Palette)] = 0; sfx(UiSfx::Tab); return true; }
    if (c == "pal") {
        if (pin) toggleFavourite(h.entry.type);
        else {
            armEntry(h.entry, true);
            hotbar_.use(h.entry.type);
            paletteDrag_ = button == SDL_BUTTON_LEFT;
            dragFromX_ = x;
            dragFromY_ = y;
            dragType_ = hotbarOn_ && button == SDL_BUTTON_LEFT ? h.entry.type : 0;
            dragX0_ = x;
            dragY0_ = y;
        }
        return true;
    }
    if (h.tab >= 3) {
        const auto vs = shownVariants(h.tab, h.panel, h.button);
        if (pin) {
            auto it = variant_.find(h.tab * 10000 + h.panel * 100 + h.button);
            const int vi = it == variant_.end() ? 0 : std::clamp(it->second, 0, static_cast<int>(vs.size()) - 1);
            toggleFavourite(vs[static_cast<size_t>(vi)].type);
        } else {
            pickVariant(h, button);
            if (!*current_.tpl) hotbar_.use(current_.type);  // a custom tile lives in its "Custom" group (the hotbar keeps types only)
            paletteDrag_ = button == SDL_BUTTON_LEFT;
            dragFromX_ = x;
            dragFromY_ = y;
            dragType_ = hotbarOn_ && button == SDL_BUTTON_LEFT && !*current_.tpl ? current_.type : 0;
            dragX0_ = x;
            dragY0_ = y;
        }
        return true;
    }
    if (c.rfind("obj:", 0) == 0) {
        const auto list = listEntries();
        const size_t i = std::stoul(c.substr(4));
        if (i < list.size()) {
            jumpTo(list[i]);
            const ListEntry& le = list[i];
            addFx(2, le.tx * T, le.ty * T);
        }
        return true;
    }
    if (c.rfind("hist:", 0) == 0) {  // back to just before that step
        const int i = std::stoi(c.substr(5));
        while (static_cast<int>(undo_.size()) > i) undo();
        return true;
    }
    if (c.rfind("redo:", 0) == 0) {
        const int i = std::stoi(c.substr(5));
        for (int k = 0; k <= i && !redo_.empty(); ++k) redo();
        return true;
    }
    if (c == "minimap") return true;
    modernCommand(c);
    return true;
}

bool Editor::handleShellEvent(const SDL_Event& e) {
    if (!dock_) dock_ = std::make_unique<dock::Layout>();
    shellRelayout();
    const bool lostFocus = e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST;
    const bool escape = e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE;
    const bool release = e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT;
    const bool outside = release && (e.button.x < 0 || e.button.y < 0 || e.button.x >= uiW() || e.button.y >= uiH());
    if ((lostFocus || escape || outside) && (pdrag_.down || splitDragId_ || propSplitDrag_)) {
        if (pdrag_.lifted && pdrag_.moveWindow) {
            dock_->moveFloating(pdrag_.group, pdrag_.x0 - pdrag_.offX, pdrag_.y0 - pdrag_.offY, false);
            dockDirty_ = true;
        }
        if (splitDragId_) {
            if (auto* split = dock_->splitById(splitDragId_)) split->size = splitOriginalSize_;
            dockDirty_ = true;
        }
        pdrag_ = {};
        splitDragId_ = 0;
        propSplitDrag_ = false;
        return true;
    }
    if (ask_.open) return handleHomeAsk(e);
    if (botOpen_) return handleBotEvent(e);
    if (invOpen_) return handleInventoryEvent(e);
    if (searching_) {  // the palette panel's search box
        if (e.type == SDL_TEXTINPUT) {
            if (skipSlash_ && std::string(e.text.text) == "/") { skipSlash_ = false; return true; }
            skipSlash_ = false;
            if (search_.size() < 40) search_ += e.text.text;
            panelScroll_[static_cast<int>(dock::Panel::Palette)] = 0;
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
            return true;
        }
        if (e.type == SDL_KEYUP) return true;
        if (e.type == SDL_MOUSEBUTTONDOWN) { searching_ = false; SDL_StopTextInput(); }
    }
    if (dock_->visible(dock::Panel::Properties)) {  // the property grid: its search, value lists and keys
        const UiRect pr = panelContent(dock_->groupOf(dock::Panel::Properties));
        if (propSplitDrag_) {
            if (e.type == SDL_MOUSEMOTION) { propSplit_ = std::clamp((e.motion.x - pr.x) / static_cast<float>(std::max(1, pr.w)), 0.25f, 0.75f); return true; }
            if (e.type == SDL_MOUSEBUTTONUP) { propSplitDrag_ = false; return true; }
        }
        if (propSearching_ || propDrop_.open || e.type == SDL_KEYDOWN || e.type == SDL_MOUSEWHEEL)
            if (handlePropertyGrid(e, pr)) return true;
    }

    // ---- drags in progress ----
    // The button-up position can differ from the last motion (especially on touch).
    // Recompute the target there before committing a tab, window or splitter.
    if (e.type == SDL_MOUSEMOTION || (release && (pdrag_.down || splitDragId_))) {
        mouseX_ = release ? e.button.x : e.motion.x;
        mouseY_ = release ? e.button.y : e.motion.y;
        if (pdrag_.down) {
            // GH-20 (docking felt glitchy): a click that wobbles a few pixels is still a click, a floating window moves
            // with the pointer instead of a ghost, and letting go over the panel's own docked group changes nothing.
            if (!pdrag_.lifted && (std::abs(mouseX_ - pdrag_.x0) > 6 || std::abs(mouseY_ - pdrag_.y0) > 6)) pdrag_.lifted = true;
            if (pdrag_.lifted) {
                if (pdrag_.moveWindow) {
                    dock_->moveFloating(pdrag_.group, mouseX_ - pdrag_.offX, mouseY_ - pdrag_.offY);
                    dockDirty_ = true;
                }
                pdrag_.target = mouseX_ >= 0 && mouseY_ >= 0 && mouseX_ < uiW() && mouseY_ < uiH()
                    ? dock_->dropAt(mouseX_, mouseY_, pdrag_.panel, pdrag_.moveWindow ? pdrag_.group : 0)
                    : dock::DropTarget{};
                if (!pdrag_.moveWindow && pdrag_.target.kind == dock::DropTarget::Float)
                    if (const dock::Node* g = dock_->groupById(pdrag_.group); g && !dock_->isFloating(g) && g->rc.contains(mouseX_, mouseY_))
                        pdrag_.target = {};  // still over where it came from: no change
            }
            if (!release) return true;
        } else if (splitDragId_) {
            if (dock::Node* n = dock_->splitById(splitDragId_)) {
                const int pos = n->column ? mouseY_ : mouseX_;
                if (pos == splitStart_) n->size = splitOriginalSize_;
                else dock_->dragSplitter(n, pos - splitOffset_);
                dockDirty_ = true;
            } else {
                splitDragId_ = 0;  // the layout changed under the drag
            }
            if (release) { splitDragId_ = 0; saveUiPrefs(); }
            return true;
        }
    }
    if (e.type == SDL_MOUSEMOTION) {
        if (slotDrag_ >= 0 || dragType_) return slotDrag_ >= 0 || !paletteDrag_;
        if (menuOpen_ >= 0 && mouseY_ < kTitleH)
            for (int m = 0; m < 6; ++m)
                if (menuTitleRect(m).contains(mouseX_, mouseY_)) menuOpen_ = m;
        if (levelDrag_) {  // the stage size from the pointer (4 tiles per page step so dragging works even near the viewport edge)
            const ScreenLayout& sl = screenLayout();
            int px = 0, py = 0;
            sl.uiToWorld(mouseX_, mouseY_, px, py);
            const int wx = px + static_cast<int>(std::floor(camX_));
            const int wy = py + static_cast<int>(std::floor(camY_));
            const int step = T * 4;
            if (levelDrag_ == 1) {
                const int base = viewer_.levelData().value("MaxPage", 16);
                const int dx = wx - viewer_.level().widthTiles * T;
                const int delta = dx >= 0 ? (dx + step / 2) / step : -((-dx + step / 2) / step);
                levelDragPages_ = std::clamp(base + delta, 1, 200);
            } else {
                const int base = viewer_.levelData().value("MaxVerticalPage", 1);
                const int dy = -wy;  // dragging up (wy < 0) adds pages; dragging down (wy > 0) removes pages
                const int delta = dy >= 0 ? (dy + step / 2) / step : -((-dy + step / 2) / step);
                levelDragPages_ = std::clamp(base + delta, 1, 50);
            }
            return true;
        }
        if (minimapDrag_ && dock_->visible(dock::Panel::Minimap)) {  // dragging on the minimap moves the view
            for (dock::Node* g : dock_->groups())
                if (!g->collapsed && !g->tabs.empty() && g->tabs[static_cast<size_t>(g->active)] == dock::Panel::Minimap && panelContent(g).contains(mouseX_, mouseY_)) {
                    const UiRect rc = panelContent(g);
                    const Level& lv = viewer_.level();
                    const float s = std::min((rc.w - 6.0f) / lv.widthTiles, (rc.h - 6.0f) / lv.heightTiles);
                    const float ox = rc.x + (rc.w - lv.widthTiles * s) / 2, oy = rc.y + (rc.h - lv.heightTiles * s) / 2;
                    camX_ = (mouseX_ - ox) / s * T - screenLayout().worldW / 2.0;
                    camY_ = (mouseY_ - oy) / s * T - screenLayout().worldH / 2.0;
                    return true;
                }
        }
        return menuOpen_ >= 0;
    }
    if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
        const int x = e.button.x, y = e.button.y;
        if (pdrag_.down) {
            const bool lifted = pdrag_.lifted;
            pdrag_.down = false;
            pdrag_.lifted = false;
            if (lifted && pdrag_.moveWindow) {
                // The window was moved live. Dropped on a target: dock the whole window there (every tab, same order).
                dock::Node* g = dock_->groupById(pdrag_.group);
                const dock::DropTarget::Kind k = pdrag_.target.kind;
                if (g && (k == dock::DropTarget::OnGroup || k == dock::DropTarget::Edge)) {
                    const std::vector<dock::Panel> tabs = g->tabs;
                    const dock::Panel shownPanel = tabs[static_cast<size_t>(std::clamp(g->active, 0, static_cast<int>(tabs.size()) - 1))];
                    if (dock_->apply(pdrag_.target, tabs.front(), {})) {
                        for (size_t i = 1; i < tabs.size(); ++i)
                            if (dock::Node* to = dock_->groupOf(tabs.front())) dock_->dockTo(tabs[i], to->id, dock::Side::Centre);
                        dock_->activate(shownPanel);
                        sfx(UiSfx::Dock);
                    }
                }
                dockDirty_ = true;
                saveUiPrefs();
            } else if (lifted && pdrag_.target.kind != dock::DropTarget::None) {
                // A torn-off window opens under the pointer where the ghost was (the grab point kept inside it).
                const int fw = std::max(120, std::min(pdrag_.w, 160)), fh = std::max(90, std::min(pdrag_.h, 200));
                const dock::Rect fr{x - std::min(pdrag_.offX, fw - 12), y - std::min(pdrag_.offY, dock::Layout::kHeader - 2), fw, fh};
                dock_->apply(pdrag_.target, pdrag_.panel, fr);
                dockDirty_ = true;
                sfx(UiSfx::Dock);
                saveUiPrefs();
            }
            return true;
        }
        if (minimapDrag_) { minimapDrag_ = false; return true; }
        if (levelDrag_) {
            const char* key = levelDrag_ == 1 ? "MaxPage" : "MaxVerticalPage";
            levelDrag_ = 0;
            json& raw = viewer_.levelData();
            const int cur = raw.value(key, key[3] == 'P' ? 16 : 1);
            if (cur != levelDragPages_) {
                const bool w = key[3] == 'P';
                const int lost = levelDragPages_ < cur
                                     ? contentOutside(w ? levelDragPages_ * 16 : viewer_.level().widthTiles, w ? viewer_.level().heightTiles : levelDragPages_ * 16)
                                     : 0;
                undoWhat_ = "Stage size";
                pushUndo();
                raw[key] = levelDragPages_;
                settingsChanged(key);
                if (!w) camY_ += (levelDragPages_ - cur) * Level::kPageTiles * T;
                if (lost > 0) toast("Deleted pages with " + std::to_string(lost) + " things on them");
            }
            return true;
        }
        if (slotDrag_ >= 0) {  // reorder, or off the bar to clear it (puff)
            const int from = slotDrag_;
            slotDrag_ = -1;
            if (std::abs(x - dragX0_) <= 3 && std::abs(y - dragY0_) <= 3) return true;  // a click: already selected
            for (int i = 0; i < hotbar_.shown(); ++i)
                if (hotbarSlotRect(i).contains(x, y)) { hotbar_.swap(from, i); sfx(UiSfx::Dock); saveUiPrefs(); return true; }
            if (!hotbarRect().contains(x, y)) { hotbar_.clear(from); sfx(UiSfx::Back); saveUiPrefs(); }
            return true;
        }
        if (dragType_) {  // an item from the palette: onto a hotbar slot
            const int type = dragType_;
            dragType_ = 0;
            if (hotbarOn_)
                for (int i = 0; i < hotbar_.shown(); ++i)
                    if (hotbarSlotRect(i).contains(x, y)) {
                        hotbar_.put(i, type);
                        paletteDrag_ = false;
                        sfx(UiSfx::Pop);
                        saveUiPrefs();
                        return true;
                    }
        }
        return false;
    }

    // ---- keys ----
    if (e.type == SDL_KEYDOWN && !e.key.repeat) {
        const SDL_Keycode k = e.key.keysym.sym;
        const SDL_Keymod mod = SDL_GetModState();
        const bool ctrl = mod & KMOD_CTRL, shift = mod & KMOD_SHIFT, alt = mod & KMOD_ALT;
        if (k == SDLK_ESCAPE) {
            if (menuOpen_ >= 0) { menuOpen_ = -1; return true; }
            if (pop_.open) { pop_.open = false; return true; }
            if (padSelect_) { padSelect_ = false; return true; }
            return false;
        }
        if (pop_.open && (k == SDLK_UP || k == SDLK_DOWN || k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_RETURN))
            if (json* o = objectJson(pop_.ref)) {
                auto fields = objectFields(*o);
                if (fields.size() > 6) fields.resize(6);
                return handlePanelEvent(e, fields, *o, pop_.focus, popoverRect(), [this](const std::string&) { viewer_.objectsChanged(); });
            }
        if (ctrl && (k == SDLK_RETURN || k == SDLK_KP_ENTER)) { playFromCursor(); return true; }
        if (ctrl && k == SDLK_k) { toggleInventory(); return true; }
        if (ctrl && k == SDLK_d) { duplicateSelection(); return true; }
        if (ctrl && k == SDLK_g) { grid_ = !grid_; return true; }
        if (k == SDLK_F6) { togglePlaytest(true); return true; }
        if (ctrl) return false;
        if (alt && k >= SDLK_1 && k <= SDLK_4) { switchStage(static_cast<int>(k - SDLK_0)); return true; }
        if (alt && k == SDLK_BACKQUOTE) { switchStage(0); return true; }
        if (hotbarOn_ && shift && k >= SDLK_1 && k <= SDLK_4) {  // saved hotbars
            hotbar_.setBar(static_cast<int>(k - SDLK_1));
            armType(hotbar_.currentType());
            toast("Hotbar " + std::to_string(hotbar_.bar() + 1));
            saveUiPrefs();
            return true;
        }
        if (hotbarOn_ && !shift && ((k >= SDLK_1 && k <= SDLK_9) || k == SDLK_0)) {  // hotbar slots 1-0
            const int i = k == SDLK_0 ? 9 : static_cast<int>(k - SDLK_1);
            if (i < hotbar_.shown()) { hotbar_.select(i); armType(hotbar_.currentType()); sfx(UiSfx::Move); }
            return true;
        }
        switch (k) {
            case SDLK_v: tool_ = Tool::Select; return true;  // (the original's keys E, S, D, F, B, I, H stay in Editor.cpp)
            case SDLK_TAB: {  // focus mode: hide / show every panel
                if (focusSaved_.is_null()) { focusSaved_ = dock_->save(); dock_->simple(); }
                else { dock_->load(focusSaved_); focusSaved_ = json(); }
                splitDragId_ = 0;
                dockDirty_ = true;
                return true;
            }
            case SDLK_LEFT: case SDLK_RIGHT: case SDLK_UP: case SDLK_DOWN:
                if (selected_.valid() || (region_.valid() && tool_ == Tool::Select)) {  // nudge: 1 tile, Shift 8
                    const int n = shift ? 8 : 1;
                    nudgeSelection(k == SDLK_LEFT ? -n : k == SDLK_RIGHT ? n : 0, k == SDLK_UP ? -n : k == SDLK_DOWN ? n : 0);
                    return true;
                }
                return false;
            default: return false;
        }
    }
    if (e.type == SDL_KEYDOWN) return false;

    if (e.type == SDL_MOUSEWHEEL) {
        if (menuOpen_ >= 0) return true;
        if (hotbarOn_ && hotbarRect().contains(mouseX_, mouseY_)) { hotbarCycle(e.wheel.y > 0 ? -1 : 1); return true; }
        for (dock::Node* g : dock_->groups())
            if (g->rc.contains(mouseX_, mouseY_)) {
                if (!g->collapsed && !g->tabs.empty()) {
                    int& s = panelScroll_[static_cast<int>(g->tabs[static_cast<size_t>(g->active)])];
                    s = std::max(0, s - e.wheel.y * 24);
                }
                return true;
            }
        return shellCovers(mouseX_, mouseY_);
    }
    if (e.type != SDL_MOUSEBUTTONDOWN) return false;

    // ---- clicks ----
    const int x = e.button.x, y = e.button.y, button = e.button.button;
    mouseX_ = x;
    mouseY_ = y;
    if (const int ti = toasts_.actionAt(static_cast<float>(x), static_cast<float>(y)); ti >= 0) {  // a toast's Undo
        const std::string act = toasts_.takeAction(ti);
        if (act == "Undo") {
            if (deleteUndoSize_ && undo_.size() == deleteUndoSize_) undo();
            else toast("Other changes came after it: Edit > Undo or the History panel");
        } else if (act == "Export classic") {
            exportClassic();  // the save note's button (#122)
        }
        return true;
    }
    if (menuOpen_ < 0 && (ribbonDrop_ >= 0 || (y >= kTitleH && y < kTop)) && handleRibbonClick(x, y, button)) return true;
    if (button == SDL_BUTTON_LEFT) {  // stage size handles
        const int hit = levelEdgeAt(x, y);
        if (hit) {
            levelDrag_ = hit;
            levelDragPages_ = hit == 1 ? viewer_.levelData().value("MaxPage", 16) : viewer_.levelData().value("MaxVerticalPage", 1);
            return true;
        }
    }
    if (menuOpen_ >= 0) {
        const UiRect drop = menuDropRect(menuOpen_);
        if (drop.contains(x, y)) {
            const auto items = menuItems(menuOpen_);
            const int row = (y - drop.y - 2) / kRow;
            if (row >= 0 && row < static_cast<int>(items.size())) {
                const std::string id = items[static_cast<size_t>(row)].id;
                if (menuOpen_ < kTitleMenus) menuFrom_ = menuOpen_;  // Preferences drops down under this title
                menuOpen_ = -1;
                shellCommand(id);
            }
            return true;
        }
        const int was = menuOpen_;
        menuOpen_ = -1;
        if (y < kTitleH)
            for (int m = 0; m < 6; ++m)
                if (menuTitleRect(m).contains(x, y) && m != was) menuOpen_ = m;
        return true;
    }
    if (pop_.open) {
        const UiRect p = popoverRect();
        if (p.contains(x, y) && button == SDL_BUTTON_LEFT) {
            if (UiRect{p.x + p.w - 12, p.y + 2, 10, 10}.contains(x, y)) { pop_.open = false; return true; }  // X
            if (UiRect{p.x + 6, p.y + p.h - 16, p.w - 12, 12}.contains(x, y)) {  // All properties: the Properties panel
                pop_.open = false;
                if (!dock_->shown(dock::Panel::Properties))
                    dock_->floatAt(dock::Panel::Properties, {std::max(0, p.x), std::max(kTitleH, p.y), 150, std::min(220, uiH() - kTitleH - kSbarH)});
                dock_->activate(dock::Panel::Properties);
                dockDirty_ = true;
                return true;
            }
            if (json* o = objectJson(pop_.ref)) {
                auto fields = objectFields(*o);
                if (fields.size() > 6) fields.resize(6);
                handlePanelEvent(e, fields, *o, pop_.focus, {p.x, p.y, p.w, p.h - 20}, [this](const std::string&) { viewer_.objectsChanged(); });
            }
            return true;
        }
        pop_.open = false;  // a click away closes it (and does nothing else)
        return true;
    }
    for (const DockHit& h : titleHits()) {
        if (!h.rc.contains(x, y)) continue;
        const std::string& c = h.cmd;
        if (c == "home") pressHome();
        else if (c.rfind("menu:", 0) == 0) menuOpen_ = c[5] - '0';
        else if (c == "classic") { setOriginalEditor(edlook::index() != edlook::Classic); }
        else if (c == "undo") { undo(); }
        else if (c == "redo") { redo(); }
        else if (c == "play") togglePlaytest(false);  // from START (or the TEST flag)
        else if (c.rfind("lay:", 0) == 0) { setShellPreset(c[4] - '0'); sfx(UiSfx::Tab); }
        else if (c == "qsearch") { toggleInventory(); }
        else if (c == "doc") { if (e.button.clicks >= 2) command("settings"); }
        return true;
    }
    if (y < kTitleH) return true;
    for (const DockHit& h : statusHits()) {
        if (!h.rc.contains(x, y)) continue;
        if (h.cmd == "style") openThemeMenu();
        else if (h.cmd == "zoomchip") setZoom(100);
        else if (h.cmd == "sbzoom+") zoomStep(1);
        else if (h.cmd == "sbzoom-") zoomStep(-1);
        else switchStage(h.cmd[5] - '0');
        return true;
    }
    if (statusRect().contains(x, y)) return true;
    if (hotbarOn_ && hotbarRect().contains(x, y)) {
        for (int i = 0; i < hotbar_.shown(); ++i)
            if (hotbarSlotRect(i).contains(x, y)) {
                hotbar_.select(i);
                armType(hotbar_.currentType());
                sfx(UiSfx::Move);
                if (button == SDL_BUTTON_LEFT && hotbar_.slot(i).type) { slotDrag_ = i; dragX0_ = x; dragY0_ = y; }
                if (button == SDL_BUTTON_RIGHT) { hotbar_.clear(i); saveUiPrefs(); }
                return true;
            }
        if (hotbarInvRect().contains(x, y)) { toggleInventory(); return true; }
        const UiRect iv = hotbarInvRect();
        for (int i = 0; i < Hotbar::kBars; ++i)
            if (std::abs(x - (iv.x + iv.w + 5)) < 4 && std::abs(y - (iv.y + 4 + i * 6)) < 3) {
                hotbar_.setBar(i);
                armType(hotbar_.currentType());
                saveUiPrefs();
            }
        return true;
    }
    // splitters
    for (const dock::Splitter& s : dock_->splitters())
        if (U(s.rc).contains(x, y)) {
            if (e.button.clicks >= 2) { dock_->resetSplitter(s.split); dockDirty_ = true; }
            else {
                splitDragId_ = s.split->id;
                splitOriginalSize_ = s.split->size;
                splitStart_ = s.split->column ? y : x;
                splitOffset_ = splitStart_ - (s.split->column ? s.split->a->rc.b() : s.split->a->rc.r());
            }
            return true;
        }
    // group headers (floating ones on top: test them last-first)
    {
        const auto hh = headerHits();
        for (auto it = hh.rbegin(); it != hh.rend(); ++it) {
            const DockHit& h = *it;
            if (!h.rc.contains(x, y)) continue;
            const uint32_t gid = static_cast<uint32_t>(h.panel);
            dock::Node* g = dock_->groupById(gid);
            if (!g) return true;
            if (h.cmd.rfind("pcol:", 0) == 0) { dock_->setCollapsed(gid, !g->collapsed); dockDirty_ = true; saveUiPrefs(); return true; }
            if (h.cmd.rfind("pclose:", 0) == 0) {
                if (!g->tabs.empty()) {
                    dock_->remove(g->tabs[static_cast<size_t>(g->active)]);
                    dockDirty_ = true;
                    sfx(UiSfx::Dock);
                    saveUiPrefs();
                }
                return true;
            }
            if (h.cmd.rfind("pmenu:", 0) == 0) {
                dock_->toggleFloat(g->tabs[static_cast<size_t>(g->active)]);
                dockDirty_ = true;
                sfx(UiSfx::Dock);
                saveUiPrefs();
                return true;
            }
            dock::Panel p;
            dock::panelFromName(h.cmd.substr(5), p);
            if (e.button.clicks >= 2) { dock_->toggleFloat(p); dockDirty_ = true; saveUiPrefs(); return true; }
            if (dock_->activate(p)) { sfx(UiSfx::Tab); dockDirty_ = true; }
            dock_->raise(gid);
            pdrag_ = {};
            pdrag_.down = true;
            pdrag_.panel = p;
            pdrag_.group = gid;
            pdrag_.moveWindow = dock_->isFloating(g) && g->tabs.size() == 1;  // a lone tab moves its window
            pdrag_.x0 = x;
            pdrag_.y0 = y;
            pdrag_.offX = x - g->rc.x;
            pdrag_.offY = y - g->rc.y;
            pdrag_.w = g->rc.w;
            pdrag_.h = g->rc.h;
            return true;
        }
    }
    // group bodies (topmost first)
    {
        auto groups = dock_->groups();
        for (auto it = groups.rbegin(); it != groups.rend(); ++it) {
            dock::Node* g = *it;
            if (!g->rc.contains(x, y)) continue;
            if (dock_->isFloating(g)) dock_->raise(g->id);
            if (g->collapsed || g->tabs.empty()) return true;
            if (y < g->rc.y + dock::Layout::kHeader) {  // empty header space: drag the active panel
                pdrag_ = {};
                pdrag_.down = true;
                pdrag_.panel = g->tabs[static_cast<size_t>(g->active)];
                pdrag_.group = g->id;
                pdrag_.moveWindow = dock_->isFloating(g);  // the empty header moves a floating window, every tab
                pdrag_.x0 = x;
                pdrag_.y0 = y;
                pdrag_.offX = x - g->rc.x;
                pdrag_.offY = y - g->rc.y;
                pdrag_.w = g->rc.w;
                pdrag_.h = g->rc.h;
                return true;
            }
            const dock::Panel p = g->tabs[static_cast<size_t>(g->active)];
            const UiRect body = panelContent(g);
            if (p == dock::Panel::Properties) { handlePropertyGrid(e, body); return true; }
            if (p == dock::Panel::Minimap) {
                const Level& lv = viewer_.level();
                if (lv.widthTiles > 0 && lv.heightTiles > 0) {
                    const float s = std::min((body.w - 6.0f) / lv.widthTiles, (body.h - 6.0f) / lv.heightTiles);
                    const float ox = body.x + (body.w - lv.widthTiles * s) / 2, oy = body.y + (body.h - lv.heightTiles * s) / 2;
                    camX_ = (x - ox) / s * T - screenLayout().worldW / 2.0;
                    camY_ = (y - oy) / s * T - screenLayout().worldH / 2.0;
                    minimapDrag_ = true;  // a drag keeps moving the view
                }
                return true;
            }
            for (const DockHit& h : panelHits(p, body))
                if (h.rc.contains(x, y)) return handlePanelClick(h, button, x, y);
            return true;
        }
    }
    return shellCovers(x, y);
}

}  // namespace mvr
