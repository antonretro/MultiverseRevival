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

### A. Game states (`GameState*`, 43 classes in the exe)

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
| UserProfile | save profile | game/profile/Profile.h | built | [I] |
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
| Boo | Boo ghost | game/objects/ExtendedEnemies.h BooEnemy | partial | [C] chase / friction / hide numbers + CirclingBuddies ring (B3 batch 1); touch box 8 px and the dead path are still guesses |
| BoomBoom | Boom Boom boss | game/objects/Bosses.h:123 | partial | [C] docs/parity_beta5.md: 8 levels |
| Boomerang | boomerang thrown by Boomerang Bro | game/objects/Boomerang.cpp:1 | partial | [C] |
| BoomerangBro | boomerang bro | game/objects/BoomerangBrothers.h:9 | partial | [C] |
| BulletBill | bullet bill | game/objects/BillBlaster.h:6 | partial | [C] |
| BulletFactory | bullet maker for blasters | game/objects/BillBlaster.h:6 (name only) | partial | [I] |
| BulletObjectBase | base of bullet objects | none | missing | [I] |
| BowserFire | Bowser's fire breath | game/objects/Bowser.cpp:9 | partial | [C] |
| BowserFireShooter | fire shooter for Bowser | game/states/LevelViewerBatch3.cpp (6004), game/objects/EnemyGenerator.h | built | [I] |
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
| Eerie | eerie ghost | game/objects/ExtendedEnemies.h EerieEnemy | partial | [C] Demo 2.1 FUN_004ae480/4ae560 speeds 1.0 / 1.17 (1.5 / 1.755 Winged), amplitude 45, Direction + MoveType read (B3 batch 1); wave period and touch box inferred |
| Galoomba | galoomba | game/objects/Enemy.cpp:60 | partial | [I] |
| Goomba | goomba | game/objects/Enemy.h:26 (Kind::Goomba), game/objects/CustomEnemy.cpp:424 | partial | [C] |
| GoombaShoe | goomba shoe (rides) | game/objects/Vehicles.h:179 | partial | [C] docs/parity_beta5.md: riding rules not extracted |
| Goombrat | goombrat | game/objects/CustomEnemy.h:34 | partial | [I] docs/parity_beta5.md: 8 levels |
| Goombud | goombud | game/objects/ExtendedEnemies.h:886 | partial | [I] |
| Grinder | grinder saw | game/objects/Grinder.cpp:1 | partial | [C] |
| GrinderV1 | grinder (v1) | game/objects/GrinderV1.h:13 | partial | [C] (V1 of Grinder) |
| HammerBro | hammer bro | game/objects/CustomEnemy.cpp:432 | partial | [C] |
| HammerBroBase | hammer bro base | game/objects/HammerBro.h (base of Fire / Boomerang / Sledge / Ice Bros) | built | [I] |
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
| FollowingCloud | following cloud | game/objects/FollowingCloud.h | partial | [C] v5.22 follow / bob / frame / grow rules built and tested (B3 batch 1); not spawned in play (Player vf22 co-op companion), sheet for frames 50-53 unchecked |
| MagiKoopa | magikoopa | game/objects/ExtendedEnemies.h:340 | partial | [I] docs/parity_beta5.md: 7 levels |
| MagicBlast | magikoopa's magic blast | game/objects/ExtendedEnemies.h:346 | partial | [I] |
| MagicOrb | magic orb | game/objects/GizmosBatch4.h:171 | built | [C] frames 76-79 and HitGoalOrb; SE "Goal" [guess] |
| MontyMole | monty mole | game/objects/CustomEnemy.h:69 | partial | [I] docs/parity_beta5.md: 7 levels |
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
| SpinySpike | spiny spike | game/objects/SpinySpike.h, Enemy.cpp (Spiny burst), game/states/LevelViewerBatch1.cpp | same | [C] Demo 2.1 + v5.22: burst every 160 ticks, 1.5 cardinal / 1 diagonal, frame 14 rotated (B3 batch 1); the knocked-away state 0x3a is not rebuilt |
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
| Yoshi | yoshi | game/objects/CustomEnemy.h:110, game/objects/ExtendedEnemies.h:563 | partial | [C] docs/parity_beta5.md section 2: mount / tongue numbers are guesses |
| YoshiBlue | blue yoshi | none (colour name only) | partial | [I] |
| YoshiRed | red yoshi | none | partial | [I] |
| YoshiYellow | yellow yoshi | none | partial | [I] |
| YoshiEgg | yoshi egg | game/objects/YoshiEgg.h:5 | partial | [C] docs/parity_beta5.md: egg does not hatch Yoshi |
| YoshiFire | yoshi fire | game/objects/Vehicles.h:11 | partial | [I] |
| YoshiTongue | yoshi tongue | game/objects/Vehicles.h:15 | partial | [C] |
| Bumper | bumper (ball bumper) | game/objects/Bumper.cpp:1 | partial | [C] |
| BumperV1 | bumper (v1) | game/objects/Bumper.h:6 | partial | [C] (V1 of Bumper) |
### D. Items, power-ups and suits

