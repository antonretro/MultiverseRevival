#pragma once
#include <algorithm>

namespace mvr {

// 6012 Enemy Generator: an invisible event that spawns an enemy every so often. At least 38 levels
// (8 in the demo, 18 in v5.22 and more in v7.8) use it.
// Original: EnemyGenerator (EventFactory 0x177c = 6012) ctor @ 0x00598a40, properties vf2 @ 0x00598b50, spawn step vf49
// @ 0x00598e40, editor box vf40 @ 0x00599530 (v5.22). Status: confirmed unless marked.
//   properties   EnemyType (default -1), GenerateType (-1), Interval (1), Chance (100), MaxCount (3), Range (0),
//                GeneratePosition (0)                                                                              (confirmed)
//   what         EnemyType n -> enemy id 3000 + n; with no EnemyType, GenerateType indexes the 27-entry table at
//                DAT_008773e0 (v5.22, read with read_consts; a 0 ends it after 6020): {-1, 2002, 2003, 2004, 2005, 2018, 2019,
//                8002, 2021, 2023, 3001, 3002, 3004, ?, 3017, 3018, 3007, 3008, 3010, 3011, 3012, 3015, 3021, 3022, 3023,
//                3025, 6020}; entry 13 reads 134074, not an object id: nothing                                       (confirmed)
//                (The shipped levels use 9 = 2023 coins most, then 10 Goomba, 19 / 20 Cheep Cheeps, 25 Dry Bone ...; the old
//                table stopped at 6, so those generators made nothing.)
//   when         every Interval * 24 ticks of its age (Interval < 1 counts as 1), when rand % 100 <= Chance, and only while
//                fewer than MaxCount of that enemy are alive                                                        (confirmed)
//   Range 1      the generator rides along with the camera: x = camera left + 128 (DAT_007a5db0), at most the stage width;
//                once it reaches the stage width it sends itself message 0x76 (the removed state) and generates no more
//                (vf49 @0x00598e40, EnemyGenerator.c:288)                                                             (confirmed)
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
    enum class Source : unsigned char { Enemy, Object, Fire };
    EnemyGenerator(float x, float y, const Params& p, Source source = Source::Enemy)
        : x_(x), y_(y), p_(p), source_(source) {}
    bool fireShooter() const { return source_ == Source::Fire; }
    void finish() { finished_ = true; }
    bool objectChoice(int first, int last) const {
        return source_ == Source::Object && p_.enemyType == -1 &&
               p_.generateType >= first && p_.generateType <= last;
    }
    bool wingedKoopa() const { return objectChoice(13, 13); }
    bool movingShell() const { return objectChoice(55, 58); }

    // The id it makes: 3000 + EnemyType, else the GenerateType table, else 0 (nothing).
    int spawnId() const {
        if (fireShooter()) return 4002;
        if (p_.enemyType != -1) return 3000 + p_.enemyType;
        // Demo 2.1 Object Generator 6035 extends the older 6012 table.
        // Original editor choices: docs/data/editor_enums.txt, table 0x896f28.
        if (source_ == Source::Object) {
            // Match editor names to the same item and enemy IDs used by placed objects.
            // 51 shares Bob-omb's ID and supplies the Ignited flag at spawn.
            static constexpr int extended[] = {
                6017, 6041, 2022, 2026, 2027, 2029, 2030, 2031, 2032, 2033, 2034, 2042, 2047, 2048, 2049,
                3026, 3020, 3029, 3030, 3033, 3034, 3035, 3041, 3043, 3022, 3054, 3060, 3074, 3002, 3004, 3017, 3018
            };
            static_assert(sizeof(extended) / sizeof(*extended) == 58 - 27 + 1);
            if (p_.generateType >= 27 && p_.generateType <= 58) return extended[p_.generateType - 27];
            if (p_.generateType == 13) return 3002;
        }
        static constexpr int kTable[] = {-1,   2002, 2003, 2004, 2005, 2018, 2019, 8002, 2021, 2023, 3001, 3002, 3004, 0,
                                         3017, 3018, 3007, 3008, 3010, 3011, 3012, 3015, 3021, 3022, 3023, 3025, 6020};
        constexpr int n = static_cast<int>(sizeof(kTable) / sizeof(kTable[0]));
        if (p_.generateType >= 0 && p_.generateType < n && kTable[p_.generateType] > 0) return kTable[p_.generateType];
        return 0;
    }
    int period() const { return std::max(p_.interval, 1) * 24; }
    // One step. roll: a random number; alive: how many of spawnId() exist now. True on the tick it spawns.
    bool tick(int roll, int alive) { return tickWithCount(roll, [alive] { return alive; }); }
    template<class Count>
    bool tickWithCount(int roll, Count countAlive) {
        const int age = age_++;
        if (finished_ || spawnId() == 0 || age % period() != 0) return false;
        if (roll % 100 > p_.chance) return false;
        return countAlive() < p_.maxCount;
    }
    bool finished() const { return finished_; }  // a Range 1 generator that reached the stage's end
    // Where it spawns (feet) given the camera box; also moves a Range 1 generator along with the camera.
    void place(float camL, float camT, float camR, float camB, float stageW, int rollA, int rollB) {
        if (p_.range == 1) {
            x_ = camL + 128.0f;
            if (x_ >= stageW) { x_ = stageW; finished_ = true; }  // message 0x76: removed [C]
        }
        switch (p_.position) {
            case 1: sx_ = camL + static_cast<float>(rollA % std::max(1, static_cast<int>(camR - camL))); sy_ = camT; break;
            case 2: sx_ = camR + 32.0f; sy_ = camT + 48.0f + static_cast<float>(rollB % std::max(1, static_cast<int>(camB - camT) - 48)); break;
            default: sx_ = x_; sy_ = y_; break;
        }
        // Fixed 6035 walker coordinates mark the top left, while Enemy takes feet.
        // Demo 2.1 first draws: turtle (88,448) -> (96,464), Shell Whacker
        // (352,320) -> (360,336) and (336,320) -> (344,336).
        if (source_ == Source::Object && p_.position == 0 && p_.range == 0) {
            const int id = spawnId();
            if (id == 3001 || id == 3002 || id == 3004 || id == 3017 || id == 3018 || id == 3043) {
                sx_ += 8;
                sy_ += 16;
            }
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
    bool finished_ = false;
    Source source_ = Source::Enemy;
};

}  // namespace mvr
