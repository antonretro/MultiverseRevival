#include "engine/core/Prof.h"
#include "game/editor/Editor.h"

#include "game/editor/EditorRuler.h"
#include "engine/assets/AbilityFlag.h"
#include "game/abilities/AbilityCards.h"
#include "game/player/Character.h"
#include "game/profile/AvatarPresets.h"
#include "game/profile/Stats.h"
#include "game/profile/Profile.h"
#include "game/editor/EditorLook.h"
#include "game/render/PipeArt.h"
#include "game/objects/PipeExits.h"
#include "game/objects/PipePlant.h"
#include "game/physics/TileCollision.h"
#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include "engine/audio/Audio.h"
#include "engine/platform/GamePad.h"
#include "engine/platform/FileDialog.h"
#include "game/editor/CustomBlocksEdit.h"
#include <cstring>
#include "engine/platform/Vfs.h"
#include "engine/platform/Window.h"
#include "game/levels/DesignFingerprint.h"
#include "game/levels/LevelCode.h"
#include "game/levels/LevelTags.h"
#include "engine/assets/LevelFormat.h"
#include "engine/assets/OriginalCompat.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/TrueTypeFont.h"
#include "engine/ui/Kit.h"
#include "engine/ui/Lang.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Loading.h"
#include "game/ui/MenuPane.h"
#include "game/ui/TextPromptDialog.h"
#include "game/levels/PackMaker.h"

