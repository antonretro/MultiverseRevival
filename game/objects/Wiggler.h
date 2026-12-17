#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>

namespace mvr {

// 3039 Wiggler: 4-segment caterpillar that flies into a rage when stomped.
// Original: Wiggler (v7.8 class name; Enemy case 3039 / 0xbdf).
// ctor @ 0x0045e000, properties @ 0x0045e0e0, stomp hit @ 0x0045e3c0 (vf53), anger @ 0x0045e520.
// Status: confirmed unless marked.
//   Segments    Head + 3 trailing body segments                                      (confirmed)
//   Speeds      Calm: 0.5 px/frame, Angry: 1.5 px/frame                              (confirmed)
//   Stomp       Cannot be stomped to death: Mario bounces, Wiggler becomes angry     (confirmed)
//   Flower      Head has flower when calm, loses flower when angry                   (confirmed)
class Wiggler {
public:
    struct Segment {
        float x = 0;
        float y = 0;
    };

    Wiggler(float x, float y, bool angry = false, bool facingLeft = true)
        : x_(x), y_(y), angry_(angry), faceLeft_(facingLeft),
          vx_(facingLeft ? (angry ? -1.5f : -0.5f) : (angry ? 1.5f : 0.5f)) {
        for (auto& seg : segments_) {
            seg.x = x_;
            seg.y = y_;
        }
    }

    float x() const { return x_; }
    float y() const { return y_; }
    void setPosition(float x, float y) {  // a crate lets it out (LevelViewer::releaseCrate): the trail moves with the head
        for (auto& s : trail_) { s.x += x - x_; s.y += y - y_; }
        x_ = x;
        y_ = y;
    }
    float vx() const { return vx_; }
    bool isAngry() const { return angry_; }
    void turnFromEnemy() { if (active_ && !defeated_) { vx_ = -vx_; faceLeft_ = vx_ < 0; } }
    bool isFaceLeft() const { return faceLeft_; }
    bool active() const { return active_; }
    const std::array<Segment, 3>& segments() const { return segments_; }

    void activate() { active_ = true; }
    void deactivate() { active_ = false; }

    // A kicked shell (2.1 canBeHit(5), FUN_0048c000 [C]): one hit knocks the whole Wiggler away.
    bool defeated() const { return defeated_; }
    void knockOut() { defeated_ = true; active_ = false; }

    // Stomp reaction: Mario bounces, Wiggler gets angry!
    void triggerAnger() {
        if (!angry_) {
            angry_ = true;
            vx_ = faceLeft_ ? -1.5f : 1.5f;
        }
    }

    // Ticks motion, history trail for trailing segments, and terrain collision
    template <typename CollisionFn>
    void tick(const CollisionFn& collide, float gravity, float stageFloor = 1000.0f) {
        if (!active_) return;

        tickCount_++;
        // Record trail for following body segments
        trail_.push_front({x_, y_});
        if (trail_.size() > 60) trail_.pop_back();

        // Update trailing segment positions with delay
        constexpr size_t kSegmentDelay = 10;
        for (size_t i = 0; i < segments_.size(); ++i) {
            const size_t idx = (i + 1) * kSegmentDelay;
            if (idx < trail_.size()) {
                segments_[i] = trail_[idx];
                // Add vertical wave undulation
                const float wave = std::sin((tickCount_ + i * 8) * 0.2f) * 2.0f;
                segments_[i].y += wave;
            }
        }

        // Horizontal walk
        x_ += vx_;

        // Wall turnaround
        const int checkTileX = static_cast<int>((faceLeft_ ? (x_ - 10.0f) : (x_ + 10.0f)) / 16.0f);
        const int checkTileY = static_cast<int>((y_ - 8.0f) / 16.0f);
        if (collide(checkTileX, checkTileY)) {
            faceLeft_ = !faceLeft_;
            vx_ = faceLeft_ ? (angry_ ? -1.5f : -0.5f) : (angry_ ? 1.5f : 0.5f);
        }

        // Gravity, landing on the first solid tile row its feet cross (ours [I]: the original Wiggler is an EnemyObjectBase and
        // walks on the ground like the other walkers). Before, it only stopped at stageFloor, the stage's bottom edge, so a
        // placed Wiggler sank through the ground at once and only its flower showed in the dirt (Forest of the Wild, shot 16).
        if (y_ < stageFloor) {
            vy_ += gravity;
            const float ny = y_ + vy_;
            if (vy_ >= 0.0f) {
                const int tx = static_cast<int>(std::floor(x_ / 16.0f));
                for (int row = static_cast<int>(std::ceil(y_ / 16.0f - 0.001f)); row * 16.0f <= ny; ++row)
                    if (collide(tx, row)) {
                        y_ = row * 16.0f;
                        vy_ = 0.0f;
                        return;
                    }
            }
            y_ = ny;
            if (y_ >= stageFloor) {
                y_ = stageFloor;
                vy_ = 0.0f;
            }
        }
    }

    // Stomp / Mario hit check. Returns true if Mario hit Wiggler.
    // If stomped from above, Mario bounces, and Wiggler triggers anger.
    bool checkMario(float mx, float my, float mw, float mh, bool isFalling, bool& stompBounce, bool& hurtMario) {
        if (!active_) return false;
        stompBounce = false;
        hurtMario = false;

        const float wx1 = x_ - 12.0f, wx2 = x_ + 12.0f;
        const float wy1 = y_ - 20.0f, wy2 = y_;
        const float mx1 = mx - mw * 0.5f, mx2 = mx + mw * 0.5f;
        const float my1 = my - mh, my2 = my;

        if (mx2 > wx1 && mx1 < wx2 && my2 > wy1 && my1 < wy2) {
            if (isFalling && my <= wy1 + 6.0f) {
                stompBounce = true;
                triggerAnger();
                return true;
            }
            hurtMario = true;
            return true;
        }

        // Also check body segments
        for (const auto& seg : segments_) {
            const float sx1 = seg.x - 8.0f, sx2 = seg.x + 8.0f;
            const float sy1 = seg.y - 16.0f, sy2 = seg.y;
            if (mx2 > sx1 && mx1 < sx2 && my2 > sy1 && my1 < sy2) {
                if (isFalling && my <= sy1 + 6.0f) {
                    stompBounce = true;
                    triggerAnger();
                    return true;
                }
                hurtMario = true;
                return true;
            }
        }
        return false;
    }

    int headFrame() const {
        const int step = (tickCount_ >> 3) & 1;
        if (angry_) return 180 + step;  // Angry head frames
        return 176 + step;              // Calm head frames
    }

    int bodyFrame(size_t index) const {
        const int step = ((tickCount_ + index * 4) >> 3) & 1;
        if (angry_) return 182 + step;
        return 178 + step;
    }

private:
    float x_ = 0;
    float y_ = 0;
    float vx_ = -0.5f;
    float vy_ = 0;
    bool angry_ = false;
    bool faceLeft_ = true;
    bool active_ = true;
    bool defeated_ = false;
    uint64_t tickCount_ = 0;
    std::array<Segment, 3> segments_{};
    std::deque<Segment> trail_;
};

}  // namespace mvr