| Class | What it is | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| ItemObjectBase | base of item objects | game/objects/Item.h:11 | partial | [C] |
| ItemFactory | makes items from a type id | game/objects/Item.h (factory in game/states/LevelViewerPowerUps.cpp) | partial | [I] |
| FlowerItemBase | base of flower power-ups | game/objects/Item.h:26 | partial | [I] |
| SuitItemBase | base of suit power-ups | game/player/PowerUp.h:10 | partial | [I] |
| StaticCoin | coin that does not move | game/objects/Item.h:8 | same | [C] coins are the basic pickup |
| ThrownCoin | coin thrown by a block / enemy | game/states/LevelViewer.cpp (spawnItem case 2023 = Coin) | built | [I] |
| BigCoin | big coin (count 10 type) | game/objects/Item.cpp:39 | partial | [C] |
| Clock | clock pickup (time) | game/objects/Item.cpp:41 | partial | [C] |
| DoorKey | key for doors | game/objects/Item.cpp:37, Item.h:15 | partial | [C] |
| DoorKeyCoin | coin key for the door | game/objects/Item.h:17, game/states/LevelViewerDoors.cpp:14 | partial | [C] |
| FireFlower | fire flower | game/objects/Item.cpp:30 | partial | [C] |
| IceFlower | ice flower | game/states/StyleRules.cpp:45, game/player/PowerUp.h:11 | partial | [I] |
| BubbleFlower | bubble flower | game/states/StyleRules.cpp:48, game/player/PowerUp.h:15 | partial | [I] |
| CloudFlower | cloud flower | game/states/StyleRules.cpp:46, game/player/PowerUp.h:11 | partial | [I] |
| BoomerangFlower | boomerang flower | game/objects/Item.cpp:34 | partial | [C] |
| Heart | heart pickup (1 HP) | game/objects/Item.cpp:32 | partial | [C] |
| HeartContainer | heart container (max HP) | game/objects/Item.cpp:33 | partial | [C] |
| Mushroom | mushroom (grow) | game/objects/Item.cpp (Mushroom type id) | partial | [I] |
| Mushroom1UP | 1-UP mushroom | game/objects/Item.h:8 | partial | [C] |
| Moon3UP | moon 3-UP | game/objects/Item.cpp, game/states/LevelViewer.cpp (2051 = 3 lives); sprite 80 / effect 151 polish open (parity_beta5) | partial | [I] |
| GiantMushroom | giant mushroom | game/player/PowerUp.h:14 | partial | [I] |
| PoisonMushroom | poison mushroom | game/objects/Item.cpp:35, Item.h:27 | partial | [C] |
| RottenMushroom | rotten mushroom | game/objects/Item.cpp:36 | partial | [C] |
| WeirdMushroom | weird mushroom | game/objects/StageTiles.h:21, game/states/LevelViewerBatch3.cpp:6 | partial | [I] |
| MysteryMushroom | mystery mushroom | game/states/LevelViewer.cpp:551 | partial | [C] |
| SuperStar | super star | game/objects/Item.h:9, GoalBox.h:11 | partial | [C] |
| SuperLeaf | super leaf (raccoon) | game/states/StyleRules.cpp:38, StyleRules.h:22 | partial | [I] |
| PropellerMushroom | propeller mushroom | game/player/PowerUp.h:13 | partial | [I] |
| TurtleShell | turtle shell (ride) | game/player/PowerUp.h:13 | partial | [I] |
| TanookiSuit | tanooki suit | game/states/StyleRules.cpp:43, PaletteData.cpp:63 | partial | [I] |
| HammerSuit | hammer suit | game/states/StyleRules.cpp:42, LevelViewerPowerUps.cpp:181 | partial | [I] |
| FrogSuit | frog suit | game/states/StyleRules.cpp:41, PaletteData.cpp:63 | partial | [I] |
| PenguinSuit | penguin suit | game/states/StyleRules.cpp:44, PaletteData.cpp:63 | partial | [I] |
| FloatingPowBlock | floating POW block | game/objects/PowBlock.h (6047 / 6048) | built | [I] |
| HelmetObjectBase | base of helmets | game/objects/Vehicles.h (helmets) | partial | [I] |
| HelmetBuzzyBeetle | buzzy beetle helmet | game/objects/Vehicles.h (helmets) | partial | [I] |
| HelmetSpiny | spiny helmet | game/objects/Vehicles.h (helmets) | partial | [I] |
| HelmetPumpkin | pumpkin helmet | game/objects/Vehicles.h:290 | partial | [I] |
| HelmetSanta | santa helmet | none | missing | [I] |
| HelmetSprite | helmet sprite | none (sprite only) | missing | [I] |

### E. Blocks, platforms, pipes, doors, vehicles, PixelArt and map objects

