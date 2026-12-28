#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <nlohmann/json.hpp>
#include "engine/assets/Sprite.h"
#include "engine/platform/Screen.h"
#include "engine/render/TextureCache.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/editor/Palette.h"
#include "game/editor/EnemyTemplateEditor.h"
#include "game/editor/MusicPicker.h"
#include "game/editor/NewThings.h"
#include "game/editor/LevelBot.h"
#include "game/editor/PixelArtEditor.h"
#include "game/editor/PreviewHashes.h"
#include "game/editor/PreviewSchedule.h"
#include "game/editor/StageTools.h"
#include "game/editor/shell/DockLayout.h"
#include "game/editor/shell/Hotbar.h"
#include "game/states/LevelViewer.h"
#include "game/states/MenuScreens.h"
#include "game/ui/SceneTransition.h"

union SDL_Event;
struct SDL_Renderer;

namespace mvr {

class TrueTypeFont;

// paletteEntry() plus the set-costume items 2801+N (named after the costume; game/editor/EditorCostumes.cpp).
const PaletteEntry* editorEntry(int type);
// The palette entry an object IN a level shows as: editorEntry(its Type), except a Lift (6003) whose BridgeType is a Fall value
// (9 / 10) is the "Falling Lift" tile (kFallingLiftType; #106).
constexpr int kFallingLiftType = 6103;  // ours: placing it adds a Lift (6003) with BridgeType 10 (Fall, after once: the blue deck)
const PaletteEntry* editorEntryOf(const nlohmann::json& object);

// The in-app level editor, laid out like the original SFMB MapEditor v8.3 (docs/editor.md) but drawn in the game's own
// UI style, inside the game: building and play-testing use the same engine.
//
// Original and Revival share the same editing shell and saved workspace.
//   Modern (default, ours; Adobe / Mario Maker style, game/editor/EditorDock.cpp), drawn at the editor UI scale
//   (View > UI scale Small / Medium / Large, ScreenLayout::editorUi):
//     menu bar        File Â· Edit Â· View Â· Stage Â· Play drop-downs with each command's key
//     tool strip      left: Select, Draw, Eraser, Fill, Pick, Hand (drag scrolls), Test start, Zoom + / -
//     dock            right, tabs Objects | Props | Layers; Tab key or the arrow collapses it.
//                     Objects: search box, category chips (the ribbon tabs + Themes), Recent and Favourites rows
//                     (middle-click or Ctrl+click an icon to pin it), the category's icon grid with tool tips.
//                     Props: the selected object's settings, else the stage settings. Layers: sub-stages, lock /
//                     hide, grid, and the object list (click jumps there).
//   Original uses the MapEditor ribbon and icons. The old pixel strip is for legacy tests only.
// Screen (the world view follows Options > View and the editor zoom; the UI is drawn over it at the UI scale,
// engine/platform/Screen.h):
//   ribbon tabs     Home Â· General Â· Blocks Â· Items Â· Enemy Â· Gizmos Â· Events Â· Etc (the original ribbon's tabs)
//   ribbon strip    Home/General: command buttons; palette tabs: the original's buttons with DesignPalette icons,
//                   grouped by panel. A button holding several types (the original's drop-down) shows a corner mark;
//                   right-click it to pick the next type. Tab key hides the ribbon. Hovering a button shows its key.
//   canvas          the level (zoom 100 / 75 / 50 / 25 %: Ctrl+wheel, = and -, Home tab buttons; ours)
//   property panel  the selected object's settings (right side)
//   status bar      mode Â· object name Â· GAME x,y Â· TILE x,y Â· stage Â· camera (the original's status bar fields)
//
// Tools (original): Select (drag an object, drag a tile region, drag inside a region to move it, Shift+click adds
// objects to the selection, drag a selected pipe / platform / lift's yellow handle to resize it), Draw (armed by a
// palette button), Eraser, Fill ("Fill here with selected Tile"), Test start ("PlayBot": where Start test begins),
// Pick (middle click).
// Keys (original where they don't clash): F5 / Space start-stop test, Ctrl+F5 test from the start point, Esc cancel /
// menu, Del delete, E eraser, S select, F fill, W winged and P / keypad + power-up on the selected enemy, F2 live text
// edit, Ctrl+F object list, ` / 1-4 main / sub stages, Ctrl+Z/Y undo/redo, Ctrl+C/X/V copy/cut/paste, Ctrl+N new,
// Ctrl+O open, Ctrl+S save, Ctrl+Shift+S save as, G grid, Tab ribbon, arrows / wheel scroll (Shift+wheel: vertical),
// = / - zoom (Ctrl+0: 100%).
class Editor {
public:
    enum class Action { None, Exit, PlayInGame };

    Editor(SDL_Renderer* r, LevelViewer& viewer, const UiSkin& skin, std::string saveDir);
    ~Editor();

    void open();
    // A toast from outside the editor (Open in Editor: "Editing a copy: ..."), shown after open().
    void notice(std::string text) { toast(std::move(text)); }
    void handleEvent(const SDL_Event& e);
    Action tick();
    // World pass (Window::beginWorld, screenLayout().worldW x worldH): the level and the grid / markers over it.
    void renderWorld(double alpha);
    // UI pass (Window::beginUi, UI units): ribbon, status bar, property panel, pop-ups. Mouse events must already be
    // in UI units (Window::toUi).
    void renderUi();
    // Right-click menu on a placed object / block / tile (EditorContext.cpp): its properties, Delete, Copy, ...
    bool contextOpen() const { return ctx_.open; }
    bool searchActive() const { return searching_; }
    // F1 or ? : the keyboard cheat sheet over the editor (any key or click closes it).
    bool keySheetOpen() const { return keysOpen_; }
    // The hover bubble's lines (one per line; empty when none shows), for tests.
    std::string hoverText();
    // A play-test transition is running (enter: circle open; goal / death / Esc: fade out, then back, fade in).
    bool transitioning() const { return fx_.active(); }

    bool playtesting() const { return mode_ == Mode::Playtest; }
    // Writes the open level to MyLevels/.AutoSave now if it has unsaved edits (the one-minute auto-save does the same).
    // Called when the app goes to the background (Android HOME / app switch), where the system may kill it. True if written.
    bool autoSaveNow();
    // Game pad (app/main.cpp drives it with synthetic keys and mouse events): true on the canvas with no pop-up,
    // and next / previous ribbon tab for the shoulder buttons.
    bool editing() const { return mode_ == Mode::Edit; }
    // A text prompt is open (save name, a value, a search): the app types it on its on-screen keyboard with a pad.
    bool prompting() const { return mode_ == Mode::Prompt || (mode_ == Mode::EnemyTemplate && tplEd_.editingText()); }
    std::string promptLabel() const { return mode_ == Mode::EnemyTemplate ? tplEd_.editLabel() : promptLabel_; }
    std::string promptValue() const { return mode_ == Mode::EnemyTemplate ? tplEd_.editBuffer() : promptText_; }
    void answerPrompt(const std::string& text, bool ok);  // ends the prompt like Enter (ok) or Esc
    // The style / theme as the picker lists them (ours, b6-kitdlg): a level naming a "<Style> DEMO2" pack or SML1GB keeps that
    // name in its file, the picker shows the official style's entry (StyleCatalog::twinOf) and the matching theme in it.
    std::pair<std::string, std::string> pickerPair(const std::string& style, const std::string& theme) const;
    // Picker state, for tests: the highlighted style, and the highlighted theme card's name ("" when the picker is closed).
    std::string pickerStyleSelected() const { return mode_ == Mode::Theme && themeStyle_ >= 0 && themeStyle_ < static_cast<int>(themeStyles_.size()) ? themeStyles_[static_cast<size_t>(themeStyle_)] : std::string(); }
    std::string pickerThemeSelected() const;
    // Pad in the pixel art editor, the enemy template editor and the music picker (their own mappings). False: the app's
    // default pop-up keys apply (d-pad arrows, A Enter, B / Back / Start Esc).
    bool padPopup(int button, bool down);
    void pixelArtResult(PixelArtEditor::Result r);  // Save / Cancel from the pixel art editor
    void cycleTab(int dir);
    int zoom() const { return zoom_; }           // canvas zoom in percent (100, 75, 50, 25)
    void setZoom(int pct, bool announce = true);  // announce: the "Zoom n%" toast
    void stepZoom(int dir) { zoomStep(dir); }    // one zoom step (+1 closer, -1 further out): pad LT / RT
    // Action::PlayInGame ("In game" test): the saved level to start in the normal game flow.
    size_t playLevelIndex() const { return playIndex_; }
    // Options "Reduce motion": no style-switch sweep.
    void setReduceMotion(bool on) { reduceMotion_ = on; }
    // Called with the open level's code when the player picks File > Upload level online. Returns at once (the upload
    // runs on a worker thread); main shows the result with showMessage().
    // The level pictures for the Open list's detail pane (main's LevelThumbnails; main pumps them while picking() is true).
    void setThumbnails(LevelThumbnails* t) { thumbs_ = t; }
    bool picking() const { return mode_ == Mode::Open; }
    void setUploadHook(std::function<void(const std::string& levelKey, const std::string& code)> hook) { uploadHook_ = std::move(hook); }
    void showMessage(std::string text) { toast(std::move(text)); }
    // Beta 7: the style picker's "Get more styles..." button (shown only when set): main opens the Theme Packs screen.
    void setMorePacksHook(std::function<void()> hook) { morePacks_ = std::move(hook); }
    // Beta 7 (review item a): styles the signed list offers that are not installed, listed under "Not installed" in the
    // style picker (kit look, Styles tab). `list` is asked each time the picker opens; `get` starts the download of packId.
    struct MissingStyle {
        std::string style, packId;  // the style's name, the pack that carries it (MarioCore for SMB)
        std::string size;           // the whole download, its requires included ("90.4 MB"; "" = not known)
        std::string title;          // the pack's own title from the list ("Creeper's NSMBU"; "" = the style's name)
        std::string iconPath;       // the pack's server picture as Theme Packs cached it ("" = none yet: a cloud)
        bool restart = false;       // installed this run, but its data folder is read only from the next start
    };
    // `get` returns false when the download could not start (another one running): the row stays offered.
    void setNotInstalledHooks(std::function<std::vector<MissingStyle>()> list, std::function<bool(const std::string&)> get) {
        missingList_ = std::move(list);
        getPack_ = std::move(get);
    }
    // A download batch ended (ok or failed): the picker's rows stop saying "Downloading..." and the group is read again.
    void packDownloadsDone();
    bool switchEffectRunning() const { return fxTicks_ > 0; }

