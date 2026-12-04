# Contributing to Multiverse Revival

Thanks for helping! Multiverse Revival rebuilds neoarc's **Mario Multiverse** in clean C++ (SDL2) for PC, Android, 3DS, Wii U and Wii.
It is run by AntonRetro, with neoarc's OK.

## Set up (once)
1. Build the game: see "Build it yourself" in [README.md](README.md).
2. Download the **Graphics Pack** (`MultiverseRevival.pak`, a zip on Google Drive): https://drive.google.com/file/d/1yDMqE9YnEiktQAHmmdvgMUzJaWqYM5JR/view?usp=sharing (unzip it)
   and put it next to `build/MultiverseRevival.exe`.

## Make a change
1. Fork the repo and make a branch: `git checkout -b fix/koopa-turns-at-walls`.
2. Keep it to **one fix or one feature** per pull request. Small is good.
3. Build, then run the tests (every `build/mvr_*tests` program). They must pass.
4. **Show it working:** add an in-game screenshot (or short clip) to the pull request. A change without proof isn't merged.
5. Open the pull request and say what you changed and why.

## Rules
- **No game data in the repo.** Never commit Nintendo-based sprites, music, sounds, neoarc's themes or levels, ROMs, exes or
  decompiled code. Those live in the Graphics Pack only. Your own original art is fine: say so in the PR.
- **Match the original first.** Physics and behaviour follow Mario Multiverse Demo 2.1. Changes to how it plays go behind an option.
- Say where a number comes from in a comment (the original's value, or "ours" if it's new).
- Be kind. No personal info in issues or levels.

## Good first things to work on
Look at the issues labelled `good first issue`, or play a level and report anything that looks or plays different from Demo 2.1.