| Class | What it is | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| BgmArea | background music area | game/objects/BgmArea.cpp:1 | partial | [C] |
| BillBlaster | bill blaster | game/objects/BillBlaster.cpp:1 | partial | [C] |
| MapObjectBillBlaster | bill blaster map object | game/objects/BillBlaster.h:7 | partial | [C] |
| Bridge | bridge / lift (Demo name for the moving platform) | game/objects/Lift.h:9 | partial | [C] docs/parity_beta5.md: lift types 10-14 stand still |
| SkyBridge | sky bridge | game/objects/Lift.h:36 | partial | [I] |
| BossBridge | boss bridge | game/objects/BossBridge.cpp:1 | partial | [C] |
| BossBridgeAxe | boss bridge axe | game/objects/BossBridge.h:69 | partial | [C] |
| BoundaryWarp | boundary warp | game/objects/WarpZone.h:54 | partial | [I] |
| Burner | burner (fire) | game/objects/GizmosBatch4.h:39 | partial | [C] docs/parity_beta5.md: ignores Action, Bullet |
| BurnerFlame | flame from burner | none | missing | [I] |
| Camera | camera object | game/states/StageCamera.h | partial | [I] |
| CameraBoundary | camera boundary | game/objects/GizmosBatch4.h:202 | partial | [I] |
| Cannon | cannon | game/objects/Cannon.h:20 | partial | [C] docs/parity_beta5.md: ignores Chance, FireType, Ignited |
| CheckPointFlag | checkpoint flag | game/objects/CheckPointFlag.h:6 | partial | [C] |
| ConveyorBelt | conveyor belt | game/objects/ConveyorBelt.h:7 | partial | [C] docs/parity_beta5.md: ignores Design |
| Crate | crate | game/objects/GizmosBatch4.h:202 | partial | [I] |
| DonutBlock | donut block | game/objects/StageTiles.h:11 | partial | [C] |
| Door | door | game/objects/Door.cpp:1 | partial | [C] |
| PSwitch | P-switch (door) | game/objects/Door.h:20 | partial | [C] |
| EventObjectBase | base of event objects | none | missing | [I] |
| EventObjectFactory | event object factory | game/objects/Cannon.h:62 (name only) | partial | [I] |
| EventManager | event manager | none | missing | [I] |
| FlagPole | flag pole | game/states/LevelViewer.cpp:921 | partial | [C] |
| FlipBlock | flip block | game/objects/StageTiles.h:12 | partial | [C] |
| FrozenIce | frozen ice | game/objects/Enemy.h:49 | partial | [C] |
| GoalBox | goal box | game/objects/GoalBox.h:7 | partial | [C] |
| GoalPoint | goal point | game/states/LevelViewer.cpp:922 | partial | [C] |
| GoalPost | goal post | game/objects/GoalPost.h:5 | partial | [C] |
| GrowingVine | growing vine | game/objects/GrowingVine.h:6 | partial | [I] |
| Vine | vine | game/objects/GrowingVine.h:6 | partial | [C] |
| VineLadder | vine ladder | game/objects/VineLadder.h:6 | partial | [C] |
| LightBlock | light block | game/objects/LightBlock.h:7 | partial | [C] |
| LoopCorrectWay | loop correct-way gate | game/objects/LoopFlag.h, LevelViewerBatch3.cpp | built | [I] |
| LoopGate | loop gate | game/objects/LoopHandler.h, LevelViewerBatch3.cpp | built | [I] |
| LoopResetter | loop resetter | game/objects/LoopResetter.h:5 | partial | [C] |
| Magnet | magnet | game/objects/GizmosBatch4.h:202 | partial | [I] |
| MapObjectBase | base map object | game/objects/Platforms.h:26 | partial | [C] |
| MapObjectCheckPoint | checkpoint map object | game/states/LevelViewer.cpp:942 | partial | [C] |
| MapObjectCameraStop | camera stop | game/states/LevelViewer.cpp:2030 | partial | [C] |
| MapObjectEnemyStop | enemy stop | game/objects/EnemyStop.h:7 | partial | [C] |
| MapObjectFactory | map object factory | game/objects/MapObjectTiles.h:11 | partial | [I] |
| MapObjectFactoryBase | base of factory | none | missing | [I] |
| MapObjectIsland | island (Mushroom world) | game/objects/Platforms.h:168 | partial | [I] |
| MapObjectLava | lava | game/objects/MapObjectTiles.h, game/states/LevelViewerBatch2.cpp (1025) | built | [I] |
| MapObjectMessageBlock | message block | game/states/LevelViewer.cpp:943, GizmosBatch4.h:12 | partial | [C] |
| MapObjectMushroomIsland | mushroom island | game/objects/Platforms.h:124 | partial | [I] |
| MapObjectPipe | pipe | game/states/LevelViewer.cpp:945 | partial | [C] |
| MapObjectPipeBody | pipe body | game/states/LevelViewer.cpp:1007 | partial | [C] |
| MapObjectPipeExit | pipe exit | game/states/LevelViewer.cpp:941 | partial | [C] |
| MapObjectPipeHorz | horizontal pipe | game/states/LevelViewer.cpp:1010 | partial | [C] |
| MapObjectPoisonWater | poison water | game/objects/MapObjectTiles.h (1024) | built | [I] |
| MapObjectRiver | river | game/objects/MapObjectTiles.h:56 | partial | [I] |
| MapObjectRiverBridge | river bridge | game/objects/Platforms.h:78 | partial | [I] |
| MapObjectSemiSolid | semi-solid platform | game/objects/Platforms.h:20 | partial | [C] docs/object_index.md: done |
| MapObjectSkyExit | sky exit marker | game/objects/SkyExit.h:6 | partial | [C] |
| MapObjectSolid | solid platform | game/objects/Platforms.h:100 | partial | [C] |
| MapObjectStartPoint | start point | none (start point is LevelViewer.cpp:1810) | partial | [I] |
| MapObjectWall | wall | game/objects/MapObjectTiles.h:11 | partial | [I] |
| MapObjectWallV1 | wall (v1) | game/objects/MapObjectTiles.h:10 | partial | [I] (V1 of MapObjectWall) |
| MapObjectWater | water | game/objects/MapObjectTiles.h:18 | partial | [C] |
| MapObjectWaterBase | base of water | game/objects/MapObjectTiles.h:19 | partial | [I] |
| MusicBlockTuner | music block tuner | game/objects/GizmosBatch4.h:203, NoteBlock.h:8 | partial | [I] |
| NoteBlock | note block | game/objects/NoteBlock.h:8 | partial | [C] |
| ObjectGenerator | object generator | game/states/LevelViewerBatch3.cpp:2, PaletteData.cpp:178 | built | [C] Range 1 rides the camera; items 2002-2005 spawn; off-switch tiles 0xb2/0xb6 and item 2018 not built |
| ObjectGeneratorV2 | object generator (v2) | none | missing | [I] (V2 of ObjectGenerator) |
| OneWayWall | one-way wall | game/objects/Lift.h:5 | partial | [C] |
| OnOffButton | on/off button | game/states/LevelViewerOnOff.cpp:4 | partial | [C] |
| PowBlock | POW block | game/objects/PowBlock.h:8 | partial | [C] |
| RedPowBlock | red POW block | game/editor/PaletteData.cpp:73 | partial | [I] |
| YellowPowBlock | yellow POW block | game/editor/PaletteData.cpp:73 | partial | [I] |
| PixelArt | pixel art (picture object) | game/objects/PixelArt.h | partial | [C] |
| PixelArtAnimation | pixel art animation | game/objects/GizmosBatch4.h:205 | partial | [I] |
| PixelArtMetaEnemy | pixel art enemy | game/objects/CustomEnemy.h:13 | partial | [I] |
| PixelArtWall | pixel art wall | game/objects/GizmosBatch4.h:202 | partial | [I] |
| PixelArtAttachable | pixel art attachable part | none | missing | [I] |
| PixelArtNPC | pixel art NPC | game/objects/NonPlayerCharacter.h, LevelViewerBatch3.cpp (6052) | built | [I] |
| PlatformLikeObjectBase | base of platform-like objects | game/objects/Platforms.h | partial | [I] |
| PipeInfo | pipe data record | none | missing | [I] |
| PipeExitInfo | pipe exit data record | none | missing | [I] |
| Rain | rain (weather) | game/objects/GizmosBatch4.h:194 | partial | [I] |
| Wind | wind | game/objects/GizmosBatch4.h:194 | partial | [I] |
| Snow | snow | game/objects/Snow.cpp:1 | partial | [C] |
| Spring | spring | game/objects/NoteBlock.h:26, Spring.cpp | partial | [C] |
| SignArrow | sign arrow | game/objects/CheckPointFlag.h:60 | partial | [I] |
| StartPointSignArrow | start point arrow | game/objects/CheckPointFlag.h:60 | partial | [I] |
| SpeechPoint | speech point | game/objects/SpeechPoint.cpp:1 | partial | [C] |
| Stage | stage record | game/states/LevelsHub.cpp:601 | partial | [I] |
| StagePack | stage pack | game/states/LevelViewer.h:91, MenuScreens.cpp:146 | partial | [I] |
| StagePackRecord | stage pack record | game/levels/Adventure.h | built | [I] |
| SingleStageRecord | single stage record | none | missing | [I] |
| StageWorldConfig | world config | none | missing | [I] |
| StageIntroVisualizerBase | stage intro visualizer base | game/states/MenuScreens.h:412 | partial | [I] |
| StageIntroVisualizerV3 | stage intro (v3) | none | missing | [I] (V3 of the intro card) |
| StageIntroVisualizerV4 | stage intro (v4) | none | missing | [I] (V4 of the intro card) |
| ThemeSetting | theme settings | game/states/StyleRules.h:13, engine/assets/Theme.h | partial | [C] |
| ThemeSettingForTestMode | theme settings for test | none | missing | [I] |
| Theme | theme | engine/assets/Theme.h | partial | [I] |
| ThemeManager | theme manager | game/editor/EditorTheme.cpp (theme editing only) | partial | [I] |
| BgObject | background object | engine/assets/Theme.h:51 | partial | [I] |
| BgLayer | background layer | game/render/Backdrop.cpp:78 | partial | [C] |
| BgLiquidBase | liquid base | game/states/LevelViewer.cpp:317 | partial | [I] |
| BgLava | lava background | none | missing | [I] |
| BgPoison | poison background | none | missing | [I] |
| BgUnderWater | underwater background | none | missing | [I] |
| BgWater | water background | none | missing | [I] |
| BgColorDefine | background colour definition | none (colours in Theme JSON) | partial | [I] |
| BgLayerDefine | background layer definition | game/render/Backdrop.cpp:78 | partial | [I] |
| BgObjectDefine | background object definition | game/render/Backdrop.cpp:101 | partial | [I] |
| BgObjectSetDefine | background object set definition | game/render/Backdrop.cpp:101 | partial | [I] |
| VehicleObjectBase | base of vehicles | game/objects/Vehicles.h | partial | [I] |
| VehicleFactory | vehicle factory | game/objects/Vehicles.h | partial | [I] |
| ClownCar | clown car | game/objects/Vehicles.h:231 | partial | [C] |

