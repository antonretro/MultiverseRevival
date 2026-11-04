#pragma once

namespace mvr {

// 6036 FrozenIce (EventObject, class FrozenIce, v8.3 2019 build only): an ice block that holds whatever touches it.
// Original: ctor @ 0x005a8820, touch vfunction204 @ 0x005a8a80, update body @ 0x005a94d0, sound L"FrozenBlockBreak"
// @ 0x005a9940. Status: constants and Mega rule confirmed, box size and freeze effect inferred.
//   life        600 ticks (offset_0x3c copied to the life timer)                                          (confirmed)
//   touch       ignores type ids 4000..4998; a toucher is added to the held list (frozen) unless Mario is  (confirmed)
//               in power state 0xe (Mega), which sends state 0x6e = shatter instead
//   box         32 x 32, centred on X, standing on Y                                                      (ours; the sprite is not named)
//   effect      Mario: frozen like an Ice Bro's ball (LevelViewer::frozenTicks_), once per block          (inferred)
class FrozenIce {
public:
    enum class Touch { None, Freeze, Shatter };

    FrozenIce(float x, float y) : x_(x), y_(y) {}

    // Mario overlapping the box. Returns what happens to him (and to the block).
    Touch touch(bool giant) {
        if (gone_) return Touch::None;
        if (giant) { gone_ = true; broke_ = true; return Touch::Shatter; }
        if (held_) return Touch::None;
        held_ = true;
        return Touch::Freeze;
    }
    // One tick; returns true on the tick the block melts away by itself.
    bool tick() {
        if (gone_) return false;
        if (--life_ <= 0) { gone_ = true; return true; }
        return false;
    }
    bool gone() const { return gone_; }
    bool broke() const { return broke_; }
    bool held() const { return held_; }
    int life() const { return life_; }
    bool touches(float l, float t, float r, float b) const { return l <= x_ + 16 && x_ - 16 <= r && t <= y_ && y_ - 32 <= b; }
    float x() const { return x_; }
    float y() const { return y_; }

    static constexpr int kLife = 600;

private:
    float x_, y_;
    int life_ = kLife;
    bool held_ = false, gone_ = false, broke_ = false;
};

}  // namespace mvr
