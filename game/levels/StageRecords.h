#pragma once
// Local best time / best score per stage (1.0; parity with 7.8 GameStateSingleStageClear: "BEST TIME", "BEST SCORE",
// a yellow "NEW!" on a record [C]; the original keeps them in the profile ("Game.StageClear.AddLocalRecord") [C], ours in
// stage_records.json next to config.json [ours]). Keyed by the level's file name (lower case), so a copied or moved file keeps
// its records.
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace mvr {

class StageRecords {
public:
    struct Record {
        int64_t timeMs = -1;  // -1 = none yet
        int score = -1;
        // The best three times, fastest first, with the hero who ran them and the day ("2026-12-26"). The first is timeMs. (8.3.2 lists
        // the top 3 after a level.) Both texts may be empty: a record from before 2.0.
        struct Time { int64_t ms = -1; std::string hero, date; };
        std::vector<Time> top;
    };
    static constexpr int kTop = 3;
    struct Result {
        Record best;          // after this clear
        bool newTime = false, newScore = false;
        int place = 0;        // this clear's place in best.top: 1..3, 0 = not in it
    };
    static std::string keyFor(const std::string& levelPath);
    bool load(const std::string& path);  // a missing file is an empty store (true)
    bool save() const;
    Record get(const std::string& key) const;
    // Records a clear: a shorter time / a higher score replaces the best (the first clear sets both, and is "new").
    Result add(const std::string& key, int64_t timeMs, int score, const std::string& hero = {}, const std::string& date = {});

private:
    std::string path_;
    std::map<std::string, Record> map_;
};

// "1:02:03.45" (h:mm:ss.cc, hours only when there are any) / "--:--.--" for none. The original prints %02d:%02d:%02d.%02d
// with a one-digit hundredths quirk [C]; ours shows real hundredths.
std::string formatClearTime(int64_t ms);

}  // namespace mvr
