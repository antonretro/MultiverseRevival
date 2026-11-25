# Style fallbacks

Objects that draw with another style's art. Super Mario Maker rule: an object a style has no art for is not in that style - hidden from the palette and left out in play, but kept in the level file, so it comes back in a style that has it, and as soon as the style gets the missing picture. Tool: `tests/style_fallback_audit.cpp` (`build\mvr_style_fallback_audit docs\style_fallbacks.md <data folders> --table game/states/StyleUnsupported.cpp`).

| style | objects with another style's art | still shown |
|---|---|---|
| ASMB | 0 | 0 |
| CandyArcade | 0 | 0 |
| City | 0 | 0 |
| MarioArcade | 0 | 0 |
| MarioInKA | 0 | 0 |
| MegaSMM | 0 | 0 |
| NSMB | 0 | 0 |
| NSMBR | 0 | 0 |
| NSMBU | 0 | 0 |
| NSMBWii | 0 | 0 |
| SM64 | 35 | 0 |
| SMA4 | 0 | 0 |
| SMAS | 0 | 0 |
| SMB | 0 | 0 |
| SMB2 | 0 | 0 |
| SMB3 | 0 | 0 |
| SMBLL | 0 | 0 |
| SMBS | 0 | 0 |
| SMEW | 0 | 0 |
| SML1 | 41 | 0 |
| SML1GB | 41 | 0 |
| SML2 | 0 | 0 |
| SML2Color | 41 | 0 |
| SMO | 0 | 0 |
| SMW | 0 | 0 |
| WL2 | 0 | 0 |
| WarioLand | 0 | 0 |
| YoshiIsland | 0 | 0 |

Total: 158 (style, object) pairs; still shown with another style's art: 0.

## SM64

| type | object | art it would borrow | choice |
|---|---|---|---|
| 6005 | Boss Bridge | shared: MapObject.png | hidden (no art in this style) |
| 6017 | Spring | shared: MapObject.png | hidden (no art in this style) |
| 3043 | Galoomba | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3025 | Dry Bone | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3017 | Buzzy Beetle | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3018 | Spiny | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3026 | Fire Piranha Plant | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3020 | Muncher | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3015 | Hammer Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3029 | Boomerang Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3030 | Fire Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3023 | Sledge Bro | shared: Bullet.png | hidden (no art in this style) |
| 3077 | Heavy Boomerang Bro | shared: Bullet.png | hidden (no art in this style) |
| 3078 | Heavy Fire Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3079 | Heavy Ice Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3016 | Lakitu | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3007 | Podoboo | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3024 | Thwomp | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3011 | Cheep Cheep | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3012 | Red Cheep Cheep | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3010 | Blooper | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3021 | Chain Chomp | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3008 | Bowser | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3082 | Dry Bowser | shared: Bullet.png | hidden (no art in this style) |
| 6019 | Vine | shared: MapObject.png | hidden (no art in this style) |
| 6008 | Trampoline | shared: MapObject.png | hidden (no art in this style) |
| 3006 | Fire Bar | shared: Bullet.png | hidden (no art in this style) |
| 6022 | Sign | shared: MapObject.png | hidden (no art in this style) |
| 6021 | Start Point Sign | shared: MapObject.png | kept (a level needs it to be finished) |
| 6018 | Checkpoint | shared: MapObject.png | kept (a level needs it to be finished) |
| 6001 | Flagpole | shared: MapObject.png | kept (a level needs it to be finished) |
| 6029 | Goal Post | shared: MapObject.png | kept (a level needs it to be finished) |
| 6006 | Axe | shared: MapObject.png | kept (a level needs it to be finished) |
| 6007 | Princess | shared: MapObject.png | hidden (no art in this style) |
| 8002 | Cloud | shared: EnemyOverworld.png | hidden (no art in this style) |

## SML1

