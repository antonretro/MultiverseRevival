#pragma once
// The local shop and inventory (title Shop icon, ours). The original's shop (7.3: ShopItemData / InventoryData, RPCs getShopItemList /
// buyShopItem, docs/v78_findings.md) lives on the server; here the shop is local and uses the coins you collected while playing:
//   wallet   = coins collected in play so far (game/profile/Stats.h, Coins) minus what you spent here
//   items    a Name change coupon and our own costumes (number 1000 and up: Paintra, Hotel Mario, Yumetaro, Noob; 0-999 are neoarc's numbering), real names from game/player/Costume.h
//   prices   coupon 500, our costumes 500
// Rules (Anthony, 2026-12-01): the original game's costumes (0-999) are free to wear and not sold; ours must be bought before they can be
// worn (the editor's costume picker shows them locked with the price); renaming your profile costs one coupon, the first name is free.
// What you own is saved in the settings file (config.json key "Shop"). Owning is recorded here; what an owned item unlocks elsewhere
// (renaming: Profile / Name screens; wearing: the editor's costume picker) is wired by those screens. Logic only, no drawing.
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

constexpr int kCouponPrice = 500, kOursCostumePrice = 500;
constexpr int kOursFirstCostume = 1000;  // costume::kOursFirst: 0-999 are neoarc's numbering, Revival = 1000+

// Beta 7 (Anthony / coordinator Dec 14): every costume is free, a separate download on the Packs screen; coins buy only
// extras (the Name change coupon now; ability cards and lives later). Old purchases stay saved but no longer matter.
bool costumeFree(int costume);
bool costumeUnlocked(int costume);  // free, or bought
int costumePrice(int costume);      // 0 for a free one

// The coin items: the coupon. Costumes are not sold any more (Beta 7: Packs), so `costumeNumbers` is ignored.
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
bool owns(const Item& it);   // a costume: unlocked; a coupon counts as owned when you hold at least one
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
