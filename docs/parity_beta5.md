# Parity check for Beta 5 (2026-11-25)

Fresh gap list against the original builds (Demo 2.1 / v7.8 / v5.22 decomps and `docs/object_index.md`), using the branch tip `1c9e461`. It replaces the stale lists in `docs/ROADMAP.md` and `docs/AUDIT.md` where they disagree (see "Stale docs" at the end). Evidence labels: [C] confirmed from decomp / data / code, [I] inferred, [unknown] not recovered. "Levels" = shipped levels using the object (site/data/objects.js; the 2019 set counts only the 240 of 290 files that load).

## Counts

| Area | Result |
|---|---|
| Characters | Luigi, Toad and Peach have confirmed numbers; Revival uses Mario's physics for all (3 big gaps, 4 values unrecovered). Wario and Yoshi are not original playable characters (Revival inventions) |
| Vehicles and helmets | 5 vehicle kinds + 2 helmets, all play; every riding/ability rule is [guess] except Yoshi tongue speed and knock numbers; 4 concrete bugs (egg never hatches Yoshi, Mario not raised, no colour art, fireball and tongue on one press) |
| Enemies | **0 of 50 spawn-and-draw only.** 23 still have guessed numbers |
| Gizmos and lifts | 0 palette objects missing. Lift types 10-14 stand still (5 of 15), 5 property keys are ignored (Cannon x3, Generator, Conveyor, Burner x2), 4 gizmos + Banzai have no original class |
| Other original features | 25 rows checked: biggest = `BackgroundTheme` level key never read (about 85 v5.22 + 80 v7.8 levels) |

## Top gaps by how often a player meets them

1. **Lift riders are not carried** and lift types 10-14 stand still: lifts are in 268 levels. (Section 4)
2. **`BackgroundTheme` level key is never read**: set in about 85 (v5.22), 80 (v7.8), 1 (demo) levels. Effect unknown: verify in one level first. (Section 5)
3. **Luigi and Toad play like Mario**: Luigi slides 3x longer and jumps ~16 px higher; Toad walks 1.75, runs 3.15 / 3.75, jumps ~15 px lower, hitbox 24 vs 31. Real numbers are in section 1. Applies to every level when the player picks them.
4. **Yoshi in 23 levels**: mount trigger, tongue length, eat list, colours and hurt rules are all guesses; mounted Yoshi has no flutter, Mario is not raised, egg does not hatch Yoshi. (Section 2)
5. **Cannon** (32 levels) ignores Chance, FireType, Ignited; **Object Generator** (29) ignores Range; **Conveyor** (20) ignores Design; **Burner** (8) ignores Action, Bullet. (Section 4)
6. **Enemy fidelity**, by levels: Bowser Jr. 11, Boo 10, Boom Boom 8, Goombrat 8, Monty Mole 7, Magikoopa 7 ... Rex, Eerie and Rugby Ball stay unrecoverable with the current decomp. (Section 3)
7. **Goomba Shoe** (10 levels): riding rules never extracted (GoombaShoe.c is 1893 lines, unread); ShoeType, Winged, PowerUp keys ignored.
8. Animated Pixel Art (11 levels): Behavior key meaning unknown.
9. Sky stages (`SkyStageName`, ~5 levels per set), level `EntranceType` (8-9 levels per set), Lighthouse (3 levels): not built. (Section 5)
10. Wall jump: Revival claims "not in any original build" but WallJump / WallSlide strings exist in the 2019 and Demo decomps: the claim is disputed.

## 1. Characters

Sources: v5.22 = `recovery/export/Mario2019` (+ `recovery/bin/v5.22/Mario.exe`), v7.8 = `recovery/export/Mario78` (exe `recovery/bin/v7.8-2023/Mario.exe`), Demo 2.1 = `recovery/export/MarioDemo21` (exe `recovery/bin/demo2.1/Mario.exe`). Theme data = `recovery/data/v5.22/Resources/GameThemes/*/ThemeSettings.json` (decrypted with `recovery/tools/sfmb_json.py dec`).
Units: px/tick and px/tick^2 (60 ticks/s). Ids: Mario 7001, Luigi 7002, Toad 7003, Peach 7004 (Demo only).
Labels: [C] read from decomp/exe/data (location given), [I] inferred, [unknown] not recovered.

Caveat: `recovery/bin/v7.8/Mario.exe` gives garbage for the v7.8 DAT_ constants (same timestamp as v5.22). Use `recovery/bin/v7.8-2023/Mario.exe`, which matches the decomp.

