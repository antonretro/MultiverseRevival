#pragma once
// The world map Shop (ours, 1.0 Beta 5.1; Anthony: "coins collected in Adventure buy ability cards and extra lives").
// Logic only, no SDL: the panel is drawn by game/states/WorldMapScreen.
//   - Coins: every coin collected in a course that is cleared goes into the slot's bank (Slot::bank). The HUD counter still
//     wraps at 100 into a life as in the original; the bank is separate, so nothing is taken from the classic rules.
//   - Items: an extra life, and single-use ability cards (the moves that exist in Revival, not the rule cards such as
//     No jump). A card is kept in the slot's inventory until it is picked ("armed") before a course and that course starts.
//   - Prices go up with the world the map is on (kPriceStepPct per world after the first).
//   - A card is not used on a course that sets its own ability cards (a restricted level) or has clear conditions: the
//     level's rules stay as its maker made them, and the card stays in the inventory.
#include <string>
#include <vector>
#include "game/levels/Adventure.h"

namespace mvr::mapshop {

enum class Kind { Life, Card };
struct Item {
    Kind kind = Kind::Life;
    int bit = 0;           // Card: the ability bit (engine/assets/AbilityFlag.h)
    std::string name;      // "Extra life", "Wall jump & slide"
    int basePrice = 0;     // in coins, world 1
};

constexpr int kPriceStepPct = 50;  // +50 % per world after the first
constexpr int kMaxLives = 99;
constexpr int kMaxCards = 9;       // of each card

// The shop's shelf, in order: the extra life first, then the move cards.
const std::vector<Item>& catalog();
// The price on world `world` (1-based), rounded to 5 coins.
int price(const Item& item, int world);
// Why `item` can't be bought now ("" = it can): not enough coins, lives full, cards full.
std::string whyNot(const adventure::Slot& s, const Item& item, int world);
// Buys `item` (takes the coins, adds the life / card). False (nothing changes) when whyNot isn't "".
bool buy(adventure::Slot& s, const Item& item, int world);
// Picks card `bit` for the next course (0 or the armed card again = none). False when the slot has no such card.
bool arm(adventure::Slot& s, int bit);
int cardCount(const adventure::Slot& s, int bit);
// May the armed card be used on a course? Not when it sets its own ability cards, has clear conditions, or already has the move.
bool cardUsable(int bit, bool levelRestricted, bool hasClearConditions, int levelFlags);
// The course starts with the armed card: uses one up and disarms. Returns the bit used (0 = none).
int useArmed(adventure::Slot& s);
// Coins collected in a cleared course go to the bank.
void bankCoins(adventure::Slot& s, int coins);

}  // namespace mvr::mapshop
