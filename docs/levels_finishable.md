# Can every built-in level be finished? (GitHub #69, 2026-12-23)

Tool: `tests/level_search.cpp` (`mvr_level_search`). It plays the real engine and looks for buttons that reach the goal.
**Proven** = `verifyReplay` (the clear check itself) reached the goal with those buttons, twice, on the build of this date.
**Not found** = the search ran out of time. It does not say the level is impossible: the search starts as small Mario, and it does not
plan for keys, bosses, switches or carried objects. Those levels need a person to play them once.

| Set | Levels | Proven | Side rooms without a goal | Not found yet |
|---|---|---|---|---|
| Demo 2.1 | 94 | 46 | 12 | 36 |
| Ours | 3 | 3 | 0 | 0 |
| Wonder | 21 | 21 | 0 | 0 |
| SM64 | 1 | 1 | 0 | 0 |
| SML1 | 2 | 2 | 0 | 0 |
| SML2 Color | 1 | 1 | 0 | 0 |
| **All** | **122** | **74** | **12** | **36** |

## Not found yet: play these by hand

| Level | Set |
|---|---|
| BeginnerBrothers/3 | Demo 2.1 |
| BeginnerBrothers/4 | Demo 2.1 |
| Classic/4-2 | Demo 2.1 |
| Classic/6-3 | Demo 2.1 |
| Classic/7-4 | Demo 2.1 |
| Classic/8-2 | Demo 2.1 |
| SuperMarioBros.Yonder/1-2 | Demo 2.1 |
| SuperMarioBros.Yonder/1-4 | Demo 2.1 |
| SuperMarioBros.Yonder/2-2 | Demo 2.1 |
| SuperMarioBros.Yonder/2-3 | Demo 2.1 |
| SuperMarioBros.Yonder/2-4 | Demo 2.1 |
| SuperMarioBros.Yonder/3-1 | Demo 2.1 |
| SuperMarioBros.Yonder/3-2 | Demo 2.1 |
| SuperMarioBros.Yonder/3-3 | Demo 2.1 |
| SuperMarioBros.Yonder/3-4 | Demo 2.1 |
| SuperMarioBros.Yonder/4-1 | Demo 2.1 |
| SuperMarioBros.Yonder/4-2 | Demo 2.1 |
| SuperMarioBros.Yonder/4-3 | Demo 2.1 |
| SuperMarioBros.Yonder/4-4 | Demo 2.1 |
| [DEMO] 1-4 Skewer Sanctum | Demo 2.1 |
| [DEMO] Autumn Mario Bro | Demo 2.1 |
| [DEMO] CrumblingTowerOfPeril | Demo 2.1 |
| [DEMO] Desert Temples | Demo 2.1 |
| [DEMO] JDFRG - Just a normal Airship Level | Demo 2.1 |
| [DEMO] JDFRG - Peach Lava Cave Stuff | Demo 2.1 |
| [DEMO] JDFRG - Spooky Large Mansion | Demo 2.1 |
| [DEMO] JDFRG - Toad escapes to prision | Demo 2.1 |
| [DEMO] Liftyard Grotto_DEMO_Edition | Demo 2.1 |
| [DEMO] Sewernamic | Demo 2.1 |
| [DEMO] Shell Whacker Demo | Demo 2.1 |
| [DEMO] Sunrise Skies DEMO | Demo 2.1 |
| [DEMO] Toad Wants to Jump Higher | Demo 2.1 |
| [DEMO] Tower and Fall | Demo 2.1 |
| [DEMO] Toxic Cave Exploration | Demo 2.1 |
| [DEMO] Underground Cave | Demo 2.1 |
| [DEMO] neoarc_Kill'emAll | Demo 2.1 |

## Side rooms

Reached from another level through a pipe or vine, or shown at the end. No goal of their own, so nothing to finish:
Classic/8-4Underwater, Classic/Bonus1, Classic/Bonus2, Classic/Bonus3, Classic/Bonus4, Classic/Bonus5, Classic/BonusSky1, Classic/BonusSky2, Classic/BonusUnderwater1, Classic/BonusUnderwater2, Classic/CommonEntrance, SuperMarioBros.Yonder/The End.

## Proven

BeginnerBrothers/1, BeginnerBrothers/2, BeginnerBrothers/BONUS, BeginnerBrothers/END, Classic/1-1, Classic/1-2, Classic/1-3, Classic/1-4, Classic/2-1, Classic/2-2, Classic/2-3, Classic/2-4, Classic/3-1, Classic/3-2, Classic/3-3, Classic/3-4, Classic/4-1, Classic/4-2Sky, Classic/4-3, Classic/4-4, Classic/5-1, Classic/5-2, Classic/5-3, Classic/5-4, Classic/6-1, Classic/6-2, Classic/6-4, Classic/7-1, Classic/7-2, Classic/7-3, Classic/8-1, Classic/8-3, Classic/8-4, Classic/CommonExit, SuperMarioBros.Yonder/1-1, SuperMarioBros.Yonder/1-3, SuperMarioBros.Yonder/2-1, [DEMO] 1-1, but you are turtle(auto don't move), [DEMO] IceBrosCave, [DEMO] JDFRG - Thwomp Caves, [DEMO] JDFRG - Toad's Underground Speedrun, [DEMO] JDFRG - Welcome to snow Luigi, [DEMO] Somewhat Ruins, [DEMO] Welcome to SFMB, [DEMO] come on, it's practice time demo ver., [DEMO] neoarc_Invinsible!, Resources/Map/StickmanCave, Resources/Map/StickmanMeadow, Tutorial/Tutorial, Resources/Map/SM64 Test - 1-1, Resources/Map/SML1 Test - 1-1, Resources/Map/SML1GB Test - 1-1, Resources/Map/SML2Color Test - 1-1, Wonder Test - 1-1, Wonder Test - 2-1, Wonder Test - 8-1, Wonder Test - AirShip, Wonder Test - Autumn, Wonder Test - Beach, Wonder Test - Castle, Wonder Test - Desert, Wonder Test - DesertCave, Wonder Test - Forest, Wonder Test - GhostHouse, Wonder Test - IceCave, Wonder Test - Mountain, Wonder Test - Mushroom, Wonder Test - Sewer, Wonder Test - SkyLand, Wonder Test - Snow, Wonder Test - Tower, Wonder Test - Underground, Wonder Test - Underwater, Wonder Test - Volcano.
