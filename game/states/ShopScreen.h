#pragma once
#include <SDL_keycode.h>
#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>
#include "engine/ui/Anim.h"
#include "engine/ui/Kit.h"
#include "engine/ui/UiKit.h"
#include "game/profile/Shop.h"

struct SDL_Renderer;
struct SDL_Texture;

namespace mvr {

// The Shop (title Shop icon, ours): two tabs, spend the coins you collected in play (game/profile/Shop.h).
//   Shop        the coin extras (the Name change coupon; Beta 7: costumes are free Packs downloads); price and a Buy button
//   Inventory   what you own: the coupons you hold and the costumes you bought
// Keys / pad: Left / Right (Q / E, L / R) switch tab, Up / Down choose, Enter / A buys (Shop tab), Esc back.
// Mouse / touch: click a tab, a row, Buy or Back; the wheel scrolls the list. Buying records the item; it is saved with the settings.
class ShopScreen {
public:
    enum class Action { None, Back };
    enum Tab { kShop, kInventory, kTabCount };

    // `note` (optional) is shown as the first message, e.g. why the player was sent here.
    void open(const std::vector<std::string>& dataDirs, const std::string& note = {});
    bool active() const { return active_; }
    void close();

    Action update(const UiInput& in);
    void pointer(int uiX, int uiY, bool click);
    void wheel(int dy);
    void draw(SDL_Renderer* r, const UiSkin& skin);

    // State (tests, screenshots). draw() / buying read the real coins counter unless setCoins fixed one.
    void setCoins(uint64_t c) { coins_ = c; coinsFixed_ = true; }
    void setItems(std::vector<shop::Item> items) { items_ = std::move(items); }  // tests: no data folders needed
    int tab() const { return tab_; }
    void setTab(int t);
    int selected() const { return sel_[tab_]; }
    int rowCount() const { return static_cast<int>(rows().size()); }
    const std::vector<shop::Item>& items() const { return items_; }
    std::vector<const shop::Item*> rows() const;  // the current tab's items
    shop::Buy buySelected();                      // Shop tab: buy the chosen item; sets the message
    const std::string& message() const { return msg_; }
    static constexpr float kRowH = 14;
    void setViewHeight(float h);
    float scrollOffset() const { return scroll_[tab_]; }
    float maxScroll() const { return std::max(0.0f, rowCount() * kRowH - view_); }
    void scrollBy(float dy);
    bool rowFullyVisible(int index) const;

private:
    void select(int index);
    uint64_t coins() const;
    SDL_Texture* costumeThumb(SDL_Renderer* r, int id);
    bool active_ = false, pendingBack_ = false, coinsFixed_ = false;
    uint64_t coins_ = 0;
    int tab_ = kShop;
    int sel_[kTabCount] = {0, 0};
    float scroll_[kTabCount] = {0, 0}, view_ = 100;
    std::vector<std::string> dataDirs_;
    std::vector<shop::Item> items_;
    std::string msg_;
    float msgT_ = 0;
    float px_ = -1, py_ = -1;
    std::vector<kit::FRect> tabRects_, rowRects_;
    std::vector<int> rowIdx_;
    kit::FRect back_{}, list_{}, buy_{};
    bool buyClick_ = false;
    struct Thumb { SDL_Texture* tex = nullptr; int w = 0, h = 0; };
    std::unordered_map<int, Thumb> thumbs_;
};

}  // namespace mvr