    // --- the D7 shell (EditorShell.cpp): dockable panels, Mario Maker hotbar, Minecraft inventory, popover ---
    // Layout presets (Window menu / title bar): 0 Simple (hotbar + inventory, no docked panels), 1 Pro (palette left,
    // Properties + Layers right, Minimap + Objects below). Classic is setClassicLayout(true).
    void setShellPreset(int preset);
    int shellPreset() const { return shellPreset_; }
    bool inventoryOpen() const { return invOpen_; }
    void toggleInventory();
    // The level bot (EditorBot.cpp, Beta 5.5): Play > Can this be beaten? / Watch bot play / Bot settings.
    struct BotResult {
        int verdict = 0;  // 0 nothing yet, 1 beaten, 2 stuck
        int tries = 0, ticks = 0;
        std::string text;                          // "The bot beat it in 1500 ticks" / "The bot got stuck: a wall 3 tiles high"
        float stuckX = 0, stuckY = 0;              // where it ended (feet, world px) on stage 0
        std::vector<std::array<float, 2>> path;    // the best try's path (feet) on stage 0
    };
    bool botBusy() const { return botRun_.kind != BotRun::Kind::None; }
    void watchBot() { botStart(true); }  // "Watch bot play" (the --bot-watch launch flag)
    bool botSettingsOpen() const { return botOpen_; }
    BotSettings& botSettings() { return botSet_; }
    int botTicksRun() const { return botRun_.tick; }   // the running try's tick count (tests: watch speed)
    int botTriesRun() const { return botRun_.attempt; }
    std::vector<PaletteEntry> shownVariantsForTests(int tab, int panel, int button) const { return shownVariants(tab, panel, button); }
    std::string uiPrefsPathForTests() const { return (std::filesystem::path(saveDir_) / "editor_ui.json").string(); }
    const BotResult& botResult() const { return botRes_; }
    bool popoverOpen() const { return pop_.open; }
    // Pad (game/screens/AppInput.cpp onEditorPad): LB / RB cycle the hotbar (ribbon tabs in the classic layout), X opens
    // the popover under the cursor, Back toggles box select, Start opens the menu, Y plays.
    void hotbarCycle(int dir);
    void popoverAtMouse();
    // Pad d-pad / right stick: scroll the view while held (dx, dy in -1..1), even with a selection (arrow keys nudge it).
    void padScroll(int dx, int dy) { scrollX_ = dx; scrollY_ = dy; }
    // Switch the open level to another game style through the editor's own path (a theme that style has).
    void switchStyle(const std::string& style);
    // Whether a palette type shows in this style (its DesignPalette art; tiles always). Tests.
    bool paletteShows(int type) const {
        const PaletteEntry* e = editorEntry(type);
        return e && !iconMissing(*e);
    }
    // The palette's "Custom" tiles follow the open level's templates; the generic "Custom Enemy" tile opens the template
    // editor instead of arming a brush.
    void syncCustomPalette();
    bool armCustom(const std::string& id);  // arms that template's tile; false when the level has none
    // "My library": saved enemies in <saveDir>/EnemyLibrary, usable in any level.
    bool saveToLibrary(const std::string& templateId);
    // Tests: arm a palette pick, place at a world point, is the template editor open.
    void armTypeForTests(int type) { armType(type); syncCustomPalette(); }
    bool placeForTests(int wx, int wy) { return applyDraw(wx, wy, true); }
    bool objectAtForTests(int wx, int wy) const { return objectAt(wx, wy).valid(); }
    // Shots: the palette tab that holds a "Custom" panel, scrolled by `scroll` UI pixels.
    void showCustomPaletteForTests(int scroll) {
        for (size_t t = 0; t < paletteTabs().size(); ++t)
            for (const PalettePanel& p : paletteTabs()[t].panels)
                if (std::string(p.name) == "Custom") tab_ = static_cast<int>(t) + 3;
        panelScroll_[static_cast<int>(dock::Panel::Palette)] = scroll;
    }
    bool enemyTemplateOpenForTests() const { return mode_ == Mode::EnemyTemplate; }
    void openContextForTests(const char* group, int index) { ctx_ = {}; ctx_.open = true; ctx_.kind = 0; ctx_.ref = {group, index}; ctx_.x = 40; ctx_.y = 30; }
    const nlohmann::json& enemyTemplateWorkingForTests() const { return tplEd_.working(); }
    int placeSounds() const { return placeSoundCount_; }
    bool themeMenuOpen() const { return mode_ == Mode::Theme; }  // tests: the theme picker
    bool stageSettingsOpen() const { return mode_ == Mode::Settings; }  // tests: the Stage settings window (Stage properties)
    bool themeListView() const { return themeList_; }
    bool costumeMenuOpen() const { return mode_ == Mode::Costume; }  // tests: the costume picker
    void selectItemCellForTests(int cell) { selItemCell_ = cell; selected_ = {}; }
    const std::vector<std::string>& themeStyleListForTests() const { return themeStyles_; }
    int themeGroupForTests() const { return themeGroup_; }
    UiRect themePreviewControlForTests(int direction) const;  // -1 previous, 0 apply, 1 next
    UiRect themeTabForTests(int group) const { return themeTabHits_[group]; }
    void selectObjectForTests(const char* group, int index) { selItemCell_ = -1; selected_ = {group, index}; extraSel_.clear(); }
    std::string propertyForTests(nlohmann::json& o, const std::string& key, int dir = 0);
    // Tests: the Color row of a pipe object: true when it is a value list (names + stored ints), filled in.
    bool pipeColourRowForTests(const nlohmann::json& pipe, std::vector<std::string>& names, std::vector<int>& values) const {
        for (const Field& f : objectFields(pipe))
            if (f.key == "Color") { names = f.options; values = f.values; return f.kind == Field::Enum; }
        return false;
    }
    // The title bar's Home button (ours, replaces the red "M"): back to the title screen, after Save / Don't save /
    // Cancel when there are unsaved changes. The app reads takeGoHome() with Action::Exit.
    bool takeGoHome() { const bool h = goHome_; goHome_ = false; return h; }
    bool homeAskOpen() const { return ask_.open; }
    // Leaving the editor with unsaved edits (Anthony lost edits): "Save changes to <level>?" Save / Don't save / Cancel,
    // for every way out (Exit, Home, Esc menu > Exit, File > Open / New, closing the window). The edits are also written
    // to MyLevels/.AutoSave first. `then` runs after Save or Don't save; Cancel stays.
    void askLeave(std::function<void()> then);
    bool hasUnsaved() const { return dirty_; }
    bool askOpen() const { return ask_.open; }
    void markDirtyForTests() { markDirty(); }
    std::string settingForTests(const std::string& key, int dir = 0) {  // a Stage settings row: its text, after dir steps
        for (const Field& f : settingsFields())
            if (f.key == key) { if (dir) stepField(f, viewer_.levelData(), dir, false); return fieldValue(f, viewer_.levelData()); }
        return "(no row)";
    }
    void editPropertyForTests(nlohmann::json& o, const std::string& key) {  // Enter / a click on an object's row
        for (const Field& f : objectFields(o)) if (f.key == key) { editField(f, &o, [this](const std::string&) { viewer_.objectsChanged(); }); return; }
    }
    bool themeSettingsOpenForTests() const { return mode_ == Mode::ThemeSettings; }
    void themeSettingForTests(const std::string& key, const nlohmann::json& value) { ts_.view[key] = value; themeSettingsChanged(key); }
    void openPicturesForTests() { openPictures(nullptr, nullptr, {}, false); }
    bool newForTests(const std::string& key) const { return news_.isNew(key); }  // has a NEW tag (NewThings.h)
    void inventoryForTests(const std::string& query) { if (!invOpen_) toggleInventory(); invQuery_ = query; }
    bool pointAtForTests(int type) {  // the mouse on that tile of the open inventory
        for (const DockHit& h : invHits())
            if (h.cmd == "inv" && h.entry.type == type) { mouseX_ = h.rc.x + h.rc.w / 2; mouseY_ = h.rc.y + h.rc.h / 2; return true; }
        return false;
    }
    void themePickerForTests() { openThemeMenu(); }
    bool commandOnForTests(const std::string& id) const { return commandOn(id); }
    bool picturesOpenForTests() const { return mode_ == Mode::Pictures; }
    size_t keptPicturesForTests() { loadFavouritePictures(); return favPics_.size(); }
    bool showTrail() const { return showTrail_; }
    void commandForTests(const std::string& id) { command(id); }
    void shellCommandForTests(const std::string& id) { shellCommand(id); }  // a ribbon / menu button of the modern layout
    bool saveAsForTests(const std::string& name) { return saveTo(name); }  // tests: Save as, no prompt
    // "Export for classic (2.1)" without the file dialog (#122): the open level, Revival-only data stripped, as the
    // original's .sfmb_map at `path`. The note ("Removed for 2.1: ...") is also a toast. False + toast on failure.
    bool exportClassicTo(const std::string& path, std::string* note = nullptr);
    bool exportOldMapTo(const std::string& path, std::string* note = nullptr);  // the same as a pre-2.1 .map (GH-79)
    // Save as: the name a typed name is saved under. A name taken in MyLevels by another level (any kind) becomes "<name> (2)".
    std::string saveAsName(const std::string& name) const;
    const std::string& lastSaveNote() const { return lastSaveNote_; }  // tests: the save note's feature line ("" = none)
    void setBackgroundPreviews(bool on) { bgPreviews_ = on; }      // tests: off unless a check wants it
    // The START marker's Character row (ours): the player's choice (GameConfig "Character", the same setting as Options >
    // Character), never stored in the level. The app sets these; without them the open viewer's character is used.
    void setCharacterHooks(std::function<std::string()> get, std::function<void(const std::string&)> set) {
        getCharacter_ = std::move(get);
        setCharacter_ = std::move(set);
    }
    bool backgroundPreviewsDone() const { return bgDone_; }
    bool backgroundPreviewsOn() const { return bgPreviews_; }       // tests: off by default (b6-pickerperf)
    void waitPreviewSaves() { pollPreviewSaves(true); }             // tests: new theme PNGs are written on a worker thread
    const char* backgroundStep() const { return bgStep_; }  // tests: what the last idle step did  // placement notes played so far (tests: one per stroke)
    void selectNone() { clearSelection(); region_ = {}; pop_.open = false; selItemCell_ = -1; }  // Esc without opening the menu
    void padSelectToggle();
    void playFromCursor();
    const Hotbar& hotbar() const { return hotbar_; }
    // The dock layout (tests).
    dock::Layout& dockLayout() { return *dock_; }
    // The canvas (the level view between the panels), UI units.
    UiRect canvasRect() const;

