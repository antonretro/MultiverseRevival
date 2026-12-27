// The editor's ribbon and property grid (1.0 list D7, ours): neoarc's Demo 2.1 MapEditor layout, modernized in the
// AntonCut kit look (Anthony, 2026-11-29: "similar to the original editor program that you can find in 2.1, but
// modernized"). Same tabs, groups and buttons as the original ribbon (docs/editor.md "Ribbon",
// recovery/export/editor_ui/demo2.1/ribbon_outline.txt): Home (File, Edit, Play test, Options, Etc), General (Tools,
// Lock from selection, Hide from screen, Stage) and the palette tabs (Blocks, Items, Enemy, Gizmos, Events, Etc) whose
// buttons are the style's own sprites with the original's drop-downs for buttons that hold several types. The
// Properties grid has the original's Property | Value columns, collapsible categories and a description footer.
#include <SDL.h>
#include "game/editor/BotSwitch.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include "engine/assets/AbilityFlag.h"
#include "engine/audio/Audio.h"
#include "engine/platform/GamePad.h"
#include "game/abilities/AbilityCards.h"
#include "engine/platform/Screen.h"
#include "engine/ui/Lang.h"
#include "game/editor/Editor.h"
#include "game/editor/EditorLook.h"
#include "game/player/Costume.h"
#include "game/render/PipeArt.h"

namespace mvr {

using nlohmann::json;

namespace {
constexpr int kTitleH = 16;
constexpr int kTabsH = 13;
constexpr int kBodyH = 46;
constexpr int kCell = 18;     // palette button (16 px sprite at 2x on a 360-line canvas)
constexpr int kSmallH = 11;   // small ribbon button row
constexpr int kRow = 11;      // property grid row
constexpr float kTxt = 6.0f, kSmall = 5.5f, kTiny = 5.5f;  // 11 px minimum: thinner sizes drop letters
int uiW() { return screenLayout().uiW; }
kit::FRect F(UiRect r) { return {static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w), static_cast<float>(r.h)}; }
const kit::Look& K() { return kit::look(); }
void sfx(UiSfx s) {
    if (const char* n = kit::soundName(s); n && *n) playSE(n);
}
std::string baseId(const std::string& id) { return id.substr(0, id.find('#')); }
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// The property grid's categories, as in the original's grid (Stage, Scroll, Theme, MetaInfo, Environment, Advanced
// setting) for stage settings; objects get Object / Revival / More.
std::string categoryOf(const std::string& key, bool stage) {
    if (stage) {
        if (key == "Title" || key == "Creator" || key == "MVRComment") return "MetaInfo";
        if (key.rfind("MVRTag:", 0) == 0) return "Tags";  // EditorTags.cpp
        if (key.rfind("AutoScroll", 0) == 0 || key == "CanGoBack" || key == "CanGoDown") return "Scroll";
        if (key == "GameTheme" || key == "Theme" || key == "BackgroundTheme" || key == "MVRMusic" || key == "RestartBGMMethod" ||
            key == "MVRThemeDecorations")
            return "Theme";
        if (key == "Environment" || key == "Gravity" || key.rfind("LiquidLayer", 0) == 0) return "Environment";
        if (key == "HideHUD" || key == "InitialLifeCount" || key == "MaxHP" || key == "InitialHP" ||
            key == "PlayableCharacters") return "Advanced setting";
        if (key.rfind("MVRCC", 0) == 0) return "Clear condition";  // MM2-style goals (EditorClearCondition.cpp)
        if (key == "AbilityFlag" || key == "MVRAirSpins") return "Ability cards";
        return "Stage";
    }
    if (key.rfind("MVR", 0) == 0) return "Revival";
    return "Object";
}

// One-line tips for the description footer (plain words; the original key is shown in brackets).
const char* tipFor(const std::string& key) {
    static const std::map<std::string, const char*> kTips = {
        {"Title", "The stage's name, shown on the stage intro and in level lists."},
        {"Creator", "Your profile name: filled in every time you save (change it in your profile)."},
        {"MVRComment", "A few words from you, shown on the level's card."},
        {"GameTheme", "The game style: graphics, sounds and physics (SMB, SMW, NSMB...)."},
        {"Theme", "The theme inside the style: overworld, underground, castle..."},
        {"MVRThemeDecorations", "The theme's bushes, fences and flowers on the ground. Off: none. The eraser hides a single one."},
        {"MaxPage", "Stage width in pages (16 tiles each)."},
        {"MaxVerticalPage", "Stage height in pages."},
        {"Time", "Seconds on the clock. -1: no time limit."},
        {"Gravity", "How fast things fall. 0.33 is normal."},
        {"AutoScroll", "The camera moves by itself at this speed."},
        {"AutoScrollXSpeed", "Custom auto scroll: pixels per frame sideways."},
        {"AutoScrollYSpeed", "Custom auto scroll: pixels per frame up / down."},
        {"LiquidLayer", "Water, poison or lava filling the stage from the bottom."},
        {"LiquidLayerHeight", "How many tiles high the liquid reaches."},
        {"Environment", "Lighting and weather: dark cave, thunderstorm..."},
        {"BackgroundTheme", "The background decorations (hills, clouds, fences...) apart from the tile theme. Theme's own = the theme's set."},
        {"NextStageName", "The stage that follows when this one is cleared."},
        {"CanGoBack", "Off: the camera never scrolls back left (like SMB)."},
        {"CanGoDown", "Off: the camera never scrolls back down."},
        {"MVRKeyCoinsAllAreas", "On: key coins of every area count together and the last one makes the key. Off: each area has its own key. Set it on the main stage."},
        {"SkyStageName", "The stage Mario enters by climbing off the top of the screen. Empty: none."},
        {"EntranceType", "How Mario arrives: standing, walking in first, out of pipe exit 0, or as a sky stage."},
        {"RandomSeed", "Changes the random mix of ground pictures. Any number works."},
        {"InitialHP", "Hit points at the start (needs the HP ability card)."},
        {"HideHUD", "Hide the score, coins and time."},
        {"PlayableCharacters", "Who may play this stage, e.g. Luigi or Mario,Toad. Empty = anyone."},
        {"InitialLifeCount", "Lives at the start. -1: infinite."},
        {"RestartBGMMethod", "What the music does after Mario dies."},
        {"MaxHP", "Hit points (0: the classic power-up system)."},
        {"MVRAirSpins", "Requires the Air Spin card. Press again after a twirl ends. Landing restores all spins."},
        {"MVRMusic", "A song from the music library; empty: the style's own music."},
        {"Length", "How long it is, in tiles."},
        {"Direction", "Which way it faces or moves."},
        {"ItemAfterEvent", "What it hands to Mario after talking. It then talks only once."},
        {"MVRCardGame", "Match three pictures to win 2, 3 or 5 lives. Once per try."},
        {"ActionAfterEvent", "What it does after talking. It then talks only once."},
        {"VoiceType", "-1: the normal talk sound. 0 and up: every letter is a note, so the text plays a melody."},
        {"VoiceOctave", "Makes the talking melody higher or lower."},
        {"BonusType", "What Mario gets the first time he touches this checkpoint."},
        {"ThrowType", "What Lakitu throws. At most 3 of them are out at once (coins: 20)."},
        {"IsEmptyShell", "Just the shell: nobody comes out of it."},
        {"IsHomingMode", "The red Bullet Bill: it turns toward Mario."},
        {"BallAliveTime", "How long a thrown ball or rock lasts, in seconds."},
        {"IsReal", "On: the princess herself, and the ending song. Off: a Toad, the princess is in another castle."},
        {"ThankWord", "What is said when Mario gets there. Empty: the words of the first game."},
        {"FasterProjectile", "The red cannon: its cannonballs fly faster."},
        {"BetterProjectile", "The red launcher: homing Bullet Bills, everything else flies faster."},
        {"MaxFireCount", "How many shots it has. -1: it never runs out."},
        {"AxeVersion", "Auto: small in the Classic pack, big in the others."},
        {"GateIndex", "The number of the loop this flag counts for."},
        {"Index", "The number that loop flags use to find this loop."},
        {"PipeType", "What the pipe does: warp in the stage, to a sub-stage, the end..."},
        {"StageName", "The stage it leads to (Main, Sub1-4 or a level name)."},
        {"ExitIndex", "Which exit it is; pipes with the same number connect."},
        {"Winged", "Gives the enemy wings (W)."},
        {"MVRPropeller", "Flies up and down while moving. Replaces wings. Drop a Propeller Mushroom to equip."},
        {"PowerUp", "The power-up version of the enemy (P)."},
        {"Message", "The text shown when Mario reads it."},
        {"BridgeType", "How the platform moves."},
        {"MoveDistance", "How far it moves, in pixels."},
        {"MoveDuration", "How long one trip takes, in frames."},
        {"Width", "Width in tiles."},
        {"Height", "Height in tiles."},
        {"BGM", "The music that plays inside this area."},
        {"MVRFrozen", "Starts frozen in an ice block (Revival)."},
    };
    if (key == "MVRCCAdd") return "A goal to meet before the flag clears the level (up to 3, all must be met). Mario Maker 2 style.";
    if (key.rfind("MVRCC", 0) == 0 && key.size() > 6) {
        const std::string part = key.substr(6);
        if (part == "Type") return "What the player must do. None removes this condition.";
        if (part == "Target") return "How many (or the seconds left on the clock). A warning shows when the level holds fewer.";
        if (part == "Object") return "Which enemy / power-up form / helmet / vehicle it must be.";
    }
    auto it = kTips.find(key);
    return it == kTips.end() ? "" : it->second;
}
}  // namespace

// ================================================================ ribbon model

std::string Editor::ribbonTabName(int t) const {
    if (t == 0) return lang::tr("Home");
    if (t == 1) return lang::tr("General");
    if (t == 2) return lang::tr("View");
    const auto& tabs = paletteTabs();
    return tabs.empty() ? std::string() : tabs[static_cast<size_t>(std::clamp(t - kFirstPaletteTab, 0, static_cast<int>(tabs.size()) - 1))].name;
}