### F. Effects (visual debris, sparkles, scene transitions)

| Class | What it is | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| EffectObjectBase | base of effect objects | none (effects are plain draws in LevelViewer.cpp) | missing | [I] |
| EffectFactory | makes effects | none | missing | [I] |
| EffectDebrisBase | base of debris effects | none | missing | [I] |
| EffectAbilityFlagCard | ability flag card popup | none (ability cards: game/states/LevelViewerPowerUps.cpp, name only) | missing | [I] |
| EffectAirBubble | air bubble | game/states/LevelViewer.cpp (bubble draw) | partial | [I] |
| EffectAirSpinSplash | air spin splash | none | missing | [I] |
| EffectBrickDebris | brick debris | none | missing | [I] |
| EffectChainDebris | chain debris | none | missing | [I] |
| EffectCoin | coin pop effect | game/states/LevelViewer.cpp:539 | partial | [C] |
| EffectCrateDebris | crate debris | none | missing | [I] |
| EffectDeathPosition | death position marker | none | missing | [I] |
| EffectDryBoneDebris | dry bone debris | game/objects/DryBone.h:19 | partial | [C] |
| EffectDryBowserBones | dry bowser bones | none | missing | [I] |
| EffectDust | dust puff | none | missing | [I] |
| EffectEggDebris | egg debris | none | missing | [I] |
| EffectFireBoom | fire boom | none | missing | [I] |
| EffectFireDust | fire dust | none | missing | [I] |
| EffectFireSplash | fire splash | none | missing | [I] |
| EffectHit | hit sparkle | none | missing | [I] |
| EffectHurryUp | hurry up effect (time low) | none | missing | [I] |
| EffectIceDebris | ice debris | none | missing | [I] |
| EffectLeaf | leaf (raccoon) | none | missing | [I] |
| EffectMagicBubble | magic bubble | none | missing | [I] |
| EffectMagicTeleport | magic teleport | none | missing | [I] |
| EffectMegaTransformRing | mega transform ring | none | missing | [I] |
| EffectMegaTransformStar | mega transform star | none | missing | [I] |
| EffectParalyze | paralyze stars | none | missing | [I] |
| EffectPipeDebris | pipe debris | none | missing | [I] |
| EffectPoisonSkull | poison skull | game/states/LevelViewerObjects.cpp:365 | partial | [C] |
| EffectPop | pop effect | none | missing | [I] |
| EffectRainDrop | rain drop | game/objects/GizmosBatch4.h:194 (rain) | partial | [I] |
| EffectScore | score popup (100, 200 ...) | game/states/LevelViewer.cpp (score text) | partial | [I] |
| EffectSnow | snow flake | game/objects/Snow.h:8 | partial | [C] |
| EffectSpin | spin effect | none | missing | [I] |
| EffectSplash | water splash | none | missing | [I] |
| EffectStarDust | star dust | game/objects/StarDust.h | built (Safe Block kill only) | [C] frames, life, fade; drift [guess] |
| EffectTwinkle | twinkle sparkle | none | missing | [I] |
| EffectWingDebris | wing debris | none | missing | [I] |
| EffectSceneCircle | circle scene transition | game/ui/SceneTransition.h:8 | partial | [C] |
| EffectSceneCurtain | curtain scene transition | none | missing | [I] |
| EffectSceneFade | fade scene transition | game/ui/SceneTransition.h:8 | partial | [C] |

