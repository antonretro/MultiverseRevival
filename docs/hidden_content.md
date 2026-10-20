# Hidden and cut content: Demo 2.1 and v5.22

This file lists content that is in the code but that a player can't normally reach, and content that was cut between versions.
It covers both builds:

- **Demo 2.1**: engine v8.3.2.101, Mario.exe linked 2025-08-31.
- **2019**: the v5.22 package. Its Mario.exe was linked 2019-11-17.

Every claim is marked **[C]** confirmed (seen in code or data) or **[I]** inferred.
The research was read-only. The raw notes and scripts are in the session notes folder (`factories.md`, `states_debug.md`, `styles_data.md`).

## Summary

- **Most content is reachable.** In 2019, every factory id is either in the editor palette, used by a shipped level, or created at runtime.
  In the demo, only a handful of fully coded objects can't be reached. The best are **Snow** (6046), **CloudItem**, **CheepCheepFly**, **River**, and the **Pumpkin and Santa helmets**. [C]
- **The demo editor names about 30 objects that have no code at all.** Examples are Cooligan, Sumo Bro, Angry Sun, Mecha Koopa, the Thunder Flower, Mini/Wide shrooms, Track and Teleporter.
  These are plans for later, not hidden content. Restoring them means writing them from scratch. [C]
- **Gameplay hidden in plain sight in the demo:**
  - HP mode (hearts) is a level flag. [C]
  - NyleLuigi is a selectable character if a level lists him, but only his small sprites exist. [C]
  - Mystery Mushroom costume #153, "Shaun the Sheep", never comes up in the random roll. [C]
- **There is no reachable debug menu in either build.** GameStateTest exists, but nothing opens it.
  The "--- TEST MENU ---" strings are dead. "Horz God" and "Vert God" are just auto-scroll speeds. [C]
  There are hidden command-line switches that turn on tile-debug drawing. [C]
- **Cut between versions:** the demo lost the whole online layer, the profile screen, the avatar painter and Showcase mode, and the auto-updater. That code isn't in the binary.
  v5.22 is the only source for it. [C]
- **Cut before both builds:** Challenge mode, an overworld map, and the styles Sonic, GOOBERTOWN, SML and MarioBros.
  These survive only as names, profile keys, music files and sprites. [C]
- **Factory addresses differ by build.** The addresses used in earlier notes (`FUN_0049fae0` and the others) are the **2019** ones.
  The demo ones are: enemy `00461130`, event `004cdfc0`, item `004b8b60`, map object `00511360`, vehicle `00505650`, helmet `0055e160`, bullet `0044ca60`, effect `004c47f0`, character `0055d800`. [C]
  `recovery/tools/factory_map.py` doesn't parse the demo, because the demo's constructors are inlined.

**How "palette" was found.** Each MarioMapEditor.exe holds a table of placeable type ids in UI order: 199 rows in the demo, 150 in v5.22. The table itself is [C]; that it *is* the palette is [I].
Level use was counted over the demo's 94 `.sfmb_map` files and v5.22's 290 `.map` files.

---

## 1. Object type ids: coded but not offered or used

### Demo 2.1

| Id | Class | Coded? | Assets | How reached | Status |
|---|---|---|---|---|---|
| 6046 | Snow (weather) | Full: a real class, 13 virtual overrides, plus effect 5063 Snow | Effect exists | Not in the palette or any spawn list, in 0 levels, created by nothing. Rain (6039) and Wind (6038) *are* in the palette | Unreachable [C] |
| 2020 | CloudItem | Full (11 overrides) | Shared item sheet [I] | In the 2019 palette, dropped from the demo's. 0 levels | Unreachable [C] |
| 3013 | CheepCheepFly | Full (16 overrides) | Shared enemy sheet [I] | Dropped from the demo palette. An Enemy Generator with EnemyType 13 could spawn it, but no level does. Its sibling 3014 is spawned this way in 3 levels | Unreachable in shipped content; a hand-edited level reaches it [C] |
| 1014 | MapObjectRiver | Full | [I] | Not in the demo palette, 0 demo levels. 23 levels used it in 2019 | Unreachable [C] |
| 9500 / 9501 | HelmetPumpkin / HelmetSanta | Full: helmet-factory cases, named "Pumpkin" and "Santa" | [I] | The palette only has helmets 9001 and 9002 (Buzzy and Spiny) | Unreachable; probably seasonal [I] |
| 3027 / 6034 / 1020 | GrinderV1 / BumperV1 / MapObjectWallV1 | Full, marked "(deprecated)" in the editor | Yes | Kept so old levels still load. The new versions are 3048, 6045 and 1026. WallV1 is still in 6 demo levels | Legacy only [C] |
| 3049 | SpikeTop | **Compiled out**: an RTTI name, a collision check and the sprite key `E_SpikeTop` remain, but there is no vftable and no factory case | Sprite key only | None | Leftover [C] |
| 6012 | EnemyGenerator | Full | n/a | **Not in the palette** in either build, yet 8 demo levels (and 18 in 2019) use it | Only reachable through old levels [C]; probably placed with an older editor [I] |

