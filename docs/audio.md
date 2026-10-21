# Audio

Code: `engine/audio/Audio.*` (SDL_mixer 2.8.0, built-in WAV / stb_vorbis OGG / minimp3 MP3 decoders) and
`engine/audio/SoundLibrary.*` (lookup + `.bgm` parsing, no device needed). Tests: `build/mvr_audio_tests [data folders]`.
No audio files are in git; they come from the data folders (Demo 2.1 and v7.8 both ship `Resources/Sound` + `Resources/BGM`;
v7.8 adds per-style `GameThemes/<Style>/Sound` and `BGM`; the 2019 package has none).

## How the original does it (v7.8 decomp, `recovery/export/Mario78`)

- `FModManager` (@0053fc80) on FMOD Ex. Channel 0 is the BGM; effects go on the others. [C]
- `FUN_00541240(name)` plays an effect; `FUN_00540950` loads a sound or BGM by name. [C]
- `.bgm` = `BGMInfo` (`LoopBegin`, `LoopEnd`, ints). `FUN_00540950` replaces the extension with `.bgm` and calls
  `FMOD::Sound::setLoopPoints(LoopBegin, 1, LoopEnd, 1)`: time unit 1 = `FMOD_TIMEUNIT_MS`, so **milliseconds**. The call is
  skipped when `LoopEnd` is 0 (then the whole file loops). [C]
- `GameStatePause::vfunction3` plays `Pause` and calls `Channel::setPaused` on the BGM channel (`FUN_00541200`). [C]
- `Game::vfunction12` preloads BGM (Underground, UnderWater, Castle, Starman, LevelComplete, HurryUp, GameOver, Ending,
  CastleComplete, Giant, PSwitch, GhostHouse, AirShip, Snow, Athletic, HitGoalBox, HitGoalPost, StageList, CharacterSelect);
  `Game::vfunction13` preloads the effects. [C]
- ThemeSettings `ThemeDefinition[].BGM` names a theme's track (e.g. SMB3 has "Castle", "OverworldDark"); empty is the norm. [C key]
  Empty = the theme name. [I]

## Ours

- Lookup per stage, for every data folder (the level's own first): `GameThemes/<Style>/<Sound|BGM>`, its `BaseTheme`'s, `SMB`'s,
  then every folder's shared `Resources/<Sound|BGM>`. Same order as the sprites. Names match without case
  (styles spell `UnderWater` / `Underwater`). Effects try `.wav .ogg .mp3`; music `.ogg .mp3 .wav`. [I]
- Music is decoded whole and looped in our own mixer hook, sample-exact at the `.bgm` points (checked on real data:
  SMB3 Overworld 29021 ms -> 3460 ms). Jingles play once.
- Volumes: Options "BGM" / "S.E" (config `VolumeBGM` / `VolumeSE`, 0..100; 0 = off), applied at start and on change.
- The same effect again cuts off its previous play instead of stacking. [I]

## Sound map

C = name and caller seen in the v7.8 decomp; N = name confirmed (file / preload list), call point inferred; I = inferred.

| Event (our code) | Sound | Status |
|---|---|---|
| Jump (small / big) | `JumpSmall` / `JumpBig` | C (ControllableObject::vfunction54); size test I |
| Swim stroke | `SwimJump` | C (same function) |
| Stomp | `Pressed` | C (Goomba / Turtle / ... vfunction53, the stomped handler) |
| Kick a shell | `Kicked` | C name (EnemyObjectBase::vfunction54); split from stomp I |
| Enemy knocked out (fireball, shell, block) | `Kicked` | C (Goomba::vfunction54) |
| Fireball hits a fireproof enemy | `HitBlock` | N (FireBall::vfunction62) |
| Block bump | `HitBlock` | N |
| Brick breaks | `BreakBlock` | C (ControllableObject::vfunction77) |
| Coin from a block | `Coin` | C (EffectCoin::vfunction38) |
| Item rises from a block | `ItemPop` | C (ItemObjectBase::vfunction38) |
| Mushroom / Fire Flower taken | `PowerUp` | C (ControllableObject::vfunction169) |
| 1-UP mushroom, 100 coins | `1UP` | I (file exists; not a plain string in v7.8) |
| Hurt, shrink | `PowerDown` | C (ControllableObject::vfunction269) |
| Fire Mario throws | `ThrowFireball` | N (FireBrothers + preload) |
| Pipe entered | `PipeEnter` | C (GameStateEnterPipe::vfunction3) |
| Checkpoint touched | `CheckPoint` | N (CheckPointFlag::vfunction38) |
| Flagpole touched | `FlagDown` | N |
| Pause opens | `Pause` | C (GameStatePause::vfunction3) |
| Menu focus moves / button pressed | `MenuTok` / `MenuTak` | C (UIContainer / UIButton) |

| Music | Track | Status |
|---|---|---|
| Stage | ThemeDefinition `BGM`, else the theme name | C key, I fallback |
| Star | `Starman` (loops while star time lasts) | N |
| 100 time left | `HurryUp` once, then the stage track again | N name; 100 and "restart after" I |
| Death | `Death` once | I (file name) |
| On the flagpole | silence | I |
| Flag / goal walk | `LevelComplete` once | C (GameStateFlagDown::vfunction4) |
| Game over banner | `GameOver` once | C (GameStateGameOver::vfunction3) |
| Title (+ options from the title) | `Title` | C (GameStateTitle::vfunction3) |
| Stage select | `StageList` | C (GameStateWorldStage::vfunction3) |
| Credits | `CreditsMenu` | C (GameStateCredits::vfunction3) |
| Stage intro card | silence | I |
| Editor | silence while editing, stage music while play-testing | I (v7.8 has no editor track) |
| Pause / its options / restart question | stage music paused | C |

## BGM Area (EventObject 6050)

`game/objects/BgmArea.*`: while Mario's centre is inside the area (x ± Width·8, Height·16 up), its `BGM` replaces the stage
track; leaving gives the stage track back, with no fade (v7.8 BgmArea vf38 @ 0x00463a70, C). `"Name"` is a track of the
stage's style, `"Style:Name[:flag]"` that style's track (C; the third part is ignored). P-switch, Starman and Giant music
win over it (selector FUN_005b4890, C). Demo 2.1's `WholeStage` flag makes the area the whole stage (key C, meaning I).

## Not done

- AvatarPaint / Challenge / Profile tracks: those screens are not rebuilt.
- Demo 2.1 MIDI music blocks with `Resources/Soundfont/default.SF2`: the pitch, length and General MIDI program are the
  original's, but the sound comes from our own small synth (`engine/audio/NoteSynth.*`, `Audio::playNote`), not the sound
  font (SDL_mixer MIDI is off). See `game/objects/NoteBlock.h`.
- Falling in a pit cuts the `Death` jingle at once (the play state reports the death on the same frame).
- Combo1..7 (stomp chains), Score, Clock, door, Yoshi, helmet, shoe, P-switch sounds: those objects are not rebuilt yet.
