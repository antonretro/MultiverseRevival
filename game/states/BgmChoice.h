#pragma once
#include <string>
#include "game/player/Contact.h"

namespace mvr::bgm {

// Which looping track plays while nothing special (death, goal, HurryUp) is going on.
//   star          Starman plays until 192 ticks are left, then the STAGE track comes back (FUN_004cad40, confirmed): not the
//                 previous track and never the style default
//   area          a 6050 BGM Area track; ours: the LAST area entered stays until another one is entered or the level reloads  (inferred:
//                 the original's area event was not found; leaving a zone must not snap back to the theme's own song)
//   stage         the stage track from the level's Theme / chosen song
inline bool starMusicOn(int starTicks) { return starTicks > contact::kStarMusicEnds; }

inline std::string loopTrack(int starTicks, const std::string& area, const std::string& stage) {
    if (starMusicOn(starTicks)) return "Starman";
    return area.empty() ? stage : area;
}

// The sticky area track (name + resolved file), updated every tick with whatever zone Mario is inside right now ("" = none).
struct AreaTrack {
    std::string name, file;
    void update(const std::string& inside, const std::string& insideFile) {
        if (inside.empty()) return;
        name = inside;
        file = insideFile;
    }
    void reset() { name.clear(); file.clear(); }
};

}  // namespace mvr::bgm
