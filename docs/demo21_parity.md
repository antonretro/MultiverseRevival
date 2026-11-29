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
| ThrownCoin | coin thrown by a block / enemy | none | missing | [I] |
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
| Moon3UP | moon 3-UP | none | missing | [I] |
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
| FloatingPowBlock | floating POW block | none | missing | [I] |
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
| LoopCorrectWay | loop correct-way gate | none | missing | [I] |
| LoopGate | loop gate | none | missing | [I] |
| LoopResetter | loop resetter | game/objects/LoopResetter.h:5 | partial | [C] |
| Magnet | magnet | game/objects/GizmosBatch4.h:202 | partial | [I] |
| MapObjectBase | base map object | game/objects/Platforms.h:26 | partial | [C] |
| MapObjectCheckPoint | checkpoint map object | game/states/LevelViewer.cpp:942 | partial | [C] |
| MapObjectCameraStop | camera stop | game/states/LevelViewer.cpp:2030 | partial | [C] |
| MapObjectEnemyStop | enemy stop | game/objects/EnemyStop.h:7 | partial | [C] |
| MapObjectFactory | map object factory | game/objects/MapObjectTiles.h:11 | partial | [I] |
| MapObjectFactoryBase | base of factory | none | missing | [I] |
| MapObjectIsland | island (Mushroom world) | game/objects/Platforms.h:168 | partial | [I] |
| MapObjectLava | lava | none | missing | [I] |
| MapObjectMessageBlock | message block | game/states/LevelViewer.cpp:943, GizmosBatch4.h:12 | partial | [C] |
| MapObjectMushroomIsland | mushroom island | game/objects/Platforms.h:124 | partial | [I] |
| MapObjectPipe | pipe | game/states/LevelViewer.cpp:945 | partial | [C] |
| MapObjectPipeBody | pipe body | game/states/LevelViewer.cpp:1007 | partial | [C] |
| MapObjectPipeExit | pipe exit | game/states/LevelViewer.cpp:941 | partial | [C] |
| MapObjectPipeHorz | horizontal pipe | game/states/LevelViewer.cpp:1010 | partial | [C] |
| MapObjectPoisonWater | poison water | none | missing | [I] |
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
| ObjectGenerator | object generator | game/states/LevelViewerBatch3.cpp:2, PaletteData.cpp:178 | partial | [C] docs/parity_beta5.md: ignores Range |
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
| PixelArtNPC | pixel art NPC | none | missing | [I] |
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
| StagePackRecord | stage pack record | none | missing | [I] |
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

<!-- ROWS:B0-PART3 -->
