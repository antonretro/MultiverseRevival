# The in-level view (what the original shows) and what Revival does

Labels: [C] read from the Demo 2.1 decomp (`recovery/export/MarioDemo21`), [I] inferred, ours = not in the original.

## The original's play view [C]

| What | Where | Value |
|---|---|---|
| Logical screen | `FUN_00543790` (main window init) stores `scene+0x1c4 = 0x1a0`, `scene+0x1c8 = 0xf0`; the Shift-resize handler in `FUN_00698630` (WM 0x232) stores the same two numbers again | **416 x 240** world pixels |
| Window size | `FUN_00543790`: `AdjustWindowRect(416 * z, 240 * z)` with `z = GameConfig+0x6c` | the window is 416x240 times `ZoomFactor` (default **3** = 1248x720; the config loader's default `local_b18 = 3`) |
| Camera view rectangle | `FUN_0059f5c0` (camera `+0x14/+0x18/+0x1c/+0x20` = x0, y0, x1, y1) | `x1 = x0 + 416 / zoom`, `y1 = y0 + 240 / zoom`, `zoom = stage+0x424` (1.0 = `DAT_00c32638` when there is no stage). With camera mode `+0x50 == 1` the constants `DAT_00c32968 = 416.0` / `DAT_00c32948 = 240.0` are used instead |
| Scaling | the window is simply 416x240 times an integer; resizing keeps the view at 416x240 (the Shift-resize handler re-asserts it) | so a bigger window = the same world area, bigger |
| Follow start | `FUN_005c9430` | `camX = px - W/2` (CanGoBack off: `px - 48`, `DAT_00c328a8`), `camY = py - H/2`, clamp |
| Per-frame follow | `FUN_0059eaa0` | X dead zone: centre = camera x + W * 0.5 (`DAT_00c325e4`) +- W * 0.0625 (`DAT_00c32584`; 26 px at 416); Y the same with H (15 px); ease 0.125 a frame; the full rules (caps, CanGoBack/CanGoDown, auto-scroll) are in `game/states/StageCamera.h` |
| Clamp | `FUN_0059f400` | X in [left bound, right bound - W], Y in [top bound, bottom bound - H] (level bottom has 16 px of margin: `levelH - 16 - H`) |
| Aspect option | `AspectRatio` config key (v7.8+); the editor hotkey path in `FUN_00620580` sets `scene+0x1c4 = (h / 9) * 16` (integer: 240 / 9 = 26, * 16 = **416**), so even the 16:9 option leaves the view at 416x240 | no wider view in the original |

So the original always shows **416 x 240 world pixels** (26 x 15 tiles of 16 px), whatever the window size.

## What Revival did before this change

`Options > View` default "Fill": the whole-number scale was `floor(min(w/416, h/240))` and the rest of the window became extra world: 1080p gave 480x270, 900p gave 533x300, 1366x768 gave 455x256. That is 13-28 % more world than the original ("the original is more zoomed in").

## What Revival does now (ours)

* **Fill (default) = the original's world height.** The view is always exactly 240 rows tall at zoom 100 and is scaled by `outH / 240` (fractional, e.g. 4.5x at 1080p, 3x at 720p) so it fills the window. Only the width follows the aspect ratio: 416 at 1.73:1 or narrower (bars above and below, scaled by `outW / 416`), 426 at 16:9, 568 at 2560x1080, capped at 960. The world target is still drawn at a whole number of real pixels per game pixel and only the last step is linear (sharp-bilinear), so Retro stays crisp.
* **Original** (View option) is unchanged: exactly 416x240, whole-number scale, bars.
* **Large** is unchanged (extra world, 360 tall).
* **Horizontal camera (deliberate exception to 1:1 parity, approved by Anthony 2026-12-07)**: both camera modes scroll horizontally with our look-ahead (Mario behind the middle, 12 % of the width ahead of him in his running direction; it builds as he runs and holds when he stops), not the original's trailing dead zone, which kept him close to the edge he runs at with almost no view ahead. The vertical follow of each mode is unchanged (Original keeps the decomp's). Pinned by `cameraLookAhead()` in `tests/physics_test.cpp`; listed in `docs/AUDIT.md`.
* **3DS**: the 400x240 top screen shows the 416x240 view 1:1 with 8 px cropped each side (as before, same as Original there); the new Fill and the Zoom slider are not on the 3DS.
* **Zoom slider** (`Options > Display > Zoom`, config `ZoomPercent`, 50..200, default 100 labelled "Original", reset arrow): the in-level view as a percentage of the original's. 200 shows half the world (120 rows), 50 shows twice (480). Applies to play and the editor's play-test, never to the editor's edit view (that keeps its own zoom). Stored as a plain number, never remapped.
* **Camera**: Options > Camera now defaults to **Original** (the decomp's vertical follow + dead zone above; horizontally our look-ahead, see the exception above). Configs older than `ConfigVersion 3` are moved to Original once; the option still switches back to Revival.
* The camera, backgrounds, HUD, level edges and culling already read `screenLayout().worldW/worldH`, so they follow the view; the HUD is locked to the original's pixel size and sits inside the safe inset.

## Still needs a real original capture

The numbers above come from the decomp, not from a screenshot of the original exe (it cannot be run here). Compare a real Demo 2.1 capture at 1248x720 against the Revival Fill shot at 1280x720 (426 vs 416 wide is the only difference).
