#pragma once
#include <algorithm>

namespace mvr {

// 6012 Enemy Generator: an invisible event that spawns an enemy every so often. It is not in either palette, but 38 levels
// (8 in the demo, 18 in v5.22 and more in v7.8) use it.
// Original: EnemyGenerator (EventFactory 0x177c = 6012) ctor @ 0x00598a40, properties vf2 @ 0x00598b50, spawn step vf49
// @ 0x00598e40, editor box vf40 @ 0x00599530 (v5.22). Status: confirmed unless marked.
//   properties   EnemyType (default -1), GenerateType (-1), Interval (1), Chance (100), MaxCount (3), Range (0),
//                GeneratePosition (0)                                                                              (confirmed)
//   what         EnemyType n -> enemy id 3000 + n; with no EnemyType, GenerateType indexes the table
//                {-1, 2002, 2003, 2004, 2005, 2018, 2019} (DAT_008773e0..f8: items, not enemies)                   (confirmed)
//   when         every Interval * 24 ticks of its age (Interval < 1 counts as 1), when rand % 100 <= Chance, and only while
//                fewer than MaxCount of that enemy are alive                                                        (confirmed)
//   Range 1      the generator rides along with the camera: x = camera left + 128 (DAT_007a5db0), at most the stage width
//                                                                                                                   (confirmed)
//   GeneratePosition 0 / 3   spawns at the generator's own spot (the original adds half the box width: taken as 0)    (confirmed / [I])
//   GeneratePosition 1       a random x across the screen, at the top edge                                           (shape confirmed; edges [I])
//   GeneratePosition 2       32 px past the right screen edge, a random y from 48 px below the top down              (shape confirmed; edges [I])
//   off switch   tiles 0xb2 / 0xb6 inside a position 0 / 3 generator's region stop it; not kept here                    ([I], skipped)
//   ours         only enemies the game can already make are spawned; position 0 / 3 generators run only within one screen
class EnemyGenerator {
public:
    struct Params {
        int enemyType = -1, generateType = -1, interval = 1, chance = 100, maxCount = 3, range = 0, position = 0;
    };
    EnemyGenerator(float x, float y, const Params& p) : x_(x), y_(y), p_(p) {}

    // The id it makes: 3000 + EnemyType, else the GenerateType table, else 0 (nothing).
    int spawnId() const {
        if (p_.enemyType != -1) return 3000 + p_.enemyType;
        static constexpr int kTable[] = {-1, 2002, 2003, 2004, 2005, 2018, 2019};
        if (p_.generateType >= 0 && p_.generateType < 7 && kTable[p_.generateType] > 0) return kTable[p_.generateType];
        return 0;
    }
    int period() const { return std::max(p_.interval, 1) * 24; }
    // One step. roll: a random number; alive: how many of spawnId() exist now. True on the tick it spawns.
    bool tick(int roll, int alive) {
        const int age = age_++;
        if (spawnId() == 0 || age % period() != 0) return false;
        if (roll % 100 > p_.chance) return false;
        return alive < p_.maxCount;
    }
    // Where it spawns (feet) given the camera box; also moves a Range 1 generator along with the camera.
    void place(float camL, float camT, float camR, float camB, float stageW, int rollA, int rollB) {
        if (p_.range == 1) x_ = std::min(camL + 128.0f, stageW);
        switch (p_.position) {
            case 1: sx_ = camL + static_cast<float>(rollA % std::max(1, static_cast<int>(camR - camL))); sy_ = camT; break;
            case 2: sx_ = camR + 32.0f; sy_ = camT + 48.0f + static_cast<float>(rollB % std::max(1, static_cast<int>(camB - camT) - 48)); break;
            default: sx_ = x_; sy_ = y_; break;
        }
    }
    float spawnX() const { return sx_; }
    float spawnY() const { return sy_; }
    float x() const { return x_; }
    float y() const { return y_; }
    const Params& params() const { return p_; }
    int age() const { return age_; }

private:
    float x_, y_, sx_ = 0, sy_ = 0;
    Params p_;
    int age_ = 0;
};

}  // namespace mvr
