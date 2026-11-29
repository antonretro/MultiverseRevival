# Demo 2.1 parity: is Revival the same as Demo 2.1?

Task B0 of `docs/RELEASE_1_0.md`. Anthony's rule: Demo 2.1 (SFMB DEMO2 r101, FileVersion 8.3.2.101) is the framework. The game must match it first; 7.8 / 5.22 content and newer things come after.

## How this sweep was done (read first)

- **Source of class names: the Demo 2.1 `Mario.exe` RTTI strings** (`C:\Users\Anthony\Downloads\SFMB-DEMO2.1\Mario.exe`, `.?AV...@@` symbols). Extracted with `grep -a`; the exe was never run. 752 `AV*` symbols in total; 445 are game classes, the rest are MFC / ATL / CRT / AFX / Gdiplus / std noise and were skipped.
- **Discrepancy 1:** the brief says `recovery/export/MarioDemo21/classes.tsv` holds 932 game classes. It holds 590 rows, and every one is MFC / ATL / CRT / std noise (the export looks like it came from `MarioMapEditor.exe` or the MFC runtime, not from `Mario.exe`). The game classes are only in the exe strings above.
- **Discrepancy 2:** `recovery/export/MarioDemo21/decomp/` has no `.c` file for any game class (no `Goomba.c`, `Player.c`, ...). So function-level evidence for Demo 2.1 game code is **not available** in this checkout. Every game-class row below rests on the RTTI name (Demo 2.1 exe) and on the Revival code, not on decompiled Demo 2.1 bodies. The 2019 decomp (`recovery/export/Mario2019/`) and `docs/object_index.md` / `docs/parity_beta5.md` were used for the numbers and gaps.
- **Revival evidence:** `file:line` is the first whole-word, case-insensitive hit for the class name (CamelCase split as `Bullet[ _]?Bill`) in `game/objects`, `game/states`, `game/player`, `game/physics`, `game/render`, `game/ui`, `game/editor/PaletteData.cpp`, `game/editor/Editor.cpp` and `engine/`. A hit is a **name match, not a proof**. Where the hit is only a name in a list or comment, the row says so.
- **Editor evidence:** `recovery/export/editor_ui/demo2.1/dialogs.txt` (33 real dialogs, plus MFC stock dialogs that are skipped) and `ribbon_outline.txt` (37 ribbon commands).

## Status rule

- **same**: Revival implements the class, and `docs/parity_beta5.md` / `docs/object_index.md` list no gap for it.
- **partial**: Revival has code for it, but the parity docs list a gap, guessed numbers, or the behavior is only a name match.
- **missing**: no Revival code found (no hit, or only a comment).

Evidence labels: **[C]** the name is in the Demo 2.1 exe RTTI and the Revival file is a class of that name. **[I]** inferred: name match only, an alias, or a list entry. Every row is [C] for "class exists in Demo 2.1" (from the exe).

Version suffixes (`BumperV1`, `GrinderV1`, `MapObjectWallV1`, `StageIntroVisualizerV3/V4`, `ObjectGeneratorV2`, `BoomerangBro` etc.) are old versions of a class in the same family; they take the status of their modern name and say so.

## Rows

### A. Game states (`GameState*`, 45 classes)

