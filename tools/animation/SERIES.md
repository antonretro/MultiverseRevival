# Multiverse Mayhem — series bible

An ongoing cartoon story told in short, clickbait-titled episodes, like *Animator vs. Animation*: every episode brings in
**one new character or gimmick**, crosses it over with the cast, keeps the running gags going, and ends on a hook the next
episode pays off. Made with the `mvanim` kit (see README.md) from Mario Multiverse's art, sound and music.

## The rules of the show
- **Title = the gimmick.** "Every time X does Y, Z happens" / "A ___ fell into Mario's world". The gimmick is visible in the
  first 3 seconds (cold open) and in the thumbnail.
- **Sound tells the story.** Hard music cuts, a game SFX on every joke, silence right before a punchline. No voices: reaction
  bubbles (`!`, `?!`, `...`) and short captions only.
- **Physical comedy beats text.** Falls, bonks, squashes, deaths with a 1-UP afterwards.
- **One new thing per episode.** New character, new rule, or a new world — never all three.
- **Every episode ends on a cliffhanger** + the end screen pointing at another episode.
- **Shorts:** each episode also gets a 9:16 cut under 58 s, built from the episode's markers.
- **Look:** polished, never cheap. Shared branding in `mvanim/cards.py` (game-style stripe logo, blurred end screen).

## Cast
| Character | Who they are | Running gags |
|---|---|---|
| Mario | The hero, cursed by whatever the episode's rule is | Overreacts; never wins cleanly |
| Luigi | Mario's brother | Never gets the power-up; wins by accident ("EZ"); "not invited to HD" |
| Toad | The friend | Dies first (pit, etc.), always has a 1-UP; laughs at Luigi |
| Gary the Goomba | Started as a nobody, keeps coming back | "Gary is about to have a bad day"; got the Multiverse Mushroom; swapped bodies with Mario |
| The Noob (ep03+) | A Roblox noob who fell through a crack in the multiverse | Never changes style (he's not from here); "OOF" then respawns; T-pose solves problems; Mario items don't work on him |

Our own character art lives in `art/` (the noob is a real 3D model rendered to pixels by `art/noob3d.py`, so he can turn around).

## Arc 1 — "The Multiverse Mushroom"
| # | Title | Gimmick / new thing | Ends on |
|---|---|---|---|
| 1 | Every Time Mario JUMPS, the GAME Changes! | Mario's jumps switch game styles | Gary eats the mushroom |
| 2 | Every Time GARY Jumps, Mario Gets WEIRDER! | Gary's hops transform Mario | Gary and Mario swap bodies |
| 3 | A Roblox NOOB Fell Into Mario's World! | The noob (SNES / SMW style): respawns, Roblox physics, T-pose | A portal pulls Mario into Roblox |
| 4 | *Idea:* Mario Fell Into ROBLOX! | Mario in a blocky obby world; now HE is the outsider | ? |
| 5 | *Idea:* Every Time the Noob Says "OOF"… | Each oof spawns another noob | ? |

Next-episode ideas to pick from: Sonic-style speed gimmick, "Mario can't touch the color RED", a Minecraft-style block world,
"Bowser joins the team", a tournament between styles (SMB1 Mario vs NSMBU Mario).
