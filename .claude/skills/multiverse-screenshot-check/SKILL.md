---
name: multiverse-screenshot-check
description: Screenshot the running Multiverse Revival game (title, editor, play) without stealing focus, or snapshot every level, then look at the image. Use to verify any visible change.
---

# Screenshot check

Live window (PrintWindow, keys posted with PostMessage so focus isn't needed): `recovery/tools/shot.ps1`.
```
$repo="C:\Users\Anthony\Documents\Projects\Game-Development\MultiverseRevival"; $out="<scratchpad>"
$a="$env:USERPROFILE\Downloads\SFMB-DEMO2.1 $repo\recovery\data\v5.22"
& "$repo\recovery\tools\shot.ps1" -Exe "$repo\build\MultiverseRevival.exe" -Out "$out\title.png" -ArgList $a -Keys "0D"
& "$repo\recovery\tools\shot.ps1" -Exe "$repo\build\MultiverseRevival.exe" -Out "$out\editor.png" -ArgList "$a --editor"
& "$repo\recovery\tools\shot.ps1" -Exe "$repo\build\MultiverseRevival.exe" -Out "$out\play.png" -ArgList $a -Keys "0D|0D|27" -After 4
```
`-Keys`: hex virtual-key codes split by `|` (0D Enter, 1B Esc, 25-28 arrows, 5A Z, 74 F5). `-Wait` before keys, `-After` before the shot.
Title: Enter shows the menu; Enter again = NEW GAME (intro, then play). Then Read the PNG.

All levels: `build\MultiverseRevival.exe <dirs> --snapshot <dir> [--pan px]` writes NNN.bmp + NNN_b.bmp (416x240 world only,
no HUD) and index.txt (level per line). Pick the levels to view from index.txt; don't open hundreds.

Screens contain original art: keep them in the scratchpad / notes folder, never in git.
