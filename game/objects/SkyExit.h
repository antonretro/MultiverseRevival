#pragma once
#include <cmath>

namespace mvr {

// 1015 Sky Exit (MapObject, class MapObjectSkyExit): marks the column a sky (bonus) stage returns to.
// Original: MapObjectSkyExit ctor @ 0x005f45b0, vfunction4 @ 0x005f4640 (sets stage +0xfc = X * 16 + 8, +0x100 = 0, writes no
// tiles), draw vfunction9 @ 0x005f4680 ("Design" sprite, editor only); consumer ControllableObject::ProcessFallOutOfStage
// @ 0x006110c0 -> FUN_0046ad80 (moves the camera to the exit X and calls FUN_0047cce0(X - 80, 0)). Status: confirmed except
// the meaning of the stage mode 3 / flag +0x460 that gates it, which is inferred (we treat "this stage has a Sky Exit" as it).
//   exit x    tile column * 16 + 8                                                  (confirmed)
//   on fall   Mario that drops out of the bottom of the stage reappears at the exit column at the top of the stage,
//             the camera at exit - 80 (the original's X - 80); no life is lost    (consumer confirmed, gate inferred)
struct SkyExit {
    float exitX = 0;

    static SkyExit fromObject(float objectX) {
        SkyExit s;
        s.exitX = std::floor(objectX / 16.0f) * 16.0f + 8.0f;
        return s;
    }
    float cameraX() const { return exitX - 80.0f; }
    static constexpr float kReturnY = 0.0f;  // top of the stage (FUN_0047cce0 second argument; confirmed)
};

}  // namespace mvr