std::vector<Editor::RibbonGroup> Editor::ribbonGroups(int tab) const {
    std::vector<RibbonGroup> out;
    // Labels in the UI language (engine/ui/Lang.h; English when untranslated). Ids stay English.
    auto big = [](std::string id, const std::string& label) { return RibbonItem{std::move(id), lang::tr(label), 0}; };
    auto small = [](std::string id, const std::string& label) { return RibbonItem{std::move(id), lang::tr(label), 1}; };
    // Editor UX piece 1 (Anthony, Dec 16: "home and general seem like the exact same thing ... shouldn't theme stuff be
    // in general?"; he chose to keep the three tabs, each with one job). Every button is in ONE ribbon tab:
    //   Home    = everyday work: the file, undo, play testing
    //   General = the level itself: style and theme, stage settings, sub-stages, size, its own blocks / art / templates
    //   View    = how the editor shows it: zoom, grid, overlays, hide / lock layers, editor size, help
    // The tools (Select, Eraser, Draw...) lead every palette tab, where you place parts. docs/EDITOR_UX_PLAN.md.
    if (tab == 0) {  // Home
        out.push_back({"File", {big("new", "New"), big("open", "Open"), big("save", "Save"), small("saveas", "Save as..."),
                                small("import", "Import..."), small("exportclassic", "Export 2.1")}});
        out.push_back({"Edit", {big("undo", "Undo"), big("redo", "Redo"), small("objects", "Find object")}});
        out.push_back({"Play test", {big("test", "Play test"), small("fromcursor", "From cursor"), small("teststart", "From start point"),
                                     small("ingame", "In game"), small("replay", replayPos_ >= 0 ? "Stop replay" : "Replay"),
                                     small("playbot", "Set start point")}});
    } else if (tab == 1) {  // General: the level
        out.push_back({"Style", {big("theme", "Style and theme"), big("settings", "Stage settings"), small("themesettings", "Theme settings")}});
        out.push_back({"Stage", {big("stage0", "Main"), small("stage1", "Sub1"), small("stage2", "Sub2"), small("stage3", "Sub3"),
                                 small("stage4", "Sub4")}});
        out.push_back({"Stage size", {small("pagew+", "Wider"), small("pagew-", "Narrower"), small("pageh+", "Taller"),
                                      small("pageh-", "Shorter")}});
        out.push_back({"Level's own", {small("customblocks", "Custom blocks"), small("manage", "Pixel art"),
                                       small("manage#2", "Enemy templates")}});
        out.push_back({"Level bot", {big("botcheck", "Can this be beaten?"), small("botwatch", "Watch bot play"),
                                     small("botsettings", "Bot settings")}});
    } else if (tab == 2) {  // View: how the editor shows the level
        out.push_back({"Zoom", {small("zoomin", "Zoom in"), small("zoomout", "Zoom out"), small("zoom100", "Zoom 100%")}});
        out.push_back({"Show", {small("grid", "Grid"), small("boundary", "Boundary"), small("trail", "Test trail"),
                                small("inputs", "Test inputs")}});
        out.push_back({"Hide", {small("hidetiles", "Hide Tiles"), small("hideitems", "Hide Items"), small("hideobj", "Hide Objects"),
                                small("hidesemi", "Hide Platforms"), small("hidepixel", "Hide Pixel Art"), small("hidewater", "Hide Rivers")}});
        out.push_back({"Lock", {small("locktiles", "Lock Tiles"), small("lockitems", "Lock Items"), small("lockobj", "Lock Objects"),
                                small("locksemi", "Lock Platforms"), small("lockpixel", "Lock Pixel Art"), small("lockwater", "Lock Rivers")}});
        // Beta 6.5 #1: the editor's size as a percentage (5% a click; Preferences has the Small / Medium / Large presets)
        out.push_back({"Editor size " + std::to_string(editorPercent()) + "%",
                       {small("uiminus", "Smaller"), small("uiplus", "Bigger"), small("uidefault", "Default")}});
        out.push_back({"Help", {big("keys", "Shortcuts"), big("about", "About")}});
    } else {  // a palette tab: the tools, then its panels, the style's sprites
        out.push_back({"Tools", {big("select", "Select"), big("erase", "Eraser"), small("draw", "Draw"),
                                 small("fill", "Fill"), small("pick", "Eyedropper"), small("pan", "Hand")}});
        const auto& tabs = paletteTabs();
        if (tabs.empty()) return out;  // no palette data: the Tools group alone (review: never index [-1])
        const PaletteTab& t = tabs[static_cast<size_t>(std::clamp<int>(tab - kFirstPaletteTab, 0, static_cast<int>(tabs.size()) - 1))];
        if (!search_.empty()) {  // search results lead
            RibbonGroup g{"Results for \"" + search_ + "\"", {}};
            const std::string q = lower(search_);
            const StyleRules& rules = viewer_.styleRules();
            std::vector<int> found;
            for (const auto& tb : tabs)
                for (const auto& pn : tb.panels)
                    for (const auto& b : pn.buttons)
                        for (const auto& v : b.variants)
                            if (v.type < 60000 && rules.allows(v.type) && lower(v.name).find(q) != std::string::npos &&
                                std::find(found.begin(), found.end(), v.type) == found.end())
                                found.push_back(v.type);
            static const std::pair<const char*, int> kAliases[] = {{"?", 2}, {"question", 2}, {"shroom", 2002}, {"turtle", 3002}};
            for (const auto& [a, type] : kAliases)
                if (std::string(a).rfind(q, 0) == 0 && std::find(found.begin(), found.end(), type) == found.end()) found.insert(found.begin(), type);
            for (int type : found) {
                RibbonItem it{"pal", editorEntry(type) ? editorEntry(type)->name : "", 3};
                it.button = type;
                g.items.push_back(it);
            }
            if (g.items.empty()) g.items.push_back({"label:none", "Nothing found", 1});
            out.push_back(g);
        }
        for (size_t p = 0; p < t.panels.size(); ++p) {
            RibbonGroup g{t.panels[p].name, {}};
            for (size_t b = 0; b < t.panels[p].buttons.size(); ++b) {
                if (shownVariants(tab, static_cast<int>(p), static_cast<int>(b)).empty()) continue;
                RibbonItem it{"cell", "", 2, tab, static_cast<int>(p), static_cast<int>(b)};
                g.items.push_back(it);
            }
            if (!g.items.empty()) out.push_back(std::move(g));
        }
    }
    if (!levelBotUiOn()) {  // the Level Bot is hidden unless Settings > Experimental: Level Bot (#85)
        for (RibbonGroup& g : out)
            g.items.erase(std::remove_if(g.items.begin(), g.items.end(), [](const RibbonItem& it) { return isLevelBotCommand(it.id); }), g.items.end());
        out.erase(std::remove_if(out.begin(), out.end(), [](const RibbonGroup& g) { return g.items.empty(); }), out.end());
    }
    return out;
}

// Every clickable of the ribbon (tabs, search, buttons, palette cells, scroll arrows), in UI units.
std::vector<Editor::DockHit> Editor::ribbonHits() const {
    std::vector<DockHit> out;
    auto add = [&](UiRect rc, std::string cmd) {
        DockHit h;
        h.rc = rc;
        h.cmd = std::move(cmd);
        out.push_back(h);
    };
    // search (right end), then the tabs in the room left of it (tighter padding when the window is narrow)
    const auto& tabs = paletteTabs();
    const int sw = uiW() >= 600 ? 100 : 44;
    add({uiW() - 6 - sw, kTitleH + 1, sw, kTabsH - 2}, "search");
    std::vector<std::pair<int, std::string>> names;
    int textTotal = 0;
    for (int t = 0; t < static_cast<int>(tabs.size()) + kFirstPaletteTab; ++t) {
        names.push_back({t, ribbonTabName(t)});
        textTotal += static_cast<int>(std::ceil(kit::textW(names.back().second, kTxt)));
    }
    const int room = uiW() - sw - 16;
    const int pad = std::clamp((room - textTotal) / std::max(1, static_cast<int>(names.size())), 3, 14);
    int x = 4;
    for (const auto& [t, name] : names) {
        const int w = static_cast<int>(std::ceil(kit::textW(name, kTxt))) + pad;
        add({x, kTitleH, w, kTabsH}, "rtab:" + std::to_string(t));
        x += w;
    }
    // body
    const int top = kTitleH + kTabsH, y0 = top + 2;
    x = 4 - stripScroll_;
    int cell = 0;
    for (const RibbonGroup& g : ribbonGroups(tab_)) {
        const int gx = x;
        int col = 0, row = 0, colW = 0;
        auto flushCol = [&] { if (row > 0) { x += colW + 3; row = 0; colW = 0; } };
        for (const RibbonItem& it : g.items) {
            if (it.size == 0) {  // big: icon over label
                flushCol();
                const int w = std::max(26, static_cast<int>(std::ceil(kit::textW(it.label, kTiny))) + 6);
                add({x, y0, w, kBodyH - 12}, "cmd:" + it.id);
                x += w + 2;
            } else if (it.size == 1) {  // small: three to a column
                const int w = static_cast<int>(std::ceil(kit::textW(it.label, kTiny))) + 15;
                colW = std::max(colW, w);
                add({x, y0 + row * kSmallH, w, kSmallH - 1}, it.id.rfind("label:", 0) == 0 ? it.id : "cmd:" + it.id);
                if (++row == 3) flushCol();
            } else {  // palette cells: two rows
                if (row == 0 && col > 0) {}
                DockHit h;
                h.rc = {x, y0 + row * (kCell + 1), kCell, kCell};
                if (it.size == 3) {
                    h.cmd = "pal";
                    if (const PaletteEntry* e = editorEntry(it.button)) h.entry = *e;
                } else {
                    h.tab = it.tab;
                    h.panel = it.panel;
                    h.button = it.button;
                    ++cell;
                }
                out.push_back(h);
                if (++row == 2) { row = 0; x += kCell + 1; }
                ++col;
            }
        }
        if (row > 0) x += (g.items.back().size >= 2 ? kCell + 1 : colW + 3);
        // widen to fit the group name
        const int nameW = static_cast<int>(std::ceil(kit::textW(g.name, kTiny))) + 8;
        if (x - gx < nameW) x = gx + nameW;
        add({gx, top + kBodyH - 9, x - gx, 8}, "rgroup:" + g.name);
        x += 6;
    }
    (void)cell;
    // keep only what is inside the body (scrolled), plus scroll arrows
    const int right = uiW();
    out.erase(std::remove_if(out.begin(), out.end(), [&](const DockHit& h) { return h.rc.y >= top && (h.rc.x + h.rc.w <= 0 || h.rc.x >= right); }),
              out.end());
    ribbonContentW_ = x + stripScroll_;
    if (stripScroll_ > 0) add({0, top, 8, kBodyH}, "rscroll:-1");
    if (ribbonContentW_ - stripScroll_ > right) add({right - 8, top, 8, kBodyH}, "rscroll:1");
    return out;
}

// The Home / General buttons: Phosphor icons (kit::Icon, D7 C4c), the same set as the rest of the UI. A few keep a
// small accent mark (Test from the start, the UI sizes) or our drawing (sub-stage pages).
kit::Icon ribbonIcon(const std::string& id) {
    static const std::map<std::string, kit::Icon> k = {
        {"new", kit::Icon::FileNew},        {"open", kit::Icon::Folder},       {"import", kit::Icon::Import},
        {"save", kit::Icon::Save},          {"saveas", kit::Icon::SaveAs},     {"export", kit::Icon::Export},
        {"exportclassic", kit::Icon::Export},
        {"undo", kit::Icon::Undo},          {"redo", kit::Icon::Redo},         {"manage", kit::Icon::Squares},
        {"themesettings", kit::Icon::Gear}, {"customblocks", kit::Icon::Grid},  {"replay", kit::Icon::Reset},
        {"theme", kit::Icon::Palette},      {"test", kit::Icon::Play},         {"fromcursor", kit::Icon::Crosshair},
        {"teststart", kit::Icon::Flag},     {"ingame", kit::Icon::Pad},        {"inputs", kit::Icon::Keyboard},
        {"botcheck", kit::Icon::Runner},    {"botwatch", kit::Icon::Eye},      {"botsettings", kit::Icon::Gear},
        {"trail", kit::Icon::PathLine},     {"boundary", kit::Icon::Bounds},   {"settings", kit::Icon::Gear},
        {"zoomin", kit::Icon::ZoomIn},      {"zoomout", kit::Icon::ZoomOut},   {"zoom100", kit::Icon::Search},
        {"uismall", kit::Icon::TextSize},   {"uimed", kit::Icon::TextSize},    {"uilarge", kit::Icon::TextSize},
        {"uiminus", kit::Icon::TextSize},   {"uiplus", kit::Icon::TextSize},   {"uidefault", kit::Icon::Reset},
        {"pagew+", kit::Icon::ArrowsH},     {"pagew-", kit::Icon::ArrowsH},    {"pageh+", kit::Icon::ArrowsV},
        {"pageh-", kit::Icon::ArrowsV},     {"grid", kit::Icon::Grid},         {"objects", kit::Icon::List},
        {"keys", kit::Icon::Keyboard},      {"about", kit::Icon::Info},        {"select", kit::Icon::Cursor},
        {"draw", kit::Icon::Pencil},        {"erase", kit::Icon::Eraser},      {"fill", kit::Icon::Bucket},
        {"pick", kit::Icon::Eyedropper},    {"pan", kit::Icon::Hand},          {"playbot", kit::Icon::Runner}};
    const auto it = k.find(id);
    if (it != k.end()) return it->second;
    if (id.rfind("lock", 0) == 0) return kit::Icon::Lock;  // drawn by drawRibbonIcon's own branches (lock / hide)
    if (id.rfind("hide", 0) == 0) return kit::Icon::Eye;
    return kit::Icon::None;
}

std::vector<std::string> Editor::ribbonButtonsWithoutIcon() const {
    std::vector<std::string> out;
    for (int tab = 0; tab <= kFirstPaletteTab; ++tab)  // Home, General, View and the Tools group of the palette tabs
      for (const RibbonGroup& g : ribbonGroups(tab))
        for (const RibbonItem& it : g.items) {
            if (it.size > 1 || it.id.rfind("label:", 0) == 0) continue;
            if (baseId(it.id).rfind("stage", 0) == 0) continue;  // the sub-stage pages: our page drawing with its letter
            const kit::Icon ic = ribbonIcon(baseId(it.id));
            if (ic == kit::Icon::None || kit::iconCodepoint(ic) == 0) out.push_back(it.id);
        }
    return out;
}