    // Original uses the same tools, dock and document as Revival.
    bool originalEditor() const { return originalEditor_; }
    void setOriginalEditor(bool on);
    // Legacy test harness only. No player-facing entry point enables the pixel strip.
    void setClassicLayout(bool on);
    bool classicLayout() const { return classic_; }
    // The Home / General / View ribbon buttons whose Phosphor icon is missing (no kit::Icon or no codepoint); empty = every
    // button has one (tests/editor_test.cpp). Their pictures do not depend on the UI size.
    std::vector<std::string> ribbonButtonsWithoutIcon() const;
    // Tests (editor UX piece 1 review): ids that appear in more than one of Home / General / View (should be none), every
    // id in those tabs, and how many palette cells of the open tab are on screen.
    std::vector<std::string> ribbonButtonsInTwoTabs() const;
    int ribbonButtonsInHomeTabs() const;
    int ribbonVisiblePaletteCells() const;
    // Editor size (Beta 6.5 #1): a percentage, 50..200 in steps of 5 (ScreenLayout::editorPercent, GameConfig
    // "EditorScalePercent"). View > Editor size: Smaller / Bigger (5% steps) / Default (100%); Preferences: the old
    // Small / Medium / Large as presets of it (85 / 100 / 120%).
    static constexpr int kSizeSmall = 85, kSizeMedium = 100, kSizeLarge = 120;
    void setEditorPercent(int pct);
    int editorPercent() const { return getEditorPct_ ? getEditorPct_() : editorPct_; }
    // The old editor_ui.json "Scale" (v6 and older) as its preset percent, or 0 when the file had none (EditorDock.cpp).
    int legacyEditorPercent() const { return legacyPct_; }
    // The app keeps the size in GameConfig (the same setting as Options > Editor size); without hooks (tests) the editor's own.
    void setEditorSizeHooks(std::function<int()> get, std::function<void(int)> set) {
        getEditorPct_ = std::move(get);
        setEditorPct_ = std::move(set);
    }
    void setUiScale(int s) { setEditorPercent(s == 1 ? kSizeSmall : s == 3 ? kSizeLarge : kSizeMedium); }  // preset 1 / 2 / 3
    // The preset the size is on (1 Small, 2 Medium, 3 Large), 0 = another percentage.
    int uiScale() const {
        const int p = editorPercent();
        return p == kSizeSmall ? 1 : p == kSizeMedium ? 2 : p == kSizeLarge ? 3 : 0;
    }
    // Title-bar menus (File .. Window), then the two lists with no title: File > Preferences and its Colour theme list.
    static constexpr int kTitleMenus = 6, kPrefsMenu = 6, kLookMenu = 7, kToolsMenu = 8;
    int openMenu() const { return menuOpen_; }  // the open drop-down (-1 none), for tests
    // Centre (UI units) of a modern-layout button, for tests and pad hints: "menu:N" (title), "item:<id>" (open drop-down),
    // "tool:<id>", a dock command ("dock:1", "search", "cat:3", "stage1", ...), "ctx:<id>" (an open right-click menu's
    // action: delete, copy, select, pick, fill, clear, costume), "pal:<type>" (Recent / Favourites /
    // search results) or "cell:N" (the Nth button of the category grid). False when it is not on screen.
    bool findButton(const std::string& id, int& x, int& y) const;
    // Where a palette type's icon comes from now: "tiles:<style>/<theme>" (tiles are drawn with the level's own tile
    // sheet) or the DesignPalette file of the open style / theme. Follows style and theme switches.
    std::string iconSource(int type) const;
    // The screen-layout editor scale for this frame: the modern layout's own size (Small / Medium / Large) on every editor
    // screen - editing, the Esc menu, the theme / music / costume pickers, Manage, prompts - else 0 (the game's UI size).
    // Only the play-test (the game's own view and HUD) and the Classic layout use the game's size. Beta 6 (Anthony: "when
    // you press escape, it changes the UI scale"): it was 0 outside Mode::Edit, so the Esc menu and every picker re-laid
    // the whole window out at the game's UI size slider and view (1080p: 3 px per unit and the game's Fill view instead
    // of Small's 3.25), and the editor behind them jumped.
    int layoutScale() const { return !classic_ && mode_ != Mode::Playtest ? 1 : 0; }
    // The fixed 416x240 pop-up screens: the editor size is capped so their menu area fits (ScreenLayout::editorFitMenu).
    bool fitMenuMode() const {
        return mode_ == Mode::Menu || mode_ == Mode::Settings || mode_ == Mode::Open || mode_ == Mode::Prompt ||
               mode_ == Mode::ObjectList || mode_ == Mode::Manage || mode_ == Mode::CustomBlocks || mode_ == Mode::PixelArt ||
               mode_ == Mode::EnemyTemplate || mode_ == Mode::Music || mode_ == Mode::Pictures || mode_ == Mode::ThemeSettings;
    }
    void syncLayout();  // screenLayout() editorUi / editorFitMenu for this mode, re-laid out when they change
    void applySavedUiSize();  // THE one place the editor size (saved Small / Medium / Large) is written into screenLayout() and laid out (#83 / #46)

    static constexpr int kMenuH = 12, kToolbarH = 18, kToolW = 18, kTabBarH = 12, kPanelTabH = 12, kShutW = 12;
    static constexpr int kTabH = 11, kStripH = 20, kStatusH = 10, kThemeBtnW = 32;
    // Zoom steps: whole screen pixels per game pixel (1x .. 2 x the window's base scale, at most 200%), then 75 / 50 /
    // 25% below 1x. At 1080p (base 4x): 200 175 150 125 100 75 50 25.
    std::vector<int> zoomSteps() const;
    // The zoom the editor opens at: the first whole-pixel zoom above 100% (one more screen pixel per game pixel).
    int comfortZoom() const;
    int savedZoom_ = 0;  // the zoom last chosen (editor_ui.json "Zoom"); 0 = none yet

private:
    enum class Mode { Edit, Playtest, Menu, Settings, Open, Prompt, ObjectList, Manage, Theme, Costume, PixelArt, EnemyTemplate, Music,
                      CustomBlocks, Pictures, ThemeSettings };
    enum class Tool { Select, Draw, Erase, Fill, PlayBot, Pick, Pan };
    enum class Drag { None, Object, Region, RegionMove, Resize, TestFlag };
    struct ObjRef {
        std::string group;
        int index = -1;
        bool valid() const { return index >= 0; }
        bool operator==(const ObjRef& o) const { return group == o.group && index == o.index; }
    };
    struct Region { int x0 = 0, y0 = 0, x1 = -1, y1 = -1; bool valid() const { return x1 >= x0 && y1 >= y0; } };
    struct Clip { int w = 0, h = 0; std::vector<uint16_t> tiles; nlohmann::json objects = nlohmann::json::object(); };
    struct Field {  // one row in the property / settings panels
        std::string key, label;
        enum Kind { Int, Float, Bool, Text, Enum, Choice, Music, Bit } kind = Int;  // Music: opens the music picker;
        // Bit: one bit (values[0]) of an int key, shown Yes / No (the ability cards' checkboxes)
        std::vector<std::string> options;  // Enum: labels for 0..n-1 (or values list); Choice / Text: string values
        std::vector<int> values;           // Enum: stored values (empty = 0..n-1)
        double step = 1, min = -1e9, max = 1e9;
    };
    // A resizable object's box (world pixels) and its handle: which keys a drag changes.
    struct Box { int x = 0, y = 0, w = 0, h = 0; };
    struct Extent { Box box; bool resizable = false; bool horizontal = false, vertical = false; };
    struct ListEntry { ObjRef ref; int itemIndex = -1; int type = 0; std::string name; int tx = 0, ty = 0; };

