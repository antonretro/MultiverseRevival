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

// Sky stages: the stage key SkyStageName (Stage +0x220, v7.8 Stage.c:345 [C]) names another level file next to this one
// (Demo 2.1 Classic: 2-1 / 5-2 -> "BonusSky1", 3-1 / 6-2 -> "BonusSky2", 4-2 -> "4-2Sky" [C, level data]). Those sky
// stages have EntranceType 3 (Stage +0x208, Stage.c:339 [C]) and a vine (item 2017) inside a block; the Sky Exit 1015 that
// marks the way back is in the stage that sent Mario up [C, level data].
//   enter     Mario's vine state (v7.8 FUN_0067d2b0, _global.c:306150): Up held, the top of his box above y 32 (0x20) and
//             SkyStageName not empty (FUN_00555560 = length > 0) -> Mario state 0x2d, GameStateEnterSky (0x26) [C]
//   EnterSky  GameStateEnterSky.c: Mario keeps on the vine, x = vine x -/+ 6 (DAT_008ca4fc) by facing (vfunction3); at
//             tick 60 (0x3c) the sky stage opens (vfunction4) [C]. The climb itself is state 0x2d at vy -1 (SkyIntro
//             writes vy = DAT_008ca66c = -1.0 before 0x2d) [C value, I that EnterSky uses the same speed]
//             New stage EntranceType 3: the block's vine (FUN_005ec970 finds type 0x7e1) grows 0x60 = 96 px, Mario at
//             vine x, vine y + 15 (DAT_008ca540), facing right, holding it (msg 0x22), then GameStateSkyIntro [C];
//             any other EntranceType: plain play (0x18) [C]
//   SkyIntro  GameStateSkyIntro.c: vy -1, state 0x2d (climbing up by himself), sound "Vine"; at 200 he holds the vine
//             (0x22, vy 0); from 0xe0 = 224 the stage plays on (0x18) [C ticks; the 0xe0 extra test vf48(3) is I]
//   back      falling out of a sky stage (EntranceType 3) returns to the stage that sent him, at its Sky Exit column
//             (ProcessFallOutOfStage, gate "stage mode 3" [I = EntranceType 3])
struct SkyStage {
    static constexpr int kEnterTicks = 60, kIntroHold = 200, kIntroPlay = 0xe0, kEntranceSky = 3, kVineItem = 2017;
    static constexpr float kTopLine = 32.0f, kClimbVy = -1.0f, kRiderY = 15.0f, kSideX = 6.0f, kVineGrow = 96.0f;
    // Mario on a vine climbs out of the top into the sky stage.
    static bool shouldEnter(bool upHeld, float boxTop, bool hasSkyName) { return upHeld && hasSkyName && boxTop < kTopLine; }
    // EnterSky: Mario's x beside the vine (vfunction3): left of it when facing right.
    static float sideX(float vineX, bool facingLeft) { return facingLeft ? vineX + kSideX : vineX - kSideX; }
    // SkyIntro: on tick t (from 0), is Mario still climbing by himself / does the player have control yet.
    static bool introClimbing(int t) { return t < kIntroHold; }
    static bool introDone(int t) { return t >= kIntroPlay; }
};

}  // namespace mvr
