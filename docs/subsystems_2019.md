# Subsystem map — Mario2019

Classified by RTTI class name (pattern rules in `tools/subsystem_map.py`). Original addresses are in `export/<build>/subsystems.tsv`.

| Subsystem | Classes | Functions | Code bytes |
|---|---|---|---|
| unassigned (_global) | 1 | 16786 | 2,441,896 |
| enemies | 47 | 768 | 191,039 |
| library/runtime | 354 | 1895 | 165,766 |
| map objects/blocks | 61 | 505 | 110,877 |
| game states | 41 | 257 | 90,392 |
| player/characters | 14 | 151 | 86,202 |
| core/game | 15 | 195 | 62,175 |
| UI | 20 | 150 | 47,945 |
| items/powerups | 23 | 234 | 44,579 |
| effects | 31 | 173 | 28,172 |
| rendering | 10 | 79 | 25,743 |
| vehicles | 7 | 97 | 20,482 |
| network/online | 20 | 79 | 15,490 |
| projectiles | 6 | 59 | 15,347 |
| other game classes | 39 | 114 | 13,954 |
| events/generators | 4 | 53 | 10,862 |
| backgrounds/themes | 16 | 58 | 8,803 |
| third-party | 22 | 69 | 5,507 |
| input | 4 | 27 | 2,856 |
| audio | 5 | 17 | 2,839 |
| physics/collision | 3 | 12 | 1,948 |

## UI

`UIBase` (14), `UIContainer` (14), `UIList` (14), `UIScrollForm` (11), `UIPanel` (10), `UIEdit` (9), `UIImageButton` (8), `UISpin` (8), `UIText` (7), `UIRectangle` (7), `UICheckBox` (7), `UIButton` (6), `UISingleStageButton` (6), `UICustomGameButton` (6), `UIWorldStageButton` (6), `UIPopup` (5), `UIString` (4), `UIDefine` (3), `UIManager` (3), `UITooltip` (2)

## audio

`SoundEffectSpookyBoos` (5), `BGMInfo` (4), `FModManager` (3), `SoundManager` (3), `SoundEffectObjectBase` (2)

## backgrounds/themes

`BackgroundObjectBase` (7), `BackgroundLavaLayer` (7), `BackgroundUnderWaterLayer` (5), `ThemeSetting` (4), `BackgroundBase` (4), `BackgroundMountain` (3), `BackgroundUnderWater` (3), `BackgroundFence` (3), `BackgroundSnowFence` (3), `BackgroundRedCloud` (3), `BackgroundUnderground` (3), `BackgroundCastle` (3), `BackgroundGhostHouse` (3), `BackgroundAirShip` (3), `ThemeManager` (2), `BackgroundCloud` (2)

## core/game

`GameObjectBase` (109), `Game` (19), `Stage` (19), `StagePack` (6), `NaString` (5), `StagePackRecord` (5), `UserProfile` (5), `NaException` (4), `GameConfig` (4), `NaPropertyObjectBase` (4), `CacheManager` (3), `NaProgramProtector` (3), `FrameSkipper` (3), `ResourceHolder` (3), `PlayTime` (3)

## effects

`EffectEggDebris` (7), `EffectHit` (7), `EffectWingDebris` (7), `EffectDeathPosition` (7), `EffectAbilityFlagCard` (7), `EffectBrickDebris` (6), `EffectAirBubble` (6), `EffectDust` (6), `EffectStarDust` (6), `EffectDryBoneDebris` (6), `EffectTwinkle` (6), `EffectSceneFade` (6), `EffectParalyze` (6), `EffectSpin` (6), `EffectSplash` (6), `EffectFireDust` (6), `EffectLeaf` (6), `EffectRainDrop` (6), `EffectIceDebris` (6), `EffectScore` (5), `EffectFireBoom` (5), `EffectDebrisBase` (5), `EffectObjectBase` (5), `EffectMagicTeleport` (5), `EffectHurryUp` (5), `EffectAirSpinSplash` (5), `EffectPop` (4), `EffectSceneCircle` (4), `EffectChainDebris` (4), `EffectMagicBubble` (4), `EffectFireSplash` (3)

## enemies

`EnemyObjectBase` (53), `Turtle` (40), `PiranhaPlant` (32), `Wiggler` (30), `Bowser` (28), `Bobomb` (27), `BowserJunior` (26), `GoombaShoe` (26), `Galoomba` (25), `ChainChomp` (23), `Thwomp` (23), `Podoboo` (22), `RockyWrench` (21), `BoomBoom` (21), `HammerBrothers` (20), `Skewer` (19), `Boo` (18), `MagiKoopa` (18), `CheepCheep` (15), `Lakitu` (15), `BuzzyBeetle` (15), `Goomba` (14), `FireBar` (14), `Spiny` (14), `SledgeBrothers` (14), `Bloober` (13), `FishBone` (12), `BowserFire` (12), `RedTurtle` (11), `Boomerang` (11), `ChainChompStake` (11), `Bumper` (11), `BulletBill` (10), `DryBone` (10), `SpinySpike` (10), `Grinder` (9), `BoomerangBrothers` (9), `MontyMole` (9), `CheepCheepFly` (8), `FireBrothers` (8), `EnemyGenerator` (8), `SkewerBody` (7), `BowserFireShooter` (7), `TurtleShell` (5), `RedCheepCheep` (5), `HelmetBuzzyBeetle` (5), `RedCheepCheepFly` (4)

