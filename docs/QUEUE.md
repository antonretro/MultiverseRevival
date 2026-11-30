# Work queue: one thing at a time (Anthony, 2026-11-30)

Anthony: "do one thing at a time and then just make a list of all the things that we do".
Only the item marked **NOW** may build. Everything else waits, with its code kept on its branch / worktree.
When NOW lands (merged + play copy updated + Anthony told), the coordinator ticks it, moves it to Done and starts the next one.
Builds: only what the item needs (`cmake --build build -j 6 --target MultiverseRevival <its test>`), not every test target.

## Queue (top = next)
1. **NOW** Play-copy update: per-style HUD (B2), fix batch 2 (B5), enemy batch 1 (B3), menus group C, avatar "+" icons.
2. D13 menus group A: Credits, Stage select, Confirm dialog, Controls, Update, Server, What's New (`E:\mvr_d13menus-a`, built, testing).
3. D13 menus group B: Levels hub (`E:\mvr_d13menus-b`, code written).
4. D13 menus group D: Adventures, Worlds, world map panels (`E:\mvr_d13menus-d`, code written).
5. D7 editor first version (`E:\mvr_d7editor`, chasing a test crash).
6. Camera fall fix (pixel-shimmer session, `claude/...`).
7. Layering fixes: vines / pipes / Piranha order (`claude/layer-order`, `E:\mvr_goomba`, committed).
8. QA bug-hunt report over all 635 levels (`E:\mvr_qa_out2`), then fix batches.
9. B2/B9 HUD follow-up (decomp positions, banners).
10. Avatar creator + shared pixel painter redesign (d3-profile session, plan first).
11. D1b main.cpp split into screen classes (after all D13 groups).
12. D15 UI themes: Classic brown / orange + theme picker + custom colours.
13. D4 / D5 / D6 stage intro, pause (ability cards), clear screen; D14 dialogue box.
14. A2 ability cards (triple jump, wall jump, slide, spin jump, ground pound as cards).
15. B5 changelog batches 3-5; B3 enemy batch 2; Bubble Flower to parity.
16. E19 better slopes; E18 big blocks; E17 gravity block / zones.
17. D19 Help / documentation.
18. E-styles: E12 Minecraft, E13 Gimmick!, E11 Wonder, E10 SMW packs; E9 community gallery.
19. E15 Lua mods; E16 MCP / AI toggle.
20. F3 our own default style + new hero.
21. D17 3DS + Wii U layouts; D18 Android layouts.
22. G release check, 1.0.

## Done
(the coordinator adds each landed item here with its date)