| Class | What it is | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| GameStateBase | base of every game state (state machine) | app/main.cpp (frame loop; no class of this name) | partial | [I] |
| GameStateCredits | credits roll | game/states/MenuScreens.h:66 (`Action::Credits`, "See credits") | partial | [I] |
| GameStateCutBridge | boss bridge cut-away | game/objects/BossBridge.h:66 | partial | [I] |
| GameStateDesignPlay | playtest from the editor | game/states/LevelViewer.cpp:1810 ("Start test") | partial | [I] |
| GameStateDie | death of the player | game/states/LevelViewer.cpp:847 | partial | [C] |
| GameStateEnterDoor | walk into a door | game/states/LevelViewerDoors.cpp:6 | partial | [C] |
| GameStateEnterPipe | go into a pipe | game/states/LevelViewer.cpp:1282 | partial | [C] |
| GameStateEnterSky | enter a sky (bonus) stage | none (only Sky Exit marker, game/objects/SkyExit.h:6) | missing | [I] |
| GameStateEnterStage | enter a stage from the map | game/states/LevelsHub.cpp:601 | partial | [I] |
| GameStateEnterWarp | warp zone entry | game/objects/WarpZone.h:44 | partial | [I] |
| GameStateErrorMessage | error box | game/ui/MessageBox.cpp (name match only) | partial | [I] |
| GameStateExitDoor | leave through a door | game/states/LevelViewerDoors.cpp:146 | partial | [C] |
| GameStateExitPipe | come out of a pipe | game/states/LevelViewer.cpp:1340 | partial | [C] |
| GameStateExitSky | leave a sky stage | none | missing | [I] |
| GameStateExitWarp | leave a warp zone | game/objects/WarpZone.h:51 | partial | [I] |
| GameStateFlagDown | flag pole comes down at goal | game/states/LevelViewer.cpp:2431 | partial | [C] |
| GameStateGameOver | game over banner | game/states/MenuScreens.cpp:1690 | partial | [C] |
| GameStateGoal | goal reached | game/states/LevelViewer.cpp:921 (GoalPoint) | partial | [I] |
| GameStateHitGoalBox | goal box hit | game/objects/GoalBox.h:9 | partial | [C] |
| GameStateHitGoalOrb | goal orb hit | none | missing | [I] |
| GameStateHitGoalPost | goal post hit | game/objects/GoalPost.h:8 | partial | [C] |
| GameStateLogo | logo intro | none (logo strings only, no state) | missing | [I] |
| GameStateLoseHP | lose a hit point | game/states/LevelViewer.cpp:2354 | partial | [C] |
| GameStateMessageBlock | message block text | game/objects/GizmosBatch4.h:13 | partial | [I] |
| GameStateMiniGame | mini game | none | missing | [I] |
| GameStateNpcTalk | NPC speech | game/objects/NonPlayerCharacter.h:10 | partial | [C] |
| GameStatePageScroll | page scroll (credits / text) | none | missing | [I] |
| GameStatePause | pause menu | game/states/MenuScreens.cpp:864 | partial | [C] |
| GameStatePlay | normal play | game/states/LevelViewer.cpp (the play state) | partial | [I] |
| GameStateRescuePrincess | princess rescue at end | game/objects/Princess.h:8 | partial | [C] |
| GameStateSelfSpeech | Mario talks to himself (speech bubble) | none | missing | [I] |
| GameStateShapeChange | shape change (power-up / transform) | none | missing | [I] |
| GameStateSingleStageClear | single stage clear screen | none | missing | [I] |
| GameStateSingleStageGameOver | single stage game over | game/states/MenuScreens.cpp:1690 | partial | [I] |
| GameStateSkyIntro | sky stage intro | none (sky stages not built, docs/parity_beta5.md section 5) | missing | [I] |
| GameStateSpeech | speech point | game/objects/SpeechPoint.h:8 | partial | [C] |
| GameStateStageIntro | stage intro card | game/states/LevelViewerDoors.cpp:57, game/states/MenuScreens.h:412 | partial | [C] |
| GameStateSystemAlert | system alert box | none | missing | [I] |
| GameStateTest | test state | none (test mode is the editor Start test) | missing | [I] |
| GameStateTimeUp | time up banner | game/states/MenuScreens.cpp:1690 | partial | [C] |
| GameStateTitle | title screen | game/states/MenuScreens.cpp:501 | partial | [C] |
| GameStateUIDesign | UI design tool state (dev tool) | none | missing | [I] |
| GameStateWorldStageDemo | world stage demo (map) | game/states/LevelsHub.h:30 | partial | [I] |

### B. Player, characters and input

