# Revival roadmap features — first playable implementation

These implement ideas listed in neoarc's roadmap. They are **Revival additions**,
not recovered original implementations or a claim of original-game parity.

Press **F6** from the title, Levels, gameplay, pause, or the non-playtesting editor.
The workshop pauses gameplay while open. **1–4** select pages; **Esc** closes it.

## World maps

The Worlds page supports a saved local node/path map with SMB1, SMB3 and SMW color
presets. These are basic visual presets, not full replicas of their overworlds.
Press E to edit, A to add a node, Tab to select a node, arrows to move it, brackets
to choose a stage, and Enter to assign it. C selects the first endpoint, then Tab
and C connect it to another node. Delete removes a node. F2 changes the preset;
S saves. SMB1 automatically connects newly added nodes.

In Play mode arrows follow unlocked connected paths; Enter starts the selected
stage. Clearing it marks the node complete, saves progress, and unlocks adjacent
nodes. Nodes refer to local level paths, so moved/deleted levels must be reassigned.
The single current world is stored in SDL's per-user MultiverseRevival preferences
folder as world.json. Multiple worlds, secret-exit paths, terrain painting,
world-specific art/music and world-file import/export remain future work.

## Ghost runs

G toggles local ghost recording. Restart the stage after enabling it. Successful
goal runs replace the best recording only when faster. The ghost is a translucent
body silhouette, replayed at 60 Hz. Recordings are limited to 30 minutes and stored
in the preferences folder under Ghosts. Their identity includes the level content,
sub-stage and selected Revival character. Editing a level changes its identity.
Death/restart discards the current attempt; changing sub-stage starts a separate
recording. Whole-level multi-substage races, online sharing and sprite ghosts are
not implemented. Checkpoint starts have a separate recording identity from full-stage starts.
Global physics options are not yet part of the identity; this version is not for competitive timing.

## Tracks

The Tracks page authors an extra moving platform route in the current stage.
Arrows move the world-space cursor by one tile, Enter appends a waypoint,
Backspace removes a draft waypoint, L toggles loop/ping-pong, and -/+ change
speed. S adds the route; Delete removes the most recently added route.
**Save the level in the regular editor afterward.** Routes persist in the
namespaced MVRTracks extension. They carry the player and stop carrying when a
tile would obstruct the body. Track editing currently has no regular-editor undo
integration or draggable waypoints. Routes do not yet carry enemies or arbitrary
objects, and are not compatible with the original game's track formats.

## Spike Top and frozen objects

Type 3049 is added to the enemy palette under Revival roadmap, using a borrowed
palette icon and original procedural shell artwork in gameplay. It crawls around
solid tile surfaces, cannot be stomped and resists fire. Its speed/corner rules
are ours because the recovered factories compiled out Spike Top. Sprite artwork,
surface rotation rendering and guide variants remain to be completed.

Enemy properties now include Start frozen (Revival) and Freeze ticks. Frozen
enemies are harmless, can support the player, and can be shattered from the side
while running. Thaw preserves the previous state (including resting shells).
This extends existing ice-ball behavior; it does not yet freeze arbitrary map
objects, platforms or items. FrozenIce 6036 remains a separate recovered object.

## Galleries and characters

Gallery browses enemy palette icons and previews the first theme of each loaded
style. Tab switches the gallery category. Full theme browsing, user and PixelArt
galleries and animations are not implemented.

Characters selects Mario, Wario or Yoshi. Wario and Yoshi use the user's supplied
costume sheets (16 and 13); selection fails visibly if the art is missing.
Wario's Run+Down ground shoulder-charge knocks nearby non-fireproof enemies away.
Yoshi can flutter while holding Jump during a fall, and Run eats one eligible
enemy in front. These are our initial rules, not original character physics.
Full character animation sets, power-up variants, tongue artwork, mounting Yoshi,
eggs/projectile abilities and style-specific character restrictions remain open.

## Validation

`mvr_roadmap_tests`: track movement/degenerate routes, world progression and
serialization, ghost best-run selection/validation, frozen-shell thaw, Spike Top
immunities and traversal around all four sides of a solid island.

`mvr_roadmap_smoke <Demo 2.1 folder> <output folder>`: headless software-rendered
workshop pages, character asset loading, track data through gameplay, open/close.
These do not establish full gameplay fidelity or finished cross-platform support.

## Verified on November 6, 2026

An isolated source snapshot compiled and linked the game and ten test programs.
All ten passed: roadmap (329 checks), enemy, final objects, physics, workshop
smoke, editor, platforms, costumes, doors, and Mario animation. All five workshop
pages were rendered and visually inspected. The smoke test verifies that gallery
browsing preserves the edited level/sub-stages and player position. The initial
costume test required the existing data/ours fixture beside the isolated test exe;
it passed after that fixture was supplied.

The distributed local preview is an unoptimized verification build, separate from
the normal game executable. The regular CMake source targets are also registered.
This does not certify every original level or these partial features as complete.
