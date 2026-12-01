#pragma once
// The local shop and inventory (title Shop icon, ours). The original's shop (7.3: ShopItemData / InventoryData, RPCs getShopItemList /
// buyShopItem, docs/v78_findings.md) lives on the server; here the shop is local and uses the coins you collected while playing:
//   wallet   = coins collected in play so far (game/profile/Stats.h, Coins) minus what you spent here
//   items    a Name change coupon and every costume the installed data has (real names from game/player/Costume.h)
//   prices   coupon 500, costume 250 (our own costumes, number 164 and up, 500)
// What you own is saved in the settings file (config.json key "Shop"). Owning is recorded here; what an owned item unlocks elsewhere
// (renaming, wearing a costume) is wired by those screens, not by the shop. Logic only, no drawing.
#include <cstdint>
#include <set>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace mvr::shop {

enum class Kind { Coupon, Costume };

struct Item {
    std::string id;    // "coupon" or "costume:<number>"
    Kind kind = Kind::Costume;
    int costume = -1;  // costume number for Kind::Costume
    std::string name;
    std::string text;  // one line about it
    int price = 0;
};

constexpr int kCouponPrice = 500, kCostumePrice = 250, kOursCostumePrice = 500;
constexpr int kOursFirstCostume = 164;  // costume::kPaintra

// The coupon first, then the given costume numbers (sorted, unique) with the original's names.
std::vector<Item> catalogue(const std::vector<int>& costumeNumbers);

struct State {
    int spent = 0;
    int coupons = 0;
    std::set<int> costumes;
};
const State& state();
void setState(State s);

// Coins you can spend: collected - spent, never below 0.
int balance(uint64_t coinsCollected);
bool owns(const Item& it);   // a costume is owned once; a coupon counts as owned when you hold at least one
int owned(const Item& it);   // 0 / 1 for a costume, the number of coupons
enum class Buy { Ok, NotEnough, AlreadyOwned };
// Buys one item with the wallet (`coinsCollected` = the stats counter): a costume once, coupons as many as you like.
Buy buy(const Item& it, uint64_t coinsCollected);
bool useCoupon();            // spends one coupon (renaming will call this); false with none
bool takeDirty();            // true once after a change: the caller saves the config

// {"Spent": n, "Coupons": n, "Costumes": [numbers]}; bad fields are ignored, negatives read as 0.
nlohmann::json toJson(const State& s);
State fromJson(const nlohmann::json& j);

}  // namespace mvr::shop
