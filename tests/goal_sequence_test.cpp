#include <cstdio>
#include "game/objects/GoalSequence.h"
using namespace mvr::goalseq;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
int main() {
    CHECK(flagScore(160) == 5000); CHECK(flagScore(120) == 2000); CHECK(flagScore(90) == 800);
    CHECK(flagScore(50) == 400); CHECK(flagScore(10) == 100);
    CHECK(fireworkCount(291, "SMB") == 1); CHECK(fireworkCount(293, "SMB") == 3); CHECK(fireworkCount(296, "SMB") == 6);
    CHECK(fireworkCount(295, "SMB") == 0); CHECK(fireworkCount(296, "SMB3") == 0); CHECK(fireworkCount(296, "SMW") == 0);
    Countdown c; c.timeLeft = 10; c.fireworks = 3;
    int ticks = 0, shots = 0; while (!c.tick() && ticks < 10000) { ++ticks; if (c.fireworkDue()) ++shots; }
    CHECK(c.score == 500); CHECK(c.fired == 3); CHECK(shots == 3); CHECK(ticks == 10 + 3 * kFireworkInterval + kFireworkTail - 1);
    Countdown z; CHECK(z.tick() == false && z.timeLeft == 0);
    std::printf(fails ? "goal sequence tests FAILED\n" : "goal sequence tests OK\n");
    return fails ? 1 : 0;
}