### G. Engine, managers, config and infrastructure

| Class | What it is | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| BGMInfo | BGM info record | game/objects/BgmArea.h (name only) | partial | [I] |
| BassManager | BASS audio manager | engine/audio/Audio.h | partial | [I] (Revival audio is engine/audio) |
| FModManager | FMOD audio manager | engine/audio/Audio.h:15 | partial | [I] |
| SoundManager | sound manager | engine/audio/Audio.h | partial | [I] |
| SoundEffectObjectBase | base of sound effect objects | none | missing | [I] |
| SoundEffectSpookyBoos | spooky boo sound effect | none | missing | [I] |
| DirectInputManager | DirectInput (Windows input) | none (SDL2 input: engine/platform/GamePad.h) | missing | [I] superseded by SDL2 |
| DirectXManager | DirectX (Windows renderer) | none (SDL2 renderer: engine/platform/Window.cpp) | missing | [I] superseded by SDL2 |
| DirectXHDManager | DirectX HD manager | none | missing | [I] superseded by SDL2 |
| OpenGLManager | OpenGL renderer | none | missing | [I] superseded by SDL2 |
| DiscordManager | Discord integration | none | missing | [I] |
| NaCurl | network client (curl) | engine/net/Http.cpp | partial | [I] |
| NaDiscordBuddy | Discord buddy | none | missing | [I] |
| NaCustomTexture | custom texture | engine/render/TextureCache.cpp | partial | [I] |
| NaEncryptedString | encrypted string | engine/assets/Codec.cpp | partial | [I] |
| NaException | exception wrapper | none (C++ exceptions) | missing | [I] |
| NaFrameSkipper | frame skipper | engine/core/GameLoop.cpp | partial | [I] |
| NaInputCommand | input command record | none | missing | [I] |
| NaLogger | logger | none | missing | [I] |
| NaProgramProtector | anti-tamper | none (not needed) | missing | [I] |
| NaPropertyObjectBase | property object base (JSON) | engine/assets/Level.cpp | partial | [I] |
| NaString | string wrapper | std::string | same | [I] |
| NaStringNoCase | case-insensitive string | std::string + case-insensitive compare | partial | [I] |
| Logger | logger | none | missing | [I] |
| CacheManager | cache manager | engine/render/TextureCache.cpp | partial | [I] |
| ResourceHolder | resource holder | engine/render/TextureCache.cpp | partial | [I] |
| SpriteManager | sprite manager | engine/assets/Sprite.cpp | partial | [I] |
| SpriteFrame | sprite frame | engine/assets/Sprite.cpp | partial | [C] |
| SpriteAnimation | sprite animation | game/states/LevelViewer.cpp:2160 | partial | [I] |
| SpriteRenderInfo | sprite render info | none | missing | [I] |
| Sprite | sprite | engine/assets/Sprite.cpp | partial | [C] |
| SpriteEditorConfig | sprite editor config | none (PixelArt editor: game/editor/PixelArtEditor.cpp) | partial | [I] |
| SpriteEditorMainViewConfig | sprite editor main view config | none | missing | [I] |
| SpriteEditorPreviewConfig | sprite editor preview config | none | missing | [I] |
| GameConfig | game settings | game/states/GameConfig.cpp | same | [C] |
| MapEditorConfig | map editor config | game/editor/Editor.cpp | partial | [I] |
| WindowPlacementConfig | window placement config | engine/platform/Window.cpp | partial | [I] |
| SubConfigBase | base of config sections | game/states/GameConfig.h | partial | [I] |
| GameObjectBase | base of game objects | game/objects/Enemy.h:23 | partial | [C] |
| GameObjectFactoryBase | base factory | none | missing | [I] |
| GameObjectSharedIF | shared interface | none | missing | [I] |
| RenderManager | render manager | game/ui/Hud.cpp:31, game/render/LightMask.h:10 | partial | [I] |
| ReplayController | replay controller | game/levels/ClearReplay.cpp | partial | [I] |
| DemoStageMetaInfo | demo stage meta | none | missing | [I] |
| Game | the game object (top-level) | app/main.cpp (state machine) | partial | [I] |
| CustomEnemy | custom enemy (PixelArt / template) | game/objects/CustomEnemy.cpp:1 | partial | [C] |
| Bubble | bubble | game/states/LevelViewerObjects.cpp:674 | partial | [I] |
| BaseBall | baseball (mini game object) | none | missing | [I] |
| BowserFireShooter | fire shooter for Bowser | game/states/LevelViewerBatch3.cpp (6004), game/objects/EnemyGenerator.h | built | [I] |
| BulletObjectBase | base of bullet objects | none | missing | [I] |
| BurnerFlame | flame from burner | none | missing | [I] |
| CheepCheepFly | flying cheep cheep (v1 name) | game/objects/CheepCheep.h:8 | partial | [I] |
| ClawShot | claw shot | none | missing | [I] |
| CloudItem | cloud item | none | missing | [I] |
| CraftedCloud | crafted cloud | none | missing | [I] |
| HammerBroBase | hammer bro base | game/objects/HammerBro.h (base of Fire / Boomerang / Sledge / Ice Bros) | built | [I] |
| NpcSprite | NPC sprite | none | missing | [I] |
| ShoeSmoke | shoe smoke (Goomba Shoe) | none | missing | [I] |
| Vortex | vortex | none | missing | [I] |