| type | object | art it would borrow | choice |
|---|---|---|---|
| 6005 | Boss Bridge | shared: MapObject.png | hidden (no art in this style) |
| 6017 | Spring | shared: MapObject.png | hidden (no art in this style) |
| 3001 | Goomba | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3043 | Galoomba | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3002 | Koopa | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3004 | Red Koopa | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3025 | Dry Bone | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3017 | Buzzy Beetle | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3018 | Spiny | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3003 | Piranha Plant | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3026 | Fire Piranha Plant | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3020 | Muncher | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3015 | Hammer Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3029 | Boomerang Bro | shared: Bullet.png | hidden (no art in this style) |
| 3030 | Fire Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3023 | Sledge Bro | shared: Bullet.png | hidden (no art in this style) |
| 3077 | Heavy Boomerang Bro | shared: Bullet.png | hidden (no art in this style) |
| 3078 | Heavy Fire Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3079 | Heavy Ice Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3016 | Lakitu | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3007 | Podoboo | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3024 | Thwomp | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3011 | Cheep Cheep | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3012 | Red Cheep Cheep | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3010 | Blooper | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3021 | Chain Chomp | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3008 | Bowser | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3082 | Dry Bowser | shared: Bullet.png | hidden (no art in this style) |
| 6019 | Vine | shared: MapObject.png | hidden (no art in this style) |
| 6008 | Trampoline | shared: MapObject.png | hidden (no art in this style) |
| 3006 | Fire Bar | shared: Bullet.png | hidden (no art in this style) |
| 1018 | Bill Blaster | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3019 | Bullet Bill | shared: EnemyOverworld.png | hidden (no art in this style) |
| 6022 | Sign | shared: MapObject.png | hidden (no art in this style) |
| 6021 | Start Point Sign | shared: MapObject.png | kept (a level needs it to be finished) |
| 6018 | Checkpoint | shared: MapObject.png | kept (a level needs it to be finished) |
| 6001 | Flagpole | shared: MapObject.png | kept (a level needs it to be finished) |
| 6029 | Goal Post | shared: MapObject.png | kept (a level needs it to be finished) |
| 6006 | Axe | shared: MapObject.png | kept (a level needs it to be finished) |
| 6007 | Princess | shared: MapObject.png | hidden (no art in this style) |
| 8002 | Cloud | shared: EnemyOverworld.png | hidden (no art in this style) |

## SML1GB

| type | object | art it would borrow | choice |
|---|---|---|---|
| 6005 | Boss Bridge | shared: MapObject.png | hidden (no art in this style) |
| 6017 | Spring | shared: MapObject.png | hidden (no art in this style) |
| 3001 | Goomba | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3043 | Galoomba | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3002 | Koopa | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3004 | Red Koopa | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3025 | Dry Bone | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3017 | Buzzy Beetle | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3018 | Spiny | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3003 | Piranha Plant | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3026 | Fire Piranha Plant | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3020 | Muncher | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3015 | Hammer Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3029 | Boomerang Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3030 | Fire Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3023 | Sledge Bro | shared: Bullet.png | hidden (no art in this style) |
| 3077 | Heavy Boomerang Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3078 | Heavy Fire Bro | shared: Bullet.png | hidden (no art in this style) |
| 3079 | Heavy Ice Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3016 | Lakitu | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3007 | Podoboo | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3024 | Thwomp | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3011 | Cheep Cheep | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3012 | Red Cheep Cheep | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3010 | Blooper | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3021 | Chain Chomp | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3008 | Bowser | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3082 | Dry Bowser | shared: Bullet.png | hidden (no art in this style) |
| 6019 | Vine | shared: MapObject.png | hidden (no art in this style) |
| 6008 | Trampoline | shared: MapObject.png | hidden (no art in this style) |
| 3006 | Fire Bar | shared: Bullet.png | hidden (no art in this style) |
| 1018 | Bill Blaster | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3019 | Bullet Bill | shared: EnemyOverworld.png | hidden (no art in this style) |
| 6022 | Sign | shared: MapObject.png | hidden (no art in this style) |
| 6021 | Start Point Sign | shared: MapObject.png | kept (a level needs it to be finished) |
| 6018 | Checkpoint | shared: MapObject.png | kept (a level needs it to be finished) |
| 6001 | Flagpole | shared: MapObject.png | kept (a level needs it to be finished) |
| 6029 | Goal Post | shared: MapObject.png | kept (a level needs it to be finished) |
| 6006 | Axe | shared: MapObject.png | kept (a level needs it to be finished) |
| 6007 | Princess | shared: MapObject.png | hidden (no art in this style) |
| 8002 | Cloud | shared: EnemyOverworld.png | hidden (no art in this style) |