namespace mvr {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {
constexpr int T = 16;
// Pop-ups (menu, stage settings, open, prompt, object list, manage) are laid out in the 416x240 menu area.
constexpr int W = Window::kVirtualWidth, H = Window::kVirtualHeight;
// The world target (grid and markers are drawn over the level at its size: Options > View and the zoom).
int WW() { return screenLayout().worldW; }
int WH() { return screenLayout().worldH; }
// The UI canvas (UI units): ribbon, status bar and property panel span it.
int uiW() { return screenLayout().uiW; }
int uiH() { return screenLayout().uiH; }
constexpr int kScrollSpeed = 4;               // pixels per frame while an arrow key is held
constexpr int kRow = 11;                      // panel row height
constexpr uint64_t kAutoSaveTicks = 60 * 60;  // one minute (the original auto-saves to Resources\Map\.AutoSave)

struct Command { const char* id; const char* label; const char* key; };
// Home and General tabs: the original ribbon's buttons (docs/editor.md "Ribbon"), with the key shown on hover.
// Zoom buttons and "Objects" are ours (the original zooms with its view menu and opens the list with Ctrl+F).
const Command kHome[] = {{"new", "New", "Ctrl+N"},          {"open", "Open", "Ctrl+O"},
                         {"save", "Save", "Ctrl+S"},        {"saveas", "Save as", "Ctrl+Shift+S"},
                         {"undo", "Undo", "Ctrl+Z"},        {"redo", "Redo", "Ctrl+Y"},
                         {"manage", "Manage", ""},          {"test", "Start test", "F5 / Space"},
                         {"teststart", "From start", "Ctrl+F5"}, {"ingame", "In game", "saves, then plays"},
                         {"inputs", "Inputs", "show keys in tests"}, {"trail", "Trail", "show the last test's path"},
                         {"boundary", "Boundary", "level and camera bounds"},
                         {"zoomin", "Zoom +", "= or Ctrl+wheel"}, {"zoomout", "Zoom -", "- or Ctrl+wheel"},
                         {"objects", "Objects", "Ctrl+F"},  {"settings", "Stage", ""},
                         {"theme", "Theme", "Ctrl+T"},     {"exit", "Exit", ""},
                         {"modern", "New UI", "menu bar, tools and dock (ours)"}};
const Command kGeneral[] = {{"select", "Select", "S"},   {"erase", "Eraser", "E"},   {"fill", "Fill", "F"},
                            {"playbot", "Test start", "B"}, {"locktiles", "Lock T", ""}, {"lockitems", "Lock I", ""},
                            {"lockobj", "Lock O", ""},   {"locksemi", "Lock platforms", ""}, {"lockpixel", "Lock pixel art", ""},
                            {"lockwater", "Lock rivers", ""}, {"hidetiles", "Hide T", ""}, {"hideitems", "Hide I", ""},
                            {"hideobj", "Hide O", ""},   {"hidesemi", "Hide platforms", ""}, {"hidepixel", "Hide pixel art", ""}, {"hidewater", "Hide rivers", ""},
                              {"grid", "Grid", "G"},      {"stage0", "Main", "`"},
                            {"stage1", "Sub1", "1"},     {"stage2", "Sub2", "2"},    {"stage3", "Sub3", "3"},
                            {"stage4", "Sub4", "4"}};

const Command* findCommand(const std::string& id) {
    for (const Command& c : kHome) if (id == c.id) return &c;
    for (const Command& c : kGeneral) if (id == c.id) return &c;
    return nullptr;
}
const char* commandLabel(const std::string& id) {
    const Command* c = findCommand(id);
    return c ? lang::tr(c->label) : "";  // UI language (engine/ui/Lang.h)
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
const std::vector<std::string> kRestartBgm = {"Default", "Force restart", "Force continue"};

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
// Theme colours (game/editor/EditorLook.h): 0xRRGGBB tokens.
const EditorLook& L() { return edlook::cur(); }
void fillRect(SDL_Renderer* r, SDL_Rect rc, uint32_t rgb, uint8_t a = 255) { edlook::fill(r, {rc.x, rc.y, rc.w, rc.h}, rgb, a); }
void outline(SDL_Renderer* r, SDL_Rect rc, uint32_t rgb, uint8_t a = 255) { edlook::frame(r, {rc.x, rc.y, rc.w, rc.h}, rgb, a); }
void lineColor(SDL_Renderer* r, uint32_t rgb, uint8_t a = 255) { SDL_SetRenderDrawColor(r, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, a); }

// Defaults for new objects that need settings to work. Placed by eye where the original's defaults are untraced.
void defaultsFor(int type, json& o) {
    if (type == 6012) o["EnemyType"] = 1;  // Goomba
    if (type == 6035) o["GenerateType"] = 9;  // coin
    if (type == 6991) { o["Width"] = 10; o["Height"] = 16; o["Zoom"] = 150; }
    if (type == 6055) { o["Environment"] = 1; o["Width"] = 10; o["Height"] = 15; }
    if (type == 6058) { o["Index"] = 0; o["TargetIndex"] = 1; o["Width"] = 2; o["Height"] = 2; }
    if (type == 1001) { o["Length"] = 2; o["Direction"] = 1; o["Color"] = 0; o["PipeType"] = 0; }
    if (type == 1010) o["Length"] = 2;
    if (type == 6003 || type == 6010) { o["Length"] = 3; o["BridgeType"] = 0; }
    if (type == 6065) { o["Width"] = 3; o["Height"] = 3; o["SubType"] = 0; o["DamageState"] = 0; }  // Demo 2.1 Crate ctor [C]
    if (type == 1027 || type == 1021 || type == 1016 || type == 1026) { o["Width"] = 3; o["Height"] = 1; }
    // Islands: no Height, so the stem / body still runs down to the ground (Height > 0 now limits them, as in 2.1: Platforms.h).
    if (type == 1013 || type == 1019) o["Width"] = 3;
}

// Shown for keys a level/object doesn't have yet (MaxPage 16, MaxVerticalPage 1, Time 300, Gravity 0.33).
json fieldDefault(const std::string& key, int type = 0) {
    if (type == 6012 || type == 6035) {
        if (key == "GenerateType" || key == "EnemyType") return -1;
        if (key == "MaxCount") return 3;
        if (key == "Chance") return 100;
        if (key == "Interval") return 1;
    }
    if ((type == 6046 || type == 6050) && key == "Width") return 10;
    if ((type == 6046 || type == 6050) && key == "Height") return 16;
    if ((type == 6044 || type == 6063) && key == "Delay") return 16;  // LevelViewerBatch3 (Demo 2.1's 0x10)
    if (type == 6040 && key == "Scale") return 2;
    if (type == 6040 && key == "Opacity") return 100;
    if (key == "PixelArtDelay") return NonPlayerCharacter::kDefaultPixelArtDelay;
    if (key == "MVRThemeDecorations") return true;  // the theme's decorations show unless a level turns them off (ours)
    if (key == "MaxPage") return 16;
    if (key == "MaxVerticalPage") return 1;
    if (key == "Time") return 400;  // stageTimeLimit
    if (key == "LiquidLayerHeight") return 1;
    if (key == "Gravity") return 0.33;
    if (key == "Direction") return type == 3045 ? 0 : 1;  // a Skewer without the key is Direction 0 (Down) [C] Demo 2.1 data
    if (key == "BackgroundTheme") return -1;  // absent: the theme's own background set
    if (key == "PlayerCanJumpOver") return true;
    if (key == "ThrowType") return 12;  // Lakitu: Spinies
    if (key == "LeftToRight") return true;  // a sideways pipe's mouth is on its left (MapObjectPipe ctor [C])
    if (key == "BallAliveTime") return 10;
    if (key == "VoiceType" || key == "MaxFireCount") return -1;
    if (key == "NextPage") return -1;
    if (key == "MVRTrackSpeed") return rail::kDefaultSpeed;
    if (type == rail::kType && key == "DX") return 3;
    if (type == rail::kType && key == "Radius") return 3;
    if (key == "RespawnTime") return Lift::kDefaultRespawnSeconds;  // falling lifts' on-screen timer (ours, Lift.h)
    if (key == "InitialHP") return 3;  // LevelViewer: hp_.setup
    if (key == "CanGoBack" || key == "CanGoDown") return true;  // as the game reads them (LevelViewer::followCamera)
    return nullptr;
}

// Objects whose text F2 edits in place (live text edit), and the key it is stored under.
const char* textKeyFor(const json& o) {
    if (o.contains("Text") && o["Text"].is_string()) return "Text";
    if (o.contains("Message") && o["Message"].is_string()) return "Message";
    const int type = o.value("Type", 0);
    if (type == 6009) return "Text";
    if (type == 1022 || type == 6032 || type == 6052 || type == 6043) return "Message";
    return nullptr;
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// The Esc menu (Mode::Menu): its rows, the command each runs ("" = Resume), the key shown beside it and its icon.
// Beta 6 (Anthony: "editor, resume, start test, stage settings, level bot. All that stuff is old"): drawn in the kit at
// the editor's size in the modern layout (drawEscMenuKit), with Preferences; the Classic layout keeps the pixel look.
// `classic`: the Classic layout's own label (its old pixel menu), nullptr = not in that menu (Preferences is modern only).
struct EscRow { const char* id; const char* label; const char* key; kit::Icon icon; const char* classic; };
constexpr EscRow kEscRows[] = {
    {"", "Resume", "Esc", kit::Icon::Back, "Resume"},           {"test", "Play test", "F5", kit::Icon::Play, "Play test"},
    {"settings", "Stage properties", "", kit::Icon::Bounds, "Stage settings"}, {"replay", "Replay last test", "", kit::Icon::Reset, "Replay"},  // #85b: in the Level bot's place
    {"prefs", "Preferences", "", kit::Icon::Gear, nullptr},     {"save", "Save", "Ctrl+S", kit::Icon::Save, "Save"},
    {"saveas", "Save as...", "Ctrl+Shift+S", kit::Icon::SaveAs, "Save as"}, {"open", "Open...", "Ctrl+O", kit::Icon::Folder, "Open"},
    {"new", "New", "Ctrl+N", kit::Icon::FileNew, "New"},        {"exit", "Exit editor", "", kit::Icon::Exit, "Exit editor"},
};
constexpr int kEscRowH = 14, kEscGap = 2, kEscW = 156, kEscHead = 16;  // kit layout, UI units inside the 416x240 menu area
// The row the menu's item `i` stands for (the Classic menu skips the modern-only rows); nullptr past the end.
const EscRow* escRowAt(int i, bool classic) {
    for (const EscRow& row : kEscRows)
        if ((!classic || row.classic) && i-- == 0) return &row;
    return nullptr;
}
}  // namespace

// The ribbon button labels, shared with the theme menu (EditorTheme.cpp).
const char* editorCommandLabel(const std::string& id) { return commandLabel(id); }

Editor::Editor(SDL_Renderer* r, LevelViewer& viewer, const UiSkin& skin, std::string saveDir)
    : r_(r), viewer_(viewer), skin_(skin), saveDir_(std::move(saveDir)) {
    layoutEscMenu();
    {
        std::vector<std::string> faces;
        if (const char* win = std::getenv("WINDIR")) {
            const std::string dir = std::string(win) + "/Fonts/";
            faces.push_back(dir + "segoeui.ttf");
            faces.push_back(dir + "seguisb.ttf");
            faces.push_back(dir + "arial.ttf");
        }
        faces.push_back(vfs::baseDir() + "Resources/Font/ui.ttf");
        uiFont_ = TrueTypeFont::load(r_, faces, 44);
    }
    kit::loadFonts(r_);  // the D7 shell draws with the kit (engine/ui/Kit.h)
    kit::setPixelFont(&skin_);
    loadUiPrefs();
    viewer_.setPaletteSheetSource([this] { return paletteSheet(); });
}

Editor::~Editor() {
    updateResizeCursor(false);  // never leave a resize / hand cursor on the menus
    viewer_.setPaletteSheetSource({});
    drainPreviewLoads();  // theme pictures still being decoded (their surfaces)
    syncPreviewWait(false);  // never leave the "Loading previews" spinner open after the editor goes
    clearLibraryIcons();
    clearPictureThumbs();
    for (auto& [n, t] : charHeads_) if (t) SDL_DestroyTexture(t);
    for (auto& [n, t] : missingIcons_) if (t) SDL_DestroyTexture(t);
    pollPreviewSaves(true);  // theme PNGs still being written (their surfaces)
    endWarmUp();
    previewViewer_.reset();
    for (SDL_Texture* icon : toolIcons_) if (icon) SDL_DestroyTexture(icon);
    for (auto& [k, t] : previews_) if (t) SDL_DestroyTexture(t);
    freeCostumeThumbs();
    for (SDL_Texture* t : {previewTarget_, lastFrame_, fxFrame_, paletteClean_}) if (t) SDL_DestroyTexture(t);
}

// ---------------------------------------------------------------- lifecycle

void Editor::open() {
    botRestore();            // a bot run never survives into another editor session
    botRes_ = BotResult{};   // and a new / opened level has no verdict yet
    viewer_.setPlaying(false);
    viewer_.releaseInput();
    viewer_.setPlaceholderDrawer([this](const PlacedObject& o, int sx, int sy) {
        const PaletteEntry* e = paletteEntry(o.type);
        return e && drawIcon(e->icon, sx, sy);
    });
    screenLayout().setZoom(zoom_);
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    viewer_.setCamera(camX_, camY_);
    mode_ = Mode::Edit;
    applySavedUiSize();  // #83: the saved Small / Medium / Large is applied and laid out BEFORE the first draw, on every entry path
    setZoom(comfortZoom(), false);  // the zoom he last chose, on every way in (Edit level from pause, the hub, a new level)
    undo_.clear();
    redo_.clear();
    for (auto& s : stageUndo_) s.clear();
    for (auto& s : stageRedo_) s.clear();
    editStage_ = viewer_.stage();
    clearSelection();
    region_ = {};
    trail_.clear();
    replay_.clear();  // a new / opened level: no last test to replay
    replayPos_ = -1;
    dirty_ = false;
    leftDown_ = rightDown_ = false;
    drag_ = Drag::None;
    scrollX_ = scrollY_ = 0;
    viewer_.setHidden(hideTiles_, hideObjects_);
    toast("Editing: " + viewer_.worldTitle());
    offerRestore();
}

void Editor::toast(std::string text) {
    if (modern() && mode_ != Mode::Theme) {  // (play-tests draw them too: drawUi)
        const bool undoable = (text.rfind("Deleted", 0) == 0 || text.rfind("Erased", 0) == 0) && !undo_.empty();
        if (undoable) deleteUndoSize_ = undo_.size();  // the Undo button undoes this step only while it is the last
        toasts_.push(text, false, undoable ? "Undo" : "");
        return;
    }
    toast_ = std::move(text);
    toastTicks_ = 150;
}

// Zoom keeps the point in the middle of the canvas where it is. The world target grows (view / zoom) and is drawn
// down into the same screen rectangle (engine/platform/Screen.h); play-tests always run at 100%.
void Editor::setZoom(int pct, bool announce) {
    pct = std::clamp(pct, 25, 200);
    const ScreenLayout& s = screenLayout();
    const double cx = camX_ + s.worldW / 2.0, cy = camY_ + s.worldH / 2.0;
    zoom_ = pct;
    if (mode_ != Mode::Playtest) {
        applySavedUiSize();  // the saved editor size is in place BEFORE the zoom relayout (entry paths call setZoom first: #83)
        screenLayout().setZoom(pct);
    }
    camX_ = cx - s.worldW / 2.0;
    camY_ = cy - s.worldH / 2.0;
    viewer_.setCamera(camX_, camY_, false);  // re-centering on a zoom stays inside the level (panning may pad past the edges)
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    if (announce) {
        toast("Zoom " + std::to_string(pct) + "%");
        savedZoom_ = pct;
        saveUiPrefs();
    }
}

std::vector<int> Editor::zoomSteps() const {
    const int ws = std::max(1, screenLayout().worldScale);  // screen pixels per game pixel at 100%
    std::vector<int> out;
    for (int k = 2 * ws; k >= 1; --k) {
        const int pct = 100 * k / ws;  // k screen pixels per game pixel
        if (pct <= 200 && (out.empty() || out.back() != pct)) out.push_back(pct);
    }
    for (int pct : {75, 50, 25})  // below 1x: no whole-pixel step exists
        if (pct < out.back()) out.push_back(pct);
    return out;
}

// The zoom the editor opens at: the one last chosen (editor_ui.json "Zoom"), else the whole-pixel step that shows a game
// pixel as 2 screen pixels at 720p and 3 at 1080p (the window's base scale divided down, never above 1:1 of the base).
int Editor::comfortZoom() const {
    if (savedZoom_ >= 25 && savedZoom_ <= 200) return savedZoom_;
    const ScreenLayout& s = screenLayout();
    const int ws = std::max(1, s.worldScale);
    const int target = std::clamp((s.outH + 180) / 360, 1, ws);  // 720p 2, 1080p 3
    return 100 * target / ws;
}

void Editor::switchStyle(const std::string& style) {
    json& raw = viewer_.levelData();
    raw["GameTheme"] = style;
    viewer_.applySettings();
    const auto themes = viewer_.themeNames();  // the new style's themes: keep the level's theme when the style has it
    const std::string cur = raw.value("Theme", std::string());
    if (!themes.empty() && std::find(themes.begin(), themes.end(), cur) == themes.end()) raw["Theme"] = themes.front();
    settingsChanged("GameTheme");
}

void Editor::zoomStep(int dir) {
    const auto steps = zoomSteps();  // largest first
    size_t i = 0;
    if (dir > 0) {  // the smallest step above the zoom
        int pick = -1;
        for (size_t k = 0; k < steps.size(); ++k) if (steps[k] > zoom_) pick = static_cast<int>(k);
        if (pick < 0) return;
        i = static_cast<size_t>(pick);
    } else {  // the largest step below it
        while (i < steps.size() && steps[i] >= zoom_) ++i;
        if (i >= steps.size()) return;
    }
    int wx, wy;
    if (mode_ == Mode::Edit && worldAt(mouseX_, mouseY_, wx, wy)) zoomAround(steps[i], mouseX_, mouseY_);
    else setZoom(steps[i]);
}

// Zoom toward the mouse (ours, like image editors): the world point under (ux, uy) stays under it.
void Editor::zoomAround(int pct, int ux, int uy) {
    const ScreenLayout& s = screenLayout();
    const double px = (ux * s.uiScale - s.worldX), py = (uy * s.uiScale - s.worldY);  // real pixels into the view
    const double wx = camX_ + px / s.worldPx, wy = camY_ + py / s.worldPx;
    setZoom(pct);
    camX_ = wx - px / s.worldPx;  // s is the layout after the change (setZoom re-lays it out)
    camY_ = wy - py / s.worldPx;
    viewer_.setCamera(camX_, camY_, false);
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
}

std::vector<std::array<int, 2>> Editor::shapeCells() const {
    std::vector<std::array<int, 2>> out;
    if (shape_ == 2) {
        for (int y = std::min(shapeY0_, shapeY1_); y <= std::max(shapeY0_, shapeY1_); ++y)
            for (int x = std::min(shapeX0_, shapeX1_); x <= std::max(shapeX0_, shapeX1_); ++x) out.push_back({x, y});
        return out;
    }
    // Line: horizontal or vertical when the drag is mostly one way (the common case), else a Bresenham line.
    int x0 = shapeX0_, y0 = shapeY0_, x1 = shapeX1_, y1 = shapeY1_;
    if (std::abs(x1 - x0) >= 2 * std::abs(y1 - y0)) y1 = y0;
    else if (std::abs(y1 - y0) >= 2 * std::abs(x1 - x0)) x1 = x0;
    const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        out.push_back({x0, y0});
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
    return out;
}

void Editor::applyShape() {
    const auto cells = shapeCells();
    if (cells.empty()) return;
    pushUndo();  // the whole line / rectangle is one undo step
    for (const auto& [x, y] : cells) {
        if (shapeErase_) eraseAt(x * T + T / 2, y * T + T / 2);
        else applyDraw(x * T + T / 2, y * T + T / 2, false);
    }
    markDirty();
    if (modern() && !shapeErase_) placeSound(current_.type);  // one note for the whole shape
    toast(std::to_string(cells.size()) + (shapeErase_ ? " tiles erased" : " tiles drawn"));
}

// A Propeller Mushroom equips a walker. Other items retain the legacy
// "PowerUp" (large enemy) rule. Dropping on a block sets its contents.
void Editor::dropOnto(int wx, int wy) {
    const ObjectGroup g = groupOfType(current_.type);
    if (g == ObjectGroup::Item) {
        if (ObjRef ref = objectAt(wx, wy); ref.valid() && ref.group == "Enemy") {
            if (json* o = objectJson(ref)) {
                const int type = o->value("Type", 0);
                const bool rotor = current_.type == 2027;
                if (rotor && !Enemy::supportsPropeller(type)) {
                    toast("Try the Propeller Mushroom on a walking enemy");
                    return;
                }
                pushUndo();
                if (rotor) {
                    (*o)["MVRPropeller"] = true;
                    o->erase("Winged");
                    o->erase("IsEmptyShell");
                } else (*o)["PowerUp"] = true;
                viewer_.objectsChanged();
                markDirty();
                const PaletteEntry* p = editorEntry(type);
                toast(std::string(p ? p->name : "Enemy") + (rotor ? " now flies with a propeller" : " now carries a power-up"));
                return;
            }
        }
    }
    applyDraw(wx, wy, true);  // items on a block: its contents (applyDraw puts the item in that cell)
    markDirty();
}

void Editor::selectAll() {
    clearSelection();
    const Level& lv = viewer_.level();
    region_ = {0, 0, std::max(0, lv.widthTiles - 1), std::max(0, lv.heightTiles - 1)};
    tool_ = Tool::Select;
    toast(Prompt::pick("Selected the whole stage (Ctrl+C copies, Del clears)", "Selected the whole stage ({X} for its menu)"));
}

void Editor::armRecent(int slot) {
    if (slot < 0 || slot >= static_cast<int>(recent_.size())) { toast("Recent slot " + std::to_string(slot + 1) + " is empty"); return; }
    if (const PaletteEntry* p = editorEntry(recent_[static_cast<size_t>(slot)])) {
        armEntry(*p, false);
        toast(std::string("Draw: ") + p->name);
    }
}

void Editor::nextStage(int dir) {
    std::vector<int> stages{0};
    for (int s = 1; s < LevelViewer::kStageCount; ++s)
        if (viewer_.stageExists(s)) stages.push_back(s);
    const auto it = std::find(stages.begin(), stages.end(), viewer_.stage());
    const int at = it == stages.end() ? 0 : static_cast<int>(it - stages.begin());
    const int n = static_cast<int>(stages.size());
    switchStage(stages[static_cast<size_t>(((at + dir) % n + n) % n)]);
}

// ---------------------------------------------------------------- undo / files

void Editor::pushUndo() {
    botRes_ = BotResult{};  // an edit makes the bot's verdict stale
    undoNames_.resize(undo_.size(), "Edit");
    undo_.push_back(viewer_.snapshot());
    undoNames_.push_back(undoWhat_.empty() ? std::string("Edit") : undoWhat_);
    undoWhat_.clear();
    if (undo_.size() > 100) { undo_.erase(undo_.begin()); undoNames_.erase(undoNames_.begin()); }
    redo_.clear();
    redoNames_.clear();
    dirty_ = true;
}

void Editor::undo() {
    if (undo_.empty()) { toast("Nothing to undo"); return; }
    redo_.push_back(viewer_.snapshot());
    if (undo_.back().raw.value("GameTheme", std::string()) != viewer_.levelData().value("GameTheme", std::string()) ||
        undo_.back().raw.value("Theme", std::string()) != viewer_.levelData().value("Theme", std::string()))
        startSwitchFx();  // undoing a style change sweeps back the same way
    viewer_.restore(undo_.back());
    undo_.pop_back();
    undoNames_.resize(undo_.size() + 1, "Edit"); botRes_ = BotResult{}; trail_.clear();  // a bot verdict never describes undone settings
    redoNames_.resize(redo_.size() - 1, "Edit");
    redoNames_.push_back(undoNames_.back());
    undoNames_.pop_back();
    clearSelection();
    dirty_ = true;
    if (modern()) addFx(2, static_cast<int>(camX_), static_cast<int>(camY_), screenLayout().worldW, screenLayout().worldH);
}

void Editor::redo() {
    if (redo_.empty()) { toast("Nothing to redo"); return; }
    undo_.push_back(viewer_.snapshot());
    if (redo_.back().raw.value("GameTheme", std::string()) != viewer_.levelData().value("GameTheme", std::string()) ||
        redo_.back().raw.value("Theme", std::string()) != viewer_.levelData().value("Theme", std::string()))
        startSwitchFx();
    viewer_.restore(redo_.back());
    redo_.pop_back();
    redoNames_.resize(redo_.size() + 1, "Edit");
    undoNames_.resize(undo_.size() - 1, "Edit"); botRes_ = BotResult{}; trail_.clear();  // ...nor redone ones
    undoNames_.push_back(redoNames_.back());
    redoNames_.pop_back();
    clearSelection();
    dirty_ = true;
    if (modern()) addFx(2, static_cast<int>(camX_), static_cast<int>(camY_), screenLayout().worldW, screenLayout().worldH);
}

// Saves into the editor's own folder, never over the original game files. A level that already lives there is
// overwritten by Save; anything else (an original level, a new one) asks for a name first. `then` runs after a save.
void Editor::save(bool askName, std::function<void()> then) {
    const std::string file = viewer_.currentFile();
    const bool ours = !file.empty() && fs::path(file).parent_path() == fs::path(saveDir_);
    if (!askName && ours) {
        if (saveTo(fs::path(file).stem().string()) && then) then();
        return;
    }
    prompt("Save as (name)", viewer_.worldTitle(), [this, then](const std::string& typed) {
        if (typed.empty()) return;
        const std::string name = saveAsName(typed);
        if (name != typed) toast("A level called " + typed + " already exists: saving as " + name);
        // The name typed here is the level's name too (Anthony, ship 62: a Save As "Mario Adventure!" of NSMBUWorld kept
        // the title "NSMBUWorld", so MY LEVELS showed two NSMBUWorld cards and the new one looked missing).
        if (viewer_.levelData().value("Title", std::string()) != name) {
            viewer_.levelData()["Title"] = name;
            viewer_.applySettings();  // as a Title typed in Stage settings (the tab and the cards show it)
        }
        if (saveTo(name) && then) then();
    });
}

// Save to stage pack (Beta 7; the original editor's "ForStagePack"): saves the level, then asks for a pack name. An existing
// pack of that name in MyLevels gets a copy of the level as its last stage; a new name makes the pack. Reorder, remove and
// Upload are on the Stage Pack screen (Edit pack).
void Editor::saveToStagePack() {
    save(false, [this] {
        const std::string level = viewer_.currentFile();
        if (level.empty()) return;
        std::string last;
        for (const packmaker::MyPack& p : packmaker::list(saveDir_))
            if (p.serverId == 0) last = p.name;  // a default to type over: one of the player's own packs
        prompt("Stage pack name", last, [this, level](const std::string& typed) {
            if (typed.empty()) return;
            std::string dir, error;
            for (const packmaker::MyPack& p : packmaker::list(saveDir_))
                if (p.serverId == 0 && (p.name == typed || fs::path(p.dir).filename().string() == typed)) dir = p.dir;
            const bool made = dir.empty();
            if (made && !packmaker::create(saveDir_, typed, viewer_.levelData().value("Creator", std::string()), dir, error)) {
                toast(error);
                return;
            }
            if (!packmaker::addLevel(dir, level, error)) {
                toast(error);
                return;
            }
            const size_t n = packmaker::load(dir).stages.size();
            toast(std::string(made ? "New stage pack " : "Added to ") + "\"" + typed + "\": " + std::to_string(n) + (n == 1 ? " stage" : " stages"));
        });
    });
}

// Save as: a name taken by a level of any kind in MyLevels (an .mmr, or a legacy .sfmb_map / .map that the new .mmr would
// hide) that is NOT the open level gets a free "<name> (2)" instead (#122 review: an unrelated Foo.sfmb_map vanished behind
// a new Foo.mmr). The open level's own name (its .mmr, or the legacy file it was opened from) is kept: that is a save.
std::string Editor::saveAsName(const std::string& name) const {
    const std::string file = viewer_.currentFile();
    const bool ours = !file.empty() && fs::path(file).parent_path() == fs::path(saveDir_);
    auto same = [](const std::string& a, const std::string& b) {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
                   return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
               });
    };
    if (!levelfile::stemTaken(saveDir_, name) || (ours && same(fs::path(file).stem().string(), name))) return name;
    std::string s;
    for (int n = 2; levelfile::stemTaken(saveDir_, s = name + " (" + std::to_string(n) + ")"); ++n) {}
    return s;
}

bool Editor::saveTo(const std::string& name) {
    try {
        fs::create_directories(saveDir_);
        // Every save is an .mmr (#122). A legacy "<name>.sfmb_map" / ".map" in MyLevels is never written over: the .mmr goes
        // next to it and the lists show the .mmr from then on (levelfile::dropLegacyTwins).
        const fs::path out = fs::path(saveDir_) / (name + levelfile::kMmrExt);
        const bool keptLegacy = !fs::exists(out) && levelfile::stemTaken(saveDir_, name);
        const bool isNew = !levelfile::stemTaken(saveDir_, name);  // D3: "Stages made" counts a stage the first time it is saved
        // Who made it (Anthony: "Pixelcraftian being the creator [of] every level"): a level without a creator gets the
        // player's profile name; saving someone else's level (an official / downloaded file, not one of MyLevels) into
        // MyLevels makes it the player's copy: the player is its Creator and the original's title / creator / design go in
        // the hidden MvrCopiedFrom credit (docs/server_protocol.md, remixes).
        nlohmann::json& d = viewer_.levelData();
        const std::string file = viewer_.currentFile();
        const bool theirs = !file.empty() && fs::path(file).parent_path() != fs::path(saveDir_);
        // A level made by someone else that is already in MyLevels (a level code, an import) keeps its author as the
        // remix credit too: any other creator than the player (or the unnamed default) marks it a copy first.
        const std::string me = profile::current().name, was = d.value("Creator", std::string());
        const bool named = me != profile::kDefaultName;
        const bool otherAuthor = !was.empty() && was != me && was != profile::kDefaultName;
        if ((theirs || otherAuthor) && !design::isCopy(d)) design::markCopy(d, file.empty() ? viewer_.worldName() : file, d);
        if (named) d["Creator"] = me;  // the player (Anthony: "creator should always say your player name"); no "Player"
        else if (otherAuthor) d["Creator"] = "";  // an unnamed profile never passes someone else's level off as theirs
        leveltags::write(viewer_.mainStageData(), leveltags::withForced(viewer_.documentForSave()));  // PixelArtX, Custom life, Custom enemy: set from what the level holds
        viewer_.saveLevelAs(out.string());
        if (isNew) stats::bump(stats::StagesMade);
        viewer_.setCurrentFile(viewer_.addLevelFile(out.string()));
        dirty_ = false;
        saveNote(out.string(), keptLegacy);
        return true;
    } catch (const std::exception& ex) {
        toast(std::string("Save failed: ") + ex.what());
        return false;
    }
}

// The save note (#122): "Saved X.mmr", naming the old file when one was left as it was, then, for a level that uses
// Revival-only features, which ones, with an "Export classic" button on the toast (the File menu has it too).
void Editor::saveNote(const std::string& file, bool keptLegacy) {
    const fs::path p(file);
    std::string first = "Saved " + p.filename().string();
    if (keptLegacy) {
        std::error_code ec;
        for (const char* ext : {levelfile::kClassicExt, levelfile::kOldMapExt})
            if (fs::exists(p.parent_path() / (p.stem().string() + ext), ec)) {
                first += " (" + p.stem().string() + ext + " left as it was)";
                break;
            }
    }
    toast(first);
    lastSaveNote_.clear();
    std::vector<std::string> features;
    try {
        features = compat::revivalOnlyFeatures(loadLevel(file));
    } catch (const std::exception&) {}
    if (features.empty()) return;
    std::string list;
    for (size_t i = 0; i < features.size() && i < 3; ++i) list += (i ? ", " : "") + features[i];
    if (features.size() > 3) list += ", +" + std::to_string(features.size() - 3) + " more";
    lastSaveNote_ = "Revival only: " + list;
    if (modern() && mode_ != Mode::Theme) toasts_.push(lastSaveNote_, false, "Export classic");
    else toast(lastSaveNote_);
}

void Editor::newLevel() {
    int n = 1;
    while (levelfile::stemTaken(saveDir_, "New level " + std::to_string(n))) ++n;
    viewer_.newLevel("New level " + std::to_string(n));
    open();
}

// Import: pick any .map / .sfmb_map with the OS dialog, copy it into MyLevels (so its styles and Resources still
// resolve) and open it. Unsaved work is silently auto-saved first, like the timed auto-save does.
void Editor::importLevel() {
    if (!hasOpenFileDialog()) { toast("No file picker here: copy the level into the MyLevels folder."); return; }
    static constexpr char kFilter[] = "Multiverse levels (*.mmr;*.sfmb_map;*.map)\0*.mmr;*.sfmb_map;*.map\0All files (*.*)\0*.*\0";
    const std::string src = openFileDialog("Import a Multiverse level", std::string(kFilter, sizeof kFilter), fs::path(saveDir_).string());
    if (src.empty()) return;
    if (!LevelViewer::canOpen(src)) { toast(LevelViewer::openErrorText(src)); return; }  // the open level stays (b6-polish3)
    try {
        fs::create_directories(saveDir_);
        if (dirty_ && !viewer_.previewing()) {
            const fs::path autoDir = fs::path(saveDir_) / ".AutoSave";
            fs::create_directories(autoDir);
            viewer_.saveLevelAs(autoSavePath().string());
        }
        const fs::path from(src);
        // The file is copied as it is (a legacy one stays legacy until it is saved, then it becomes an .mmr beside it). Its
        // name must not be taken by a level of any kind (#122).
        fs::path dst = fs::path(saveDir_) / from.filename();
        for (int n = 2; levelfile::stemTaken(saveDir_, dst.stem().string()); ++n)
            dst = fs::path(saveDir_) / (from.stem().string() + " (" + std::to_string(n) + ")" + from.extension().string());
        std::error_code ec;
        fs::copy_file(from, dst, fs::copy_options::overwrite_existing, ec);
        if (ec) throw std::runtime_error(ec.message());
        viewer_.addLevelFile(dst.string());
        viewer_.openLevel(viewer_.levelCount() - 1);
        open();
        toast("Imported " + dst.filename().string());
    } catch (const std::exception& ex) {
        toast(std::string("Import failed: ") + ex.what());
    }
}

// Export: a copy of the open level as an .mmr (#122: Revival's format, everything kept) anywhere the player picks. The
// original's format is written only by Export for classic (2.1) below, which says what it had to strip.
void Editor::exportLevel() {
    // The dialog appends ".mmr" (never cuts a name like "World 1.5") and asks before replacing the final file.
    const std::string path = saveFileDialog("Export level", mmrFileFilter(),
                                            viewer_.worldName() + levelfile::kMmrExt, fs::path(saveDir_).string(),
                                            levelfile::kMmrExt);
    if (path.empty()) return;
    try {
        const fs::path p(withFileExt(path, levelfile::kMmrExt));
        viewer_.saveLevelAs(p.string());
        toast("Exported " + p.filename().string());
    } catch (const std::exception& ex) {
        toast(std::string("Export failed: ") + ex.what());
    }
}

// Export for classic (2.1) (#122): the original's .sfmb_map, Revival-only data stripped (compat::exportClassic); the toast
// says what was removed. It goes to "<MyLevels>/.classic/" by default (a file picker opening there on Windows): never next to
// the player's own levels, where "<name>.sfmb_map" may be their original 2.1 file (#122 review).
void Editor::exportClassic(bool oldMap) {
    const char* ext = oldMap ? levelfile::kOldMapExt : levelfile::kClassicExt;
    std::string path;
    const fs::path dir = fs::path(saveDir_) / ".classic";
    std::error_code ec;
    fs::create_directories(dir, ec);
#ifdef _WIN32
    path = saveFileDialog(oldMap ? "Export for older versions" : "Export for classic (2.1)", oldMap ? oldMapFileFilter() : classicFileFilter(),
                          viewer_.worldName() + ext, dir.string(), ext);
    if (path.empty()) return;
#else
    path = (dir / (viewer_.worldName() + ext)).string();
#endif
    if (oldMap) exportOldMapTo(path);
    else exportClassicTo(path);
}

// Export for older versions (.map) (GH-79): the format of the releases before 2.1 (compat::exportOldMap).
bool Editor::exportOldMapTo(const std::string& path, std::string* noteOut) {
    const fs::path p(withFileExt(path, levelfile::kOldMapExt));
    try {
        const Level lv = levelFromJson(viewer_.documentForSave(), viewer_.currentFile());
        const std::string note = compat::classicNote(compat::exportOldMap(lv, p.string()).report, "older versions");
        if (noteOut) *noteOut = note;
        toast("Exported " + p.filename().string() + " for older versions");
        toast(note);
        return true;
    } catch (const std::exception& ex) {
        toast(std::string("Export failed: ") + ex.what());
        return false;
    }
}

bool Editor::exportClassicTo(const std::string& path, std::string* noteOut) {
    const fs::path p(withFileExt(path, levelfile::kClassicExt));  // appended, never a cut name
    try {
        const Level lv = levelFromJson(viewer_.documentForSave(), viewer_.currentFile());
        const compat::ClassicExport e = compat::exportClassic(lv, p.string());
        const std::string note = compat::classicNote(e);
        if (noteOut) *noteOut = note;
        toast("Exported " + p.filename().string() + " for 2.1");
        toast(note);
        return true;
    } catch (const std::exception& ex) {
        toast(std::string("Export failed: ") + ex.what());
        return false;
    }
}

// Level code: the open level as one line of text for chats (MVR2-..., game/levels/LevelCode.h) on the clipboard.
void Editor::copyLevelCode() {
    // Codes stay the original's bJson inside (#122): the server's parser and older Revival builds read only that. The
    // level JSON is the same as in the .mmr, so nothing is stripped.
    const fs::path tmp = fs::temp_directory_path() / "mvr_levelcode_tmp.sfmb_map";
    std::string code, error;
    bool ok = false;
    try {
        viewer_.saveLevelAs(tmp.string());
        ok = levelFileToCode(tmp.string(), code, error);
    } catch (const std::exception& ex) {
        error = ex.what();
    }
    std::error_code ec;
    fs::remove(tmp, ec);
    if (!ok) { toast("Copy failed: " + error); return; }
    SDL_SetClipboardText(code.c_str());
    toast("Level code copied (" + std::to_string(code.size()) + " characters)");
}

// Upload the open level to the online server. The hook starts the upload on a worker thread and returns at once.
void Editor::uploadLevelCode() {
    if (!uploadHook_) { toast("Online upload is not available here"); return; }
    // A level always goes up under the player's profile name (a level online showed "Nintendo" from the file); an
    // unnamed profile ("Player") sends none.
    if (profile::current().name != profile::kDefaultName) viewer_.levelData()["Creator"] = profile::current().name;
    const fs::path tmp = fs::temp_directory_path() / "mvr_levelcode_up.sfmb_map";  // the wire format: bJson (#122, see above)
    std::string code, error;
    bool ok = false;
    try {
        viewer_.saveLevelAs(tmp.string());
        ok = levelFileToCode(tmp.string(), code, error);
    } catch (const std::exception& ex) {
        error = ex.what();
    }
    std::error_code ec;
    fs::remove(tmp, ec);
    if (!ok) { toast("Upload failed: " + error); return; }
    toast("Uploading...");
    // The key the LEVELS hub uses for the same file: its file name in MyLevels (an .mmr once saved, #122; the store finds a
    // record made under the old .sfmb_map name too, OnlineLevelStore::upload).
    const std::string file = viewer_.currentFile();
    const bool mine = !file.empty() && fs::path(file).parent_path() == fs::path(saveDir_);
    uploadHook_(mine ? fs::path(file).filename().string() : viewer_.worldName() + levelfile::kMmrExt, code);
}

// Enter a level code: read the clipboard, check it, save the level into MyLevels and open it. A bad code only toasts.
void Editor::enterLevelCode() {
    if (PadPrompts::active) {  // a pad can't fill the clipboard: type the code (the app's on-screen keyboard takes prompts)
        prompt("Level code (MVR2-...)", "", [this](const std::string& t) { useLevelCode(t); });
        return;
    }
    char* clip = SDL_GetClipboardText();
    const std::string text = clip ? clip : "";
    if (clip) SDL_free(clip);
    useLevelCode(text);
}

void Editor::useLevelCode(const std::string& text) {
    const DecodedLevelCode d = decodeLevelCode(text);
    if (!d.ok) { toast(d.error); return; }
    if (dirty_ && !viewer_.previewing()) {
        try {
            fs::create_directories(fs::path(saveDir_) / ".AutoSave");
            viewer_.saveLevelAs(autoSavePath().string());
        } catch (const std::exception&) {}
    }
    const FileResult r = saveDecodedLevel(d, saveDir_);
    if (!r.ok) { toast(r.error); return; }
    if (!LevelViewer::canOpen(r.path)) {  // the open level stays; the unreadable decoded file is not left in MyLevels
        toast(LevelViewer::openErrorText(r.path));
        std::error_code ec;
        fs::remove(r.path, ec);
        return;
    }
    try {
        viewer_.addLevelFile(r.path);
        viewer_.openLevel(viewer_.levelCount() - 1);
        open();
        toast("Opened " + fs::path(r.path).stem().string() + " (" + d.info.style + ", " + std::to_string(d.info.pagesW) + "x" +
              std::to_string(d.info.pagesH) + " pages)");
    } catch (const std::exception& ex) {
        toast(std::string("Could not open: ") + ex.what());
    }
}

// "In game" (the original saves, then starts Mario.exe -t "<path>"): save, then play it in the normal game flow.
void Editor::playInGame() {
    save(false, [this] {
        playIndex_ = viewer_.currentLevel();
        playInGame_ = true;
    });
}

void Editor::togglePlaytest(bool fromStart) {
    if (mode_ == Mode::Playtest) {
        if (viewer_.stage() != editStage_) viewer_.switchStage(editStage_);  // a pipe took the test to another stage
        viewer_.setStopAtGoal(false);
        viewer_.stopPlaytest();
        mode_ = Mode::Edit;
        screenLayout().setZoom(zoom_);
        viewer_.setCamera(camX_, camY_);
        botRestore();  // a bot run ends with the test (its character back, sound on)
        return;
    }
    leftDown_ = rightDown_ = false;
    drag_ = Drag::None;
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    float x = -1, y = -1;
    if (!fromStart) {  // "Start test": from the PlayBot position when one is set (Design.PlayBot)
        if (auto d = viewer_.levelData().find("Design"); d != viewer_.levelData().end() && d->is_object())
            if (auto p = d->find("PlayBot"); p != d->end() && p->is_object() && p->contains("X")) {
                x = p->value("X", -1.0f);
                y = p->value("Y", -1.0f);
            }
        // Else from the level's real START point (Anthony, 2026-11-30: not from the camera spot). "Test from here"
        // is playFromCursor (Ctrl+Enter, Home > From cursor).
    }
    screenLayout().setZoom(100);  // tests always play at normal size
    editStage_ = viewer_.stage();
    trail_.clear();
    trailStage_ = editStage_;
    replay_.clear();  // this test becomes the "last test run" Replay plays (#85b)
    replayPos_ = -1;
    ctx_.open = false;
    viewer_.setStopAtGoal(true);  // the clear sequence reports Event::Cleared: the test ends there
    viewer_.startPlaytest(x, y);
    mode_ = Mode::Playtest;
    fx_.start(SceneTransition::Kind::CircleOpen, 30);  // like a stage start (Title -> StageIntro uses the circle)
}

// A cell to stand in near the middle of the view: empty, empty above (room for big Mario), a tile below. Columns are
// tried outward from the centre, rows nearest the view's middle first. False when the view has no floor.
bool Editor::cameraSpawn(float& feetX, float& feetY) const {
    const Level& lv = viewer_.level();
    if (lv.widthTiles <= 0 || lv.heightTiles <= 2) return false;
    const ScreenLayout& s = screenLayout();  // still the editor's zoom here
    const int cx = static_cast<int>((camX_ + s.worldW / 2.0) / T), cy = static_cast<int>((camY_ + s.worldH / 2.0) / T);
    const int top = std::max(1, static_cast<int>(camY_ / T)), bottom = std::min(lv.heightTiles - 2, static_cast<int>((camY_ + s.worldH) / T));
    auto solid = [&](int x, int y) { return lv.tileAt(x, y) != 0; };
    const int span = std::max(4, static_cast<int>(s.worldW / T / 2));
    for (int d = 0; d <= span; ++d)
        for (int sign : {1, -1}) {
            if (d == 0 && sign < 0) continue;
            const int tx = cx + d * sign;
            if (tx < 0 || tx >= lv.widthTiles) continue;
            int best = -1;
            for (int ty = top; ty <= bottom; ++ty)
                if (!solid(tx, ty) && !solid(tx, ty - 1) && solid(tx, ty + 1) && (best < 0 || std::abs(ty - cy) < std::abs(best - cy)))
                    best = ty;
            if (best >= 0) {
                feetX = static_cast<float>(tx * T + T / 2);
                feetY = static_cast<float>((best + 1) * T);
                return true;
            }
        }
    return false;
}

void Editor::endPlaytest(int frames) {
    if (mode_ != Mode::Playtest || fx_.blocksInput()) return;
    fx_.start(SceneTransition::Kind::FadeOut, frames);
    afterFx_ = [this, frames] {
        if (mode_ == Mode::Playtest) togglePlaytest();
        fx_.start(SceneTransition::Kind::FadeIn, frames);
    };
}

void Editor::switchStage(int stage) {
    if (stage < 0 || stage >= LevelViewer::kStageCount) return;
    if (stage == viewer_.stage()) { toast(LevelViewer::stageName(stage)); return; }
    const bool existed = viewer_.stageExists(stage);
    selItemCell_ = -1;
    region_ = {};
    const size_t from = static_cast<size_t>(viewer_.stage());
    stageUndo_[from] = std::move(undo_);
    stageRedo_[from] = std::move(redo_);
    if (!viewer_.switchStage(stage)) {  // damaged: the open stage stays, with its undo steps
        undo_ = std::move(stageUndo_[from]);
        redo_ = std::move(stageRedo_[from]);
        clearSelection();
        drag_ = Drag::None;
        viewer_.setCamera(camX_, camY_);
        toast(viewer_.takeHopNotice());
        return;
    }
    undo_ = std::move(stageUndo_[static_cast<size_t>(stage)]);
    redo_ = std::move(stageRedo_[static_cast<size_t>(stage)]);
    editStage_ = stage;
    clearSelection();
    region_ = {};
    drag_ = Drag::None;
    camX_ = 0;
    camY_ = 1e9;  // the bottom, where stages are built from
    viewer_.setCamera(camX_, camY_);
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    if (!existed) dirty_ = true;
    toast(LevelViewer::stageName(stage) + (existed ? "" : " (new sub-stage)"));
}

void Editor::command(const std::string& id) {
    if (id == "new") askLeave([this] { newLevel(); });
    else if (id == "open") {
        std::vector<std::string> labels;
        for (size_t i = 0; i < viewer_.levelCount(); ++i) labels.push_back(std::to_string(i + 1) + ". " + viewer_.levelLabel(i));
        openList_.open(std::move(labels), static_cast<int>(viewer_.currentLevel()));
        {
            std::vector<std::string> paths;
            for (size_t i = 0; i < viewer_.levelCount(); ++i) paths.push_back(viewer_.levelPath(i));
            openList_.setSource(std::move(paths), thumbs_);
        }
        mode_ = Mode::Open;
    } else if (id == "save") save(false);
    else if (id == "saveas") save(true);
    else if (id == "savepack") saveToStagePack();
    else if (id == "import") importLevel();
    else if (id == "export") exportLevel();
    else if (id == "exportclassic") exportClassic();
    else if (id == "exportoldmap") exportClassic(true);
    else if (id == "copycode") copyLevelCode();
    else if (id == "uploadcode") uploadLevelCode();
    else if (id == "entercode") enterLevelCode();
    else if (id == "undo") undo();
    else if (id == "redo") redo();
    else if (id == "test") togglePlaytest(false);
    else if (id == "teststart") togglePlaytest(true);
    else if (id == "botcheck") botStart(false);
    else if (id == "botwatch") botStart(true);
    else if (id == "botsettings") openBotSettings();
    else if (id == "replay") toggleReplay();
    else if (id == "ingame") playInGame();
    else if (id == "settings") {
        // Stage properties (Home ribbon, Stage menu, Esc menu): always the Stage settings window. The modern layout only
        // focused the Properties panel, so with that panel already open on the stage (Anthony's layout: docked left) the
        // button did nothing visible (Beta 6: "That button doesn't work anymore"). The panel shows the stage again after.
        if (modern()) clearSelection();
        settingsFocus_ = 0;
        mode_ = Mode::Settings;
    }
    else if (id == "customblocks") openCustomBlocks();
    else if (id == "themesettings") openThemeSettings();
    else if (id == "manage") {
        if (viewer_.stage() != 0) switchStage(0);  // templates and pixel art belong to the main stage
        manageFocus_ = 0;
        mode_ = Mode::Manage;
    } else if (id == "prefs") toast("Preferences are in the new layout (Home > New UI)");  // the modern one: modernCommand
    else if (id == "objects") openObjectList();
    else if (id == "theme") openThemeMenu();
    else if (id == "zoomin") zoomStep(1);
    else if (id == "zoomout") zoomStep(-1);
    else if (id == "inputs") showInputs_ = !showInputs_;
    else if (id == "trail") showTrail_ = !showTrail_;
    else if (id == "boundary") showBoundary_ = !showBoundary_;
    else if (id == "exit") askLeave([this] { exit_ = true; });
    else if (id == "modern") setClassicLayout(false);
    else if (id == "select") tool_ = Tool::Select;
    else if (id == "erase") tool_ = Tool::Erase;
    else if (id == "fill") tool_ = Tool::Fill;
    else if (id == "playbot") tool_ = Tool::PlayBot;
    else if (id == "locktiles") lockTiles_ = !lockTiles_;
    else if (id == "lockitems") lockItems_ = !lockItems_;
    else if (id == "lockobj") lockObjects_ = !lockObjects_;
    else if (id == "locksemi") lockSemi_ = !lockSemi_;
    else if (id == "lockpixel") lockPixel_ = !lockPixel_;
    else if (id == "lockwater") lockWater_ = !lockWater_;
    else if (id == "hidetiles") hideTiles_ = !hideTiles_;
    else if (id == "hideitems") hideItems_ = !hideItems_;
    else if (id == "hideobj") hideObjects_ = !hideObjects_;
    else if (id == "hidesemi") hideKinds_ ^= LevelViewer::HidePlatforms;
    else if (id == "hidepixel") hideKinds_ ^= LevelViewer::HidePixelArt;
    else if (id == "hidewater") hideKinds_ ^= LevelViewer::HideRivers;
    else if (id == "grid") grid_ = !grid_;
    else if (id.rfind("stage", 0) == 0 && id.size() == 6) switchStage(id[5] - '0');
    viewer_.setHidden(hideTiles_, hideObjects_);
    viewer_.setHiddenKinds(hideKinds_);
}

// ---------------------------------------------------------------- canvas helpers

int Editor::canvasBottom() const {
    if (classic_) return uiH() - kStatusH;
    const UiRect c = canvasRect();
    return c.y + c.h;
}

UiRect Editor::propertyRect() const {
    if (modern()) {  // the shell's Properties panel (rows start 16 below its title line); none when it is hidden
        if (!dock_ || !dock_->visible(dock::Panel::Properties)) return {0, 0, 0, 0};
        return panelContent(dock_->groupOf(dock::Panel::Properties));
    }
    return {uiW() - 152, canvasTop() + 2, 150, canvasBottom() - canvasTop() - 4};
}
int Editor::canvasRight() const {
    if (classic_) return uiW();
    const UiRect c = canvasRect();
    return c.x + c.w;
}
UiRect Editor::settingsRect() const { return {58, 12, W - 116, H - 24}; }

bool Editor::worldAt(int sx, int sy, int& wx, int& wy) const {
    if (sx < canvasLeft() || sx >= canvasRight() || sy < canvasTop() || sy >= canvasBottom()) return false;
    if (modern() && shellCovers(sx, sy)) return false;  // the hotbar, tool rail, floating panels, popover...
    if (!modern() && selected_.valid() && propertyRect().contains(sx, sy)) return false;
    int px, py;  // the mouse is in UI units; the canvas is the world view under the UI (any zoom)
    if (!screenLayout().uiToWorld(sx, sy, px, py)) return false;
    wx = px + static_cast<int>(std::floor(camX_));
    wy = py + static_cast<int>(std::floor(camY_));
    const Level& lv = viewer_.level();
    return wx >= 0 && wy >= 0 && wx < lv.widthTiles * T && wy < lv.heightTiles * T;
}

// What a tile region holds: non-empty tiles (+ items) and the objects whose anchor cell is inside (as copySelection).
void Editor::regionContents(int& tiles, std::vector<ObjRef>& objects) const {
    tiles = 0;
    objects.clear();
    if (!region_.valid()) return;
    const Level& lv = viewer_.level();
    for (int ty = region_.y0; ty <= region_.y1; ++ty)
        for (int tx = region_.x0; tx <= region_.x1; ++tx)
            tiles += (!lockTiles_ && lv.tileAt(tx, ty) != 0) || (!lockItems_ && viewer_.itemAt(tx, ty) != 0);
    const json& raw = const_cast<LevelViewer&>(viewer_).levelData();
    for (const char* group : kObjectGroups) {
        if (lockObjects_) break;
        auto it = raw.find(group);
        if (it == raw.end() || !it->is_array()) continue;
        for (int i = 0; i < static_cast<int>(it->size()); ++i) {
            const json& o = (*it)[static_cast<size_t>(i)];
            if (!o.is_object() || lockedType(o.value("Type", 0))) continue;
            const int ox = usesTiles(group) ? o.value("X", 0) : static_cast<int>(o.value("X", 0.0)) / T;
            const int oy = usesTiles(group) ? o.value("Y", 0) : static_cast<int>(o.value("Y", 0.0) - 1) / T;
            if (ox >= region_.x0 && ox <= region_.x1 && oy >= region_.y0 && oy <= region_.y1) objects.push_back({group, i});
        }
    }
}

int Editor::contentOutside(int widthTiles, int heightTiles) const {
    const Level& lv = viewer_.level();
    const int top = lv.heightTiles - heightTiles;  // rows that go at the top
    int n = 0;
    for (int y = 0; y < lv.heightTiles; ++y)
        for (int x = 0; x < lv.widthTiles; ++x)
            if ((x >= widthTiles || y < top) && (lv.tileAt(x, y) != 0 || viewer_.itemAt(x, y) != 0)) ++n;
    const json& raw = const_cast<LevelViewer&>(viewer_).levelData();
    for (const char* group : kObjectGroups) {
        auto it = raw.find(group);
        if (it == raw.end() || !it->is_array()) continue;
        for (const json& o : *it) {
            const int ox = usesTiles(group) ? o.value("X", 0) : static_cast<int>(o.value("X", 0.0)) / T;
            const int oy = usesTiles(group) ? o.value("Y", 0) : static_cast<int>(o.value("Y", 0.0) - 1) / T;
            if (ox >= widthTiles || oy < top) ++n;
        }
    }
    return n;
}

bool Editor::locked(ObjectGroup g) const {
    if (g == ObjectGroup::Tile) return lockTiles_;
    if (g == ObjectGroup::Item) return lockItems_;
    return lockObjects_;
}

bool Editor::lockedType(int type) const {
    if (locked(groupOfType(type))) return true;
    switch (type) {
        case 1013: case 1019: case 1021: return lockSemi_;   // Island, Mushroom Island, Semi Solid
        case 6040: case 6044: case 6063: return lockPixel_;  // Pixel Art, Animated Pixel Art, Pixel Art Wall
        case 1014: return lockWater_;                        // River
        default: return false;
    }
}

// Topmost object under a world point: map objects by their tile, the rest by the 16x16 box above their feet.
Editor::ObjRef Editor::objectAt(int wx, int wy) const {
    if (lockObjects_ || hideObjects_) return {};
    const json& raw = const_cast<LevelViewer&>(viewer_).levelData();
    ObjRef track;  // a track gives way to what rides on it, not to the platforms behind it
    for (const char* group : kObjectGroups) {
        if (track.valid() && usesTiles(group)) return track;
        auto it = raw.find(group);
        if (it == raw.end() || !it->is_array()) continue;
        for (int i = static_cast<int>(it->size()) - 1; i >= 0; --i) {
            const json& o = (*it)[i];
            if (isTrack(o)) {  // on its line, not in its box
                if (!track.valid() && !lockedType(rail::kType) && onTrack(o, wx, wy)) track = {group, i};
                continue;
            }
            if (!o.is_object() || lockedType(o.value("Type", 0)) || (LevelViewer::hideKindOf(o.value("Type", 0)) & hideKinds_)) continue;
            // The whole box the object covers (sized map objects: every tile of their Width x Height, pipes their
            // length, lifts their Length), not only its anchor tile (Anthony: "kind of weird").
            const Box b = const_cast<Editor*>(this)->extentOf({group, i}).box;
            if (wx >= b.x && wx < b.x + std::max(1, b.w) && wy >= b.y && wy < b.y + std::max(1, b.h)) return {group, i};
        }
    }
    return track;
}

json* Editor::objectJson(const ObjRef& ref) {
    if (!ref.valid()) return nullptr;
    json& raw = viewer_.levelData();
    auto it = raw.find(ref.group);
    if (it == raw.end() || !it->is_array() || ref.index >= static_cast<int>(it->size())) return nullptr;
    return &(*it)[ref.index];
}

namespace {
// Pipes (1001 / 1009): the anchor X / Y is the mouth tile (LevelViewer.cpp). Upright (1) and left-facing (2) pipes grow
// down / right from it; upside-down (4) and right-facing (3 / 5) 1001 pipes grow up / left. 1009 runs right, or left with LeftToRight false.
bool isPipeObject(const json& o) { const int t = o.value("Type", 0); return t == 1001 || t == 1009; }
int pipeDirection(const json& o) {
    int dir = o.value("Direction", 0);
    if (dir == 0) dir = o.value("UpToDown", true) ? 1 : 4;
    return dir;
}
bool pipeHorizontal(const json& o) { const int d = pipeDirection(o); return o.value("Type", 0) == 1009 || d == 2 || d == 3 || d == 5; }
int pipeGrowSign(const json& o) {  // +1: the body runs right / down from X / Y; -1: left / up (X / Y is its far end)
    const int d = pipeDirection(o);
    if (o.value("Type", 0) == 1009) return pipeplant::runsLeft(o) ? -1 : 1;
    return d == 3 || d == 4 || d == 5 ? -1 : 1;
}
}

// The box an object covers and whether it has a resize handle. Map objects: pipes (Length along their Direction,
// 2 tiles thick), platforms with Width / Height (from their tile, right and down). Lifts (6003 / 6010): Length tiles
// from the left of their foot box. Placed by eye: the original draws these with its own Design.sprite corners.
Editor::Extent Editor::extentOf(const ObjRef& ref) {
    Extent e;
    const json* o = objectJson(ref);
    if (!o) return e;
    const int type = o->value("Type", 0);
    if (usesTiles(ref.group)) {
        const int x = o->value("X", 0), y = o->value("Y", 0);
        e.box = {x * T, y * T, T, T};
        if (type == 1001 || type == 1009) {
            const int len = std::max(1, o->value("Length", 0) > 0 ? o->value("Length", 0) : 2);
            const int back = pipeGrowSign(*o) < 0 ? len - 1 : 0;  // tiles the body runs back from the mouth
            if (pipeHorizontal(*o)) { e.box = {(x - back) * T, y * T, len * T, 2 * T}; e.horizontal = true; }
            else { e.box = {x * T, (y - back) * T, 2 * T, len * T}; e.vertical = true; }
            e.resizable = true;
        } else if (o->contains("Width") || o->contains("Height")) {
            const int w = std::max(1, o->value("Width", 1)), h = std::max(1, o->value("Height", 1));
            e.box = {x * T, y * T, w * T, h * T};
            e.horizontal = o->contains("Width");
            e.vertical = o->contains("Height");
            e.resizable = true;
        }
    } else {
        const int x = static_cast<int>(ref.group == "Enemy" ? pipeplant::centredX(viewer_.levelData(), *o) : o->value("X", 0.0)),
                  y = static_cast<int>(o->value("Y", 0.0));
        e.box = {x - T / 2, y - T, T, T};
        if (type == rail::kType) {
            e.box = trackBox(*o);
            e.resizable = true;
            return e;
        }
        if (type == 6003 || type == 6010) {
            // The lift's own rect, as the game draws and collides it (Lift.h): centred on X, Length pieces of 16 px (8 when
            // IsShortSize), the deck's bottom row at Y, 9 px tall (8 for the Sky Lift).
            const int len = std::max(1, o->value("Length", 3));
            const int piece = type == 6003 && o->value("IsShortSize", false) ? T / 2 : T;
            const int h = type == 6010 ? 8 : 9;
            e.box = {x - len * piece / 2, y - h + 1, len * piece, h};
            liftOntoTrack(*o, e.box);
            e.horizontal = true;
            e.resizable = true;
        }
        if (type == 6065) {  // Crate (Demo 2.1 [C]): Width x Height tiles, default 3 x 3, centred on X, bottom at Y
            const int w = std::max(1, o->value("Width", 3)), h = std::max(1, o->value("Height", 3));
            e.box = {x - w * T / 2, y - h * T, w * T, h * T};
        }
        if (type == 6041 && o->value("SubType", 0) == 1) e.box = {x - T, y - 2 * T, 2 * T, 2 * T};  // Big & Static
    }
    return e;
}

namespace {
constexpr int kL = 1, kR = 2, kT = 4, kB = 8;  // resize edges
constexpr int kPath = 16;                      // a moving platform's path end (MoveDistance)
constexpr int kLiftMoveDistance = 104;          // Lift MoveDistance default (Lift.h, Bridge::vf2: confirmed)
// A Lift's travel direction from its BridgeType, the way the game moves it (Lift.h step(): 3 goes down, 4 right,
// 5 up, 6 left, MoveDistance and back: confirmed from the decomp). Others (11-14, the Sky Lift) don't use
// MoveDistance: {0, 0}.
std::array<int, 2> pathDir(const json& o) {
    if (o.value("Type", 0) != 6003) return {0, 0};
    switch (o.value("BridgeType", 0)) {
        case 3: return {0, 1};
        case 4: return {1, 0};
        case 5: return {0, -1};
        case 6: return {-1, 0};
        default: return {0, 0};
    }
}
}

bool Editor::onBodyBorder(const ObjRef& ref, int wx, int wy) {
    const Extent e = extentOf(ref);
    if (!e.resizable) return false;
    if (const json* o = objectJson(ref); o && isTrack(*o))  // the line grabs, unless the brush is something that goes on it
        return groupOfType(current_.type) == ObjectGroup::Tile || groupOfType(current_.type) == ObjectGroup::Item;
    const Box b = e.box;
    // ~3 screen pixels, but never more than a quarter of the body (zoomed out, a 9 px lift would be all border)
    const int tol = std::max(1, std::min(static_cast<int>(3 / screenLayout().worldPx), std::min(b.w, b.h) / 4));
    return wx - b.x < tol || b.x + b.w - 1 - wx < tol || wy - b.y < tol || b.y + b.h - 1 - wy < tol;
}

bool Editor::pathEnd(const ObjRef& ref, int& ex, int& ey) {
    const json* o = objectJson(ref);
    if (!o) return false;
    const auto d = pathDir(*o);
    if (!d[0] && !d[1]) return false;
    const Box b = extentOf(ref).box;
    const int dist = o->value("MoveDistance", kLiftMoveDistance);
    ex = b.x + b.w / 2 + d[0] * dist;
    ey = b.y + b.h / 2 + d[1] * dist;
    return true;
}

// The resize handles of a resizable object: right / bottom (and that corner) for every one; left / top (and the other
// corners) for Width x Height map objects, whose top-left tile moves with them. Pipes and lifts: their length end.
std::vector<std::pair<int, std::array<int, 2>>> Editor::handlePoints(const ObjRef& ref) {
    std::vector<std::pair<int, std::array<int, 2>>> out;
    const Extent e = extentOf(ref);
    if (!e.resizable) return out;
    const json* o = objectJson(ref);
    if (o && isTrack(*o)) return trackHandles(*o);
    const bool box = o && usesTiles(ref.group) && (o->contains("Width") || o->contains("Height"));
    const bool pipe = o && usesTiles(ref.group) && isPipeObject(*o);  // pipes: the far end too, but no corners
    const int l = e.box.x, r = e.box.x + e.box.w - 1, t = e.box.y, b = e.box.y + e.box.h - 1;
    const int mx = e.box.x + e.box.w / 2, my = e.box.y + e.box.h / 2;
    if (o) {  // the end of a moving lift's path; first, so it wins a tie with the length handle
        const auto d = pathDir(*o);
        if (d[0] || d[1]) {
            const int half = d[0] ? e.box.w / 2 : e.box.h / 2;
            const int dist = std::max(o->value("MoveDistance", kLiftMoveDistance), half + T / 2);
            out.push_back({kPath, {mx + d[0] * dist, my + d[1] * dist}});
        }
    }
    if (e.horizontal) out.push_back({kR, {r, my}});
    if (e.vertical) out.push_back({kB, {mx, b}});
    if (e.horizontal && e.vertical) out.push_back({kR | kB, {r, b}});
    if (box || pipe) {
        if (e.horizontal) out.push_back({kL, {l, my}});
        if (e.vertical) out.push_back({kT, {mx, t}});
    }
    if (box) {
        if (e.horizontal && e.vertical) {
            out.push_back({kL | kT, {l, t}});
            out.push_back({kL | kB, {l, b}});
            out.push_back({kR | kT, {r, t}});
        }
    }
    return out;
}

int Editor::handleEdges(const ObjRef& ref, int wx, int wy) {
    const int tol = std::max(4, static_cast<int>(5 / screenLayout().worldPx));  // ~5 screen pixels at any zoom
    int best = 0, bestD = 1 << 30;
    for (const auto& [edges, p] : handlePoints(ref)) {
        const int d = std::abs(wx - p[0]) + std::abs(wy - p[1]);
        if (std::abs(wx - p[0]) <= tol && std::abs(wy - p[1]) <= tol && (d < bestD || (d == bestD && edges == kPath))) {
            best = edges;
            bestD = d;
        }
    }
    return best;
}

bool Editor::handleAt(const ObjRef& ref, int wx, int wy) {
    // With a track tile in hand, a press on a track's end draws on from there; a Lift or Grinder goes onto it.
    if (const json* o = objectJson(ref); o && isTrack(*o) && tool_ == Tool::Draw &&
                                         (rail::isTrackTile(current_.type) || current_.type == 6003 || current_.type == 3048 || current_.type == 3027))
        return false;
    const int e = handleEdges(ref, wx, wy);
    if (e) resizeEdge_ = e;
    return e != 0;
}

bool Editor::resizeTo(int wx, int wy) {
    json* o = objectJson(selected_);
    if (!o) return false;
    if (isTrack(*o)) return resizeTrack(*o, resizeEdge_, wx, wy);
    const Extent e = extentOf(selected_);
    const int type = o->value("Type", 0);
    const bool lengthKey = type == 1001 || type == 1009 || type == 6003 || type == 6010;
    const int edges = resizeEdge_ ? resizeEdge_ : (kR | kB);
    bool changed = false;
    auto setKey = [&](const char* key, int v) { if (o->value(key, 0) != v) { (*o)[key] = v; changed = true; } };
    if (edges == kPath) {  // the path handle: MoveDistance along the platform's direction (half-tile steps)
        const auto d = pathDir(*o);
        const int mx = e.box.x + e.box.w / 2, my = e.box.y + e.box.h / 2;
        const int along = d[0] ? (wx - mx) * d[0] : (wy - my) * d[1];
        setKey("MoveDistance", std::clamp((along + T / 4) / (T / 2) * (T / 2), 0, 999));
        if (changed) viewer_.objectsChanged();
        return changed;
    }
    if (usesTiles(selected_.group) && isPipeObject(*o)) {  // pipes: either end drags, the other stays; X / Y is the mouth
        const bool horiz = e.horizontal;
        const int lo = horiz ? e.box.x / T : e.box.y / T, hi = lo + std::max(1, (horiz ? e.box.w : e.box.h) / T) - 1;
        const int w = horiz ? wx / T : wy / T;
        const char* posKey = horiz ? "X" : "Y";
        const bool grow = pipeGrowSign(*o) > 0;
        if (edges & (horiz ? kL : kT)) {  // left / top end
            // Imported pipes can extend entirely above or left of the map.
            const int n = std::clamp(w, std::min(hi, std::max(0, hi - 63)), hi);
            if (grow) setKey(posKey, n);
            setKey("Length", hi - n + 1);
        } else if (edges & (horiz ? kR : kB)) {  // right / bottom end
            const int n = std::clamp(w, lo, lo + 63);
            if (!grow) setKey(posKey, n);
            setKey("Length", n - lo + 1);
        }
        if (changed) viewer_.objectsChanged();
        return changed;
    }
    if ((type == 6003 || type == 6010) && e.horizontal && (edges & (kR | kL))) {  // centred on X: Length grows both ways
        const int piece = type == 6003 && o->value("IsShortSize", false) ? T / 2 : T;
        const double half = std::fabs(wx - o->value("X", 0.0));
        setKey("Length", std::clamp(static_cast<int>(std::lround(2.0 * half / piece)), 1, 32));
    } else if (e.horizontal && (edges & kR)) setKey(lengthKey ? "Length" : "Width", std::clamp((wx - e.box.x) / T + 1, 1, 64));
    if (e.vertical && (edges & kB)) setKey(lengthKey ? "Length" : "Height", std::clamp((wy - e.box.y) / T + 1, 1, 64));
    if (usesTiles(selected_.group) && !lengthKey) {  // left / top: the corner tile moves, the far edge stays
        const int right = e.box.x / T + std::max(1, e.box.w / T) - 1, bottom = e.box.y / T + std::max(1, e.box.h / T) - 1;
        if (e.horizontal && (edges & kL)) {
            const int nx = std::clamp(wx / T, right - 63, right);
            setKey("X", nx);
            setKey("Width", right - nx + 1);
        }
        if (e.vertical && (edges & kT)) {
            const int ny = std::clamp(wy / T, bottom - 63, bottom);
            setKey("Y", ny);
            setKey("Height", bottom - ny + 1);
        }
    }
    if (changed) viewer_.objectsChanged();
    return changed;
}

bool Editor::onTestFlag(int wx, int wy) const {
    const json& raw = const_cast<LevelViewer&>(viewer_).levelData();
    auto d = raw.find("Design");
    if (d == raw.end() || !d->is_object()) return false;
    auto p = d->find("PlayBot");
    if (p == d->end() || !p->is_object() || !p->contains("X")) return false;
    const int x = static_cast<int>(p->value("X", 0.0)), y = static_cast<int>(p->value("Y", 0.0));
    // Only the flag's own pixels (a bigger box stole clicks on the tiles next to it): pole + pennant, and the label.
    const int half = (skin_.font().textWidth("TEST") + 4) / 2;
    const bool pole = wx >= x - 2 && wx < x + 9 && wy >= y - 28 && wy < y;
    const bool label = wx >= x - half && wx < x + half && wy >= y - 40 && wy < y - 30;
    return pole || label;
}

// Mario Maker rule (Anthony agreed): a palette type with no picture in this style's DesignPalette is hidden. Tiles
// draw from the level's own tile sheet and always count as having art.
bool Editor::iconMissing(const PaletteEntry& e) const {
    if (e.type == 6055 || e.type == 6058) return false;  // our own marks
    if (e.type == 6991 || e.type == 3991 || e.type == 2991) return false;
    if (e.type == 6046) return false;  // the editor draws the flake itself
    if (rail::isTrackTile(e.type)) return false;  // and the tracks
    if (groupOfType(e.type) == ObjectGroup::Tile)  // a tile the style's sheet leaves blank (e.g. NSMBU's P Block); ground
        return e.type != 121 && e.type > 0 && e.type < 256 && !viewer_.tileHasArt(e.type);  // (auto-shaped) and ours (256+) always show
    if (e.type == 1027) return !const_cast<Editor*>(this)->viewer_.solidArtAvailable();  // Solid: its icon is blank everywhere; shown when the style can draw it (own cells, Wall or Semi body)
    if (e.icon < 0) return true;
    const_cast<Editor*>(this)->paletteSheet();  // (re)scans the sheet when the style / theme changed
    return static_cast<size_t>(e.icon) < paletteSlotEmpty_.size() && paletteSlotEmpty_[static_cast<size_t>(e.icon)];
}

// Gentle slopes (ours) are one piece of two tiles (770 + 771 "/", 772 + 773 "\\"). Overwriting or erasing one half
// takes the other half with it, so a ramp is never left with a stray half.
static void clearSlopePartner(LevelViewer& v, int tx, int ty) {
    const uint16_t id = v.level().tileAt(tx, ty);
    if (id < 770 || id > 773) return;
    const bool left = id == 770 || id == 772;
    const int px = left ? tx + 1 : tx - 1;
    const uint16_t want = static_cast<uint16_t>(left ? id + 1 : id - 1);
    if (v.level().tileAt(px, ty) == want) v.editTile(px, ty, 0);
}

bool Editor::applyDraw(int wx, int wy, bool startOfStroke) {
    const int tx = wx / T, ty = wy / T;
    const ObjectGroup g = groupOfType(current_.type);
    if (lockedType(current_.type)) return false;
    if (current_.type == 3068 && !*current_.tpl) {  // the generic "Custom Enemy" tile makes one, it never places (a Goomba)
        syncCustomPalette();
        return false;
    }
    std::string tpl = current_.tpl;
    if (tpl.rfind("lib:", 0) == 0) {  // copy the saved enemy into this level first
        const nlohmann::json* entry = libraryEntry(tpl.substr(4));
        if (!entry) return false;
        tpl = enemytpl::importLibraryEntry(viewer_.levelData(), *entry);
        if (tpl.empty()) return false;
    }
    if (!placeable(current_.type)) {  // armed by Pick or the classic ribbon: not in the game yet
        if (startOfStroke) toast(std::string(current_.name) + ": not in the game yet (File > Preferences > Show unfinished objects)");
        return false;
    }
    if (g == ObjectGroup::Tile) {
        if (viewer_.level().tileAt(tx, ty) == current_.type) return false;
        if (startOfStroke) { undoWhat_ = std::string("Paint ") + current_.name; pushUndo(); }
        clearSlopePartner(viewer_, tx, ty);
        if (current_.type == 770 || current_.type == 772) {  // gentle slope: both halves in one go, the right half one tile on
            clearSlopePartner(viewer_, tx + 1, ty);
            viewer_.editTiles({{tx, ty, current_.type}, {tx + 1, ty, current_.type + 1}});
            return true;
        }
        viewer_.editTile(tx, ty, static_cast<uint16_t>(current_.type));
        if (modern()) {
            addFx(0, tx * T, ty * T);
            if (startOfStroke) placeSound(current_.type);  // one note per stroke (Anthony: a note per tile was annoying)
        }
        return true;
    }
    if (rail::isTrackTile(current_.type)) return drawTrack(wx, wy, startOfStroke);
    // Items paint along a drag, one per tile (Anthony, Beta 6): a tile that already holds any item (or an enemy inside a block)
    // is skipped, so holding still or crossing a tile twice never stacks and a drag never wipes existing block contents.
    // Objects and enemies stay one per click, like the original.
    if (!startOfStroke && g != ObjectGroup::Item) return false;
    if (!startOfStroke && viewer_.itemAt(tx, ty) != 0) return false;
    if (startOfStroke) {
        undoWhat_ = std::string("Place ") + current_.name;
        pushUndo();
    }
    if (modern()) {
        addFx(0, tx * T, ty * T);
        if (startOfStroke) placeSound(current_.type);
    }
    if (g == ObjectGroup::Item) {
        // ours: "MVRCostume", only while the armed entry is still the one the costume picker set (its name is the costume's)
        const bool armedOurs = current_.type == costume::kMysteryType && armedCostume_ >= 0 &&
                               std::string(current_.name ? current_.name : "") == costume::name(armedCostume_);
        viewer_.setItemAt(tx, ty, current_.type, armedOurs ? armedCostume_ : -1);
        return true;
    }
    // An enemy dropped on a ? / Brick / Hidden block goes inside it, the same gesture as an item (stored in the add-on
    // "MVREnemyBlock" list; it pops out of the block's top when the block is hit). Anywhere else it is placed as before.
    if (g == ObjectGroup::Enemy && !lockItems_ && !*current_.tpl && LevelViewer::enemyCanHide(current_.type) &&
        LevelViewer::containerTile(viewer_.level().tileAt(tx, ty))) {
        viewer_.setItemAt(tx, ty, current_.type);
        toast(std::string(current_.name) + " is inside the block (pops out when hit)");
        return true;
    }
    const std::string group = groupName(g);
    const int placeType = current_.type == kFallingLiftType ? 6003 : current_.type;  // #106: the Falling Lift tile is a Lift...
    double placeY = wy;
    if (g == ObjectGroup::Enemy && placeType == 3036) {
        // The bottom of the hiding tile is Rocky Wrench's saved anchor.
        // A click on the floor or immediately above it targets the same hole.
        if (viewer_.level().tileAt(tx, ty) == 0 && ty + 1 < viewer_.level().heightTiles &&
            tileCollision(viewer_.level().tileAt(tx, ty + 1)) == TileCollision::Solid)
            placeY += T;
    } else if (g == ObjectGroup::Enemy) {  // dropped into solid ground: stands on top of it instead of being buried
        int up = ty;
        while (up >= 0 && tileCollision(viewer_.level().tileAt(tx, up)) == TileCollision::Solid) --up;
        if (up >= 0) placeY -= (ty - up) * T;
    }
    viewer_.addObject(group, placeType, wx, placeY);
    json& list = viewer_.levelData()[group];
    if (double px, py; isPipePlant(placeType) && pipeplant::spotFor(viewer_.levelData(), tx, ty, px, py)) {  // on the pipe's middle
        list.back()["X"] = px;
        list.back()["Y"] = py;
    }
    defaultsFor(placeType, list.back());
    if (!tpl.empty()) list.back()["TemplateID"] = tpl;
    if (current_.type == kFallingLiftType) list.back()["BridgeType"] = 10;  // ...whose BridgeType is Fall (after once: the blue deck)
    // Platform art = palette icon (Anthony's rule): a new Semi Solid uses the tile set its icon shows in this style.
    if (current_.type == 1021)
        list.back()["SubType"] = viewer_.semiSolidIconSubType();  // always written: an absent SubType is 1 in 2.1 (Platforms.h)
    viewer_.objectsChanged();
    if (ridesTrack(list.back())) toast(std::string(current_.name) + " on the track: it follows it (speed, direction: Properties)");
    extraSel_.clear();
    selected_ = {group, static_cast<int>(list.size()) - 1};
    panelFocus_ = 0;
    return true;
}

void Editor::eraseAt(int wx, int wy) {
    auto puff = [&](int x, int y, int w = T, int h = T) {
        if (!modern()) return;
        addFx(1, x, y, w, h);
        ++eraseCount_;
        if (ticks_ != lastEraseTick_) playSE("BubblePop");
        lastEraseTick_ = ticks_;
    };
    auto removeObject = [&](const ObjRef& ref) {
        const Extent ex = extentOf(ref);
        puff(ex.box.x, ex.box.y, std::max(T, ex.box.w), std::max(T, ex.box.h));
        viewer_.levelData()[ref.group].erase(static_cast<size_t>(ref.index));
        viewer_.objectsChanged();
        clearSelection();
    };
    const ObjRef ref = objectAt(wx, wy);
    const bool body = ref.valid() && extentOf(ref).resizable && !isTrack(*objectJson(ref));
    if (ref.valid() && !body) { removeObject(ref); return; }  // a point object (enemy, spring, lift...)
    const int tx = wx / T, ty = wy / T;
    if (!lockItems_ && !hideItems_ && viewer_.itemAt(tx, ty)) {
        puff(tx * T, ty * T);
        viewer_.setItemAt(tx, ty, 0);
        return;
    }
    if (!lockTiles_ && viewer_.level().tileAt(tx, ty) != 0) {
        puff(tx * T, ty * T);
        clearSlopePartner(viewer_, tx, ty);
        viewer_.editTile(tx, ty, 0);
        return;
    }
    // An empty cell over one of the theme's decorations (bush, fence ...): the eraser hides just that one (ours, ship 62;
    // stored in the stage's MVRHiddenDecorations, undone like any edit).
    if (!ref.valid() && viewer_.hideDecorationAt(wx, wy)) {
        puff(tx * T, ty * T);
        dirty_ = true;
        return;
    }
    if (body) {  // a sized body goes only from its anchor tile (or its own menu / Del when selected)
        const Box b = extentOf(ref).box;
        if (tx == b.x / T && ty == b.y / T) removeObject(ref);
    }
}

void Editor::eraseCell(int tx, int ty, bool item, bool tile) {
    if (item && !lockItems_) viewer_.setItemAt(tx, ty, 0);
    if (tile && !lockTiles_ && viewer_.level().tileAt(tx, ty) != 0) {
        clearSlopePartner(viewer_, tx, ty);
        viewer_.editTile(tx, ty, 0);
    }
    if (modern()) addFx(1, tx * T, ty * T);
}

void Editor::beginPendingUndo(const std::string& what) {
    pendingSnap_ = std::make_unique<LevelViewer::Snapshot>(viewer_.snapshot());
    pendingWhat_ = what;
}

void Editor::commitPendingUndo() {
    if (!pendingSnap_) return;
    undoNames_.resize(undo_.size(), "Edit");
    undo_.push_back(std::move(*pendingSnap_));
    undoNames_.push_back(pendingWhat_.empty() ? std::string("Edit") : pendingWhat_);
    pendingSnap_.reset();
    if (undo_.size() > 100) { undo_.erase(undo_.begin()); undoNames_.erase(undoNames_.begin()); }
    redo_.clear();
    redoNames_.clear();
    dirty_ = true;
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
    std::string tpl;
    if (ObjRef ref = objectAt(wx, wy); ref.valid() && isTrack(*objectJson(ref))) type = rail::tileOf(*objectJson(ref));
    else if (ref.valid()) type = objectJson(ref)->value("Type", 0), tpl = objectJson(ref)->value("TemplateID", std::string());
    else if (int item = viewer_.itemAt(wx / T, wy / T)) type = item;
    else type = viewer_.level().tileAt(wx / T, wy / T);
    if (type == 0) return;
    if (type == 3068 && armCustom(tpl)) return;  // picking a custom enemy arms its own tile
    if (const PaletteEntry* e = editorEntry(type)) current_ = *e;
    else current_ = {type, "Tile", -1};
    tool_ = Tool::Draw;
    if (modern()) {  // the eyedropper: the brush lands in the hotbar (Recent), a flash on the picked spot
        hotbar_.use(type);
        addFx(2, wx / T * T, wy / T * T);
        playSE("Item");
    }
}

// Moves the selected object to the tile under (wx, wy); every other selected object moves by the same tiles.
void Editor::moveSelectedTo(int wx, int wy) {
    json* o = objectJson(selected_);
    if (!o) return;
    int otx, oty;
    if (usesTiles(selected_.group)) {
        otx = o->value("X", 0);
        oty = o->value("Y", 0);
    } else {
        otx = static_cast<int>(o->value("X", 0.0)) / T;
        oty = static_cast<int>(o->value("Y", 0.0) - 1) / T;
    }
    const int dtx = wx / T - otx, dty = wy / T - oty;
    if (dtx == 0 && dty == 0) return;
    auto shift = [&](const ObjRef& ref) {
        json* p = objectJson(ref);
        if (!p) return;
        if (usesTiles(ref.group)) {
            (*p)["X"] = p->value("X", 0) + dtx;
            (*p)["Y"] = p->value("Y", 0) + dty;
        } else {
            (*p)["X"] = p->value("X", 0.0) + dtx * T;
            (*p)["Y"] = p->value("Y", 0.0) + dty * T;
        }
    };
    if (usesTiles(selected_.group)) shift(selected_);
    else {  // the dragged object snaps to the tile centre, feet on its bottom
        (*o)["X"] = static_cast<double>(wx / T * T + T / 2);
        (*o)["Y"] = static_cast<double>((wy / T + 1) * T);
        if (double px, py; isPipePlant(o->value("Type", 0)) && o->value("Direction", 0) == 0 &&
                           pipeplant::spotFor(viewer_.levelData(), wx / T, wy / T, px, py)) {
            (*o)["X"] = px;
            (*o)["Y"] = py;
        }
    }
    for (const ObjRef& r : extraSel_) shift(r);
    viewer_.objectsChanged();
}

// Moves everything in the selected tile region (tiles, items, objects) by (dx, dy) tiles.
void Editor::moveRegion(int dx, int dy) {
    if (!region_.valid()) return;
    {  // the region stays inside the level (nothing is dropped off an edge)
        const Level& lv = viewer_.level();
        const int loX = -region_.x0, hiX = lv.widthTiles - 1 - region_.x1;  // (a region already past an edge: no move on
        const int loY = -region_.y0, hiY = lv.heightTiles - 1 - region_.y1;  // that axis; std::clamp needs lo <= hi)
        dx = loX > hiX ? 0 : std::clamp(dx, loX, hiX);
        dy = loY > hiY ? 0 : std::clamp(dy, loY, hiY);
    }
    if (dx == 0 && dy == 0) return;
    const Region from = region_;
    const Clip saved = clip_;  // the move uses its own clip, the clipboard stays
    pushUndo();
    clearSelection();
    copySelection(true);
    paste(from.x0 + dx, from.y0 + dy, false);
    clip_ = saved;
    region_ = {from.x0 + dx, from.y0 + dy, from.x1 + dx, from.y1 + dy};
    toast("Moved " + std::to_string(from.x1 - from.x0 + 1) + "x" + std::to_string(from.y1 - from.y0 + 1));
}

void Editor::toggleSelectedKey(const char* key) {
    json* o = objectJson(selected_);
    if (!o) { toast("Select an object first (S, then click)"); return; }
    pushUndo();
    const bool on = !(o->contains(key) && (*o)[key].is_boolean() && (*o)[key].get<bool>());
    (*o)[key] = on;
    if (on && std::string(key) == "Winged") o->erase("MVRPropeller");
    viewer_.objectsChanged();
    toast(std::string(key) + (on ? " on" : " off"));
}

void Editor::deleteSelection() {
    if (selected_.valid()) {
        undoWhat_ = "Delete";
        if (modern())
            for (const ObjRef& ref : std::vector<ObjRef>{selected_}) {
                const Extent ex = extentOf(ref);
                addFx(1, ex.box.x, ex.box.y, std::max(T, ex.box.w), std::max(T, ex.box.h));
                playSE("BubblePop");
            }
        pushUndo();
        std::vector<ObjRef> all = extraSel_;
        all.push_back(selected_);
        std::sort(all.begin(), all.end(), [](const ObjRef& a, const ObjRef& b) {
            return a.group != b.group ? a.group < b.group : a.index > b.index;  // later indices first
        });
        for (const ObjRef& ref : all)
            if (objectJson(ref)) viewer_.levelData()[ref.group].erase(static_cast<size_t>(ref.index));
        viewer_.objectsChanged();
        if (all.size() > 1) toast("Deleted " + std::to_string(all.size()) + " objects");
        clearSelection();
        return;
    }
    if (!region_.valid()) return;
    undoWhat_ = "Delete";
    pushUndo();
    copySelection(true);
    if (modern()) {
        addFx(1, region_.x0 * T, region_.y0 * T, (region_.x1 - region_.x0 + 1) * T, (region_.y1 - region_.y0 + 1) * T);
        playSE("BubblePop");
    }
}

// Copies the selected objects, or everything in the selected tile region (tiles, items, objects). Cut clears it.
// Objects are kept relative to a tile origin (the region's corner or the selected object's tile): map objects in
// tiles, the rest in pixels.
void Editor::copySelection(bool cut) {
    clip_ = {};
    if (selected_.valid()) {
        std::vector<ObjRef> all{selected_};
        all.insert(all.end(), extraSel_.begin(), extraSel_.end());
        const json& p = *objectJson(selected_);
        const int ox = usesTiles(selected_.group) ? p.value("X", 0) : static_cast<int>(p.value("X", 0.0)) / T;
        const int oy = usesTiles(selected_.group) ? p.value("Y", 0) : static_cast<int>(p.value("Y", 0.0) - 1) / T;
        for (const ObjRef& ref : all) {
            const json* src = objectJson(ref);
            if (!src) continue;
            json o = *src;
            if (usesTiles(ref.group)) { o["X"] = o.value("X", 0) - ox; o["Y"] = o.value("Y", 0) - oy; }
            else { o["X"] = o.value("X", 0.0) - ox * T; o["Y"] = o.value("Y", 0.0) - oy * T; }
            clip_.objects[ref.group].push_back(o);
        }
        if (cut) {
            std::sort(all.begin(), all.end(), [](const ObjRef& a, const ObjRef& b) {
                return a.group != b.group ? a.group < b.group : a.index > b.index;
            });
            for (const ObjRef& ref : all) viewer_.levelData()[ref.group].erase(static_cast<size_t>(ref.index));
            viewer_.objectsChanged();
            clearSelection();
        }
        const std::string what = all.size() > 1 ? std::to_string(all.size()) + " objects" : "object";
        toast(std::string(cut ? "Cut " : "Copied ") + what);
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
            if (!(inside && cut && !lockedType(o.value("Type", 0)))) kept.push_back(o);
        }
        *it = std::move(kept);
    }
    for (const char* itemKey : {"Item", LevelViewer::kEnemyBlockKey})  // block contents: items, and enemies inside blocks (add-on list)
    if (auto it = raw.find(itemKey); it != raw.end() && it->is_array()) {
        json kept = json::array();
        for (const json& o : *it) {
            const int idx = o.value("Index", -1), x = idx % lv.widthTiles, y = idx / lv.widthTiles;
            const bool inside = idx >= 0 && x >= region_.x0 && x <= region_.x1 && y >= region_.y0 && y <= region_.y1;
            if (inside) {
                json c = {{"DX", x - region_.x0}, {"DY", y - region_.y0}, {"Type", o.value("Type", 0)}};
                if (const int ours = costume::itemCostumeOf(o); ours >= 0) c["MVRCostume"] = ours;  // one of our costumes
                clip_.objects[itemKey].push_back(std::move(c));
            }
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

void Editor::paste(int tx, int ty, bool undoable) {
    if (clip_.tiles.empty() && clip_.objects.empty()) { toast("Clipboard is empty"); return; }
    if (undoable) pushUndo();
    std::vector<std::array<int, 3>> edits;
    if (!lockTiles_)  // locked layers are neither cut nor pasted (a move never duplicates them)
        for (int y = 0; y < clip_.h; ++y)
            for (int x = 0; x < clip_.w; ++x) edits.push_back({tx + x, ty + y, clip_.tiles[static_cast<size_t>(y) * clip_.w + x]});
    viewer_.editTiles(edits);
    json& raw = viewer_.levelData();
    const int w = viewer_.level().widthTiles, h = viewer_.level().heightTiles;
    for (auto it = clip_.objects.begin(); it != clip_.objects.end(); ++it) {
        const bool isContents = it.key() == "Item" || it.key() == LevelViewer::kEnemyBlockKey;
        if (isContents ? lockItems_ : lockObjects_) continue;
        if (isContents) {
            json& items = raw[it.key()];
            if (!items.is_array()) items = json::array();
            for (const json& c : *it) {
                const int x = tx + c.value("DX", 0), y = ty + c.value("DY", 0);
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                for (const char* k : {"Item", LevelViewer::kEnemyBlockKey})  // one thing inside a block per cell
                    if (auto other = raw.find(k); other != raw.end() && other->is_array())
                        for (size_t i = other->size(); i-- > 0;)
                            if ((*other)[i].is_object() && (*other)[i].value("Index", -1) == y * w + x) other->erase(i);
                json e = {{"Index", y * w + x}, {"Type", c.value("Type", 0)}};
                if (const int ours = costume::itemCostumeOf(c); ours >= 0) e["MVRCostume"] = ours;  // one of our costumes
                items.push_back(std::move(e));
            }
            continue;
        }
        json& list = raw[it.key()];
        if (!list.is_array()) list = json::array();
        for (json c : *it) {
            if (c.is_object() && lockedType(c.value("Type", 0))) continue;  // as in the cut: a move never doubles it
            if (usesTiles(it.key())) { c["X"] = c.value("X", 0) + tx; c["Y"] = c.value("Y", 0) + ty; }
            else { c["X"] = c.value("X", 0.0) + tx * T; c["Y"] = c.value("Y", 0.0) + ty * T; }
            list.push_back(c);
        }
    }
    viewer_.objectsChanged();
    if (undoable) toast("Pasted");
}

// ---------------------------------------------------------------- panels

std::vector<std::string> Editor::stageNameChoices() const {
    std::vector<std::string> out{""};
    for (int s = 0; s < LevelViewer::kStageCount; ++s) out.push_back(LevelViewer::stageName(s));
    return out;
}

bool enemyKind(int type, Enemy::Kind& kind);  // LevelViewer.cpp: the enemies the Enemy class draws

std::string Editor::propertyForTests(json& o, const std::string& key, int dir) {
    if (key.empty()) {
        defaultsFor(o.at("Type").get<int>(), o);
        return {};
    }
    for (const Field& f : objectFields(o)) {
        if (f.key != key) continue;
        if (dir) stepField(f, o, dir, false);
        return fieldValue(f, o);
    }
    return {};
}

std::vector<Editor::Field> Editor::objectFields(const json& o) const {
    const int type = o.value("Type", 0);
    std::vector<Field> f;
    auto add = [&](Field x) { if (x.label.empty()) x.label = x.key; f.push_back(std::move(x)); };
    // Flip (Anthony: "a setting to flip enemies upside down... in the properties"): every enemy (custom ones too), Pixel
    // Art, Animated Pixel Art and the Pixel Art Wall. The original's own keys (PixelArt reads FlipH / FlipV, decomp [C]).
    // Shown only where the drawing follows it so far: the enemies the Enemy class draws, the Custom Enemy and the pixel art.
    Enemy::Kind flipKind;
    const bool flips = enemyKind(type, flipKind) || type == 3068 || type == 6040 || type == 6044 || type == 6063;
    if (flips) {
        add({"FlipV", "Flip upside down", Field::Bool});
        add({"FlipH", "Flip left/right", Field::Bool});
    }
    if (type == 1001 || type == 1009 || type == 1010) {
        add({"Length", "", Field::Int, {}, {}, 1, 1, 64});
        if (type == 1009) add({"LeftToRight", "Mouth on the left", Field::Bool});  // the original's key; a 1009 has no Direction
        else add({"Direction", "", Field::Enum, kPipeDirs, kPipeDirValues});
        // Colour: a value list with names and swatches (was a plain 0-3 box). The stored value is the same int the original
        // writes (0 green, 1 orange, 2 blue, 3 red: Demo 2.1's Pipe.png order [C]), so old levels and the original game are untouched.
        add({"Color", "", Field::Enum, {pipeart::kColours[0].name, pipeart::kColours[1].name, pipeart::kColours[2].name, pipeart::kColours[3].name}, {0, 1, 2, 3}});
        add({"PipeType", "", Field::Enum, kPipeTypes});
        if (type == 1001 || type == 1009) add({"MVRBubbleJet", "Bubble jet (tiles)", Field::Int, {}, {}, 1, 0, 32});
        add({"StageName", "", Field::Text, stageNameChoices()});  // left/right: Main, Sub1..4; click: type a level name
        add({"ExitIndex", "", Field::Int, {}, {}, 1, 0, 99});
        add({"UseAsExitIndex", "", Field::Int, {}, {}, 1, -1, 99});
    } else if (type == 1003) {
        // The original's start point has no properties of its own (MapObjectStartPoint: vfunction4 / 5 / 9 only, no
        // property list; Mario2019 decomp [C]). Ours: who you play as. Characters the style does not allow are listed
        // with "(not in this style)": the level then plays as Mario (StyleRules::characterAllowed).
        Field ch{"MVRCharacter", "Character", Field::Choice};
        for (const char* n : character::kNames) {
            // Beta 6 #24a: no Peach without real art; Yellow Toad the same way (b65 review: not listed at all, no "(not in this style)")
            if ((std::string_view(n) == "Peach" || std::string_view(n) == "YellowToad") && !viewer_.characterAvailable(n)) continue;
            ch.options.push_back(viewer_.styleRules().characterAllowed(n) && viewer_.characterAvailable(n) ? std::string(n) : std::string(n) + " (not in this style)");
        }
        add(std::move(ch));
    } else if (type == 1006) {
        add({"ExitIndex", "", Field::Int, {}, {}, 1, 0, 99});
    } else if (type == 1022 || type == 6032 || type == 6052 || type == 6043) {
        add({"Message", "", Field::Text});
        // Text effect (b55, ours): how the message shows in play. Typewriter is the default; one word can have its own with
        // tags: {shake}WHAT{/}  {wave}..{/}  {pop}..{/}  {fade}..{/}  {rainbow}..{/}.
        if (type != 6043) add({"MVRTextEffect", "Text effect", Field::Enum, {"Typewriter", "Instant", "Pop", "Wave", "Shake", "Fade-in", "Rainbow"}});
        // Facing (Beta 6, per NPC): Auto / When talking / Off (NonPlayerCharacter::Facing; key "MVRFacing", shown from the old
        // MVRFacePlayer or the original's LookAt when it is not set). For characters and picture NPCs; not for the Sign Board
        // (NpcType 2), which never turns.
        // NpcType read as the game reads it (LevelViewerBatch3 spawnBatch3 `num`): a boolean is 1 / 0, a number is cut to an
        // int, anything else (a string...) is the default 0; json::value would throw on those.
        int npcType = 0;
        if (auto it = o.find("NpcType"); it != o.end()) {
            if (it->is_boolean()) npcType = it->get<bool>() ? 1 : 0;
            else if (it->is_number()) npcType = static_cast<int>(it->get<double>());
        }
        if ((type == 6032 || type == 6052) && npcType != NonPlayerCharacter::kNpcSignBoard)
            add({"MVRFacing", "Facing", Field::Enum, {"Auto", "When talking", "Off"}});
        if (type == 6052) {
            add({"PixelArtID", "Pictures", Field::Text});
            add({"PixelArtID-Talk", "Pictures: talking", Field::Text});
            add({"PixelArtDelay", "Frame time (ticks)", Field::Int, {}, {}, 1, 1, 600});
        }
        if (type == 6032 || type == 6052) {  // the original's own rows (NonPlayerCharacter.h) [C]; with either one it talks only once
            add({"ItemAfterEvent", "Gift after talking", Field::Enum,
                 {"None", "Coin", "Mushroom", "1-Up", "Fire Flower", "Star", "Blue Shell", "Super Leaf", "Key Coin", "Door Key",
                  "Weird Mushroom", "Propeller Mushroom", "Clock", "Heart", "Heart Container"}});
            add({"ActionAfterEvent", "After talking", Field::Enum,
                 {"Stays", "Blinks away", "Shrinks away", "Explodes", "Puff of smoke", "Falls off", "Rocket jump"}});
            add({"MVRCardGame", "Card game after talking", Field::Bool});
            add({"VoiceType", "Voice (-1 = normal)", Field::Int, {}, {}, 1, -1, 127});
            add({"VoiceOctave", "Voice octave", Field::Int, {}, {}, 1, -3, 3});
        }
    } else if (type == 6018) {
        add({"BonusType", "Checkpoint gives", Field::Enum, {"Nothing", "Mushroom", "1 HP", "Full HP", "Star"}});
    } else if (type == 6006) {
        add({"AxeVersion", "Axe", Field::Enum, {"Auto", "Big", "Small"}});
    } else if (type == 6024) {
        add({"FasterProjectile", "Faster (red)", Field::Bool});
    } else if (type == 1018) {
        add({"BetterProjectile", "Better shots (red)", Field::Bool});
        add({"MaxFireCount", "Shots (-1 = no end)", Field::Int, {}, {}, 1, -1, 999});
    } else if (type == 6007) {
        add({"IsReal", "The real princess", Field::Bool});
        add({"ThankWord", "Says (empty: the usual)", Field::Text});
    } else if (type == 6015) {
        add({"GateIndex", "Belongs to loop no.", Field::Int, {}, {}, 1, 0, 99});
    } else if (type == 8001 || type == 8005 || type == 8006 || type == 8007) {  // Yoshi: the original's own two settings
        add({"Hatched", "Already out of the egg", Field::Bool});
        add({"IsBaby", "Baby Yoshi", Field::Bool});
    } else if (type == 8003) {
        add({"IsFireClownCar", "Fire Clown Car", Field::Bool});
    } else if (type == 8004) {
        add({"ShoeType", "Shoe", Field::Enum, {"Goomba's Shoe", "Stiletto"}});
        add({"Winged", "Wings (slow fall)", Field::Bool});
        add({"PowerUp", "Down leaps up", Field::Bool});
    } else if (type == 6014) {
        add({"Index", "Loop no.", Field::Int, {}, {}, 1, 0, 99});
        add({"NextPage", "Back to page", Field::Int, {}, {}, 1, -1, 99});
        add({"RequiredCorrectWayCount", "Right-way flags needed", Field::Int, {}, {}, 1, 0, 99});
    } else if (type >= 3000 && type < 4000) {
        add({"MVRFrozen", "Start frozen (Revival)", Field::Bool});
        add({"MVRFreezeTicks", "Freeze ticks (Revival)", Field::Int, {}, {}, 60, 60, 3600});
        add({"Winged", "", Field::Bool});
        if (Enemy::supportsPropeller(type)) add({"MVRPropeller", "Propeller", Field::Bool});
        add({"PowerUp", "", Field::Bool});
        add({"Direction", "", Field::Int, {}, {}, 1, 0, 3});
        if (type == 3002 || type == 3004 || type == 3062 || type == 3063 || type == 3017 || type == 3018) add({"IsEmptyShell", "Empty shell", Field::Bool});
        if (ridesTrack(o)) {  // a Grinder on a track (ours: TrackRail.h)
            add({"MVRTrackSpeed", "Track: speed", Field::Float, {}, {}, 0.25, rail::kMinSpeed, rail::kMaxSpeed});
            add({"MVRTrackBack", "Track: starts the other way", Field::Bool});
        }
        if (type == 3019) add({"IsHomingMode", "Homing (red)", Field::Bool});
        if (type == 3031) add({"BallAliveTime", "Ball lasts (seconds)", Field::Int, {}, {}, 1, 3, 60});
        if (type == 3016)
            add({"ThrowType", "Throws", Field::Enum,
                 {"Nothing", "Mushroom", "1-Up", "Fire Flower", "Star", "Mega Mushroom", "Coins", "Goomba", "Koopa", "Red Koopa",
                  "Winged Koopa", "Buzzy Beetle", "Spiny", "Bob-omb", "Lit Bob-omb"},
                 {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 15}});
    } else if (type == 6023) {
        add({"PairIndex", "", Field::Int, {}, {}, 1, 0, 99});
        add({"Locked", "", Field::Bool});
        add({"StageName", "", Field::Text, stageNameChoices()});
        add({"ResetStage", "", Field::Bool});
        add({"PSwitchDoor", "", Field::Bool});
        add({"IsEndOfStage", "", Field::Bool});
    } else if (type == 6003 || type == 6010) {
        add({"BridgeType", "", Field::Enum, kBridgeTypes});
        add({"Length", "", Field::Int, {}, {}, 1, 1, 32});
        add({"MoveDistance", "", Field::Int, {}, {}, 1, 0, 999});
        add({"MoveDuration", "", Field::Int, {}, {}, 10, 0, 9999});
        add({"IsShortSize", "", Field::Bool});
        add({"RespawnMode", "Falling lift respawn", Field::Enum, {"On-Screen (timer)", "Off-Screen", "Never"}});
        // Respawn time (ours, Revival-only key "RespawnTime", seconds): only for the falling lifts (9 / blue 10) on the
        // on-screen timer. Absent = Lift::kDefaultRespawnSeconds (1 s); a stored value is kept.
        const int bt = o.value("BridgeType", 0);
        if (type == 6003 && (bt == 9 || bt == 10) && o.value("RespawnMode", 0) == 0)
            add({"RespawnTime", "Respawn time (s)", Field::Float, {}, {}, 0.5, Lift::kMinRespawnSeconds, Lift::kMaxRespawnSeconds});
        if (ridesTrack(o)) {  // ours: TrackRail.h
            add({"MVRTrackSpeed", "Track: speed", Field::Float, {}, {}, 0.25, rail::kMinSpeed, rail::kMaxSpeed});
            add({"MVRTrackBack", "Track: starts the other way", Field::Bool});
            add({"MVRTrackWait", "Track: waits until stood on", Field::Bool});
        }
    } else if (type == rail::kType) {
        const int shape = rail::shapeOf(o);
        if (shape == rail::Circle) add({"Radius", "Radius (tiles)", Field::Int, {}, {}, 1, 1, rail::kMaxRadius});
        if (shape == rail::Line || shape == rail::Curve) {
            add({"DX", "Across (tiles)", Field::Int, {}, {}, 1, -rail::kMaxSpan, rail::kMaxSpan});
            add({"DY", "Down (tiles)", Field::Int, {}, {}, 1, -rail::kMaxSpan, rail::kMaxSpan});
        }
        if (shape == rail::Curve) add({"Bend", "Bend", Field::Enum, {"Sideways first", "Up / down first"}});
    } else if (type == 6001) {
        add({"PlayerCanJumpOver", "Player can jump over", Field::Bool});
    } else if (type == 6044 || type == 6063) {
        add({"PixelArtID", "Frames", Field::Text});
        add({"Delay", "Frame time (ticks)", Field::Int, {}, {}, 1, 1, 600});
    } else if (type == 6040) {
        add({"PixelArtID", "Picture", Field::Text});
        add({"MVROffsetX", "Offset X (px)", Field::Int, {}, {}, 1, -15, 15});
        add({"MVROffsetY", "Offset Y (px)", Field::Int, {}, {}, 1, -15, 15});
        add({"Scale", "Scale", Field::Int, {}, {}, 1, 1, 16});
        add({"Angle", "Rotation", Field::Int, {}, {}, 1, -360, 360});
        add({"Opacity", "Opacity (%)", Field::Int, {}, {}, 5, 0, 100});
        add({"Brightness", "Glow radius (dark)", Field::Int, {}, {}, 8, 0, 255});
    } else if (type == 6009) {
        add({"Text", "", Field::Text});
        add({"Scale", "", Field::Float, {}, {}, 0.1, 0.1, 10});
    } else if (type == 6991) {
        add({"Width", "Width (tiles)", Field::Int, {}, {}, 1, 1, 256});
        add({"Height", "Height (tiles)", Field::Int, {}, {}, 1, 1, 256});
        add({"Zoom", "Camera zoom (%)", Field::Int, {}, {}, 5, 100, 200});
    } else if (type == 6046) {
        add({"Width", "Snow width (tiles)", Field::Int, {}, {}, 1, 1, 256});
        add({"Height", "Snow height (tiles)", Field::Int, {}, {}, 1, 1, 256});
    } else if (type == 6012 || type == 6035) {
        // Both generations of editors wrote both schemas. Keep the active
        // key on imported maps and never rewrite unrecognized values on load.
        const auto enemy = o.find("EnemyType");
        const bool useEnemy = (enemy != o.end() && enemy->is_number() && enemy->get<int>() != -1) ||
                              (type == 6012 && !o.contains("GenerateType"));
        if (useEnemy) {
            add({"EnemyType", "Spawn", Field::Enum,
                 {"Goomba", "Green Koopa", "Red Koopa", "Lava Bubble", "Bowser", "Blooper", "Cheep Cheep",
                  "Red Cheep Cheep", "Leaping fish", "Leaping red fish", "Hammer Bro", "Buzzy Beetle", "Spiny",
                  "Bullet Bill", "Chain Chomp", "Bob-omb", "Sledge Bro", "Dry Bones", "Galoomba"},
                 {1, 2, 4, 7, 8, 10, 11, 12, 13, 14, 15, 17, 18, 19, 21, 22, 23, 25, 43}});
        } else {
            Field spawn{"GenerateType", "Spawn", Field::Enum,
                        {"None", "Mushroom", "1-Up", "Fire Flower", "Star", "Mega Mushroom", "Yoshi's Egg", "Cloud", "Blue Shell",
                         "Coin", "Goomba", "Green Koopa", "Red Koopa", "Buzzy Beetle", "Spiny", "Lava Bubble",
                         "Bowser", "Blooper", "Cheep Cheep", "Red Cheep Cheep", "Hammer Bro", "Chain Chomp",
                         "Bob-omb", "Sledge Bro", "Dry Bones", "P-Switch"},
                        {-1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26}};
            if (type == 6035) {
                spawn.options.insert(spawn.options.begin() + 13, "Winged Koopa");
                spawn.values.insert(spawn.values.begin() + 13, 13);
                spawn.options.insert(spawn.options.end(), {
                    "Spring", "Light Block", "Super Leaf", "Weird Mushroom", "Propeller Mushroom", "Frog Suit",
                    "Hammer Suit", "Tanooki Suit", "Penguin Suit", "Ice Flower", "Cloud Flower", "Boomerang Flower",
                    "Poison Mushroom", "Rotten Mushroom", "Winged Rotten Mushroom", "Fire Piranha Plant", "Muncher",
                    "Boomerang Bro", "Fire Bro", "Boo", "Fish Bone", "Monty Mole", "Magikoopa", "Galoomba",
                    "Ignited Bob-omb", "Ice Bro", "Goombrat", "Goombud", "Moving green shell", "Moving red shell",
                    "Moving Buzzy shell", "Moving Spiny shell"});
                for (int code = 27; code <= 58; ++code) spawn.values.push_back(code);
            }
            add(std::move(spawn));
        }
        add({"Interval", "Interval (24 ticks)", Field::Int, {}, {}, 1, 1, 999});
        add({"MaxCount", "Max active", Field::Int, {}, {}, 1, 0, 999});
        add({"Chance", "Chance", Field::Int, {}, {}, 1, 0, 100});
        add({"GeneratePosition", "Spawn position", Field::Enum, {"At marker", "Screen edge", "From right", "At marker (legacy)"}});
        add({"Range", "Marker", Field::Enum, {"Fixed", "Follow camera"}});
    } else if (type == 6050) {
        add({"BGM", "", Field::Music});  // music picker: a library song ("Music/<id>") or a style track name
        add({"WholeStage", "", Field::Bool});
        add({"Width", "Width (tiles)", Field::Int, {}, {}, 1, 1, 512});
        add({"Height", "Height (tiles)", Field::Int, {}, {}, 1, 1, 512});
    } else if (type == 6055) {
        add({"Environment", "Lighting and weather", Field::Enum, kEnvironment});
        add({"KeepEnvironment", "Stays after leaving", Field::Bool});
        add({"Width", "Width (tiles)", Field::Int, {}, {}, 1, 1, 512});
        add({"Height", "Height (tiles)", Field::Int, {}, {}, 1, 1, 512});
    } else if (type == 6058) {
        add({"Index", "Number", Field::Int, {}, {}, 1, 0, 99});
        add({"TargetIndex", "Goes to number", Field::Int, {}, {}, 1, 0, 99});
        add({"Width", "Width (tiles)", Field::Int, {}, {}, 1, 1, 64});
        add({"Height", "Height (tiles)", Field::Int, {}, {}, 1, 1, 64});
    } else if (type == 6056) {
        add({"Index", "", Field::Int, {}, {}, 1, 0, 99});
        add({"TargetIndex", "", Field::Int, {}, {}, 1, 0, 99});
    } else if (type == 6041) {  // Light Block: Demo 2.1's own two properties and their names [C]
        add({"SubType", "Kind", Field::Enum, {"Small & Carriable", "Big & Static"}, {0, 1}});
        add({"LightingCycle", "Light", Field::Enum,
             {"Forever On", "On-Off", "Off-On", "On-Off-Off-Off", "Off-On-Off-Off", "Off-Off-On-Off", "Off-Off-Off-On"}, {0, 1, 2, 3, 4, 5, 6}});
    } else if (type == 6065) {  // Crate (Demo 2.1 FUN_0041c180 [C])
        add({"SubType", "Kind", Field::Enum, {"Wooden", "Pumpkin", "Metal", "Ice", "Crystal"}, {0, 1, 2, 3, 4}});
        add({"DamageState", "Damage (Ice / Crystal)", Field::Enum, {"None", "Less", "More"}, {0, 1, 2}});
        add({"Width", "", Field::Int, {}, {}, 1, 1, 32});
        add({"Height", "", Field::Int, {}, {}, 1, 1, 32});
    } else if (type == 1027 || type == 1021 || type == 1013 || type == 1019 || type == 1016 || type == 1026) {
        add({"Width", "", Field::Int, {}, {}, 1, 1, 64});
        // Islands (1013 / 1019): Height 0 = down to the ground (2.1's default), so the field goes down to 0 (Platforms.h).
        const bool island = type == 1013 || type == 1019;
        add({"Height", "", Field::Int, {}, {}, 1, island ? 0.0 : 1.0, 64});
    }
    // Layer (ours, Anthony: "each object type goes on a layer"): pipes, platforms, pixel art, waterfalls, enemies. Default
    // is the type's own layer and is not stored (the key is removed), so levels stay as they were.
    if (type == 1001 || type == 1009 || type == 1010 || type == 1027 || type == 1021 || type == 1013 || type == 1019 ||
        type == 1016 || type == 6040 || type == 6044 || type == 6063 || (type >= 3000 && type < 4000))
        add({"Layer", "Layer", Field::Enum, {"Default", "Behind the ground", "In front of the ground", "Over Mario"}, {0, 1, 2, 3}});
    // Every other key the object already has (levels made with the original editor carry many).
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (it.key() == "Type" || it.key() == "X" || it.key() == "Y") continue;
        if ((type == 6012 || type == 6035) && (it.key() == "EnemyType" || it.key() == "GenerateType")) continue;
        if (type == rail::kType && it.key() == "Shape") continue;  // the object's name says it
        if (std::any_of(f.begin(), f.end(), [&](const Field& x) { return x.key == it.key(); })) continue;
        Field x{it.key(), it.key()};
        if (it->is_boolean()) x.kind = Field::Bool;
        else if (it->is_number_float()) { x.kind = Field::Float; x.step = 0.1; }
        else if (it->is_number()) x.kind = Field::Int;
        else if (it->is_string()) x.kind = Field::Text;
        else continue;  // nested data (custom enemy templatesâ€¦) is not editable here yet
        f.push_back(std::move(x));
    }
    return f;
}

// The stage's AbilityFlag as the checkboxes show it: its own key, else what the stage plays with (the main stage's
// for a sub-stage, else ability::defaultFlags for the style).
int Editor::abilityValue(const json& data) const {
    if (auto v = ability::read(data)) return *v;
    return viewer_.abilityFlags();
}

std::vector<Editor::Field> Editor::settingsFields() const {
    std::vector<Field> f;
    f.push_back({"Title", "Title", Field::Text});
    f.push_back({"Creator", "Creator", Field::Text});
    if (viewer_.stage() == 0)
        f.push_back({leveltags::kCommentKey, "Comment", Field::Choice, {std::begin(leveltags::kComments), std::end(leveltags::kComments)}});
    f.push_back({"GameTheme", "Game style", Field::Choice, viewer_.styleNames()});
    f.push_back({"Theme", "Theme", Field::Choice, viewer_.themeNames()});
    f.push_back({"MaxPage", "Width (pages)", Field::Int, {}, {}, 1, 1, 200});
    f.push_back({"MaxVerticalPage", "Height (pages)", Field::Int, {}, {}, 1, 1, 50});
    f.push_back({"Time", "Time (-1 = none)", Field::Int, {}, {}, 10, -1, 999});
    f.push_back({"Gravity", "Gravity", Field::Float, {}, {}, 0.01, 0.01, 2});
    f.push_back({"AutoScroll", "Auto scroll", Field::Enum, kAutoScroll});
    // The speed rows show once AutoScroll is 13 (Custom), as in the original editor (devlog screenshots
    // stage-settings_autoscroll-13-custom-dropdown / -custom-xy-speed [doc]); the other modes have fixed speeds.
    const auto as = viewer_.levelData().find("AutoScroll");
    if (as != viewer_.levelData().end() && as->is_number_integer() && as->get<int>() == 13) {
        f.push_back({"AutoScrollXSpeed", "Scroll X speed", Field::Float, {}, {}, 0.1, -10, 10});
        f.push_back({"AutoScrollYSpeed", "Scroll Y speed", Field::Float, {}, {}, 0.1, -10, 10});
    }
    f.push_back({"LiquidLayer", "Liquid", Field::Enum, kLiquid});
    f.push_back({"LiquidLayerHeight", "Liquid height", Field::Int, {}, {}, 1, 1, 256});
    f.push_back({"Environment", "Environment", Field::Enum, kEnvironment});
    // "BackgroundTheme" (v5.22 Stage +0x180 [C]; v7.8 / Demo rebuild only the background when it changes [C]): the background
    // decoration set apart from the tile Theme. Values are the FUN_00542ab0 classes (engine/assets/Theme.h backgroundSetName).
    f.push_back({"BackgroundTheme", "Background", Field::Enum,
                 {"Theme's own", "Mountain", "Cloud", "None (Athletic)", "Underwater", "Fence", "Snow fence", "Mountain 2", "Snow fence 2",
                  "Red cloud", "Underground", "Castle", "Ghost house", "Airship"},
                 {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}});
    f.push_back({"NextStageName", "Next stage", Field::Text});
    // Stage keys of Demo 2.1's editor that the game already played but no row could change (2.0).
    f.push_back({"SkyStageName", "Sky stage", Field::Text});
    f.push_back({"EntranceType", "Entrance", Field::Enum, {"Normal", "Walk in (CommonEntrance)", "Out of pipe exit 0", "Sky stage"}, {0, 1, 2, 3}});
    f.push_back({"CanGoBack", "Can go back", Field::Bool});
    f.push_back({"CanGoDown", "Can go down", Field::Bool});
    f.push_back({"MVRKeyCoinsAllAreas", "Key coins: all areas", Field::Bool});  // ours, read from the main stage
    f.push_back({"RandomSeed", "Ground pattern", Field::Int, {}, {}, 1, 0, 32767});
    f.push_back({"HideHUD", "Hide HUD", Field::Bool});
    f.push_back({"InitialLifeCount", "Lives (-1 = inf)", Field::Int, {}, {}, 1, -1, 99});
    f.push_back({"RestartBGMMethod", "BGM after death", Field::Enum, kRestartBgm});
    f.push_back({"InitialHP", "Starting HP", Field::Int, {}, {}, 1, 1, 99});
    f.push_back({"MaxHP", "Max HP", Field::Int, {}, {}, 1, 0, 99});
    // "PlayableCharacters" (Demo 2.1 Stage key [C]): who may play this stage, a comma list ("Luigi", "Mario,Toad"); empty = anyone.
    f.push_back({"PlayableCharacters", "Playable characters", Field::Text});
    f.push_back({"MVRMusic", "Music", Field::Music});  // music library song (ours); empty = the style's BGM
    // The theme's ground decorations (bushes, fences ...): on as in the original; off = none on this stage (ours, ship 62).
    f.push_back({"MVRSnow", "Snowfall everywhere", Field::Bool});
    f.push_back({"MVRThemeDecorations", "Theme decorations", Field::Bool});
    f.push_back({"MVRAirSpins", "Air spins per jump", Field::Enum, {"1", "2", "3"}, {1, 2, 3}});
    // Ability cards: the original editor's "Select ability flags" dialog as rows. Its Presets list first (values from
    // MarioMapEditor v7.8 [C]; another mix shows as its number), then one checkbox per bit (engine/assets/AbilityFlag.h).
    f.push_back({"AbilityFlag", "Ability preset", Field::Enum,
                 {"SMB1 Classic", "SMB3", "SMW", "NSMB", "Mario Run", "SFMB"},
                 {ability::kPresetSMB1Classic, ability::kPresetSMB3, ability::kPresetSMW, ability::kPresetNSMB,
                  ability::kPresetMarioRun, ability::kPresetSFMB}});
    for (const ability::Info& a : ability::kAll)
        f.push_back({"AbilityFlag", std::string("Card: ") + a.label + (a.inRevival ? "" : " *"), Field::Bit, {}, {a.bit}});
    addTagFields(f);  // the original's "Select Tags" (EditorTags.cpp)
    addClearConditionFields(f);  // MM2-style clear conditions (ours, EditorClearCondition.cpp)
    return f;
}

// ---------------------------------------------------------------- Custom blocks (game/editor/CustomBlocksEdit.h)
// The original's "Manage Custom Blocks v0.1" as one field panel: the block (Custom Block #1-#8), its CustomTile properties in the
// dialog's order (devlog screenshot [doc]) and the actions Import TileSet / Clear tile overrides. Values [I] (CustomBlock.h).

std::vector<Editor::Field> Editor::customBlockFields() const {
    std::vector<Field> f;
    std::vector<std::string> blocks;
    for (int i = 1; i <= 8; ++i) blocks.push_back("Custom Block #" + std::to_string(i) + " (" + std::to_string(899 + i) + ")");
    f.push_back({"Block", "Block", Field::Enum, blocks});
    f.push_back({"Name", "Name", Field::Text});
    f.push_back({"BounceOnHit", "Bounce on hit", Field::Bool});
    f.push_back({"CanHurtPlayer", "Can hurt player", Field::Bool});
    f.push_back({"CanKillEnemy", "Can kill enemy", Field::Bool});
    f.push_back({"CanKillPlayer", "Can kill player", Field::Bool});
    f.push_back({"CollideWith", "Collide with", Field::Enum, {"None", "Player", "Enemy", "Player & Enemy"}});
    f.push_back({"Friction", "Friction", Field::Float, {}, {}, 0.1, 0, 4});
    std::vector<std::string> pics{""};  // "" = no picture
    if (auto t = viewer_.levelData().find("Texture"); t != viewer_.levelData().end() && t->is_array())
        for (const json& e : *t)
            if (e.is_object() && e.contains("ID") && e["ID"].is_string()) pics.push_back(e["ID"].get<std::string>());
    f.push_back({"PixelArtID", "Picture", Field::Choice, pics});
    f.push_back({"Strength", "Strength", Field::Enum, {"Solid", "Weak Brick", "Hard"}});
    f.push_back({"Action", "Tile set", Field::Enum, {"-", "Import TileSet...", "Clear tile overrides"}});
    // One tile's override by hand: the tile chosen in the list on the left (or here), and its picture ("" = the theme's own).
    f.push_back({"Tile", "Tile", Field::Int, {}, {}, 1, 0, 256});
    f.push_back({"TileOverride", "Tile picture", Field::Choice, pics});
    return f;
}

void Editor::openCustomBlocks(int block) {
    if (viewer_.stage() != 0) switchStage(0);  // the blocks and the tile set belong to the main stage, like pixel art
    cbView_ = customedit::viewOf(viewer_.levelData(), std::clamp(block, 0, 7));
    cbView_["Tile"] = 1;
    cbView_["TileOverride"] = customedit::overrideOf(viewer_.levelData(), 1);
    cbFocus_ = 0;
    cbListTop_ = 0;
    mode_ = Mode::CustomBlocks;
}

void Editor::customBlockChanged(const std::string& key) {
    json& raw = viewer_.levelData();
    if (key == "Block") {
        const json tile = cbView_.value("Tile", json(1)), pic = cbView_.value("TileOverride", json(""));
        cbView_ = customedit::viewOf(raw, cbView_.value("Block", 0));
        cbView_["Tile"] = tile;
        cbView_["TileOverride"] = pic;
        return;
    }
    if (key == "Tile") { cbView_["TileOverride"] = customedit::overrideOf(raw, cbView_.value("Tile", 0)); return; }
    if (key == "TileOverride") {
        pushUndo();
        customedit::setOverride(raw, cbView_.value("Tile", 0), cbView_.value("TileOverride", std::string()));
        viewer_.objectsChanged();
        dirty_ = true;
        return;
    }
    if (key == "Action") {
        const int a = cbView_.value("Action", 0);
        cbView_["Action"] = 0;
        if (a == 1) importTileSetFromFile();
        else if (a == 2) {
            pushUndo();
            customedit::clearOverrides(raw);
            viewer_.objectsChanged();
            dirty_ = true;
            toast("Tile overrides cleared");
        }
        return;
    }
    pushUndo();
    customedit::applyView(raw, cbView_);
    viewer_.objectsChanged();  // the play rules and pictures are re-read (LevelViewer::spawnBatch2 -> CustomBlocks::load)
    dirty_ = true;
}

// Import TileSet: a PNG in the theme sheet's 16-wide layout; the cells that change a tile become overrides (CustomBlocksEdit.h).
void Editor::importTileSetFromFile() {
    const std::string path = openFileDialog("Import TileSet", std::string("PNG images (*.png)") + '\0' + "*.png" + '\0' + '\0');
    if (path.empty()) return;
    auto loadRgba = [](const std::string& p, PixelArtImage& out) {
        SDL_Surface* raw = IMG_Load(p.c_str());
        if (!raw) return false;
        SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
        SDL_FreeSurface(raw);
        if (!s) return false;
        out.width = s->w;
        out.height = s->h;
        out.rgba.resize(static_cast<size_t>(s->w) * s->h * 4);
        for (int y = 0; y < s->h; ++y)
            std::memcpy(&out.rgba[static_cast<size_t>(y) * s->w * 4], static_cast<const uint8_t*>(s->pixels) + y * s->pitch, static_cast<size_t>(s->w) * 4);
        SDL_FreeSurface(s);
        return true;
    };
    PixelArtImage sheet, theme;
    if (!loadRgba(path, sheet)) { toast("Could not read that picture"); return; }
    if (TextureCache* tc = viewer_.textures()) loadRgba(tc->pathOf(viewer_.tileImageName()), theme);
    auto sameAsTheme = [&theme](int id, const PixelArtImage& cell) {
        const int sx = (id % 16) * 16, sy = (id / 16) * 16;
        if (theme.rgba.empty() || sx + 16 > theme.width || sy + 16 > theme.height) return false;
        for (int y = 0; y < 16; ++y)
            if (std::memcmp(&cell.rgba[static_cast<size_t>(y) * 64], &theme.rgba[(static_cast<size_t>(sy + y) * theme.width + sx) * 4], 64) != 0)
                return false;
        return true;
    };
    pushUndo();
    const int n = customedit::importTileSet(viewer_.levelData(), sheet, sameAsTheme);
    viewer_.objectsChanged();
    dirty_ = true;
    toast("Tile set imported: " + std::to_string(n) + " tile" + (n == 1 ? "" : "s") + " replaced");
}

// The dialog's left list (devlog screenshots [doc]): Index | the tile's own picture | its override picture (green = none); the
// Custom Blocks 900-907 follow the tiles, their own picture in the third column. A click picks the tile (or the block).
UiRect Editor::cbListRect() const { return {2, 12, 62, H - 24}; }
UiRect Editor::cbPanelRect() const { return {66, 12, W - 124, H - 24}; }

void Editor::drawCustomBlocksList() {
    constexpr int kRowH = 18, kHead = 12;
    const UiRect rc = cbListRect();
    fillRect(r_, SDL_Rect{rc.x, rc.y, rc.w, rc.h}, 0x14182C, 235);
    skin_.text(r_, "Tiles", rc.x + 2, rc.y + 2, edlook::text(), BitmapFont::Align::Left, false);
    const std::vector<int> rows = customedit::listRows();
    const int visible = std::max(1, (rc.h - kHead) / kRowH);
    cbListTop_ = std::clamp(cbListTop_, 0, std::max(0, static_cast<int>(rows.size()) - visible));
    const int tile = cbView_.value("Tile", 0), block = cbView_.value("Block", 0);
    for (int i = 0; i < visible && cbListTop_ + i < static_cast<int>(rows.size()); ++i) {
        const int id = rows[static_cast<size_t>(cbListTop_ + i)];
        const int y = rc.y + kHead + i * kRowH;
        const bool custom = CustomBlocks::isCustom(id);
        const bool on = custom ? id - CustomBlocks::kFirst == block : id == tile;
        edlook::rowBack(r_, {rc.x, y, rc.w, kRowH}, on, false);
        skin_.text(r_, std::to_string(id), rc.x + 2, y + 5, on ? edlook::accentText() : edlook::text(), BitmapFont::Align::Left, false);
        if (!custom && id > 0) viewer_.drawTile(static_cast<uint16_t>(id), rc.x + 28, y + 1);  // the theme's own tile
        if (!viewer_.drawTilePicturePreview(id, rc.x + 45, y + 1))
            fillRect(r_, SDL_Rect{rc.x + 45, y + 1, 16, 16}, 0x22E046, 255);  // green: no picture (the original's look)
    }
}

bool Editor::customBlocksListEvent(const SDL_Event& e) {
    constexpr int kRowH = 18, kHead = 12;
    const UiRect rc = cbListRect();
    if (e.type == SDL_MOUSEMOTION) { mouseX_ = e.motion.x; mouseY_ = e.motion.y; return false; }
    if (e.type == SDL_MOUSEWHEEL) {
        if (!rc.contains(mouseX_, mouseY_)) return false;
        cbListTop_ = std::max(0, cbListTop_ - e.wheel.y * 3);
        return true;
    }
    if (e.type != SDL_MOUSEBUTTONDOWN || !rc.contains(e.button.x, e.button.y)) return false;
    const int row = cbListTop_ + (e.button.y - rc.y - kHead) / kRowH;
    const std::vector<int> rows = customedit::listRows();
    if (e.button.y < rc.y + kHead || row < 0 || row >= static_cast<int>(rows.size())) return true;
    const int id = rows[static_cast<size_t>(row)];
    if (CustomBlocks::isCustom(id)) { cbView_["Block"] = id - CustomBlocks::kFirst; customBlockChanged("Block"); }
    else { cbView_["Tile"] = id; customBlockChanged("Tile"); }
    return true;
}

// The character's head (profile::characterFace: the top 16 px of frame 0 of <Name>Small, as the avatar picker), made once.
SDL_Texture* Editor::characterHead(const std::string& name) {
    if (auto it = charHeads_.find(name); it != charHeads_.end()) return it->second;
    SDL_Texture* t = nullptr;
    const pixelart::Bitmap b = profile::characterFace(viewer_.spriteDirs(), name);
    if (b.w > 0 && !profile::blankAvatar(b)) {
        t = SDL_CreateTexture(r_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, b.w, b.h);
        if (t) {
            SDL_UpdateTexture(t, nullptr, b.px.data(), b.w * 4);
            SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
        }
    }
    return charHeads_[name] = t;
}

std::string Editor::currentCharacter() const {
    return character::normalize(getCharacter_ ? getCharacter_() : viewer_.character());
}

std::string Editor::fieldValue(const Field& f, const json& data) const {
    if (std::string cc; clearCondValue(f, data, cc) || tagValue(f, data, cc)) return cc;  // the clear condition and tag rows (virtual keys)
    if (f.key == "Creator" && profile::current().name != profile::kDefaultName)
        return profile::current().name;  // set from the profile on every save (read-only)
    if (f.key == "MVRCharacter") {  // the player's choice, not a level key
        const std::string cur = currentCharacter();
        for (const std::string& o : f.options)
            if (o.rfind(cur, 0) == 0) return o;
        return cur;
    }
    if (f.key == "MVRFacing") {  // NPC facing as the game reads it (MVRFacing, else MVRFacePlayer, else LookAt)
        const int m = static_cast<int>(npcFacingOf(data).mode);
        return m >= 0 && m < static_cast<int>(f.options.size()) ? f.options[static_cast<size_t>(m)] : std::to_string(m);
    }
    const json v = data.contains(f.key) && !data[f.key].is_null() ? data[f.key] : fieldDefault(f.key, data.is_object() ? data.value("Type", 0) : 0);
    switch (f.kind) {
        case Field::Bit: return ability::has(abilityValue(data), f.values.empty() ? 0 : f.values[0]) ? "Yes" : "No";
        case Field::Bool: return v.is_boolean() && v.get<bool>() ? "Yes" : "No";
        case Field::Text: case Field::Choice: return v.is_string() ? v.get<std::string>() : "";
        case Field::Music: return musicFieldText(f, data);
        case Field::Float: {
            char buf[32];
            SDL_snprintf(buf, sizeof buf, "%.2f", v.is_number() ? v.get<double>() : 0.0);
            return buf;
        }
        case Field::Enum: {
            const int n = f.key == "MVRAirSpins" ? viewer_.airSpinLimit() :
                          f.key == "AbilityFlag" ? abilityValue(data) : v.is_number() ? v.get<int>() : 0;
            for (size_t i = 0; i < f.options.size(); ++i)
                if ((f.values.empty() ? static_cast<int>(i) : f.values[i]) == n) return f.options[i];
            return std::to_string(n);
        }
        default: return std::to_string(v.is_number() ? v.get<int>() : 0);
    }
}

void Editor::stepField(const Field& f, json& data, int dir, bool big) {
    if (clearCondStep(f, data, dir, big) || tagStep(f, data)) return;  // the clear condition and tag rows (virtual keys)
    if (f.key == "MVRFacing") {
        // NPC facing: step from what the game shows now (setNpcFacingKeys changes the original's LookAt only when needed,
        // keeping its side and random looks).
        setNpcFacingKeys(data, static_cast<int>(npcFacingOf(data).mode) + dir);
        return;
    }
    const json v = data.contains(f.key) && !data[f.key].is_null() ? data[f.key] : fieldDefault(f.key, data.is_object() ? data.value("Type", 0) : 0);
    switch (f.kind) {
        case Field::Bit: data[f.key] = ability::toggleCard(abilityValue(data), f.values.empty() ? 0 : f.values[0]); break;  // exclusive cards
        case Field::Bool: {
            const bool on = !(v.is_boolean() && v.get<bool>());
            data[f.key] = on;
            if (on && f.key == "MVRPropeller") {
                data.erase("Winged");
                data.erase("IsEmptyShell");
            }
            if (on && (f.key == "Winged" || f.key == "IsEmptyShell")) data.erase("MVRPropeller");
            break;
        }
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
            const int cur = f.key == "MVRAirSpins" ? viewer_.airSpinLimit() :
                            f.key == "AbilityFlag" ? abilityValue(data) : v.is_number() ? v.get<int>() : 0;
            int i = 0;
            for (size_t k = 0; k < f.options.size(); ++k)
                if ((f.values.empty() ? static_cast<int>(k) : f.values[k]) == cur) i = static_cast<int>(k);
            const int n = static_cast<int>(f.options.size());
            i = ((i + dir) % n + n) % n;
            data[f.key] = f.values.empty() ? i : f.values[i];
            if (f.key == "Layer" && data[f.key] == 0) data.erase("Layer");  // Default is not stored
            if (f.key == "BackgroundTheme" && data[f.key].get<int>() < 0) data.erase("BackgroundTheme");  // "Theme's own" = key absent
            break;
        }
        case Field::Music: break;
        case Field::Choice: case Field::Text: {  // Text with options: left / right walk the suggestions
            if (f.options.empty()) break;
            std::string cur = v.is_string() ? v.get<std::string>() : "";
            if (f.key == "GameTheme") cur = pickerPair(cur, "").first;  // a twin style's listed entry (the file keeps its name until changed)
            auto it = std::find(f.options.begin(), f.options.end(), cur);
            const int n = static_cast<int>(f.options.size());
            int i = it == f.options.end() ? 0 : static_cast<int>(it - f.options.begin()) + dir;
            i = (i % n + n) % n;
            data[f.key] = f.options[i];
            break;
        }
    }
}

void Editor::editField(const Field& f, json* data, std::function<void(const std::string&)> changed) {
    if (f.key == "Creator") { toast("Creator is your profile name (set when you save)"); return; }
    if (f.key == "PixelArtID" || f.key == "PixelArtID-Talk") {  // one picture for Pixel Art, a list of frames for the rest
        openPictures(&f, data, changed, data->value("Type", 0) != 6040);
        return;
    }
    if (clearCondEdit(f, data, changed)) return;  // the clear condition rows (virtual keys)
    const std::string key = f.key;
    prompt(f.label, fieldValue(f, *data), [this, data, key, changed](const std::string& text) {
        pushUndo();
        (*data)[key] = text;
        changed(key);
    });
}

void Editor::answerPrompt(const std::string& text, bool ok) {
    if (mode_ == Mode::EnemyTemplate && tplEd_.editingText()) { tplEd_.finishTyped(text, ok, viewer_.levelData()); return; }
    if (mode_ != Mode::Prompt) return;
    promptText_ = text;
    SDL_StopTextInput();
    mode_ = promptReturn_;
    if (ok && promptDone_) {
        auto done = std::move(promptDone_);  // done() may open another prompt
        promptDone_ = nullptr;
        done(promptText_);
    }
}

void Editor::prompt(std::string label, std::string value, std::function<void(const std::string&)> done) {
    promptReturn_ = mode_ == Mode::Prompt ? promptReturn_ : mode_;
    promptLabel_ = std::move(label);
    promptText_ = std::move(value);
    promptDone_ = std::move(done);
    mode_ = Mode::Prompt;
    promptDown_ = 0;
    SDL_StartTextInput();
}

// Every editor text prompt in the kit look (game/ui/TextPromptDialog): window, field, Cancel / OK pills with their key
// badges, and the shared Back (the app turns a click on it into Esc = Cancel). Drawn over the whole UI canvas.
void Editor::drawPrompt() {
    kit::loadFonts(r_);
    kit::setPixelFont(&skin_);
    const kit::Canvas cv = kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
    const textprompt::Layout l = textprompt::layout(cv.w, cv.h);
    textprompt::View v;
    v.label = promptLabel_;
    v.text = promptText_;
    v.mouseX = static_cast<float>(promptMouseX_);
    v.mouseY = static_cast<float>(promptMouseY_);
    v.down = static_cast<textprompt::Hit>(promptDown_);
    textprompt::draw(r_, l, v);
    const kit::FRect b = kit::backRect(cv.w < 340);
    kit::backButton(r_, {b.contains(v.mouseX, v.mouseY), false, false, false}, cv.w < 340);
    kit::end(r_);
}

// F2 "live text edit": the selected Text / Message object's text, typed straight in.
void Editor::liveTextEdit() {
    json* o = objectJson(selected_);
    const char* key = o ? textKeyFor(*o) : nullptr;
    if (!key) { toast(Prompt::pick("F2: select a Text or Message object first", "Select a Text or Message object first")); return; }
    const ObjRef ref = selected_;
    const std::string k = key;
    prompt(k, o->value(k, std::string()), [this, ref, k](const std::string& text) {
        json* obj = objectJson(ref);
        if (!obj) return;
        pushUndo();
        (*obj)[k] = text;
        viewer_.objectsChanged();
    });
}

void Editor::settingsChanged(const std::string& key) {
    json& raw = viewer_.levelData();
    if (key == "MaxPage" || key == "MaxVerticalPage") {
        viewer_.resizeLevel(raw.value("MaxPage", 16), raw.value("MaxVerticalPage", 1));
        clearSelection();
        region_ = {};
        selItemCell_ = -1;
    } else if (key == "GameTheme" || key == "Theme" || key == "Title" || key == "MVRMusic" || key == "BackgroundTheme" || key == "PlayableCharacters" ||
               key == "RandomSeed") {
        // b55: a style / theme switch loads sprites and sounds on this thread: "Loading theme" is painted first
        // (only for the style / theme itself; the other keys are quick, and LoadingScope skips the frame when the last one was fast)
        std::unique_ptr<LoadingScope> wait;
        if (key == "GameTheme" || key == "Theme") wait = std::make_unique<LoadingScope>("Loading theme", true);
        viewer_.applySettings();
    } else if (key == "AbilityFlag") {
        viewer_.applyAbilities();
    }
    dirty_ = true;
}

// ---------------------------------------------------------------- object list (Ctrl+F)

void Editor::openObjectList() {
    listFilter_.clear();
    listFocus_ = listScroll_ = 0;
    mode_ = Mode::ObjectList;
    SDL_StartTextInput();
}

std::vector<Editor::ListEntry> Editor::listEntries() const {
    std::vector<ListEntry> out;
    const json& raw = const_cast<LevelViewer&>(viewer_).levelData();
    const int w = std::max(1, viewer_.level().widthTiles);
    const std::string filter = lower(listFilter_);
    auto keep = [&](ListEntry e, const std::string& group) {
        if (!filter.empty() && lower(e.name).find(filter) == std::string::npos && std::to_string(e.type).find(filter) != 0 &&
            lower(group).find(filter) == std::string::npos)
            return;
        out.push_back(std::move(e));
    };
    for (const char* group : {"MapObject", "Enemy", "EventObject", "Vehicle", "Helmet"}) {
        auto it = raw.find(group);
        if (it == raw.end() || !it->is_array()) continue;
        for (int i = 0; i < static_cast<int>(it->size()); ++i) {
            const json& o = (*it)[i];
            if (!o.is_object()) continue;
            ListEntry e;
            e.ref = {group, i};
            e.type = o.value("Type", 0);
            const PaletteEntry* p = editorEntryOf(o);
            if (p && isTrack(o)) e.type = p->type;
            if (p && p->type == kFallingLiftType) e.type = kFallingLiftType;  // #106: listed (and iconed) as the Falling Lift
            e.name = p ? p->name : "Type " + std::to_string(e.type);
            e.tx = usesTiles(group) ? o.value("X", 0) : static_cast<int>(o.value("X", 0.0)) / T;
            e.ty = usesTiles(group) ? o.value("Y", 0) : static_cast<int>(o.value("Y", 0.0) - 1) / T;
            keep(std::move(e), group);
        }
    }
    if (auto it = raw.find("Item"); it != raw.end() && it->is_array())
        for (int i = 0; i < static_cast<int>(it->size()); ++i) {
            const json& o = (*it)[i];
            if (!o.is_object()) continue;
            ListEntry e;
            e.itemIndex = i;
            e.type = o.value("Type", 0);
            const PaletteEntry* p = editorEntry(e.type);
            e.name = p ? p->name : "Item " + std::to_string(e.type);
            const int idx = o.value("Index", 0);
            e.tx = idx % w;
            e.ty = idx / w;
            keep(std::move(e), "Item");
        }
    return out;
}

void Editor::jumpTo(const ListEntry& e) {
    clearSelection();
    region_ = {};
    if (e.ref.valid()) selected_ = e.ref;
    else region_ = {e.tx, e.ty, e.tx, e.ty};  // items: their cell
    panelFocus_ = 0;
    tool_ = Tool::Select;
    camX_ = e.tx * T + T / 2 - WW() / 2.0;
    camY_ = e.ty * T + T / 2 - WH() / 2.0;
    viewer_.setCamera(camX_, camY_, false);  // centering on a found object stays inside the level
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    SDL_StopTextInput();
    mode_ = Mode::Edit;
}

namespace {
const UiRect kListRect{24, 8, W - 48, H - 16};
constexpr int kListTop = 34, kListRows = 16;
}  // namespace

void Editor::handleListEvent(const SDL_Event& e) {
    const auto entries = listEntries();
    const int n = static_cast<int>(entries.size());
    auto clampFocus = [&] {
        listFocus_ = std::clamp(listFocus_, 0, std::max(0, n - 1));
        if (listFocus_ < listScroll_) listScroll_ = listFocus_;
        if (listFocus_ >= listScroll_ + kListRows) listScroll_ = listFocus_ - kListRows + 1;
        listScroll_ = std::clamp(listScroll_, 0, std::max(0, n - kListRows));
    };
    if (e.type == SDL_TEXTINPUT) {
        if (listFilter_.size() < 32) listFilter_ += e.text.text;
        listFocus_ = listScroll_ = 0;
        return;
    }
    if (e.type == SDL_MOUSEWHEEL) {
        listScroll_ = std::clamp(listScroll_ - e.wheel.y * 3, 0, std::max(0, n - kListRows));
        return;
    }
    if (e.type == SDL_MOUSEBUTTONDOWN) {
        if (!kListRect.contains(e.button.x, e.button.y)) { SDL_StopTextInput(); mode_ = Mode::Edit; return; }
        const int row = (e.button.y - (kListRect.y + kListTop)) / kRow;
        if (e.button.y >= kListRect.y + kListTop && row >= 0 && row < kListRows && listScroll_ + row < n)
            jumpTo(entries[static_cast<size_t>(listScroll_ + row)]);
        return;
    }
    if (e.type != SDL_KEYDOWN) return;
    switch (e.key.keysym.sym) {
        case SDLK_ESCAPE: SDL_StopTextInput(); mode_ = Mode::Edit; return;
        case SDLK_BACKSPACE:
            if (!listFilter_.empty()) {
                while (!listFilter_.empty() && (static_cast<unsigned char>(listFilter_.back()) & 0xC0) == 0x80) listFilter_.pop_back();
                if (!listFilter_.empty()) listFilter_.pop_back();  // a whole UTF-8 character: continuation bytes, then the lead
            }
            listFocus_ = listScroll_ = 0;
            return;
        case SDLK_UP: --listFocus_; break;
        case SDLK_DOWN: ++listFocus_; break;
        case SDLK_PAGEUP: listFocus_ -= kListRows; break;
        case SDLK_PAGEDOWN: listFocus_ += kListRows; break;
        case SDLK_RETURN: case SDLK_KP_ENTER:
            if (listFocus_ >= 0 && listFocus_ < n) jumpTo(entries[static_cast<size_t>(listFocus_)]);
            return;
        default: return;
    }
    clampFocus();
}

void Editor::drawObjectList() {
    const auto entries = listEntries();
    const UiRect rc = kListRect;
    edlook::window(r_, skin_, rc, "Object list (" + std::to_string(entries.size()) + ")");
    skin_.text(r_, "Find: " + listFilter_ + ((ticks_ / 20) % 2 ? "_" : " "), rc.x + 10, rc.y + 18, edlook::text(), BitmapFont::Align::Left, false);
    for (int i = 0; i < kListRows && listScroll_ + i < static_cast<int>(entries.size()); ++i) {
        const ListEntry& e = entries[static_cast<size_t>(listScroll_ + i)];
        const int y = rc.y + kListTop + i * kRow;
        const bool f = listScroll_ + i == listFocus_;
        if (f) fillRect(r_, {rc.x + 4, y - 1, rc.w - 20, kRow}, L().hover);
        const PaletteEntry* p = paletteEntry(e.type);
        if (p) drawIcon(p->icon, rc.x + 8, y, 9);
        skin_.text(r_, e.name, rc.x + 20, y, f ? edlook::focus() : edlook::text(), BitmapFont::Align::Left, false);
        skin_.text(r_, std::to_string(e.tx) + "," + std::to_string(e.ty), rc.x + rc.w - 18, y, edlook::textDim(),
                   BitmapFont::Align::Right, false);
    }
    skin_.scrollbar(r_, {rc.x + rc.w - 14, rc.y + kListTop, 10, kListRows * kRow}, listScroll_, kListRows,
                    static_cast<int>(entries.size()));
    skin_.text(r_, Prompt::pick("Type to search   Enter: go to it   Esc: close", "{MOVE} choose   {OK} go to it   {BACK} close"), rc.x + rc.w / 2, rc.y + rc.h - 12,
               edlook::textDim(), BitmapFont::Align::Center, false);
}

// ---------------------------------------------------------------- Manage (templates, pixel art, game themes)

// The original's "Manage CustomEnemy Template / PixelArt / GameThemes" dialogs (ours): lists the level's custom enemy templates
// ("CustomEnemyTemplate") and pixel art ("Texture": ID, Width, Height, DataType, Data) and the game themes. Enter on a template
// opens the template editor (EditorEnemyTemplate.cpp: fields, live preview, one undo step on Save); "New enemy template..." makes
// one with the first free ID ("Enemy1", ...); Enter on a picture opens the pixel art editor; Del removes a template or picture;
// the game themes list sets the stage's style.
std::vector<Editor::ManageRow> Editor::manageRows() const {
    std::vector<ManageRow> rows;
    const json& raw = const_cast<LevelViewer&>(viewer_).levelData();
    if (auto it = raw.find("CustomEnemyTemplate"); it != raw.end() && it->is_array())
        for (int i = 0; i < static_cast<int>(it->size()); ++i) {
            const json& t = (*it)[i];
            const std::string id = t.is_object() && t.contains("ID") ? t["ID"].dump() : std::to_string(i);
            rows.push_back({"Enemy template " + id, t.is_object() ? t.value("BehaviorPreset", json(0)).dump() : "", 0, i});
        }
    rows.push_back({"New enemy template...", "", 4, -1});
    rows.push_back({"Pictures...", "thumbnails and My pictures", 5, -1});
    if (auto it = raw.find("Texture"); it != raw.end() && it->is_array())
        for (int i = 0; i < static_cast<int>(it->size()); ++i) {
            const json& t = (*it)[i];
            const std::string id = t.is_object() && t.contains("ID") ? t["ID"].dump() : std::to_string(i);
            const std::string size = t.is_object() ? std::to_string(t.value("Width", 0)) + "x" + std::to_string(t.value("Height", 0)) : "";
            rows.push_back({"Pixel art " + id, size, 1, i});
        }
    rows.push_back({"New pixel art...", "", 3, -1});
    const std::string cur = pickerPair(raw.value("GameTheme", std::string()), "").first;  // a DEMO2 pack / SML1GB level: its official entry
    int i = 0;
    for (const std::string& s : viewer_.styleNames())
        rows.push_back({"Game theme: " + s, s == cur || (cur.empty() && s == "SMB") ? "(this stage)" : "", 2, i++});
    return rows;
}

// The Manage window's list geometry (kit look, docs/modals.md), shared by drawing and clicks: header strip, rows, footer.
namespace {
constexpr int kManageHead = 18, kManageFoot = 16, kManageRowH = 14;
struct ManageGeo {
    UiRect win, list;
    int visible = 0, first = 0;
};
ManageGeo manageGeo(const UiRect& win, int focus, int n) {
    ManageGeo g;
    g.win = win;
    g.list = {win.x + 6, win.y + kManageHead + 4, win.w - 12, win.h - kManageHead - kManageFoot - 8};
    g.visible = std::max(1, g.list.h / kManageRowH);
    g.first = std::clamp(focus - g.visible / 2, 0, std::max(0, n - g.visible));
    return g;
}
}  // namespace

void Editor::handleManageEvent(const SDL_Event& e) {
    const auto rows = manageRows();
    const int n = static_cast<int>(rows.size());
    auto activate = [&](int i) {
        if (i < 0 || i >= n) return;
        const ManageRow& row = rows[static_cast<size_t>(i)];
        if (row.kind == 1) { openPixelArt(row.index); return; }
        if (row.kind == 3) { openPixelArt(-1); return; }
        if (row.kind == 5) { openPictures(nullptr, nullptr, {}, false); return; }
        if (row.kind == 0) { openEnemyTemplate(row.index); return; }
        if (row.kind == 4) { openEnemyTemplate(-1); return; }
        pushUndo();
        viewer_.levelData()["GameTheme"] = viewer_.styleNames()[static_cast<size_t>(row.index)];
        settingsChanged("GameTheme");
        toast("Style: " + viewer_.styleNames()[static_cast<size_t>(row.index)]);
    };
    const ManageGeo g = manageGeo(settingsRect(), manageFocus_, n);
    if (e.type == SDL_MOUSEMOTION) { mouseX_ = e.motion.x; mouseY_ = e.motion.y; return; }
    if (e.type == SDL_MOUSEWHEEL) {  // the wheel moves the focus (the list follows it)
        if (e.wheel.y != 0 && n) manageFocus_ = std::clamp(manageFocus_ + (e.wheel.y > 0 ? -1 : 1), 0, n - 1);
        return;
    }
    if (e.type == SDL_MOUSEBUTTONDOWN) {  // mouse and touch: a row opens, outside the window closes
        const int mx = e.button.x, my = e.button.y;
        if (!settingsRect().contains(mx, my)) { mode_ = Mode::Edit; return; }
        if (g.list.contains(mx, my)) {
            const int i = g.first + (my - g.list.y) / kManageRowH;
            if (i < n && i < g.first + g.visible) { manageFocus_ = i; activate(i); }
        }
        return;
    }
    if (e.type != SDL_KEYDOWN) return;
    switch (e.key.keysym.sym) {
        case SDLK_ESCAPE: case SDLK_x: mode_ = Mode::Edit; return;
        case SDLK_UP: manageFocus_ = n ? (manageFocus_ + n - 1) % n : 0; return;
        case SDLK_n: openPixelArt(-1); return;
        case SDLK_t: openEnemyTemplate(-1); return;
        case SDLK_DOWN: manageFocus_ = n ? (manageFocus_ + 1) % n : 0; return;
        case SDLK_DELETE: {
            if (manageFocus_ >= n) return;
            const ManageRow& row = rows[static_cast<size_t>(manageFocus_)];
            if (row.kind >= 2) return;
            pushUndo();
            json& list = viewer_.levelData()[row.kind == 0 ? "CustomEnemyTemplate" : "Texture"];
            list.erase(static_cast<size_t>(row.index));
            if (list.empty()) list = nullptr;
            viewer_.objectsChanged();
            toast("Removed " + row.label);
            manageFocus_ = std::max(0, manageFocus_ - 1);
            return;
        }
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_z: case SDLK_SPACE: activate(manageFocus_); return;
        default: return;
    }
}

// The Esc menu's rows (menu_ rects, UI units inside the 416x240 menu area; the clicks use the same rects): the kit list
// in the modern layout, the original's centred pixel buttons in the Classic one.
void Editor::layoutEscMenu() {
    menu_.items.clear();  // the rows follow the layout: the Classic menu keeps its old labels and has no Preferences
    for (const EscRow& row : kEscRows)
        if (modern() || row.classic) menu_.add(lang::pixelSafe(lang::tr(modern() ? row.label : row.classic)));  // the ASCII pixel font
    if (!modern()) { menu_.layoutCentered(skin_.font(), W / 2, 52, 12, 6); return; }
    const int n = static_cast<int>(std::size(kEscRows));
    const int listH = n * (kEscRowH + kEscGap) - kEscGap;
    menu_.layout((W - kEscW) / 2, (H - listH + kEscHead) / 2, kEscW, kEscRowH, kEscGap);
}

// The Esc menu in the kit (Beta 6): a window with a header strip, one row per command with its icon and key, the
// focused row in the focus ring, at the editor's own size (beginScaled(uiScale): UI units = kit units).
void Editor::drawEscMenuKit() {
    const ScreenLayout& s = screenLayout();
    kit::loadFonts(r_);
    kit::setPixelFont(&skin_);
    kit::beginScaled(r_, static_cast<float>(s.uiScale));
    const kit::Look& K = kit::look();
    constexpr float kTxt = 6.0f, kTiny = 5.0f;
    const float ox = static_cast<float>(s.menuX), oy = static_cast<float>(s.menuY);
    const UiRect b = menu_.bounds();
    const kit::FRect win{ox + b.x - 6, oy + b.y - kEscHead - 4, b.w + 12.0f, b.h + kEscHead + 10.0f};
    kit::window(r_, win);
    kit::headerStrip(r_, {win.x, win.y, win.w, static_cast<float>(kEscHead)});
    kit::icon(r_, kit::Icon::Pencil, win.x + 10, win.y + kEscHead / 2.0f, 8, K.accent, true);
    kit::textMid(r_, "Editor", win.x + 18, win.y, static_cast<float>(kEscHead), 7, K.text, kit::Align::Left, kit::Weight::Bold);
    for (size_t i = 0; i < menu_.items.size() && i < std::size(kEscRows); ++i) {
        const UiRect& it = menu_.items[i].rect;
        const kit::FRect rc{ox + it.x, oy + it.y, static_cast<float>(it.w), static_cast<float>(it.h)};
        const bool f = static_cast<int>(i) == menu_.focus();
        kit::propRow(r_, anim::id("escmenu.row", static_cast<uint32_t>(i) + 1), rc, {false, false, f, false});  // (the mouse moves the focus)
        kit::icon(r_, kEscRows[i].icon, rc.x + 8, rc.cy(), 7, f ? K.accent : K.icon, f);
        kit::textMid(r_, lang::tr(kEscRows[i].label), rc.x + 17, rc.y, rc.h, kTxt, f ? K.textBright : K.text, kit::Align::Left, kit::Weight::Bold);
        if (kEscRows[i].key[0] && !PadPrompts::active)
            kit::textMid(r_, kEscRows[i].key, rc.r() - 5, rc.y, rc.h, kTiny, K.textDim, kit::Align::Right);
    }
    kit::end(r_);
}

void Editor::drawManage() {
    // Kit look (Anthony: "fix these menus too"): window + header strip, one row per entry with its Phosphor icon, the
    // focused row in a focus ring, hover wash, the keys in a footer kept inside the window.
    const auto rows = manageRows();
    const int n = static_cast<int>(rows.size());
    const ManageGeo g = manageGeo(settingsRect(), manageFocus_, n);
    kit::loadFonts(r_);
    kit::setPixelFont(&skin_);
    SDL_Rect area;  // the menu area, as the clicks are: kit::beginScaled drops that viewport
    SDL_RenderGetViewport(r_, &area);
    kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
    SDL_RenderSetViewport(r_, &area);
    const kit::Look& K = kit::look();
    auto F = [](const UiRect& u) { return kit::FRect{static_cast<float>(u.x), static_cast<float>(u.y), static_cast<float>(u.w), static_cast<float>(u.h)}; };
    constexpr float kTxt = 6.0f, kTiny = 5.0f;
    const kit::FRect win = F(g.win);
    kit::scrim(r_, 0.35f);
    kit::window(r_, win);
    kit::headerStrip(r_, {win.x, win.y, win.w, static_cast<float>(kManageHead)});
    kit::icon(r_, kit::Icon::Squares, win.x + 10, win.y + kManageHead / 2.0f, 8, K.accent, true);
    kit::textMid(r_, "Manage", win.x + 18, win.y, static_cast<float>(kManageHead), 7, K.text, kit::Align::Left, kit::Weight::Bold);
    kit::textMid(r_, "templates, pixel art, style", win.r() - 6, win.y, static_cast<float>(kManageHead), kTiny, K.textDim, kit::Align::Right);
    for (int i = 0; i < g.visible && g.first + i < n; ++i) {
        const int idx = g.first + i;
        const ManageRow& row = rows[static_cast<size_t>(idx)];
        const kit::FRect rc{static_cast<float>(g.list.x), static_cast<float>(g.list.y + i * kManageRowH), static_cast<float>(g.list.w), static_cast<float>(kManageRowH - 1)};
        const bool f = idx == manageFocus_;
        const bool hov = rc.contains(static_cast<float>(mouseX_), static_cast<float>(mouseY_));
        kit::propRow(r_, anim::id("manage.row", static_cast<uint32_t>(i) + 1), rc, {hov, false, f, false});
        const kit::Icon ic = row.kind == 0 ? kit::Icon::Stomp : row.kind == 1 || row.kind == 5 ? kit::Icon::Picture : row.kind == 2 ? kit::Icon::Palette : kit::Icon::Plus;
        const bool isNew = row.kind == 3 || row.kind == 4;
        kit::icon(r_, ic, rc.x + 7, rc.cy(), 7, isNew || f ? K.accent : K.icon, f);
        const float dw = row.detail.empty() ? 0.0f : kit::textW(row.detail, kTiny) + 6;
        kit::textMid(r_, kit::fit(row.label, kTxt, rc.w - 18 - dw, kit::Weight::Bold), rc.x + 15, rc.y, rc.h, kTxt, f ? K.textBright : K.text, kit::Align::Left, kit::Weight::Bold);
        if (!row.detail.empty()) kit::textMid(r_, row.detail, rc.r() - 4, rc.y, rc.h, kTiny, K.textDim, kit::Align::Right);
    }
    pane::scrollbar(r_, {win.r() - 4, static_cast<float>(g.list.y), 2, static_cast<float>(g.list.h)}, static_cast<float>(g.first),
                    static_cast<float>(g.visible), static_cast<float>(n), false);
    const kit::FRect foot{win.x, win.b() - kManageFoot, win.w, static_cast<float>(kManageFoot)};
    kit::divider(r_, foot.x, foot.y, foot.w);
    kit::textMid(r_, kit::fit(Prompt::pick("Click: edit  N: art  T: enemy", "{OK} edit    {BACK} close"), kTiny, foot.w - 12), foot.cx(), foot.y, foot.h,
                 kTiny, K.textDim, kit::Align::Center);
    kit::end(r_);
    // The shared Back on the whole canvas (the app turns a click on it into Esc = close).
    SDL_RenderGetViewport(r_, &area);
    const kit::Canvas cv = kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
    const kit::FRect back = kit::backRect(cv.w < 340);
    kit::backButton(r_, {back.contains(static_cast<float>(mouseX_), static_cast<float>(mouseY_)), false, false, false}, cv.w < 340);
    kit::end(r_);
}

// Pixel art editor (ours, game/editor/PixelArtEditor.cpp). Opening it changes nothing; Save writes the picture into the
// level's Texture list (same ZippedBase64 encoding the loader reads) as one undo step. Esc leaves without saving.
void Editor::openPixelArt(int index) {
    const json& raw = viewer_.levelData();
    static const json none;
    const json& textures = raw.contains("Texture") ? raw["Texture"] : none;
    if (!pixelArt_.open(textures, index)) { toast("That picture cannot be read"); return; }
    mode_ = Mode::PixelArt;
}

bool Editor::padPopup(int button, bool down) {
    using namespace PadButton;
    auto send = [&](SDL_Keycode k, int mod) {  // a key the pop-up reads, with its modifier
        SDL_Event e{};
        e.type = SDL_KEYDOWN;
        e.key.state = SDL_PRESSED;
        e.key.keysym.sym = k;
        e.key.keysym.mod = static_cast<Uint16>(mod);
        const SDL_Keymod old = SDL_GetModState();
        SDL_SetModState(static_cast<SDL_Keymod>(mod));
        handleEvent(e);
        SDL_SetModState(old);
        return true;
    };
    switch (mode_) {
        case Mode::PixelArt: pixelArtResult(pixelArt_.pad(button, down)); return true;
        case Mode::EnemyTemplate:  // Start saves; X / Y try stomp / play; LB / RB move Mario; LT reset, RT draw picture; X on...
            if (tplEd_.editingText() || !down) return false;
            switch (button) {
                case Start: return send(SDLK_s, KMOD_CTRL);
                case X: return send(SDLK_1, 0);
                case Y: return send(SDLK_p, 0);
                case LeftShoulder: return send(SDLK_LEFTBRACKET, 0);
                case RightShoulder: return send(SDLK_RIGHTBRACKET, 0);
                case LeftTrigger: return send(SDLK_r, 0);
                case RightTrigger: return send(SDLK_d, 0);
                case LeftStick: return send(SDLK_DELETE, 0);  // unset the row
                default: return false;
            }
        case Mode::Costume:  // LB / RB switch pick / pool (Tab), X ticks (Space)
            if (!down) return false;
            if (button == LeftShoulder || button == RightShoulder) return send(SDLK_TAB, 0);
            if (button == X) return send(SDLK_SPACE, 0);
            return false;
        case Mode::Pictures:  // LB / RB the two lists, X keeps, Y takes the last frame out, Start done
            if (!down) return false;
            switch (button) {
                case LeftShoulder: case RightShoulder: return send(SDLK_TAB, 0);
                case X: return send(SDLK_f, 0);
                case Y: return send(SDLK_BACKSPACE, 0);
                case Start: return send(SDLK_s, 0);
                default: return false;
            }
        case Mode::Music:  // X preview; Y hear the loop seam; LB / RB loop start, LT / RT loop end; RS save the loop
            if (!down) return false;
            switch (button) {
                case X: return send(SDLK_SPACE, 0);
                case Y: return send(SDLK_t, 0);
                case LeftShoulder: return send(SDLK_LEFTBRACKET, 0);
                case RightShoulder: return send(SDLK_RIGHTBRACKET, 0);
                case LeftTrigger: return send(SDLK_COMMA, 0);
                case RightTrigger: return send(SDLK_PERIOD, 0);
                case RightStick: return send(SDLK_s, 0);
                default: return false;
            }
        default: return false;
    }
}

void Editor::handlePixelArtEvent(const SDL_Event& e) { pixelArtResult(pixelArt_.handleEvent(e)); }

void Editor::pixelArtResult(PixelArtEditor::Result r) {
    switch (r) {
        case PixelArtEditor::Result::Save: commitPixelArt(); break;
        case PixelArtEditor::Result::Cancel:
            mode_ = pixelReturn_;
            pixelReturn_ = Mode::Manage;
            toast("Pixel art not saved");
            break;
        case PixelArtEditor::Result::None: break;
    }
}

void Editor::commitPixelArt() {
    pushUndo();
    json& list = viewer_.levelData()["Texture"];
    if (!list.is_array()) list = json::array();
    const json entry = pixelArt_.entry();
    const int index = pixelArt_.index();
    if (index >= 0 && index < static_cast<int>(list.size())) list[static_cast<size_t>(index)] = entry;
    else list.push_back(entry);
    viewer_.objectsChanged();
    toast("Saved pixel art " + pixelArt_.id());
    if (pixelReturn_ == Mode::EnemyTemplate) tplEd_.pictureSaved(viewer_.levelData(), pixelArt_.id(), pixelFromNew_);
    mode_ = pixelReturn_;
    pixelReturn_ = Mode::Manage;
}

void Editor::drawPixelArt() {
    PixelArtEditor::setLayoutWidth(std::min(416, screenLayout().uiW));  // the 3DS's 400 / 320 screens fit (design pass)
    pixelArt_.draw(r_, skin_);
}

// ---------------------------------------------------------------- events

// First row shown when a panel has more rows than fit (ours): the list follows the focused row, keeping one row below
// it in view so a click on the last visible row (or the wheel) scrolls on.
int Editor::panelFirstRow(int count, int focus, UiRect rc) {
    const int visible = std::max(1, (rc.h - 16) / kRow);
    return std::clamp(focus - visible + 2, 0, std::max(0, count - visible));
}

namespace {
constexpr float kPanelTxt = 6.0f;  // the modern field panel's text size (the Properties panel's)
// The modern field panel's row in menu-area units (drawPanel and handlePanelEvent share it): rc minus its margins.
kit::FRect panelRow(const UiRect& rc, int y, int rowH) {
    return {rc.x + 3.0f, static_cast<float>(y), rc.w - 9.0f, static_cast<float>(rowH - 1)};
}
// Where a steppable row's "<" sits (its centre x), from the value's drawn width; ">" is always at row.r() - 4.5.
float panelLeftArrowX(const kit::FRect& row, const std::string& value, bool steps) {
    const float valR = row.r() - (steps ? 9.0f : 4.0f);
    const float valW = std::min(row.w * 0.5f, kit::textW(value, kPanelTxt) + 1);
    return valR - valW - 5;
}
}  // namespace

bool Editor::handlePanelEvent(const SDL_Event& e, const std::vector<Field>& fields, json& data, int& focus, UiRect rc,
                              const std::function<void(const std::string&)>& changed, bool kitRows) {
    if (kitRows && e.type == SDL_MOUSEMOTION) { mouseX_ = e.motion.x; mouseY_ = e.motion.y; }  // the modern rows' hover (menu-area units)
    if (fields.empty()) return false;
    focus = std::clamp(focus, 0, static_cast<int>(fields.size()) - 1);
    const int top = rc.y + 16;
    if (e.type == SDL_MOUSEWHEEL) {
        focus = std::clamp(focus - e.wheel.y * 3, 0, static_cast<int>(fields.size()) - 1);
        return true;
    }
    if (e.type == SDL_MOUSEBUTTONDOWN && rc.contains(e.button.x, e.button.y)) {
        const int shownFirst = panelFirstRow(static_cast<int>(fields.size()), focus, rc);  // as drawn (before the focus moves)
        const int row = shownFirst + (e.button.y - top) / kRow;
        if (e.button.y < top || row >= static_cast<int>(fields.size())) return true;
        focus = row;
        const Field& f = fields[static_cast<size_t>(row)];
        if (f.kind == Field::Music) { openMusicPicker(f, &data, changed); return true; }
        if (f.kind == Field::Text && !(e.button.button == SDL_BUTTON_RIGHT && !f.options.empty())) {
            editField(f, &data, changed);
            return true;
        }
        // Click the left half of the value to go down, the right half (or right-click: down) to go up.
        int dir = e.button.x < rc.x + rc.w - 30 ? -1 : 1;
        if (kitRows && modern()) {  // the kit rows (not the object popover / property grid, drawn differently): "<" and everything left of it steps down, the value and ">" step up (b6-polish3 review)
            const kit::FRect r = panelRow(rc, top + (row - shownFirst) * kRow, kRow);
            const bool steps = (f.kind != Field::Text && f.kind != Field::Music) || !f.options.empty();
            dir = static_cast<float>(e.button.x) < panelLeftArrowX(r, fieldValue(f, data), steps) + 4.0f ? -1 : 1;
        }
        if (f.kind == Field::Bool || f.kind == Field::Bit || f.kind == Field::Text) dir = 1;
        else if (e.button.button == SDL_BUTTON_RIGHT) dir = -1;
        undoWhat_ = "Change " + f.label;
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
            if ((f.kind == Field::Text && f.options.empty()) || f.kind == Field::Music) return true;
            pushUndo();
            stepField(f, data, e.key.keysym.sym == SDLK_LEFT ? -1 : 1, big);
            changed(f.key);
            return true;
        }
        case SDLK_RETURN: case SDLK_KP_ENTER: {
            const Field& f = fields[static_cast<size_t>(focus)];
            if (f.kind == Field::Music) openMusicPicker(f, &data, changed);
            else if (f.kind == Field::Text) editField(f, &data, changed);
            else { pushUndo(); stepField(f, data, 1, false); changed(f.key); }
            return true;
        }
        default: return false;
    }
}

