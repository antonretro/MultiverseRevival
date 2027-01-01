# Frostcoil Foundry · 2.0 stage tools

[Full course](stage-tools/Frostcoil-Foundry.mmr) · [Boss practice](stage-tools/Frostcoil-Practice.mmr) · [Map generator](../tools/make_frostcoil.py) · [Regression test](../tests/enemy_template_editor_test.cpp)

Use **Boss practice** for a quick review. Pick up the dark orb just to the right, jump onto the striped left edge of the arena, and tap **Run** to fire. Wait for the orange owl to throw a hammer before your first hit if you want to see both attacks. Each hit deals 100 damage. After the first hit the owl takes flight and needs two more hits. Watch for **1/1** at the top of the screen, then head right to the flag.

| Brass · walking phase | Aurora · flying phase |
| --- | --- |
| ![Mario jumps onto the striped ledge facing Brass, the orange walking owl](stage-tools/brass.png) | ![Aurora flies above Mario with a ricochet shot to his left](stage-tools/aurora.png) |

## Run the maps

Both maps use **Super Mario World → Snow** from the separate Graphics Pack. The owl, drone, custom tiles and signs are embedded in each map. The gameplay screenshots show Mario in the Snow theme on Windows. Without the pack, [regenerate the maps with the built-in style](#regenerate-the-demo).

Copy both maps into **MyLevels** beside the executable. Use the level list to play, or **File → Open** in the editor. Save an editing copy under a new name. **F5** toggles playtest, **F6** tests from the start, and **Ctrl+Enter** starts at the cursor.

For a Windows review from the repository root, substitute your configured CMake build directory for `build`. Use the equivalent executable path on other platforms.

```powershell
cmake --build build --config Release --target MultiverseRevival mvr_enemy_template_editor_tests
$game = ".\build\MultiverseRevival.exe"
& $game --play-level ".\docs\stage-tools\Frostcoil-Practice.mmr"
& $game --play-level ".\docs\stage-tools\Frostcoil-Foundry.mmr"
& $game --editor-level ".\docs\stage-tools\Frostcoil-Foundry.mmr"
```

For a multi-configuration build the executables may be in `build/Release`. Run one command at a time. The practice map changes the starting position and title. The encounters, pictures, goal and settings are identical.

## Full course walkthrough

Start with six hearts. Use the movement, jump and run controls configured in the game. All distances below are in world pixels, with 16 pixels per tile.

| Stop | What to try | Expected result |
| --- | --- | --- |
| Frostcoil | Collect **Super Ball**, tap Run, then jump onto the upright pipe. | One shot at a time bounces for up to three seconds and collects ordinary coins. The five-tile jet lifts you through the arc. The camera eases to 125% while the HUD stays put. |
| No Slide | Stand on a ramp and hold Down. For comparison, enable Slope Slide in a copy and try again. Stomp the **Sidestepper** twice. | No slope slide. The first stomp reverses and accelerates the crab. The second defeats it. The blue snowflake ledge uses custom block 900. |
| Swim | Enter the pool. Hold Up, then Down without tapping Jump. Swim across the low pipe mouth. | Swim Expert lets you steer vertically. The horizontal jet pushes right for nine tiles. The water area requests the Underwater track. |
| Jump to arm | Jump beside the blue drone, then stay on the ground. | Scout turns into Flare, fires a three-shot fan and turns blue again. See [Jump to Arm](#jump-to-arm) to repeat the test. The camera zooms to 120%. |
| Boss | Cross the checkpoint, grab a fresh orb and enter the striped arena. | The camera reaches 135%. The Castle music area starts. Defeat the two-phase owl before trying the goal. A spare orb sits beyond the right ledge. |
| Magnet | Hit the block under the sign from below and catch the star. Go through the coin rows and watch for the diving sun. | Magnet Star pulls ordinary coins from within six tiles while the star lasts. Key coins stay put. The star can knock away the sun. The flag finishes the course when the objective is met. |

| Vertical jet and ZoomArea | No Slide |
| --- | --- |
| ![Mario rises above the pipe into an arc of coins](stage-tools/jet.png) | ![Mario reaches the snowflake blocks between two slopes under the Hold Down sign](stage-tools/slope.png) |
| **Swim Expert and horizontal jet** | **Jump to Arm** |
| ![Mario swims above the submerged pipe as bubbles travel to the right](stage-tools/pool.png) | ![Mario jumps higher than the drone, turning it gold](stage-tools/arm.png) |
| **Magnet Star** | **Stage Clear** |
| ![Coins curve down toward Mario as he walks beneath the rows](stage-tools/magnet.png) | ![Mario passes the flag and reaches the snowy castle with Stage Clear on screen](stage-tools/clear.png) |

### Jump to Arm

This optional encounter after the pool tests whether Mario's height can change an enemy's behavior. You can walk past the drone. Defeat the owl in the arena to complete the objective.

1. **Reset the drone.** Stand on the ground beside it for about 1.6 seconds. It should turn blue and stop firing. If it's already gold when you arrive, you may have triggered it while leaving the pool.
2. **Activate it.** Jump straight up beside the blue drone so Mario's feet rise above its base. It turns gold. You don't need to land on it or press an attack button.
3. **Watch the shots.** The gold drone fires three projectiles in a fan once per second while armed. Stay on the ground to reset it, or jump again to keep it armed.

| Scout · idle | Flare · firing |
| --- | --- |
| ![Mario stands beside the blue Scout under the Jump to Arm sign](stage-tools/scout.png) | ![The same drone is now gold and fires three orange shots at different angles](stage-tools/fan.png) |

### Check the audio

Audio cues resolve against installed assets. To check playback, enable sound, listen at the pool and arena boundaries, and compare **Sounds → Shoot sound** between the two owl templates.

## Inspect or change an enemy

Go to **File → Pixel art and enemy templates**. Open **Brass** and select **Transform**. Press **Fire** in the preview to simulate a hit. Use **Reset** to repeat it. The yellow rectangle marks the collision box. The sprite extends beyond it. To place a new instance, select the template in the enemy palette's **Custom** section.

![Brass with After certain HP, value 100, delay zero and target Aurora](stage-tools/transform.png)

| Template | Attack | Trigger |
| --- | --- | --- |
| Brass | Hammer every 3 seconds | 200 HP. At 100 HP or less, change to Aurora with zero delay. Both stomp actions use Damaged so a stomp can trigger the transition. |
| Aurora | Ricochet every second | Starts fresh with 150 HP. Patrols vertically over 51 pixels. Wait at least 20 ticks between damaging hits. |
| Scout | None | Player's feet more than 8 pixels above the drone's base. Changes to Flare on the next check. |
| Flare | Fan burst every second | Player's feet more than 16 pixels below the base for 96 consecutive checks. Changes back to Scout. |

![Aurora's Attack tab, showing Ricochet every second with 100 percent chance](stage-tools/attack.png)

The new height checks compare feet, regardless of horizontal distance while the enemy is active. The drone can arm as you leave the pool. Moving back across the threshold resets the delay. The implementation switches when the counter exceeds **Delay (ticks)**, so Flare's value of 95 takes 96 checks. The game runs at 60 ticks per second.

**Attack** sets the weapon, interval and chance per attempt. Zero seconds means a half-second interval. Choose **None** to disable the weapon. **Appearance** holds comma-separated picture IDs for each animation. Each owl has four movement frames and two throwing frames. Change **Picture delay** to adjust the frame rate.

The goal uses the existing **Defeat one enemy kind** rule for one Custom Enemy (3068). The drone has a solid top and resists ordinary attacks. The rule counts by type, so adding other defeatable custom enemies to an edited copy can satisfy the same objective.

## Check the editor

Open **Pixel art Brass1** in the same File menu dialog. It is a 60 × 44 frame. Try the changes below on a copy.

![Pixel art editor showing the editable Brass1 frame, tool strip, palette and color sliders](stage-tools/pixel-art.png)

- **Drawing** — Keys 1–6 select pen, eraser, fill, picker, line and outline box. Drag a line or box and change direction before releasing. Only the final shape should remain. Right-click erases. Use **Ctrl+Z** and **Ctrl+Y** to undo and redo.
- **Color and rotation** — `[` and `]` cycle the 32 colors. Tab switches between the canvas and RGBA sliders. **R** rotates clockwise. Check that the canvas becomes 44 × 60, then undo. **H** and **V** flip. Enter saves the picture into the open level. Save the level separately.
- **Custom blocks** — In **File → Custom blocks**, inspect **Frost** in slot 1 and **Plate** in slot 2. In the Blocks palette, choose slot 2 as the replacement brush. Press **Ctrl+H** or use **Stage → Stage tools → Find & Replace**. Enter `900`. Confirm six matches and check the blue ledge. One undo should restore it. Replacements stay in the current area and category. Paired slopes require manual placement.
- **Scenery** — Select a WinterPine decoration, drag it and adjust the pixel offsets, opacity, scale, rotation and layer. Check that the new position survives reopening the file. The lamps use animated pixel art. Glacier supplies a visible waterline even without a liquid sheet.
- **Stage settings** — Toggle **Snowfall everywhere** and inspect **Music** and **BGM after death**. Inspect the two **BGM Area** objects for local track overrides. ZoomArea supports 100–200% and uses a bottom-center anchor. Pipe **Bubble jet (tiles)** ranges from 0 (off) to 32.
- **Ability cards** — No Slide also disables wall sliding, its associated wall jump, and belly sliding. Selecting Slope Slide clears No Slide. Turn off Swim Expert or Magnet Star separately and compare the pool or coin run.
- **Recovery** — Save a disposable copy. Make a visible edit and allow a minute for autosave. Check **MyLevels/.AutoSave**. For a safe restore test, with the game closed place a newer edited copy there under the saved level's name. Reopen the saved level, choose **Restore**, check the edit and save. Choosing **Don't save** normally sets the autosave aside.
- **Packs** — Choose **File → Save to stage pack**, create a test pack, then add the practice map to the same pack. Check both entries and launch each one.

## Changes for maintainers

The 2.0 base already had slopes, Angry Sun, local Snow and BGM areas, music settings, custom blocks, enemy sound slots, recovery and stage-pack creation. The demo exercises these alongside the additions below.

| Area | Implementation |
| --- | --- |
| Gameplay | [LevelViewer](../game/states/LevelViewer.cpp) and [area objects](../game/states/LevelViewerObjects.cpp) implement Super Ball (2991), Sidestepper (3991), ZoomArea (6991), full-stage snow and pipe jets. Walker setup indexes the first matching placement by type and coordinates instead of rescanning the JSON for each walker. |
| Abilities | [AbilityFlag](../engine/assets/AbilityFlag.h) adds Magnet Star (0x40000), No Slide (0x80000) and Swim Expert (0x100000). The demo also enables the existing HP card. |
| Templates | [CustomEnemy](../game/objects/CustomEnemy.cpp) and [weapon dispatch](../game/states/LevelViewerCustomEnemy.cpp) append the two attacks and two vertical conditions. The editor preview uses native artwork dimensions independently of hitbox size. |
| Editor | [PixelArtEditor](../game/editor/PixelArtEditor.cpp) adds line, box, rotation and the expanded palette. [StageTools](../game/editor/StageTools.cpp) adds undoable replacement. Pixel Art / Background objects support fine offsets. Rebuilding a cleared menu resets its selection. |

### Regression checks

From the repository root, run the map test after building the target above. It loads the real placements and checks animation, weapon and sound events, damage, flight, both transformations and the exact delay boundary. Set the optional screenshot directory to capture the three editor views.

```powershell
$env:MVR_SHOT_DIR = "$PWD/build/frostcoil-shots"
.\build\mvr_enemy_template_editor_tests.exe --frostcoil docs/stage-tools/Frostcoil-Foundry.mmr data/ours
$env:MVR_SHOT_DIR = $null
```

The Windows check also ran the gameplay, item, ability, batch 2, slope, editor, tools, painter, enemy template, pack maker, writer and original-format suites. The writer checked 654 save/load cases with 94 byte-exact re-encodes. The original-format check used 631 original stages. Counts depend on the installed data. It compares normalized fields on both loads because older files use a different name for one Loop Handler field.

For a manual compatibility check, open a legacy map, save a separate copy and compare its objects, sub-stages and ability settings after reopening. Existing IDs and defaults stay unchanged. Save new stages as `.mmr`. Earlier builds do not implement these extensions.

### Regenerate the demo

Python 3 with the `msgpack` package is only needed to rebuild the two small map files. For a repository-only test, append `--stickman` to either command and choose a separate output filename. This selects Stickman Overworld and keeps all encounters and abilities. The generator produces the pictures from pixel patterns, with no external graphics or music embedded.

```sh
python tools/make_frostcoil.py docs/stage-tools/Frostcoil-Foundry.mmr
python tools/make_frostcoil.py docs/stage-tools/Frostcoil-Practice.mmr --practice
```
