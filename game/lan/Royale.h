#pragma once
#include <cstdint>

namespace mvr::lan {

// Player bits are shared with the replay ballot. Times are measured from each
// machine's own GO so the two computers never need synchronized system clocks.
struct Royale {
    static constexpr int lives = 3;
    static constexpr uint32_t countdownMs = 3000;
    uint8_t ready = 0;
    uint8_t remaining[2]{lives, lives};
    uint8_t winner = 0;  // 1 host, 2 guest, 3 draw
    bool byGoal = false;
    uint64_t start = 0;

    bool running(uint64_t now) const { return !winner && start && now >= start; }
    uint32_t countdown(uint64_t now) const { return start > now ? uint32_t(start - now) : 0; }
    void markReady(int player, uint64_t now) {
        if (start || winner) return;
        ready |= uint8_t(1 << player);
        if (ready == 3) start = now + countdownMs;
    }
};

// The host gives a close finish a short grace period for a crossing packet.
// Each loss must name the next life count, so a repeated report costs nothing.
struct Referee {
    uint64_t deadline = 0;
    uint32_t best = 0;
    uint8_t candidate = 0, reported = 0;
    bool goal = false;

    bool report(Royale& race, int player, bool finish, int left, uint32_t elapsed, uint64_t now) {
        const uint8_t bit = uint8_t(1 << player);
        if (!race.running(now) || (reported & bit) || (deadline && now > deadline) ||
            elapsed > now - race.start + 100) return false;
        auto& lives = race.remaining[player];
        if (!finish) {
            if (!lives || left != lives - 1) return false;
            if (--lives) return true;
        }
        reported |= bit;
        const uint8_t win = finish ? bit : (3 ^ bit);
        if (!deadline || elapsed < best) {
            best = elapsed;
            candidate = win;
            goal = finish;
        } else if (elapsed == best && win != candidate) {
            candidate = 3;
        }
        if (!deadline) deadline = now + 120;
        return true;
    }
    bool settle(Royale& race, uint64_t now) {
        if (race.winner || !deadline || now < deadline) return false;
        race.winner = candidate;
        race.byGoal = goal && candidate != 3;
        return true;
    }
};
} // namespace mvr::lan