void Editor::handleEvent(const SDL_Event& event) {
    const EditorRuler ruler(r_, screenLayout().uiScale, modern() ? screenLayout().editorTextScale : 0.0f);  // measures like the drawing
    SDL_Event e = event;  // mouse in UI units; pop-ups get it relative to the menu area
    if (fxTicks_ > 0 && (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN)) fxTicks_ = 0;  // any input skips the sweep
    if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN) hoverSince_ = ticks_;  // the hover bubble waits for a rest
    switch (e.type) {  // background theme pictures wait for a quiet moment: any input restarts the wait
        case SDL_KEYDOWN: case SDL_KEYUP: case SDL_TEXTINPUT: case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: case SDL_MOUSEWHEEL:
        case SDL_MOUSEMOTION: case SDL_FINGERDOWN: case SDL_FINGERUP: case SDL_FINGERMOTION: case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP: case SDL_CONTROLLERAXISMOTION:
            bgIdle_ = 0;
            break;
        default: break;
    }
    if (mode_ != Mode::Edit && mode_ != Mode::Playtest && mode_ != Mode::Theme && mode_ != Mode::Prompt &&
        !(mode_ == Mode::Costume && modern())) {  // the Theme menu, the kit prompt and the kit costume picker use the whole canvas
        const ScreenLayout& s = screenLayout();
        if (e.type == SDL_MOUSEMOTION) { e.motion.x -= s.menuX; e.motion.y -= s.menuY; }
        if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) { e.button.x -= s.menuX; e.button.y -= s.menuY; }
    }
    if (fx_.blocksInput() && (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN)) return;  // covered by a fade
    if (ask_.open && !modern()) { handleHomeAsk(e); return; }  // the classic layout asks in the same box
    const SDL_Keycode key = e.type == SDL_KEYDOWN ? e.key.keysym.sym : 0;
    const bool ctrl = (SDL_GetModState() & KMOD_CTRL) != 0, shift = (SDL_GetModState() & KMOD_SHIFT) != 0;

    switch (mode_) {
        case Mode::Playtest:
            if (botBusy()) {  // the bot drives: no keys reach the game; the Stop button, F5 and Esc end it
                if (e.type == SDL_MOUSEMOTION) { mouseX_ = e.motion.x; mouseY_ = e.motion.y; }
                else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT && botStopRect().contains(e.button.x, e.button.y)) botStop();
                else if (e.type == SDL_KEYDOWN && !e.key.repeat && (key == SDLK_F5 || key == SDLK_ESCAPE)) botStop();
                return;
            }
            if (e.type == SDL_KEYDOWN && !e.key.repeat && (key == SDLK_F5 || key == SDLK_ESCAPE)) {
                endPlaytest(15);
                return;
            }
            viewer_.handleEvent(e);
            return;

        case Mode::Prompt:
            if (e.type == SDL_TEXTINPUT) {
                if (promptText_.size() < 256) promptText_ += e.text.text;
            } else if (e.type == SDL_KEYDOWN) {
                if (key == SDLK_BACKSPACE && !promptText_.empty()) {
                    while (!promptText_.empty() && (static_cast<unsigned char>(promptText_.back()) & 0xC0) == 0x80) promptText_.pop_back();
                    if (!promptText_.empty()) promptText_.pop_back();  // a whole UTF-8 character: continuation bytes, then the lead
                } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE) {
                    answerPrompt(std::string(promptText_), key != SDLK_ESCAPE);  // the keys are the buttons' badges
                }
            } else if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
                // The kit prompt's real OK / Cancel buttons (mouse, and touch: SDL turns taps into mouse events). A button
                // acts on release over it, so the release never falls through to the editor under the closed prompt.
                const bool motion = e.type == SDL_MOUSEMOTION;
                promptMouseX_ = motion ? e.motion.x : e.button.x;
                promptMouseY_ = motion ? e.motion.y : e.button.y;
                if (motion || (e.button.button != SDL_BUTTON_LEFT)) return;
                const textprompt::Layout l = textprompt::layout(static_cast<float>(uiW()), static_cast<float>(uiH()));
                const textprompt::Hit h = textprompt::hit(l, static_cast<float>(promptMouseX_), static_cast<float>(promptMouseY_));
                if (e.type == SDL_MOUSEBUTTONDOWN) {
                    promptDown_ = static_cast<int>(h);
                    if (h == textprompt::Hit::Field) SDL_StartTextInput();  // a tap on the field brings the system keyboard back
                    return;
                }
                const int downOn = promptDown_;  // a release counts only on the button the press started on
                promptDown_ = 0;
                if (h == textprompt::Hit::Ok && downOn == static_cast<int>(h)) answerPrompt(std::string(promptText_), true);
                else if (h == textprompt::Hit::Cancel && downOn == static_cast<int>(h)) answerPrompt(std::string(promptText_), false);
            }
            return;

        case Mode::ObjectList: handleListEvent(e); return;
        case Mode::Costume: if (modern()) handleCostumeKit(e); else handleCostumeEvent(e); return;
        case Mode::Manage: handleManageEvent(e); return;
        case Mode::PixelArt: handlePixelArtEvent(e); return;
        case Mode::EnemyTemplate: handleEnemyTemplateEvent(e); return;
        case Mode::Music: handleMusicEvent(e); return;
        case Mode::Pictures: handlePicturesEvent(e); return;
        case Mode::Theme: handleThemeEvent(e); return;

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
            // "Level bot": the pad's way to the bot panel; "Preferences" opens File > Preferences (modernCommand)
            menuFrom_ = 0;  // Preferences from here drops down under File
            if (const EscRow* row = escRowAt(menu_.focus(), !modern()); row && row->id[0]) modernCommand(row->id);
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
                case StageSelectScreen::Action::Play: {
                    const size_t pickIndex = static_cast<size_t>(openList_.selected());
                    mode_ = Mode::Edit;
                    if (pickIndex >= viewer_.levelCount() || !LevelViewer::canOpen(viewer_.levelPath(pickIndex))) {  // b6-polish3
                        toast(LevelViewer::openErrorText(pickIndex < viewer_.levelCount() ? viewer_.levelPath(pickIndex) : std::string()));
                        break;
                    }
                    askLeave([this, pickIndex] {
                        viewer_.openLevel(pickIndex);
                        open();
                    });
                }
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
                             [this](const std::string& k) { settingsChanged(k); }, true);
            return;
        }

        case Mode::ThemeSettings: {  // the player's own copy of a style (EditorThemeSettings.cpp)
            if (e.type == SDL_KEYDOWN && key == SDLK_ESCAPE) { mode_ = Mode::Edit; return; }
            if (e.type == SDL_MOUSEBUTTONDOWN && !settingsRect().contains(e.button.x, e.button.y)) { mode_ = Mode::Edit; return; }
            handlePanelEvent(e, themeSettingsFields(), ts_.view, ts_.focus, settingsRect(),
                             [this](const std::string& k) { themeSettingsChanged(k); }, true);
            return;
        }

        case Mode::CustomBlocks: {  // the Custom blocks panel (same field panel as Stage settings)
            if (e.type == SDL_KEYDOWN && key == SDLK_ESCAPE) { mode_ = Mode::Edit; return; }
            if (customBlocksListEvent(e)) return;
            if (e.type == SDL_MOUSEBUTTONDOWN && !cbPanelRect().contains(e.button.x, e.button.y)) { mode_ = Mode::Edit; return; }
            handlePanelEvent(e, customBlockFields(), cbView_, cbFocus_, cbPanelRect(),
                             [this](const std::string& k) { customBlockChanged(k); }, true);
            return;
        }

        case Mode::Edit: break;
    }

    // ---- Edit mode ----
    if (keysOpen_) {  // the F1 cheat sheet: arrows / PgUp / PgDn / wheel scroll it (when taller than the window), else close
        if (e.type == SDL_MOUSEWHEEL) { keysScroll_ = std::clamp(keysScroll_ - e.wheel.y * 22, 0, keysMaxScroll_); return; }
        if (e.type == SDL_KEYDOWN) {
            const SDL_Keycode k = e.key.keysym.sym;
            const int step = k == SDLK_UP || k == SDLK_DOWN ? 11 : k == SDLK_PAGEUP || k == SDLK_PAGEDOWN ? 110 : 0;
            if (step && keysMaxScroll_ > 0) {
                keysScroll_ = std::clamp(keysScroll_ + (k == SDLK_UP || k == SDLK_PAGEUP ? -step : step), 0, keysMaxScroll_);
                return;
            }
        }
        if (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN) { keysOpen_ = false; keysScroll_ = 0; }
        if (e.type == SDL_MOUSEMOTION) { mouseX_ = e.motion.x; mouseY_ = e.motion.y; }
        return;
    }
    if (ctx_.open && handleContextEvent(e)) return;
    if (paletteDrag_) {  // a palette icon dragged out of the panel: drop it where the mouse lets go
        if (e.type == SDL_MOUSEMOTION) { mouseX_ = e.motion.x; mouseY_ = e.motion.y; return; }
        if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
            paletteDrag_ = false;
            const int toBar = dragType_;
            dragType_ = 0;  // (handleShellEvent never sees this release)
            if (modern() && hotbarOn_ && toBar)
                for (int i = 0; i < hotbar_.shown(); ++i)
                    if (hotbarSlotRect(i).contains(e.button.x, e.button.y)) {
                        hotbar_.put(i, toBar);
                        playSE("MenuTak");  // it slots in
                        saveUiPrefs();
                        return;
                    }
            int wx, wy;
            const bool moved = std::abs(e.button.x - dragFromX_) > 4 || std::abs(e.button.y - dragFromY_) > 4;
            if (moved && worldAt(e.button.x, e.button.y, wx, wy)) dropOnto(wx, wy);
            return;
        }
    }
    if (modern() && handleShellEvent(e)) return;
    if (e.type == SDL_KEYDOWN && !e.key.repeat) {
        if (ctrl) {
            switch (key) {
                case SDLK_z: if (shift) redo(); else undo(); return;  // Ctrl+Shift+Z redoes too
                case SDLK_y: redo(); return;
                case SDLK_a: selectAll(); return;
                case SDLK_TAB: nextStage(shift ? -1 : 1); return;
                case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4: case SDLK_5: case SDLK_6: case SDLK_7: case SDLK_8:
                case SDLK_9: armRecent(static_cast<int>(key - SDLK_1)); return;
                case SDLK_c: copySelection(false); return;
                case SDLK_x: pushUndo(); copySelection(true); return;
                case SDLK_v: pasteHere(); return;
                case SDLK_n: command("new"); return;
                case SDLK_o: command("open"); return;
                case SDLK_s: save(shift); return;
                case SDLK_F5: togglePlaytest(true); return;
                case SDLK_h: stageTool("tool:replace"); return;
                case SDLK_f: openObjectList(); return;
                case SDLK_t: openThemeMenu(); return;
                case SDLK_0: case SDLK_KP_0: setZoom(100); return;
                // Ctrl +/- zoom the level in both layouts (Anthony 2026-12-02: the editor kept showing Large; Ctrl +
                // changed the saved UI size). The UI size changes only from View > UI size.
                case SDLK_EQUALS: case SDLK_PLUS: case SDLK_KP_PLUS: zoomStep(1); return;
                case SDLK_MINUS: case SDLK_KP_MINUS: zoomStep(-1); return;
                default: break;
            }
        }
        // Arrow keys belong to the property panel while the mouse is over it.
        if (selected_.valid() && (!modern() || dock_->visible(dock::Panel::Properties)) && propertyRect().contains(mouseX_, mouseY_))
            if (json* o = objectJson(selected_))
                if (handlePanelEvent(e, objectFields(*o), *o, panelFocus_, propertyRect(),
                                     [this](const std::string&) { viewer_.objectsChanged(); }))
                    return;
        switch (key) {
            case SDLK_F5: togglePlaytest(false); return;  // original: F5, Space or double-click
            case SDLK_SPACE: spaceHeld_ = true; spacePanned_ = false; return;  // plays on release unless Space+drag panned
            case SDLK_F1: keysOpen_ = true; return;
            case SDLK_t: openThemeMenu(); return;  // the theme picker panel (Ctrl+T too)
            case SDLK_SLASH:  // ? : the cheat sheet; / : the palette search (ours)
                if (shift) keysOpen_ = true;
                else if (modern()) {  // the ribbon's search box (and the Palette panel's, which shares it)
                    searching_ = true;
                    skipSlash_ = true;
                    if (tab_ < 3) tab_ = 3;
                    SDL_StartTextInput();
                }
                return;
            case SDLK_QUESTION: keysOpen_ = true; return;
            case SDLK_PAGEUP: cycleTab(-1); return;   // palette categories
            case SDLK_PAGEDOWN: cycleTab(1); return;
            case SDLK_F2: liveTextEdit(); return;
            case SDLK_c: {  // ours: Mystery shroom costume (the block under the mouse, else the armed one)
                int wx = 0, wy = 0;
                const int w = std::max(1, viewer_.level().widthTiles);
                if (worldAt(mouseX_, mouseY_, wx, wy) && costume::isCostumeItem(viewer_.itemAt(wx / T, wy / T)))
                    openCostumePicker((wy / T) * w + wx / T);
                else if (costume::isCostumeItem(current_.type))
                    openCostumePicker(-1);
                else
                    toast("C: costume of a Mystery shroom (arm it or point at one)");
                return;
            }
            case SDLK_ESCAPE:
                if (selected_.valid() || region_.valid()) { clearSelection(); region_ = {}; }
                else { layoutEscMenu(); menu_.setFocus(0); mode_ = Mode::Menu; }
                return;
            case SDLK_DELETE: case SDLK_BACKSPACE: deleteSelection(); return;
            case SDLK_e: tool_ = Tool::Erase; return;
            case SDLK_s: tool_ = Tool::Select; return;
            case SDLK_d: tool_ = Tool::Draw; return;
            case SDLK_f: tool_ = Tool::Fill; return;
            case SDLK_b: tool_ = Tool::PlayBot; return;
            case SDLK_i: tool_ = Tool::Pick; return;  // ours (the original picks with the middle button)
            case SDLK_h: tool_ = Tool::Pan; return;   // ours
            case SDLK_w: case SDLK_KP_MULTIPLY: toggleSelectedKey("Winged"); return;
            case SDLK_p: case SDLK_KP_PLUS: toggleSelectedKey("PowerUp"); return;
            case SDLK_EQUALS: zoomStep(1); return;  // ours (the original's + is power-up: P / keypad + here)
            case SDLK_MINUS: case SDLK_KP_MINUS: zoomStep(-1); return;
            case SDLK_g: grid_ = !grid_; return;
            case SDLK_TAB: ribbon_ = !ribbon_; return;  // classic (the shell's Tab is focus mode)
            case SDLK_BACKQUOTE: switchStage(0); return;
            case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4: switchStage(static_cast<int>(key - SDLK_0)); return;
            default: break;
        }
    }
    if (e.type == SDL_KEYUP && e.key.keysym.sym == SDLK_SPACE && spaceHeld_) {
        spaceHeld_ = false;
        if (!spacePanned_) togglePlaytest(false);  // original: Space plays
        return;
    }
    handleEditEvent(e);
}

