#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace mvr::lan {

// One host clock. Each planet is timed separately so loading, ready checks and
// the countdown never affect the total. Slots are stable until the room closes.
struct ChallengeRace {
    static constexpr int capacity = 4, planets = 3;
    static constexpr uint32_t countdownMs = 3000;
    struct Runner {
        std::string name;
        int lives = 0;
        bool ready = false;
        uint32_t total = 0, split = 0;
        bool left = false;
        bool present() const { return !name.empty() && !left; }
    };
    std::array<Runner, capacity> players{};
    int me = 0, planet = 1, difficulty = 1, lives = 3, timePercent = 100;
    uint64_t start = 0;
    bool complete = false, results = false;
    int survivor = -1;

    int count() const {
        return int(std::count_if(players.begin(), players.end(), [](const auto& p) { return p.present(); }));
    }
    bool open() const { return planet == 1 && !start && !results; }
    bool running(uint64_t now) const { return start && now >= start && !complete; }
    bool allReady() const {
        if (count() < 2) return false;
        for (const auto& p : players)
            if (p.present() && (results || p.lives) && !p.ready) return false;
        return true;
    }
    void join(int i, const std::string& name) {
        players[i] = {name, lives};
        players[0].ready = false; // let the host decide when the roster is full
    }
    void prepare(bool replay) {
        planet = replay ? 1 : planet + 1;
        start = 0;
        complete = results = false;
        survivor = -1;
        for (auto& p : players) {
            if (p.left) p = {};
            if (replay && p.present()) p = {p.name, lives};
            p.ready = false;
            p.split = 0;
        }
    }
    void settle() {
        if (results || open()) return;
        int alive = 0, last = -1, pending = 0;
        for (int i = 0; i < capacity; ++i) {
            const auto& p = players[i];
            if (p.present() && p.lives) {
                ++alive;
                last = i;
                if (!p.split) ++pending;
            }
        }
        if (alive > 1 && pending) return;
        if (alive == 1) survivor = last;
        complete = true;
        results = alive <= 1 || planet == planets;
        for (auto& p : players) p.ready = false;
    }
    void depart(int i, uint64_t now) {
        if (results) {
            // Preserve the podium even if the winner leaves before the others.
            players[i].left = true;
            players[i].ready = false;
            return;
        }
        players[i] = {};
        if (open()) players[0].ready = false;
        else {
            settle();
            if (!start && !complete && allReady()) start = now + countdownMs;
        }
    }
    bool ready(int i, uint64_t now) {
        auto& p = players[i];
        if (!p.present() || p.ready || (!results && (start || !p.lives)) || (i == 0 && count() < 2)) return false;
        p.ready = true;
        if (!results && allReady()) start = now + countdownMs;
        return true;
    }
    // The host timestamps a finish at receipt, allowing at most one measured
    // LAN round trip for delivery of the countdown and return of the finish.
    bool report(int i, int left, bool goal, uint64_t now, uint32_t rtt = 0) {
        auto& p = players[i];
        if (!running(now) || !p.present() || !p.lives || p.split) return false;
        if (goal) {
            if (left != p.lives) return false;
            const auto elapsed = std::clamp<uint64_t>(now - start, 1, 86400000);
            p.split = uint32_t(elapsed - std::min<uint64_t>(elapsed - 1, std::min(100u, rtt)));
            p.total += p.split;
        } else {
            if (left != p.lives - 1) return false;
            --p.lives;
        }
        settle();
        return true;
    }
    int rank(int i) const {
        const auto& p = players[i];
        if (p.name.empty() || !p.lives) return 0;
        int place = 1;
        for (const auto& q : players)
            if (!q.name.empty() && q.lives && (bool(q.split) != bool(p.split) ? q.split != 0 : q.total < p.total)) ++place;
        return place;
    }
};
} // namespace mvr::lan