    // --- actions ---
    void pushUndo();
    void undo();
    void redo();
    void markDirty() { dirty_ = true; botRes_ = BotResult{}; }
    void save(bool askName, std::function<void()> then = nullptr);
    void saveToStagePack();  // File > Save to stage pack... (Beta 7, game/levels/PackMaker.h)
    bool saveTo(const std::string& name);
    void newLevel();
    void importLevel();  // native file picker: copy a .mmr / .map / .sfmb_map into MyLevels and open it
    void exportLevel();  // native save picker: a copy of the open level as .mmr (Revival's format, nothing stripped)
    void exportClassic(bool oldMap = false);  // native save picker: "Export for classic (2.1)" (#122), or an older .map (GH-79)
    void saveNote(const std::string& file, bool keptLegacy);  // the toasts after a save: name + Revival-only features
    std::string lastSaveNote_;
    void uploadLevelCode();  // level code -> the online server (via the hook set by main)
    void copyLevelCode();   // level code (game/levels/LevelCode.h) of the open level -> clipboard
    void enterLevelCode();  // level code from the clipboard -> MyLevels, opened
    void useLevelCode(const std::string& text);  // a typed or pasted code -> MyLevels, opened
    void togglePlaytest(bool fromStart = false);  // immediate (starting opens with a circle)
    // Ends the test behind a fade (ours; MapEditor.exe isn't decompiled): Esc / F5 quick, goal 30 frames after the
    // clear walk, death 20 frames like GameStateDie. Back in the editor at the camera spot, level as edited.
    void endPlaytest(int frames);
    void drawUi();
    // --- right-click menu (EditorContext.cpp). Original: MapEditor's right-click opens a context menu (its "Fill here
    // with selected Tile" command is known, docs/editor.md [C]); the rows here are ours. Right-drag erases. ---
    struct Context {
        bool open = false;
        int kind = 0;  // 0 object, 1 block contents (item), 2 tile
        ObjRef ref;
        int tx = 0, ty = 0, wx = 0, wy = 0;  // cell and world point clicked
        int x = 0, y = 0;                    // top-left (UI units)
        int focus = 0;                       // row: fields first, then actions
    };
    bool openContext(int sx, int sy);  // false when nothing is there
    std::vector<Field> contextFields() const;
    std::vector<std::pair<std::string, std::string>> contextActions() const;  // {id, label}
    UiRect contextRect() const;
    bool handleContextEvent(const SDL_Event& e);  // true when used (the menu is open)
    void contextAction(const std::string& id);
    void drawContext();
    void drawContextKit();                     // the D7 look of the same menu (actions only; settings: Properties)
    void showProperties();
    void runDemoScene(const std::string& scene);  // MVR_EDITOR_DEMO=ctx|multi|markers: a scene for screenshot checks                     // the Properties panel shown, open and in front (docked right if closed)
    // Hover bubble (ours): the mouse / pad cursor resting ~0.4 s on a placed object or a block with contents shows
    // what it is (icon, name, contents, a few settings) and "Right-click to edit". Read-only: editing stays on right-click.
    void drawHoverBubble();
    bool hoverContent(std::vector<std::string>& lines, int& iconType);
    uint64_t hoverSince_ = 0;  // tick of the last mouse move
    void toast(std::string text);
    void command(const std::string& id);
    void switchStage(int stage);
    void zoomStep(int dir);  // +1 closer, -1 further out; keeps the point under the mouse in place (over the canvas)
    void zoomAround(int pct, int ux, int uy);  // zoom keeping the world point under UI point (ux, uy) still
    void selectAll();                          // Ctrl+A: the whole stage as a tile region (tiles, items, objects)
    void armRecent(int slot);                  // Ctrl+1..9: the Recent palette slot
    void nextStage(int dir);                   // Ctrl+Tab / Ctrl+Shift+Tab: main and the sub-stages that exist
    void drawKeySheet();                       // F1 / ?: every key (EditorDock.cpp)
    // Beta 4.1 (ours):
    bool cameraSpawn(float& feetX, float& feetY) const;  // F5: a safe ground spot near the view centre
    void applyShape();                         // Shift+drag line / Ctrl+drag rectangle of the armed tile (or erase)
    std::vector<std::array<int, 2>> shapeCells() const;
    void dropOnto(int wx, int wy);             // a palette icon dragged onto the level
    static std::string tabLabel(const char* name);  // Mario Maker names: Blocks -> Terrain, Enemy -> Enemies
    std::string styleThemeText() const;        // "SMB / Athletic"
    void liveTextEdit();
    void playInGame();

    // --- canvas ---
    bool worldAt(int sx, int sy, int& wx, int& wy) const;  // screen -> world pixels, false over the UI
    int canvasTop() const { return !classic_ ? canvasRect().y : ribbon_ ? kTabH + kStripH : 0; }
    int canvasLeft() const { return classic_ ? 0 : canvasRect().x; }
    int canvasRight() const;
    int canvasBottom() const;
    ObjRef objectAt(int wx, int wy) const;
    nlohmann::json* objectJson(const ObjRef& ref);
    Extent extentOf(const ObjRef& ref);
    bool handleAt(const ObjRef& ref, int wx, int wy);  // on a resize handle of that object (sets resizeEdge_)
    int handleEdges(const ObjRef& ref, int wx, int wy);  // the handle under the point: kL | kR | kT | kB bits, 0 none
    std::vector<std::pair<int, std::array<int, 2>>> handlePoints(const ObjRef& ref);  // {edges, world point}
    bool onTestFlag(int wx, int wy) const;               // the TEST start flag (Design.PlayBot) is under the point
    bool iconMissing(const PaletteEntry& e) const;       // no art for it in the style's DesignPalette (hidden)
    bool resizeTo(int wx, int wy);  // true when the size changed
    // Tracks (6049, ours: EditorTracks.cpp)
    static constexpr int kTrackEnd = 32, kTrackStart = 64, kTrackSize = 128;  // their handles (beside kL.. kPath)
    static bool isTrack(const nlohmann::json& o);
    static Box trackBox(const nlohmann::json& o);
    static bool onTrack(const nlohmann::json& o, int wx, int wy);  // the point is on its line
    static std::vector<std::pair<int, std::array<int, 2>>> trackHandles(const nlohmann::json& o);
    bool resizeTrack(nlohmann::json& o, int handle, int wx, int wy);
    bool drawTrack(int wx, int wy, bool startOfStroke);
    bool drawTrackIcon(int type, float x, float y, float size);
    void liftOntoTrack(const nlohmann::json& o, Box& box) const;
    bool ridesTrack(const nlohmann::json& o) const;  // a lift or grinder that sits on a track
    bool applyDraw(int wx, int wy, bool startOfStroke);  // true when something was placed
    // Erases what is under a point, layer by layer: a point object (enemy, item object...), else the item, else the
    // tile, else a sized body only at its anchor tile (a tile inside a Semi Solid / Wall / Water never takes the body).
    void eraseAt(int wx, int wy);
    void eraseCell(int tx, int ty, bool item, bool tile);  // the item and / or tile of one cell (menu Delete)
    void fillAt(int tx, int ty);
    void pick(int wx, int wy);
    void deleteSelection();
    void copySelection(bool cut);
    void paste(int tx, int ty, bool undoable = true);
    void moveSelectedTo(int wx, int wy);
    void moveRegion(int dx, int dy);
    void clearSelection() { selected_ = {}; extraSel_.clear(); }
    void toggleSelectedKey(const char* key);
    bool locked(ObjectGroup g) const;
    bool lockedType(int type) const;  // an object type: Lock objects, or the lock of its own kind (below)
    void regionContents(int& tiles, std::vector<ObjRef>& objects) const;
    int contentOutside(int widthTiles, int heightTiles) const;  // what a smaller stage (bottom-left kept) would lose  // what the tile region selection holds

    // --- panels ---
    std::vector<Field> objectFields(const nlohmann::json& o) const;
    std::vector<Field> settingsFields() const;
    // Stage settings > Clear condition (EditorClearCondition.cpp): the level's MVRClearCondition list as rows with
    // virtual keys "MVRCC<slot>Type / Target / Object" and "MVRCCAdd"; the value / step / edit hooks take them.
    void addClearConditionFields(std::vector<Field>& f) const;
    bool clearCondValue(const Field& f, const nlohmann::json& data, std::string& out) const;
    bool clearCondStep(const Field& f, nlohmann::json& data, int dir, bool big);
    bool clearCondSet(const std::string& key, nlohmann::json& data, int value);  // a picked / typed value
    bool clearCondEdit(const Field& f, nlohmann::json* data, std::function<void(const std::string&)> changed);
    void clearCondObjects(clearcond::Type t, std::vector<std::string>& labels, std::vector<int>& values) const;
    int clearCondPlaced(const clearcond::Condition& c) const;  // how many the level can give, -1 = not counted
    // Stage settings > Tags (EditorTags.cpp): the original's level tags as switches, and the start of every new level.
    void addTagFields(std::vector<Field>& f) const;
    bool tagValue(const Field& f, const nlohmann::json& data, std::string& out) const;
    bool tagStep(const Field& f, nlohmann::json& data);
    void newLevelLikeThis(bool on);
    int abilityValue(const nlohmann::json& data) const;  // AbilityFlag as shown (settingsFields)
    std::string fieldValue(const Field& f, const nlohmann::json& data) const;
    void stepField(const Field& f, nlohmann::json& data, int dir, bool big);
    void editField(const Field& f, nlohmann::json* data, std::function<void(const std::string&)> changed);
    void prompt(std::string label, std::string value, std::function<void(const std::string&)> done);
    std::vector<std::string> stageNameChoices() const;

