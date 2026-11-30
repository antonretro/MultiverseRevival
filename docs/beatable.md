# Official levels beatable: static pass (slice 1)

Tool `tests/beat_check.cpp`. A static check only proves a level is NOT beatable; OK_STATIC is not a proof (the bot with a verified replay, slice 2, is). The move model is over-generous on purpose (jump 5 up, 8 across, any drop, vines / pipes / doors as links, water levels swimmable), so UNREACHABLE_STATIC is a real finding and OK_STATIC proves nothing.

| folder | levels | OK_STATIC | UNREACHABLE_STATIC | NO_GOAL | UNBUILT_GOAL | LOAD_ERROR |
|---|---|---|---|---|---|---|
| Demo 2.1 | 94 | 53 | 21 | 2 | 0 | 0 |

## Not OK_STATIC

| folder | level | status | detail |
|---|---|---|---|
| Demo 2.1 | BeginnerBrothers/3 | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | BeginnerBrothers/4 | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | BeginnerBrothers/BONUS | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | BeginnerBrothers/END | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/1-2 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/2-2 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/4-2 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/4-2Sky | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent); NO_START (default spot used) |
| Demo 2.1 | Classic/7-2 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/8-4Underwater | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/Bonus1 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/Bonus2 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/Bonus3 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/Bonus4 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/Bonus5 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/BonusSky1 | NO_GOAL | no goal object and no way out in any stage |
| Demo 2.1 | Classic/BonusSky2 | NO_GOAL | no goal object and no way out in any stage |
| Demo 2.1 | Classic/BonusUnderwater1 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | Classic/BonusUnderwater2 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | SuperMarioBros.Yonder/1-2 | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | SuperMarioBros.Yonder/1-4 | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | SuperMarioBros.Yonder/2-2 | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | SuperMarioBros.Yonder/2-3 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | SuperMarioBros.Yonder/2-4 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | SuperMarioBros.Yonder/3-1 | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | SuperMarioBros.Yonder/3-3 | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | SuperMarioBros.Yonder/3-4 | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | SuperMarioBros.Yonder/4-2 | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | SuperMarioBros.Yonder/4-3 | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | SuperMarioBros.Yonder/4-4 | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | [DEMO] 1-4 Skewer Sanctum | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | [DEMO] CrumblingTowerOfPeril | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | [DEMO] JDFRG - Peach Lava Cave Stuff | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | [DEMO] JDFRG - Spooky Large Mansion | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | [DEMO] JDFRG - Thwomp Caves | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | [DEMO] JDFRG - Toad escapes to prision | EXIT_ONLY | no goal object; it ends through a pipe / door / warp (a bonus or sub level, judge it with its parent) |
| Demo 2.1 | [DEMO] JDFRG - Toad's Underground Speedrun | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | [DEMO] Liftyard Grotto_DEMO_Edition | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | [DEMO] Sewernamic | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | [DEMO] Tower and Fall | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |
| Demo 2.1 | [DEMO] neoarc_Kill'emAll | UNREACHABLE_STATIC | no goal cell reachable from the start even when generous |

## Levels using unbuilt objects (OK_STATIC)

| folder | level | detail |
|---|---|---|
