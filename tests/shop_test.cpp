// The Shop wallet (game/profile/Shop.*): buying, locked / free / owned costumes, coupons, saving. No window, no screen checks (those are
// a screenshot). Run: build/mvr_shop_tests
#include <cstdio>
#include "game/profile/Shop.h"

using namespace mvr;

static int failures = 0;
#define CHECK(cond, what)                                                        \
    do {                                                                         \
        if (cond) std::printf("ok:   %s\n", what);                               \
        else { std::printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); ++failures; } \
    } while (0)

int main() {
    shop::setState({});
    const auto cat = shop::catalogue({5, 167, 164, 167, -1});
    CHECK(cat.size() == 3 && cat[0].kind == shop::Kind::Coupon && cat[1].costume == 164 && cat[2].costume == 167, "the coupon, then only our costumes (original ones are free)");
    CHECK(shop::costumeUnlocked(5) && !shop::costumeUnlocked(164), "an original costume is free, ours is locked");
    CHECK(shop::buy(cat[1], 499) == shop::Buy::NotEnough && !shop::costumeUnlocked(164), "not enough coins: still locked");
    CHECK(shop::buy(cat[1], 700) == shop::Buy::Ok && shop::costumeUnlocked(164) && !shop::costumeUnlocked(167) && shop::balance(700) == 200, "buying unlocks that costume and spends 500");
    CHECK(shop::buy(cat[1], 5000) == shop::Buy::AlreadyOwned && shop::state().spent == 500, "a costume is bought once");
    CHECK(shop::buy(cat[0], 5000) == shop::Buy::Ok && shop::useCoupon() && !shop::useCoupon(), "a coupon is bought, spent once, never below 0");
    const shop::State back = shop::fromJson(shop::toJson(shop::state()));
    CHECK(back.spent == 1000 && back.coupons == 0 && back.costumes.count(164) == 1, "the wallet and purchases save and load");
    CHECK(shop::fromJson(nlohmann::json::parse(R"({"Spent":-5,"Coupons":"x","Costumes":[3,-1,"a"]})")).spent == 0, "bad saved fields are ignored");
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