    // --- object list (Ctrl+F) and Manage ---
    void openObjectList();
    std::vector<ListEntry> listEntries() const;
    void jumpTo(const ListEntry& e);
    void handleListEvent(const SDL_Event& e);
    void drawObjectList();
    // Mystery shroom costume picker (game/editor/EditorCostumes.cpp). cellIndex: the block cell to change, or -1 for
    // the armed palette type.
    void openCostumePicker(int cellIndex);
    void applyCostume(int id);
    void handleCostumeEvent(const SDL_Event& e);
    void drawCostumePicker();
    struct CostumeThumb { SDL_Texture* tex = nullptr; int w = 0, h = 0; };
    SDL_Texture* costumeThumb(int id, bool make);  // frame 0 of the sheet, made once (memory only)
    void freeCostumeThumbs();
    struct ManageRow { std::string label, detail; int kind = 0, index = -1; };  // kind 0 template, 1 pixel art, 2 style, 3 new pixel art, 4 new template, 5 Pictures window
    std::vector<ManageRow> manageRows() const;
    void handleManageEvent(const SDL_Event& e);
    void drawManage();
    void layoutEscMenu();   // the Esc menu's rows: kit list (modern) or the original's pixel buttons (Classic)
    void drawEscMenuKit();  // the Esc menu in the kit, at the editor's size
    // Pixel art editor (game/editor/PixelArtEditor.cpp): index -1 = a new picture. Save writes the Texture entry back.
    void openPixelArt(int index);
    void handlePixelArtEvent(const SDL_Event& e);
    void commitPixelArt();
    void drawPixelArt();
    // Custom Enemy template editor (game/editor/EditorEnemyTemplate.cpp): index -1 = a new template. Save writes the template
    // (one undo step); Esc leaves without saving. "Draw picture" borrows the pixel art editor and comes back (pixelReturn_).
    void openEnemyTemplate(int index);
    // "Edit custom enemy": a placed one's settings and picture, or a Custom palette tile's template. Save updates the
    // placed copies; both come back to the stage (tplReturn_).
    void editPlacedEnemy(const nlohmann::json& obj);
    bool editCustomTile(const PaletteEntry& entry);  // false when the tile is not one of the level's templates
    Mode tplReturn_ = Mode::Manage;
    bool tplPlaced_ = false;                          // opened from a placed enemy
    nlohmann::json tplObjFields_, tplOpened_;         // its own keys, and the working copy as opened
    void handleEnemyTemplateEvent(const SDL_Event& e);
    void commitEnemyTemplate();
    void drawEnemyTemplate();
    // Theme settings (game/editor/EditorThemeSettings.cpp): the settings of the player's own copy of a style.
    std::filesystem::path ownThemeFile() const;
    void openThemeSettings();
    std::vector<Field> themeSettingsFields() const;
    void themeSettingsView();
    void themeSettingsChanged(const std::string& key);
    void saveThemeSettings();
    struct ThemeSettingsState {
        std::filesystem::path file;
        nlohmann::json settings, view;
        int focus = 0;
    } ts_;
    // Pictures window (game/editor/EditorPictures.cpp): the level's pixel art and My pictures, a picture row's and a frames row's
    // picker. f == nullptr: opened from Manage.
    void openPictures(const Field* f, nlohmann::json* data, std::function<void(const std::string&)> changed, bool multi);
    void handlePicturesEvent(const SDL_Event& e);
    void drawPictures();
    void closePictures();
    void finishPictures();
    void refreshPictures();
    void pickPicture(int i);
    void clearPictureThumbs();
    void drawPictureThumb(const nlohmann::json& entry, const std::string& key, SDL_Rect box);
    std::filesystem::path favouritePicturesFile() const;
    void loadFavouritePictures();
    bool saveFavouritePictures() const;
    bool toggleFavouritePicture(const nlohmann::json& entry);     // true: kept, false: taken out
    std::string addPictureToLevel(const nlohmann::json& entry);   // its ID in this level
    struct PicturesState {
        Mode back = Mode::Edit;
        nlohmann::json* data = nullptr;
        std::string key;
        std::function<void(const std::string&)> changed;
        bool multi = false, browse = false, undoDone = false;
        int tab = 0, focus = 0, top = 0;  // tab 0 this level, 1 My pictures; top: the first row shown
        std::vector<std::string> frames;
        nlohmann::json list = nlohmann::json::array();
    } pics_;
    struct PictureThumb { SDL_Texture* tex = nullptr; int w = 0, h = 0; };
    std::map<std::string, PictureThumb> picThumbs_;
    nlohmann::json favPics_;  // null until first read
    // Music picker (game/editor/EditorMusic.cpp, MusicPicker.h): field = a stage's "MVRMusic" or a BGM Area's "BGM".
    void openMusicPicker(const Field& f, nlohmann::json* data, std::function<void(const std::string&)> changed);
    void handleMusicEvent(const SDL_Event& e);
    void commitMusic(const std::string& id);
    std::string musicFieldText(const Field& f, const nlohmann::json& data) const;
    // --- Theme menu (Ctrl+T, Home > Theme): styles on the left, preview cards of the style's themes on the right ---
    void openThemeMenu();
    void closeThemeMenu();
    bool hasThemeGroup(int group) const;
    void setThemeTab(int group);
    void stepThemeTab(int direction);
    bool drawThemeTabs(int left, int right, int top, bool classic);
    void tickThemeMenu();
    void handleThemeEvent(const SDL_Event& e);
    void drawThemeMenu();
    void applyTheme(const std::string& style, const std::string& theme);
    SDL_Texture* previewFor(const std::string& style, const std::string& theme);  // nullptr while it is being made
    SDL_Texture* styleIcon(const std::string& style);
    const std::string* cachedIconTheme(const std::string& style) const;
    // via: the viewer that draws it (default: previewViewer(), never the open stage's viewer).
    bool makePreview(const std::string& style, const std::string& theme, bool keep, LevelViewer* via = nullptr);
    // Background theme pictures (ours, Anthony 2026-11-30: "takes such a long time to load"): while the editor sits idle
    // (1.5 s without input, Edit mode), one missing picture per frame for every style, drawn by the hidden preview-only
    // viewer (the open level is never touched). Off by default since b6-pickerperf (previewsched::kBackgroundPassDefault):
    // each picture held the UI thread 100-3000 ms, so the idle editor stuttered for half a minute and wrote ~900 PNGs.
    // The picker makes only what it shows; tests turn the pass on.
    void tickBackgroundPreviews();
    std::vector<std::string> bgStyles_;
    size_t bgNext_ = 0;
    int bgIdle_ = 0;
    bool bgDone_ = false;
    bool bgPreviews_ = previewsched::kBackgroundPassDefault;
    // b6-pickerperf: the picker's pictures are drawn by their own preview-only viewer, kept for the run (its catalog has the
    // styles' settings parsed; the open stage's viewer is never switched to a sample stage, so closing the picker and
    // applying a theme no longer set the stage up twice, and its parked style textures survive the picker).
    // 3DS (review of 200bb342): previewViewer() is the stage's viewer as before, so only one sheet set lives in memory.
    std::unique_ptr<LevelViewer> previewViewer_;
    LevelViewer& previewViewer();                   // what the picker / Themes strip draws with
    LevelViewer& ownPreviewViewer();                // the separate one (the background pass always uses it)
    void releasePreviewViewer();                    // small-memory platforms: frees the separate one (no-op on desktop)
    void syncPreviewViewer(LevelViewer& pv);        // the player's character and the HD option, as the stage's viewer has them
    std::string previewHeldStyle_;                 // the style previewViewer_ last drew (its sheets are loaded)
    struct WarmUp {                                 // the next picture to draw: its sheets decoding on the prefetch workers
        std::string key;
        std::vector<std::filesystem::path> files;
        int ticks = 0;
    } warm_;
    void endWarmUp();                               // forgets the decoded sheets nobody took
    previewsched::FrameWork previewFrame_;
    previewsched::Budget previewBudget_;
    struct PendingSave {                            // a new picture being encoded and written on a worker thread
        std::string style, theme, png;
        std::future<int> done;                      // 1 written, 2 written as .tmp but the rename failed (a reader had the file), 0 failed
        bool renameLeft = false;                    // 2 came back: the rename is tried again on later polls
        int tries = 0;
    };
    std::vector<PendingSave> previewSaves_;
    void pollPreviewSaves(bool wait = false);       // finished saves count as on disk; wait: all of them (tests, exit)
    std::function<std::string()> getCharacter_;
    std::function<void(const std::string&)> setCharacter_;
    std::string currentCharacter() const;
    bool goHome_ = false;
    struct Ask {  // the editor's question box (kit look): title, a line, buttons left to right; done(index); the last cancels
        bool open = false;
        std::string title, line;
        std::vector<std::string> labels;
        std::function<void(int)> done;
        int focus = 0;  // N-34: the focused button (Left / Right, a remote's D-pad); Enter / A picks it
    } ask_;
    void pressHome();
    void drawHomeAsk();
    bool handleHomeAsk(const SDL_Event& e);
    UiRect homeAskRect() const;
    UiRect homeAskButton(int k) const;
    void offerRestore();
    std::filesystem::path autoSavePath() const;  // MyLevels/.AutoSave/<world>.sfmb_map  // Editor::open: an auto-save newer than the level's file -> "Restore unsaved changes?"
    nlohmann::json* itemEntry(int cell);          // the Item-list entry in a cell (EditorRibbon.cpp)
    bool freeItemCell(int cell) const;  // the cell has no block: its item stands free
    nlohmann::json* wingsEntry(int cell);  // where the Wings button writes "Winged" (EditorRibbon.cpp), null = no button
    static UiRect itemMoveRect(UiRect rc, int k);  // the Movement row's Moves (0) / Stays still (1) buttons
    // The item's Wings button (Beta 6 #121, key "Winged"): under the Movement row for a free item, at the top for one in a block.
    static UiRect itemWingsRect(UiRect rc, bool freeItem) { return {rc.x + 6, rc.y + (freeItem ? 58 : 20), rc.w - 12, 13}; }
    static bool itemWinged(const nlohmann::json& entry) {
        const auto it = entry.find("Winged");
        return it != entry.end() && (it->is_boolean() ? it->get<bool>() : it->is_number() && it->get<double>() != 0);
    }
    // View > Theme in the kit look (the docked editor draws through kit::look()): the chosen EditorLook becomes the
    // kit's base while the editor draws; the game's own look comes back when the editor closes.
    int kitLook_ = -1;
    std::string kitStyle_ = "?";
    kit::Look savedKitBase_{};
    kit::Look kitSet_{};  // the look syncKitLook last gave the kit (a different kit::theme() = someone else set it)
    void syncKitLook();
    void restoreKitLook();
    std::map<std::string, SDL_Texture*> charHeads_;  // the Character list's heads (the avatar crop of each small sheet)
    SDL_Texture* characterHead(const std::string& name);
    const char* bgStep_ = "";
    bool previewOnDisk(const std::string& style, const std::string& theme);
    void trimPreviews();
    std::string styleHash(const std::string& style) const;
    std::string commandText(const std::string& id) const;  // the button label ("Theme" shows the stage's style/theme)
    // --- style switch effect (ours): the old frame wipes away left to right ---
    void captureFrame();
    void startSwitchFx();
    void drawSwitchFx();