std::vector<std::string> Editor::ribbonButtonsInTwoTabs() const {
    std::map<std::string, std::set<int>> where;
    for (int tab = 0; tab < kFirstPaletteTab; ++tab)
        for (const RibbonGroup& g : ribbonGroups(tab))
            for (const RibbonItem& it : g.items)
                if (it.id.rfind("label:", 0) != 0) where[baseId(it.id)].insert(tab);
    std::vector<std::string> out;
    for (const auto& [id, tabs] : where)
        if (tabs.size() > 1) out.push_back(id);
    return out;
}

int Editor::ribbonButtonsInHomeTabs() const {
    int n = 0;
    for (int tab = 0; tab < kFirstPaletteTab; ++tab)
        for (const RibbonGroup& g : ribbonGroups(tab)) n += static_cast<int>(g.items.size());
    return n;
}

int Editor::ribbonVisiblePaletteCells() const {
    int n = 0;
    for (const DockHit& h : ribbonHits())
        if (h.tab >= 0 && h.rc.x >= 0 && h.rc.x + h.rc.w <= uiW()) ++n;
    return n;
}

void Editor::drawRibbonIcon(const std::string& rawId, float cx, float cy, float s, bool on) {
    const std::string id = baseId(rawId);
    // Classic colour theme: neoarc's own ribbon icons (MarioMapEditor.exe RT_BITMAP 383 = 32 px, 384 = 16 px, 31 icons
    // each, extracted by tools/extract_mapeditor_icons.py). Some show Mario / a Goomba, so the sheets ship in Mario Core
    // (Data/Demo 2.1 Resources/Sprite), never in the base game; without them the Phosphor icons below stay.
    if (edlook::index() == edlook::Classic) {
        static const std::map<std::string, int> kOriginal = {
            {"new", 0}, {"open", 1}, {"save", 2}, {"saveas", 3}, {"objects", 6}, {"settings", 7}, {"import", 8},
            {"exportclassic", 9}, {"uploadcode", 9}, {"teststart", 10}, {"test", 11}, {"inputs", 13}, {"trail", 14},
            {"ingame", 15}, {"undo", 16}, {"redo", 17}, {"manage", 18}, {"select", 19}, {"erase", 20}, {"theme", 21},
            {"prefs", 22}, {"about", 23}, {"boundary", 27}};
        const auto it = kOriginal.find(id);
        TextureCache* tc = viewer_.textures();
        const bool big = s >= 10.0f;
        if (it != kOriginal.end() && tc) {
            if (SDL_Texture* sheet = tc->get(big ? "MapEditorIcons32" : "MapEditorIcons16")) {
                const int px = big ? 32 : 16;
                const SDL_Rect src{it->second * px, 0, px, px};
                const float d = s * 1.2f;  // the Phosphor icons' size
                const SDL_Rect dst{static_cast<int>(std::lround(cx - d / 2.0f)), static_cast<int>(std::lround(cy - d / 2.0f)),
                                   static_cast<int>(std::lround(d)), static_cast<int>(std::lround(d))};
                SDL_SetTextureAlphaMod(sheet, 255);
                drawUiPicture(r_, sheet, &src, &dst, false);  // review: GPU-limit aware like every other sheet draw
                return;
            }
        }
    }
    const kit::Argb ink = on ? K().accentText : K().icon, acc = on ? K().accentText : K().accent;
    if (id.rfind("lock", 0) == 0) { kit::icon(r_, kit::Icon::Lock, cx, cy, s * 1.15f, on ? ink : K().iconOff, on); return; }
    // Phosphor when its font is there; without it (a damaged / partial install) our own drawings below, never a blank button.
    const bool font = kit::iconFontLoaded();
    if (font && id.rfind("hide", 0) == 0) { kit::icon(r_, on ? kit::Icon::EyeOff : kit::Icon::Eye, cx, cy, s * 1.15f, ink); return; }
    if (const kit::Icon ic = ribbonIcon(id); font && ic != kit::Icon::None) {
        const float k = id == "uismall" || id == "uiminus" ? 0.85f : id == "uilarge" || id == "uiplus" ? 1.3f : 1.15f;  // sizes read at a glance
        kit::icon(r_, ic, cx, cy, s * k, id == "test" ? (on ? ink : 0xFF3DD68Cu) : ink, on);
        if (id == "pagew-" || id == "pageh-" || id == "uiminus") kit::icon(r_, kit::Icon::Minus, cx + s * 0.45f, cy + s * 0.45f, s * 0.6f, acc);
        else if (id == "pagew+" || id == "pageh+" || id == "uiplus") kit::icon(r_, kit::Icon::Plus, cx + s * 0.45f, cy + s * 0.45f, s * 0.6f, acc);
        return;
    }
    const float t = std::max(0.6f, s / 12);  // stroke
    auto page = [&](float x, float y, float w, float h) {
        kit::line(r_, x, y, x + w * 0.65f, y, t, ink);
        kit::line(r_, x + w * 0.65f, y, x + w, y + h * 0.28f, t, ink);
        kit::line(r_, x + w, y + h * 0.28f, x + w, y + h, t, ink);
        kit::line(r_, x + w, y + h, x, y + h, t, ink);
        kit::line(r_, x, y + h, x, y, t, ink);
    };
    const float h = s / 2;
    if (id == "new") { page(cx - h * 0.7f, cy - h, h * 1.4f, s); kit::line(r_, cx + h * 0.35f, cy - h * 0.1f, cx + h * 0.35f, cy + h * 0.7f, t, acc); kit::line(r_, cx - h * 0.05f, cy + h * 0.3f, cx + h * 0.75f, cy + h * 0.3f, t, acc); }
    else if (id == "open" || id == "import") {
        kit::roundFrame(r_, {cx - h, cy - h * 0.55f, s, s * 0.8f}, 1, t, ink);
        kit::fill(r_, {cx - h, cy - h * 0.75f, h * 0.8f, h * 0.3f}, ink);
        if (id == "import") kit::triangle(r_, cx - h * 0.4f, cy, cx + h * 0.4f, cy, cx, cy + h * 0.5f, acc);
    } else if (id == "save" || id == "saveas" || id == "export" || id == "exportclassic") {
        kit::roundFrame(r_, {cx - h, cy - h, s, s}, 1, t, ink);
        kit::fill(r_, {cx - h * 0.5f, cy - h, h, h * 0.7f}, ink);
        kit::roundFill(r_, {cx - h * 0.55f, cy + h * 0.15f, h * 1.1f, h * 0.7f}, 0.5f, acc);
        if (id == "saveas") kit::line(r_, cx + h * 0.3f, cy + h * 1.1f, cx + h * 1.1f, cy + h * 0.3f, t * 1.4f, acc);
    } else if (id == "undo" || id == "redo") {
        const float d = id == "undo" ? 1 : -1;
        kit::arc(r_, cx, cy + h * 0.2f, h * 0.7f, id == "undo" ? 3.6f : -0.46f, id == "undo" ? 6.75f : 2.7f, t, ink);
        kit::triangle(r_, cx - d * h * 1.05f, cy - h * 0.15f, cx - d * h * 0.35f, cy - h * 0.75f, cx - d * h * 0.35f, cy + h * 0.35f, acc);
    } else if (id == "manage") { for (int k = 0; k < 4; ++k) kit::roundFill(r_, {cx - h + (k % 2) * h * 1.05f, cy - h + (k / 2) * h * 1.05f, h * 0.9f, h * 0.9f}, 0.6f, k == 0 ? acc : ink); }
    else if (id == "theme") { kit::circle(r_, cx, cy, h * 0.95f, ink); kit::circle(r_, cx - h * 0.35f, cy - h * 0.3f, h * 0.22f, 0xFFE04040); kit::circle(r_, cx + h * 0.3f, cy - h * 0.35f, h * 0.22f, 0xFF40C060); kit::circle(r_, cx + h * 0.35f, cy + h * 0.3f, h * 0.22f, 0xFF4080F0); }
    else if (id == "test" || id == "fromcursor" || id == "teststart" || id == "ingame") {
        kit::triangle(r_, cx - h * 0.6f, cy - h * 0.8f, cx + h * 0.8f, cy, cx - h * 0.6f, cy + h * 0.8f, on ? ink : 0xFF3DD68C);
        if (id == "teststart") kit::fill(r_, {cx - h, cy - h * 0.8f, t * 1.2f, h * 1.6f}, acc);
        if (id == "fromcursor") kit::ring(r_, cx - h * 0.9f, cy + h * 0.6f, h * 0.3f, t, acc);
        if (id == "ingame") kit::roundFrame(r_, {cx - h, cy - h, s, s}, 1.5f, t * 0.8f, acc);
    } else if (id == "inputs") { kit::roundFrame(r_, {cx - h, cy - h * 0.55f, s, h * 1.1f}, h * 0.5f, t, ink); kit::circle(r_, cx + h * 0.45f, cy, h * 0.18f, acc); kit::line(r_, cx - h * 0.65f, cy, cx - h * 0.15f, cy, t, ink); kit::line(r_, cx - h * 0.4f, cy - h * 0.25f, cx - h * 0.4f, cy + h * 0.25f, t, ink); }
    else if (id == "trail") { for (int k = 0; k < 4; ++k) kit::circle(r_, cx - h + k * h * 0.65f, cy + h * 0.5f - std::sin(k * 1.1f) * h * 0.9f, h * 0.16f, k == 3 ? acc : ink); }
    else if (id == "boundary") { for (int k = 0; k < 4; ++k) { kit::line(r_, cx - h + k * h * 0.5f, cy - h * 0.7f, cx - h + k * h * 0.5f + h * 0.3f, cy - h * 0.7f, t, ink); kit::line(r_, cx - h + k * h * 0.5f, cy + h * 0.7f, cx - h + k * h * 0.5f + h * 0.3f, cy + h * 0.7f, t, ink); } kit::line(r_, cx - h, cy - h * 0.7f, cx - h, cy + h * 0.7f, t, acc); kit::line(r_, cx + h, cy - h * 0.7f, cx + h, cy + h * 0.7f, t, acc); }
    else if (id == "settings" || id == "botsettings") kit::icon(r_, kit::Icon::Gear, cx, cy, s, ink);
    else if (id == "botwatch") kit::icon(r_, kit::Icon::Eye, cx, cy, s, ink);
    else if (id == "botcheck") kit::icon(r_, kit::Icon::Play, cx, cy, s, 0xFF3DD68Cu);
    else if (id == "zoomin" || id == "zoomout" || id == "zoom100") { kit::ring(r_, cx - h * 0.2f, cy - h * 0.2f, h * 0.6f, t, ink); kit::line(r_, cx + h * 0.25f, cy + h * 0.25f, cx + h * 0.85f, cy + h * 0.85f, t * 1.3f, ink); if (id != "zoom100") kit::line(r_, cx - h * 0.5f, cy - h * 0.2f, cx + h * 0.1f, cy - h * 0.2f, t, acc); if (id == "zoomin") kit::line(r_, cx - h * 0.2f, cy - h * 0.5f, cx - h * 0.2f, cy + h * 0.1f, t, acc); }
    else if (id == "uismall" || id == "uimed" || id == "uilarge") {
        const float k = id == "uismall" ? 0.55f : id == "uimed" ? 0.75f : 0.95f;
        kit::roundFrame(r_, {cx - h * k, cy - h * k, s * k, s * k}, 1, t, ink);
        kit::text(r_, "A", cx, cy - h * k * 0.8f, s * k * 0.9f, acc, kit::Align::Center, kit::Weight::Heavy);
    }
    else if (id.rfind("page", 0) == 0) {  // stage size: an arrow out of a box
        const bool w = id[4] == 'w', grow = id.back() == '+';
        kit::roundFrame(r_, {cx - h * 0.9f, cy - h * 0.9f, s * 0.9f, s * 0.9f}, 1, t, ink);
        if (w) kit::triangle(r_, cx + (grow ? h * 0.2f : h * 0.75f), cy - h * 0.45f, cx + (grow ? h * 0.2f : h * 0.75f), cy + h * 0.45f,
                             cx + (grow ? h * 0.75f : h * 0.2f), cy, acc);
        else kit::triangle(r_, cx - h * 0.45f, cy - (grow ? h * 0.2f : h * 0.75f), cx + h * 0.45f, cy - (grow ? h * 0.2f : h * 0.75f),
                           cx, cy - (grow ? h * 0.75f : h * 0.2f), acc);
    }
    else if (id == "grid" || id == "customblocks") { for (int k = 0; k < 3; ++k) { kit::line(r_, cx - h + k * h, cy - h, cx - h + k * h, cy + h, t * 0.8f, ink); kit::line(r_, cx - h, cy - h + k * h, cx + h, cy - h + k * h, t * 0.8f, ink); } }
    else if (id == "objects") { for (int k = 0; k < 3; ++k) { kit::circle(r_, cx - h * 0.75f, cy - h * 0.6f + k * h * 0.6f, h * 0.15f, acc); kit::line(r_, cx - h * 0.4f, cy - h * 0.6f + k * h * 0.6f, cx + h, cy - h * 0.6f + k * h * 0.6f, t, ink); } }
    else if (id == "keys") { kit::roundFrame(r_, {cx - h, cy - h * 0.6f, s, h * 1.2f}, 1, t, ink); for (int k = 0; k < 3; ++k) kit::fill(r_, {cx - h * 0.7f + k * h * 0.55f, cy - h * 0.25f, h * 0.3f, h * 0.2f}, ink); kit::fill(r_, {cx - h * 0.5f, cy + h * 0.15f, h, h * 0.2f}, acc); }
    else if (id == "about") { kit::ring(r_, cx, cy, h * 0.9f, t, ink); kit::fill(r_, {cx - t / 2, cy - h * 0.1f, t, h * 0.55f}, acc); kit::circle(r_, cx, cy - h * 0.4f, t * 0.7f, acc); }
    else if (id == "select" || id == "draw" || id == "erase" || id == "fill" || id == "pick" || id == "pan" || id == "playbot") {
        static const std::map<std::string, int> kGlyph = {{"select", 0}, {"draw", 1}, {"erase", 2}, {"fill", 3}, {"pick", 4}, {"pan", 5}, {"playbot", 6}};
        const int sz = static_cast<int>(std::lround(s + 2));
        drawToolGlyph(kGlyph.at(id), {static_cast<int>(std::lround(cx - sz / 2.0f)), static_cast<int>(std::lround(cy - sz / 2.0f)), sz, sz}, on);
    } else if (id.rfind("lock", 0) == 0) {
        kit::icon(r_, kit::Icon::Lock, cx, cy, s, on ? ink : K().iconOff);
    } else if (id.rfind("hide", 0) == 0) {
        kit::icon(r_, kit::Icon::Eye, cx, cy, s, ink);
        if (on) kit::line(r_, cx - h, cy + h * 0.8f, cx + h, cy - h * 0.8f, t * 1.2f, acc);
    } else if (id.rfind("stage", 0) == 0) {
        page(cx - h * 0.7f, cy - h, h * 1.4f, s);
        kit::text(r_, id == "stage0" ? "M" : id.substr(5), cx, cy - h * 0.55f, s * 0.6f, acc, kit::Align::Center, kit::Weight::Heavy);
    }
}

