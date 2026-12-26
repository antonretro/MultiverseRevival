#pragma once
#include <vector>
#include "game/objects/LoopHandler.h"

namespace mvr {

// 6015 Loop Flag: the "right way" marker for Loop Handlers (rules and addresses in LoopHandler.h).
// Original: LoopFlag::vfunction32 @ 0x0059b4b0 (touch, 36-tick cooldown), vfunction49 @ 0x0059b370 (finds its handler: the
// nearest Loop Handler at or right of the flag that needs flags), FUN_00599e10 (adds the flag once)  (confirmed)
// Box: 48 x 48 like the handler, bottom-centre anchor [I]. Not drawn in play.
class LoopFlag {
public:
    LoopFlag(float x, float y, int gateIndex = 0) : x_(x), y_(y), gate_(gateIndex) {}
    int gateIndex() const { return gate_; }
    // The handler this flag belongs to (RequiredCorrectWayCount != 0), -1 if none.
    int findHandler(const std::vector<LoopHandler>& hs) const {
        // Demo 2.1 (FUN_004e2a70) pairs GateIndex with the handler's Index; a level whose numbers match nothing keeps the old rule.
        bool numbered = false;
        for (const LoopHandler& h : hs) numbered = numbered || (h.index() == gate_ && h.required() != 0 && h.x() >= x_);
        int best = -1;
        for (size_t i = 0; i < hs.size(); ++i) {
            if (hs[i].x() < x_ || hs[i].required() == 0 || (numbered && hs[i].index() != gate_)) continue;
            if (best < 0 || hs[i].x() < hs[static_cast<size_t>(best)].x()) best = static_cast<int>(i);
        }
        return best;
    }
    // One tick; true on the tick it is touched and its cooldown is up.
    bool tick(bool touching) {
        const bool hit = touching && cooldown_ == 0;
        if (hit) cooldown_ = LoopHandler::kCooldown;
        if (cooldown_ > 0) --cooldown_;
        return hit;
    }
    float x() const { return x_; }
    float y() const { return y_; }
    bool touches(float l, float t, float r, float b) const { return l <= x_ + 24 && x_ - 24 <= r && t <= y_ && y_ - 48 <= b; }

private:
    float x_, y_;
    int gate_ = 0;
    int cooldown_ = 0;
};

}  // namespace mvr