**Named by the demo editor but with no factory case and no RTTI class** (name only) [C]:

| Kind | Ids and names |
|---|---|
| Enemies | 3038 Bloober Baby, 3040 Anger, 3050 SpikeTopGuide (Collision), 3052 Cooligan, 3053 Red Bullet Bill, 3055 Sumo Bro, 3057 Spike, 3058 Spike Ball, 3059 "UNUSED_3059", 3061 Angry Sun, 3062 Blue Koopa, 3063 Yellow Koopa, 3065 Mecha Koopa, 3066 Fire Snake, 3067 Object Holder |
| Items | 2043 Thunder Flower, 2044 Mini shroom, 2045 Wide shroom, 2046 Unknown shroom |
| Events | 6049 Track, 6051 Custom Object, 6055 Environment Switcher, 6057 Dummy SolidBox, 6058 Teleporter |
| Helmets | 9003 ItemBlock, 9004 PropellerBlock |
| Bullets | 4013 ClownCarFire, 4014 ClownCarBigFire, 4015 YoshiBabyTongue |

Note: 33 of the 290 v5.22 levels (mostly CandyNights and NSMBWiiSuperWorld) use ids 3048, 3054, 3056, 3064, 2040–2047 and 6043–6050.
The 2019 exe can't build these ids. The levels were made with a newer editor than that exe. [C]
That means some ids in the table above (2043–2046, 6049, 6050) **were used by real levels**. Those levels are the only spec for them. [C]/[I]

### 2019 (v5.22)

| Id | Class | Status |
|---|---|---|
| 3013 CheepCheepFly, 2020 CloudItem, 2026 WeirdMushroom | Full | In the palette but placed in 0 levels [C] |
| 3014 RedCheepCheepFly | Full | Never placed directly. Only reached through Enemy Generators [C] |
| 6011 Vortex, 6031 DonutBlock, 6036 FrozenIce, 6037 CraftedCloud, 6042 FlipBlock | Full | Not in the palette. Created at runtime by tiles, the Ice Ball and the Cloud Flower [C] |
| 9500 HelmetPumpkin | Full | Not in the palette. Unreachable [C] |
| Item gating | — | Special power-ups (2021, 2022, 2026, 2027, 2029–2034) turn into a **Fire Flower** when the stage's ability flags disable them. The demo dropped this except for 2052 Bubble Flower [C] |

**From 2019 to the demo** [C]:
- No id was removed.
- The demo adds 26 enemies, 19 events, 9 items, map objects 1026/1027, Yoshi colours 8005–8007, the Santa helmet, 5 bullets and 8 effects.
- Removed from the palette in the demo:
  - Enemies 3005, 3009, 3013, 3014 and 3027.
  - Events 6014, 6015 and 6034.
  - Items 2019 (Yoshi egg) and 2020.
  - Map objects 1006, 1008, 1009, 1014 and 1020, plus 1023–1025, which probably moved into the "Liquids" group [I].
- Bullet Bill (3019) and the Cannon Ball (3037) became directly placeable in the demo.

---

## 2. Characters, power-ups and game states