void Editor::cycleTab(int dir) {
    const int n = static_cast<int>(paletteTabs().size()) + 3;  // Home, General, Themes, then the palette tabs
    if (modern()) {  // the ribbon's tabs: Home, General, View, then the palette tabs
        tab_ = ((tab_ + dir) % n + n) % n;
        stripScroll_ = 0;
        ribbonDrop_ = -1;
        return;
    }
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
                const int w = skin_.font().textWidth(commandText(list[i].id)) + 6;
                out.push_back({{x, y, w, 15}, -1, -1, -1, list[i].id});
                x += w + 2;
            }
        };
        if (tab_ == 0) addCmds(kHome, std::size(kHome));
        else addCmds(kGeneral, std::size(kGeneral));
        return out;
    }
    if (tab_ == 2) {  // Themes (ours): the style selector, then a picture button per theme of the open style
        const std::string sel = "Style: " + (viewer_.styleName().empty() ? std::string("SMB") : viewer_.styleName());
        const int sw = skin_.font().textWidth(sel) + 6;
        out.push_back({{x, y, sw, 18}, -1, -1, -1, "style"});
        x += sw + 6;
        for (const std::string& th : viewer_.themeNames()) {
            out.push_back({{x, y, kThemeBtnW, 18}, -1, -1, -1, "theme:" + th});
            x += kThemeBtnW + 2;
        }
        return out;
    }
    const PaletteTab& t = paletteTabs()[static_cast<size_t>(tab_ - 3)];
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
    for (const PaletteEntry& v : paletteTabs()[static_cast<size_t>(tab - 3)].panels[static_cast<size_t>(panel)]
                                     .buttons[static_cast<size_t>(button)].variants)
        if (v.type >= 60000 || rules.allows(v.type)) out.push_back(v);  // 6000x: palette group headers
    if (modern() && !showUnavailable_)  // no picture in this style: hidden (View > Show unavailable shows them)
        out.erase(std::remove_if(out.begin(), out.end(), [&](const PaletteEntry& e) { return iconMissing(e); }), out.end());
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
            const SDL_Keymod mod = SDL_GetModState();
            if (!modern() && ribbon_ && mouseY_ >= 0 && mouseY_ < canvasTop()) {
                const auto buttons = layoutStrip();
                const int total = buttons.empty() ? 0 : buttons.back().rc.x + buttons.back().rc.w + stripScroll_ + 4;
                stripScroll_ = std::clamp(stripScroll_ - (e.wheel.y - e.wheel.x) * 24, 0, std::max(0, total - uiW()));
            } else if (mod & KMOD_CTRL) {
                if (e.wheel.y != 0) zoomStep(e.wheel.y > 0 ? 1 : -1);
            } else if (mod & KMOD_SHIFT) {
                camY_ -= e.wheel.y * T * 2 * 100.0 / zoom_;
            } else {
                camX_ -= (e.wheel.y - e.wheel.x) * T * 2 * 100.0 / zoom_;
            }
            return;
        }
        case SDL_MOUSEMOTION: {
            mouseX_ = e.motion.x;
            mouseY_ = e.motion.y;
            if (shape_) {  // line / rectangle: follow the mouse (ghost drawn in drawOverlays)
                int sx, sy;
                if (worldAt(mouseX_, mouseY_, sx, sy)) { shapeX1_ = sx / T; shapeY1_ = sy / T; }
                return;
            }
            if (midDown_ && !panning_ && (std::abs(mouseX_ - panX_) >= 2 || std::abs(mouseY_ - panY_) >= 2)) panning_ = true;  // middle-drag
            if (panning_) {  // Hand tool, Space+drag, middle-drag: the level follows the mouse
                const ScreenLayout& s = screenLayout();
                camX_ = panCamX_ - (mouseX_ - panX_) * s.uiScale / s.worldPx;
                camY_ = panCamY_ - (mouseY_ - panY_) * s.uiScale / s.worldPx;
                viewer_.setCamera(camX_, camY_);
                camX_ = viewer_.cameraX();
                camY_ = viewer_.cameraY();
                return;
            }
            int wx, wy;
            if (!worldAt(mouseX_, mouseY_, wx, wy)) return;
            if (leftDown_ && modern() && boxSelecting_) {
                region_ = {std::min(boxX0_, wx) / T, std::min(boxY0_, wy) / T, std::max(boxX0_, wx) / T, std::max(boxY0_, wy) / T};
                return;
            }
            if (leftDown_ && modern() && drag_ == Drag::Resize && tool_ != Tool::Select) {
                if (pendingSnap_) {  // the undo step goes in only when the size really changes
                    const json before = *objectJson(selected_);
                    if (resizeTo(wx, wy)) {
                        json after = *objectJson(selected_);
                        *objectJson(selected_) = before;
                        viewer_.objectsChanged();
                        commitPendingUndo();
                        *objectJson(selected_) = after;
                        viewer_.objectsChanged();
                    }
                } else {
                    resizeTo(wx, wy);
                }
                return;
            }
            if (leftDown_ && drag_ == Drag::TestFlag) {
                const json pos = {{"X", static_cast<double>(wx / T * T + T / 2)}, {"Y", static_cast<double>((wy / T + 1) * T)}};
                json& d = viewer_.levelData()["Design"];
                if (!d.contains("PlayBot") || d["PlayBot"] != pos) {
                    commitPendingUndo();
                    viewer_.levelData()["Design"]["PlayBot"] = pos;
                }
                return;
            }
            if (leftDown_ && modern() && drag_ == Drag::Object && (tool_ != Tool::Select || freeDrag_)) {  // a grabbed object follows
                if (freeDrag_) {  // Alt: pixel objects move freely; map objects still by tiles
                    const double px = screenLayout().worldPx;  // ~4 screen pixels before a click becomes a drag
                    if (std::abs(wx - dragStartX_) * px < 4 && std::abs(wy - dragStartY_) * px < 4 && dragUndoPending_) return;
                    pickOnRelease_ = false;
                    if (dragUndoPending_) { undoWhat_ = "Move"; pushUndo(); dragUndoPending_ = false; }
                    if (json* o = objectJson(selected_); o && !usesTiles(selected_.group)) {
                        const Level& lv = viewer_.level();
                        (*o)["X"] = static_cast<double>(std::clamp(wx + grabOffX_, 0, lv.widthTiles * T));
                        (*o)["Y"] = static_cast<double>(std::clamp(wy + grabOffY_, 0, lv.heightTiles * T));
                        viewer_.objectsChanged();
                    } else {
                        moveSelectedTo(wx + grabOffX_, wy + grabOffY_);
                    }
                    return;
                }
                if (wx / T == dragStartX_ / T && wy / T == dragStartY_ / T && dragUndoPending_) return;
                if (dragUndoPending_) { undoWhat_ = "Move"; pushUndo(); dragUndoPending_ = false; }
                moveSelectedTo(wx / T * T + grabOffX_, wy / T * T + grabOffY_);
                return;
            }
            if (leftDown_) {
                if (tool_ == Tool::Draw) applyDraw(wx, wy, false);
                else if (tool_ == Tool::Erase) eraseAt(wx, wy);
                else if (tool_ == Tool::Select) {
                    switch (drag_) {
                        case Drag::Object: moveSelectedTo(wx, wy); break;
                        case Drag::Resize:
                            if (pendingSnap_) {
                                const json before = *objectJson(selected_);
                                if (resizeTo(wx, wy)) {
                                    json after = *objectJson(selected_);
                                    *objectJson(selected_) = before;
                                    commitPendingUndo();
                                    *objectJson(selected_) = after;
                                    viewer_.objectsChanged();
                                }
                            } else {
                                resizeTo(wx, wy);
                            }
                            break;
                        case Drag::Region:
                            region_ = {std::min(dragStartX_, wx) / T, std::min(dragStartY_, wy) / T,
                                       std::max(dragStartX_, wx) / T, std::max(dragStartY_, wy) / T};
                            break;
                        case Drag::RegionMove:
                            moveDX_ = wx / T - dragStartX_ / T;
                            moveDY_ = wy / T - dragStartY_ / T;
                            break;
                        default: break;
                    }
                }
            } else if (rightDown_) {  // right-drag erases (a right-click without a drag opens the menu)
                if (!rightDragged_ && (std::abs(mouseX_ - rightSX_) > 3 || std::abs(mouseY_ - rightSY_) > 3 ||
                                       wx / T != rightWX_ / T || wy / T != rightWY_ / T)) {
                    rightDragged_ = true;
                    undoWhat_ = "Erase";
                    pushUndo();
                    eraseAt(rightWX_, rightWY_);
                }
                if (rightDragged_) eraseAt(wx, wy);
            }
            return;
        }
        case SDL_MOUSEBUTTONUP:
            if (e.button.button == SDL_BUTTON_LEFT) {
                if (boxSelecting_) {  // the marquee becomes a tile region (tiles, items and objects in it)
                    boxSelecting_ = false;
                    selected_ = {};
                    extraSel_.clear();
                    tool_ = Tool::Select;  // the region can now be dragged, nudged, copied
                    if (region_.valid())
                        toast("Selected " + std::to_string(region_.x1 - region_.x0 + 1) + " x " + std::to_string(region_.y1 - region_.y0 + 1) +
                              Prompt::pick("  (Ctrl+C / D, Del, arrows)", "  ({X} for its menu)"));
                }
                if (pickOnRelease_ && modern()) {  // Alt+click without a drag: the eyedropper, at the press point
                    selected_ = altPrevSel_;
                    extraSel_ = altPrevExtra_;
                    pick(dragStartX_, dragStartY_);
                }
                pickOnRelease_ = freeDrag_ = false;
                dragUndoPending_ = false;
                pendingSnap_.reset();  // a press that changed nothing leaves no undo step
                if (shape_) { applyShape(); shape_ = 0; }
                if (drag_ == Drag::RegionMove) moveRegion(moveDX_, moveDY_);
                leftDown_ = false;
                panning_ = false;
                drag_ = Drag::None;
                moveDX_ = moveDY_ = 0;
            }
            if (e.button.button == SDL_BUTTON_RIGHT) {
                if (rightDown_ && !rightDragged_) openContext(rightSX_, rightSY_);  // nothing there: nothing to do
                else if (rightDown_ && modern() && eraseCount_ > 0)
                    toast(eraseCount_ == 1 ? std::string("Deleted 1") : "Erased " + std::to_string(eraseCount_));
                eraseCount_ = 0;
                rightDown_ = false;
            }
            if (e.button.button == SDL_BUTTON_MIDDLE && midDown_) {  // a click picks (original), a drag panned (ours)
                if (!panning_) pick(midWX_, midWY_);
                midDown_ = false;
                panning_ = false;
            }
            return;
        case SDL_MOUSEBUTTONDOWN: break;
        default: return;
    }

    // Mouse button down.
    mouseX_ = e.button.x;
    mouseY_ = e.button.y;
    const int button = e.button.button;
    if (!modern() && mode_ == Mode::Edit && mouseY_ >= uiH() - kStatusH &&
        mouseX_ >= uiW() - skin_.font().textWidth("Modern") - 10) {
        if (button == SDL_BUTTON_LEFT) setClassicLayout(false);
        return;
    }
    if (!modern() && ribbon_ && mouseY_ < canvasTop()) {
        if (mouseY_ < kTabH) {  // tabs
            int x = 2;
            const auto& tabs = paletteTabs();
            for (int t = 0; t < static_cast<int>(tabs.size()) + 3; ++t) {
                const char* name = t == 0 ? "Home" : t == 1 ? "General" : t == 2 ? "Themes" : tabs[static_cast<size_t>(t - 3)].name;
                const int w = skin_.font().textWidth(name) + 8;
                if (mouseX_ >= x && mouseX_ < x + w) { tab_ = t; stripScroll_ = 0; return; }
                x += w + 1;
            }
            return;
        }
        for (const HitButton& b : layoutStrip()) {
            if (!b.rc.contains(mouseX_, mouseY_)) continue;
            if (b.command == "style") { openThemeMenu(); return; }
            if (b.command.rfind("theme:", 0) == 0) {
                applyTheme(viewer_.styleName().empty() ? "SMB" : viewer_.styleName(), b.command.substr(6));
                return;
            }
            if (!b.command.empty()) { command(b.command); return; }
            const auto variants = shownVariants(b.tab, b.panel, b.button);
            int& v = variant_[b.tab * 10000 + b.panel * 100 + b.button];
            if (button == SDL_BUTTON_RIGHT && variants.size() > 1) v = (v + 1) % static_cast<int>(variants.size());
            else if (button == SDL_BUTTON_RIGHT && !variants.empty() && editCustomTile(variants[0])) return;
            const PaletteEntry before = current_;
            current_ = variants[static_cast<size_t>(std::clamp(v, 0, static_cast<int>(variants.size()) - 1))];
            tool_ = Tool::Draw;
            if (costume::isCostumeItem(current_.type)) {  // ours: the armed Mystery shroom clicked again picks a costume
                if (costume::isCostumeItem(before.type)) { current_ = before; openCostumePicker(-1); }
                else toast("Mystery shroom: click again or C to pick a costume");
            }
            return;
        }
        return;
    }
    if (!modern() && selected_.valid() && propertyRect().contains(mouseX_, mouseY_)) {
        if (json* o = objectJson(selected_))
            handlePanelEvent(e, objectFields(*o), *o, panelFocus_, propertyRect(), [this](const std::string&) { viewer_.objectsChanged(); });
        return;
    }
    int wx, wy;
    if (!worldAt(mouseX_, mouseY_, wx, wy)) return;
    const SDL_Keymod mods = SDL_GetModState();
    if (modern() && button == SDL_BUTTON_LEFT && e.button.clicks >= 2 && !spaceHeld_) {  // double-click: the popover
        const ObjRef ref = objectAt(wx, wy);
        if (ref.valid()) {
            if (drag_ == Drag::Object && !dragUndoPending_ && !undo_.empty()) undo_.pop_back(), undoNames_.resize(undo_.size());
            drag_ = Drag::None;
            leftDown_ = false;
            openPopover(ref, wx / T, wy / T);
            return;
        }
    }
    if (modern() && button == SDL_BUTTON_LEFT && (mods & KMOD_ALT)) {
        // Alt: on an object, a drag moves it freely (no tile snap) and a click without a drag picks it (eyedropper);
        // on empty space with an object brush, the object goes exactly where you click.
        const ObjectGroup g = groupOfType(current_.type);
        const bool objectBrush = tool_ == Tool::Draw && g != ObjectGroup::Tile && g != ObjectGroup::Item &&
                                 g != ObjectGroup::MapObject && placeable(current_.type);
        const ObjRef ref = objectAt(wx, wy);
        // An object brush over a body (platform, pipe) places; a point object is grabbed.
        if (ref.valid() && !(objectBrush && extentOf(ref).resizable)) {
            altPrevSel_ = selected_;
            altPrevExtra_ = extraSel_;
            extraSel_.clear();
            selected_ = ref;
            region_ = {};
            drag_ = Drag::Object;
            dragUndoPending_ = true;
            freeDrag_ = true;
            pickOnRelease_ = true;
            if (const json* o = objectJson(ref)) {
                grabOffX_ = usesTiles(ref.group) ? o->value("X", 0) * T - wx : static_cast<int>(o->value("X", 0.0)) - wx;
                grabOffY_ = usesTiles(ref.group) ? o->value("Y", 0) * T - wy : static_cast<int>(o->value("Y", 0.0)) - wy;
            }
            dragStartX_ = wx;
            dragStartY_ = wy;
            leftDown_ = true;
            return;
        }
        if (objectBrush) {
            if (!applyDraw(wx, wy, true)) return;  // locked layer: nothing placed, nothing else moves
            if (json* o = objectJson(selected_)) {  // placed (snapped): now the exact spot
                const bool deck = current_.type == 6003 || current_.type == 6010;  // a lift's Y is its deck's bottom row (Lift.h)
                (*o)["X"] = static_cast<double>(wx);
                (*o)["Y"] = static_cast<double>(deck ? wy + (current_.type == 6010 ? 7 : 8) : wy + T / 2);  // lift: deck top under the pointer; others: feet half a tile under
                viewer_.objectsChanged();
                toast("Free placement (Alt)");
            }
            return;
        }
        pick(wx, wy);  // Alt+click: eyedropper
        return;
    }
    if (modern() && button == SDL_BUTTON_LEFT && (mods & KMOD_SHIFT) && !(mods & KMOD_CTRL) && !spaceHeld_ &&
        tool_ != Tool::Select) {  // Shift+drag: box select (the Select tool keeps Shift+click = add, drag = region)
        boxSelecting_ = true;
        boxX0_ = wx;
        boxY0_ = wy;
        region_ = {wx / T, wy / T, wx / T, wy / T};
        clearSelection();
        leftDown_ = true;
        return;
    }
    if (modern() && button == SDL_BUTTON_RIGHT && onTestFlag(wx, wy)) {  // right-click clears the TEST flag (first)
        undoWhat_ = "Clear test start";
        pushUndo();
        viewer_.levelData()["Design"].erase("PlayBot");
        toast("Test start cleared: tests start at START");
        return;
    }
    if (modern() && button == SDL_BUTTON_RIGHT && !(mods & KMOD_SHIFT) && !locked(ObjectGroup::Tile) &&
        viewer_.level().tileAt(wx / T, wy / T) != 0 && !viewer_.itemAt(wx / T, wy / T) &&
        (!objectAt(wx, wy).valid() || extentOf(objectAt(wx, wy)).resizable)) {  // (a tile inside a big platform too)
        // A tile: right-click deletes it at once; keep holding and drag to erase more. Objects and items open their
        // menu on release (Properties, Delete...); dragging from them erases too (the classic path below).
        rightDown_ = true;
        rightDragged_ = true;
        rightSX_ = mouseX_;
        rightSY_ = mouseY_;
        rightWX_ = wx;
        rightWY_ = wy;
        eraseCount_ = 0;
        undoWhat_ = "Delete";
        pushUndo();
        eraseAt(wx, wy);
        return;
    }
    if (modern() && button == SDL_BUTTON_LEFT && onTestFlag(wx, wy) && tool_ != Tool::Erase) {  // drag the TEST flag
        beginPendingUndo("Move test start");
        drag_ = Drag::TestFlag;
        leftDown_ = true;
        return;
    }
    if (modern() && button == SDL_BUTTON_LEFT && tool_ != Tool::Select && selected_.valid() && handleAt(selected_, wx, wy)) {
        beginPendingUndo("Resize");
        drag_ = Drag::Resize;
        leftDown_ = true;
        return;
    }
    if (modern() && button == SDL_BUTTON_LEFT && tool_ == Tool::Draw && !(mods & KMOD_CTRL) && !spaceHeld_) {
        const ObjRef ref = objectAt(wx, wy);
        const bool sized = ref.valid() && extentOf(ref).resizable;  // platforms, pipes: painting tiles over them stays
        if (ref.valid() && (!sized || onBodyBorder(ref, wx, wy))) {  // a point object, or a body by its border: grab it
            freeDrag_ = false;
            pickOnRelease_ = false;
            if (const json* o = objectJson(ref)) {  // keep where it was grabbed (no jump to the pointer)
                grabOffX_ = usesTiles(ref.group) ? o->value("X", 0) * T - wx / T * T : static_cast<int>(o->value("X", 0.0)) / T * T - wx / T * T;
                grabOffY_ = usesTiles(ref.group) ? o->value("Y", 0) * T - wy / T * T
                                                 : static_cast<int>(o->value("Y", 0.0) - 1) / T * T - wy / T * T;
            }
            extraSel_.clear();
            selected_ = ref;
            panelFocus_ = 0;
            region_ = {};
            drag_ = Drag::Object;
            dragUndoPending_ = true;
            dragStartX_ = wx;
            dragStartY_ = wy;
            leftDown_ = true;
            selItemCell_ = -1;
            showProperties();  // a click on an object shows its settings
            return;
        }
    }
    if (button == SDL_BUTTON_MIDDLE) {  // pick on release; a drag pans instead
        midDown_ = true;
        midWX_ = wx;
        midWY_ = wy;
        panX_ = mouseX_;
        panY_ = mouseY_;
        panCamX_ = camX_;
        panCamY_ = camY_;
        return;
    }
    if (button == SDL_BUTTON_LEFT && (SDL_GetModState() & (modern() ? KMOD_CTRL : (KMOD_SHIFT | KMOD_CTRL))) &&
        ((tool_ == Tool::Draw && groupOfType(current_.type) == ObjectGroup::Tile) || tool_ == Tool::Erase)) {
        // Shift+drag: a straight line; Ctrl+drag: a filled rectangle (ours, Beta 4.1). Drawn on release, one undo.
        // The D7 shell: Ctrl+drag rectangle, Ctrl+Shift+drag line (Shift+drag is box select there).
        if (modern()) shape_ = (SDL_GetModState() & KMOD_SHIFT) ? 1 : 2;
        else shape_ = (SDL_GetModState() & KMOD_CTRL) ? 2 : 1;
        shapeErase_ = tool_ == Tool::Erase;
        shapeX0_ = shapeX1_ = wx / T;
        shapeY0_ = shapeY1_ = wy / T;
        leftDown_ = true;
        return;
    }
    if (button == SDL_BUTTON_LEFT && spaceHeld_) {  // Space+drag pans (ours, like image editors)
        spacePanned_ = true;
        panning_ = true;
        leftDown_ = true;
        panX_ = mouseX_;
        panY_ = mouseY_;
        panCamX_ = camX_;
        panCamY_ = camY_;
        return;
    }
    if (button == SDL_BUTTON_RIGHT) {  // a click opens the menu on release, a drag erases (every tool)
        rightDown_ = true;
        rightDragged_ = false;
        rightSX_ = mouseX_;
        rightSY_ = mouseY_;
        rightWX_ = wx;
        rightWY_ = wy;
        return;
    }
    if (button != SDL_BUTTON_LEFT) return;
    leftDown_ = true;
    switch (tool_) {
        case Tool::Draw: applyDraw(wx, wy, true); break;
        case Tool::Erase: pushUndo(); eraseAt(wx, wy); break;
        case Tool::Fill: fillAt(wx / T, wy / T); break;
        case Tool::Pick: pick(wx, wy); break;
        case Tool::Pan:
            panning_ = true;
            panX_ = mouseX_;
            panY_ = mouseY_;
            panCamX_ = camX_;
            panCamY_ = camY_;
            break;
        case Tool::PlayBot:
            pushUndo();
            viewer_.levelData()["Design"]["PlayBot"] = {{"X", static_cast<double>(wx)}, {"Y", static_cast<double>((wy / T + 1) * T)}};
            toast(Prompt::pick("Test starts here (F5 / Space)", "Test starts here ({Y})"));
            break;
        case Tool::Select: {
            dragStartX_ = wx;
            dragStartY_ = wy;
            // The selected object's resize handle.
            if (selected_.valid() && handleAt(selected_, wx, wy)) {
                if (modern()) beginPendingUndo("Resize");
                else pushUndo();
                drag_ = Drag::Resize;
                break;
            }
            const bool shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
            const int tx = wx / T, ty = wy / T;
            // Inside the selected tile region: drag moves it.
            if (!shift && region_.valid() && !selected_.valid() && tx >= region_.x0 && tx <= region_.x1 && ty >= region_.y0 &&
                ty <= region_.y1) {
                drag_ = Drag::RegionMove;
                moveDX_ = moveDY_ = 0;
                break;
            }
            const ObjRef ref = objectAt(wx, wy);
            auto inExtra = std::find(extraSel_.begin(), extraSel_.end(), ref);
            if (shift && ref.valid()) {  // Shift+click adds / removes an object
                region_ = {};
                if (ref == selected_) {
                    if (extraSel_.empty()) selected_ = {};
                    else { selected_ = extraSel_.back(); extraSel_.pop_back(); }
                } else if (inExtra != extraSel_.end()) {
                    extraSel_.erase(inExtra);
                } else if (!selected_.valid()) {
                    selected_ = ref;
                } else {
                    extraSel_.push_back(ref);
                }
                toast(std::to_string(selected_.valid() ? extraSel_.size() + 1 : 0) + " selected");
                break;
            }
            if (ref.valid() && inExtra != extraSel_.end()) {  // drag the whole selection by this one
                *inExtra = selected_;
                selected_ = ref;
            } else if (!(ref == selected_)) {
                extraSel_.clear();
                selected_ = ref;
            }
            panelFocus_ = 0;
            region_ = {};
            selItemCell_ = -1;
            if (ref.valid() && modern()) showProperties();
            else if (modern() && !shift && viewer_.itemAt(tx, ty)) {  // an item (Mystery Mushroom...): its own settings
                selItemCell_ = ty * std::max(1, viewer_.level().widthTiles) + tx;
                showProperties();
            }
            if (ref.valid()) { pushUndo(); drag_ = Drag::Object; }  // the drag may move it
            else { drag_ = Drag::Region; region_ = {tx, ty, tx, ty}; }
            break;
        }
    }
}