| Class | What it is | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| Mario | the playable plumber | game/player/Player.cpp:132 | partial | [C] (Luigi/Toad/Peach numbers not all recovered, docs/parity_beta5.md section 1) |
| MarioBase | shared base of the character classes | game/player/Player.h:118 | partial | [C] |
| Luigi | Luigi character (slide and jump differ) | game/states/GameConfig.h:42, LevelViewer.cpp:1488 (Mario physics used) | partial | [C] docs/parity_beta5.md: 3 big gaps |
| LuigiCharacterDefine | Luigi character definition | none (only in the 2019 decomp list) | missing | [I] |
| Peach | Peach character | game/states/GameConfig.h:42, LevelViewer.cpp:1488 (Mario physics) | partial | [C] |
| PeachCharacterDefine | Peach character definition | none | missing | [I] |
| Toad | Toad character (walk / run / jump / hitbox differ) | game/states/GameConfig.h:42, LevelViewer.cpp:1481 (Mario physics) | partial | [C] docs/parity_beta5.md section 1 |
| ToadCharacterDefine | Toad character definition | none | missing | [I] |
| Player | the player object (movement, damage, power-up state) | game/player/Player.cpp:336 (Collider name use), game/player/Player.h:3 | partial | [I] |
| PlayableCharacterDefine | playable character table | none (costumes: game/player/Costume.h:35) | partial | [I] |
| CostumeCharacter | costume of a character | game/player/Costume.h:35 | same | [C] |
| NyleLuigi | Nyle Luigi (alt character) | game/player/Character.h:10 (name only) | partial | [I] |
| PhysicalProperties | per-character physics numbers | game/player/Player.h:21, game/states/LevelViewer.cpp:1480 | partial | [C] |
| Physics | physics rules | game/player/Player.cpp:132, game/physics/Physics.h | partial | [C] |
| Collider | collision box of the player | game/player/Player.cpp:336 | partial | [I] |
| ControllableObject | object the player can control (vehicle base) | game/objects/Bumper.h:8, game/objects/SkyExit.h:8 (name only) | partial | [I] |
| ControllableObjectSprite | sprite of a controllable object | none | missing | [I] |
| ControllerBase | input controller base | engine/platform/GamePad.h (name only) | partial | [I] |
| InputConfig | input key config | none (GameConfig keys only) | partial | [I] |
| InputManager | input manager | engine/platform (GamePad / keyboard handling) | partial | [I] |
| JoypadConfig | joypad button config | engine/platform/GamePad.h:18 | partial | [C] |
| PlayTime | play time counter | none (time in save data only) | missing | [I] |
| UserProfile | save profile | none | missing | [I] |
| WeaponOwner | holds a throwable weapon (hammer / fireball) | game/objects/Bowser.h:7 (name only) | partial | [I] |
| RaccoonTail | raccoon tail attack | game/player/PowerUp.h:10 | partial | [I] |
| HealthPoint | hit points (in Revival: HealthPoint.h) | game/player/HealthPoint.h | same | [C] |

### C. Enemies