void Editor::drawRibbonBar() {
    const int top = kTitleH + kTabsH;
    const float uw = static_cast<float>(uiW());
    // Classic colour theme: the MapEditor's ribbon (measured from neoarc's MarioMapEditor.exe): a pale blue tab strip,
    // the open tab a raised white box joined to the F0F0F0 body, A0A0A0 edges, each group's name on a BFCDDB bar.
    const bool classic = edlook::index() == edlook::Classic;
    if (classic) {
        kit::fill(r_, {0, static_cast<float>(kTitleH), uw, static_cast<float>(kTabsH)}, kit::argb(0xECEEFC));
        kit::fill(r_, {0, static_cast<float>(top), uw, static_cast<float>(kBodyH)}, kit::argb(0xF0F0F0));
        kit::fill(r_, {0, static_cast<float>(top) - 0.5f, uw, 0.5f}, kit::argb(0xA0A0A0));
        kit::fill(r_, {0, static_cast<float>(top + kBodyH) - 0.5f, uw, 0.5f}, kit::argb(0xA4A4A4));
    } else {
        kit::fill(r_, {0, static_cast<float>(kTitleH), uw, static_cast<float>(kTabsH + kBodyH)}, K().panel);
        kit::fill(r_, {0, static_cast<float>(top), uw, static_cast<float>(kBodyH)}, K().panelAlt);
        kit::fill(r_, {0, static_cast<float>(top + kBodyH) - 0.5f, uw, 0.5f}, K().border);
    }
    const auto hits = ribbonHits();
    const std::vector<RibbonGroup> groups = ribbonGroups(tab_);  // once a frame: the button labels below (review: 3DS)
    const int curTab = tab_;
    // the accent underline glides under the open tab (Classic: the open tab is a box instead)
    for (const DockHit& h : hits)
        if (!classic && h.cmd == "rtab:" + std::to_string(curTab)) {
            const float x = anim::ease(anim::id("ribbonTabX"), static_cast<float>(h.rc.x + 5), anim::kSnappy);
            const float w = anim::ease(anim::id("ribbonTabW"), static_cast<float>(h.rc.w - 10), anim::kSnappy);
            kit::roundFill(r_, {x, kTitleH + kTabsH - 2.0f, w, 1.5f}, 0.75f, K().accent);
        }
    // Classic: the MapEditor group boxes first, so the palette cells and their drop-down marks sit on top of the bars.
    if (classic)
        for (const DockHit& h : hits) {
            const std::string& c = h.cmd;
            if (c.rfind("rgroup:", 0) != 0) continue;
            const kit::FRect box{h.rc.x - 3.0f, static_cast<float>(top) + 1.5f, h.rc.w + 6.0f, kBodyH - 3.0f};
            // Review: the name bar starts below the group's lowest button / palette cell, never under the cells.
            float barTop = static_cast<float>(h.rc.y);
            for (const DockHit& o : hits) {
                if (o.cmd.rfind("rgroup:", 0) == 0 || o.cmd.rfind("rtab:", 0) == 0 || o.cmd.rfind("rscroll:", 0) == 0 || o.rc.y < top ||
                    o.rc.x < h.rc.x || o.rc.x >= h.rc.x + h.rc.w)
                    continue;
                barTop = std::max(barTop, static_cast<float>(o.rc.y + o.rc.h) + 0.5f);
            }
            barTop = std::min(barTop, box.y + box.h - 5.0f);  // review: at least 4 px of bar, always inside the group box
            const float barH = box.y + box.h - 1.0f - barTop;
            kit::fill(r_, {box.x, box.y, box.w, 0.5f}, kit::argb(0xFFFFFF));
            kit::fill(r_, {box.x, box.y, 0.5f, box.h}, kit::argb(0xFFFFFF));
            kit::fill(r_, {box.x + box.w - 0.5f, box.y, 0.5f, box.h}, kit::argb(0xC5CAD1));
            kit::fill(r_, {box.x, box.y + box.h - 0.5f, box.w, 0.5f}, kit::argb(0xC5CAD1));
            kit::fill(r_, {box.x + 0.5f, barTop, box.w - 1.0f, barH}, kit::argb(0xBFCDDB));
            kit::textMid(r_, kit::fit(c.substr(7), kTiny, h.rc.w - 2.0f), h.rc.x + h.rc.w / 2.0f, barTop, barH, kTiny,
                         kit::argb(0x000000), kit::Align::Center);
        }
    std::vector<PaletteEntry> dropVariants;
    UiRect dropFrom{};
    int cellNo = 0;
    for (const DockHit& h : hits) {
        const bool hover = h.rc.contains(mouseX_, mouseY_) && menuOpen_ < 0;
        const std::string& c = h.cmd;
        if (c.rfind("rtab:", 0) == 0) {
            const int t = std::stoi(c.substr(5));
            const std::string name = ribbonTabName(t);
            const bool on = t == curTab;
            if (classic) {  // MapEditor tabs: plain black names, the open one in a box that opens into the body
                const kit::FRect b{static_cast<float>(h.rc.x), static_cast<float>(h.rc.y) + 2.0f, static_cast<float>(h.rc.w),
                                   static_cast<float>(top - h.rc.y) - 1.5f};
                if (on) {
                    kit::fill(r_, {b.x, b.y, b.w, b.h + 1.0f}, kit::argb(0xF0F0F0));
                    kit::fill(r_, {b.x, b.y, b.w, 0.5f}, kit::argb(0xA0A0A0));
                    kit::fill(r_, {b.x, b.y, 0.5f, b.h + 0.5f}, kit::argb(0xA0A0A0));
                    kit::fill(r_, {b.x + b.w - 0.5f, b.y, 0.5f, b.h + 0.5f}, kit::argb(0xA0A0A0));
                } else if (hover) {
                    kit::fill(r_, b, kit::argb(0xFFFFFF, 0xB0));
                }
                kit::textMid(r_, name, h.rc.x + h.rc.w / 2.0f, h.rc.y + 1.0f, h.rc.h - 1.0f, kTxt, kit::argb(0x000000), kit::Align::Center);
                continue;
            }
            if (hover && !on) kit::roundFill(r_, F(h.rc).inset(1, 1), kit::rSmall, K().hover);
            kit::textMid(r_, name, h.rc.x + h.rc.w / 2.0f, h.rc.y, h.rc.h - 1.0f, kTxt, on ? K().textBright : K().textDim, kit::Align::Center,
                         on ? kit::Weight::Bold : kit::Weight::Regular);
        } else if (c == "search") {
            kit::roundFill(r_, F(h.rc), h.rc.h / 2.0f, K().bg);
            kit::roundFrame(r_, F(h.rc), h.rc.h / 2.0f, searching_ ? 0.9f : 0.5f, searching_ ? K().accent : hover ? K().focus : K().border);
            kit::icon(r_, kit::Icon::Search, h.rc.x + 7.0f, h.rc.y + h.rc.h / 2.0f, 5.5f, K().textDim);
            std::string shown = search_ + (searching_ && (ticks_ / 30) % 2 ? "|" : "");
            if (search_.empty() && !searching_) {
                // Longest placeholder that fits whole: never a cut-off "Search o..." (Anthony, Beta 6).
                shown = "Search";
                for (const char* p : {"Search objects   /", "Search objects"})
                    if (kit::textW(p, kSmall) <= h.rc.w - 16.0f) { shown = p; break; }
            }
            kit::textMid(r_, kit::fit(shown, kSmall, h.rc.w - 16.0f), h.rc.x + 13.0f, h.rc.y, h.rc.h, kSmall, search_.empty() ? K().textDim : K().text);
            if (hover) hoverName_ = "Find any object (type its name)  [/]";
        } else if (c.rfind("cmd:", 0) == 0) {
            const std::string id = c.substr(4), base = baseId(id);
            const bool on = commandOn(base) || (base == "draw" && tool_ == Tool::Draw);
            const bool pressed = hover && (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK);
            const float lift = anim::ease(anim::id(c.c_str()), hover ? 1.0f : 0.0f, anim::kSnappy);
            kit::FRect r = F(h.rc);
            if (classic && (on || lift > 0.01f)) {  // Windows button highlight: light blue box, blue edge
                kit::fill(r_, r, on ? kit::argb(0xC4E0FA) : kit::argb(0xE5F1FB, static_cast<uint8_t>(255 * lift)));
                const kit::Argb edge = kit::argb(on ? 0x3399FF : 0x7EB4EA, static_cast<uint8_t>(255 * (on ? 1.0f : lift)));
                kit::fill(r_, {r.x, r.y, r.w, 0.5f}, edge);
                kit::fill(r_, {r.x, r.y + r.h - 0.5f, r.w, 0.5f}, edge);
                kit::fill(r_, {r.x, r.y, 0.5f, r.h}, edge);
                kit::fill(r_, {r.x + r.w - 0.5f, r.y, 0.5f, r.h}, edge);
            } else if (on) kit::roundFill(r_, r, kit::rSmall, kit::mix(K().panelAlt, K().accent, 0.28f));
            if (!classic && lift > 0.01f) kit::roundFill(r_, r, kit::rSmall, kit::withAlpha(K().hover, lift));
            if (!classic && on) kit::roundFrame(r_, r, kit::rSmall, 0.5f, kit::withAlpha(K().accent, 0.8f));
            if (pressed) r = r.moved(0, 0.5f);
            std::string label;
            for (const RibbonGroup& g : groups)
                for (const RibbonItem& it : g.items)
                    if (label.empty() && it.id == id) label = it.label;
            const bool bigBtn = h.rc.h > kSmallH;
            if (bigBtn) {
                drawRibbonIcon(id, r.cx(), r.y + 11, 13, false);
                kit::textMid(r_, kit::fit(label, kTiny, r.w - 2), r.cx(), r.y + 21, 9, kTiny, K().text, kit::Align::Center);
            } else {
                drawRibbonIcon(id, r.x + 6, r.cy(), 7.5f, false);
                kit::textMid(r_, label, r.x + 13, r.y, r.h, kTiny, K().text);
            }
            if (hover) {
                std::string key;
                for (int m = 0; m < 6 && key.empty(); ++m)
                    for (const MenuItem& mi : menuItems(m))
                        if (mi.id == base) key = mi.key;
                if (base == "select") key = "S";
                if (base == "erase") key = "E";
                hoverName_ = label + (key.empty() ? std::string() : "  [" + key + "]");
            }
        } else if (c.rfind("rgroup:", 0) == 0 && classic) {  // drawn before the cells (above)
        } else if (c.rfind("rgroup:", 0) == 0) {
            kit::textMid(r_, kit::fit(c.substr(7), kTiny, h.rc.w - 2.0f), h.rc.x + h.rc.w / 2.0f, h.rc.y, h.rc.h, kTiny, K().textDim, kit::Align::Center);
            kit::fill(r_, {h.rc.x + h.rc.w + 3.0f, static_cast<float>(top + 4), 0.5f, kBodyH - 8.0f}, K().border);
        } else if (c.rfind("label:", 0) == 0) {
            kit::textMid(r_, "Nothing found", h.rc.x + 2.0f, h.rc.y, h.rc.h, kTiny, K().textDim);
        } else if (c.rfind("rscroll:", 0) == 0) {
            const bool left = c.back() != '1' || c[8] == '-';
            kit::fill(r_, F(h.rc), kit::withAlpha(K().panelAlt, 0.95f));
            const float cx = h.rc.x + h.rc.w / 2.0f, cy = h.rc.y + h.rc.h / 2.0f;
            if (left) kit::triangle(r_, cx + 1.5f, cy - 3, cx - 1.5f, cy, cx + 1.5f, cy + 3, hover ? K().accent : K().icon);
            else kit::triangle(r_, cx - 1.5f, cy - 3, cx + 1.5f, cy, cx - 1.5f, cy + 3, hover ? K().accent : K().icon);
        } else if (c == "pal" || h.tab >= 3) {  // a palette button: the style's sprite, a drop-down mark for variants
            PaletteEntry e = h.entry;
            std::vector<PaletteEntry> vs;
            int key = -1;
            if (h.tab >= 3) {
                vs = shownVariants(h.tab, h.panel, h.button);
                key = h.tab * 10000 + h.panel * 100 + h.button;
                auto it = variant_.find(key);
                const int vi = it == variant_.end() ? 0 : std::clamp(it->second, 0, static_cast<int>(vs.size()) - 1);
                e = vs[static_cast<size_t>(vi)];
                ++cellNo;
            }
            const bool on = e.type == current_.type && std::string(e.tpl) == current_.tpl && tool_ == Tool::Draw;
            const float pop = anim::ease(anim::id("ribcell", static_cast<uint32_t>(key >= 0 ? key : e.type)), hover ? 1.08f : 1.0f, anim::kSnappy);
            const kit::FRect r = F(h.rc).scaled(pop);
            kit::roundFill(r_, r, kit::rSmall, on ? kit::mix(K().bg, K().accent, 0.22f) : hover ? K().hover : kit::withAlpha(K().bg, 0.6f));
            if (on) kit::roundFrame(r_, r, kit::rSmall, 0.8f, K().accent);
            drawEntryIconAt(e, r.x + (r.w - 16) / 2, r.y + (r.h - 16) / 2, 16);
            newTag(newKey(e), r, hover);
            for (const PaletteEntry& v : vs)  // a new kind further down this tile's list
                if (v.type != e.type && news_.isNew(newKey(v))) { newTag(newKey(v), r, false); break; }
            if (iconMissing(e)) {  // shown only with View > Show unavailable: greyed, with a badge
                kit::roundFill(r_, r, kit::rSmall, kit::withAlpha(K().bg, 0.6f));
                kit::textMid(r_, "n/a", r.cx(), r.y, r.h, 4.5f, K().textDim, kit::Align::Center, kit::Weight::Bold);
                if (hover) hoverName_ = std::string(e.name) + "  - no art in this style";
            }
            if (vs.size() > 1) {
                const bool dh = hover && mouseX_ >= h.rc.x + h.rc.w - 6 && mouseY_ >= h.rc.y + h.rc.h - 6;
                kit::triangle(r_, r.r() - 4.5f, r.b() - 3.5f, r.r() - 1.0f, r.b() - 3.5f, r.r() - 2.75f, r.b() - 1.2f, dh ? K().accent : K().textBright);
            }
            if (hover) hoverName_ = std::string(e.name) + statusNote(e.type) + (vs.size() > 1 ? "  (" + std::to_string(vs.size()) + " kinds: click the arrow)" : "");
            if (hover && customBlockEmpty(e.type)) hoverName_ = "Empty: click to make a custom block";  // row 153
            if (key >= 0 && key == ribbonDrop_) { dropVariants = vs; dropFrom = h.rc; }
        }
    }
    // the open variant drop-down (the original's split-button list): sprite + name per type
    if (!dropVariants.empty()) {
        const UiRect d = ribbonDropRect(dropFrom, static_cast<int>(dropVariants.size()));
        kit::shadow(r_, F(d), kit::rCard, 3);
        kit::roundFill(r_, F(d), kit::rCard, K().window);
        kit::roundFrame(r_, F(d), kit::rCard, 0.5f, K().rim);
        for (size_t i = 0; i < dropVariants.size(); ++i) {
            const UiRect row{d.x + 2, d.y + 2 + static_cast<int>(i) * 12, d.w - 4, 12};
            const bool hover = row.contains(mouseX_, mouseY_);
            const bool cur = dropVariants[i].type == current_.type && std::string(dropVariants[i].tpl) == current_.tpl;
            if (hover) kit::roundFill(r_, F(row), kit::rSmall, K().hover);
            if (cur) kit::fill(r_, {static_cast<float>(row.x), row.y + 2.0f, 1.2f, row.h - 4.0f}, K().accent);
            drawEntryIconAt(dropVariants[i], row.x + 3.0f, row.y + 1.0f, 10);
            newTag(newKey(dropVariants[i]), {row.x + row.w - 16.0f, row.y + 4.0f, 14, 6}, hover);
            kit::textMid(r_, std::string(dropVariants[i].name) + statusNote(dropVariants[i].type), row.x + 16.0f, row.y, row.h, kSmall,
                         placeable(dropVariants[i].type) ? K().text : K().textDim);
        }
    }
}

