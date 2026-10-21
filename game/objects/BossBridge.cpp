#include "game/objects/BossBridge.h"
#include <cmath>

namespace mvr {

BossBridge::BossBridge(float x, float y, int length, bool chain, unsigned seed)
    : x_(x), y_(y), length_(length < 0 ? 0 : length), initialLength_(length < 1 ? 1 : length), chain_(chain), seed_(seed) {}

int BossBridge::tileX() const { return static_cast<int>(std::floor((x_ - 8.0f) / 16.0f)); }
int BossBridge::tileY() const { return static_cast<int>(std::floor((y_ - 1.0f) / 16.0f)); }

// MSVC rand(), the original's source.
unsigned BossBridge::rand() {
    seed_ = seed_ * 214013u + 2531011u;
    return (seed_ >> 16) & 0x7fff;
}

bool BossBridge::tick(float stageGravity) {
    bool event = false;
    if (age_ >= 0) {
        if (age_ == 0) {
            if (chain_) {  // five chain bits, sideways kick rand % 3 - 1 (confirmed), upward start speed placed by eye
                for (int i = 0; i < 5; ++i)
                    pieces_.push_back({chainX() - i * 4.0f, chainY() - i * 2.0f, static_cast<float>(static_cast<int>(rand() % 3) - 1), -1.0f, kChainFrame});
                chain_ = false;
            }
            event = true;
        } else if (age_ % kBreakEvery == 0 && length_ > 0) {
            --length_;
            pieces_.push_back({x_ + length_ * 16.0f, y_, 0.0f, 0.1f, kTileFrame});  // vy 0.1 = DAT_0078f89c (confirmed)
            event = true;
        }
        ++age_;
    }
    for (Piece& p : pieces_) {
        p.vy = std::fmin(p.vy + stageGravity, 4.0f);
        p.x += p.vx;
        p.y += p.vy;
    }
    for (size_t i = pieces_.size(); i-- > 0;)
        if (pieces_[i].y > 8192) pieces_.erase(pieces_.begin() + static_cast<long>(i));
    return event;
}

}  // namespace mvr