## events/generators

`NonPlayerCharacter` (26), `Princess` (15), `EventObjectBase` (8), `ObjectGenerator` (4)

## game states

`GameStateBase` (14), `GameStateTitle` (9), `GameStateWorldStage` (9), `GameStateAvatarPaint` (9), `GameStateProfile` (8), `GameStateTest` (7), `GameStateDie` (7), `GameStateStageIntro` (7), `GameStateSingleStageClear` (7), `GameStateSingleStageGameOver` (7), `GameStateLogo` (7), `GameStatePlay` (6), `GameStatePause` (6), `GameStateEnterPipe` (6), `GameStateExitPipe` (6), `GameStateGameOver` (6), `GameStateTimeUp` (6), `GameStateRescuePrincess` (6), `GameStateDesignPlay` (6), `GameStateSkyIntro` (6), `GameStateExitDoor` (6), `GameStateMessageBlock` (6), `GameStateCredits` (6), `GameStateAppUpdate` (6), `GameStateRegisterUser` (6), `GameStatePreview` (6), `GameStateUIDesign` (6), `GameStateShowcase` (6), `GameStateSystemAlert` (6), `GameStateShapeChange` (5), `GameStateFlagDown` (5), `GameStateGoal` (5), `GameStateEnterStage` (5), `GameStateEnterSky` (5), `GameStateEnterDoor` (5), `GameStateHitGoalBox` (5), `GameStateHitGoalPost` (5), `GameStateWorldStageDirectPlay` (5), `GameStateNpcTalk` (5), `GameStateCutBridge` (4), `GameStateErrorMessage` (4)

## input

`ControllerBase` (15), `DirectInputManager` (6), `InputManager` (3), `ReplayController` (3)

## items/powerups

`ItemObjectBase` (24), `TrampolinMini` (20), `PowBlock` (20), `DoorKey` (18), `PSwitch` (18), `DoorKeyCoin` (14), `ThrownCoin` (13), `Trampolin` (13), `BigCoin` (12), `GiantMushroom` (10), `PropellerMushroom` (9), `CloudItem` (9), `StaticCoin` (8), `SuperLeaf` (8), `EffectCoin` (6), `CloudFlower` (6), `FireFlower` (5), `SuperStar` (5), `MysteryMushroom` (4), `Mushroom` (3), `Mushroom1UP` (3), `WeirdMushroom` (3), `IceFlower` (3)

## map objects/blocks

`LightBlock` (23), `Stretch` (16), `Bridge` (16), `CraftedCloud` (16), `BossBridgeAxe` (13), `Door` (12), `Clock` (12), `BossBridge` (12), `VineLadder` (12), `SkyBridge` (11), `BillBlaster` (11), `CheckPointFlag` (11), `DonutBlock` (11), `BurnerFlame` (11), `MapObjectPipe` (11), `GoalPoint` (10), `GoalBox` (10), `ConveyorBelt` (10), `Rain` (10), `MapObjectPipeHorz` (10), `MapObjectRiverBridge` (10), `MapObjectSemiSolid` (10), `FollowingCloud` (9), `WarpZoneText` (9), `Cannon` (9), `Burner` (9), `Cloud` (9), `MapObjectIsland` (9), `MapObjectBillBlaster` (9), `MapObjectMushroomIsland` (9), `Vine` (8), `LoopHandler` (8), `OneWayWall` (8), `GoalPost` (8), `Wind` (8), `FlagPole` (7), `MapObjectPipeBody` (7), `MapObjectPipeExit` (7), `MapObjectRiver` (7), `MapObjectMessageBlock` (7), `MapObjectBase` (6), `FlipBlock` (6), `MapObjectWall` (6), `MapObjectWaterBase` (6), `Vortex` (5), `LoopFlag` (5), `SignArrow` (5), `MapObjectStartPoint` (5), `MapObjectCameraStop` (5), `MapObjectEnemyStop` (5), `WarpZoneFlag` (4), `StartPointSignArrow` (4), `MapObjectSkyExit` (4), `MapObjectCheckPoint` (4), `BlockObjectBase` (3), `CannonBall` (3), `MapObjectWater` (3), `MapObjectPoisonWater` (3), `MapObjectLava` (3), `PipeInfo` (3), `PipeExitInfo` (2)

## network/online

`UpdateVisualizerV2` (8), `UpdateVisualizerBase` (7), `StageCommentInfo` (5), `StageModeratorRating` (5), `ServerAuthInfo` (5), `StageMetaInfo` (5), `StageTagInfo` (4), `PCInfo` (4), `ServerInfo` (4), `ServerRegisterTicket` (4), `ServerUserInfo` (4), `StageRecordInfo` (4), `DiscordManager` (3), `DiscordMember` (3), `Updater` (3), `UpdaterV2` (3), `TransactionManager` (2), `StageMetaInfoListCacheData` (2), `ServerRequest` (2), `ServerTransaction` (2)