## SML2Color

| type | object | art it would borrow | choice |
|---|---|---|---|
| 6005 | Boss Bridge | shared: MapObject.png | hidden (no art in this style) |
| 6017 | Spring | shared: MapObject.png | hidden (no art in this style) |
| 3001 | Goomba | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3043 | Galoomba | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3002 | Koopa | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3004 | Red Koopa | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3025 | Dry Bone | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3017 | Buzzy Beetle | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3018 | Spiny | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3003 | Piranha Plant | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3026 | Fire Piranha Plant | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3020 | Muncher | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3015 | Hammer Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3029 | Boomerang Bro | shared: Bullet.png | hidden (no art in this style) |
| 3030 | Fire Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3023 | Sledge Bro | shared: Bullet.png | hidden (no art in this style) |
| 3077 | Heavy Boomerang Bro | shared: EnemyOverworld.png | hidden (no art in this style) |
| 3078 | Heavy Fire Bro
## Rules (ours)

- **Own art.** A picture is a style's own when it comes from `StyleCatalog::familyDirs`: the style's GameThemes folder
  in any data folder, the E add-ons merged into it, its BaseTheme's folder, and SMB's shared `Resources/Sprite` for SMB
  and the styles made on SMB's sprites (City, MegaSMM, SMBLL, SMO from the original releases, and ASMB: the real 25th
  Anniversary SMB keeps SMB1's enemy and item sprites, only the ? blocks changed). SM64, SML2Color, SML1 and SML1GB name
  SMB as BaseTheme but only own what their folders hold.
- **Hidden, not deleted.** An object whose borrowed pictures are not in the style is left out of the editor palette
  (`StyleRules::addNoArt`) and out of the open level (`LevelViewerStyleHide.cpp`). It stays in the level file (save,
  undo, sub-stages), so switching the level to a style that has it brings it back.
- **Art added later shows up by itself.** The table (`game/states/StyleUnsupported.cpp`) lists the pictures each hidden
  object needs (for example SM64 3043 Galoomba needs an `Enemy` picture). When the style's folder gets one, the object is
  in the style again, with no code change. Rerun the audit with `--table` to refresh the list after big art changes.
- **Kept on purpose** (a level needs them to start, be finished or be traversed): pipes, goal flag / goal post / goal
  box, axe, checkpoint, start sign, doors, keys, warps. They keep their borrowed art and are listed as "kept".
- **Check.** `tools\ship.ps1 -ReleaseCheck` runs the audit and fails if any style still shows an object with another
  style's art.

## Themes: each style lists only the themes it has

- A style's themes come from its data: its ThemeDefinitions, or its Tile<Name> pictures for older styles, merged over
  every version of the style. A new or user-made theme in a style's folder appears with no code change.
- A level whose theme the style lacks is drawn with a theme the style has. For standard names (Overworld, Underground,
  Autumn, Sky, ...): the list in `data/ours/theme_fallbacks.json` (for example Autumn -> Forest -> Overworld). For any
  other name (custom or style-only themes such as NSMB's ToadHouse1): the style's DefaultTheme, its first classic theme.
  Never another style's art.
- The level keeps its own theme name: Autumn in SMW, then a style without Autumn (shows its fallback), then SMB3 shows
  Autumn again. Test: `mvr_theme_fallback_tests` (also opens every level in a made-up one-theme style).