    // --- modern layout (EditorDock.cpp) ---
    struct DockHit { UiRect rc; std::string cmd; PaletteEntry entry{0, "", -1}; int tab = -1, panel = -1, button = -1; };
    struct MenuItem { std::string id, label, key; };
    bool modern() const { return !classic_; }
    std::vector<MenuItem> menuItems(int menu) const;
    UiRect menuTitleRect(int menu) const;
    UiRect menuDropRect(int menu) const;
    bool commandOn(const std::string& id) const;
    void modernCommand(const std::string& id);
    void armEntry(const PaletteEntry& e, bool fromPalette);
    void pickVariant(const DockHit& b, int mouseButton);
    void toggleFavourite(int type);
    // The NEW tag (NewThings.h): drawn at the top left of rc while the thing is new; pointed: the mouse, a finger or the pad is on it.
    void newTag(const std::string& key, kit::FRect rc, bool pointed);
    void meetObjects();  // the objects there are now
    std::string newKey(const PaletteEntry& e) const { return NewThings::object(e.type, e.tpl, viewer_.styleName()); }
    bool drawEntryIcon(const PaletteEntry& e, int x, int y);  // tiles in the level's tile sheet, else the palette icon
    // Objects whose behaviour isn't built (objectStatus Todo; tiles always count as built) are greyed out and can't be
    // placed unless View > Show unfinished objects is on. Levels holding them still load and save them unchanged.
    bool unfinished(int type) const { return type >= 1000 && objectStatus(type) == ObjectStatus::Todo; }
    bool placeable(int type) const { return showUnfinished_ || !unfinished(type); }
    std::string statusNote(int type) const;  // tool-tip suffix: "", "  (partly built)", "  - Not in the game yet"
    void drawToolGlyph(int i, UiRect rc, bool on);
    // Smooth text for the modern layout (TrueTypeFont); falls back to the pixel font when no face was found.
    void uiText(std::string_view s, int x, int y, unsigned argb = 0xFFFFFFFF,
                BitmapFont::Align a = BitmapFont::Align::Left, bool shadow = false, int size = 9);
    int uiTextW(std::string_view s, int size = 9) const;
    void pasteHere();
    // --- the D7 shell ---
    struct PanelDrag {
        bool down = false, lifted = false;
        bool moveWindow = false;  // a floating window dragged by its header: the window itself follows the pointer
        dock::Panel panel = dock::Panel::Palette;
        uint32_t group = 0;
        int x0 = 0, y0 = 0, offX = 0, offY = 0, w = 0, h = 0;
        dock::DropTarget target;
    };
    struct Popover {
        bool open = false;
        ObjRef ref;
        int tx = 0, ty = 0;   // the tile it points at
        int focus = 0;
    };
    struct EdFx { int kind = 0; int wx = 0, wy = 0, w = 16, h = 16; float t = 0; };  // 0 pop, 1 puff, 2 flash
    void shellRelayout() const;                // dock_ laid out for this window (cached by size)
    dock::Rect shellArea() const;              // the window minus title bar, status bar and the Pro tool rail
    UiRect titleRect() const;
    UiRect statusRect() const;
    UiRect hotbarRect() const;                 // the floating hotbar plate (empty when hidden)
    UiRect hotbarSlotRect(int i) const;
    UiRect hotbarInvRect() const;              // the Inventory button at the hotbar's right end
    UiRect popoverRect() const;
    bool shellCovers(int x, int y) const;      // a shell surface (not the level) is under the point
    UiRect panelContent(const dock::Node* g) const;
    std::vector<DockHit> titleHits() const;    // menus, doc tab, undo / redo, play, layout, search
    std::vector<DockHit> statusHits() const;   // stage tabs, style button, zoom
    std::vector<DockHit> panelHits(dock::Panel p, UiRect rc) const;  // contents of one docked panel
    std::vector<DockHit> headerHits() const;   // tabs, collapse and menu buttons of every group
    void drawShell();
    void drawTitleBar();
    void drawStatusBar();
    void drawHotbar();
    void drawGroups();
    void drawPanelBody(dock::Panel p, UiRect rc);
    void drawPropGrid(const std::string& title, const std::vector<Field>& fields, const nlohmann::json& data, int focus, UiRect rc);
    void drawDockDrag();
    void drawPopover();
    void drawMinimap(UiRect rc);
    void drawCanvasChrome();                   // hover outline, readout chip, zoom / snap chips, trash, box select
    void drawEdFx();                           // world pass: pops, puffs, flashes
    void drawEntryIconAt(const PaletteEntry& e, float x, float y, float size);
    bool drawFallingLiftIcon(float x, float y, float size);  // #106: the blue deck (MapObject frames 0x86 + 0x88)
    bool handleShellEvent(const SDL_Event& e); // true when the shell used it
    bool handlePanelClick(const DockHit& h, int button, int x, int y);
    void shellCommand(const std::string& id);
    bool stageTool(const std::string& id);     // Stage > Stage tools (StageTools.cpp); false: not one of them
    void showProblem(size_t i);                // Check level: the i-th problem in the question box
    std::vector<stagetools::Problem> problems_;
    void openPopover(const ObjRef& ref, int tx, int ty);
    void addFx(int kind, int wx, int wy, int w = 16, int h = 16);
    void placeSound(int type);
    void duplicateSelection();
    void nudgeSelection(int dx, int dy);
    void armType(int type);                    // a hotbar / inventory pick: arm it as the brush
    // ribbon + property grid (EditorRibbon.cpp): the Demo 2.1 MapEditor layout in the kit look
    struct RibbonItem { std::string id, label; int size = 0; int tab = -1, panel = -1, button = -1; };  // 0 big, 1 small, 2 palette, 3 result
    struct RibbonGroup { std::string name; std::vector<RibbonItem> items; };
    // Ribbon tab numbers: 0 Home, 1 General, 2 View, then palette tab i is i + 3.
    static constexpr int kFirstPaletteTab = 3;
    std::string ribbonTabName(int t) const;
    std::vector<RibbonGroup> ribbonGroups(int tab) const;
    std::vector<DockHit> ribbonHits() const;
    UiRect ribbonDropRect(UiRect from, int n) const;
    void drawRibbonBar();
    void drawRibbonIcon(const std::string& id, float cx, float cy, float size, bool on);
    bool handleRibbonClick(int x, int y, int button);
    struct PropRow { int field = -1; std::string category; UiRect rc; };
    static constexpr int kPropTop = 37, kPropFoot = 22;
    static constexpr int kCardTileW = 40, kCardTileH = 60;  // an ability card tile in the property grid (art + name)
    void drawAbilityTile(const Field& f, UiRect rc, bool on, bool focus, bool hover);
    std::vector<PropRow> propRows(const std::vector<Field>& fields, bool stage, UiRect rc) const;
    void drawPropertyGrid(UiRect rc);
    void drawPropDrop();  // the open value list, above every panel
    bool handlePropertyGrid(const SDL_Event& e, UiRect rc);
    // inventory (EditorInventory.cpp)
    struct InvItem { int type = 0; std::string group; };
    struct InvCat { std::string name; int icon = 0; std::vector<InvItem> items; };
    std::vector<InvCat> invCategories() const;
    std::vector<InvItem> invShown(int& hidden) const;  // the open category, or search results across all
    UiRect invRect() const;
    std::vector<DockHit> invHits() const;
    void drawInventory();
    bool handleInventoryEvent(const SDL_Event& e);
    void loadUiPrefs();
    void saveUiPrefs() const;

    // --- input / drawing ---
    void handleEditEvent(const SDL_Event& e);
    // Returns true when the event was used by the panel.
    static int panelFirstRow(int count, int focus, UiRect rc);  // scrolled panels: first row shown
    bool handlePanelEvent(const SDL_Event& e, const std::vector<Field>& fields, nlohmann::json& data, int& focus,
                          UiRect rc, const std::function<void(const std::string&)>& changed,
                          bool kitRows = false);  // kitRows: drawPanel's modern rows (Stage settings / Custom blocks)
    void settingsChanged(const std::string& key);
    struct HitButton { UiRect rc; int tab = -1, panel = -1, button = -1; std::string command; };
    std::vector<HitButton> layoutStrip() const;
    // A palette button's types the open style allows (StyleRules); buttons with none are not shown.
    std::vector<PaletteEntry> shownVariants(int tab, int panel, int button) const;
    void drawRibbon();
    void drawStatus();
    void drawOverlays();
    void drawInputs();
    void drawPanel(const char* title, const std::vector<Field>& fields, const nlohmann::json& data, int focus, UiRect rc);
    bool drawIcon(int icon, int x, int y, int size = 16, uint8_t alpha = 255);
    SDL_Texture* paletteSheet();
    UiRect propertyRect() const;
    UiRect settingsRect() const;
    // Custom blocks panel (Mode::CustomBlocks; game/editor/CustomBlocksEdit.h): one block's properties, chosen by "Block", and the
    // Import TileSet / Clear overrides actions. cbView_ is the working copy the field panel edits.
    std::vector<Field> customBlockFields() const;
    void openCustomBlocks(int block = 0);  // the Custom blocks panel on block 0..7
    // Row 153: a Custom Block 900-907 the level has no picture for yet: its palette slot shows "+" and a click makes it.
    // Row 153: a slot is empty only while it is exactly the default (no picture AND every property untouched, the default
    // name included); a block with properties but no picture is a real block that can be picked and dragged (review).
    bool customBlockEmpty(int type) const {
        const CustomBlockDef* d = viewer_.customBlocks().def(type);
        if (!d) return false;
        const CustomBlockDef fresh{};
        return d->pixelArtId.empty() && d->bounceOnHit == fresh.bounceOnHit && d->canHurtPlayer == fresh.canHurtPlayer &&
               d->canKillEnemy == fresh.canKillEnemy && d->canKillPlayer == fresh.canKillPlayer &&
               d->collideWith == fresh.collideWith && d->friction == fresh.friction && d->strength == fresh.strength &&
               d->name == "Custom Block #" + std::to_string(type - CustomBlocks::kFirst + 1);
    }
    void customBlockChanged(const std::string& key);
    void importTileSetFromFile();
    nlohmann::json cbView_;
    int cbFocus_ = 0;
    // The dialog's left list (every tile, then 900-907): Index, the tile's own picture, its override picture (green = none).
    int cbListTop_ = 0;                 // first row shown
    UiRect cbListRect() const;          // the list, left of the panel
    UiRect cbPanelRect() const;         // the field panel in this mode (settingsRect moved right for the list)
    void drawCustomBlocksList();
    bool customBlocksListEvent(const SDL_Event& e);  // true when the list used the event

    SDL_Renderer* r_;
    LevelViewer& viewer_;
    const UiSkin& skin_;
    std::string saveDir_;
    std::filesystem::path libraryDir() const;
    void loadLibrary();
    bool drawLibraryIcon(const std::string& stem, SDL_Rect box);
    NewThings news_;
    std::map<std::string, nlohmann::json> library_;  // by file name (the tile "lib:<name>"); "@<name>": the open style's own (its EnemyLibrary folder)
    std::vector<std::string> libraryFrom_;           // the style's folders those came from
    struct LibraryIcon { PixelArtImage image; SDL_Texture* tex = nullptr; };
    std::map<std::string, LibraryIcon> libraryIcons_;  // each tile's first picture (unpacked once, not every frame)
    void clearLibraryIcons();
    const nlohmann::json* libraryEntry(const std::string& stem);  // the whole enemy: a style's own is read when first needed
    bool libraryDirty_ = true;
    std::unique_ptr<TrueTypeFont> uiFont_;
    Mode mode_ = Mode::Edit;
    Tool tool_ = Tool::Draw;
    UiMenu menu_;
    StageSelectScreen openList_;
    LevelThumbnails* thumbs_ = nullptr;

