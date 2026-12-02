#pragma once
#include <SDL_keycode.h>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "engine/assets/Sprite.h"
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/editor/PixelArtEditor.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

class UiSkin;
class StatsScreen;

// The Profile screen (1.0, ours), rebuilt in the kit look (Anthony, 2026-12-01: "the profile page is still old"; Stats lives INSIDE Profile).
// The title's player card opens it. A header (avatar, name, coins) over three tabs:
//   Profile  name (Rename costs one Name change coupon, the first name is free), country flag, avatar (pick / paint / ready-made), icon colour;
//   Stats    the stats list with the big preview (game/states/StatsScreen, embedded);
//   Items    your coins, Name change coupons and the costumes you bought, with a button to the Shop.
// Keys / pad: Left / Right (Q / E, L / R) switch tabs; Up / Down move between the tab bar, the content and Back; Enter picks; Esc / B goes back.
// Mouse / touch: click a tab, a row or a button; the wheel and a drag scroll the stats list.
class ProfileHub {
public:
    enum class Action { None, Changed, PaintAvatar, EditName, OpenShop, Back };
    enum Tab { kProfile, kStats, kItems, kTabCount };
    enum Row { kRowName, kRowFlag, kRowAvatar, kRowBg, kRowCount };

    // WorldFlag.sprite from spriteDir for the flag picture. Without it the flag row shows its number.
    void load(const std::string& spriteDir);
    void setStats(StatsScreen* s) { stats_ = s; }  // the embedded Stats tab (the app's one StatsScreen)
    void setDataDirs(std::vector<std::string> dirs) { dataDirs_ = std::move(dirs); }  // where the costume sheets of the Items tab are
    void close();                                                                   // frees the costume pictures (call when leaving the screen)
    // Ready-made avatars for left / right on the Avatar row, and the face shown while the profile has no painted avatar.
    void setAvatarPresets(std::vector<std::pair<std::string, pixelart::Bitmap>> presets) { presets_ = std::move(presets); }
    void setFallbackAvatar(pixelart::Bitmap face) { fallback_ = std::move(face); }
    // The painter saved a new avatar (16 x 16): stores it in profile::current().
    void setAvatar(const pixelart::Bitmap& avatar);

    void open(int tab = kProfile);  // starts on `tab`, first row
    void resume();                  // coming back from the name / icon / painter screens: keeps the tab and the row
    Action update(const UiInput& in);
    void pointer(int uiX, int uiY, bool down, bool up);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin);

    // State (tests, screenshots).
    int tab() const { return tab_; }
    void setTab(int t);
    int focusGroup() const { return group_; }  // kGroupTabs / kGroupContent / kGroupBack
    int row() const { return row_; }
    enum Group { kGroupTabs, kGroupContent, kGroupBack };

private:
    void changeTab(int dir);
    Action activate();
    Action adjust(int dir);
    void drawHeader(SDL_Renderer* r, const UiSkin& skin, kit::FRect area);
    void drawProfileTab(SDL_Renderer* r, const UiSkin& skin, kit::FRect area);
    void drawItemsTab(SDL_Renderer* r, kit::FRect area);
    SDL_Texture* costumeThumb(SDL_Renderer* r, int id);  // frame 0 of a costume's sheet, cut out once

    int tab_ = kProfile, group_ = kGroupContent, row_ = 0, preset_ = -1;
    bool pendingBack_ = false, pendingShop_ = false;
    int pendingTab_ = -1, pendingRow_ = -1;
    float px_ = -1, py_ = -1;
    StatsScreen* stats_ = nullptr;
    kit::FRect back_{}, shop_{}, content_{};
    std::vector<kit::FRect> tabRects_, rowRects_;
    SpriteSheet flags_;
    std::vector<std::string> dataDirs_;
    struct Thumb { SDL_Texture* tex = nullptr; int w = 0, h = 0; };
    std::unordered_map<int, Thumb> thumbs_;
    pixelart::Bitmap fallback_;
    std::vector<std::pair<std::string, pixelart::Bitmap>> presets_;
};

}  // namespace mvr