| Character | Feature | Original | Revival today | Label/evidence |
|---|---|---|---|---|
| Mario | walk max / accel | 1.5 / 0.05 | 1.5 / 0.05 (Physics.h) | [C] v5.22 ctor @005c0f80 (fields 0x48, 0x40); v7.8 Mario.c same; demo FUN_0055d800 case 0x1b59 |
| Mario | run max (classic / other / star) | 3.0 / 3.125 / 3.5; run accel 0.075 | same | [C] ctor fields 0x4c/0x50/0x54/0x44 (values agree in v5.22, v7.8, demo) |
| Mario | decel walk / skid accel | 0.075 / 0.2 | same | [C] fields 0x58 / 0x5c (Physics.h names them decelWalk, accelSkid) |
| Mario | jump start / hold ticks | -4.0 / 27 | -4.0 / 27 | [C] field 0x60 = DAT_007917e0 (-4.0), 0x64 = 0x1b |
| Mario | jump apex (standing) | about 63 px | about 63 px (shared) | [I] v0^2/(2g) with rise g = 0.375 x 0.33 (Physics.h); discrete sum gives about 62-63 px; speed tiers add -0.25 each |
| Luigi | walk max / run max | 1.5 / 3.0, 3.125, 3.5 | same as Mario | [C] v5.22 Luigi ctor @005c11e0; v7.8 Luigi.c @005b24a0 (same values) |
| Luigi | decel walk (slide) | 0.025 (Mario 0.075) | 0.075 (shared) | [C] ctor field 0x58 = DAT_00789dc8 = 0.025 (v5.22); v7.8 DAT_008ca390 = 0.025; demo FUN_00606f20 0x19c = 0x3ccccccd |
| Luigi | skid accel | 0.15 (Mario 0.2) | 0.2 | [C] field 0x5c = DAT_007c39c0 = 0.15 (v5.22); v7.8 DAT_008ca3c8 = 0.15 |
| Luigi | jump start | -4.5 (Mario -4.0) | -4.0 | [C] field 0x60 = DAT_007c733c = -4.5; v7.8 DAT_008ca6a4 = -4.5; demo FUN_00606f20 0x1a4 = 0xc0900000 |
| Luigi | jump apex (standing) | about 79 px | about 63 px | [I] v0 = -4.5, rise state capped at 33 ticks (jump state 0x21), then fall; about 79 px |
| Luigi | flutter jump | only theme SMB2 has LuigiDoesFlutterJump = true; picks sprite "FlutterJump" in jump state when flag and FUN_00470820() | not implemented (no code reads the flag) | [C] flag: ThemeSetting.c l.215-216 (+0x119); data: SMB2 true, all other 33 themes false. Reader: v5.22 _global.c l.252304-252306 (type 0x1b5a and flag at theme+0x2b1). v7.8 _global.c l.317826 (FUN_006a89c0). Vertical physics change: none found [I] (sprite only) |
| Toad | walk max / accel | 1.75 / 0.05 | 1.5 | [C] v5.22 Toad ctor @005c1420 field 0x48 = DAT_007dfc0c = 1.75; v7.8 Toad.c DAT_0082048c = 1.75; demo factory 0x18c = 0x3fe00000 |
| Toad | run max | 3.0 / 3.15 / 3.75 | 3.125 / 3.5 | [C] fields 0x4c/0x50/0x54 = 3.0 / 3.15 / 3.75 (v5.22 DAT_007dfc10/14; v7.8 DAT_00820490/94) |
| Toad | decel / skid | 0.075 / 0.25 | 0.075 / 0.2 | [C] field 0x58 = DAT_007df1c4 (0.075); 0x5c = DAT_007abdc0 = 0.25 |
| Toad | jump start | -3.5 (about 48 px) | -4.0 | [C] field 0x60 = DAT_007c9a10 = -3.5; v7.8 DAT_008ca69c = -3.5; demo factory 0x1a4 = 0xc0600000 |
| Toad | jump-same-height flag (WL2 only) | ToadJumpsSameHeightAsMario = true in WL2; Toad then uses -4.0 | not implemented | [C] flag ThemeSetting.c l.212-213 (+0x118); WL2 data true, others false. Speed getter @005c15c0 (_global.c l.207595-207600): flag false -> object field +0x148 (Toad -3.5), true -> -4.0 (DAT_007917e0). [I] field +0x148 is the jump value |
| Toad | hitbox | width 12; state 0xe (duck) height 24 x scale (Mario 31 x scale); default big height 24 x scale unless small state | Mario box: theme ControllableObjectBigHeight 32 (sprite-based for roadmap only) | [C] Toad::vfunction232 @005c1610 (vs MarioBase::vfunction232, MarioBase.c l.65+). [I] the branch conditions FUN_0047e300(1)/(5) are not decoded. v7.8 Toad vfunction not checked |
| Toad | timer field | Toad_data +0x4 = 900 at spawn | none | [C] Toad ctor offset_0x4 = 900 (Toad.c l.12); demo factory 0x1e0 = 900. [unknown] purpose (vfunction40 @005c1a10 draws a text/sheet when the timer is below offset_0xb8) |
| Toad | speech | "THANK YOU DUDE!" at castle | none | [C] 2019 _global.c @004f1150 case 0x1b5b (flavour, not physics) |
| Peach | physics | demo factory: same numbers as Mario (walk 1.5, run 3.0/3.125/3.5, jump -4.0, decel 0.075, skid 0.2) | same as Mario (Physics.h) | [C] demo FUN_0055d800 case 0x1b5c -> LAB_0055db07 (defaults). No 2019 or v7.8 class (classes.tsv) |
| Peach | define values (unused?) | walk 1.4, run 3.0/3.0/3.3, jump -3.9, decel 0.075, skid 0.2, mid-air float flag | n/a | [C] demo FUN_00431580 (l.31810+) define builder. Conflicts with the factory; Toad's define also conflicts (2.0 walk vs factory 1.75), while 2019/v7.8 agree with the factory. [I] factory values win |
| Peach | float | [unknown] Peach has no float code found. Keys useFlutterJump (+0x54) and useMidAirFloat (+0x55) are read by the demo define loader FUN_005b85a0 (_global.c l.327904-328045) | none | [unknown] per-character values not decoded |
| Peach | sprites | PeachSmall, PeachBig, PeachFire, ... (Demo data only) | v5.22 has no Peach sheets: Mario sheets used | [C] Demo Sprite folder list; v5.22 Sprite folder (Character.h, LevelViewer.cpp l.1437-1440) |
| Peach | power-ups | none in the v5.22 default list; demo themes unread | only "Peach:X" entries allow a suit (StyleRules::supportsPowerUp) | [C] ThemeSetting default string (2019 _global.c l.129865) |
| Wario | playable? | no. Costume id 16 "Wario" (CostumeCharacter, costume table). No Wario class in any export | Options: no. Roadmap character 1: costume 16 art, shoulder slide | [C] game/player/Costume.cpp l.35; classes.tsv (no Wario). Revival slide: LevelViewerRoadmap.cpp (run+down on ground, slide 3.2) |
| Wario | charge / shoulder bash in original | none found | Revival invention | [C] no decomp match; [I] Revival-only (RoadmapHub.cpp l.133) |
| Yoshi | playable? | no, mount 8001 (class Yoshi, 2019 and 7.8). Costume id 13 "Yoshi" | Options: no. Roadmap character 2: costume 13 art, float + eat | [C] Yoshi.c; object_index.md "8001 Yoshi (vehicle)" |
| Yoshi | flutter | none: no flutter/flight string in Yoshi.c; blue Yoshi flight is a header guess | Revival invention: hold Jump while falling, push vy -0.6, 30 ticks (LevelViewerRoadmap.cpp l.58-59) | [C] grep Yoshi.c; Revival per roadmap_features.md l.72 |
| Yoshi | eat / tongue | tongue +4 px/tick out, -4 back, while Mario state < 8 and nothing held (max length not found) | Run eats ahead (roadmap only) | [C] YoshiTongue.c l.137-160 (object_index.md); [unknown] max length, eat list |
| All | gravity / fall | rise 0.375 x stage gravity 0.33; fall 1.0 x 0.33; max fall 4.0 | same (Physics.h JumpRules) | [C] Physics.h (cites 005663a0, demo). No character ctor writes these fields (v5.22, v7.8, demo), so shared [C] |
| All | swim | no swim fields or methods in Luigi.c / Toad.c; uses base Swim states | same | [C] class files only have ctor/dtor (+ Toad hitbox/timer methods) |
| All | sheet names | Luigi%ls, Toad%ls, NyleLuigi%ls (not small) | LuigiSmall, ToadBig, ... (character.h sheetFor) | [C] v5.22 _global.c l.207580 (Luigi), l.207629 (Toad, enclosing @005c18f0), l.208019-208023 (NyleLuigi) |
| All | power-up allow lists | Luigi:X / Toad:X entries per theme (SMB2 Luigi 22, Toad 20; SML2 Luigi 2, Toad 0; SMW Luigi 10, Toad 7) | same format (StyleRules.cpp) | [C] theme JSON decrypted; StyleRules::from / supportsPowerUp |
| All | HUD | Hud frames 40 Luigi, 41 Toad, 43 Peach | same (HudValues::Character) | [C] Hud.sprite (docs/object_index R3) |
| All | style limits | SupportedCharacters per theme (e.g. SMB2 Mario,Luigi,Toad; SMB Mario,Luigi,Toad,NyleLuigi) | same; blocked = plays Mario | [C] theme JSON; LevelViewer.cpp l.1430-1431 |
| All | per-stage PlayableCharacters | key exists in v5.22 Credits.map etc. | not read | [C] docs/object_index R3 |
| All | big/small box | big 32, small 16 (theme) | same, except Toad big width/height as above | [C] ControllableObjectBigHeight 32 / SmallHeight 16 in all 34 themes |