### H. UI classes (`UI*`, the Demo 2.1 menu and HUD widgets)

| Class | What it is | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| UIBase | base of UI widgets | engine/ui/UiKit.h:55 | partial | [I] |
| UIManager | UI manager (screen stack) | game/states/MenuScreens.h:28 (screens own their widgets) | partial | [I] |
| UIButton | button | game/states/MenuScreens.cpp:68 | same | [C] |
| UIImageButton | image button | engine/ui/UiKit.h (button kinds) | partial | [I] |
| UICustomGameButton | custom game button | none | missing | [I] |
| UISingleStageButton | single stage button (stage select) | game/states/LevelsHub.cpp:601 (stage tile) | partial | [I] |
| UIDemoWorldStageButton | world stage button | game/states/LevelsHub.h:30 | partial | [I] |
| UICheckBox | check box | none | missing | [I] |
| UIEdit | text edit field | none (name entry in MenuScreens) | partial | [I] |
| UISpin | spin (number picker) | none | missing | [I] |
| UIList | list | game/states/MenuScreens.h:170 | partial | [C] |
| UIVirtualList | virtual list | game/states/MenuScreens.h:170 | partial | [I] |
| UIContainer | container | game/states/MenuScreens.cpp:349 | partial | [C] |
| UIScrollForm | scroll form | engine/ui/UiKit.h:31 | partial | [I] |
| UIPanel | panel | engine/ui/UiKit.h:55 | same | [C] |
| UIRectangle | rectangle | engine/ui/UiKit.h:55 | same | [C] |
| UIPopup | popup | game/states/MenuScreens.cpp:818 | partial | [C] |
| UITooltip | tooltip | none | missing | [I] |
| UIText | text | engine/ui/BitmapFont.h:24, UiKit.h:56 | partial | [C] |
| UIAreaText | area text (wrapped) | engine/ui/BitmapFont.h (wrap) | partial | [I] |
| UIString | string widget | engine/ui (std::string) | partial | [I] |
| UIAbilityFlagImage | ability flag picture | none | missing | [I] |
| UIDefine | UI constants | engine/ui/UiKit.h | partial | [I] |

### I. Editor dialogs (`dialogs.txt`, 33 Demo 2.1 dialogs; MFC stock dialogs skipped, see the summary)

| Dialog | What it is | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| 100 About this program | about box with hotkeys | none (no About in the Revival editor) | missing | [C] |
| 325 Select Costume | costume picker for the mystery mushroom | game/editor/Editor.h:257 (EditorCostumes.cpp) | same | [C] |
| 327 Pick a stage to move through this pipe | pipe destination chooser (Main, Sub1..4) | game/editor/Editor.cpp:73 (kPipeTypes) | partial | [I] |
| 331 Select ability flags | ability flags picker | game/states/LevelViewerObjects.cpp:70 (AbilityFlag field only, no picker) | partial | [C] |
| 338 Welcome! | welcome (first run) | game/states/AdventureScreens.cpp:384 | partial | [I] |
| 340 Question | question box | game/ui/MessageBox.cpp (name match only) | partial | [I] |
| 342 Creator's comment | creator comment for a level | game/states/LevelsHub.cpp:1548 (shown in hub) | partial | [I] |
| 350 Manage ThemeSettings | theme settings list | game/editor/EditorTheme.cpp | partial | [I] |
| 352 Select characters to join this stage | multi-select character picker | none | missing | [I] |
| 360 Dialog | generic dialog | game/ui/MessageBox.cpp | partial | [I] |
| 363 Select a theme for this stage | theme picker | game/editor/EditorTheme.cpp | partial | [I] |
| 365 Config for MapEditor v0.2 | editor config | game/states/GameConfig.cpp | partial | [I] |
| 367 Manage PixelArt v0.8 | pixel art manager | game/editor/PixelArtEditor.cpp | partial | [I] |
| 369 Create new PixelArt | new pixel art | game/editor/PixelArtEditor.cpp | partial | [I] |
| 373 PixelArt Favorites | pixel art favourites | none | missing | [I] |
| 375 Import PixelArt from file | pixel art import | none (only `Imported` picture ids, game/objects/CustomEnemy.h:77) | missing | [I] |
| 378 Select Tags | tag picker | game/editor/MusicPicker.cpp:143 | partial | [I] |
| 386 Select a theme for this stage (2) | theme picker (second copy) | game/editor/EditorTheme.cpp | partial | [I] |
| 388 Theme Definition Editor | theme definition editor | game/editor/EditorTheme.cpp | partial | [I] |
| 398 Choose Frames for PixelArt Animation | frame picker for pixel art animation | game/editor/PixelArtEditor.cpp | partial | [I] |
| 400 Edit Text | edit a text object | game/editor/Editor.cpp:1256 (F2 live text) | partial | [I] |
| 402 Objects - double click to jump | object list jump | none | missing | [I] |
| 404 Select BGM | BGM picker | game/editor/MusicPicker.cpp, EditorMusic.cpp | same | [C] |
| 406 Supported type management | supported power-up / type list | game/states/LevelViewer.h:196 (StyleRules) | partial | [I] |
| 410 Live Text Editor | live text editor | game/editor/Editor.cpp:1256 | partial | [I] |
| 412 Character Definition | character definition | game/player/Character.h | partial | [I] |
| 415 Cloning GameTheme | clone a game theme | none | missing | [I] |
| 417 Manage CustomEnemy Template | custom enemy templates | game/editor/EnemyTemplateEditor.h | partial | [I] |
| 420 Music Block Helper | music block helper | game/states/LevelViewerNotes.cpp (name match) | partial | [I] |
| 423 Select Voice Type | voice / instrument picker | game/objects/NoteBlock.cpp:18 (instrument list) | partial | [I] |
| 426 Music Block Tuner | music block tuner | game/editor/PaletteData.cpp:24 | partial | [I] |
| 428 Custom Enemy Favorites | enemy favourites | none | missing | [I] |
| 432 Custom Enemy Gallery | enemy gallery | none | missing | [I] |