UiRect Editor::ribbonDropRect(UiRect from, int n) const {
    const int w = 130, h = n * 12 + 4;
    return {std::clamp(from.x, 2, std::max(2, uiW() - w - 2)), from.y + from.h + 2, w, h};
}

bool Editor::handleRibbonClick(int x, int y, int button) {
    // an open variant list first
    if (ribbonDrop_ >= 0) {
        const int key = ribbonDrop_;
        ribbonDrop_ = -1;
        for (const DockHit& h : ribbonHits())
            if (h.tab >= 3 && h.tab * 10000 + h.panel * 100 + h.button == key) {
                const auto vs = shownVariants(h.tab, h.panel, h.button);
                const UiRect d = ribbonDropRect(h.rc, static_cast<int>(vs.size()));
                if (d.contains(x, y)) {
                    const int i = (y - d.y - 2) / 12;
                    if (i >= 0 && i < static_cast<int>(vs.size())) {
                        variant_[key] = i;
                        armEntry(vs[static_cast<size_t>(i)], true);
                        sfx(UiSfx::Ok);
                    }
                    return true;
                }
            }
        if (y >= kTitleH + kTabsH + kBodyH) return true;  // a click away only closes it
    }
    if (y < kTitleH || y >= kTitleH + kTabsH + kBodyH) return false;
    for (const DockHit& h : ribbonHits()) {
        if (!h.rc.contains(x, y)) continue;
        const std::string& c = h.cmd;
        if (c.rfind("rtab:", 0) == 0) {
            tab_ = std::max(0, std::stoi(c.substr(5)));
            saveUiPrefs();
            stripScroll_ = 0;
            sfx(UiSfx::Tab);
        } else if (c == "search") {
            searching_ = true;
            SDL_StartTextInput();
            if (tab_ < kFirstPaletteTab) tab_ = kFirstPaletteTab;
        } else if (c.rfind("rscroll:", 0) == 0) {
            stripScroll_ = std::clamp(stripScroll_ + (c[8] == '-' ? -80 : 80), 0, std::max(0, ribbonContentW_ - uiW() + 12));
        } else if (c.rfind("cmd:", 0) == 0) {
            shellCommand(baseId(c.substr(4)));
            sfx(UiSfx::Move);
        } else if (c == "pal") {
            if (button == SDL_BUTTON_MIDDLE) toggleFavourite(h.entry.type);
            else {
                armEntry(h.entry, true);
                paletteDrag_ = button == SDL_BUTTON_LEFT;
                dragFromX_ = x;
                dragFromY_ = y;
            }
        } else if (h.tab >= 3) {
            const auto vs = shownVariants(h.tab, h.panel, h.button);
            const int key = h.tab * 10000 + h.panel * 100 + h.button;
            const bool arrow = vs.size() > 1 && x >= h.rc.x + h.rc.w - 6 && y >= h.rc.y + h.rc.h - 6;
            if (button == SDL_BUTTON_MIDDLE) {
                auto it = variant_.find(key);
                toggleFavourite(vs[static_cast<size_t>(it == variant_.end() ? 0 : std::clamp(it->second, 0, static_cast<int>(vs.size()) - 1))].type);
            } else if (arrow || (button == SDL_BUTTON_RIGHT && vs.size() > 1)) {
                ribbonDrop_ = key;  // the variant list
                sfx(UiSfx::Pop);
            } else if (button == SDL_BUTTON_LEFT && vs.size() == 1 && customBlockEmpty(vs[0].type)) {
                openCustomBlocks(vs[0].type - CustomBlocks::kFirst);  // row 153: an empty slot opens Custom blocks on it
                sfx(UiSfx::Ok);
            } else {
                pickVariant(h, SDL_BUTTON_LEFT);
                paletteDrag_ = button == SDL_BUTTON_LEFT;  // drag it onto the level, a block or an enemy
                dragFromX_ = x;
                dragFromY_ = y;
                sfx(UiSfx::Move);
            }
        }
        return true;
    }
    return true;  // the ribbon's empty space
}

// ================================================================ property grid

std::vector<Editor::PropRow> Editor::propRows(const std::vector<Field>& fields, bool stage, UiRect rc) const {
    std::vector<PropRow> out;
    const auto sc = panelScroll_.find(static_cast<int>(dock::Panel::Properties));
    int y = rc.y + kPropTop - (sc == panelScroll_.end() ? 0 : sc->second);
    std::vector<std::string> order;
    for (const Field& f : fields) {
        const std::string c = categoryOf(f.key, stage);
        if (std::find(order.begin(), order.end(), c) == order.end()) order.push_back(c);
    }
    const std::string q = lower(propSearch_);
    for (const std::string& cat : order) {
        std::vector<int> rows;
        for (size_t i = 0; i < fields.size(); ++i)
            if (categoryOf(fields[i].key, stage) == cat &&
                (q.empty() || lower(fields[i].label).find(q) != std::string::npos || lower(fields[i].key).find(q) != std::string::npos))
                rows.push_back(static_cast<int>(i));
        if (rows.empty()) continue;
        out.push_back({-1, cat, {rc.x, y, rc.w, kRow}});
        y += kRow;
        if (propClosed_.count(cat) && q.empty()) continue;
        // Ability cards (Bit rows) pack into a grid of card tiles, as many per line as fit (Anthony: "show the icons and
        // names"); every other field is a full-width row.
        const int tileW = kCardTileW, tileH = kCardTileH, cols = std::max(1, (rc.w - 4) / tileW);
        int col = 0;
        for (int i : rows) {
            if (fields[static_cast<size_t>(i)].kind == Field::Bit) {
                out.push_back({i, cat, {rc.x + 2 + col * tileW, y + 1, tileW - 2, tileH - 2}});
                if (++col == cols) { col = 0; y += tileH; }
                continue;
            }
            if (col) { col = 0; y += tileH; }
            out.push_back({i, cat, {rc.x, y, rc.w, kRow}});
            y += kRow;
        }
        if (col) y += tileH;
    }
    return out;
}

