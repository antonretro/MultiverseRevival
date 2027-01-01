# Stage tools for 2.0

## Try the mechanics

1. Place **Super Ball** from the item palette. Pick it up and tap Run to fire one diagonal shot at a time. It bounces off solid walls, lasts up to three seconds and collects ordinary coins. The powered player uses the style's Fire outfit.
2. Place **Sidestepper** from the enemy palette. The first stomp turns it around and speeds it up. A second stomp defeats it. The existing Angry Sun is in the same palette.
3. Select a pipe and raise **Bubble jet (tiles)** from zero. The stream pushes in the direction of the mouth for up to 32 tiles. Both sideways and vertical pipes work.
4. Place **ZoomArea** beside Camera Boundary. Adjust its width, height and zoom from 100% to 200%. The bottom center anchors the rectangle. When areas overlap, the first matching placement wins. Leaving the area eases the camera back to normal. The HUD stays at its usual size.
5. Use **Stage settings** to enable **Snowfall everywhere** or pick **Music** and the restart behavior. Existing Snow and BGM Area objects still work for local changes.

## Ability cards

- **Magnet Star** pulls ordinary coins within six tiles while a star is active. Key coins stay in place.
- **No Slide** turns off slope slides, wall slides and the associated wall jump, and belly slides. Selecting Slope Slide turns No Slide off.
- **Swim Expert** increases swimming speed and lets Up and Down steer vertically without repeated jump presses.

## Editing

Open **File > Pixel art and enemy templates**. Keys 1 through 6 select pen, eraser, fill, picker, line and box. Drag to preview a line or outline and release to commit one undo step. Use **R** to rotate clockwise, including non-square artwork. Tab cycles through 32 colors.

Use **File > Custom blocks** to assign a picture to one of eight block slots. To place the picture as scenery, choose **Pixel Art / Background**, set Picture and drag the object. Use Offset X and Offset Y for pixel placement. Layer, rotation, scale and opacity control how it sits against the level.

Custom enemy templates support **Fan burst** and **Ricochet** weapons. For a vertical transformation, choose Player above or Player below, enter a distance in pixels and set the target template. Existing sound choices remain available.

For **Find & Replace**, pick the destination brush first. Press **Ctrl+H** or open **Stage > Stage tools**. Enter the exact source palette name or numeric ID. Confirm the count to replace within the current area. The tool keeps the same category, preserves properties and skips unsupported placements such as paired ramps. Undo reverses the batch.

**File > Save to stage pack** creates or extends a pack. On reopening a saved level, a newer recovery copy in MyLevels/.AutoSave can be restored. Save to keep the restored edits.

## Map compatibility

Existing stages keep their original ability defaults and object numbers. New placements use IDs 2991, 3991 and 6991. Save stages using new features as .mmr and use this build to play them. Older game versions can lack the extensions.

With the game data folders supplied to the test executables, mvr_ability_tests exercises the mechanics and round-trips a sample stage. mvr_level_writer_tests checks save and reload. Run mvr_original_compat_tests against original data folders only, since it verifies export to the older formats.