| Item | Build | Coded? | Assets | How reached | Status |
|---|---|---|---|---|---|
| Character selection | both | Full. Ids 7001–7006 = Mario, Luigi, Toad, Peach, Costume, NyleLuigi | — | The level setting `PlayableCharacters`, filtered by the theme's `SupportedCharacters`. One name = that character; 2–5 names = a select screen; none = Mario. There is **no unlock condition** | [C] |
| Peach (7004) | demo | Full | All sprites. Also PeachFrog and PeachTanooki, which the SMB theme doesn't allow | Many demo levels list her | Reachable. The 2019 build has **no** Peach code [C] |
| NyleLuigi (7006) | both | Full | Only `NyleLuigiSmall` sprites | The SMB theme supports him, so a level must list "NyleLuigi". No shipped demo level does | Hidden; reachable with a custom level. Big forms would have no art [C] |
| Boomerang (item 2042), Bubble (item 2052) | demo | Full | Sprites for all four characters plus their own sounds | Editor palette | Reachable. In 2019, "Boomerang" is only the Boomerang Bro's projectile [C] |
| HP mode: Heart 2040, HeartContainer 2041, `GameStateLoseHP` | demo | Full | Yes | The level ability flag "HealthPoint" (bit 0x1000) plus the `InitialHP` stage setting. 6 demo levels use it (e.g. CrumblingTowerOfPeril, Sewernamic) | Reachable but easy to miss [C] |
| `GameStateMiniGame` (state 0x3b) | demo | **Shell only**: it runs a minigame object that nothing creates | `MiniGame1.png`, which looks like an SMB3-style card-matching game [I]; the exe never loads it | Nothing requests the state | Unreachable [C] |
| `GameStateSpeech` (0x23) | demo | Full | — | The "Speech Point" level object (6043). NPC dialogue uses a separate state, NpcTalk | Reachable [C] |
| `GameStateSelfSpeech` (0x1c) | demo | Full | — | Only the `/` key inside GameStateTest, which can't be reached | Unreachable [C] |
| Mystery Mushroom costume #153, "Shaun the Sheep" | demo | Full. Entry 0x99 in the costume table `FUN_00557da0` | `Costume153.png` | Its flag is 0, so the random roll always skips it. Only a specific costume item would give it (id 2954 [I]) | Hidden [C] |

Note: the demo's state-name table is off by one from id 0x11 up, so the demo's own log prints the wrong state names. The correct ids are listed above. [C]

---

## 3. Debug and developer paths