// ---------------------------------------------------------------- tick / draw

Editor::Action Editor::tick() {
    // Device lost: dead pictures dropped before the background / picker makes any (never a blank PNG saved).
    if (renderResets_ != LevelViewer::renderResets()) dropTexturesAfterReset();
    ++ticks_;
    screenLayout().playView = mode_ == Mode::Playtest;  // the play-test shows the game's own view (Options > View / Zoom)
    if (!previewSaves_.empty()) pollPreviewSaves();  // new theme PNGs written on a worker thread (any mode)
    if (mode_ == Mode::Edit && bgPreviews_) tickBackgroundPreviews();
    if (ticks_ >= 20 && ticks_ % 30 == 20 && mode_ == Mode::Edit && modern())  // screenshot checks (dev): MVR_EDITOR_DEMO
        if (const char* demo = std::getenv("MVR_EDITOR_DEMO"))
            if (ticks_ == 20 || (std::string(demo) == "ctx" && !ctx_.open)) runDemoScene(demo);  // (ctx: kept open)
    if (fx_.blocksInput() && fx_.finished()) {  // covered: switch, then the fade in
        auto then = std::move(afterFx_);
        afterFx_ = nullptr;
        fx_.clear();
        if (then) then();
    }
    fx_.tick();
    // The play-test's circle open / fades: the viewer's input gate (LevelViewer::setInputLock) holds Mario until it is over.
    // The level bot drives its own input and is left alone.
    viewer_.setInputLock(LevelViewer::kLockEditor, fx_.active() && !botBusy());
    syncLayout();  // modern layout: its own UI scale on every editor screen (the 416x240 pop-ups capped to fit)
    if (toastTicks_ > 0) --toastTicks_;
    if (fxTicks_ > 0) --fxTicks_;
    // Age placement and undo effects at the simulation rate, even behind a menu
    // or when several ticks run between frames. Drawing the same tick is read-only.
    if (!edFx_.empty()) {
        for (auto& f : edFx_) f.t += 1.0f / 60;
        std::erase_if(edFx_, [this](const EdFx& f) {
            return reduceMotion_ || f.t >= (f.kind == 0 ? 0.22f : f.kind == 1 ? 0.26f : 0.12f);
        });
    }
    if (mode_ == Mode::Theme) { tickThemeMenu(); return Action::None; }
    if (mode_ == Mode::Music) musicPicker_.tick();
    if (mode_ == Mode::EnemyTemplate) tplEd_.tick();  // the preview runs at 60 Hz while the template editor is open
    if (exit_ || playInGame_) {
        botRestore();  // insurance: the muted SFX / the player's character must never leak out of the editor
        restoreKitLook();  // the game's menus get their own look back
        const Action a = exit_ ? Action::Exit : Action::PlayInGame;
        exit_ = playInGame_ = false;
        viewer_.setInputLock(LevelViewer::kLockEditor, false);  // the editor stops ticking: its gate must not hold the game
        viewer_.setPlaceholderDrawer(nullptr);
        viewer_.setHidden(false, false);
        screenLayout().editorUi = 0;
        screenLayout().editorFitMenu = false;
        screenLayout().setZoom(100);
        return a;
    }
    if (mode_ == Mode::Playtest) {
        if (fx_.blocksInput()) return Action::None;  // the original skips the update while a fade out runs
        if (botBusy()) { botTick(); return Action::None; }  // the level bot plays (EditorBot.cpp)
        viewer_.tick();
        switch (viewer_.takeEvent()) {
            case LevelViewer::Event::Cleared: endPlaytest(30); break;  // after the goal walk
            case LevelViewer::Event::Died: case LevelViewer::Event::TimeUp: case LevelViewer::Event::GameOver:
                endPlaytest(20);  // after the death animation (GameStateDie: 20-frame fade out)
                break;
            default: break;
        }
        if (viewer_.stage() == trailStage_ && ticks_ % 2 == 0) {  // Show trail: Mario's feet every other frame
            const std::array<float, 2> p{viewer_.playerX(), viewer_.playerY()};
            if (trail_.empty() || trail_.back() != p) trail_.push_back(p);
            if (trail_.size() > 20000) trail_.erase(trail_.begin(), trail_.begin() + 1000);
        }
        if (viewer_.stage() == trailStage_) {  // Replay: Mario's drawn picture every tick (10 minutes at most, the newest kept)
            replay_.push_back(viewer_.lastPlayerPicture());
            if (replay_.size() > 36000) replay_.erase(replay_.begin(), replay_.begin() + 600);
        }
        return Action::None;
    }
    if (mode_ == Mode::Edit) tickReplay();
    const bool themeStrip = mode_ == Mode::Edit && tab_ == 2 && !modern() && ribbon_;
    if (themeStrip && !previewQueue_.empty()) {  // Themes strip: one picture per frame
        auto [style, theme] = previewQueue_.front();
        previewQueue_.erase(previewQueue_.begin());
        makePreview(style, theme, true);
        if (viewer_.previewing()) viewer_.endPreview();  // (3DS: drawn by the stage's viewer)
    }
    // Small-memory platforms: the separate preview viewer goes once the strip is closed (the picker frees it on close too).
    if (mode_ == Mode::Edit && !themeStrip && !bgPreviews_ && previewViewer_) releasePreviewViewer();
    if (mode_ == Mode::Edit) {
        camX_ += scrollX_ * kScrollSpeed * 100.0 / zoom_;
        camY_ += scrollY_ * kScrollSpeed * 100.0 / zoom_;
    }
    viewer_.setCamera(camX_, camY_);
    camX_ = viewer_.cameraX();
    camY_ = viewer_.cameraY();
    if (dirty_ && !viewer_.previewing() && ticks_ - lastAutoSave_ > kAutoSaveTicks) autoSaveNow();  // silently, into MyLevels/.AutoSave
    return Action::None;
}

