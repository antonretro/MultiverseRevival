#include "game/objects/BillBlaster.h"
#include <algorithm>
#include <cmath>

namespace mvr {

int BillBlaster::fireId(int fireType) {
    static constexpr int kTable[] = {-1, 2002, 2003, 2004, 2005, 2018, 2023, 3001, 3002, 3004, 3009, 3017, 3018, 3019, 3022, 3047};  // DAT_00877330
    if (fireType < 0 || fireType >= static_cast<int>(sizeof(kTable) / sizeof(kTable[0]))) return -1;
    return kTable[fireType];
}

BillBlaster::BillBlaster(float centreX, float bottomY, int length, int fireType, int interval, int chance, int maxCount, unsigned seed)
    : x_(centreX), y_(bottomY), length_(length < 1 ? 1 : length), fireType_(fireType), interval_(interval), chance_(chance),
      maxCount_(maxCount), seed_(seed) {}

// MSVC rand(), the original's source.
unsigned BillBlaster::rand() {
    seed_ = seed_ * 214013u + 2531011u;
    return (seed_ >> 16) & 0x7fff;
}

BillBlaster::Shot BillBlaster::tick(bool inRange, bool blockedAhead, int existing, float marioX) {
    Shot s;
    const int period = (interval_ < 1 ? 1 : interval_) * 24;
    if (age_ % period == 23 && static_cast<int>(rand() % 100) <= chance_ && inRange && !blockedAhead) {
        const int id = fireId(fireType_);
        if (id > 0 && fireLeft_ != 0 && (maxCount_ == -1 || existing < maxCount_)) {
            s.fired = true;
            if (fireLeft_ > 0) --fireLeft_;
            s.id = id;
            s.x = x_;
            s.y = muzzleY();
            s.dir = marioX < x_ ? -1 : 1;
        }
    }
    ++age_;
    return s;
}

void BillBlaster::tickGravity(const std::function<bool(int, int)>& solidAt, float gravity, float stageH) {
    carriedDx_ = 0.0f;
    if (fallen_) return;
    vy_ = std::min(vy_ + gravity, 4.0f);
    y_ += vy_;
    const int txL = static_cast<int>(std::floor((x_ - 6.0f) / 16.0f));
    const int txR = static_cast<int>(std::floor((x_ + 6.0f) / 16.0f));
    const int ty = static_cast<int>(std::floor(y_ / 16.0f));
    if (solidAt(txL, ty) || solidAt(txR, ty)) {
        y_ = static_cast<float>(ty * 16);
        vy_ = 0.0f;
        onGround_ = true;
    } else {
        onGround_ = false;
    }
    if (top() > stageH + 32.0f) fallen_ = true;
}

}  // namespace mvr