### J. Editor ribbon commands (`ribbon_outline.txt`, 37 commands)

| Command | What it does | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| File > New | new level | game/editor/Editor.cpp:612 | same | [C] |
| File > Open | open level | game/editor/Editor.cpp:613 | same | [C] |
| File > Save as | save under a new name | game/editor/Editor.cpp:369 | same | [C] |
| File > Save | save | game/editor/Editor.cpp:44 (Ctrl+S) | same | [C] |
| Edit > Undo | undo | game/editor/Editor.cpp:625 | same | [C] |
| Edit > Redo | redo | game/editor/Editor.cpp:626 | same | [C] |
| Edit > Manage PixelArt | pixel art manager | game/editor/Editor.cpp (manage) | partial | [I] |
| Edit > Manage CustomEnemy Template | enemy template manager | game/editor/EnemyTemplateEditor.h | partial | [I] |
| Edit > Manage GameThemes | theme manager | game/editor/EditorTheme.cpp | partial | [I] |
| Play test > Start test | play from the editor | game/editor/Editor.cpp:47 ("Start test") | same | [C] |
| Play test > Stop test | stop the test | game/editor/Editor.cpp:147 ("Resume") | partial | [I] |
| Play test > From StartPoint | test from the start point | game/editor/Editor.cpp:48 ("From start") | same | [C] |
| Play test > In game | save then play in game | game/editor/Editor.cpp:509 | same | [C] |
| Options > Show inputs | inputs on screen during test | game/editor/Editor.cpp:2521 | same | [C] |
| Options > Show trail | Mario's trail | game/editor/Editor.cpp:2465 | same | [C] |
| Options > Show boundary | level edges | game/editor/Editor.cpp:2445 | same | [C] |
| Options > Config | editor config | game/states/GameConfig.cpp | partial | [I] |
| Etc > About | about box | none | missing | [I] |
| Tools > Selection Tool | select tool | game/editor/Editor.cpp:55 (select) | same | [C] |
| Tools > Eraser | eraser tool | game/editor/Editor.cpp:55 (erase) | same | [C] |
| Lock > Lock Tiles | lock tiles | game/editor/Editor.cpp:648 (locktiles) | same | [C] |
| Lock > Lock Items | lock items | game/editor/Editor.cpp:649 (lockitems) | same | [C] |
| Lock > Lock Objects | lock objects | game/editor/Editor.cpp:650 (lockobj) | same | [C] |
| Lock > Lock Semi Solids | lock semi solids | none | missing | [I] |
| Lock > Lock Liquids | lock liquids | none | missing | [I] |
| Lock > Lock PixelArts | lock pixel arts | none | missing | [I] |
| Hide > Hide Tiles | hide tiles | game/editor/Editor.cpp:651 (hidetiles) | same | [C] |
| Hide > Hide Items | hide items | game/editor/Editor.cpp:652 (hideitems) | same | [C] |
| Hide > Hide Objects | hide objects | game/editor/Editor.cpp:653 (hideobj) | same | [C] |
| Hide > Hide Semi Solids | hide semi solids | none | missing | [I] |
| Hide > Hide Liquids | hide liquids | none | missing | [I] |
| Hide > Hide PixelArts | hide pixel arts | none | missing | [I] |
| Stage > Go to Main Stage | main stage | game/editor/Editor.cpp:58 ("Main") | same | [C] |
| Stage > Go to Sub1 | sub-stage 1 | game/states/LevelViewerStages.cpp:1 | same | [I] |
| Stage > Go to Sub2 | sub-stage 2 | game/states/LevelViewerStages.cpp:1 | same | [I] |
| Stage > Go to Sub3 | sub-stage 3 | game/states/LevelViewerStages.cpp:1 | same | [I] |
| Stage > Go to Sub4 | sub-stage 4 | game/states/LevelViewerStages.cpp:1 | same | [I] |

### K. Rows found on the final pass (were missing from B-E)

| Class | What it is | Revival file:line | Status | Evidence |
|---|---|---|---|---|
| DryBone | dry bones | game/objects/DryBone.cpp:1 | partial | [C] |
| DryBowser | dry bowser boss | game/objects/Bosses.h:228 | partial | [C] |
| DryBowserBone | dry bowser bone | game/objects/Bosses.h:230 | partial | [I] |
| DryBowserFire | dry bowser fire | game/objects/Bosses.h:230 | partial | [I] |
| NonPlayerCharacter | NPC that talks (speech) | game/objects/NonPlayerCharacter.h:9 | partial | [C] |
| Princess | princess (end of level) | game/objects/Princess.h:6 | partial | [C] |
| WarpZoneFlag | warp zone flag | game/objects/WarpZone.h:44 | partial | [C] |
| WarpZoneText | warp zone text | game/objects/WarpZone.h:7 | partial | [C] |
| InvisibleOneWayWall | one-way wall that is not drawn | game/objects/Lift.h:5 (one-way wall; no invisible variant found) | partial | [I] |

## Summary

### Counts

Per-section status counts, computed from the status column of the tables above: 511 rows = 441 game-class rows (sections A-H, plus the 9 final-pass rows in K), 33 editor dialogs and 37 ribbon commands.