// ---------------------------------------------------------------- Replay (bug #85b)
// Anthony: "replace it with that feature for now" (the Level bot's place): the last test run played back over the stage as
// a moving Mario, his real picture of every tick (frame, facing, power-up form), the camera following him. Replay starts
// it, the same button (now "Stop replay") stops it; it also stops by itself at the end of the run.

void Editor::toggleReplay() {
    if (replayPos_ >= 0) { replayPos_ = -1; return; }
    if (mode_ != Mode::Edit) return;
    if (std::none_of(replay_.begin(), replay_.end(), [](const LevelViewer::PlayerPicture& p) { return p.valid; })) {
        toast("Play test first: Replay shows your last test run");
        return;
    }
    if (viewer_.stage() != trailStage_) {
        toast("The last test ran in " + LevelViewer::stageName(trailStage_));
        return;
    }
    replayPos_ = 0;
    char buf[96];
    std::snprintf(buf, sizeof buf, "Replay: your last test (%.1f s). Stop replay stops it", static_cast<double>(replay_.size()) / 60.0);
    toast(buf);
}

void Editor::tickReplay() {
    if (replayPos_ < 0) return;
    if (viewer_.stage() != trailStage_ || replayPos_ >= static_cast<int>(replay_.size())) { replayPos_ = -1; return; }
    const LevelViewer::PlayerPicture& p = replay_[static_cast<size_t>(replayPos_)];
    if (p.valid) {  // follow him, inside the stage (the editor's own camera may pan past its edges; this one does not)
        const Level& lv = viewer_.level();
        const double lw = static_cast<double>(lv.widthTiles) * T, lh = static_cast<double>(lv.heightTiles) * T;
        if (lw > WW()) camX_ = std::clamp(p.x + p.w * 0.5 - WW() / 2.0, 0.0, lw - WW());
        if (lh > WH()) camY_ = std::clamp(p.y + p.h * 0.5 - WH() / 2.0, 0.0, lh - WH());
    }
    ++replayPos_;
}

