# Per-style music and sound: the format (Stickman audio)

Status labels: [C] confirmed from code/data, [I] inferred.

## Where a style's own audio lives

```
Resources/GameThemes/<Style>/BGM/<Name>.ogg     music (+ optional <Name>.bgm loop file)
Resources/GameThemes/<Style>/Sound/<Name>.wav   sound effects
```

- Original Demo 2.1 (Mario.exe v8.3): the resource-folder builder FUN_0055c850 area (decomp `_global.c` ~257440)
  formats `%s\Resources\%s` for the SMB style and `%s\Resources\GameThemes\%s\%s` (string at 0x00c11bac) for any
  other style, with the sub-folder name ("Sound", "BGM"). Resource keys `BGM_%s_%s` / `Sound_%s_%s` (style + name,
  FUN_006047a0 area ~386746) vs `BGM_%s` / `Sound_%s` for the shared set. [C strings, I exact call flow]
- Later originals ship exactly this layout: v7.25 GameThemes/SMB3/{BGM,Sound,Soundfont}, v7.8 GameThemes/NSMB/{BGM,Sound}.
  v7.25 SMB3/Sound holds only 35 of the ~140 shared names, so a missing name falls back to the shared
  Resources/Sound (or BGM). [C data, I fallback in Demo 2.1]
- Revival: `SoundLibrary::styleDirs(roots, style, base, "Sound"|"BGM")` (engine/audio/SoundLibrary.cpp) searches, per data
  folder, GameThemes/<Style>/<sub>, then BaseTheme's, then SMB's, then shared Resources/<sub>; first hit wins, names
  match without case, extensions .wav/.ogg/.mp3 (SE) and .ogg/.mp3/.wav (BGM). Set in LevelViewer::setupLevel. [C]
  -> NO C++ change is needed: dropping files into data/ours/Resources/GameThemes/Stickman/{BGM,Sound} is enough.
- Backward compatibility: only new folders are added; ThemeSettings.sfmb_theme is untouched, so the style still loads in
  Demo 2.1 (which reads the same folders or ignores them).

## Formats (copied from the shipped originals)

- BGM: Ogg Vorbis, stereo (originals 48 kHz; any rate works). Loop file `<Name>.bgm` beside it, JSON
  `{ "LoopBegin": ms, "LoopEnd": ms }`, milliseconds, passed to FMOD setLoopPoints (FMOD_TIMEUNIT_MS); LoopEnd 0 =
  whole file loops [C, SoundLibrary.h comment / v7.8 FUN_00540950]. Without a .bgm the whole file loops.
  Revival also reads Ogg LOOPSTART / LOOPLENGTH comments (samples); we write both, sidecar wins.
- Jingles are BGM files played with loop = false.
- Sound: PCM WAV 16-bit (originals mostly 32 kHz mono, some 48 kHz stereo).
- Which BGM a theme plays: ThemeDefinition "BGM", empty = the theme's Name (engine/assets/Theme.cpp:241). Stickman themes:
  Overworld, Underground, Castle, Underwater (BGM ""), so the files are named after those.

## Event -> file name

| Event | Kind | File | Source in Revival |
|---|---|---|---|
| Overworld / Underground / Castle / Underwater (theme BGM) | BGM loop | Overworld, Underground, Castle, Underwater | theme name |
| Other themes if added (Sky/SkyLand, Airship, GhostHouse, Desert, Snow, Athletic, Beach, Tower, Boss...) | BGM loop | same as theme / fallbacks in SoundLibrary::bgmFallbacks | |
| Star | BGM loop | Starman | LevelViewer.cpp:3707 |
| P-switch | BGM | PSwitch | |
| Hurry up (100 s left) | BGM once, then stage BGM | HurryUp | LevelViewer.cpp:3662 |
| Flag pole / course clear | BGM once | LevelComplete | LevelViewer.cpp:3698 |
| Goal post / goal box / orb | BGM once | HitGoalPost, HitGoalBox, HitGoalOrb | LevelViewerBatch2.cpp:271 |
| Castle clear | BGM once | CastleComplete | |
| Game over | BGM once | GameOver | |
| Death | **SE** | Die (Sound/Die.wav; GameStateDie stops BGM then SE "Die") | LevelViewer.cpp:1230 |
| Jump small / big / swim / spin | SE | JumpSmall, JumpBig, SwimJump, JumpSpin | LevelViewer.cpp:3599 |
| Stomp | SE | Pressed (player stomp), Stomp (some gizmos) | |
| Kick shell | SE | Kicked | |
| Coin | SE | Coin | |
| Power-up appears / item out of block | SE | ItemPop | |
| Power-up get | SE | PowerUp (PowerUpMega, PowerUpWeird for those forms) | |
| Shrink / damage | SE | PowerDown | |
| 1-UP | SE | 1UP | |
| Pipe enter / exit | SE | PipeEnter | LevelViewer.cpp:1807 |
| Fireball | SE | ThrowFireball | |
| Bump block | SE | HitBlock | |
| Break block | SE | BreakBlock | |
| Vine | SE | Vine | |
| Pause / text / menu | SE | Pause, Text, MenuTak, MenuTok | |
| Checkpoint, door, key, cannon, bowser... | SE | CheckPoint, DoorOpen, DoorClose, Cannon, ... (full list = Demo Resources/Sound) | |

## Our files

Sources and scripts: E:\mvr_c\stickman-audio\src. Renders: E:\mvr_c\stickman-audio\out\GameThemes\Stickman\{BGM,Sound}
(drop-in copy of the folder tree). Music: 32 kHz stereo Ogg q6, loop points in whole ms (bar lengths chosen so every
loop point is an exact sample), -15 LUFS integrated, true peak <= -1 dBTP. SFX: 32 kHz mono 16-bit WAV, peak -1 dBFS.

## Shipped set (batch 1 + 2)

BGM loops (with .bgm): Overworld, Underground, Castle, Underwater, Starman, PSwitch.
BGM one-shots: LevelComplete, HitGoalPost, HitGoalBox, HitGoalOrb, CastleComplete, GameOver, HurryUp.
Sound: JumpSmall, JumpBig, Pressed, Stomp, Coin, PowerUp, 1UP, PipeEnter, Die, ItemPop, PowerDown, Kicked, HitBlock,
BreakBlock, ThrowFireball, Vine, SwimJump, JumpSpin, Pause, CheckPoint, DoorOpen, DoorClose, Cannon, FlagDown, Clock.
Anything else falls back to the shared Resources/Sound and BGM (Revival: SoundLibrary::styleDirs; original: inferred).
Total size 7.4 MB.
