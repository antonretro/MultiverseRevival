// The Shop (game/profile/Shop.*, game/states/ShopScreen.*; title Shop icon): catalogue, buying with coins, coupons, saving, the screen's
// tabs / keys / scrolling. No window. Run: build/mvr_shop_tests
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <cstdio>
#include "game/profile/Shop.h"
#include "game/states/ShopScreen.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

static UiInput press(bool UiInput::*k) {
    UiInput in;
    in.*k = true;
    return in;
}

int main() {
    const auto cat = shop::catalogue({5, 2, 167, 164, 167, -1});
    CHECK(cat.size() == 3 && cat[0].kind == shop::Kind::Coupon && cat[0].price == shop::kCouponPrice, "coupon first, then ours, sorted, no duplicates / negatives");
    CHECK(cat[1].costume == 164 && cat[2].costume == 167 && cat[1].price == shop::kOursCostumePrice, "the original's costumes are not sold; ours cost 500");
    CHECK(!cat[1].name.empty(), "costumes carry their names");

    // lock / free / owned
    shop::setState({});
    CHECK(shop::costumeFree(0) && shop::costumeFree(163) && !shop::costumeFree(164) && shop::costumePrice(5) == 0 && shop::costumePrice(164) == 500, "costumes below 164 are free, ours cost 500");
    CHECK(shop::costumeUnlocked(5) && shop::costumeUnlocked(0) && !shop::costumeUnlocked(164) && !shop::costumeUnlocked(166) && !shop::costumeUnlocked(-1), "free ones are unlocked, ours are locked until bought");
    CHECK(shop::buy(cat[1], 499) == shop::Buy::NotEnough && !shop::costumeUnlocked(164), "a locked costume stays locked without the coins");
    CHECK(shop::buy(cat[1], 600) == shop::Buy::Ok && shop::costumeUnlocked(164) && !shop::costumeUnlocked(167) && shop::owns(cat[1]), "buying unlocks that costume only");
    shop::State kept = shop::fromJson(shop::toJson(shop::state()));
    shop::setState({});
    CHECK(!shop::costumeUnlocked(164), "a fresh profile has it locked again");
    shop::setState(kept);
    CHECK(shop::costumeUnlocked(164), "a saved purchase is unlocked after loading");

    shop::setState({});
    CHECK(shop::balance(100) == 100 && shop::balance(0) == 0, "balance = coins collected with nothing spent");
    CHECK(shop::buy(cat[1], 100) == shop::Buy::NotEnough && shop::state().spent == 0, "not enough coins buys nothing");
    CHECK(shop::buy(cat[1], 700) == shop::Buy::Ok && shop::state().spent == 500 && shop::owns(cat[1]), "buying a costume spends its price and records it");
    CHECK(shop::balance(700) == 200, "the wallet drops by the price");
    CHECK(shop::buy(cat[1], 5000) == shop::Buy::AlreadyOwned && shop::state().spent == 500, "a costume is bought once");
    CHECK(shop::takeDirty() && !shop::takeDirty(), "dirty once after a change");
    CHECK(shop::buy(cat[0], 5000) == shop::Buy::Ok && shop::buy(cat[0], 5000) == shop::Buy::Ok && shop::owned(cat[0]) == 2, "coupons can be bought again");
    CHECK(shop::useCoupon() && shop::owned(cat[0]) == 1 && shop::useCoupon() && !shop::useCoupon(), "a coupon is spent once each, never below 0");
    CHECK(shop::balance(100) == 0, "spent more than collected reads as 0");

    // saving
    shop::State s;
    s.spent = 1000;
    s.coupons = 1;
    s.costumes = {2, 164};
    const shop::State back = shop::fromJson(shop::toJson(s));
    CHECK(back.spent == 1000 && back.coupons == 1 && back.costumes == s.costumes, "state round-trips through json");
    const shop::State bad = shop::fromJson(nlohmann::json::parse(R"({"Spent":-5,"Coupons":"x","Costumes":[3,-1,"a",3.5]})"));
    CHECK(bad.spent == 0 && bad.coupons == 0 && bad.costumes == std::set<int>{3}, "bad json fields are ignored");
    CHECK(shop::fromJson(nlohmann::json(7)).spent == 0, "a non-object reads as empty");

    // the screen
    shop::setState({});
    UiInput down = press(&UiInput::down);
    ShopScreen open;
    // open() scans the data folders, so tests drive a screen made active the same way the title does, with an empty folder list
    open.open({});
    open.setItems(shop::catalogue({164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175}));
    open.setCoins(1000);
    open.setViewHeight(3 * ShopScreen::kRowH);
    CHECK(open.tab() == ShopScreen::kShop && open.rowCount() == 13 && open.maxScroll() > 0, "Shop tab lists every item and a long list scrolls");
    for (int i = 0; i < 6; ++i) open.update(down);
    CHECK(open.selected() == 6 && open.rowFullyVisible(6), "Down keeps the chosen row fully in view");
    for (int i = 0; i < 6; ++i) open.update(press(&UiInput::up));
    CHECK(open.selected() == 0 && open.rowFullyVisible(0) && open.scrollOffset() == 0, "Up scrolls back to the first row");
    open.update(press(&UiInput::confirm));
    CHECK(shop::owned(shop::catalogue({})[0]) == 1 && shop::state().spent >= shop::kCouponPrice && !open.message().empty(), "Enter buys the chosen item and shows a message");
    open.setTab(ShopScreen::kInventory);
    CHECK(open.rowCount() == 1, "Inventory lists only what you own");
    open.update(press(&UiInput::prevTab));
    CHECK(open.tab() == ShopScreen::kShop, "Q / Left goes back to the Shop tab");
    CHECK(open.update(press(&UiInput::cancel)) == ShopScreen::Action::Back, "Esc goes back");
    open.setCoins(0);
    open.setTab(ShopScreen::kShop);
    open.update(press(&UiInput::down));
    open.update(press(&UiInput::confirm));
    CHECK(open.message() == "Not enough coins." && !shop::owns(shop::catalogue({164})[1]), "with no coins nothing is bought");
    open.close();

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