| Item | Build | What it is | How reached | Status |
|---|---|---|---|---|
| `GameStateTest` (demo 0x1a) | both | A test state. Keys 1–9 spawn items, vehicles or a helmet; F1–F3 set the window scale; 2019 adds F5–F10 to switch the game theme; the demo adds Numpad +/−, F6 (a broken character swap) and `/` for SelfSpeech | **Nothing requests it.** The `-t`/`-test` flag (what the editor's test button uses: `Mario.exe -t "<map>"`) boots straight into normal Play. In the demo it also builds `ThemeSettingForTestMode` | Unreachable without patching [C] |
| "--- TEST MENU ---" | 2019 | Menu strings | No code references them; the demo doesn't contain them | Dead strings [C] |
| "0: Test stage" | 2019 | **Not** a test-menu item. It is a reason in the "--- DEVELOPER'S RATING ---" moderation menu | Online moderation only | Correction to `credits_and_trivia.md` [C] |
| "Horz God" / "Vert God" | both | The fastest auto-scroll speeds: 4.0 px/frame horizontal, 2.0 upward | The level `AutoScroll` setting in the editor | Reachable, and not a cheat [C] |
| `GameStateUIDesign` | both | A stub that shows "Initial Text for Test" | Never requested | Unreachable [C] |
| `GameStateShowcase` | 2019 | Pause → "Showcase mode" (online stages only): a free camera, a random tint key, and an upload to the Discord bot | Pause menu | Reachable in 2019. In the demo the class is gone, but Pause still asks for it and nothing happens [C] |
| `ThemeSettingForTestMode` | demo | The theme setup used for editor test-play | `-t` command line | Reachable through the editor [C] |
| Command-line debug switches | both | `-19820315`, `-19830720`, `-20150523`, `-20180725` and `-20190727` set debug bits. 20180725 and 20190727 draw tile debug info in both builds; 20150523 does in 2019 only; in 2019, 19820315 skips the update check | Command line | Reachable [C] |
| Named switches | both | `-directx`, `-nosound`, `-nobgm`, `-forceupdate`, `-forceflushlog` and others | Command line | Reachable [C] |
| Shift+F1 on the title screen | both | Shows "Signed for: … Discord: … At …" (the tester build signature) | Key | Reachable [C] |
| F5 on the title screen / Alt+Enter | both | Reload the title / toggle fullscreen | Key | Reachable [C] |
| Frame-step key (F) | both | Steps one frame in the main loop | Nothing turns the mode on | Unreachable [C] |
| Cheats / noclip / god mode | both | — | No such strings or code | None exist [C] |
| "(Don't use)" options | demo | "Top of screen" and "Bottom of stage" are `FixedTo` options of background layers; "Special(Don't use)" is a background-object property group; "ExitOnly (DoNotUse)" is a warp type (both builds) | Visible in the theme and level editors | Reachable but internal [C] |
| "** Don't use this **" | demo | A 19-entry old enemy list (ids 3000–3018) marks 3003–3007, 3009 and 3011–3014 with it. A content list marks the Bullet Bill slot the same way | Editor | Probably an old spawn picker [I]. 3 demo levels still spawn 3011, 3012 and 3014 [C] |
| Editor groups "Alpha testing" / "Developer only" | demo | Palette ribbon categories | Editor | Contents not yet listed [C]/[I] |
| "1: First generation (do not use this)" | 2019 | An editor option | Editor | [C] |
| "This build is DEMO2 and has limited features." | demo | Just the last line of the logo screen's disclaimer; no code checks it | — | The real limits are states compiled out of the demo (section 5). The title buttons Profile and Challenge mode and the Pause items Showcase and Report still exist but do nothing [C] |
| `MarioSpriteEditor` | demo | A 4th developer tool referenced but not shipped | — | Not available (from `credits_and_trivia.md`) |

---

## 4. Game styles and themes

The demo ships only the `SMB` style folder.

| Item | Build | Coded? | Assets | Status |
|---|---|---|---|---|
| The 26 styles in 2019's "official" list (SMB … NSMBWii) | both | The demo map loader knows them and migrates old style names | In v5.22 data, not in the demo | The demo code supports them, but the files aren't shipped [C] |
| **WarioLand, NSMBU** | demo | In the demo style list. Old maps are migrated WL2 → WarioLand and NSMBU → NSMB | WL2 exists in v5.22; NSMBU doesn't | [C] |
| **SML, Sonic, GOOBERTOWN, MarioBros** | demo | Names in a 32-entry style list that is built but never read. **Sonic** also has character-move code (SonicDropDash, SonicGlide, SonicRoll, SonicSpinDash, "5. Actions - Sonic") | **No folder in any package** | Name only; Sonic partly coded [C] |
| The 6 "v3" folders (MegaSMMv3, SMASv3, SMB2v3, SMB3v3, SML2v3, SMWv3) | v5.22 data | No reference in either exe | Data only | Package variants [C] |
| E-styles (SMB1E, SMB2E, SMB3E, SMWE, SMASE) | both | The demo turns them into their base style when it loads a map | `Expired:true` in v5.22 | Retired [C] |
| Theme renames for about 20 styles (e.g. YoshiIsland Overworld → Forest, SMO's kingdoms, SML2 zones) | demo | In the map-migration function `FUN_0057b710` | — | The demo knows theme names for styles it doesn't ship [C] |
| SMBLL "Dream", YoshiIsland "Mountain" | demo levels | Used by CrumblingTowerOfPeril and Sunrise Skies | **Missing from both packages** | Those sub-stages fall back to SMB [I]. These themes are newer than v5.22 |

**Can the demo engine load a v5.22 style folder?**
The demo only looks for `ThemeSettings.sfmb_theme` (an XOR-hidden path). It still has a ThemeVersion 1 loader (`FUN_005bd550`) and the "Neoarc's Json Encrypted" reader. [C]
So a v5.22 `ThemeSettings.json` would probably load once renamed or converted. [I]
The 2019 plain-text `.sprite` line format is probably not supported, so those files would need converting. [I]

---

## 5. Cut between versions, and unused data

### Present in 2019, gone from the demo (the code isn't in the binary) [C]

| Feature | What it was | Data left behind |
|---|---|---|
| Online stages | Browse, upload, comments, ratings, tags and moderator rating. Classes ServerRequest, StageMetaInfo, StageCommentInfo, GameStateWorldStage and others | `StageTag` sprite (also unused in 2019) |
| Registration / profile | GameStateRegisterUser (logs the computer name and MAC address through PCInfo), GameStateProfile ("ProfileMenu") | — |
| Avatar painter | GameStateAvatarPaint: a 16×16 pixel editor with 23 built-in templates (MarioSilhouette, Pictochat, CandyDog …) and AvatarPaint music | `UserAvatar.png`. The demo still draws avatars but can't edit them |
| Showcase mode | See section 3. It uploaded to `sfmb-bot.glitch.me` | — |
| Auto-updater | Updater/UpdaterV2/GameStateAppUpdate | AppUpdate music in v5.22 |
| Dev and old classes | **GameStatePreview** (a sprite viewer for Mario/Luigi/Toad forms and the object sheets), TrampolinMini (merged into Trampolin [I]), BlockObjectBase | — |

### Cut before both builds (names and data only)

| Item | Evidence | Status |
|---|---|---|
| **Challenge mode** | The demo's state table lists ChallengeMode and ChallengeSummary, but neither exe has the class. The demo has profile keys (ChallengeModeLife, Difficulty, DeathCount, SkippedCount …) and the strings "Back to challenge mode" and "Multiverse Challenger". The demo ships a `ChallengeMode` sprite; v5.22 data has Challenge Easy/Normal/Hard/Hell/Summary2 music. The demo's title button for it does nothing | A full-game feature compiled out of the demo [I]; the data exists [C] |
| ShowUserList, ManageDevice | Names in the demo's state table, with no class in either exe | Name only [C] |
| **Overworld map** | v5.22 sprites `WorldMapMario` and `WorldMapTileOverworld`; no code reference in either exe | Art only [C] |
| Statistics cards | v5.22 sprite `Statistic`: illustrated stat cards, some still sketches | Art only, unused [I] |

### Unused files (no name reference in either exe)

"Unused" means no string in either exe or the data names the file. Names built at runtime or hidden by XOR may be missed.

| File | Package | Notes |
|---|---|---|
| Sounds `CutScene`, `DieShort`, `DoorClose`, `LineUpStop` | demo | Not referenced in the demo. Only DoorClose appears in the 2019 exe [C] |
| Sprites `PeachFrog`, `PeachTanooki` | demo | Peach forms the SMB theme doesn't allow [C] |
| Sprite `StageTag` | demo and v5.22 | Left over from online stage tags [C] |
| Sprites `NPCSnowNight`, `E_Bobomb_Castle`, `E_Bobomb_Underground` | demo | Probably unused [I] |
| Sprite `MiniGame1` | demo | Belongs to the unreachable MiniGame (section 2) [I] |
| SMA4 `IceMario`/`IceLuigi`; MarioArcade `Paleta`, `EnemyModeTroll`; NSMBWii `E_Waffle`/`E_waffle`, `E_Wing` | v5.22 | Style sprites with no reference [C] |

Note: the v5.22 data packages are **newer than the 2019 exe**. For example, `DesignPalette` and `ThemeIcon@2x` are referenced only by demo code.
So check v5.22 files against both exes before calling them unused. [C]

---

## What this means for the "ultimate version"

- **Restore cheaply** (the code exists in the demo, so they only need a palette entry or a level):
  - Snow.
  - CloudItem.
  - CheepCheepFly.
  - River.
  - The Pumpkin and Santa helmets.
  - NyleLuigi (needs big-form art).
  - Shaun the Sheep in the costume roll.
  - HP mode as a visible option.
- **Restore from v5.22 code:**
  - Online stages (pointed at our own server).
  - Profile and the avatar painter.
  - Showcase.
  - GameStatePreview as a developer tool.
- **New work, with only data or names to go on:**
  - Challenge mode (the music and profile fields exist).
  - The overworld map (the sprites exist).
  - The MiniGame (one picture exists).
  - The ~30 editor-named objects with no code. The 33 newer-editor v5.22 levels show how some of them were used.
  - The Sonic, SML, GOOBERTOWN and MarioBros styles.