| Class | What it is | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| EnemyObjectBase | base of all enemies | game/objects/Enemy.h:23 | partial | [C] |
| EnemyFactory | makes enemies from a type id | game/objects/BallNChain.h:7 (name only; factory is game/states/LevelViewerObjects.cpp) | partial | [I] |
| EnemyGenerator | keeps spawning enemies (Generator object) | game/objects/EnemyGenerator.h:6 | partial | [C] |
| MetaEnemy | enemy wrapper for PixelArt/custom | none (CustomEnemy.h:13 PixelArtMetaEnemy) | partial | [I] |
| BallNChain | ball and chain | game/objects/BallNChain.cpp:1 | partial | [C] |
| Blooper | squid enemy | game/objects/Blooper.cpp:1 | partial | [C] |
| Bobomb | bob-omb (v7.8 class name) | game/objects/Bobomb.h:8 | partial | [C] |
| Boo | Boo ghost | game/objects/CustomEnemy.cpp:15 (name list only) | missing | [I] |
| BoomBoom | Boom Boom boss | game/objects/Bosses.h:123 | partial | [C] docs/parity_beta5.md: 8 levels |
| Boomerang | boomerang thrown by Boomerang Bro | game/objects/Boomerang.cpp:1 | partial | [C] |
| BoomerangBro | boomerang bro | game/objects/BoomerangBrothers.h:9 | partial | [C] |
| BulletBill | bullet bill | game/objects/BillBlaster.h:6 | partial | [C] |
| BulletFactory | bullet maker for blasters | game/objects/BillBlaster.h:6 (name only) | partial | [I] |
| BulletObjectBase | base of bullet objects | none | missing | [I] |
| BowserFire | Bowser's fire breath | game/objects/Bowser.cpp:9 | partial | [C] |
| BowserFireShooter | fire shooter for Bowser | none (as separate class) | missing | [I] |
| BowserJunior | Bowser Jr. | game/objects/Bosses.h:27 | partial | [C] docs/parity_beta5.md: 11 levels |
| Bowser | Bowser boss | game/objects/Bowser.cpp (Bowser.h:7), game/objects/Bosses.h:18 | partial | [C] |
| BuzzyBeetle | buzzy beetle | game/objects/Enemy.h:13 (Kind::Buzzy) | partial | [C] |
| BanzaiBill | banzai bill | game/objects/GizmosBatch4.h:74 | partial | [I] docs/parity_beta5.md: Banzai has no original class |
| BanzaiBillBlaster | banzai bill blaster | game/objects/GizmosBatch4.h:74 | partial | [I] |
| CannonBall | cannonball | game/objects/Cannon.h:9 | partial | [C] docs/parity_beta5.md: Cannon ignores keys |
| CharginChuck | chargin' chuck | game/objects/ExtendedEnemies.h:740 | partial | [I] |
| CheepCheep | cheep cheep fish | game/objects/CheepCheep.cpp:1 | partial | [C] |
| CheepCheepFly | flying cheep cheep | none (RedCheepCheep fly only: game/objects/CheepCheep.h:8) | partial | [I] |
| ChainChomp | chain chomp | game/objects/ChainChomp.cpp:1 | partial | [C] |
| ChainChompStake | chain chomp stake | game/objects/ChainChomp.h:11 | partial | [C] |
| Eerie | eerie ghost | game/objects/CustomEnemy.h:104 | partial | [I] docs/parity_beta5.md: no original numbers |
| Galoomba | galoomba | game/objects/Enemy.cpp:60 | partial | [I] |
| Goomba | goomba | game/objects/Enemy.h:26 (Kind::Goomba), game/objects/CustomEnemy.cpp:424 | partial | [C] |
| GoombaShoe | goomba shoe (rides) | game/objects/Vehicles.h:179 | partial | [C] docs/parity_beta5.md: riding rules not extracted |
| Goombrat | goombrat | game/objects/CustomEnemy.h:34 | partial | [I] docs/parity_beta5.md: 8 levels |
| Goombud | goombud | game/objects/ExtendedEnemies.h:886 | partial | [I] |
| Grinder | grinder saw | game/objects/Grinder.cpp:1 | partial | [C] |
| GrinderV1 | grinder (v1) | game/objects/GrinderV1.h:13 | partial | [C] (V1 of Grinder) |
| HammerBro | hammer bro | game/objects/CustomEnemy.cpp:432 | partial | [C] |
| HammerBroBase | hammer bro base | none | missing | [I] |
| HeavyBoomerangBro | heavy boomerang bro | game/objects/HeavyBrothers.h:6 | partial | [C] |
| HeavyFireBro | heavy fire bro | game/objects/HeavyBrothers.h:6 | partial | [C] |
| HeavyIceBro | heavy ice bro | game/objects/HeavyBrothers.h:6 | partial | [C] |
| FireBro | fire bro | game/objects/FireBrothers.h:9 | partial | [C] |
| IceBro | ice bro | game/objects/FrozenIce.h:12, game/objects/IceBrothers.h | partial | [C] |
| SledgeBro | sledge bro | game/objects/HeavyBrothers.h:16 | partial | [C] |
| Koopa | koopa (green/red) | game/objects/CustomEnemy.cpp:429, game/objects/Enemy.h:26 (GreenKoopa/RedKoopa) | partial | [C] |
| RedKoopa | red koopa | game/objects/DryBone.cpp:53 (name), Enemy.h:26 (Kind::RedKoopa) | partial | [C] |
| RedCheepCheep | red cheep cheep | game/objects/CheepCheep.h:8 | partial | [C] |
| RedCheepCheepFly | flying red cheep cheep | game/objects/CheepCheep.h:8 | partial | [C] |
| Lakitu | lakitu | game/objects/Lakitu.cpp:1 | partial | [C] |
| Cloud | cloud for Lakitu | game/objects/Lakitu.h:14 | partial | [I] |
| FollowingCloud | following cloud | none | missing | [I] |
| MagiKoopa | magikoopa | game/objects/ExtendedEnemies.h:340 | partial | [I] docs/parity_beta5.md: 7 levels |
| MagicBlast | magikoopa's magic blast | game/objects/ExtendedEnemies.h:346 | partial | [I] |
| MagicOrb | magic orb | game/objects/GizmosBatch4.h:171 | partial | [I] |
| MontyMole | monty mole | game/objects/CustomEnemy.h:69 | partial | [I] docs/parity_beta5.md: 7 levels |
| Mushroom | mushroom item (name list) | game/objects/GoalBox.h:11 | partial | [I] |
| PiranhaPlant | piranha plant | game/objects/Enemy.h:14 (Kind::Piranha) | partial | [C] |
| JumpingPiranhaPlant | jumping piranha plant | game/objects/ExtendedEnemies.h:915 | partial | [I] |
| Podoboo | podoboo lava ball | game/objects/Podoboo.cpp:1 | partial | [C] |
| Pokey | pokey | game/objects/ExtendedEnemies.h:838 | partial | [C] |
| PokeyBody | pokey body segment | none (pokey body only in ExtendedEnemies.h) | partial | [I] |
| Rex | rex | game/objects/ExtendedEnemies.h:684 | partial | [I] docs/parity_beta5.md: unrecoverable with the current decomp |
| RockyWrench | rocky wrench | game/objects/ExtendedEnemies.h:142 | partial | [I] |
| Wrench | wrench (name) | game/objects/ExtendedEnemies.h:142 | partial | [I] |
| RotoDisc | roto disc | game/objects/RotoDisc.cpp:1 | partial | [C] |
| RugbyBall | rugby ball | game/objects/ExtendedEnemies.h:738 | partial | [I] docs/parity_beta5.md: unrecoverable |
| Spiny | spiny | game/objects/Enemy.h:26 (Kind::Spiny) | partial | [C] |
| SpinySpike | spiny spike | none | missing | [I] |
| SpikeTop | spike top | game/objects/SpikeTop.h, Enemy.h:7 | partial | [C] |
| Stretch | stretch enemy | game/objects/ExtendedEnemies.h:546 | partial | [I] |
| ThrowingHammer | thrown hammer | game/objects/HammerBro.h:9 | partial | [C] |
| Thwomp | thwomp | game/objects/Thwomp.cpp:1 | partial | [C] |
| Trampolin | trampoline | game/objects/Spring.h:7 | partial | [I] |
| Wiggler | wiggler | game/objects/Bosses.h:9 | partial | [C] |
| Boulder | boulder | game/objects/ExtendedEnemies.h:813 | partial | [I] |
| FishBone | fish bone | game/objects/ExtendedEnemies.h:467 | partial | [I] |
| FireBar | fire bar | game/objects/FireBar.cpp:1 | partial | [C] |
| FireBall | fireball (enemy fire) | game/objects/Fireball.cpp (CustomEnemy.cpp:460 name) | partial | [C] |
| IceBall | ice ball | game/objects/CustomEnemy.cpp:461 | partial | [I] |
| Skewer | skewer | game/objects/Skewer.h:7 | partial | [C] |
| SkewerBody | skewer body | none | missing | [I] |
| SkyBridge | sky bridge | game/objects/Lift.h:9 | partial | [I] |
| Yoshi | yoshi | game/objects/CustomEnemy.h:110, game/objects/ExtendedEnemies.h:563 | partial | [C] docs/parity_beta5.md section 2: mount / tongue numbers are guesses |
| YoshiBlue | blue yoshi | none (colour name only) | partial | [I] |
| YoshiRed | red yoshi | none | partial | [I] |
| YoshiYellow | yellow yoshi | none | partial | [I] |
| YoshiEgg | yoshi egg | game/objects/YoshiEgg.h:5 | partial | [C] docs/parity_beta5.md: egg does not hatch Yoshi |
| YoshiFire | yoshi fire | game/objects/Vehicles.h:11 | partial | [I] |
| YoshiTongue | yoshi tongue | game/objects/Vehicles.h:15 | partial | [C] |
| Bumper | bumper (ball bumper) | game/objects/Bumper.cpp:1 | partial | [C] |
| BumperV1 | bumper (v1) | game/objects/Bumper.h:6 | partial | [C] (V1 of Bumper) |
<!-- ROWS:B0-PART2 -->
