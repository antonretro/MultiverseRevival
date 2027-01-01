#pragma once
#include <map>
#include <string>
#include <vector>
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/levels/PlayModes.h"
#include "game/states/MenuScreens.h"

struct SDL_Renderer;

namespace mvr {

// Screens for the title's "Stage Pack" and "Challenge" cards (logic in game/levels/PlayModes.h), on the D1 UI kit
// (engine/ui/Kit.h, D13): a glass window with a header strip and a footer strip like Options, kit buttons, chips, a
// gliding focus rim and the accent of the stage behind. Keys / pad through UiInput; mouse and touch through pointer()
// (menu-area units as the game's other run screens: hover focuses, left click / tap activates) and wheel().
// Revival's Challenge uses the optional ChallengeMode sheet and draws a simple
// spacecraft when the art is unavailable. Travel never blocks controls.
// The setup panel uses two columns on wide screens and one on small displays.
// The caller draws them over the live stage and calls kit::setStyle first; draw() does not need menuArea().

// "Select Stage Pack": one row per pack, the focused pack's details on the right.
// Beta 7 (Anthony, Dec 14): a "Find a stage pack" button switches the same screen to the stage packs on the levels server
// (name, creator, level count, styles needed) with Install; installed ones then show in the normal list.
struct OnlinePackRow {
    int id = 0;
    std::string name, creator;
    int levels = 0, downloads = 0;
    std::vector<std::string> styles, missingStyles;  // the styles its levels use / the ones not installed here
    bool official = false, installed = false;
};
class StagePackScreen : public MenuScreenBase {
public:
    // Reload: Back from the online list or from Edit pack (rescan, reopen). Edit: open the focused own pack (editDir()).
    // MakerCmd: one of Edit pack's buttons (makerCmd()) on the focused stage (selected()).
    enum class Action { None, Play, Back, Find, Install, Reload, Edit, MakerCmd };
    enum class MakerCmd { Up, Down, Remove, Upload };
    int localFocus() const { return localFocus_; }
    // Edit pack (Beta 7: your own stage pack's order, Remove, Upload): the stages by name in play order.
    void openMaker(const std::string& name, const std::vector<std::string>& stages, int focus);
    void setMaker(const std::vector<std::string>& stages, int focus);
    bool maker() const { return maker_; }
    MakerCmd makerCmd() const { return makerCmd_; }
    std::string editDir() const;  // the focused pack's folder when it is the player's own (Edit pack), else ""
    void open(const std::vector<StagePackInfo>& packs, int focus);
    // The online list: openOnline() shows "Loading...", setOnline() the answer (an error text instead when it failed).
    void openOnline();
    void setOnline(const std::vector<OnlinePackRow>& rows, const std::string& error);
    void setBusy(const std::string& text) { busy_ = text; }  // "Installing 3 / 12" over the footer; "" = idle
    bool online() const { return online_; }
    void pressFind() { findClicked_ = true; }  // the pad's Y / the F key: same as the footer's "Find a stage pack" button
    const OnlinePackRow* selectedOnline() const;
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    int selected() const { return focus_; }
    // The row's rectangle (kit units) at the canvas the last draw / begin used (tests).
    kit::FRect rowRect(int i) const;

private:
    struct Pack {
        std::string name, group, creator;
        std::vector<std::string> stages;
        std::string editDir;  // the player's own pack (MyLevels, not installed from the server): Edit pack works on it
    };
    struct Hits {
        kit::FRect list, back, play, find, edit;
        kit::FRect makerBtn[4];  // Edit pack: Up, Down, Remove, Upload
        float rowH = 20;
    };
    Hits hits() const;
    void setFocus(int i);
    int count() const {  // rows in the list shown
        return static_cast<int>(maker_ ? makerStages_.size() : online_ ? rows_.size() : packs_.size());
    }
    std::vector<Pack> packs_;
    int focus_ = 0, hoverRow_ = -1;
    float scroll_ = 0;        // list scroll, in rows
    bool clicked_ = false, backClicked_ = false;
    int hoverBtn_ = -1;       // 0 back, 1 play / install, 2 find
    bool findClicked_ = false;
    bool online_ = false, loading_ = false;
    std::string onlineError_, busy_;
    std::vector<OnlinePackRow> rows_;
    int localFocus_ = 0;      // the local list's focus, back from the online list
    bool maker_ = false, editClicked_ = false;
    std::string makerName_;
    std::vector<std::string> makerStages_;
    int makerBtn_ = 0;        // Edit pack's focused footer button (left / right), pressed by confirm
    int makerClicked_ = -1;   // a footer button clicked this frame
    MakerCmd makerCmd_ = MakerCmd::Up;
    float ptrX_ = -1, ptrY_ = -1;
    int lastX_ = -1, lastY_ = -1;
    float openAt_ = 0;
    std::string hoverSound_;  // a hover / wheel cue from pointer(), played once by update()
    mutable kit::Layer layer_;
    mutable kit::FocusRim rim_;
};

// Theme Packs (Beta 7, Anthony Dec 14): every style, costume, music and stages pack on themes.antonretro.com, one row
// each (the 164 costumes are 164 packs, never bundled). Tabs by kind, a filter (All / Installed / Not installed), a check
// mark per row, Select all, Install all, Install (N), and "12 / 168 installed" so it is easy to keep track.
struct ThemePackRow {
    std::string id, kind, name, description;
    uint64_t size = 0;
    bool installed = false;  // in use and current
    bool outdated = false;   // in use, but the list has a newer version: shown "Update", installs like a new pack
    bool fromFile = false;   // installed from a .mvrpack file, not the signed list: shown "Installed from file"
    bool present() const { return installed || outdated; }
};
class ThemePacksScreen : public MenuScreenBase {
public:
    enum class Action { None, Back, Install, Retry, CopyStyle, ImportStyle };
    void pressImport() { importClicked_ = true; }
    const std::string& copyId() const { return copyId_; }
    struct Tab { std::string kind, label; };
    void open();  // "Loading..." until setList
    void setList(const std::vector<ThemePackRow>& rows, const std::vector<Tab>& tabs, const std::string& error);
    void markInstalled(const std::vector<std::string>& ids);
    void setIcon(const std::string& id, const std::string& file) { iconFiles_[id] = file; }  // the pack's picture (PNG)
    void setBusy(const std::string& text) { busy_ = text; }
    bool busy() const { return !busy_.empty(); }
    std::vector<std::string> toInstall() const { return pending_; }  // after Action::Install: the ids to fetch
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void wheel(int dy);
    void pressInstall() { installClicked_ = true; }  // pad Y / the I key: same as the Install button
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    int zone() const { return zone_; }  // D-pad zone: 0 list, 1 footer buttons, 2 kind tabs (tests)
    int buttonFocus() const { return btnFocus_; }  // in zone 1: 1 Install all, 2 Select all, 3 Install

private:
    struct Hits {
        kit::FRect list, back, all, select, install, retry, importStyle;
        std::vector<kit::FRect> tabs, filters;
        float rowH = 20;
    };
    Hits hits() const;
    std::vector<int> shown() const;  // indexes into rows_ for the current tab + filter
    void setFocus(int i);
    int installedIn(const std::string& kind, int* total) const;
    std::vector<ThemePackRow> rows_;
    std::string copyId_;
    std::vector<bool> checked_;
    std::vector<Tab> tabs_;
    int tab_ = 0, filter_ = 0;  // filter: 0 all, 1 installed, 2 not installed
    bool loading_ = true;
    std::string error_, busy_;
    std::vector<std::string> pending_;
    int focus_ = 0, hoverRow_ = -1, hoverBtn_ = -1;  // buttons: 0 back, 1 install all, 2 select all, 3 install, 4 retry
    // D-pad zones (TV box test, N-12: a remote has no Y / L / R): 0 the list, 1 the footer buttons (btnFocus_ 1-3 as
    // above), 2 the kind tabs. Up from the first row reaches the tabs, Down from the last row the buttons.
    int zone_ = 0, btnFocus_ = 3;
    float scroll_ = 0;
    bool backClicked_ = false, installClicked_ = false, allClicked_ = false, selectClicked_ = false, retryClicked_ = false;
    bool importClicked_ = false;
    int toggleRow_ = -1, tabClicked_ = -1, filterClicked_ = -1;
    float ptrX_ = -1, ptrY_ = -1;
    int lastX_ = -1, lastY_ = -1;
    float openAt_ = 0;
    std::string hoverSound_;
    mutable kit::Layer layer_;
    mutable kit::FocusRim rim_;
    mutable std::vector<kit::FRect> tabRects_;  // the tabs as last drawn (clicks)
    std::map<std::string, std::string> iconFiles_;        // pack id -> picture file (ThemePacks/.list/icons)
    mutable std::map<std::string, SDL_Texture*> iconTex_;  // loaded on first draw (nullptr: could not be read)
    SDL_Texture* iconFor(SDL_Renderer* r, const std::string& id) const;
    void drawIcon(SDL_Renderer* r, const std::string& id, const kit::FRect& box) const;
};

// Challenge setup: difficulty, life mode, the local leaderboard, Start.
class ChallengeScreen : public MenuScreenBase {
public:
    enum class Action { None, Start, Back, Lan };
    enum Row { kDifficulty, kLifeMode, kNoHd, kStart, kBack, kLan };
    void open(const ChallengeRecords* records, bool noHd = false, bool lan = false);
    bool noHd() const { return noHd_; }  // leave out levels in an HD style (v7.8 "ChallengeExcludeHDGameTheme" [C])
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    ChallengeDifficulty difficulty() const { return diff_; }
    ChallengeLifeMode lifeMode() const { return mode_; }
    void setChoice(ChallengeDifficulty d, ChallengeLifeMode m) { diff_ = d; mode_ = m; relabel(); }
    const UiMenu& menu() const { return menu_; }

private:
    void relabel();
    void change(int row, int dir);
    void choose(int row, int index);  // a click on one option of a row
    UiMenu menu_;                     // the focus and key logic (the rows' labels are drawn by draw())
    const ChallengeRecords* records_ = nullptr;
    ChallengeDifficulty diff_ = ChallengeDifficulty::Normal;
    ChallengeLifeMode mode_ = ChallengeLifeMode::Lives;
    bool noHd_ = false, lan_ = false;
    int clicked_ = -1;        // a Row, or a Row | (option + 1) << 8 for a click on one option
    int lastX_ = -1, lastY_ = -1;
    float ptrX_ = -1, ptrY_ = -1;
    float openAt_ = 0;
    std::string hoverSound_;  // a hover / wheel cue from pointer(), played once by update()
    struct Hits {
        std::vector<kit::FRect> diff, mode;  // one rect per option
        kit::FRect diffRow, modeRow, start, back;
        bool valid = false;
    };
    mutable Hits hits_;
    mutable kit::Layer layer_;
    mutable kit::FocusRim rim_;
};

// Between planets: "Next:" stage, Go / pass this planet / quit (with the original's warning).
class ChallengePlanetScreen : public MenuScreenBase {
public:
    enum class Action { None, Go, Skip, Quit };
    void open(const ChallengeRun& run, bool won = false);
    Action update(const UiInput& in);
    void pointer(int x, int y, bool click);
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    bool warning() const { return warning_; }
    const std::string& heading() const { return head_; }

private:
    void build();
    UiMenu menu_;
    std::string title_, creator_, head_;
    int cleared_ = 0, skips_ = 0, planet_ = 1, ship_ = 0;
    bool warning_ = false;
    bool won_ = false;
    unsigned char flight_ = 0;
    mutable bool hasShip_ = false;
    int clicked_ = -1;
    int lastX_ = -1, lastY_ = -1;
    float ptrX_ = -1, ptrY_ = -1;
    float openAt_ = 0;
    std::string hoverSound_;  // a hover / wheel cue from pointer(), played once by update()
    mutable std::vector<kit::FRect> btn_;
    mutable kit::Layer layer_;
    mutable kit::FocusRim rim_;
};

// End of a run: "STAGE PACK CLEAR!", the challenge summary, "To be continued...". Confirm / click closes it.
class RunSummaryScreen : public MenuScreenBase {
public:
    enum class Action { None, Done };
    void open(std::string title, std::vector<std::string> lines, int planet = 0, int ship = 0);
    Action update(const UiInput& in);
    void click() { clicked_ = true; }
    void draw(SDL_Renderer* r, const UiSkin& skin) const;
    const std::string& title() const { return title_; }

private:
    std::string title_;
    std::vector<std::string> lines_;
    int planet_ = 0, ship_ = 0;
    int frame_ = 0;
    bool clicked_ = false;
    float openAt_ = 0;
    mutable kit::Layer layer_;
};

}  // namespace mvr
