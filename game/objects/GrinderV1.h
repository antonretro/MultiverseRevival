#pragma once
#include "game/objects/Grinder.h"

namespace mvr {

// 3027 Grinder (V1, "deprecated" in the editor; the saw of the 2019 build). Same rules as the V2 saw (3048), so it uses the
// same class.
// Original: Grinder (EnemyFactory 0xbd3 = 3027 in v5.22) ctor @ 0x00579380, messages vf45 @ 0x00579540 (stomp 0x38 ->
// "Pressed", Yoshi stomp "YoshiStompImmune"; 0x6d ignored), frame vf223 @ 0x005796a0 (Enemy.sprite 0x5f), draw vf40
// @ 0x00579720 (rotation = age * 3.0, DAT_00790278), size vf232 @ 0x00579640 (36 x scale, DAT_007c58f4). Ctor body: box
// kind 3, 8 x 10 (offset_0x40[1..3]). Status: confirmed that it never moves and spins 3 deg/tick; the circle hitbox radius is
// taken from the V2 saw [I].
using GrinderV1 = Grinder;

}  // namespace mvr