### Gaps, most noticeable first
1. Luigi: slides far longer (decel 0.025 vs 0.075) and jumps about 15-16 px higher (-4.5). Revival uses Mario's numbers. Fix in Physics.h per character.
2. Toad: walks faster (1.75 vs 1.5), runs faster (3.15 / 3.75), skids quicker, and jumps about 15 px lower (-3.5), except in WL2 (ToadJumpsSameHeightAsMario). Not implemented.
3. Toad hitbox: duck/special height 24 vs Mario 31 (and default big 24 x scale). Players may notice gaps. Not implemented.
4. Peach: demo factory = Mario numbers, so the current "Peach = Mario" is right for the demo. Her define values disagree, and her float is [unknown]. Only the sheets are missing in v5.22.
5. Luigi flutter: only in SMB2, and only a sprite in the original (physics [I]). Revival does nothing; low impact.
6. Wario and Yoshi: not original playable characters. Their abilities are Revival-only (roadmap). Label them as ours, not parity.
7. Not recovered: Peach float time, Yoshi tongue max length and eat list, Toad timer (900) purpose, v7.8 Toad hitbox and jump-flag reader offsets, exact FUN_0047e300 / FUN_00470820 conditions.

## 2. Vehicles and helmets

Item | levels | Original | Revival today | Gap | evidence
--- | --- | --- | --- | --- | ---
8001 Yoshi mount and ride | 23 | Mount flag is `Yoshi_data` +0x34 [I name]; every riding branch tests it [C]. Mount trigger NOT FOUND [unknown] | Mounts when Mario lands on Yoshi from above, Yoshi follows Mario's feet [guess] (`YoshiVehicle::canMount`, `updateYoshi`) | Trigger is a guess. Mario is NOT raised: `syncRider` only moves Yoshi, no `player_.shift` anywhere in the Yoshi path [C] | docs/object_index.md:2069-2071; game/states/LevelViewerBatch3.cpp:332-368 (updateYoshi), 361-364 (syncRider)
8001 Yoshi tongue | 23 | Tongue +4 px/tick out, -4 back [C] (YoshiTongue.c:137-160). Max length NOT FOUND; eatable enemies NOT FOUND [C] | Speed 4 [C]; max 48, edible Goomba/Koopas/Buzzy only [guess] (Vehicles.h status list) | Max length and edible set are guesses. Tongue is a placeholder pink bar drawn by eye, flagged STANDIN (LevelViewerBatch3.cpp:1341-1346) | docs/object_index.md:2077; game/states/LevelViewerBatch3.cpp:386-411, 1336-1351
8001 Yoshi eat and spit | 23 | Mouth state flag +0x2c [I]; spit path not traced [unknown] | Eat on contact, spit with Run; Red spits 3 fireballs [guess] (LevelViewerBatch3.cpp:391-399) | Spit and eat rules all guessed | docs/object_index.md:2076
8001 Yoshi knock | 23 | Msg 0x37: x +-3.0, y -2.0, plays "Kicked" [C] (Yoshi.c:515-545) | Same numbers used when hurt while mounted (`scareAway`), then Yoshi runs off for 150 ticks and vanishes [guess] | "Runs away" is not confirmed by the decomp (no damage handler in Yoshi.c) [C] | docs/object_index.md:2073-2074; game/states/LevelViewerBatch3.cpp:432-444
8001 Yoshi hurt and dismount | 23 | Rider-damage route NOT FOUND [unknown]; dismount path [unknown] | Hit: Mario keeps power-up, 90 ticks invincible [guess]. Dismount Run+Down, hop -4.5 [guess] (LevelViewerBatch3.cpp:364-368) | All guessed | game/states/LevelViewerBatch3.cpp:364-368, 432-444
8005 / 8006 / 8007 Yoshi colours | 0 / 1 / 0 | Yoshi.c has no colour branch [C]; 8005-8007 share ctor 005ace40 and vftable 007da3bc [C]. Colour abilities NOT confirmed [unknown] | 4 colours in enum; ALL draw the same `Vehicle` sheet frame 0/1 with no tint (LevelViewerBatch3.cpp:1336-1341) [C]. Red fire, Yellow quake, Blue flight are guesses (Vehicles.h `flightTick`, `startPound`, `spitsTripleFire`) | No per-colour art or tint. Colour abilities are invented, not original. Yellow quake knocks Goomba-type enemies within 96 px and gives +200 [guess] | docs/object_index.md:2078; game/states/LevelViewerBatch3.cpp:366-383, 390-396; Vehicles.h
Yoshi flutter jump | n/a | No flutter in Yoshi.c; grep for "flutter" in Mario2019/Mario78 decomp hits only ThemeSetting.c and _global.c [C] | Mounted Yoshi: none. Flutter (30 ticks, -0.6 px/tick) exists only for the roadmap playable Yoshi (`roadmapCharacter_==2` in `updateRoadmap`, LevelViewerRoadmap.cpp) [guess, not original] | Mounted Yoshi has no flutter. The roadmap flutter is not backed by the original | game/states/LevelViewerRoadmap.cpp (updateRoadmap); game/states/RoadmapHub.cpp:134
2019 Yoshi Egg (item, hatches to 8001) | 1 (object_index) | vfunction50 at timer 42 calls FUN_0048c4d0(x, y, 0x1f41, 0) to spawn 8001 [C] (object_index.md:829) | Egg ticks and counts `eggsHatched` but spawns NO Yoshi; comment says "not built yet" [C] | Hatch does not spawn Yoshi (confirmed gap) | game/states/LevelViewerFinal.cpp:45-56
Fire Mario fireball while mounted | 23 (Yoshi) | No source found [unknown] | Run fires a fireball in Fire form (`updateFireballs`) AND Run starts the tongue or spits (`updateYoshi`) on the same press. Nothing checks `yoshiRider` [C] | Double action: fire and tongue on one press; not a designed interaction. Found by reading only, no test covers it | game/states/LevelViewer.cpp:739-741, 2343-2345; LevelViewerBatch3.cpp:334, 389-396; tests/batch3_objects_test.cpp (class tests only)
8004 Goomba's Shoe | 10 | GoombaShoe class (2019 ctor FUN_005b3bd0 [C]). Kick: y -3.0, x -2.0 or +2.0 by side, "Kicked" [C] (GoombaShoe.c:186-194). Settings keys `PowerUp`, `Winged`, `ShoeType` [C]. Riding rules not extracted even though GoombaShoe.c is 1893 lines [unknown] | Mount on landing, hop every 30 ticks on ground, Run+Down dismount, one hit breaks it, spike immunity: all [guess] (`GoombaShoe`, LevelViewerBatch3.cpp:447-486) | (a) Riding rules never extracted: a decomp gap, not an original gap. (b) `ShoeType` (3 entries), `Winged`, `PowerUp` keys are ignored: the loader reads only Type, X, Y (LevelViewerBatch3.cpp:171-186) [C] | docs/object_index.md:2209-2216; Vehicles.h GoombaShoe; game/states/LevelViewerBlockTiles.cpp:81-82
8003 Clown Car | 0 | ClownCar class, ctor FUN_005b1a30 [C]; setting `IsFireClownCar` [C]; constants 60.0 / 20.0 / 500.0 [I], flight not extracted | Mount on landing; Left/Right accel 0.15, sink 0.04, max 2.5, Jump rises; one hit breaks it. All [guess] (Vehicles.h ClownCar) | Fire variant (`IsFireClownCar`) is not built and the key is ignored [C]. Flight numbers are guesses | docs/object_index.md:2210; game/states/LevelViewerBatch3.cpp:486-516
8002 Lakitu's Cloud | 0 direct (Lakitu, 23 levels, drops it on defeat) | Cloud class (2019 ctor 005b0a90 [C]); vfunction115 has candidate constants 0.5, 2.0, 16.0, 3.0 [I]; Lakitu drops empty cloud on defeat [C] (Lakitu.h:10). FollowingCloud class also exists (classes.tsv:283), link to 8002 [unknown] | Rides when Mario touches it, moves with Left/Right/Up/Down at 1.5 px/tick, ~600-tick lifetime, then expires (`LakituCloud`, Lakitu.h:51-66; LevelViewerBatch1.cpp:491-502) | Movement numbers and lifetime are not from the decomp. Whether it follows Mario (FollowingCloud) is not checked. object_index.md:1895 still says "todo" (stale; AUDIT says DONE) | docs/object_index.md:1895-1911; game/objects/Lakitu.h:51-53
9001 Buzzy Beetle shell helmet | 0 | HelmetBuzzyBeetle, id 0x2329 [C] (`_global.c:106823`); plays HelmetWear [C]. Hit filter blocks only ids 0xbc2-0xbc6 and 0xbde [I] | Touch to wear, one hit absorbed then gone, one helmet at a time [guess] (`updateHelmets`, `wearableAbsorbHit`) | Hit filter (vfunction247) not built: any hurt is absorbed | docs/object_index.md:2211-2213; game/states/LevelViewerBatch3.cpp:518-535, 540-560
9002 Spiny shell helmet | 0 | HelmetSpiny, id 0x232a [C]; plays HelmetWearSpike [C]. Filter passes ids 0xbbe, 0xbd3, 0xbe5 [I]; meaning of absorbed hits not confirmed | Worn Spiny lets Mario stomp Spiny enemies [guess] (LevelViewer.cpp:2063) | Filter not built; stomp rule is a guess | docs/object_index.md:2212-2213
HelmetPumpkin (9500 / 0x251c) | n/a | Class `HelmetPumpkin` ctor @005b2000 sets type `0x251c` (9500), `Helmet.sprite` frames 8..11 [C] | Built (`ShellHelmet::Kind::Pumpkin`, `PaletteData.cpp` Etc > Helmets, `LevelViewerBatch3.cpp`) | Done (usable in any theme; original gated to Halloween / SMB / SMB1E) | recovery/export/Mario78/decomp/HelmetPumpkin.c; Resources/Sprite/Helmet.sprite

