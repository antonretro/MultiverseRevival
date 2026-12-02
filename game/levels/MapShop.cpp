#include "game/levels/MapShop.h"
#include <algorithm>
#include "engine/assets/AbilityFlag.h"

namespace mvr::mapshop {

const std::vector<Item>& catalog() {
    // Prices (ours): a life costs about a course and a half of coins; strong moves cost more than small helpers.
    static const std::vector<Item> items = [] {
        std::vector<Item> v{{Kind::Life, 0, "Extra life", 30}};
        struct Card { int bit; int price; };
        static constexpr Card kCards[] = {{ability::WallJump, 25},   {ability::SpinJump, 20},    {ability::GroundPound, 15},
                                          {ability::AirSpin, 20},    {ability::CarryObject, 10}, {ability::ItemBox, 25},
                                          {ability::HighJumpOutOfWater, 10}};
        for (const Card& c : kCards)
            for (const ability::Info& a : ability::kAll)
                if (a.bit == c.bit && a.inRevival) v.push_back({Kind::Card, c.bit, a.label, c.price});
        return v;
    }();
    return items;
}

int price(const Item& item, int world) {
    const int w = std::max(1, world);
    const int raw = item.basePrice * (100 + kPriceStepPct * (w - 1)) / 100;
    return std::max(5, (raw + 2) / 5 * 5);
}

int cardCount(const adventure::Slot& s, int bit) {
    const auto it = s.cards.find(bit);
    return it == s.cards.end() ? 0 : it->second;
}

std::string whyNot(const adventure::Slot& s, const Item& item, int world) {
    if (item.kind == Kind::Life && s.lives >= kMaxLives) return "Lives are full";
    if (item.kind == Kind::Card && cardCount(s, item.bit) >= kMaxCards) return "You can't carry more";
    if (s.bank < price(item, world)) return "Not enough coins";
    return {};
}

bool buy(adventure::Slot& s, const Item& item, int world) {
    if (!whyNot(s, item, world).empty()) return false;
    s.bank -= price(item, world);
    if (item.kind == Kind::Life) s.lives = std::min(kMaxLives, s.lives + 1);
    else ++s.cards[item.bit];
    return true;
}

bool arm(adventure::Slot& s, int bit) {
    if (bit == 0 || bit == s.armedCard) { s.armedCard = 0; return true; }
    if (cardCount(s, bit) <= 0) return false;
    s.armedCard = bit;
    return true;
}

bool cardUsable(int bit, bool levelRestricted, bool hasClearConditions, int levelFlags) {
    return bit != 0 && !levelRestricted && !hasClearConditions && (levelFlags & bit) != bit;
}

int useArmed(adventure::Slot& s) {
    const int bit = s.armedCard;
    if (bit == 0 || cardCount(s, bit) <= 0) { s.armedCard = 0; return 0; }
    if (--s.cards[bit] <= 0) s.cards.erase(bit);
    s.armedCard = 0;
    return bit;
}

void bankCoins(adventure::Slot& s, int coins) { s.bank = std::clamp(s.bank + std::max(0, coins), 0, 999999); }

}  // namespace mvr::mapshop
