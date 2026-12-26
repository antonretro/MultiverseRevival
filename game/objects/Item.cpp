#include "game/objects/Item.h"
#include <algorithm>
#include <cmath>
#include "game/player/PowerUp.h"

namespace mvr {

static constexpr int T = 16;

// The form a Suit item gives. Progressive ids (2101-2112) resolved as if Mario were big; LevelViewer only makes a Suit
// out of them when he is (small Mario gets the Mushroom instead).
static powerup::Form suitForm(int type) {
    const powerup::Form f = powerup::formForItem(type);
    return f != powerup::Form::None ? f : powerup::progressiveFormForItem(type, true);
}

static bool staysPut(powerup::Form f) { return f != powerup::Form::None && powerup::info(f).flower; }

Item::Item(Kind kind, int blockTx, int blockTy)
    : kind_(kind), x_(blockTx * T + T / 2.0f), y_((blockTy + 1) * T), startY_((blockTy + 1) * T), startX_(blockTx * T + T / 2.0f) {
    if (kind_ == Kind::Coin) vy_ = -4.0f;  // coin pops up out of the block (inferred height)
}

Item Item::placed(Kind kind, int tx, int ty, int type, bool still) {
    Item it(kind, tx, ty);
    it.type_ = type;
    it.placed_ = true;
    it.still_ = still;
    it.state_ = State::Active;
    it.y_ = it.startY_ = static_cast<float>((ty + 1) * T);  // feet on the cell's bottom
    it.vy_ = 0;
    const bool stays = kind == Kind::Coin || kind == Kind::FireFlower || kind == Kind::BoomerangFlower || kind == Kind::Heart ||
                       kind == Kind::HeartContainer || kind == Kind::RottenMushroom || kind == Kind::BigCoin || kind == Kind::Key ||
                       kind == Kind::Clock || (kind == Kind::Suit && staysPut(suitForm(type)));
    it.vx_ = stays ? 0.0f : 1.0f;
    return it;
}

Item Item::gift(Kind kind, float x, float feetY, int type, float vx, float vy) {
    Item it = placed(kind, static_cast<int>(std::floor(x / T)), static_cast<int>(std::floor((feetY - 1.0f) / T)), type);
    it.x_ = it.startX_ = x;
    it.y_ = it.startY_ = feetY;
    it.placed_ = kind == Kind::Coin;  // a coin has to stay a pickup; the rest are not the level's own (spawnLooseItems)
    it.gift_ = it.handedOut_ = true;
    it.walkVx_ = vx < 0.0f ? -it.vx_ : it.vx_;
    it.vx_ = vx;
    it.vy_ = vy;
    return it;
}

int Item::frame(uint64_t tick) const {
    // Frames placed by eye from Item.sprite (85 frames).
    switch (kind_) {
        // StaticCoin::vfunction223 @00555dc0 (2019 build, confirmed): t % 48 -> frame 1 for 24 ticks, then 13, 14, 13 for 8 ticks each. It used to
        // step a frame every 4 ticks (a 16-tick cycle, three times too fast: the coin whirled).
        // A coin popped out of a block (not placed) keeps the quick spin: that is a different class (its timing is not traced).
        case Kind::Coin: {
            // DoorKeyCoin 2024 (Demo 2.1 FUN_004be6d0, the DoorKeyCoin vtable's slot 319 [C]), Item.sprite branch: frames
            // 0x12 + (stage clock & 31) >> 3, 8 ticks each; touched (state 7, popping): (clock & 15) >> 2, 4 ticks each.
            // It never reads the P timer.
            if (type_ == 2024) return 0x12 + static_cast<int>(placed_ ? (tick & 31) >> 3 : (tick & 15) >> 2);
            if (!placed_) { static const int spin[] = {1, 13, 14, 13}; return spin[(tick / 4) % 4]; }
            const int t = static_cast<int>(tick % 48);
            return t < 24 ? 1 : t < 32 ? 13 : t < 40 ? 14 : 13;
        }
        case Kind::Mushroom: return 2;
        case Kind::OneUp: return type_ == 2051 ? 80 : 3;  // 3UP Moon: Item.sprite index 80 (neoarc devlog 2023-12-31)
        case Kind::FireFlower: return 4 + static_cast<int>(tick / 4) % 4;
        case Kind::Star: return 8 + static_cast<int>(tick / 4) % 3;
        case Kind::Heart: { static const int a[] = {0, 0, 0, 0, 0, 1, 2, 1}; return 0x43 + a[(tick % 64) / 8]; }   // 67-69
        case Kind::HeartContainer: { static const int a[] = {0, 1, 2, 1}; return 0x46 + a[(tick % 64) / 16]; }  // 70-72
        case Kind::BoomerangFlower: return 0x49;  // 73 (0x49 + (t & 1) / 2)
        case Kind::PoisonMushroom: return 0x4a;   // 74
        case Kind::RottenMushroom: return 0x4b;   // 75
        // DoorKey::vfunction223 @ 0x00558260 (2019 build): 0x16..0x19, one frame each 4 ticks (confirmed).
        case Kind::Key: return 0x16 + static_cast<int>(tick / 4) % 4;
        // BigCoin::vf223 @ 0x0055c7c0 (v5.22): 0x37 / 0x3b / 0x3f + (t % 40) / 10 for 2037 / 2038 / 2039 (confirmed).
        case Kind::BigCoin: return 0x37 + 4 * (type_ == 2038 ? 1 : type_ == 2039 ? 2 : 0) + static_cast<int>(tick % 40) / 10;
        // Suit items / Clock: the frame their own class's vfunction238 gives (PowerUp.h has the addresses).
        case Kind::Suit: {
            const int f = powerup::itemFrameForType(type_, true);
            return f >= 0 ? f : 2;
        }
        case Kind::Clock: return 0x24;  // Clock::vfunction238 @ 0x005a30a0, state 0x24 (confirmed)
    }
    return 2;
}

// Wings of the winged Rotten Mushroom: 0x53 / 0x54; on the ground 0x54 when t % 32 > 15, in the air when t % 12 > 5.
int Item::wingFrame(uint64_t tick) const {
    if (!winged_ || state_ == State::Emerging) return -1;
    if (onGround_) return tick % 32 > 15 ? 0x54 : 0x53;
    return tick % 12 > 5 ? 0x54 : 0x53;
}

void Item::tick(const CollisionFn& c, float stageGravity, const std::vector<SolidBox>* boxes) {
    boxes_ = boxes && !boxes->empty() ? boxes : nullptr;
    if (state_ == State::Gone) return;
    ++timer_;
    if (liquidSink_) {  // sinking in lava / poison (Item.h sinkInLiquid)
        y_ += 0.15f;
        if (c(static_cast<int>(std::floor(x_ / 16.0f)), static_cast<int>(std::floor((y_ - 1.0f) / 16.0f))) == TileCollision::Solid ||
            y_ > levelBottom_ + 64.0f)
            state_ = State::Gone;
        return;
    }

    if (gift_) {  // flying out of whoever gave it (Item.h gift)
        ++giftTicks_;
        const bool down = vy_ >= 0.0f;
        vy_ = down ? std::min(vy_ + stageGravity, 4.0f) : vy_ + stageGravity * 0.5f;
        if (vx_ != 0.0f) moveX(c);
        moveY(c);
        if (down && (onGround_ || vy_ < 0.0f || giftTicks_ > 0x2b)) {  // vy < 0: a Star has bounced off the ground already
            gift_ = false;
            vx_ = walkVx_;
            if (kind_ == Kind::Coin) falling_ = true;  // keeps falling until it lands
        }
        if (y_ > levelBottom_ + 64.0f) state_ = State::Gone;
        return;
    }

    // Winged items (ours, Beta 6 #121; the Rotten Mushroom keeps its own chase): they hop like the Paragoomba of Demo 2.1
    // (Enemy.h setWinged [C]: vy -1.0 twice, then -3.0, each time on the ground). Walkers keep walking; the rest hop in place.
    if (winged_ && kind_ != Kind::RottenMushroom && state_ == State::Active && !still_) {
        if (onGround_) {
            vy_ = hopCount_ > 1 ? -3.0f : -1.0f;
            hopCount_ = hopCount_ > 1 ? 0 : hopCount_ + 1;
            onGround_ = false;
        }
        vy_ = std::min(vy_ + stageGravity, 4.0f);
        moveX(c);
        moveY(c);
        if (y_ > levelBottom_ + 64.0f) state_ = State::Gone;  // fell out of the stage (Item.h setLevelBottom, bug #71)
        return;
    }
    if (falling_) {
        vy_ = std::min(vy_ + stageGravity, 4.0f);
        moveY(c);
        if (y_ > levelBottom_ + 64.0f) state_ = State::Gone;
        return;
    }
    if ((kind_ == Kind::Coin && placed_) || still_) return;  // a placed coin / a "stays still" item: stays until touched
    if (kind_ == Kind::Coin) {  // pop up and vanish: a counted coin, not a pickup
        vy_ += stageGravity;
        y_ += vy_;
        if (vy_ > 0 && y_ >= startY_ - T) state_ = State::Gone;
        return;
    }

    if (state_ == State::Emerging) {
        y_ -= 0.5f;  // rises one tile in 32 ticks
        if (y_ <= startY_ - T) {
            y_ = startY_ - T;
            state_ = State::Active;
            const bool stays = kind_ == Kind::FireFlower || kind_ == Kind::BoomerangFlower || kind_ == Kind::Heart ||
                               kind_ == Kind::HeartContainer || kind_ == Kind::RottenMushroom || kind_ == Kind::BigCoin ||
                               kind_ == Kind::Key || kind_ == Kind::Clock || (kind_ == Kind::Suit && staysPut(suitForm(type_)));
            vx_ = stays ? 0.0f : 1.0f;
            // A-134: a solid tile right above the block. The wall check used to throw the item 15 px sideways, every tick when a
            // side was solid too. It now walks out of that tile's column (ours: Demo 2.1's tick for this case is not located).
            // Kinds that never walk (Key, Heart, ...) keep the old push out: walking is their only other way to leave the tile.
            inCeiling_ = (!stays || kind_ == Kind::RottenMushroom) && c(blockTx(), blockTy() - 1) == TileCollision::Solid;
            if (kind_ == Kind::Star && !inCeiling_) vy_ = -4.0f;
        }
        return;
    }

    if (kind_ == Kind::FireFlower || kind_ == Kind::BoomerangFlower || kind_ == Kind::BigCoin ||
        kind_ == Kind::Clock || (kind_ == Kind::Suit && staysPut(suitForm(type_)))) return;  // flowers, Big Coins and the Clock stay put
    if (kind_ == Kind::RottenMushroom) {
        // Chase (or flee) Mario's x.
        const float m = 1.0f;
        const float dir = ((targetX_ >= x_) != flee_) ? 1.0f : -1.0f;
        if (vx_ * dir < 0) vx_ += dir * 0.2f * m;
        else vx_ += dir * 0.1f * m;
        vx_ = std::clamp(vx_, -m, m);
        if (blocked_ && onGround_) vy_ = -4.0f;  // hop over the wall (speed placed by eye)
        vy_ = std::min(vy_ + (winged_ ? 0.2f : 0.6f), 4.0f);
    } else {
        vy_ = std::min(vy_ + stageGravity, 4.0f);
    }
    moveX(c);
    moveY(c);
    if (y_ > levelBottom_ + 64.0f) state_ = State::Gone;  // fell out of the stage (Item.h setLevelBottom, bug #71)
}

void Item::moveX(const CollisionFn& c) {
    blocked_ = false;
    x_ += vx_;
    const float half = 7.0f;
    const int top = static_cast<int>(std::floor((y_ - 14) / T));
    const int bottom = static_cast<int>(std::floor((y_ - 0.01f) / T));
    const int tx = static_cast<int>(std::floor((vx_ > 0 ? x_ + half - 0.01f : x_ - half) / T));
    if (inCeiling_ && (x_ - half >= (blockTx() + 1) * T || x_ + half <= blockTx() * T)) inCeiling_ = false;  // walked out
    for (int ty = top; ty <= bottom; ++ty)
        if (!(inCeiling_ && tx == blockTx()) && c(tx, ty) == TileCollision::Solid) {
            x_ = vx_ > 0 ? tx * T - half : (tx + 1) * T + half;
            blocked_ = true;
            vx_ = kind_ == Kind::RottenMushroom ? 0.0f : -vx_;  // the chaser keeps pushing toward Mario
            return;
        }
    // A crate's side (TileCollision.h SolidBox): pushed out on the side its centre is on; it turns only when it was moving
    // into the crate. Feet within kSolidBoxStep of the top: moveY stands it on top instead.
    if (!boxes_) return;
    for (const SolidBox& b : *boxes_) {
        if (y_ <= b.t + kSolidBoxStep || y_ - 14 >= b.b || x_ + half <= b.l || x_ - half >= b.r) continue;
        const bool fromLeft = x_ < (b.l + b.r) * 0.5f;
        x_ = fromLeft ? b.l - half : b.r + half;
        if (vx_ != 0 && (vx_ > 0) == fromLeft) {
            blocked_ = true;
            vx_ = kind_ == Kind::RottenMushroom ? 0.0f : -vx_;
        }
        return;
    }
}

void Item::moveY(const CollisionFn& c) {
    const float prevY = y_;
    if (inCeiling_ && vy_ < 0) vy_ = 0;  // no hop or bounce up through the ceiling
    y_ += vy_;
    onGround_ = false;
    if (vy_ < 0) return;
    const float half = 7.0f;
    if (boxes_)  // landing on / standing on a crate (TileCollision.h SolidBox), the same rule as the walkers (Enemy::moveY)
        for (const SolidBox& b : *boxes_)
            if (x_ + half > b.l && x_ - half < b.r && prevY <= b.t + kSolidBoxStep && y_ >= b.t) {
                y_ = b.t;
                vy_ = (kind_ == Kind::Star) ? -4.0f : 0.0f;
                onGround_ = kind_ != Kind::Star;
                return;
            }
    const int ty = static_cast<int>(std::floor(y_ / T));
    for (int tx = static_cast<int>(std::floor((x_ - half) / T)); tx <= static_cast<int>(std::floor((x_ + half - 0.01f) / T)); ++tx) {
        const TileCollision k = c(tx, ty);
        if (k == TileCollision::Solid || (k == TileCollision::SemiSolid && prevY <= ty * T + 0.01f)) {
            y_ = static_cast<float>(ty * T);
            vy_ = (kind_ == Kind::Star) ? -4.0f : 0.0f;  // stars keep bouncing
            onGround_ = kind_ != Kind::Star;
            return;
        }
    }
}

}  // namespace mvr
