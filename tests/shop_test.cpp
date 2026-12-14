// The Shop wallet (game/profile/Shop.*): buying, locked / free / owned costumes, coupons, saving. No window, no screen checks (those are
// a screenshot). Run: build/mvr_shop_tests
#include <cstdio>
#include <set>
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
    const auto cat = shop::catalogue({5, 1001, 1000, 1001, -1});
    CHECK(cat.size() == 1 && cat[0].kind == shop::Kind::Coupon, "Beta 7: the Shop sells the coupon, no costumes (they are free Packs downloads)");
    CHECK(shop::costumeUnlocked(5) && shop::costumeUnlocked(1000) && shop::costumePrice(1001) == 0, "every costume is free, ours too");
    CHECK(shop::buy(cat[0], 499) == shop::Buy::NotEnough, "not enough coins for the coupon");
    CHECK(shop::buy(cat[0], 5000) == shop::Buy::Ok && shop::useCoupon() && !shop::useCoupon(), "a coupon is bought, spent once, never below 0");
    const shop::State back = shop::fromJson(shop::toJson(shop::state()));
    CHECK(back.spent == 500 && back.coupons == 0, "the wallet saves and loads");
    CHECK(shop::fromJson(nlohmann::json::parse(R"({"Spent":-5,"Coupons":"x","Costumes":[3,-1,"a"]})")).spent == 0, "bad saved fields are ignored");
    {  // Revival costumes are 1000+ (0-999 = neoarc's numbering): a Beta 5 profile's bought 164-167 load as the new numbers
        const shop::State old = shop::fromJson(nlohmann::json::parse(R"({"Costumes":[164,165,166,167]})"));
        CHECK(old.costumes == std::set<int>({1000, 1001, 1002, 1003}), "bought 164/165/166/167 migrate to 1000/1003/1002/1001");
        CHECK(shop::toJson(old)["Costumes"] == nlohmann::json({1000, 1001, 1002, 1003}), "...and are saved back with the new numbers");
        CHECK(shop::costumeFree(999) && shop::costumeFree(1000) && !shop::costumeFree(-1), "Beta 7: originals and ours are all free");
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
