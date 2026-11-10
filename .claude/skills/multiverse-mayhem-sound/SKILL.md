---
name: multiverse-mayhem-sound
description: Sound for Multiverse Mayhem — sort sound packs Anthony downloaded into character voice sets, wire voice lines, voice blips, style-matched sound effects, death jingles, music, loudness. Use when he says he downloaded sounds/voices, wants SMG4-style voices, a sound is wrong ("generic death sound", "you can hear him off screen"), or asks about music.
---

# Multiverse Mayhem sound

## Rules
- **Never download sounds for him** (soundboards/rip sites are untrusted; Nintendo/Roblox audio is copyrighted). He downloads;
  you sort. Skip other YouTubers' own edited clips (e.g. SMG4's) and anything with swearing.
- Downloaded files land in `C:\Users\Anthony\Downloads` — copy them into the library `tools/animation/art/source/sounds/`
  (git-ignored) and the voice lines into `tools/animation/art/sfx/voices/<Who>/<line>.mp3` (git-ignored; numbered takes
  `yahoo2.mp3` rotate). Lines used by bubbles: huh, wahoo, nooo, laugh, mamamia, scream, ouch, yahoo, oof, hi, letsgo
  (map in `core.BUBBLE_VOICE`). Characters so far: Mario, Luigi, Toad, Bowser, Wario.
- **Signature sets:** a few lines per character that repeat until they're catchphrases.
- Bubbles speak with the speaker's **real clip that best fits the line** (`core.best_clip`); no fitting clip =
  silent. **No synthesized blips** (Anthony: no weird beeps and boops). Goomba/Koopa voices: when Anthony finds them.
  Mario turned into Wario talks like Wario.
- **No voice from off-screen characters** (checked at mix time); `ep.emote(..., offscreen=True)` only for a surprise shout.
- **Never cut a voice line off:** renders last until the last heard line ends (`render.full_length`); keep the bubble up
  for the whole clip.
- **React out loud:** grows huge -> wahoo, hit -> ouch (every other hit if fast), shrunk/beaten -> MAMA MIA. No silent big moments.
- `ep.sfx` follows the style on screen; deaths use `ep.death(t)` (the style's own BGM Death/Die, else its Die sound).
- Every render is loudness-normalised to -14 LUFS.
- Hotel Mario voices/music were extracted by the HotelMario-Decomp project (`extracted_audio`, git-ignored) — copy chosen
  clips into the library when needed.

## Enemy voices
`art/source/sounds/packs/` (Anthony's downloads, extracted per pack). Goomba = Super Mario Party clips (unnamed,
sorted by sound shape - best guesses, swap any that sound wrong) + one Mario & Sonic clip; Koopa = Mario Power
Tennis Koopa Troopa (named by moment: Damage -> ouch, PointGet -> wahoo, PointLose -> nooo, Provoke -> laugh...).
Each enemy type speaks with its own set (`emote` picks Goomba / Koopa / Bobomb / Bowser by species). King Bob-omb
(Mario Golf) is in the library unsorted; Bob-omb sfx (Wonder): BobombExplode, BobombFuse, BobombLight, BobombLand.

## Roblox sounds
`art/source/sounds/roblox/` (Anthony's downloads). Noob voice: oof (the real Roblox death), hi, huh, scream, nooo.
Roblox style sounds in `art/themes/Roblox/Sound/` (JumpBig/JumpSmall = classic jump, CheckPoint = spawn, Die = OOF,
Win, Eat, Drink, GravityCoil). `actor.sound_theme = 'Roblox'` keeps a Roblox character's sounds in any world; a
visitor keeps his own (`mario.sound_theme = 'SMB'` in Roblox). Our own styles' sounds win over the game's.

## Clips must say what the bubble says
A reaction bubble ('?', '!') needs a SHORT matching clip (under ~1.5 s). A long sentence is not a reaction (the
4.2 s "Nice of the princess to invite us over for a picnic, eh Luigi?" was once Luigi's 'huh'). Check lengths in
SOUNDS.md before filing a clip; `voice_too_long` catches bubbles shorter than their clip.

## The catalog
`tools/animation/SOUNDS.md` lists every voice line (who, line, file, length, which download it came from, bubble texts,
videos), every download (what it is / assigned to / unused) and every game sound per video. It's generated: run
`python -I tools/animation/sound_catalog.py` after ANY sound change or new video, and describe cryptic downloads in its
`NOTES` dict. Check it first before saying a sound doesn't exist.

## Sorting a new batch
List new audio in Downloads (newer than the last batch), check durations of unclear ones (`ffprobe`), map each clip to
character + line, copy, print the per-character set, then check which lines episodes still miss
(`ep.missing_voices`, printed on render). Re-render after, with enough disk space. Then refresh the catalog.