Part 2 summary: Yoshi (23 levels) is the main gap. Mount trigger, colours, tongue limits, eat list, knock/hurt, and riding rules are all [guess]. The mounted Yoshi does not raise Mario, the colours have no art, the egg does not hatch Yoshi, and Fire Mario fires alongside the tongue. Shoe (10 levels) has riding rules as guesses and ignores its three settings keys.


## 3. Enemies

**Spawn-and-draw only: none.** All 50 palette enemies spawn, move, hurt Mario and die (docs/AUDIT.md, tests in batch1/2/3_objects_test). The gap is *fidelity*: 23 enemies still carry guessed numbers or rules (E1-E6 sections of docs/object_index.md). Ranked by shipped levels using the enemy (site/data/objects.js):

| Enemy | Levels | Still guessed (not read from the original) | Section |
|---|---|---|---|
| Bowser Jr. 3032 | 11 | walk speed, charge and shell timing | E1 |
| Boo 3033 | 10 | touch radius, dead path | E1 |
| Boom Boom 3042 | 8 | stomp limit 9/18, stomp-kill rule, charge and leap not wired | E1 |
| Goombrat 3060 | 8 | walk speed 0.5, stomp kill | E1 |
| Monty Mole 3035 | 7 | hop interval, squash time, burrow (not built) | E2 |
| Magikoopa 3041 | 7 | relocation offset, aim sign, muzzle, RNG | E2 |
| Fish Bone 3034 | 6 | wander speed, damage after the charge | E2 |
| Rocky Wrench 3036 | 6 | pop stop, wrench gravity/lifetime/damage | E2 |
| Stretch 3044 | 5 | fall-out after a stomp, vf167/vf169 gates | E3 |
| Aggressive Piranha 3051 | 4 | out-time 91, sink speed, retreat rule | E3 |
| Rex 3083 | 4 | everything (Demo-only, unnamed vtable slots) | E3 |
| Goombud 3074 | 3 | ledge turn, touch rule | E3 |
| Heavy Fire Bro 3078 | 3 | HP / stomp count, throw roll, frames | E4 |
| Chargin Chuck 3031 | 2 | throw interval 90, Rugby Ball speed, box | E4 |
| Custom Enemy 3068 | 2 | flyer, lift, shell, weapon, reactions (only walks) | E4 |
| Dry Bowser 3082 | 1 | bone/breath timings, stomp rule, HP scale 100 vs 10000 | E4 |
| Boulder 3075 | 1 | roll speed, lifetime, stomp outcome (base stomp likely applies) | E5 |
| Jumping Piranha 3084 | 1 | gravity, leap timer, peak (launch -7.0 confirmed) | E5 |
| Rugby Ball 3076 | 0 | speed, gravity, bounce, lifetime | E5 |
| Eerie 3085 | 0 | sine amplitude/period/speed, touch rule | E5 |
| Pokey 3080 | 0 | stomp segment rule, sway, box, frames | E6 |
| Heavy Boomerang Bro 3077 | 0 | HP/stomps, throw speed, frames | E6 |
| Heavy Ice Bro 3079 | 0 | HP/stomps, throw speed, frames | E6 |

Not re-audited here: the enemies built before the E-batches (Goomba, Koopas, Piranha, Dry Bone, Hammer / Fire / Boomerang / Sledge / Ice Bros, Lakitu, Cheep Cheeps, Blooper, Bob-omb, Wiggler, Thwomp, Podoboo, Chain Chomp, Bowser, Bill Blaster, Grinder, Skewer, Fire Bar, Roto Disc, Ball N Chain). Their constants come from the 2019 decomp per the batch headers, but a per-number pass has not been done. Spike Top 3049 is a Revival addition (no original).

## 4. Gizmos and lifts not built or only partly built