void Editor::drawReplay(int cx, int cy) {
    if (replayPos_ < 0 || replay_.empty() || viewer_.stage() != trailStage_) return;
    const size_t i = static_cast<size_t>(std::clamp(replayPos_ - 1, 0, static_cast<int>(replay_.size()) - 1));
    const LevelViewer::PlayerPicture& p = replay_[i];
    if (p.valid && viewer_.textures()) {
        if (SDL_Texture* t = viewer_.textures()->get(p.image)) {
            // G-41: through drawTextureEx, so a sheet stored smaller than its file (Android GPU limit, the NSMBWii / NSMBU HD
            // sheets) has its rect scaled; a raw copy took file-pixel rects into the shrunk picture.
            // worldDst (review): the free path keeps sub-pixel positions like before, pixel mode rounds like every sprite.
            drawTextureEx(r_, t, &p.src, worldDst(p.x, p.y, p.w, p.h, cx, cy), 0.0, p.flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
        }
    }
}

bool Editor::autoSaveNow() {
    // Not while play-testing or previewing: the viewer then holds the played state, not the edited level.
    if (!dirty_ || viewer_.previewing() || mode_ == Mode::Playtest) return false;
    lastAutoSave_ = ticks_;
    try {
        const fs::path dir = fs::path(saveDir_) / ".AutoSave";
        fs::create_directories(dir);
        // The auto-save file itself is written whole every time; its .bak is refreshed at most every 30 s (reading and
        // rewriting the old copy is slow on 3DS SD cards).
        const bool refreshBak = lastAutoBak_ == 0 || ticks_ - lastAutoBak_ >= 30 * 60;
        if (refreshBak) lastAutoBak_ = ticks_ == 0 ? 1 : ticks_;
        viewer_.saveLevelAs(autoSavePath().string(), refreshBak);  // .mmr (#122)
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

// The palette icons: DesignPalette.png from the open style's folder first (and its BaseTheme), then the shared
// Resources/Sprite (docs/editor.md, confirmed). A "DesignPalette<Theme>.png" is used when a style has one (ours: none
// of the shipped data does). Reloaded when the stage's style or theme changes.
SDL_Texture* Editor::paletteSheet() {
    // Fast path (every palette icon asks, every frame): nothing changed since the last call -> the same sheet, without the
    // key strings below. Row 159's art decision is redone when the style's textures were reloaded (a `false` made before the
    // MapObject sheet was there must not stick).
    if (paletteTex_ && !paletteName_.empty() && paletteFastGen_ == viewer_.texturesGeneration() &&
        paletteFastStyle_ == viewer_.styleName() && paletteFastTheme_ == viewer_.themeName())
        return paletteClean_ ? paletteClean_ : paletteTex_->get(paletteName_);
    std::string key = viewer_.themeName();
    for (const auto& d : viewer_.styleSpriteDirs()) key += "|" + d;
    if (!paletteTex_ || key != paletteKey_) {
        paletteTex_ = std::make_unique<TextureCache>(r_);
        std::vector<std::string> dirs = viewer_.styleSpriteDirs();
        for (const auto& d : viewer_.spriteDirs())
            if (std::find(dirs.begin(), dirs.end(), d) == dirs.end()) dirs.push_back(d);
        paletteTex_->setSearchPaths(dirs);
        paletteKey_ = key;
    }
    const std::string themed = "DesignPalette" + viewer_.themeName();
    const std::string name = !viewer_.themeName().empty() && paletteTex_->exists(themed) ? themed : std::string("DesignPalette");
    // Some styles' DesignPalette.png (NSMBWii, ...) paint each 32x32 icon on an opaque square. Drawn over the level that
    // shows as a dark box, so a cell whose four corners are the same opaque colour has that colour made transparent.
    if (paletteKey_ + "|" + name != paletteCleanKey_) {
        paletteCleanKey_ = paletteKey_ + "|" + name;
        paletteSlotEmpty_.clear();
        paletteArtIcon_.clear();
        paletteArtCells_.clear();
        paletteArtGen_ = ~0ull;
        if (paletteClean_) SDL_DestroyTexture(paletteClean_);
        paletteClean_ = nullptr;
        std::vector<std::string> dirs = viewer_.styleSpriteDirs();
        for (const auto& d : viewer_.spriteDirs())
            if (std::find(dirs.begin(), dirs.end(), d) == dirs.end()) dirs.push_back(d);
        for (const std::string& d : dirs) {
            const fs::path p = fs::path(d) / (name + ".png");
            if (!vfs::isFile(p)) continue;
            SDL_Surface* raw = vfs::loadSurface(p);
            if (!raw) break;
            SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
            SDL_FreeSurface(raw);
            if (!s) break;
            auto* px = static_cast<uint32_t*>(s->pixels);
            const int pitch = s->pitch / 4;
            SDL_PixelFormat* fmt = s->format;
            bool changed = false;
            // Only a sheet that paints its icons on squares: most of its drawn cells have one opaque colour in all four
            // corners. In the others a single icon can have that too (SMB's Solid brick): its colour is art, kept.
            auto boxedCell = [&](int cx, int cy) {
                const uint32_t c = px[cy * pitch + cx];
                Uint8 cr, cg, cb, ca;
                SDL_GetRGBA(c, fmt, &cr, &cg, &cb, &ca);
                return ca == 255 && px[cy * pitch + cx + 31] == c && px[(cy + 31) * pitch + cx] == c && px[(cy + 31) * pitch + cx + 31] == c;
            };
            int drawnCells = 0, boxedCells = 0;
            for (int cy = 0; cy + 32 <= s->h; cy += 32)
                for (int cx = 0; cx + 32 <= s->w; cx += 32) {
                    bool any = false;
                    for (int y = cy; y < cy + 32 && !any; y += 2)
                        for (int x = cx; x < cx + 32 && !any; x += 2) {
                            Uint8 cr, cg, cb, ca;
                            SDL_GetRGBA(px[y * pitch + x], fmt, &cr, &cg, &cb, &ca);
                            any = ca > 8;
                        }
                    drawnCells += any;
                    boxedCells += any && boxedCell(cx, cy);
                }
            const bool boxedSheet = drawnCells > 0 && boxedCells * 2 >= drawnCells;
            for (int cy = 0; cy + 32 <= s->h && boxedSheet; cy += 32)
                for (int cx = 0; cx + 32 <= s->w; cx += 32) {
                    const uint32_t c = px[cy * pitch + cx];
                    if (!boxedCell(cx, cy)) continue;
                    for (int y = cy; y < cy + 32; ++y)
                        for (int x = cx; x < cx + 32; ++x)
                            if (px[y * pitch + x] == c) { px[y * pitch + x] = SDL_MapRGBA(fmt, 0, 0, 0, 0); changed = true; }
                }
            paletteSlotEmpty_.assign(static_cast<size_t>((s->w / 32) * (s->h / 32)), 0);
            for (int cy = 0; cy + 32 <= s->h; cy += 32)  // empty cells (after the clean-up above)
                for (int cx = 0; cx + 32 <= s->w; cx += 32) {
                    bool any = false;
                    for (int y = cy; y < cy + 32 && !any; ++y)
                        for (int x = cx; x < cx + 32 && !any; ++x) {
                            Uint8 cr, cg, cb, ca;
                            SDL_GetRGBA(px[y * pitch + x], fmt, &cr, &cg, &cb, &ca);
                            any = ca > 8;
                        }
                    const size_t slot = static_cast<size_t>((cy / 32) * (s->w / 32) + cx / 32);
                    if (slot < paletteSlotEmpty_.size()) paletteSlotEmpty_[slot] = any ? 0 : 1;
                }
            if (s->w / 32 != 16) paletteSlotEmpty_.clear();  // an unusual sheet: no guessing
            // Beta 6.5 row 159 (platform art = icon): a Lift / Sky Lift / Boss Bridge / River Bridge cell that shows other art
            // than the style draws gets its icon from the drawn art (LevelViewer::platformIconFromArt). The cells are kept
            // here; the decision is made below (and again after a texture reload).
            for (const int type : {6003, 6010, 6005, 1016}) {
                const PaletteEntry* pe = editorEntry(type);
                if (!pe || pe->icon < 0 || s->w / 32 != 16) continue;
                const int cx = (pe->icon % 16) * 32, cy = (pe->icon / 16) * 32;
                if (cy + 32 > s->h) continue;
                std::vector<uint32_t> cell(32 * 32);
                for (int y = 0; y < 32; ++y)
                    for (int x = 0; x < 32; ++x) {
                        Uint8 cr, cg, cb, ca;
                        SDL_GetRGBA(px[(cy + y) * pitch + cx + x], fmt, &cr, &cg, &cb, &ca);
                        cell[static_cast<size_t>(y) * 32 + x] = (static_cast<uint32_t>(ca) << 24) | (cr << 16) | (cg << 8) | cb;
                    }
                paletteArtCells_[type] = std::move(cell);
            }
            if (changed) {
                paletteClean_ = SDL_CreateTextureFromSurface(r_, s);
                if (paletteClean_) SDL_SetTextureBlendMode(paletteClean_, SDL_BLENDMODE_BLEND);
            }
            SDL_FreeSurface(s);
            break;
        }
    }
    if (paletteArtGen_ != viewer_.texturesGeneration()) {  // row 159: decide with the textures the viewer has now
        paletteArtGen_ = viewer_.texturesGeneration();
        paletteArtIcon_.clear();
        for (const auto& [type, cell] : paletteArtCells_)
            if (viewer_.platformIconFromArt(type, cell)) paletteArtIcon_.insert(type);
    }
    paletteName_ = name;
    paletteFastStyle_ = viewer_.styleName();
    paletteFastTheme_ = viewer_.themeName();
    paletteFastGen_ = viewer_.texturesGeneration();
    if (paletteClean_) return paletteClean_;
    return paletteTex_->get(name);
}

bool Editor::drawIcon(int icon, int x, int y, int size, uint8_t alpha) {
    if (icon < 0) return false;
    SDL_Texture* sheet = paletteSheet();
    if (!sheet) return false;
    SDL_Rect src{(icon % 16) * 32, (icon / 16) * 32, 32, 32};
    SDL_Rect dst{x, y, size, size};
    SDL_SetTextureAlphaMod(sheet, alpha);
    drawUiPicture(r_, sheet, &src, &dst, false);  // G-41: scales the cell rect when the sheet is stored smaller (GPU limit)
    SDL_SetTextureAlphaMod(sheet, 255);
    return true;
}

void Editor::drawRibbon() {
    fillRect(r_, {0, 0, uiW(), kTabH + kStripH}, L().panel, 0xF0);
    int x = 2;
    const auto& tabs = paletteTabs();
    for (int t = 0; t < static_cast<int>(tabs.size()) + 3; ++t) {
        const char* name = t == 0 ? "Home" : t == 1 ? "General" : t == 2 ? "Themes" : tabs[static_cast<size_t>(t - 3)].name;
        const int w = skin_.font().textWidth(name) + 8;
        if (t == tab_) fillRect(r_, {x, 0, w, kTabH}, L().accent);
        skin_.text(r_, name, x + 4, 2, t == tab_ ? edlook::accentText() : edlook::text(), BitmapFont::Align::Left, false);
        x += w + 1;
    }
    lineColor(r_, L().border);
    SDL_RenderDrawLine(r_, 0, kTabH, uiW(), kTabH);

    hoverName_.clear();
    auto isOn = [&](const std::string& id) { return commandOn(id); };
    for (const HitButton& b : layoutStrip()) {
        if (b.rc.x > uiW() || b.rc.x + b.rc.w < 0) continue;
        const bool hover = b.rc.contains(mouseX_, mouseY_);
        if (b.command.rfind("theme:", 0) == 0) {
            const std::string style = viewer_.styleName().empty() ? "SMB" : viewer_.styleName();
            const std::string name = b.command.substr(6);
            const SDL_Rect rc{b.rc.x, b.rc.y, b.rc.w, b.rc.h};
            if (SDL_Texture* tex = previewFor(style, name)) SDL_RenderCopy(r_, tex, nullptr, &rc);
            else fillRect(r_, rc, L().bg);
            if (name == viewer_.themeName()) {
                outline(r_, rc, L().selection);
                outline(r_, {rc.x + 1, rc.y + 1, rc.w - 2, rc.h - 2}, L().selection);
            }
            if (hover) {
                outline(r_, rc, L().text);
                hoverName_ = "Theme: " + name;
            }
            continue;
        }
        if (b.command == "style") {
            fillRect(r_, {b.rc.x, b.rc.y, b.rc.w, b.rc.h}, L().panelAlt);
            if (hover) {
                outline(r_, {b.rc.x, b.rc.y, b.rc.w, b.rc.h}, L().focus);
                hoverName_ = Prompt::tip("Pick a style and theme  [Ctrl+T]");
            }
            skin_.text(r_, "Style: " + StyleCatalog::displayName(viewer_.styleName().empty() ? std::string("SMB") : viewer_.styleName()),
                       b.rc.x + 3, b.rc.y + 5, edlook::text(), BitmapFont::Align::Left, false);
            continue;
        }
        if (!b.command.empty()) {
            const bool on = isOn(b.command);
            // Sub-stages that don't exist yet are dimmer (clicking one makes it).
            const bool absent = b.command.rfind("stage", 0) == 0 && !viewer_.stageExists(b.command[5] - '0');
            fillRect(r_, {b.rc.x, b.rc.y, b.rc.w, b.rc.h}, on ? L().accent : L().panelAlt);
            if (hover) {
                outline(r_, {b.rc.x, b.rc.y, b.rc.w, b.rc.h}, L().focus);
                const Command* c = findCommand(b.command);
                hoverName_ = std::string(c->label) + (c->key[0] ? std::string("  [") + c->key + "]" : std::string());
                if (absent) hoverName_ += "  (empty: click to make it)";
            }
            skin_.text(r_, commandText(b.command), b.rc.x + 3, b.rc.y + 4, on ? edlook::accentText() : absent ? edlook::textDim() : edlook::text(),
                       BitmapFont::Align::Left, false);
            continue;
        }
        const auto variants = shownVariants(b.tab, b.panel, b.button);
        auto vit = variant_.find(b.tab * 10000 + b.panel * 100 + b.button);
        const int vi = vit == variant_.end() ? 0 : std::clamp(vit->second, 0, static_cast<int>(variants.size()) - 1);
        const PaletteEntry& entry = variants[static_cast<size_t>(vi)];
        const bool chosen = tool_ == Tool::Draw && entry.type == current_.type && std::string(entry.tpl) == current_.tpl;
        if (chosen) fillRect(r_, {b.rc.x - 1, b.rc.y - 1, 18, 18}, L().accent);
        if (!drawEntryIcon(entry, b.rc.x, b.rc.y)) outline(r_, {b.rc.x, b.rc.y, 16, 16}, L().border);  // ours: tiles as the tile itself
        if (variants.size() > 1) fillRect(r_, {b.rc.x + 13, b.rc.y + 13, 3, 3}, L().marker);  // drop-down mark
        newTag(newKey(entry), {static_cast<float>(b.rc.x), static_cast<float>(b.rc.y), 16, 16}, hover);
        if (hover) {
            outline(r_, {b.rc.x - 1, b.rc.y - 1, 18, 18}, L().focus);
            hoverName_ = std::string(entry.name) + statusNote(entry.type) + (variants.size() > 1 ? "  (right-click: next)" : "");
        }
    }
}

void Editor::drawStatus() {
    const int y = uiH() - kStatusH;
    fillRect(r_, {0, y, uiW(), kStatusH}, L().bg, 0xE8);
    static const char* const toolNames[] = {"SELECT", "DRAW", "ERASE", "FILL", "TEST START", "PICK", "HAND"};
    std::string s = toolNames[static_cast<int>(tool_)];
    if (!hoverName_.empty()) s += ": " + hoverName_;
    else if (tool_ == Tool::Draw || tool_ == Tool::Fill) s += ": " + std::string(current_.name);
    else if (json* o = objectJson(selected_)) {
        const PaletteEntry* e = paletteEntry(o->value("Type", 0));
        s += ": " + (e ? std::string(e->name) : std::to_string(o->value("Type", 0)));
        if (!extraSel_.empty()) s += " +" + std::to_string(extraSel_.size());
    }
    int wx, wy;
    if (worldAt(mouseX_, mouseY_, wx, wy))
        s += "   GAME " + std::to_string(wx) + "," + std::to_string(wy) + "   TILE " + std::to_string(wx / T) + "," + std::to_string(wy / T);
    s += "   " + LevelViewer::stageName(viewer_.stage()) + "   CAM " + std::to_string(static_cast<int>(camX_)) + "," +
         std::to_string(static_cast<int>(camY_));
    if (zoom_ != 100) s += "   " + std::to_string(zoom_) + "%";
    if (dirty_) s += "   *";
    if (!classic_ && smoothFont_ && uiFont_ && uiFont_->valid())
        uiText(s, 3, y + 1, edlook::text(), BitmapFont::Align::Left, false, 8);
    else {
        const int width = skin_.font().textWidth("Modern") + 10;
        const int x = uiW() - width;
        while (!s.empty() && skin_.font().textWidth(s) > x - 6) {
            const auto last = s.find_last_of(' ');
            if (last == std::string::npos) { s.clear(); break; }
            s.resize(last);
        }
        skin_.text(r_, s, 3, y + 1, edlook::text(), BitmapFont::Align::Left, false);
        fillRect(r_, {x, y, width, kStatusH}, L().accent);
        skin_.text(r_, "Modern", x + 5, y + 1, edlook::accentText(), BitmapFont::Align::Left, false);
    }
}

void Editor::drawOverlays() {
    const int cx = static_cast<int>(std::floor(camX_)), cy = static_cast<int>(std::floor(camY_));
    const Level& lv = viewer_.level();
    const int ww = WW(), wh = WH();
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    auto mod = [](int a, int m) { return ((a % m) + m) % m; };
    if (grid_) {
        if (zoom_ >= 50) {  // tile lines; further out only the page borders (lines 4 px apart would be a grey wash)
            lineColor(r_, edlook::kOverlay, zoom_ >= 100 ? 36 : 60);
            for (int x = -mod(cx, T); x < ww; x += T) SDL_RenderDrawLine(r_, x, 0, x, wh);
            for (int y = -mod(cy, T); y < wh; y += T) SDL_RenderDrawLine(r_, 0, y, ww, y);
        }
        lineColor(r_, edlook::kOverlay, 110);  // page borders (16 tiles), like the original's page system
        const int page = T * Level::kPageTiles;
        for (int x = -mod(cx, page); x < ww; x += page) SDL_RenderDrawLine(r_, x, 0, x, wh);
        for (int y = -mod(cy, page); y < wh; y += page) SDL_RenderDrawLine(r_, 0, y, ww, y);
    }
    const json& raw = viewer_.levelData();
    // Items in their cells (inside a block they are hidden in play, so the editor shows a small icon on the block).
    if (!hideItems_)
        for (const char* itemKey : {"Item", LevelViewer::kEnemyBlockKey})  // enemies inside blocks get the same small badge
        if (auto it = raw.find(itemKey); it != raw.end() && it->is_array())
            for (const json& o : *it) {
                const int idx = o.value("Index", -1);
                if (idx < 0) continue;
                const int x = (idx % lv.widthTiles) * T - cx, y = (idx / lv.widthTiles) * T - cy;
                if (x < -T || x > ww || y < -T || y > wh) continue;
                const PaletteEntry* e = editorEntry(o.value("Type", 0));
                const bool inBlock = lv.tileAt(idx % lv.widthTiles, idx / lv.widthTiles) != 0;
                if (!inBlock) continue;  // loose items (coins...) are drawn by the level itself, as in play
                if (!e || !drawIcon(e->icon, x + 4, y + 4, 8, 230))  // a small, transparent preview of the contents
                    outline(r_, {x + 4, y + 4, 8, 8}, L().marker);
            }
    // Map objects the game draws from other data: start point (palette icon), pipe exits (index).
    int exitsBefore = 0;
    if (!hideObjects_)
        if (auto it = raw.find("MapObject"); it != raw.end() && it->is_array())
            for (const json& o : *it) {
                const int exitNo = pipeexits::number(o, exitsBefore);
                if (exitNo >= 0) ++exitsBefore;
                const int type = o.value("Type", 0), x = o.value("X", 0) * T - cx, y = o.value("Y", 0) * T - cy;
                if (type == 1003) {
                    drawIcon(16, x, y);
                    if (modern()) {  // START: Mario's real start (drag it like any object)
                        const int w = skin_.font().textWidth("START") + 4;
                        fillRect(r_, {x + 8 - w / 2, y - 11, w, 10}, 0x1F9D55, 235);
                        skin_.text(r_, "START", x + 8, y - 10, 0xFFFFFFFF, BitmapFont::Align::Center, BitmapFont::Style::Plain);
                    }
                }
                else if (type == 1006) {
                    outline(r_, {x, y, T, T}, L().selection);
                    skin_.text(r_, std::to_string(exitNo), x + 8, y + 4, edlook::argb(edlook::kOverlay),
                               BitmapFont::Align::Center, BitmapFont::Style::Outline);
                }
            }
    // Test start (PlayBot)
    float startX = -1, startY = -1;
    if (auto d = raw.find("Design"); d != raw.end() && d->is_object())
        if (auto p = d->find("PlayBot"); p != d->end() && p->is_object()) {
            startX = p->value("X", 0.0f);
            startY = p->value("Y", 0.0f);
            const int x = static_cast<int>(startX) - cx, y = static_cast<int>(startY) - cy;
            if (modern()) {  // the TEST flag: a pole and a pennant (drag it; right-click clears it)
                fillRect(r_, {x - 1, y - 28, 2, 28}, 0xFFFFFF, 230);
                fillRect(r_, {x + 1, y - 28, 8, 6}, 0x2D7FF9, 235);  // the pennant
                const int w = skin_.font().textWidth("TEST") + 4;
                fillRect(r_, {x - w / 2, y - 40, w, 10}, 0x2D7FF9, 235);  // the label above it, clear of the blocks
                skin_.text(r_, "TEST", x, y - 39, 0xFFFFFFFF, BitmapFont::Align::Center, BitmapFont::Style::Plain);
            } else {
                outline(r_, {x - 6, y - 16, 12, 16}, L().marker, 200);
                skin_.text(r_, "T", x, y - 13, edlook::argb(L().marker), BitmapFont::Align::Center, BitmapFont::Style::Outline);
            }
        }
    // Show boundary (Home > Options): the level's edges, the row the camera keeps below the screen, and the play
    // view (Options > View size at 100%) the camera opens on at the start point.
    if (showBoundary_) {
        const int lw = lv.widthTiles * T, lh = lv.heightTiles * T;
        const uint32_t edge = modern() ? 0xFFD800u : L().danger;  // the original editor's yellow line
        outline(r_, {-cx, -cy, lw, lh}, edge);
        if (modern()) outline(r_, {-cx + 1, -cy + 1, lw - 2, lh - 2}, edge, 120);
        lineColor(r_, edge, 140);
        SDL_RenderDrawLine(r_, -cx, lh - 16 - cy, lw - cx, lh - 16 - cy);
        if (auto it = raw.find("MapObject"); it != raw.end() && it->is_array())
            for (const json& o : *it)
                if (o.value("Type", 0) == 1003) { startX = o.value("X", 0) * T + T / 2.0f; startY = (o.value("Y", 0) + 1) * T; break; }
        if (startX >= 0) {
            const ScreenLayout& s = screenLayout();
            const double vx = std::clamp(startX - s.viewW / 2.0, 0.0, std::max(0.0, lw - static_cast<double>(s.viewW)));
            const double maxY = lh - (s.viewH + 16.0);
            const double vy = std::clamp(startY - s.viewH * 0.65, std::min(0.0, maxY), std::max(0.0, maxY));
            const SDL_Rect cam{static_cast<int>(vx) - cx, static_cast<int>(vy) - cy, s.viewW, s.viewH};
            outline(r_, cam, L().marker, 200);
            skin_.text(r_, "Camera", cam.x + 3, cam.y + 3, edlook::argb(L().marker), BitmapFont::Align::Left, BitmapFont::Style::Outline);
        }
    }
    // Show trail: the last test's path.
    if (showTrail_ && trailStage_ == viewer_.stage() && trail_.size() > 1 && modern()) {
        // A thin continuous line in the accent (Anthony: "like a really thin line", was dots): drawn in device pixels,
        // 1 px (2 px from 4 device px per world px up), not the world's chunky scaled pixels.
        float sx = 1, sy = 1;
        SDL_RenderGetScale(r_, &sx, &sy);
        SDL_Rect vp;
        SDL_RenderGetViewport(r_, &vp);
        const SDL_Rect dvp{static_cast<int>(std::lround(vp.x * sx)), static_cast<int>(std::lround(vp.y * sy)),
                           static_cast<int>(std::lround(vp.w * sx)), static_cast<int>(std::lround(vp.h * sy))};
        SDL_RenderSetScale(r_, 1, 1);
        SDL_RenderSetViewport(r_, &dvp);
        const kit::Argb a = kit::look().accent;
        SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r_, (a >> 16) & 0xFF, (a >> 8) & 0xFF, a & 0xFF, 220);
        std::vector<SDL_FPoint> pts;
        pts.reserve(trail_.size());
        for (const auto& p : trail_) pts.push_back({(static_cast<float>(p[0]) - cx + 0.5f) * sx, (static_cast<float>(p[1]) - 1.5f - cy) * sy});
        SDL_RenderDrawLinesF(r_, pts.data(), static_cast<int>(pts.size()));
        if (sy >= 4) {  // 2 px on big screens so it still reads
            for (SDL_FPoint& q : pts) q.y += 1;
            SDL_RenderDrawLinesF(r_, pts.data(), static_cast<int>(pts.size()));
        }
        SDL_RenderSetScale(r_, sx, sy);  // vp is in the scaled units: the scale first, then the viewport
        SDL_RenderSetViewport(r_, &vp);
    } else if (showTrail_ && trailStage_ == viewer_.stage() && trail_.size() > 1) {
        lineColor(r_, L().danger, 220);
        for (size_t i = 1; i < trail_.size(); ++i)
            SDL_RenderDrawLine(r_, static_cast<int>(trail_[i - 1][0]) - cx, static_cast<int>(trail_[i - 1][1]) - 1 - cy,
                               static_cast<int>(trail_[i][0]) - cx, static_cast<int>(trail_[i][1]) - 1 - cy);
    }
    drawReplay(cx, cy);  // Replay: the last test's Mario walking it again (#85b)
    if (viewer_.stage() == 0) drawBotOverlay(cx, cy);  // the level bot's last answer: stuck / beaten tag, ghost
    // Selection: box and resize handle of the selected object, boxes of the others.
    const bool blink = (ticks_ / 15) % 2 == 0;
    auto drawSel = [&](const ObjRef& ref, bool primary) {
        const Extent ex = extentOf(ref);
        if (ex.box.w <= 0) return;
        const SDL_Rect rc{ex.box.x - cx - 1, ex.box.y - cy - 1, ex.box.w + 2, ex.box.h + 2};
        outline(r_, rc, blink || !primary ? edlook::kOverlay : L().marker, primary ? 255 : 180);
        if (primary && ex.resizable) {
            const int hx = ex.horizontal ? ex.box.x + ex.box.w - 1 : ex.box.x + ex.box.w / 2;
            const int hy = ex.vertical ? ex.box.y + ex.box.h - 1 : ex.box.y + ex.box.h / 2;
            const int hs = std::max(4, static_cast<int>(4 / screenLayout().worldPx));
            fillRect(r_, {hx - cx - hs / 2, hy - cy - hs / 2, hs, hs}, L().marker);
        }
    };
    for (const ObjRef& r : extraSel_) drawSel(r, false);
    if (selected_.valid()) drawSel(selected_, true);
    if (region_.valid()) {
        SDL_Rect rc{region_.x0 * T - cx, region_.y0 * T - cy, (region_.x1 - region_.x0 + 1) * T, (region_.y1 - region_.y0 + 1) * T};
        fillRect(r_, rc, L().selection, 0x40);
        outline(r_, rc, L().selection);
        if (drag_ == Drag::RegionMove && (moveDX_ || moveDY_)) {  // where it will go
            rc.x += moveDX_ * T;
            rc.y += moveDY_ * T;
            outline(r_, rc, edlook::kOverlay, blink ? 255 : 120);
        }
    }
    if (shape_) {  // line / rectangle ghost
        for (const auto& [tx, ty] : shapeCells()) {
            const SDL_Rect rc{tx * T - cx, ty * T - cy, T, T};
            if (shapeErase_) fillRect(r_, rc, L().danger, 0x70);
            else if (!viewer_.drawTile(static_cast<uint16_t>(current_.type), rc.x, rc.y)) fillRect(r_, rc, L().selection, 0x70);
            outline(r_, rc, edlook::kOverlay, 120);
        }
    }
    int wx, wy;
    if (mode_ == Mode::Edit && !shape_ && worldAt(mouseX_, mouseY_, wx, wy)) {
        const int x = wx / T * T - cx, y = wy / T * T - cy;
        if (tool_ == Tool::Draw || tool_ == Tool::Fill) {
            if (groupOfType(current_.type) == ObjectGroup::Tile) viewer_.drawTile(static_cast<uint16_t>(current_.type), x, y);
            else {  // a custom enemy shows its own picture under the cursor (as its palette tile does); the icon if it has none
                const std::string tpl = current_.tpl;
                if (!(tpl.rfind("lib:", 0) == 0 ? drawLibraryIcon(tpl.substr(4), {x, y, T, T}) : !tpl.empty() && viewer_.drawCustomIcon(tpl, {x, y, T, T})))
                    drawIcon(current_.icon, x, y, 16, 180);
            }
            outline(r_, {x, y, T, T}, edlook::kOverlay, 200);
        } else if (tool_ == Tool::Erase) {
            outline(r_, {x, y, T, T}, L().danger);
        } else {
            outline(r_, {x, y, T, T}, edlook::kOverlay, 140);
        }
    }
}

// Show inputs (Home > Options): the keys held during a test, bottom left.
void Editor::drawInputs() {
    const PlayerInput& in = viewer_.heldInput();
    const struct { const char* label; bool on; } keys[] = {{"<", in.left}, {">", in.right}, {"^", in.up},
                                                           {"v", in.down}, {"J", in.jump}, {"R", in.run}};
    int x = 4;
    const int y = uiH() - 16;
    for (const auto& k : keys) {
        fillRect(r_, {x, y, 11, 11}, k.on ? L().accent : L().bg, 0xD0);
        outline(r_, {x, y, 11, 11}, L().border, 160);
        skin_.text(r_, k.label, x + 6, y + 2, k.on ? edlook::accentText() : edlook::text(), BitmapFont::Align::Center, false);
        x += 13;
    }
}

void Editor::drawPanel(const char* title, const std::vector<Field>& fields, const json& data, int focus, UiRect rc) {
    if (modern()) {
        // The editor kit look at the editor's size (b6-polish3: Stage settings / Custom blocks drew the old 8 px pixel font,
        // huge next to the Small editor): window + header strip, kit rows like the Properties panel. Same geometry as the
        // classic window (16 u title, kRow rows; panelRow / panelLeftArrowX shared with handlePanelEvent).
        // rc, the rows and the mouse are menu-area units (events arrive minus menuX / menuY); kit::beginScaled draws on the
        // whole canvas (it drops the menu viewport), so every kit shape is moved by (ox, oy) (review: it sat up-left).
        if (!abilitySheetTried_) { abilitySheetTried_ = true; abilities::loadImprovedSheet(viewer_.dataDirs(), abilitySheet_); }
        SDL_Texture* cardTex = paletteTex_ && !abilitySheet_.frames.empty() ? paletteTex_->get(abilitySheet_.image) : nullptr;
        struct CardIcon { int value; std::string label; int x, y; };
        std::vector<CardIcon> cards;
        kit::loadFonts(r_);
        kit::setPixelFont(&skin_);
        const ScreenLayout& sl = screenLayout();
        kit::beginScaled(r_, static_cast<float>(sl.uiScale));
        const float ox = static_cast<float>(sl.menuX), oy = static_cast<float>(sl.menuY);
        const kit::Look& K = kit::look();
        constexpr float kPTxt = kPanelTxt, kPHead = 16.0f;
        const kit::FRect win{rc.x + ox, rc.y + oy, static_cast<float>(rc.w), static_cast<float>(rc.h)};
        kit::window(r_, win);
        kit::headerStrip(r_, {win.x, win.y, win.w, kPHead});
        kit::icon(r_, kit::Icon::Gear, win.x + 10, win.y + kPHead / 2, 8, K.accent, true);
        kit::textMid(r_, kit::fit(title, 7, win.w - 30, kit::Weight::Bold), win.x + 19, win.y, kPHead, 7, K.text, kit::Align::Left, kit::Weight::Bold);
        const int top = rc.y + 16;
        const int first = panelFirstRow(static_cast<int>(fields.size()), focus, rc);
        int shown = 0;
        for (size_t i = static_cast<size_t>(first); i < fields.size(); ++i) {
            const int y = top + static_cast<int>(i - static_cast<size_t>(first)) * kRow;
            if (y + kRow > rc.y + rc.h) break;
            ++shown;
            const Field& fd = fields[i];
            const bool f = static_cast<int>(i) == focus;
            const kit::FRect hit = panelRow(rc, y, kRow);  // menu-area units, as the clicks and mouseX_ are
            const bool hov = hit.contains(static_cast<float>(mouseX_), static_cast<float>(mouseY_));
            const kit::FRect row = hit.moved(ox, oy);  // where it is drawn
            kit::propRow(r_, anim::id("edpanel.row", static_cast<uint32_t>(i - static_cast<size_t>(first)) + 1), row, {hov, false, f, false});
            float labelX = row.x + 4;
            if (fd.kind == Field::Bit && !fd.values.empty() && cardTex) {  // ability row: its improved card, drawn after the kit pass
                const int ih = kRow - 1, iw = std::max(1, ih * 34 / 42);
                cards.push_back({fd.values[0], fd.label, static_cast<int>(hit.x) + 1, y});  // menu-area units (the menu viewport)
                labelX += iw + 3;
            }
            const bool steps = (fd.kind != Field::Text && fd.kind != Field::Music) || !fd.options.empty();
            const std::string v = fieldValue(fd, data);
            const float valR = row.r() - (steps ? 9.0f : 4.0f);
            const float leftX = panelLeftArrowX(row, v, steps);
            kit::textMid(r_, kit::fit(fd.label, kPTxt, leftX - 5 - labelX - 2, kit::Weight::Bold), labelX, row.y, row.h, kPTxt,
                         f ? K.textBright : K.text, kit::Align::Left, kit::Weight::Bold);
            kit::textMid(r_, kit::fit(v, kPTxt, row.w * 0.5f), valR, row.y, row.h, kPTxt, f ? K.textBright : K.textDim, kit::Align::Right);
            if (steps) {  // the < > the clicks and Left / Right step
                kit::icon(r_, kit::Icon::Left, leftX, row.cy(), 6, f ? K.accent : K.iconOff);
                kit::icon(r_, kit::Icon::Right, row.r() - 4.5f, row.cy(), 6, f ? K.accent : K.iconOff);
            }
        }
        if (static_cast<int>(fields.size()) > shown && shown > 0)
            pane::scrollbar(r_, {win.r() - 3.5f, top + oy, 2, static_cast<float>(rc.y + rc.h - top - 2)}, static_cast<float>(first),
                            static_cast<float>(shown), static_cast<float>(fields.size()), false);
        kit::end(r_);  // back to the menu viewport and the UI scale
        for (const CardIcon& c : cards) {  // the cards in menu-area UI units (the menu viewport, outside the kit canvas)
            const int ih = kRow - 1, iw = std::max(1, ih * 34 / 42);
            abilities::Card card{c.value, abilities::kindOf(c.value), c.label};
            abilities::drawImprovedCard(r_, cardTex, abilitySheet_, card, c.x, c.y, static_cast<float>(iw) / 40.0f, static_cast<float>(ih) / 42.0f);
        }
        return;
    }
    edlook::window(r_, skin_, rc, title);
    const int top = rc.y + 16;
    const size_t first = static_cast<size_t>(panelFirstRow(static_cast<int>(fields.size()), focus, rc));
    for (size_t i = first; i < fields.size(); ++i) {
        const int y = top + static_cast<int>(i - first) * kRow;
        if (y + kRow > rc.y + rc.h) break;
        const bool f = static_cast<int>(i) == focus;
        if (f) fillRect(r_, {rc.x + 3, y - 1, rc.w - 6, kRow}, L().hover);
        int labelX = rc.x + 6;
        if (fields[i].kind == Field::Bit && !fields[i].values.empty()) {  // ability row: the improved card (face-on frame) as an icon
            if (!abilitySheetTried_) { abilitySheetTried_ = true; abilities::loadImprovedSheet(viewer_.dataDirs(), abilitySheet_); }
            if (paletteTex_ && !abilitySheet_.frames.empty())
                if (SDL_Texture* t = paletteTex_->get(abilitySheet_.image)) {
                    const int ih = kRow - 1, iw = std::max(1, ih * 34 / 42);
                    abilities::Card card{fields[i].values[0], abilities::kindOf(fields[i].values[0]), fields[i].label};
                    if (abilities::drawImprovedCard(r_, t, abilitySheet_, card, rc.x + 4, y - 1, static_cast<float>(iw) / 40.0f, static_cast<float>(ih) / 42.0f)) labelX += iw + 4;
                }
        }
        skin_.text(r_, fields[i].label, labelX, y, f ? edlook::focus() : edlook::text(), BitmapFont::Align::Left, false);
        std::string v = fieldValue(fields[i], data);
        if (v.size() > 18) v = v.substr(0, 17) + "~";
        if ((fields[i].kind != Field::Text && fields[i].kind != Field::Music) || !fields[i].options.empty()) v = "< " + v + " >";
        skin_.text(r_, v, rc.x + rc.w - 6, y, edlook::text(), BitmapFont::Align::Right, false);
    }
}

void Editor::renderWorld(double alpha) {
    if (renderResets_ != LevelViewer::renderResets()) dropTexturesAfterReset();  // device lost: no dead textures drawn
    viewer_.render(mode_ == Mode::Playtest ? alpha : 1.0);
    if (mode_ == Mode::Theme) return;  // the sample stage of the previews; the menu covers it
    if (mode_ != Mode::Playtest) drawOverlays();
    if (mode_ != Mode::Playtest && modern()) drawEdFx();
    if (fxTicks_ > 0) drawSwitchFx();
    else captureFrame();
}

void Editor::renderUi() {
    syncCustomPalette();
    if (renderResets_ != LevelViewer::renderResets()) dropTexturesAfterReset();
    drawUi();
    if (ask_.open && !modern()) {  // the classic layout: the question box over the game-style UI
        kit::setMinTextScale(0);
        drawHomeAsk();
    }
    if (fx_.active()) fx_.draw(r_, uiW(), uiH());
}

void Editor::drawUi() {
    MVR_PROF(19, "ed:ui");
    struct TextFloor {  // Small UI: the editor's text keeps Medium's size; the game's screens never see it
        explicit TextFloor(float s) { kit::setMinTextScale(s); }
        ~TextFloor() { kit::setMinTextScale(0); }
    } textFloor(modern() ? screenLayout().editorTextScale : 0.0f);
    if (!modern() || mode_ == Mode::Playtest || mode_ == Mode::Theme) updateResizeCursor(false);  // only the shell sets one
    if (mode_ == Mode::Playtest) {
        // MVR_CLEAN=1: only the game itself in the picture, for trailers (--record); 2 = no HUD either
        static const int clean = std::getenv("MVR_CLEAN") ? std::atoi(std::getenv("MVR_CLEAN")) : 0;
        if (clean < 2) viewer_.renderHud();
        if (viewer_.dialogue().on)  // the dialogue box (D14, kit), as in the game
            viewer_.setDialogueLayout(drawDialogue(r_, skin_, viewer_.dialogue(), anim::reduceMotion()));
        drawClassicDialogueText(r_, skin_, viewer_.classicDialogueText());  // the Classic box's text, smooth (Beta 6 #29)
        if (clean) return;
        if (showInputs_) drawInputs();
        if (botBusy() && modern()) drawBotHud();  // "Checking: try 2 of 3, 45%" + Stop
        const std::string back = PadPrompts::active ? std::string(padButtonLabel(PadButton::Start, PadPrompts::style)) + ": back to editor"
                                                    : "F5 / Esc: back to editor";
        if (modern()) {  // a small pill in the corner at the editor's text size (Anthony: the old 4x pixel hint was huge)
            const ScreenLayout& sl = screenLayout();
            const float scale = std::max(1.0f, std::max(1, (sl.outH + 60) / 300) - 0.5f);  // the editor's Medium
            const kit::Canvas cv = kit::beginScaled(r_, scale);
            const kit::Look& K = kit::look();
            const bool pad = PadPrompts::active;
            const std::string keys = pad ? std::string(padButtonLabel(PadButton::Start, PadPrompts::style)) : std::string("F5 / Esc");
            const float ks = 5.0f, kw = kit::textW(keys, ks, kit::Weight::Bold) + 6, tw = kit::textW("back to editor", ks);
            const float w = kw + tw + 12, h = 13, x = cv.w - w - 8;
            float y = cv.h - h - 8;  // inside the safe margin
            // Beta 6.5 #27: a HUD with a bottom bar (SMB3's panel + 3 item cards) owns the bottom edge: the pill sits just
            // above the bar instead of over the cards (the bar's top as the HUD draws it, ScreenLayout::bottomBarTopPx).
            if (const int barUnits = viewer_.hudBottomBarUnits(); barUnits > 0) {
                ScreenLayout withBar = sl;
                withBar.bottomBarUnits = barUnits;
                y = std::min(y, static_cast<float>(withBar.bottomBarTopPx()) / cv.scale - h - 4);
            }
            kit::roundFill(r_, {x, y, w, h}, h / 2, kit::withAlpha(K.window, 0.78f));
            kit::roundFill(r_, {x + 3, y + 2.5f, kw, h - 5}, 2, K.button);
            kit::textMid(r_, keys, x + 3 + kw / 2, y, h, ks, K.text, kit::Align::Center, kit::Weight::Bold);
            kit::textMid(r_, "back to editor", x + kw + 7, y, h, ks, K.textDim);
            kit::end(r_);
        } else {
            skin_.text(r_, back, uiW() - 4, uiH() - 12, edlook::argb(edlook::kOverlay), BitmapFont::Align::Right, BitmapFont::Style::Outline);
        }
        if (modern() && toasts_.size()) {  // toasts raised while testing ("Test from here...")
            kit::beginScaled(r_, static_cast<float>(screenLayout().uiScale));
            toasts_.update(anim::lastDt());
            toasts_.draw(r_, static_cast<float>(uiW() - 6), static_cast<float>(uiH() - 20));
            kit::end(r_);
        }
        return;
    }
    if (mode_ == Mode::Theme) {
        // The pictures this frame shows (previewFor fills it): kept until the next render, so every tick between two
        // renders (GameLoop runs up to 5) works in the same order (b6-pickerperf review: it was cleared each tick).
        previewSeen_.clear();
        previewFrame_.rendered();
        if (modern()) { drawThemeKit(); return; }
        edlook::fill(r_, {0, 0, uiW(), uiH()}, L().bg);
        drawThemeMenu();
        if (toastTicks_ > 0) skin_.text(r_, toast_, uiW() / 2, 4, edlook::text(), BitmapFont::Align::Center, BitmapFont::Style::Plain);
        return;
    }
    if (modern()) drawShell();
    else if (ribbon_) drawRibbon();
    else hoverName_.clear();
    if (!modern() && selected_.valid() && mode_ == Mode::Edit)
        if (json* o = objectJson(selected_)) {
            const PaletteEntry* e = paletteEntry(o->value("Type", 0));
            const std::string title = e ? e->name : std::to_string(o->value("Type", 0));
            drawPanel(title.c_str(), objectFields(*o), *o, panelFocus_, propertyRect());
        }
    if (!modern()) drawStatus();

    // Pop-ups: a dim over the whole canvas, then the 416x240 menu area.
    const ScreenLayout& s = screenLayout();
    const SDL_Rect area{s.menuX, s.menuY, W, H};
    if (mode_ != Mode::Edit) {
        edlook::dim(r_, uiW(), uiH());
        SDL_RenderSetViewport(r_, &area);
    }
    switch (mode_) {
        case Mode::Menu: {
            if (modern()) { drawEscMenuKit(); break; }
            const UiRect b = menu_.bounds();
            edlook::window(r_, skin_, {b.x - 16, b.y - 22, b.w + 32, b.h + 32}, "Editor");
            for (size_t i = 0; i < menu_.items.size(); ++i) {  // themed rows (UiMenu::draw is the game's look)
                const UiButton& it = menu_.items[i];
                const bool f = static_cast<int>(i) == menu_.focus();
                edlook::rowBack(r_, {it.rect.x - 2, it.rect.y - 2, it.rect.w + 4, it.rect.h + 4}, f, false);
                skin_.text(r_, it.label, it.rect.x + it.rect.w / 2, it.rect.y + (it.rect.h - 8) / 2,
                           f ? edlook::accentText() : edlook::text(), BitmapFont::Align::Center, false);
            }
            break;
        }
        case Mode::Settings:
            drawPanel(("Stage settings: " + LevelViewer::stageName(viewer_.stage())).c_str(), settingsFields(),
                      viewer_.levelData(), settingsFocus_, settingsRect());
            break;
        case Mode::Open:
            openList_.draw(r_, skin_);
            break;
        case Mode::ObjectList: drawObjectList(); break;
        case Mode::Costume: if (modern()) drawCostumeKit(); else drawCostumePicker(); break;
        case Mode::Manage: drawManage(); break;
        case Mode::ThemeSettings:
            drawPanel(("Theme settings: " + StyleCatalog::displayName(viewer_.level().gameTheme)).c_str(), themeSettingsFields(), ts_.view, ts_.focus, settingsRect());
            break;
        case Mode::CustomBlocks:
            drawCustomBlocksList();
            drawPanel("Custom blocks", customBlockFields(), cbView_, cbFocus_, cbPanelRect());
            break;
        case Mode::PixelArt: drawPixelArt(); break;
        case Mode::EnemyTemplate: drawEnemyTemplate(); break;
        case Mode::Music: musicPicker_.draw(r_, skin_); break;
        case Mode::Pictures: drawPictures(); break;
        case Mode::Prompt: drawPrompt(); break;
        default: break;
    }
    SDL_RenderSetViewport(r_, nullptr);
    if (keysOpen_ && mode_ == Mode::Edit) drawKeySheet();
    else if (ctx_.open && mode_ == Mode::Edit) { if (modern()) drawContextKit(); else drawContext(); }
    else if (mode_ == Mode::Edit && !modern()) drawHoverBubble();  // the kit look's hover tip is the shell's (one tip only)
    if (toastTicks_ > 0 && !modern())  // over the level: outlined
        skin_.text(r_, toast_, uiW() / 2, canvasTop() + 4, edlook::argb(edlook::kOverlay), BitmapFont::Align::Center, BitmapFont::Style::Outline);
}

}  // namespace mvr