void Editor::drawPropertyGrid(UiRect rc) {
    json* obj = objectJson(selected_);
    if (!obj && selItemCell_ >= 0) {  // an item (no fields of its own): what it is, and its costume when it has one
        const int w = std::max(1, viewer_.level().widthTiles);
        const int type = viewer_.itemAt(selItemCell_ % w, selItemCell_ / w);
        if (type) {
            const PaletteEntry* e = editorEntry(type);
            if (e) drawEntryIconAt(*e, rc.x + 4.0f, rc.y + 2.0f, 10);
            const bool enemyInside = viewer_.enemyContentAt(selItemCell_ % w, selItemCell_ / w) == type;
            kit::textMid(r_, kit::fit((enemyInside ? "Enemy inside: " : "Item: ") + std::string(e ? e->name : std::to_string(type)), kSmall, rc.w - 18.0f), rc.x + 17.0f,
                         rc.y + 1.0f, 12, kSmall, K().textBright, kit::Align::Left, kit::Weight::Bold);
            if (costume::isCostumeItem(type)) {
                const UiRect b{rc.x + 6, rc.y + 18, rc.w - 12, 14};
                const bool h = b.contains(mouseX_, mouseY_);
                kit::roundFill(r_, F(b), kit::rSmall, h ? kit::mix(K().accent, 0xFFFFFFFF, 0.12f) : K().accent);
                kit::icon(r_, kit::Icon::Char, b.x + 8.0f, b.y + b.h / 2.0f, 7, K().accentText);
                kit::textMid(r_, "Choose costume...  [C]", b.x + 15.0f, b.y, b.h, kSmall, K().accentText, kit::Align::Left, kit::Weight::Bold);
                kit::text(r_, "A costume, or Random", rc.x + 6.0f, rc.y + 36.0f, kTiny, K().textDim);
            } else if (const json* entry = itemEntry(selItemCell_); entry && freeItemCell(selItemCell_)) {
                // A free item (in an empty cell): Movement, Moves (as the original) / Stays still (ours, "MVRStill")
                const bool still = entry->value("MVRStill", false);
                kit::text(r_, "Movement", rc.x + 6.0f, rc.y + 20.0f, kSmall, K().textDim);
                for (int k = 0; k < 2; ++k) {
                    const UiRect b = itemMoveRect(rc, k);
                    const bool on = (k == 1) == still, h = b.contains(mouseX_, mouseY_);
                    kit::roundFill(r_, F(b), kit::rSmall, on ? K().accent : h ? K().hover : K().button);
                    kit::textMid(r_, k == 0 ? "Moves" : "Stays still", b.x + b.w / 2.0f, static_cast<float>(b.y), static_cast<float>(b.h), kSmall,
                                 on ? K().accentText : K().text, kit::Align::Center, kit::Weight::Bold);
                }
                kit::text(r_, still ? "Sits where it is until collected." : "Walks and falls, like the original.", rc.x + 6.0f, rc.y + 46.0f,
                          kTiny, K().textDim);
            } else if (!wingsEntry(selItemCell_)) {
                kit::text(r_, "Items have no settings. Right-click for more.", rc.x + 6.0f, rc.y + 20.0f, kTiny, K().textDim);
            }
            // Wings (Beta 6 #121): every item in the Item list, free or in a block, and an enemy inside a block (wingsEntry).
            // "Winged" on the entry; the original skips it on items, and the add-on list is ours.
            if (const json* entry = wingsEntry(selItemCell_)) {
                const UiRect b = itemWingsRect(rc, freeItemCell(selItemCell_));
                const bool on = itemWinged(*entry), h = b.contains(mouseX_, mouseY_);
                kit::roundFill(r_, F(b), kit::rSmall, on ? K().accent : h ? K().hover : K().button);
                kit::textMid(r_, on ? "Wings: On" : "Wings: Off", b.x + b.w / 2.0f, static_cast<float>(b.y), static_cast<float>(b.h), kSmall,
                             on ? K().accentText : K().text, kit::Align::Center, kit::Weight::Bold);
                kit::text(r_, on ? "Flaps and hops (Revival)." : "Give it wings: it hops.", rc.x + 6.0f, static_cast<float>(b.y + b.h + 3), kTiny, K().textDim);
            }
            return;
        }
        selItemCell_ = -1;
    }
    const bool stage = !obj;
    json& data = obj ? *obj : viewer_.levelData();
    const auto fields = obj ? objectFields(*obj) : settingsFields();
    // title: what is being edited
    {
        std::string title = "Stage settings: " + LevelViewer::stageName(viewer_.stage());
        if (obj) {
            const int type = obj->value("Type", 0);
            const PaletteEntry* e = editorEntryOf(*obj);
            title = (e ? std::string(e->name) : std::string("Object")) + "  #" + std::to_string(type);
            if (!extraSel_.empty()) title += "  (+" + std::to_string(extraSel_.size()) + " more selected)";
            if (e) drawEntryIconAt(*e, rc.x + 4.0f, rc.y + 2.0f, 10);
        }
        kit::textMid(r_, kit::fit(title, kSmall, rc.w - 18.0f), rc.x + (obj ? 17.0f : 5.0f), rc.y + 1.0f, 12, kSmall, K().textBright, kit::Align::Left, kit::Weight::Bold);
    }
    // search
    const UiRect sr{rc.x + 4, rc.y + 13, rc.w - 8, 11};
    kit::roundFill(r_, F(sr), sr.h / 2.0f, K().bg);
    kit::roundFrame(r_, F(sr), sr.h / 2.0f, propSearching_ ? 0.9f : 0.5f, propSearching_ ? K().accent : K().border);
    kit::icon(r_, kit::Icon::Search, sr.x + 6.0f, sr.y + sr.h / 2.0f, 5, K().textDim);
    {  // #83: at the Small panel width the placeholder shortens ("Search properties" > "Search" > "") instead of being clipped
        const float room = sr.w - 14.0f;
        std::string hint = "Search properties";
        if (kit::textW(hint, kTiny) > room) hint = "Search";
        if (kit::textW(hint, kTiny) > room) hint.clear();
        kit::textMid(r_, propSearch_.empty() && !propSearching_ ? hint : kit::fit(propSearch_, kTiny, room) + (propSearching_ && (ticks_ / 30) % 2 ? "|" : ""),
                     sr.x + 11.0f, sr.y, sr.h, kTiny, propSearch_.empty() ? K().textDim : K().text);
    }
    // header row
    const int split = rc.x + static_cast<int>(rc.w * propSplit_);
    const UiRect hr{rc.x, rc.y + 26, rc.w, 10};
    kit::fill(r_, F(hr), K().bg);
    {  // #83: each header word only when it fits its column (at Small they overlapped: "Property|Value")
        auto head = [&](const char* full, const char* shortWord, float x, float room) {
            const std::string w = kit::textW(full, kTiny, kit::Weight::Bold) <= room ? full : kit::textW(shortWord, kTiny, kit::Weight::Bold) <= room ? shortWord : "";
            if (!w.empty()) kit::textMid(r_, w, x, hr.y, hr.h, kTiny, K().textDim, kit::Align::Left, kit::Weight::Bold);
        };
        head("Property", "Prop", hr.x + 10.0f, static_cast<float>(split) - 2.0f - (hr.x + 10.0f));
        head("Value", "Val", split + 4.0f, static_cast<float>(hr.x + hr.w) - 2.0f - (split + 4.0f));
    }
    kit::fill(r_, {static_cast<float>(split), static_cast<float>(hr.y), 0.5f, static_cast<float>(hr.h)}, K().border);
    // rows (clipped between the header and the footer)
    const UiRect body{rc.x, rc.y + kPropTop, rc.w, std::max(0, rc.h - kPropTop - kPropFoot)};
    const SDL_Rect clip{body.x, body.y, body.w, body.h};
    SDL_RenderSetClipRect(r_, &clip);
    int focusField = -1, hoverBit = -1;
    for (const PropRow& row : propRows(fields, stage, rc)) {
        if (row.rc.y + row.rc.h < body.y || row.rc.y > body.y + body.h) continue;
        const bool hover = row.rc.contains(mouseX_, mouseY_) && body.contains(mouseX_, mouseY_);
        if (row.field < 0) {  // category header
            kit::fill(r_, F(row.rc), kit::withAlpha(K().panelAlt, 0.9f));
            const bool closed = propClosed_.count(row.category) && propSearch_.empty();
            const float cx = row.rc.x + 5.0f, cy = row.rc.y + row.rc.h / 2.0f;
            const float turn = anim::ease(anim::id(("cat" + row.category).c_str()), closed ? 0.0f : 1.0f, anim::kSnappy);
            if (turn < 0.5f) kit::triangle(r_, cx - 1.5f, cy - 2.2f, cx + 2, cy, cx - 1.5f, cy + 2.2f, K().icon);
            else kit::triangle(r_, cx - 2.2f, cy - 1.3f, cx + 2.2f, cy - 1.3f, cx, cy + 2, K().icon);
            kit::textMid(r_, row.category, row.rc.x + 10.0f, row.rc.y, row.rc.h, kSmall, K().textBright, kit::Align::Left, kit::Weight::Bold);
            continue;
        }
        const Field& f = fields[static_cast<size_t>(row.field)];
        const bool focus = row.field == propFocus_;
        if (f.kind == Field::Bit) {  // an ability card tile (art + name; on / off)
            if (focus) focusField = row.field;
            if (hover) hoverBit = row.field;
            drawAbilityTile(f, row.rc, fieldValue(f, data) == "Yes", focus, hover);
            continue;
        }
        if (focus) { kit::fill(r_, F(row.rc), kit::mix(K().panel, K().accent, 0.22f)); focusField = row.field; }
        else if (hover) kit::fill(r_, F(row.rc), K().hover);
        kit::fill(r_, {static_cast<float>(row.rc.x), row.rc.y + row.rc.h - 0.5f, static_cast<float>(row.rc.w), 0.5f}, kit::withAlpha(K().border, 0.6f));
        kit::fill(r_, {static_cast<float>(split), static_cast<float>(row.rc.y), 0.5f, static_cast<float>(row.rc.h)}, kit::withAlpha(K().border, 0.6f));
        const bool changed = data.contains(f.key);
        kit::textMid(r_, kit::fit(f.label, kSmall, split - row.rc.x - 12.0f), row.rc.x + 10.0f, row.rc.y, row.rc.h, kSmall, changed ? K().text : K().textDim);
        const float vx = split + 4.0f, vw = row.rc.x + row.rc.w - vx - 3;
        std::string v = fieldValue(f, data);
        if (v.empty() && f.key == "GameTheme") v = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();  // the default style
        if (v.empty() && f.key == "Theme") v = viewer_.themeName();
        if (f.kind == Field::Bool) {  // checkbox
            const kit::FRect box{vx, row.rc.y + 2.5f, 6, 6};
            const bool on = v == "Yes";
            kit::roundFill(r_, box, 1, on ? K().accent : K().bg);
            kit::roundFrame(r_, box, 1, 0.5f, on ? K().accent : K().border);
            if (on) kit::icon(r_, kit::Icon::Check, box.cx(), box.cy(), 5, K().accentText);
        } else if (f.kind == Field::Int || f.kind == Field::Float) {
            kit::textMid(r_, v, vx, row.rc.y, row.rc.h, kSmall, K().text);
            if (hover && row.rc.contains(mouseX_, mouseY_) && mouseX_ >= split) {  // steppers
                kit::textMid(r_, "-", vx + vw - 12, row.rc.y, row.rc.h, kSmall, K().accent, kit::Align::Center, kit::Weight::Bold);
                kit::textMid(r_, "+", vx + vw - 4, row.rc.y, row.rc.h, kSmall, K().accent, kit::Align::Center, kit::Weight::Bold);
            }
        } else {
            const bool list = f.kind == Field::Enum || f.kind == Field::Choice || !f.options.empty();
            std::string shown = v;
            if (f.kind == Field::Enum) {  // the original shows "0 (None)"
                const json raw = data.contains(f.key) ? data[f.key] : json();
                if (raw.is_number()) shown = std::to_string(raw.get<int>()) + " (" + v + ")";
            }
            // A pipe's Color: its swatch before the name (Green / Orange / Blue / Red).
            const bool pipeColour = f.key == "Color" && f.kind == Field::Enum && f.options.size() == 4 && f.options[0] == pipeart::kColours[0].name;
            float textX = vx;
            if (pipeColour) {
                const int ci = pipeart::colourFromName(v.c_str());
                const float sz = std::min(7.0f, static_cast<float>(row.rc.h) - 3.0f);
                const kit::FRect sw{vx, row.rc.y + (row.rc.h - sz) / 2.0f, sz, sz};
                kit::roundFill(r_, sw, 1, kit::argb(pipeart::kColours[ci < 0 ? 0 : ci].rgb));
                kit::roundFrame(r_, sw, 1, 0.5f, K().border);
                textX += sz + 3.0f;
            }
            kit::textMid(r_, kit::fit(shown, kSmall, vw - (list ? 8 : 0) - (textX - vx)), textX, row.rc.y, row.rc.h, kSmall,
                         v.empty() || f.key == "Creator" ? K().textDim : K().text);  // Creator: read-only (greyed)
            if (list) kit::triangle(r_, vx + vw - 5, row.rc.y + 4.5f, vx + vw - 1, row.rc.y + 4.5f, vx + vw - 3, row.rc.y + 6.8f, hover ? K().accent : K().icon);
        }
    }
    SDL_RenderSetClipRect(r_, nullptr);
    // description footer
    const UiRect fr{rc.x, rc.y + rc.h - kPropFoot, rc.w, kPropFoot};
    kit::fill(r_, F(fr), K().bg);
    kit::fill(r_, {static_cast<float>(fr.x), static_cast<float>(fr.y), static_cast<float>(fr.w), 0.5f}, K().border);
    if (hoverBit >= 0) focusField = hoverBit;  // the card under the pointer says what it does
    if (focusField >= 0 && focusField < static_cast<int>(fields.size()) && fields[static_cast<size_t>(focusField)].kind == Field::Bit &&
        !fields[static_cast<size_t>(focusField)].values.empty()) {
        const int bit = fields[static_cast<size_t>(focusField)].values[0];
        for (const ability::Info& a : ability::kAll)
            if (a.bit == bit) {
                kit::text(r_, std::string(a.label) + (a.inRevival ? "" : "  (coming soon)"), fr.x + 5.0f, fr.y + 2.5f, kSmall, K().textBright,
                          kit::Align::Left, kit::Weight::Bold);
                kit::text(r_, kit::fit(std::string(a.tip) + ". Click to turn it on or off.", kTiny, fr.w - 10.0f), fr.x + 5.0f, fr.y + 11.0f,
                          kTiny, K().textDim);
            }
    } else if (focusField >= 0 && focusField < static_cast<int>(fields.size())) {
        const Field& f = fields[static_cast<size_t>(focusField)];
        kit::text(r_, f.label + (f.label != f.key ? "  [" + f.key + "]" : std::string()), fr.x + 5.0f, fr.y + 2.5f, kSmall, K().textBright, kit::Align::Left, kit::Weight::Bold);
        const std::string tip = tipFor(f.key);
        const bool picker = !obj && (f.key == "GameTheme" || f.key == "Theme");
        kit::text(r_, kit::fit(picker ? std::string("Click: the style / theme picker with previews. Right-click: a list.")
                               : tip.empty() ? Prompt::pick("Click the value to change it; arrows step, Enter edits.", "Point at the value: {OK} changes it, the D-Pad steps it.") : tip, kTiny, fr.w - 10.0f),
                  fr.x + 5.0f, fr.y + 11.0f, kTiny, K().textDim);
    } else {
        kit::text(r_, obj ? "Pick a property" : "Click an object to see its properties", fr.x + 5.0f, fr.y + 6.0f, kTiny, K().textDim);
    }
}