## other game classes

`FrozenIce` (23), `HelmetObjectBase` (15), `D3DX9_42.DLL` (9), `KERNEL32.DLL` (9), `HelmetSpiny` (7), `SingleStageRecord` (5), `HelmetPumpkin` (5), `cppcodec::parse_error` (3), `VERSION.DLL` (3), `cppcodec::invalid_input_length` (2), `cppcodec::padding_error` (2), `cppcodec::symbol_error` (2), `CRect` (2), `WS2_32.DLL` (2), ``public:_class_std::basic_string<char,struct_std::char_traits<char>,class_std::allocator<char>_>&___thiscall_std::basic_string<char,std::char_traits<char>,std::allocator<char>_>::assign(char_const*_const,unsigned_int)'::__l2::<lambda_1>` (1), ``public:_class_std::basic_string<char,struct_std::char_traits<char>,class_std::allocator<char>_>&___thiscall_std::basic_string<char,std::char_traits<char>,std::allocator<char>_>::append(char_const*_const,unsigned_int)'::__l2::<lambda_1>` (1), `DBGHELP.DLL` (1), ``public:_class_std::basic_string<char,struct_std::char_traits<char>,class_std::allocator<char>_>&___thiscall_std::basic_string<char,std::char_traits<char>,std::allocator<char>_>::append(unsigned_int,char)'::__l2::<lambda_1>` (1), `boost::exception_detail::refcount_ptr<boost::exception_detail::error_info_container>` (1), ``public:_void___thiscall_std::basic_string<char,std::char_traits<char>,std::allocator<char>_>::push_back(char)'::__l2::<lambda_1>` (1), `CProperty` (1), `DINPUT8.DLL` (1), `CTraceSnapshot` (1), `D3D9.DLL` (1), `IPHLPAPI.DLL` (1), `<lambda_481dd5778c961fbcd3b60b650e9b9dc4>` (1), `<lambda_4f2c1eaeead2a5fc776db5b62ea0fb9b>` (1), `<lambda_b51c0495177f500e782686251704ae76>` (1), `<lambda_1c7d96af0f0b63f6b7070c698dcc1b90>` (1), `<lambda_3a2f1c4b88a94fdfdc7bccff06592946>` (1), `<lambda_d82aded7e80d0a2836af81596bef263e>` (1), `<lambda_9f7c74da3c880c1c93b7275d920bab7e>` (1), `<lambda_9a20e10065b92b5193c3597a66cba9d4>` (1), `<lambda_b721fa326cdb32351d23dfa67958c160>` (1), `<lambda_275893d493268fdec8709772e3fcec0e>` (1), `<lambda_4e60a939b0d047cfe11ddc22648dfba9>` (1), `<lambda_2af78c5f5901b1372d98f9ab3177dfa6>` (1), `<lambda_5a01b672d24c8480ee9d6bdb50dd3881>` (1), `<lambda_ad1ced32f4ac17aa236e5ef05d6b3b7c>` (1)

## physics/collision

`Collider` (5), `PhysicalProperties` (4), `Camera` (3)

## player/characters

`ControllableObject` (86), `Player` (22), `MarioBase` (8), `RaccoonTail` (6), `CostumeCharacter` (6), `PenguinSuit` (5), `Toad` (5), `SuitItemBase` (3), `FrogSuit` (2), `Mario` (2), `Luigi` (2), `NyleLuigi` (2), `HammerSuit` (1), `TanookiSuit` (1)

## projectiles

`FireBall` (14), `ThrowingHammer` (9), `Wrench` (9), `MagicBlast` (9), `IceBall` (9), `BulletObjectBase` (9)

## rendering

`RenderManager` (19), `DirectXManager` (17), `OpenGLManager` (15), `PixelArt` (9), `SpriteAnimation` (4), `SpriteFrame` (4), `NaCustomTexture` (4), `Sprite` (3), `SpriteManager` (2), `DirectXHDManager` (2)

## third-party

`FMODEX.DLL::FMOD::System` (9), `FMODEX.DLL::FMOD::Channel` (6), `Json::Exception` (5), `Json::StreamWriterBuilder` (4), `Json::CharReaderBuilder` (4), `curl::curl_exception` (4), `Json::RuntimeError` (3), `Json::BuiltStyledStreamWriter` (3), `FMODEX.DLL::FMOD::Sound` (3), `curl::curl_easy` (3), `NaCurl` (3), `curl::curl_easy_exception` (3), `Json::LogicError` (2), `Json::StreamWriter::Factory` (2), `Json::StreamWriter` (2), `Json::CharReader` (2), `Json::CharReader::Factory` (2), `Json::OurCharReader` (2), `FMODEX.DLL::FMOD::ChannelGroup` (2), `curl::curl_interface<CURLcode>` (2), `NaCurlDownloader` (2), `FMODEX.DLL` (1)

## vehicles

`Yoshi` (31), `VehicleObjectBase` (18), `ClownCar` (14), `YoshiTongue` (10), `YoshiFire` (10), `ShoeSmoke` (9), `YoshiEgg` (5)
