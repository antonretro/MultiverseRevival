#include "game/profile/Shop.h"
#include <algorithm>
#include "game/player/Costume.h"

namespace mvr::shop {

namespace {
State& storage() {
    static State s;
    return s;
}
bool& dirty() {
    static bool d = false;
    return d;
}
}  // namespace

bool costumeFree(int costume) { return costume < kOursFirstCostume; }
bool costumeUnlocked(int costume) { return costume >= 0 && (costumeFree(costume) || storage().costumes.count(costume) > 0); }
int costumePrice(int costume) { return costumeFree(costume) ? 0 : kOursCostumePrice; }

std::vector<Item> catalogue(const std::vector<int>& costumeNumbers) {
    std::vector<Item> out;
    Item c;
    c.id = "coupon";
    c.kind = Kind::Coupon;
    c.name = "Name change coupon";
    c.text = "One change of your player name.";
    c.price = kCouponPrice;
    out.push_back(c);
    std::set<int> seen;
    std::vector<int> nums = costumeNumbers;
    std::sort(nums.begin(), nums.end());
    for (int n : nums) {
        if (n < kOursFirstCostume || !seen.insert(n).second) continue;
        Item it;
        it.id = "costume:" + std::to_string(n);
        it.kind = Kind::Costume;
        it.costume = n;
        it.name = costume::name(n);
        it.text = costume::description(n) + " Once bought, it is yours to pick in the editor.";  // each costume its own line (Anthony)
        it.price = kOursCostumePrice;
        out.push_back(std::move(it));
    }
    return out;
}

const State& state() { return storage(); }
void setState(State s) { storage() = std::move(s); }

int balance(uint64_t coinsCollected) {
    const uint64_t spent = static_cast<uint64_t>(std::max(0, storage().spent));
    if (coinsCollected <= spent) return 0;
    return static_cast<int>(std::min<uint64_t>(coinsCollected - spent, 2000000000ull));
}

int owned(const Item& it) {
    if (it.kind == Kind::Coupon) return storage().coupons;
    return costumeUnlocked(it.costume) ? 1 : 0;
}

bool owns(const Item& it) { return owned(it) > 0; }

Buy buy(const Item& it, uint64_t coinsCollected) {
    if (it.kind == Kind::Costume && owns(it)) return Buy::AlreadyOwned;
    if (balance(coinsCollected) < it.price) return Buy::NotEnough;
    State& s = storage();
    s.spent += it.price;
    if (it.kind == Kind::Coupon) ++s.coupons;
    else s.costumes.insert(it.costume);
    dirty() = true;
    return Buy::Ok;
}

bool useCoupon() {
    if (storage().coupons <= 0) return false;
    --storage().coupons;
    dirty() = true;
    return true;
}

bool takeDirty() {
    const bool d = dirty();
    dirty() = false;
    return d;
}

nlohmann::json toJson(const State& s) {
    nlohmann::json j = nlohmann::json::object();
    j["Spent"] = s.spent;
    j["Coupons"] = s.coupons;
    j["Costumes"] = nlohmann::json::array();
    for (int c : s.costumes) j["Costumes"].push_back(c);
    return j;
}

State fromJson(const nlohmann::json& j) {
    State s;
    if (!j.is_object()) return s;
    auto num = [&](const char* key) {
        auto it = j.find(key);
        if (it == j.end() || !it->is_number()) return 0;
        const double v = it->get<double>();
        return v <= 0 ? 0 : static_cast<int>(std::min(v, 2000000000.0));
    };
    s.spent = num("Spent");
    s.coupons = num("Coupons");
    if (auto it = j.find("Costumes"); it != j.end() && it->is_array())
        for (const auto& v : *it)
            if (v.is_number_integer() && v.get<int>() >= 0)  // only ours were ever sold: a Beta 5 number (164-167) is ours, renumbered
                s.costumes.insert(costume::migrateLegacy(v.get<int>()));  // (written back with the new number on the next save)
    return s;
}

}  // namespace mvr::shop