// One ability card in Stage settings (Anthony: "where do you set the ability cards? I want it to look nice and show the
// icons and names"): the stage-intro card art, its name under it; on = full colour with a check badge, off = dimmed; a
// card the game does not play yet says "soon". A click (or Enter / left / right on the focused one) turns it on or off.
void Editor::drawAbilityTile(const Field& f, UiRect rc, bool on, bool focus, bool hover) {
    const int bit = f.values.empty() ? 0 : f.values[0];
    const ability::Info* info = nullptr;
    for (const ability::Info& a : ability::kAll)
        if (a.bit == bit) info = &a;
    kit::roundFill(r_, F(rc), kit::rSmall, on ? kit::mix(K().panel, K().accent, 0.18f) : hover ? K().hover : K().bg);
    kit::roundFrame(r_, F(rc), kit::rSmall, focus ? 1.0f : 0.5f, focus ? K().accent : on ? kit::withAlpha(K().accent, 0.7f) : K().border);
    // The art: the improved card's face-on frame, 30 u wide in the tile's top.
    if (!abilitySheetTried_) { abilitySheetTried_ = true; abilities::loadImprovedSheet(viewer_.dataDirs(), abilitySheet_); }
    bool drawn = false;
    const int artW = rc.w - 10, artH = artW * 42 / 34;
    if (paletteTex_ && !abilitySheet_.frames.empty())
        if (SDL_Texture* t = paletteTex_->get(abilitySheet_.image)) {
            SDL_SetTextureAlphaMod(t, on ? 255 : 90);
            const abilities::Card card{bit, abilities::kindOf(bit), info ? info->label : f.label};
            drawn = abilities::drawImprovedCard(r_, t, abilitySheet_, card, rc.x + (rc.w - artW) / 2, rc.y + 2, static_cast<float>(artW) / 40.0f,
                                                static_cast<float>(artH) / 42.0f);
            SDL_SetTextureAlphaMod(t, 255);
        }
    if (!drawn) {  // no card sheet in the data folders: the kit's star as a stand-in
        kit::Opacity dim(on ? 1.0f : 0.4f);
        kit::icon(r_, kit::Icon::Star, rc.x + rc.w / 2.0f, rc.y + 2 + artH / 2.0f, 14, K().icon, on);
    }
    // The name under it (two short lines at most), dimmed when off.
    {
        kit::Opacity dim(on ? 1.0f : 0.55f);
        const std::string name = info ? info->label : f.label;
        // The full name, never cut with "..." (Anthony row 39): two lines, smaller only when a word still does not fit.
        const float nameTop = static_cast<float>(rc.y + 2 + artH);
        kit::textLines(r_, kit::fitLabel(name, rc.w - 2.0f, kTiny, kit::Weight::Bold, 2, 0.75f), rc.x + rc.w / 2.0f, nameTop,
                       static_cast<float>(rc.y + rc.h) - nameTop, on ? K().textBright : K().text);
    }
    if (on) {  // the check badge
        const float bx = rc.x + rc.w - 5.0f, by = rc.y + 5.0f;
        kit::circle(r_, bx, by, 4.0f, K().accent);
        kit::icon(r_, kit::Icon::Check, bx, by, 5, K().accentText, true);
    }
    if (info && !info->inRevival) kit::badge(r_, {rc.x + 2.0f, rc.y + 2.0f, 16, 7}, "soon", K().warn, K().inkDark);
}

// The open value list, drawn above every panel (EditorShell::drawShell) so the panel below never cuts it off.
void Editor::drawPropDrop() {
    if (!propDrop_.open) return;
    json* obj = objectJson(selected_);
    json& data = obj ? *obj : viewer_.levelData();
    const auto fields = obj ? objectFields(*obj) : settingsFields();
    if (propDrop_.field >= 0 && propDrop_.field < static_cast<int>(fields.size())) {
        const Field& f = fields[static_cast<size_t>(propDrop_.field)];
        const UiRect d = propDrop_.rc;
        kit::shadow(r_, F(d), kit::rCard, 3);
        kit::roundFill(r_, F(d), kit::rCard, K().window);
        kit::roundFrame(r_, F(d), kit::rCard, 0.5f, K().rim);
        const std::string cur = fieldValue(f, data);
        const int first = propDrop_.scroll;
        for (int i = first; i < static_cast<int>(f.options.size()) && (i - first + 1) * kRow + 2 <= d.h; ++i) {
            const UiRect row{d.x + 2, d.y + 2 + (i - first) * kRow, d.w - 4, kRow};
            const bool hover = row.contains(mouseX_, mouseY_);
            if (hover) kit::roundFill(r_, F(row), kit::rSmall, K().hover);
            const bool on = f.options[static_cast<size_t>(i)] == cur;
            if (on) kit::icon(r_, kit::Icon::Check, row.x + 5.0f, row.y + row.h / 2.0f, 5, K().accent);
            const std::string label = f.kind == Field::Enum ? std::to_string(f.values.empty() ? i : f.values[static_cast<size_t>(i)]) + " (" + f.options[static_cast<size_t>(i)] + ")"
                                                            : f.options[static_cast<size_t>(i)];
            float tx = row.x + 11.0f;
            if (f.key == "Color" && f.kind == Field::Enum && f.options.size() == 4 && f.options[0] == pipeart::kColours[0].name) {  // pipe colours: a swatch beside each name
                const float sz = std::min(8.0f, row.h - 2.0f);
                const kit::FRect sw{tx, row.y + (row.h - sz) / 2.0f, sz, sz};
                kit::roundFill(r_, sw, 1, kit::argb(pipeart::kColours[std::min(i, 3)].rgb));
                kit::roundFrame(r_, sw, 1, 0.5f, K().border);
                tx += sz + 3.0f;
            }
            if (f.key == "MVRCharacter") {  // each character's head beside its name
                const std::string name = label.substr(0, label.find(' '));
                if (SDL_Texture* head = characterHead(name)) {
                    const SDL_FRect dst{tx, row.y + 0.5f, row.h - 1.0f, row.h - 1.0f};
                    SDL_RenderCopyF(r_, head, nullptr, &dst);
                }
                tx += row.h + 2.0f;
            }
            kit::textMid(r_, label, tx, row.y, row.h, kSmall, on ? K().textBright : K().text);
        }
    }
}

// A cell's Item-list entry (nullptr when the cell holds none), whether that cell is empty (a free item), and the
// Movement row's two buttons.
json* Editor::itemEntry(int cell) {
    auto it = viewer_.levelData().find("Item");
    if (it == viewer_.levelData().end() || !it->is_array()) return nullptr;
    for (json& o : *it)
        if (o.is_object() && o.value("Index", -1) == cell) return &o;
    return nullptr;
}
// The entry the Wings button writes "Winged" on (Beta 6 #121): the Item-list entry, or for an enemy inside a block (the
// add-on list LevelViewer::kEnemyBlockKey) that entry. Null: no Wings button.
json* Editor::wingsEntry(int cell) {
    const int w = std::max(1, viewer_.level().widthTiles);
    const int type = viewer_.itemAt(cell % w, cell / w);
    if (viewer_.enemyContentAt(cell % w, cell / w) == type && type != 0) {
        auto it = viewer_.levelData().find(LevelViewer::kEnemyBlockKey);
        if (it == viewer_.levelData().end() || !it->is_array()) return nullptr;
        for (json& o : *it)
            if (o.is_object() && o.value("Index", -1) == cell) return &o;
        return nullptr;
    }
    if (costume::isCostumeItem(type)) return nullptr;
    return itemEntry(cell);
}
bool Editor::freeItemCell(int cell) const {
    const int w = std::max(1, viewer_.level().widthTiles);
    return viewer_.level().tileAt(cell % w, cell / w) == 0;
}
UiRect Editor::itemMoveRect(UiRect rc, int k) {
    const int bw = (rc.w - 14) / 2;
    return {rc.x + 6 + k * (bw + 2), rc.y + 30, bw, 13};
}