| Section | Rows | same | partial | missing |
|---|---|---|---|---|
| A. Game states (43 `GameState*` classes in the exe) | 43 | 0 | 30 | 13 |
| B. Player, characters, input | 26 | 2 | 18 | 6 |
| C. Enemies | 88 | 0 | 81 | 7 |
| D. Items, power-ups, suits | 40 | 1 | 34 | 5 |
| E. Blocks, platforms, pipes, doors, vehicles, PixelArt, map objects | 112 | 0 | 89 | 23 |
| F. Effects | 41 | 0 | 9 | 32 |
| G. Engine, managers, config, infrastructure | 59 | 2 | 27 | 30 |
| H. UI classes | 23 | 3 | 15 | 5 |
| K. Final pass (game classes) | 9 | 0 | 9 | 0 |
| I. Editor dialogs (33) | 33 | 2 | 23 | 8 |
| J. Editor ribbon (37) | 37 | 25 | 5 | 7 |
| **All** | **511** | **35** | **340** | **136** |

The 441 game-class rows do not map 1:1 to the 432 real game-class names in the exe (445 minus 13 MFC leftovers the filter let through): a few rows are family or alias rows (e.g. `HelmetSprite`, `BgLayerDefine`, `Physics`). These counts come from name matches (see "How this sweep was done"), so they are a first pass, not an audit line by line.

Skipped as noise: 307 MFC / ATL / CRT / std / Gdiplus / D2D / AFX symbols in `Mario.exe` (752 AV symbols minus 445 game-class names), and the 590 rows of `classes.tsv` (all MFC / CRT). Stock dialogs 16104-17076, 30721-30734 and 34465 (Customize, Toolbars, Colors, Select Color) are MFC and were skipped.

### Top 40: missing or partial, by how often a player meets it

Order: how many levels use the object (`docs/parity_beta5.md`, `site/data/objects.js`) first, then how often a player meets it [I]. Where the source is not a level count, the position is a judgement and is marked [I].

| # | Class / item | Status | Why it matters |
|---|---|---|---|
| 1 | Bridge (lift) | partial | in 268 levels; riders not carried; types 10-14 stand still |
| 2 | Cannon | partial | 32 levels; Chance, FireType, Ignited ignored |
| 3 | ObjectGenerator | partial | 29 levels; Range ignored |
| 4 | ConveyorBelt | partial | 20 levels; Design ignored |
| 5 | Burner | partial | 8 levels; Action, Bullet ignored |
| 6 | Luigi | partial | 3 big physics gaps when picked |
| 7 | Toad | partial | walk / run / jump / hitbox differ |
| 8 | Peach | partial | physics numbers not recovered |
| 9 | Yoshi | partial | 23 levels; mount, tongue, eat list guessed; egg never hatches |
| 10 | YoshiEgg | partial | egg does not hatch Yoshi |
| 11 | BowserJunior | partial | 11 levels; enemy fidelity |
| 12 | Boo | missing | 10 levels; no class found |
| 13 | BoomBoom | partial | 8 levels |
| 14 | Goombrat | partial | 8 levels |
| 15 | MontyMole | partial | 7 levels |
| 16 | MagiKoopa | partial | 7 levels |
| 17 | GoombaShoe | partial | 10 levels; riding rules not extracted |
| 18 | Rex | partial | unrecoverable with the current decomp |
| 19 | Eerie | partial | no original numbers |
| 20 | RugbyBall | partial | unrecoverable with the current decomp |
| 21 | PixelArtAnimation | partial | 11 levels; Behavior key unknown |
| 22 | BackgroundTheme (Backdrop: BgLayer) | partial | key never read: about 85 v5.22, 80 v7.8 levels [I] |
| 23 | GameStateEnterSky / ExitSky / SkyIntro | missing | sky stages not built (about 5 levels per set) |
| 24 | GameStateEnterStage (EntranceType) | partial | 8-9 levels per set |
| 25 | MapObjectLava | missing | lava tiles / object |
| 26 | MapObjectPoisonWater, BgPoison | missing | poison water |
| 27 | BgWater, BgUnderWater | missing | underwater backdrop (water object exists, backdrop not confirmed) |
| 28 | MapObjectPipeExit / MapObjectPipe | partial | every pipe level [I] |
| 29 | ClownCar | partial | vehicle; riding rules guessed |
| 30 | DoorKey / DoorKeyCoin / Door | partial | door levels [I] |
| 31 | GameStateFlagDown / GoalPoint / FlagPole | partial | every level end [I] |
| 32 | GameStateStageIntro | partial | every level start [I] |
| 33 | GameStateTitle / GameStatePause | partial | every session [I] |
| 34 | GameStateGameOver / GameStateTimeUp | partial | every death [I] |
| 35 | Spiny / Koopa / Goomba (Enemy Kind) | partial | common; numbers partly guessed per parity_beta5 |
| 36 | Mushroom1UP / Mushroom / FireFlower | partial | common pickups [I] |
| 37 | SuperLeaf / TanookiSuit / HammerSuit / FrogSuit / PenguinSuit | partial | power-ups from StyleRules; ability rules [I] |
| 38 | GameStateSelfSpeech / GameStateSpeech / NonPlayerCharacter | missing / partial | speech in some stages [I] |
| 39 | Editor: Lock / Hide Semi Solids, Liquids, PixelArts (6 commands) | missing | editor only, but every level author meets it |
| 40 | Editor: About box, Import PixelArt, Custom Enemy Favorites / Gallery, Cloning GameTheme | missing | editor only [I] |

### Open questions for B1 and later

1. The brief's 932 classes and the `classes.tsv` export do not match `Mario.exe`: the export has no game classes. A Demo 2.1 decomp of the game classes is needed before the "same / partial" calls can be checked against code instead of names.
2. `docs/parity_beta5.md` section 3 lists enemies as 0 of 50 spawn-and-draw only, which conflicts with the name-only evidence here. Recheck the enemy rows first.
3. Revival's "Demo 2.1 base" claim (`docs/RELEASE_1_0.md`) cannot be checked for the 43 GameState classes until the Demo 2.1 state machine is decompiled. Sky-stage and StageIntro rows depend on this.


