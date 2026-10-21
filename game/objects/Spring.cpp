#include "game/objects/Spring.h"

namespace mvr {

bool Spring::tick(bool riderOn) {
    bool launched = false;
    if (state_ == 0) {
        if (riderOn) { state_ = 1; age_ = 0; }  // vf49: a rider -> state 0x38
        return false;
    }
    ++age_;
    if (state_ == 1 && age_ >= kSquashTicks - 1) {  // vf93: age == 7 -> state 0x3e, riders launched
        state_ = 2;
        age_ = 0;
        launched = true;
    } else if (state_ == 2 && age_ >= kRecoverTicks) {
        state_ = 0;
        age_ = 0;
    }
    return launched;
}

float Spring::height() const {
    if (kind_ == Kind::Trampoline) {
        if (state_ == 1 && age_ < 8) return 32.0f - 2.0f * age_;
        if (state_ == 2 && age_ < 4) return 24.0f;
        return 32.0f;
    }
    if (state_ == 1) return age_ < 4 ? 16.0f - (age_ + 1) : static_cast<float>(age_ + 7);
    return 16.0f;
}

int Spring::frame() const {
    if (kind_ == Kind::Trampoline) {
        if (state_ == 1) return age_ < 4 ? 17 : 18;
        if (state_ == 2 && age_ < 4) return 17;
        return 16;
    }
    static constexpr int kSquash[8] = {1, 1, 2, 2, 1, 1, 1, 1};
    const int base = horizontal_ ? 22 : 19;
    if (state_ == 1 && age_ < 8) return base + kSquash[age_];
    return base;
}

}  // namespace mvr