bool Editor::handlePropertyGrid(const SDL_Event& e, UiRect rc) {
    json* obj = objectJson(selected_);
    if (!obj && selItemCell_ >= 0) {  // an item: the costume button
        if (e.type == SDL_MOUSEBUTTONDOWN && rc.contains(e.button.x, e.button.y)) {
            const int w = std::max(1, viewer_.level().widthTiles);
            const int cellType = viewer_.itemAt(selItemCell_ % w, selItemCell_ / w);
            if (json* entry = wingsEntry(selItemCell_); entry && itemWingsRect(rc, freeItemCell(selItemCell_)).contains(e.button.x, e.button.y)) {
                (void)cellType;
                const bool on = !itemWinged(*entry);
                undoWhat_ = "Wings";
                pushUndo();
                if (json* again = wingsEntry(selItemCell_)) {  // (pushUndo may copy the level: look it up again)
                    if (on) (*again)["Winged"] = true;
                    else again->erase("Winged");  // off writes nothing (the original's file stays as it was)
                }
                markDirty();
                viewer_.objectsChanged();
                playSE("DesignToggleProperty");
                return true;
            }
            if (UiRect{rc.x + 6, rc.y + 18, rc.w - 12, 14}.contains(e.button.x, e.button.y) &&
                costume::isCostumeItem(viewer_.itemAt(selItemCell_ % w, selItemCell_ / w)))
                openCostumePicker(selItemCell_);
            else if (json* entry = itemEntry(selItemCell_); entry && freeItemCell(selItemCell_))
                for (int k = 0; k < 2; ++k)
                    if (itemMoveRect(rc, k).contains(e.button.x, e.button.y) && entry->value("MVRStill", false) != (k == 1)) {
                        undoWhat_ = "Item movement";
                        pushUndo();
                        if (json* again = itemEntry(selItemCell_)) {  // (pushUndo may copy the level: look it up again)
                            if (k == 1) (*again)["MVRStill"] = true;
                            else again->erase("MVRStill");  // the default writes nothing (the original's file stays as it was)
                        }
                        markDirty();
                        viewer_.objectsChanged();
                        playSE("DesignToggleProperty");
                    }
            return true;
        }
        if (viewer_.itemAt(selItemCell_ % std::max(1, viewer_.level().widthTiles), selItemCell_ / std::max(1, viewer_.level().widthTiles)))
            return false;
        selItemCell_ = -1;
    }
    const bool stage = !obj;
    json& data = obj ? *obj : viewer_.levelData();
    const auto fields = obj ? objectFields(*obj) : settingsFields();
    auto changed = [this, stage, obj](const std::string& key) {
        if (obj && key == "MVRCharacter" && obj->contains("MVRCharacter")) {  // the START marker's Character row
            std::string name = (*obj)["MVRCharacter"].is_string() ? (*obj)["MVRCharacter"].get<std::string>() : "Mario";
            if (const size_t sp = name.find(' '); sp != std::string::npos) name.resize(sp);  // "Luigi (not in this style)"
            obj->erase("MVRCharacter");
            for (const ObjRef& ref : extraSel_)
                if (json* o = objectJson(ref)) o->erase("MVRCharacter");
            if (setCharacter_) setCharacter_(name);
            else viewer_.setCharacter(name);
            toast("Playing as " + name + (viewer_.styleRules().characterAllowed(name) ? "" : " (this style plays as Mario)"));
            return;
        }
        if (stage) settingsChanged(key);
        else viewer_.objectsChanged();
    };
    // Edit-many: the change goes to every selected object of the same type that has the field.
    auto apply = [&](const Field& f, const std::function<void(json&)>& set) {
        undoWhat_ = "Change " + f.label;
        pushUndo();
        set(data);
        if (obj)
            for (const ObjRef& ref : extraSel_)
                if (json* o = objectJson(ref); o && o->value("Type", 0) == obj->value("Type", -1)) set(*o);
        changed(f.key);
        playSE("DesignToggleProperty");
    };
    if (propSearching_) {
        // A changed search starts the filtered list at the top: the old scroll of the full list hid the matches (B5.5).
        if (e.type == SDL_TEXTINPUT) {
            if (propSearch_.size() < 30) propSearch_ += e.text.text;
            panelScroll_[static_cast<int>(dock::Panel::Properties)] = 0;
            return true;
        }
        if (e.type == SDL_KEYDOWN) {
            const SDL_Keycode k = e.key.keysym.sym;
            if (k == SDLK_BACKSPACE && !propSearch_.empty()) {
                propSearch_.pop_back();
                panelScroll_[static_cast<int>(dock::Panel::Properties)] = 0;
            }
            else if (k == SDLK_ESCAPE || k == SDLK_RETURN || k == SDLK_KP_ENTER) {
                if (k == SDLK_ESCAPE) propSearch_.clear();
                propSearching_ = false;
                SDL_StopTextInput();
            }
            return true;
        }
        if (e.type == SDL_KEYUP) return true;
        if (e.type == SDL_MOUSEBUTTONDOWN) { propSearching_ = false; SDL_StopTextInput(); }
    }
    if (propDrop_.open && e.type == SDL_MOUSEWHEEL) {
        if (propDrop_.field < static_cast<int>(fields.size())) {
            const int n = static_cast<int>(fields[static_cast<size_t>(propDrop_.field)].options.size());
            propDrop_.scroll = std::clamp(propDrop_.scroll - e.wheel.y, 0, std::max(0, n - propDrop_.rc.h / kRow));
        }
        return true;
    }
    if (propDrop_.open && e.type == SDL_MOUSEBUTTONDOWN) {  // pick from the value list
        propDrop_.open = false;
        if (propDrop_.field >= 0 && propDrop_.field < static_cast<int>(fields.size()) && propDrop_.rc.contains(e.button.x, e.button.y)) {
            const Field& f = fields[static_cast<size_t>(propDrop_.field)];
            const int i = (e.button.y - propDrop_.rc.y - 2) / kRow + propDrop_.scroll;
            if (i >= 0 && i < static_cast<int>(f.options.size())) {
                if (stage && f.key == "GameTheme") {  // a style: through switchStyle (a theme the new style has)
                    undoWhat_ = "Change " + f.label;
                    pushUndo();
                    switchStyle(f.options[static_cast<size_t>(i)]);
                    return true;
                }
                apply(f, [&](json& d) {
                    // The clear condition rows keep their list (virtual keys, EditorClearCondition.cpp).
                    if (clearCondSet(f.key, d, f.values.empty() ? i : f.values[static_cast<size_t>(i)])) return;
                    if (f.key == "MVRFacing") { setNpcFacingKeys(d, i); return; }  // NPC facing (LookAt only when needed)
                    if (f.kind == Field::Enum) {  // the stored number (the label used to overwrite it: every enum list)
                        d[f.key] = f.values.empty() ? i : f.values[static_cast<size_t>(i)];
                        if (f.key == "Layer" && d[f.key] == 0) d.erase("Layer");                        // Default is not stored
                        if (f.key == "BackgroundTheme" && d[f.key].get<int>() < 0) d.erase("BackgroundTheme");  // "Theme's own" is the key absent
                    } else {
                        d[f.key] = f.options[static_cast<size_t>(i)];  // Choice / Text suggestions: the text itself
                    }
                });
            }
            return true;
        }
        if (!rc.contains(e.button.x, e.button.y)) return false;
        return true;
    }
    if (e.type == SDL_KEYDOWN) {
        if (!rc.contains(mouseX_, mouseY_)) return false;  // keys go to the grid while the mouse is over it
        const int n = static_cast<int>(fields.size());
        if (n == 0) return false;
        propFocus_ = std::clamp(propFocus_, 0, n - 1);
        const Field& f = fields[static_cast<size_t>(propFocus_)];
        const bool big = (SDL_GetModState() & KMOD_SHIFT) != 0;
        switch (e.key.keysym.sym) {
            case SDLK_UP: propFocus_ = (propFocus_ + n - 1) % n; return true;
            case SDLK_DOWN: propFocus_ = (propFocus_ + 1) % n; return true;
            case SDLK_LEFT: case SDLK_RIGHT:
                if ((f.kind == Field::Text && f.options.empty()) || f.kind == Field::Music) return true;
                apply(f, [&](json& d) { stepField(f, d, e.key.keysym.sym == SDLK_LEFT ? -1 : 1, big); });
                return true;
            case SDLK_RETURN: case SDLK_KP_ENTER:
                if (f.kind == Field::Music) openMusicPicker(f, &data, changed);
                else if (f.kind == Field::Text) editField(f, &data, changed);
                else apply(f, [&](json& d) { stepField(f, d, 1, false); });
                return true;
            default: return false;
        }
    }
    if (e.type == SDL_MOUSEWHEEL && rc.contains(mouseX_, mouseY_)) {
        int& s = panelScroll_[static_cast<int>(dock::Panel::Properties)];
        s = std::max(0, s - e.wheel.y * kRow);  // one row a notch: two skipped the one-tile window of a small panel
        return true;
    }
    if (e.type != SDL_MOUSEBUTTONDOWN || !rc.contains(e.button.x, e.button.y)) return false;
    const int x = e.button.x, y = e.button.y;
    panelHasKeys_ = true;
    if (UiRect{rc.x + 4, rc.y + 13, rc.w - 8, 11}.contains(x, y)) { propSearching_ = true; SDL_StartTextInput(); return true; }
    const int split = rc.x + static_cast<int>(rc.w * propSplit_);
    if (y >= rc.y + 26 && y < rc.y + 36 && std::abs(x - split) <= 2) { propSplitDrag_ = true; return true; }
    if (y < rc.y + kPropTop || y >= rc.y + rc.h - kPropFoot) return true;
    for (const PropRow& row : propRows(fields, stage, rc)) {
        if (!row.rc.contains(x, y)) continue;
        if (row.field < 0) {
            if (propClosed_.count(row.category)) propClosed_.erase(row.category);
            else propClosed_.insert(row.category);
            sfx(UiSfx::Move);
            return true;
        }
        propFocus_ = row.field;
        const Field& f = fields[static_cast<size_t>(row.field)];
        if (f.kind == Field::Bit) { apply(f, [&](json& d) { stepField(f, d, 1, false); }); return true; }  // a card tile: toggles
        if (x < split) return true;  // the name: just focus
        const int vr = rc.x + rc.w - 3;
        if (f.kind == Field::Bool) { apply(f, [&](json& d) { stepField(f, d, 1, false); }); return true; }
        if (f.kind == Field::Int || f.kind == Field::Float) {
            if (x >= vr - 16) {  // - / + steppers
                const int dir = x >= vr - 8 ? 1 : -1;
                apply(f, [&](json& d) { stepField(f, d, dir, (SDL_GetModState() & KMOD_SHIFT) != 0); });
            } else {  // type a number
                const std::string key = f.key;
                const bool isFloat = f.kind == Field::Float;
                const double lo = f.min, hi = f.max;
                prompt(f.label, fieldValue(f, data), [this, key, isFloat, lo, hi, stage, changed](const std::string& text) {
                    char* end = nullptr;
                    const double v = std::strtod(text.c_str(), &end);
                    if (end == text.c_str()) return;
                    json* o = objectJson(selected_);
                    json& d = o && !stage ? *o : viewer_.levelData();
                    undoWhat_ = "Change " + key;
                    pushUndo();
                    if (clearCondSet(key, d, static_cast<int>(std::clamp(v, lo, hi)))) {}  // a clear condition's number
                    else if (isFloat) d[key] = std::clamp(v, lo, hi);
                    else d[key] = static_cast<int>(std::clamp(v, lo, hi));
                    changed(key);
                });
            }
            return true;
        }
        if (f.kind == Field::Music) { openMusicPicker(f, &data, changed); return true; }
        if (stage && (f.key == "GameTheme" || f.key == "Theme") && e.button.button != SDL_BUTTON_RIGHT) {
            openThemeMenu();  // style icons and theme preview cards (EditorTheme.cpp); right-click: the compact list
            return true;
        }
        if (f.kind == Field::Text && (f.options.empty() || e.button.button == SDL_BUTTON_RIGHT)) { editField(f, &data, changed); return true; }
        // Enum / Choice / Text with suggestions: the value list under the row
        propDrop_.open = true;
        propDrop_.field = row.field;
        propDrop_.scroll = 0;
        const int n = static_cast<int>(f.options.size());
        const int below = screenLayout().uiH - 14 - (row.rc.y + row.rc.h), above = row.rc.y - 20;
        const int h = std::min(n * kRow + 4, std::max(below, above));
        propDrop_.rc = {std::min(split, rc.x + rc.w - 90), below >= h ? row.rc.y + row.rc.h : row.rc.y - h, std::max(90, rc.x + rc.w - split), h};
        // start scrolled to the current value
        const std::string cur = fieldValue(f, data);
        for (int i = 0; i < n; ++i)
            if (f.options[static_cast<size_t>(i)] == cur) propDrop_.scroll = std::clamp(i - 2, 0, std::max(0, n - (h - 4) / kRow));
        sfx(UiSfx::Pop);
        return true;
    }
    return true;
}

}  // namespace mvr