    // modern layout
    bool originalEditor_ = false;
    bool classic_ = false;
    int editorPct_ = ScreenLayout::kEditorPercentDefault;  // the size without the app's hooks (tests)
    int legacyPct_ = 0;  // editor_ui.json's old "Scale" as a percent (0 = none), for the one-time carry-over
    std::function<int()> getEditorPct_;
    std::function<void(int)> setEditorPct_;
    int menuOpen_ = -1;                // open drop-down (0 File .. 5 Window, 6 Preferences, 7 Colour theme), -1 none
    int menuFrom_ = 0;                 // the title menu Preferences was opened from (it drops down there, the title lit)
    int dockTab_ = 0;                  // 0 / 1 Props, 2 Layers (Objects is always the left palette)
    bool dockShut_ = false;            // collapsed to a thin strip
    bool bottomShut_ = false;          // Themes / assets strip collapsed
    int dockScroll_ = 0, layerScroll_ = 0;
    std::string search_;
    bool searching_ = false;           // typing goes to the search box
    std::vector<int> recent_, favs_;   // palette types
    bool showUnfinished_ = false;      // View > Show unfinished objects (testers): Todo objects can be placed
    bool smoothFont_ = true;           // View > Smooth UI font (TrueType); off = the game's pixel font
    bool showRecent_ = false;          // View > Recent row (off: nothing in the dock moves while you use it)
    int recentNext_ = 0;               // Recent is fixed slots: a new type fills the next slot, nothing reorders
    int panX_ = 0, panY_ = 0;          // Hand tool drag start (UI units) and camera then
    double panCamX_ = 0, panCamY_ = 0;
    bool panning_ = false;

    // the D7 shell
    mutable int ribbonContentW_ = 0;
    int ribbonDrop_ = -1;                      // palette button key whose variant list is open
    std::set<std::string> propClosed_;         // folded property categories
    std::string propSearch_;
    bool propSearching_ = false, propSplitDrag_ = false;
    int propFocus_ = 0;
    float propSplit_ = 0.5f;                   // Property | Value column split
    struct { bool open = false; int field = -1, scroll = 0; UiRect rc; } propDrop_;
    std::unique_ptr<dock::Layout> dock_;
    mutable int dockW_ = -1, dockH_ = -1;      // window size dock_ was laid out for
    mutable bool dockDirty_ = true;
    int shellPreset_ = 0;
    Hotbar hotbar_;
    bool hotbarOn_ = false;                    // Window > Hotbar (Mario Maker toolbar, off by default)
    std::map<int, int> panelScroll_;           // per dock::Panel
    PanelDrag pdrag_;
    uint32_t splitDragId_ = 0;                 // the splitter being dragged (by node id)
    int splitStart_ = 0, splitOffset_ = 0;    // initial pointer and distance from the actual divider
    float splitOriginalSize_ = 0;
    bool minimapDrag_ = false;
    nlohmann::json focusSaved_;                // Tab (focus mode): the layout to come back to (and to save meanwhile)
    size_t deleteUndoSize_ = 0;                // undo_.size() right after the last "Deleted" toast's step
    int slotDrag_ = -1;                        // a hotbar slot being dragged (reorder / off the bar)
    int dragType_ = 0;                         // an inventory item being dragged toward the hotbar
    int dragX0_ = 0, dragY0_ = 0;
    // --- the level bot (EditorBot.cpp) ---
    struct BotRun {
        enum class Kind { None, Check, Watch } kind = Kind::None;
        LevelBot bot;
        int attempt = 0, tick = 0, idle = 0;
        float bestX = -1e9f;                       // this try: furthest x on stage 0 (the idle counter's reference)
        float prog = 0;                            // this try: furthest progress (sub-stages count as further)
        float bestProg = -1;                       // over all tries
        std::vector<std::array<float, 2>> path, bestPath;
        float curPX = 0, curPY = 0, bestPX = 0, bestPY = 0;  // where the furthest point of this / the best try was
        std::string cause, bestCause;
        bool goalBlocked = false;                  // this try: the goal said "clear condition not met"
        std::string blockText;
        float accum = 0;                           // Watch: fractions of a tick left over (0.5x)
        float lastX = 0, lastY = 0;
        int lives0 = 0;
        int endDelay = 0;                          // Watch: frames left to watch the end before going back
        std::string character;                     // the character to give back
        int editStage = 0;                         // the sub-stage the user was editing
    };
    BotRun botRun_;
    BotResult botRes_;
    BotSettings botSet_;
    bool botOpen_ = false;
    // The settings window: a scrolling body (header, body, footer with the two run buttons), the shared Back top-left.
    mutable int botScroll_ = 0;                    // body scroll, UI units
    int botFocus_ = -1;                            // keyboard / pad focus: index into botHits() (-1 = none yet)
    bool botDragging_ = false, botDragMoved_ = false;
    int botDragY0_ = 0, botScroll0_ = 0;
    UiRect botBody() const;
    UiRect botFoot() const;
    UiRect botBackRect() const;
    int botContentH() const;
    void botReveal(int hit) const;                 // scroll so that hit is inside the body
    void botLoadFromLevel();                       // Design.Bot -> botSet_ (level fields; absent = defaults)
    void botSaveToLevel();                         // botSet_ -> Design.Bot (nothing stored while all are defaults)
    void botStart(bool watch);
    void botBeginAttempt();
    void botTick();
    void botEndAttempt(bool cleared, bool dead);
    void botFinish(bool cleared);
    void botShowResult();
    void botRestore();                             // hand the character back, sound on, bot off
    UiRect botStopRect() const;
    void botStop();                                // Stop button / Esc: back to the editor, no verdict
    void openBotSettings();
    std::vector<DockHit> botHits() const;
    UiRect botRect() const;
    void drawBotSettings();
    bool handleBotEvent(const SDL_Event& e);
    void botPress(const std::string& id);
    void drawBotHud();
    void drawBotOverlay(int cx, int cy);           // world pass: stuck marker + ghost
    std::string botStatusLine() const;
    bool invOpen_ = false;
    int invCat_ = 2, invScroll_ = 0, invFocus_ = 0;
    std::string invQuery_;
    Popover pop_;
    std::vector<EdFx> edFx_;
    int placeSoundCount_ = 0;                        // paint drag: the marimba climbs a note per tile
    kit::Toasts toasts_;
    bool boxSelecting_ = false, padSelect_ = false;
    int boxX0_ = 0, boxY0_ = 0;                // box select start (world px)
    bool rightErased_ = false;                 // this right press deleted something (no menu on release)
    int eraseCount_ = 0;                       // cells / objects this right press or drag erased (the toast)
    uint64_t lastEraseTick_ = 0;
    bool dragUndoPending_ = false;             // a grabbed object pushes its undo step once it moves
    int grabOffX_ = 0, grabOffY_ = 0;          // a grabbed object: its anchor relative to the press point (no jump)
    bool freeDrag_ = false;                    // Alt held when it was grabbed: pixel objects move freely (no snap)
    bool pickOnRelease_ = false;               // Alt+click without a drag: the eyedropper
    bool onBodyBorder(const ObjRef& ref, int wx, int wy);  // the border band of a sized body (Paint tool: grab it)
    bool pathEnd(const ObjRef& ref, int& ex, int& ey);     // a moving lift's travel end (box centre + MoveDistance)
    ObjRef altPrevSel_;                        // the selection before an Alt press (a pick puts it back)
    std::vector<ObjRef> altPrevExtra_;
    std::unique_ptr<LevelViewer::Snapshot> pendingSnap_;  // the state before a press; pushed once something changes
    std::string pendingWhat_;
    void beginPendingUndo(const std::string& what);
    void commitPendingUndo();  // the press changed something: its undo step goes in now
    int selItemCell_ = -1;                     // an item clicked (cell index): Properties shows it (costume...)
    int resizeEdge_ = 0;                       // the handle being dragged (kL / kR / kT / kB bits)
    int levelDrag_ = 0, levelDragPages_ = 0;   // 1 the level's right edge, 2 its top edge (drag to resize the stage)
    int levelEdgeAt(int x, int y) const;       // the stage size handle under a UI point: 1 right edge, 2 top, 0 none
    void updateResizeCursor(bool active);      // <-> / up-down over splitters, stage edges and resize handles; !active: arrow
    bool showUnavailable_ = false;             // View > Show objects with no art in this style
    mutable std::vector<uint8_t> paletteSlotEmpty_;  // per DesignPalette slot: nothing drawn there (Mario Maker rule)
    mutable std::set<int> paletteArtIcon_;  // platform types whose icon comes from the drawn art (row 159, paletteSheet)
    std::map<int, std::vector<uint32_t>> paletteArtCells_;  // their palette cells (ARGB), kept to decide again on a texture reload
    uint64_t paletteArtGen_ = ~0ull;                         // viewer texturesGeneration() paletteArtIcon_ was decided with
    // paletteSheet()'s fast path: the same style / theme / textures as last time -> the same sheet, no key strings built.
    std::string paletteFastStyle_, paletteFastTheme_, paletteName_;
    uint64_t paletteFastGen_ = ~0ull;
    std::string undoWhat_;                     // what the next pushUndo() is for (History panel)
    std::vector<std::string> undoNames_, redoNames_;

    // ribbon
    bool ribbon_ = true;
    int tab_ = 2;  // starts on the Blocks palette, like an armed Draw tool
    int stripScroll_ = 0;
    PaletteEntry current_{121, "Ground", 3};
    PaletteEntry prevBrush_{121, "Ground", 3};  // what was armed before the generic Custom Enemy tile
    std::map<int, int> variant_;  // chosen variant per palette button (key tab*10000 + panel*100 + button)
    // DesignPalette.png of the open style (style folder, BaseTheme, then Resources/Sprite; docs/editor.md)
    std::unique_ptr<TextureCache> paletteTex_;
    SpriteSheet abilitySheet_;      // the improved ability-card sheet (abilities::loadImprovedSheet), loaded on first use
    bool abilitySheetTried_ = false;
    std::string paletteKey_;

