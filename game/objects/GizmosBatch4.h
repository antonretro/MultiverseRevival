#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace mvr {

// 1022 Message Block: SMW speaker block that displays a message popup when hit from below.
// Original: MapObjectMessageBlock (v7.8 class name; MapObject case 1022 / 0x3fe).
// ctor @ 0x006a3800, hit @ 0x006a3b10, state @ 0x005ffc10 (GameStateMessageBlock).
class MessageBlock {
public:
    MessageBlock(int tx, int ty, std::string message = "")
        : tx_(tx), ty_(ty), message_(std::move(message)) {}

    int tileX() const { return tx_; }
    int tileY() const { return ty_; }
    const std::string& message() const { return message_; }
    bool activePopup() const { return popup_; }

    void bonkFromBelow() {
        popup_ = true;
    }

    void closePopup() {
        popup_ = false;
    }

private:
    int tx_ = 0;
    int ty_ = 0;
    std::string message_;
    bool popup_ = false;
};

// 6033 Burner: directional airship flame jet cycling between idle and active fire stream.
// Original: Burner (v7.8 class name; EventObjectFactory case 0x1791).
class BurnerHazard {
public:
    BurnerHazard(float x, float y, int direction = 0, int period = 180)
        : x_(x), y_(y), dir_(std::clamp(direction, 0, 3)), period_(std::max(60, period)) {}

    float x() const { return x_; }
    float y() const { return y_; }
    int direction() const { return dir_; }
    bool flaming() const { return (tick_ % period_) >= (period_ / 2); }

    void tick() { ++tick_; }

    bool hurtsMario(float mx, float my, float mw, float mh) const {
        if (!flaming()) return false;
        float fl = x_ - 8, ft = y_ - 8, fr = x_ + 8, fb = y_ + 8;
        switch (dir_) {
            case 0: fr += 32.0f; break; // Right
            case 1: fb += 32.0f; break; // Down
            case 2: fl -= 32.0f; break; // Left
            case 3: ft -= 32.0f; break; // Up
        }
        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f;
        const float my1 = my - mh, my2 = my;
        return (mx2 > fl && mx1 < fr && my2 > ft && my1 < fb);
    }

private:
    float x_ = 0, y_ = 0;
    int dir_ = 0;
    int period_ = 180;
    uint64_t tick_ = 0;
};

// 6054 Banzai Bill Blaster & 3069 Banzai Bill: giant 64x64 artillery and projectile.
// Original: BanzaiBillBlaster (case 6054 / 0x17a6), BanzaiBill (case 3069 / 0xbfd).
class BanzaiBill {
public:
    BanzaiBill(float x, float y, bool faceLeft = true)
        : x_(x), y_(y), vx_(faceLeft ? -2.0f : 2.0f) {}

    float x() const { return x_; }
    float y() const { return y_; }
    void tick() { x_ += vx_; }
private:
    float x_ = 0, y_ = 0, vx_ = -2.0f;
};

// 2050 Magic Orb: SMB3 fortress boss clear orb.
// Original: MagicOrb (Item case 2050 / 0x802).
class MagicOrb {
public:
    MagicOrb(float x, float y) : x_(x), y_(y) {}
    float x() const { return x_; }
    float y() const { return y_; }
    bool collected() const { return collected_; }

    bool checkCollect(float mx, float my, float mw, float mh) {
        if (collected_) return false;
        if (std::fabs(mx - x_) < (mw * 0.5f + 8.0f) && std::fabs((my - mh * 0.5f) - (y_ - 8.0f)) < (mh * 0.5f + 8.0f)) {
            collected_ = true;
            return true;
        }
        return false;
    }

private:
    float x_ = 0, y_ = 0;
    bool collected_ = false;
};

// 6038 Wind & 6039 Rain: environmental stage weather effects.
// Original: Wind (case 6038 / 0x1796), Rain (case 6039 / 0x1797).
struct WeatherEffect {
    bool windActive = false;
    float windVx = 0.6f;
    bool rainActive = false;
};

// 6044 Animated Pixel Art, 6063 Pixel Art Wall, 6059 Magnet, 6065 Crate, 6061 Music Block Tuner, 6062 On/Off Button.
struct StageGizmo {
    int type = 0;
    float x = 0, y = 0;
    bool active = true;
};

}  // namespace mvr
