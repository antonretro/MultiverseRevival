#pragma once
#include <SDL_keycode.h>
#include <algorithm>
#include <string>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/states/GalleryData.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

// The Gallery (title Gallery icon, ours): three tabs over what is installed and what you made.
//   Styles        every style the data folders ship, with its accent colour, music and sprite counts
//   Stage packs   the packs of Resources/Map and "My stages": the stage names
//   Screenshots   the pictures F12 saved (<user dir>/Screenshots), shown big
// Left = the list, right = the selected entry. Keys / pad: Left / Right (Q / E, L / R) switch tab, Up / Down choose, Esc back.
// Mouse / touch: click a tab, a row or Back; the wheel scrolls the list. Read-only: nothing here changes your files.
class GalleryScreen {
public:
    enum class Action { None, Back };
    enum Tab { kStyles, kPacks, kShots, kTabCount };

    // Scans everything (the data folders, your stages folder, the screenshots folder).
    void open(const std::vector<std::string>& dataDirs, const std::string& myStagesDir, const std::string& shotsDir);
    bool active() const { return active_; }
    void close();

    Action update(const UiInput& in);
    void pointer(int uiX, int uiY, bool click);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin);

    // State (tests, screenshots).
    int tab() const { return tab_; }
    void setTab(int t);
    int selected() const { return sel_[tab_]; }
    int rowCount() const;
    const std::vector<gallery::StyleEntry>& styles() const { return styles_; }
    const std::vector<gallery::PackEntry>& packs() const { return packs_; }
    const std::vector<gallery::ShotEntry>& shots() const { return shots_; }
    std::string rowTitle(int index) const;
    // The list's scroll model (draw() gives the real view height; tests set their own).
    static constexpr float kRowH = 14;
    void setViewHeight(float h);
    float scrollOffset() const { return scroll_[tab_]; }
    float maxScroll() const { return std::max(0.0f, rowCount() * kRowH - view_); }
    void scrollBy(float dy);
    bool rowFullyVisible(int index) const;

private:
    void select(int index);  // choose a row and scroll it fully into view
    bool active_ = false, pendingBack_ = false;
    int tab_ = kStyles;
    int sel_[kTabCount] = {0, 0, 0};
    float scroll_[kTabCount] = {0, 0, 0}, view_ = 100;
    std::vector<gallery::StyleEntry> styles_;
    std::vector<gallery::PackEntry> packs_;
    std::vector<gallery::ShotEntry> shots_;
    float px_ = -1, py_ = -1;
    std::vector<kit::FRect> tabRects_, rowRects_;
    std::vector<int> rowIdx_;
    kit::FRect back_{}, list_{};
    SDL_Texture* shotTex_ = nullptr;  // the selected screenshot, loaded on demand
    std::string shotTexPath_;
    int shotW_ = 0, shotH_ = 0;
};

}  // namespace mvr