Item | levels | Original | Revival today | Gap | evidence
--- | --- | --- | --- | --- | ---
6003 Lift, types 0-9 | 268 | Types 0-9 read from Bridge decomp, vf110 switch [C]. Property keys BridgeType, Length, IsShortSize, MoveDistance, MoveDuration, AnchorHeight, plus L"Design" [C] (Bridge.c strings) | All six keys read (LevelViewerPlatforms.cpp lift loader); types 0-9 implemented per Lift.h `setSpeed` [C] | Key `Design` is read by the original Bridge but not by Revival [unknown meaning]. Editor declares MoveDuration as Int (Editor.cpp:1116) but the original value is 6.0 s float [I]. Enemies and items riding a lift are not carried [I] (Lift.h header) | game/objects/Lift.h (header + setSpeed); recovery/export/Mario2019/decomp/Bridge.c; game/editor/Editor.cpp:76-79, 1113-1117
6003 Lift, types 10-14 | (in 268) | Not in the decomp we have [C per Lift.h]. Editor names them "Fall (after once)", "D->U (after once)", "R->L (after once)", "U->D (after once)", "L->R (after once)" (Editor.cpp:76-79) [C names; behaviour [unknown]] | Stand still [guess] (Lift.h default branch of setSpeed) | Five of 15 types missing. Behaviour is one-shot per the editor name, but not confirmed. Per-type counts not extracted [unknown] | game/objects/Lift.h (types 10-14 comment); Editor.cpp:76-79
6010 Sky Lift | 16 | SkyBridge.c property keys: Length and Design only [C]. Moves right 1 px/tick, carries riders [C] (Lift.h says confirmed) | Length*16 wide, 8 tall, vx 1.0, no wrap, carries riders (`Lift::step`, SkyLift branch) | Wrap / stop / Design key not checked against the decomp [unknown] | recovery/export/Mario2019/decomp/SkyBridge.c; game/objects/Lift.h
6024 Cannon | 32 | Keys Chance, Direction, FireType, Ignited, Interval [C] (object_index.md:1379 strings) | Loader reads Direction and Interval only (LevelViewerBatch3.cpp:257). Cannon.h has no [guess] labels, so its numbers are unlabelled [unknown] | Chance, FireType, Ignited not read (FireType is read only in Batch2 code) [C] | docs/object_index.md:1379; game/states/LevelViewerBatch3.cpp:257; game/objects/Cannon.h
6030 Conveyor Belt | 20 | Keys Design, Direction, Length, Speed [C] | Reads Length, Direction, Speed (LevelViewerBatch3.cpp:254). ConveyorBelt.h has no [guess] labels [unknown] | Design key ignored [C]; speed scale [unknown] | docs/object_index.md:1396; LevelViewerBatch3.cpp:254
6033 Burner | 8 | Burner class, keys Action, Bullet, Direction [C] (object_index.md Burner section) | Reads Direction only (LevelViewerBatch3.cpp:260). Period fixed 180 ticks, min 60 [guess] (GizmosBatch4.h:43-44) | Action and Bullet keys ignored [C]; timing guessed | docs/object_index.md (6033 section); game/objects/GizmosBatch4.h:39-44
6035 Object Generator | 29 | Keys Chance, GeneratePosition, GenerateType, Interval, MaxCount, Range [C] (object_index.md:1659) | Loader reads GenerateType, GeneratePosition, Interval, MaxCount, Chance (LevelViewerBatch3.cpp:218-230) | Range key not read [C]; behaviour checks not done [unknown] | docs/object_index.md:1659; LevelViewerBatch3.cpp:218
6044 Animated Pixel Art | 11 | PixelArtAnimation (Mario78 loader @00462c10) [C]; keys PixelArtID, IsFront, Opacity, Scale, FlipH, FlipV, Behavior, Delay, AnimationBase [C] | Real class; frame loop one frame per Delay (default 8) [guess]; Behavior 2 or 4 has no known meaning, always loops [unknown] | Frame loop and Behavior are guesses | game/objects/GizmosBatch4.h:204-209
6053 Camera Boundary | 18 | No decomp class (only MapObjectCameraStop, classes.tsv); no factory id in 2019 factory_map.json [C] | Implemented as a rectangle test with [guess] camera lock (GizmosBatch4.h:265-270) | Not an original object [C]. GizmosBatch4.h:210 says "in no level file", but objects.js counts 18 levels. Conflict [unknown] | game/objects/GizmosBatch4.h:210-211, 265-270; docs/object_index.md:1726
6063 Pixel Art Wall | 2 | Demo 2.1 class PixelArtWall, factory case 0x17af [C]; methods not exported | Built, all [guess] (GizmosBatch4.h:210-211) | Not an original object; AUDIT still lists it missing | game/objects/GizmosBatch4.h:210-211; docs/AUDIT.md:29-30
6059 Magnet | 7 | Demo 2.1 class `Magnet`, factory case 0x17ab; stage setup FUN_00591a00 [C] (corrected b6-magnet: the class was there) | Ported: objects touching it at stage start hang in place (HeldByMagnet), magnet invisible in play, Mario never pulled | Matches 2.1 for enemies and crates; items not held (no level) | GizmosBatch4.h magnetHolds, LevelViewerBatch3.cpp holdByMagnets
6065 Crate | 2 | No decomp class, no factory id [C] | Built, falls with gravity, cap 4 px/tick [guess] (GizmosBatch4.h:290) | Not an original object; AUDIT still lists it missing | GizmosBatch4.h:290
6062 On/Off Button | 2 | Class NOT FOUND in 2019/78 classes or factory maps; inline handler in demo factory FUN_004cdfc0 [I] (object_index.md:1700s, "6062" section) | Press on landing only, [guess] (GizmosBatch4.h:233); LevelViewerOnOff.cpp | Original behaviour [unknown] beyond the inline handler | docs/object_index.md ("### 6062 On/Off Button"); GizmosBatch4.h:233
6061 Music Block Tuner | 0 | MusicBlockTuner, id 0x17AD [C] (NoteBlock.h:23); instrument list is 128 GM names [C]; `Instrument` key name [O] | Built in LevelViewerNotes.cpp; tuner is hidden in play; "Instrument" key is our choice [guess] (GizmosBatch4.h:203) | GizmosBatch4.h:203 says placeholder; NoteBlock.h says real. Property name unconfirmed | game/objects/NoteBlock.h:20-30; game/states/LevelViewerNotes.cpp:19
6047 Red POW / 6048 Yellow POW | 2 / 0 | PowBlock class with Blue, Red, Yellow colours [C] (PowBlock.h:13-18); Yellow is continuous/special [C] | Enum has all three; Yellow path at PowBlock.h:66-76 | 2019 factory_map.json has no 6047/6048 keys [C]; in-play Yellow effect not verified [unknown] | game/objects/PowBlock.h:13-18, 66-76
6054 Banzai Bill Blaster / 3069 Banzai Bill | 0 / 0 | Not in 2019 or 78 classes [C] | Built with interval key default 5 s [guess] (GizmosBatch4.h:137-142) | Revival-only, no original evidence; "Interval" key name unconfirmed (GizmosBatch4.h:137) | game/objects/GizmosBatch4.h:137-142
Solid and block tiles: donut 64, flip 152, ice 120, spike 66, death 136, safe 138, P 80/81, on/off 176/178/183 | 0 each (objects.js) | Classes DonutBlock, FlipBlock, FrozenIce, PowBlock exist in 2019/78 [C]. Death, safe, spike tile behaviour: no class by name [C] | Solid only (TileCollision.cpp); DonutLiftState and FlipBlockState declared but unused (docs/AUDIT.md:30). Spike hurts on contact (LevelViewerBlockTiles.cpp:81-82) | Donut, flip, ice, P, on/off blocks not behaving; death / safe untested. objects.js shows 0 for all, possibly because the generator does not count tile ids [unknown] | docs/AUDIT.md:30, 67; site/data/objects.js
1022 Message Block | 12 | MapObjectMessageBlock and GameStateMessageBlock [C] (GizmosBatch4.h:11-13) | MessageBlock built (GizmosBatch4.h:14-20) | Popup look and text wrap not compared [unknown] | game/objects/GizmosBatch4.h:11-20

