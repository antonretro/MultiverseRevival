#pragma once
#include <string>
#include "game/player/Contact.h"

namespace mvr::bgm {

// Which looping track plays while nothing special (death, goal, HurryUp) is going on.
//   star          Starman plays until 192 ticks are left, then the STAGE track comes back (FUN_004cad40, confirmed): not the
//                 previous track and never the style default
//   area          a 6050 BGM Area track while Mario is inside it; leaving it puts the stage music back (v7.8 BgmArea::vfunction38 @ 0x00463a70:
//                 when no player is inside and the "was inside" flag is set, it clears the flag and, if its song is the current one,
//                 switches back to the default/stage music; confirmed)
//   stage         the stage track from the level's Theme / chosen song
inline bool starMusicOn(int starTicks) { return starTicks > contact::kStarMusicEnds; }

inline std::string loopTrack(int starTicks, const std::string& area, const std::string& stage) {
    if (starMusicOn(starTicks)) return "Starman";
    return area.empty() ? stage : area;
}

// The zone Mario is inside right now ("" = none); nothing is remembered once he leaves.
struct AreaTrack {
    std::string name, file;
    void update(const std::string& inside, const std::string& insideFile) { name = inside; file = insideFile; }
    void reset() { name.clear(); file.clear(); }
};

}  // namespace mvr::bgm