    // canvas state
    int mouseX_ = -1, mouseY_ = -1;
    bool leftDown_ = false, rightDown_ = false;
    bool rightDragged_ = false;          // right button: a drag erases, a click opens the menu
    int rightSX_ = 0, rightSY_ = 0, rightWX_ = 0, rightWY_ = 0;
    Context ctx_;
    bool keysOpen_ = false;                 // the F1 cheat sheet
    int keysScroll_ = 0, keysMaxScroll_ = 0;  // the sheet scrolls when the window is shorter than it
    int themeBarDrag_ = 0;                  // theme picker: 1 dragging the style list's scrollbar, 2 the grid's
    SDL_Texture* paletteClean_ = nullptr;   // DesignPalette with opaque cell backgrounds made transparent
    std::string paletteCleanKey_;
    bool spaceHeld_ = false, spacePanned_ = false;  // Space: play-test on release, unless Space+drag panned
    bool midDown_ = false;                  // middle button: a click picks, a drag pans
    int shape_ = 0;                         // 1 line (Shift+drag), 2 rectangle (Ctrl+drag) in Draw / Eraser
    bool shapeErase_ = false;
    int shapeX0_ = 0, shapeY0_ = 0, shapeX1_ = 0, shapeY1_ = 0;  // tiles
    bool paletteDrag_ = false;              // a palette icon is being dragged (drop it on a block / enemy)
    int dragFromX_ = 0, dragFromY_ = 0;
    bool skipSlash_ = false;                // "/" opened the search: drop its own text event
    int midWX_ = 0, midWY_ = 0;
    Drag drag_ = Drag::None;
    rail::Pen pen_;                         // the track being drawn
    int trackBase_ = -1, trackBend_ = -1;   // where its pieces start in the EventObject list; a curve's side
    int dragStartX_ = 0, dragStartY_ = 0;  // world px
    int moveDX_ = 0, moveDY_ = 0;          // region move: tiles
    bool grid_ = true;
    bool lockTiles_ = false, lockItems_ = false, lockObjects_ = false;
    bool lockSemi_ = false, lockPixel_ = false, lockWater_ = false;  // one kind of object only (2.0: a big platform or picture stays put)
    bool hideTiles_ = false, hideItems_ = false, hideObjects_ = false;
    int hideKinds_ = 0;  // LevelViewer::HideKind
    // Home > Options (original). The D7 layout shows the boundary (the original's yellow line) and the trail by default.
    bool showBoundary_ = true, showTrail_ = true, showInputs_ = false;
    std::vector<std::array<float, 2>> trail_;                         // last test's path (feet), on trailStage_
    int trailStage_ = 0;
    // Replay (bug #85b, where the Level bot button was): the last test run as a moving Mario. One picture per tick while
    // play-testing on trailStage_ (LevelViewer::lastPlayerPicture: his real frame, facing and power-up form); played back
    // over the stage in Edit mode, one per tick, the camera following him. replayPos_ < 0: not playing.
    std::vector<LevelViewer::PlayerPicture> replay_;
    int replayPos_ = -1;
    void toggleReplay();
    void tickReplay();
    void drawReplay(int cx, int cy);
    int scrollX_ = 0, scrollY_ = 0;
    double camX_ = 0, camY_ = 0;
    int zoom_ = 100;
    ObjRef selected_;
    std::vector<ObjRef> extraSel_;  // more selected objects (Shift+click)
    Region region_;
    Clip clip_;
    int panelFocus_ = 0, settingsFocus_ = 0;
    bool panelHasKeys_ = false;  // arrow keys go to the property panel (after clicking it)
    int editStage_ = 0;          // the stage being edited (play-tests may walk into another)

    // text prompt
    std::string promptLabel_, promptText_;
    std::function<void(const std::string&)> promptDone_;
    Mode promptReturn_ = Mode::Edit;
    int promptMouseX_ = -1, promptMouseY_ = -1;  // the kit prompt's pointer (UI units; game/ui/TextPromptDialog)
    int promptDown_ = 0;  // textprompt::Hit under the pointer at mouse-down (0 = none): a button acts only if released on the same one
    void drawPrompt();

    // object list / manage
    std::string listFilter_;
    int listFocus_ = 0, listScroll_ = 0;
    int manageFocus_ = 0;
    PixelArtEditor pixelArt_;
    EnemyTemplateEditor tplEd_;
    MusicPicker musicPicker_;
    Mode musicReturn_ = Mode::Edit;
    std::string musicKey_;
    nlohmann::json* musicData_ = nullptr;
    std::function<void(const std::string&)> musicChanged_;
    Mode pixelReturn_ = Mode::Manage;  // where the pixel art editor goes back to
    bool pixelFromNew_ = false;        // the picture it was opened on is a new one (the template editor adds its ID to the row)
    // costume picker
    std::vector<int> costumeIds_;  // -1 (Random), then every costume sheet number
    std::map<int, CostumeThumb> costumeThumbs_;
    int costumeFocus_ = 0, costumeScroll_ = 0, costumeCell_ = -1;
    int armedCostume_ = -1;  // one of ours (1000+) picked for the armed Mystery shroom: placed items get "MVRCostume"
    std::string costumeQuery_;        // kit picker: search by name or number
    bool costumeSearch_ = false;      // typing into it
    bool costumePoolTab_ = false;     // the "Random pool" tab (click ticks) instead of "Pick one"
    bool costumeUndoPushed_ = false;  // one undo step for the pool changes of one opening
    std::vector<int> costumeShown() const;  // the cards: Random first (Pick tab), then the costumes matching the search
    std::vector<int> costumePool() const;   // the stage's "CostumePool"
    void setCostumePool(const std::vector<int>& pool, int once);  // once: 0 / 1, or -1 to keep it
    void setCostumeSearch(bool on);
    void handleCostumeKit(const SDL_Event& e);
    void drawCostumeKit();
    // theme menu
    std::vector<std::string> themeStyles_;  // the shown tab's styles
    enum { BuiltInStyles, FanStyles, ExperimentalStyles, ThemeGroupCount };
    std::vector<std::string> themeGroups_[ThemeGroupCount];
    int themeGroup_ = BuiltInStyles;
    UiRect themeTabHits_[ThemeGroupCount]{};
    std::map<std::string, std::vector<std::string>> styleThemes_;
    std::map<std::string, SDL_Texture*> previews_;  // "style|theme" -> card picture
    // SDL_RENDER_DEVICE_RESET (LevelViewer::renderResets): the card pictures, palette sheets, heads, costume thumbnails and
    // toolbar art are dead textures; they are dropped and made again when next drawn.
    unsigned renderResets_ = LevelViewer::renderResets();
    void dropTexturesAfterReset();
    std::set<std::string> previewFailed_, previewQueued_, previewSeen_;
    mutable std::map<std::string, std::string> styleHashes_;  // styleHash memo
    std::vector<std::pair<std::string, std::string>> previewQueue_;
    std::map<std::string, bool> cacheValid_;        // style -> its ThemePreviews/<Style> PNGs match the data (per run)
    std::map<std::string, uint64_t> previewUsed_;   // "style|theme" -> tick last drawn (LRU for the textures)
    std::map<std::string, std::set<std::string>> previewOnDisk_;  // style -> theme names with a valid PNG (one dir listing)
    // b6-themespeed: fingerprints on a worker thread; until a style's is ready its saved pictures show anyway ("unchecked"), and
    // the ones that turn out stale are drawn again (kept on screen meanwhile).
    mutable PreviewHashes previewHashes_;
    std::map<std::string, std::set<std::string>> pngNames_;      // style -> theme names with a PNG file (any, checked or not)
    std::map<std::string, std::set<std::string>> stalePngs_;     // style -> PNGs older than the style's files (never loaded again)
    std::set<std::string> previewUnchecked_, previewRedraw_;     // "style|theme": shown before the check / to draw again
    bool hashKnown(const std::string& style);                    // the fingerprint is ready (never waits; starts the worker)
    bool pngExists(const std::string& style, const std::string& theme);
    void checkPreviews();                                        // unchecked pictures whose fingerprint came in
    int themeIdle_ = 0;                             // ticks since the last input in the theme menu
    int themeStyle_ = 0, themeCard_ = 0, themeScroll_ = 0, styleScroll_ = 0;
    bool themeGrid_ = false;
    std::string prefetchFocus_;                     // "style|theme" of the card under focus, and for how long (ticks)
    int prefetchHold_ = 0;
    bool prefetched_ = false;
    std::string themeQuery_;                        // theme picker search (kit look): filters the theme cards
    bool themeSearch_ = false;                      // typing into the search field
    bool themeList_ = false;                        // compact list instead of cards (editor_ui.json "ThemeList")
    std::map<std::string, std::future<SDL_Surface*>> previewLoads_;  // "style|theme" -> its PNG, decoded off the UI thread
    int previewWaitId_ = 0;                         // the "Loading previews" wait (engine/ui/Loading.h) while pictures are queued / decoding
    void syncPreviewWait(bool open);
    std::vector<std::string> themeCards() const;    // the focused style's themes, filtered by the search
    void setThemeSearch(bool on);
    void drainPreviewLoads();
    void drawThemeKit();                            // the picker in the kit look (modern layout)
    SDL_Texture* previewTarget_ = nullptr;
    // switch effect
    SDL_Texture* lastFrame_ = nullptr;  // the world as last drawn (before a style change)
    SDL_Texture* fxFrame_ = nullptr;    // the old look being wiped away
    int fxTicks_ = 0;
    bool reduceMotion_ = false;

    // undo (whole-level snapshots, like the original's snapshot buffer), one history per stage
    std::vector<LevelViewer::Snapshot> undo_, redo_;
    std::array<std::vector<LevelViewer::Snapshot>, LevelViewer::kStageCount> stageUndo_, stageRedo_;
    bool dirty_ = false;
    uint64_t lastAutoSave_ = 0;
    uint64_t lastAutoBak_ = 0;  // when the auto-save's .bak was last refreshed (0 = never): at most every 30 s

    SceneTransition fx_;
    std::function<void()> afterFx_;  // runs once a fade out has covered the screen
    bool exit_ = false, playInGame_ = false;
    size_t playIndex_ = 0;
    std::string toast_;
    std::function<void(const std::string&, const std::string&)> uploadHook_;
    std::function<void()> morePacks_;  // setMorePacksHook
    std::function<std::vector<MissingStyle>()> missingList_;   // setNotInstalledHooks
    std::function<bool(const std::string&)> getPack_;
    std::map<std::string, SDL_Texture*> missingIcons_;  // iconPath -> picture (nullptr = could not load); freed in ~Editor
    std::vector<MissingStyle> themeMissing_;  // the "Not installed" group (Styles tab, kit look), from missingList_ at open
    int missingSel_ = -1;                     // the focused not-installed row (-1 = an installed style has the focus)
    std::set<std::string> missingAsked_;      // packs whose download was started from the picker (the panel says so)
    int missingRows() const { return themeGroup_ == BuiltInStyles && !themeMissing_.empty() ? 1 + static_cast<int>(themeMissing_.size()) : 0; }
    int toastTicks_ = 0;
    std::string hoverName_;
    uint64_t ticks_ = 0;
    std::array<SDL_Texture*, 10> toolIcons_{};  // cached antialiased vector toolbar art
};

}  // namespace mvr