Part 4 summary: the AUDIT "missing" list (Magnet, Crate, Animated Pixel Art, Pixel Art Wall, Music Block Tuner, On/Off Button, Camera Boundary, Banzai Bill Blaster, Banzai Bill) is stale. All nine have code, but four of them (Magnet, Crate, Pixel Art Wall, Camera Boundary) and Banzai have no original class, so there is no original to match. The real original gaps, ranked by levels: Lift types 10-14 (part of 268 levels), Cannon's Chance/FireType/Ignited keys (32), Object Generator's Range key (29), Conveyor's Design key (20), Burner's Action/Bullet keys (8), Animated Pixel Art Behavior (11), and the Lift riders (enemies and items not carried, 268).


## 5. Other original features

Sources: three decomps under `recovery/export` (Mario2019 = v5.22, Mario78 = v7.8, MarioDemo21 = Demo 2.1), the docs listed in the brief, and Revival code under `game/`, `engine/`, `app/` (grep, read-only, nothing built or edited).

Level counts (script `C:/tmp/parity_stage_count2.py` and `C:/tmp/p3.py`, reading shipped levels through `recovery/tools/sfmb_map.py`) [C]:
- v5.22: 240 of 290 files load. The other 50 (Download/ and DevelopmentShowcase/ folders) are not decoded, so counts are a floor.
- v7.8: 239 of 247 load.
- Demo 2.1: 94 of 94 load.
- "Levels" below = levels in which the key or object type appears. Object counts are per level, not per placement.

Labels: [C] confirmed in code, data or string table; [I] inferred; [unknown] not verified.

### Table, most-met first

