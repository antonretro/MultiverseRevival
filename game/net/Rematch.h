#pragma once
#include <array>
#include <cstdint>

namespace mvr {
// The ordered input stream stays live at the result screen. Discard a full
// pipeline on both boundaries so held controls never count as votes or vice versa.
struct Rematch {
    static constexpr unsigned pipeline = 10;
    enum Status { Waiting, Restart, Expired };
    unsigned ticks = 0, drain = 0;
    bool submitted = false;
    int votes = 0;
    uint16_t input(bool spectator) const { return submitted && !spectator && !drain ? 1 : 0; }
    Status advance(const std::array<uint16_t,4>& frame, int players) {
        if (drain) return --drain ? Waiting : Restart;
        if (++ticks <= pipeline) return Waiting;
        votes = 0;
        for (int i = 0; i < players; ++i) votes += frame[i] == 1;
        if (votes == players) drain = pipeline;
        else if (ticks >= 60 * 60) return Expired;
        return Waiting;
    }
};
}