| Feature | Original (evidence) | Revival today | Usage/likelihood |
|---|---|---|---|
| Level background override (`BackgroundTheme` key) | Read in 2019 `Stage.c` and 7.8 `Stage.c` [C]. Revival `game/states/LevelViewer.cpp:1574` only reads `BackgroundColor`; `BackgroundTheme` has 0 references in `game/` and `engine/` [C]. What the key changes in play: [unknown]. docs/game_styles.md:53 says style decorations still come from the SMB sets [I] | Not read. Backdrop comes only from the theme (`game/render/Backdrop.cpp`) | H by count: 85 v5.22 levels, 80 v7.8 levels, 1 demo level [C]. Effect size [unknown], so verify in one level before ranking higher |
| Wall slide / wall jump | `WallSlide` animation name in 2019 and Demo (`_global.c` lines 133551, 252379 / 268385, 454245); `WallJump` string in 2019 (`_global.c:133554`) and Demo (`_global.c:253003`) [C]. Whether it is a jump rule or only a name: [unknown] | Built: `game/states/LevelViewer.cpp:154-157` wall jump gated by style and a `WallJump` ThemeSettings key. The comment says "not in any original build" [I, conflicts with the string evidence above] | M/[unknown]: depends on how many styles set the key. Revival has it, so the gap is the claim, not the feature |
| Sky stages (`SkyStageName`, enter-sky and sky intro states) | `GameStateEnterSky`, `GameStateSkyIntro` in 2019 and 7.8 decomps [C]. `SkyStageName` read by all three builds [C] | Not built: `SkyStageName` has 0 references. `SkyExit` (1015) is only a fall-return marker (`game/states/LevelViewerFinal.cpp:28`) [C] | L: 5 v5.22, 5 v7.8, 6 demo levels set a non-empty name [C]. Sky exits are placed in 4 levels per set [C] |
| Level `EntranceType` (non-default values) | `EntranceType` key read in 2019, 7.8 and Demo [C]. Values seen: 0 = default in most levels | Not read (0 references) [C]. Pipe / door entry is handled another way [I] | L: non-zero in about 8-9 levels per set (v5.22: 9, v7.8: 8, demo: 8) [C] |
| Lighthouse environment (Environment 2) | Enum name only in the editor (`docs/data/editor_enums.txt:55`); "Lighthouse" has no string in any decomp, so no beam code [C] (`docs/object_index.md:2329`) | Not built. Environment 1 (dark cave) and 6 are done (`game/states/LevelViewerBatch3.cpp:1455`) | L: used in 3 levels (v5.22 2, demo 1) [C] |
| Other environments (ThunderStorm, ThunderStorm far, Silhouette, Dark cave less) | Enum names only; no decomp strings [C] | Not built (only dark cave 1 and 6 have a drawing path, 6 with alpha guessed) | None: 0 shipped levels use 3, 4, 5 [C]. Dark cave less (6): 0 levels [C] |
| Lighting style flags (`LightingCycle`, `GradationLightInDarkStage`, `LightOverlay`, `LightEngineQuality`) | Strings in 2019 and 7.8 `RenderManager`, `ThemeSetting`, `GameConfig` decomps (`LightingCycle` and `IsSoftRain` in `ThemeSetting.c`) [C]. Their effect: [unknown] | Not built: no `Gradation` or `LightingCycle` references in `game/` or `engine/` [C] | L/[unknown]: no count taken (theme flags, not level keys) |
| Rain soft mode (`IsSoftRain`) | Flag in 2019 and 7.8 `Rain.c` / `ThemeSetting.c` [C] | Rain (6039) is drawn (`LevelViewerBatch3.cpp:1443`, 48 streaks, fixed); the soft flag is not read [C] | L: Rain in 3 (v5.22), 3 (v7.8), 2 (demo) levels [C] |
| Auto-scroll modes 14 and 15 | Revival's own note says the original gives no speed for 14/15 [I, from docs/ROADMAP.md]; not checked in `Stage.c` | Modes 1-13 done, 14/15 get speed 0 (`game/states/StageCamera.h:71-73`) [C] | None: 0 levels use 14 or 15 in any set [C] |
| Credits screen and post-game credits | `GameStateCredits` in 2019 and 7.8 [C]; 7.8 credits list is longer (sprites, music, beta testers) [C, docs/v78_findings.md:248]. Trigger after a finish: [unknown] | "See credits" window in the title menu, built from demo strings (`game/states/MenuScreens.h:390`) [C]. Not the original state | M if the original shows credits after the last stage [unknown]; L otherwise |
| Shop, inventory and inbox (7.3) | `ShopItemData`, `InventoryData`, `InboxData`, RPCs `getShopItemList`, `buyShopItem`; strings "[Shop]", "Shop. To buy something for your account", "[Inventory]" [C] (7.8 only). Online-only per `docs/server_protocol.md` | Not built (roadmap section 5 "optional") [C] | L: needs the online server, so offline players never meet it [I] |
| Stage-list hide filters (7.8) | Strings "Hide unrated stages", "Hide already rated stages (by you / by anyone)", "Hide already cleared stages" [C] | Sort only (Uploaded time, Likes, Clear rate, Download count, Developer's rating; `game/levels/StageService.cpp:17`). No hide filters [C] | L: online browsing only |
| Extended avatars and user statistics (7.4) | `UserAvatarSpriteData`, `UserAvatarCustomTextureData`, `UserStatistics`, `UserInfo`, `UserComment` (7.8 only) [C] | Local profile and 16x16 avatar painter built; extended avatars and flags not (roadmap R6) [C] | L |
| Replay (`ReplayController`) | Class in 2019, 7.8 and Demo; string "Controller already have ReplayController! deleting it" [C]. Online replay use [I] | Revival has `game/levels/ClearReplay.*` (creator clear check) and local ghost runs (Revival additions, `docs/roadmap_features.md`) [C] | L: no original replay is reachable offline [I] |
| Editor: recovery screen | 7.8 strings "Backup map", "Backup record", "Backup comment", "Backup failed", "Restore failed" [C] | Silent auto-save to `.AutoSave` every 60 s (`game/editor/Editor.cpp:39`, 2198); no recovery screen [C] (roadmap "auto-save recovery screen" open) | L: creators only |
| Editor: copy between levels and save-slot copy | 7.8 string "Copy from Slot" (save slots) and "Copy clipboard failed" [C]. Copy between levels in the original: [unknown] | Cut / copy / paste with a private clipboard (docs/editor.md:41); lock and hide for six groups (docs/editor.md:25-26) [C]; cross-level copy not built [C from roadmap] | L: creators only |
| Snow (6046) | Class `Snow` plus effect 5063 in 2019 / demo / 7.8 (`docs/v78_findings.md:42`); 0 shipped levels [C] | Code exists (`game/objects/Snow.h`) but no palette entry (no 6046 in `game/editor/PaletteData.cpp`) [C] | L/None: 0 levels in any set; a player cannot place it in Revival either |
| Sky intro and cut-bridge cutscenes | `GameStateSkyIntro`, `GameStateCutBridge`, `GameStateRescuePrincess`, `GameStateFlagDown` in 2019 and 7.8 [C] | Boss bridge + axe, castle / goal post / princess endings done (`game/states/LevelViewerBatch2.cpp`, `LevelViewer.cpp:2273`) [C]. Sky intro not built | L for sky intro; the others are covered |
| Level keys read by no Revival code: `InitialShape`, `InitialX/InitialY`, `RestartBGMMethod` | `InitialShape` is read as `Shape` (`FUN_0051fff0(L"Shape")`) and `GameStateShapeChange` exists [C]. Demo: `InitialShape` is -1 in all 53 levels (no override) [C]; 7.8: -1 in 42 levels [C]. `InitialX/InitialY` in 7.8 only (2 levels) [C]. `RestartBGMMethod` (Demo, 2 levels, value 2) [C] | Not read (0 references). Revival's `Shape` string is the save-record power-up, not this key (`game/levels/Adventure.cpp:168`) [C] | L: no shipped level sets a real shape; InitialX/Y in 2 levels; RestartBGMMethod in 2 demo levels |
| Localisation / language selection | No language strings; the "locale" hits are CRT code (`_LocaleUpdate`, `__crt_locale`) [C] | None [C] | None found |
| Accessibility options | Only MFC "CAccessibilityData" / `XAccessible` (MFC framework) in Demo [C] | None (roadmap "Accessibility" open) [C] | None found |
| Achievements and trophies | No class, string or function in any of the three decomps [C] | None [C] | None: absent from every build |
| Cheat codes | None: `docs/hidden_content.md` section 3 [C]. The F1 "cheat sheet" in Revival is the editor key list (`game/editor/Editor.cpp:1708`), not a cheat | None | None found |
| Mini game | `GameStateMiniGame` is a shell in Demo only; nothing creates its object; `MiniGame1.png` exists [C] (`docs/hidden_content.md` section 2). No class in 2019 or 7.8 [C] | Not built; roadmap R4 closes it as "nothing to build" [C] | None: no reachable build content |
| Overworld map | Art only: `WorldMapMario`, `WorldMapTileOverworld` sprites, no code in any build [C] (`docs/hidden_content.md` section 5) | Revival addition: node/path world map and SMW / SMB1 / SMB3 presets, Classic Adventure map [C, docs/roadmap_features.md] | None in originals (art only). The original map cannot be "missing" as played content |

### Covered (checked, not listed as missing)

- Level keys `Gravity`, `MaxHP`, `LiquidLayer`, `Environment` (1 and 6), `AutoScroll` 1-13 (runtime; `AutoScrollX/YSpeed` missing from editor UI), `AbilityFlag` 0x1000 (HP mode only): read by Revival [C]. *(Correction: `HideHUD`, `InitialLifeCount`, and `PlayableCharacters` are editable in the editor or documented, but not yet wired in `LevelViewer` — see Section 6.)*
- Sub-stages: 69 v5.22, 66 v7.8, 32 demo levels have a multi-sub-stage list [C]. Sub-stage travel is in play (roadmap section 2) [C].
- Wind (6038, 2 / 2 / 1 levels) and rain (6039): drawn and used in play [C].
- NPC (6032): 40 / 40 / 20 levels; Revival `game/states/LevelViewerBatch3.cpp` [C].
- Stage pack, challenge mode, slopes, swimming, doors, warps: covered per docs/ROADMAP.md [C].
- Enemy Generator (6012, 18 / 18 / 8 levels): not in the palette in either original build [C], and Revival loads it from levels [C].

### Notes

- The biggest unread level key by count is `BackgroundTheme` (about 80-85 levels per set). Its effect is not verified, so check one level before treating it as a gap.
- The wall-jump comment in Revival conflicts with the `WallJump` string evidence. Treat the claim as [I] until the decomp functions are read.
- Online-only items (shop, inventory, inbox, extended avatars, hide-filters) depend on a server; the server is not in the original builds we have running, so a player meets none of them offline [I].

## Stale docs found while checking (not edited)

- docs/AUDIT.md:34 says "mount() is never called in play": false now, updateYoshi calls it (LevelViewerBatch3.cpp:355).
- docs/AUDIT.md:29-30 lists Magnet, Crate, Pixel Art Wall, Camera Boundary, Banzai, Music Tuner and On/Off as missing: code has them.
- docs/object_index.md:1895 (8002 Cloud) and 1379 (Cannon) say "todo": AUDIT says done.
- docs/object_index.md:2041-2042 says riding numbers for Yoshi, Shoe and Clown Car were not extracted: still true for Yoshi and Clown Car; GoombaShoe.c exists.
- objects.js shows 0 levels for tile-based blocks; unverified whether tile ids are counted.
- Per-subtype Lift counts (BridgeType 0-14) were NOT extracted; a shipped-level scan is needed (recovery/tools/level_keys.py may do it) [unknown].

## 6. Devlog archive enhancements & gaps (added 2026-11-26)

Cataloged from neoarc's Discord devlog archive (`Documents\Mario Multiverse Archive\FEATURES.md`, F1–F43) and verified against the current codebase. These include both original features not yet wired and newer closed-beta / post-Demo 2.1 enhancements.

### High-priority quick wins (already halfway in Revival)

| Feature | Devlog spec | Revival today | Gap |
|---|---|---|---|
| `HideHUD` & `InitialLifeCount` (F12, F13) | Stage settings: hide HUD; starting lives (`-1` = infinite, ignored in Challenge mode) | Editable in `Editor.cpp:1162-1163` (0..99, no `-1`), never read by `LevelViewer` (`lives_` hardcoded to 3) | Wire both into `LevelViewer` and allow `-1` infinite |
| Safe Block `138` (F1) | Enemy-only instant-kill death block; player safe; no coin drops; distinct animation & enemy death effect | Solid tile only (`LevelViewerBlockTiles.cpp:3`) | Add enemy-only kill check, coin suppression, animation/death effect |
| Pixel Art `6040` `Brightness` glow (F11) | `Brightness` = glow radius in pixels in Dark Cave environments (`Behavior 0 = Fade if near`) | `6040` exists (`PixelArt.h`), ignores `Brightness` in `drawDarkness` (`LevelViewerBatch3.cpp:1466`) | Pass `6040` brightness radius into dark-cave light mask |
| `RestartBGMMethod` & Continue BGM on hard levels (F14, F15) | Stage setting `0 Default / 1 Force restart / 2 Force continue`; config option to keep BGM playing on Hell/Hell+ or Precision/Shell/Technical/Speedrun tags | Documented in `docs/editor.md:99` only; not in `GameConfig.h` or `LevelViewer` | Add stage setting + config toggle |
| Magic Orb `2050` & 3UP Moon `2051` polish (F24, F25) | MagicOrb: `Item.sprite` 76–79 (`I_MagicOrb`) + `BGM\HitGoalOrb.ogg`; 3UP: `Item.sprite` 80 (`I_3UP`), `Effect.sprite` 151, 1UP SFX 3× | `2050` uses frame `0x36` + `"Goal"` SE; `2051` reuses 1UP sprite + 1× SFX, no Effect 151 | Match sprite indices, effect 151, and audio |
| FlagPole `6001` `PlayerCanJumpOver` (F35) | Boolean property on FlagPole; `false` draws red X barrier above flagpole top | Only reads `X`/`Y` (`LevelViewer.cpp:883`) | Add `PlayerCanJumpOver` property and top barrier |
| `AutoScroll` `13 (Custom)` editor fields (F29) | `AutoScrollXSpeed` / `AutoScrollYSpeed` in editor stage settings | Runtime reads X/Y (`StageCamera.h:51-73`), missing from editor `settingsFields()` | Expose X/Y speed fields in editor |
| Pixel Art Wall `6063` tiling (F28) | Tiles `Width × Height` copies of the chosen `PixelArtID` | Done: tiles Width x Height (`LevelViewerBatch2.cpp`) | Tile `Width × Height` |
| Custom Enemy `WeaponPosition` & `9 Baseball` (F38) | Top/middle/bottom projectile spawn offset + Baseball weapon | `TransformCondition` 0–6 & `FlyStyle 7 Patrol` done (`CustomEnemy.h`); missing `WeaponPosition` & Baseball | Add `WeaponPosition` offset + Baseball weapon |
| NPC `AfterEvent`, `LookAt`, fonts & MIDI voice (F5–F7) | `ActionAfterEvent`, `ItemAfterEvent`, `LookAt`, `TextFont` (Small/Tiny/ThemeFont), `ProportionalPitch`, `WordWrap`, General MIDI `VoiceType` + `VoiceOctave` picker | Message/Trigger/bubble work; `ItemAfterEvent`/`ActionAfterEvent`/`LookAt` unread; fixed font & flat `"Text"` SE | Wire AfterEvent/LookAt; optional font & MIDI voice picker |

### Larger closed-beta / post-Demo 2.1 enhancements (missing or partial)

- **Select Ability Flags dialog (F36):** Visual checkbox picker + Presets dropdown for `AbilityFlag` (shell carry, spin jump, AutoRun, item reserve, wall jump, no-jump, ground pound, triple jump, no-run, 3-heart HP, crouch high jump). Currently only bit `0x1000` (HP) is checked.
- **Per-stage Playable Characters picker (F37):** Common characters (Mario, Luigi, Toad, Peach, NyleLuigi) + Costume characters (Bowser, Goomba, Block, Trampoline, Bowser Jr., Silver/Golden/Builder Mario) selectable per stage.
- **Manage Custom Blocks v0.1 & Import TileSet v0.1 (F39):** Built-in tile sprite overrides, TileSet sheet importer, and Custom Blocks `#1–#8` (`900–907`) with `BounceOnHit`, `CanHurtPlayer`, `CanKillEnemy`, `CanKillPlayer`, `CollideWith`, `Friction`, `PixelArtID`, `Strength`.
- **Live Text Editor (F40):** `{Name}`, `{UserName}`, `{Progressing}` aliases + double-click pixel-art symbol/emoji grid.
- **Angry Sun `3061` (F42):** Sprite indices `196–197` with `CanRespawn`, `CirclingCount`, `CirclingRadius`, `DelayAfterDive`, `DelayBeforeDive`, `DiveDepth`, `DiveDuration`, `DelayUntilFirstDive`, `StartFromLeft`, `StartMovement`.
- **Character-specific Checkpoint & Goal Flag emblems (F3):** Touching a Checkpoint Flag flips the black Bowser-emblem flag to the active character's flag (e.g. blue Toad emblem) and powers them up; grabbing the Goal Flagpole leaves the character's flag at the grab height.
- **Music Block Tuner dialog (F27):** Per-instrument octave table across all 128 GM instruments (currently single `Instrument` property on `6061`).
- **PixelArt Manager v0.8 upgrades (F30):** 256-token budget, Favorites (`#showcase-sprites` share), and Import from file (recent list, sprite-sheet cropper, 32-color palette limit).
- **Editor Layer Lock/Hide & ThemeSettings Manager (F19, F41):** Separate Lock/Hide for Semi Solids, Liquids, PixelArts; ThemeSettings property-grid editor + "Clone selected theme"; removed-GameTheme upload validation; `CustomEnemy Gallery` & `Music Block helper`.
- **Config v2.0 retro & accessibility options (F16, F32):** `Lower FrameRate`, `Rough movement`, `Limit Sprite count` (Always off / Follow theme / Always on), `LightEngine quality`, `Screen shake strength`, `Show realtime timer`, `Language code`, PixelArtX/bad-theme warnings.
- **Online Stage World & Theme Gallery polish (F17, F18, F20–F23):** Main menu top-bar icons, full Game Theme Gallery metadata/actions, locked-stage missing-theme popup ("You need '<theme>'"), mixed-theme stages, stage-filter difficulty/theme toggles & hide filters.
