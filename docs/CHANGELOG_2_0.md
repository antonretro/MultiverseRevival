# Multiverse Revival: the full change list

Checked on 2026-12-26 against SFMB 8.3.2 (the Demo 2.1 build that comes with the Restored Mod 0.6).

- [What's new in 2.0 so far](#whats-new-in-20-so-far)
- [What 8.3.2 has that we don't](#what-832-has-that-we-dont)
- [Every version before](#every-version-before)

## What's new in 2.0 so far

**2.0: The Restored Update.** In progress, not released.

### New themes (tested on PC, not packed for download yet)
| Theme | Areas |
|---|---:|
| Super Mario Land 2 | 45 |
| Super Mario Bros. 3 | 42 |
| The Lost Levels | 42 |
| Super Mario Bros. 2 | 39 |
| Super Mario Bros. Special | 39 |
| Super Mario Bros. All-Stars | 37 |
| Super Mario Advance 4 | 34 (3 built by us from its unused art) |
| Mario Altern & The Magic Orb | 23 |
| New Super Mario Bros. Retro | 20 |
| Super Mario Odyssey | 11 |

They are made by Nintendp, Vini, Keira S., Elpepe, Gonza and their helpers. They sit next to the styles we already have.
Nothing is replaced.

### Super Mario World theme update
- 42 new pictures and 31 newer ones: ice blocks, faces on hearts and clouds, Roto Disc colours, right sky colours.
- New areas from 8.3.2: City, Overwater and Swamp.
- New areas we built from its unused art: Dark Forest, Forest Top, Snow Land, Underwater Night and a second Athletic.

### Better versions of the art
- Every file of 8.3.2 and the Restored Mod was compared with ours, byte for byte (2026-12-26). All of its art, music and sounds are in.
- Not taken: their logo, their welcome level, and 50 newer lines of the original's Portuguese text, which our game doesn't use.
- The newer art sits in their own themes, next to ours: "SMW Vanilla" has the newer Super Mario World pictures, "SMB3Reborn" the
  newer Super Mario Bros. 3 ones, and so on. The styles we already had look the same as before.

### Fixed, from the original's own code (found with the new Check level tool)
- Hearts stay with you through pipes and doors. Before, a level with hearts set them back in every new area.
- A vine in a block grows to the length its maker chose. Before, every vine from a block had the same length.
- Exits without a number now count in order, like the original. World 8-4's pipe maze works: the right pipes lead on, the wrong ones
  lead back. Before, two pipes did nothing and the wrong ones jumped to the end.
- Coming out of a bonus room puts you at the exit the pipe names. In World 1-1 the room skips ahead again.
- Cannon pipes shoot Mario out. They did nothing before.
- A pipe whose room is missing or damaged lets Mario climb back out and says why. He used to stay stuck inside.
- **The Cloud Flower works like the original's.** Three little clouds follow Mario. Spin in the air and one becomes a platform under
  his feet for 4 seconds. A new cloud comes back every 7 seconds. Before, he only had a second jump that we made up.
- Jumping off a vine is a full jump, and climbing down is as fast as the original. Before, it was a tiny hop.
- A spin jump bounces safely off custom enemies that allow it. Before, only the Propeller's spin counted, so Mario got hurt.
- Doors and boundary warps marked "end of stage" finish the level. The Yonder 3-3 level needs both to be finished.
- Landing on a bumper bounces you higher, and higher still with Jump held, as in Demo 2.1.
- New sounds in the right places: putting on a helmet, a long bumper jump, Yoshi's egg opening, the end of Mega Mario.
- After Mega Mario wears off you are safe for 4 seconds.
- **Light Blocks can be carried.** Pick one up with run, kick it, throw it up, put it down, stack them and climb on them. Before, they
  only fell. The big kind, which never moves, is there too, and the editor has both kinds and all seven light rhythms.
- **Donut Blocks come back.** They shake, hold for about a second, carry you down, and grow back once they are out of sight. A light
  block's weight drops them as well. Before, they fell twice as fast and were gone for good.
- Pictures an author drew show up in a level's other areas too. Before, some of them were missing there.

### Tracks for lifts and saws
- **Draw a track and a Lift follows it**, like in Super Mario World. The editor has a new Tracks group: Track, Track Curve, Track Circle
  and Track Stop. Hold and drag to draw. Turns go in by themselves, and one undo takes the whole stroke back.
- Straight lines, slants, round bends, square corners and circles from 2 to 48 tiles wide.
- Put a Lift or a Grinder on a track and it rides. Each one has its own speed and direction. A Lift can wait until you stand on it.
- A stop turns the rider around. An open end lets it fly off, fall, and land on the next track.
- Super Mario World styles draw the thin line of the real game. Other styles get a light rail with a dark edge that we made.
- Demo 2.1 and Revival 1.0 skip tracks they don't know. The level still opens there and the Lift stands still.

### In the game
- Dry Bowser has his real skeleton look, flame and bones in every style that has his art. He falls apart when beaten.
- Boom Boom turns the way each style says.
- Ball 'N' Chain links are spaced to fit each style's chain picture.
- Lights in dark levels have a soft edge in the styles that ask for it.
- A style that can hurt the eyes says so before you play. The editor also says when a style isn't finished.
- The credits list the Restored theme makers, with a link to their project.
- A theme can now correct one wrong sprite position without changing the maker's own files.
- Characters can hand you an item after talking, then blink away, shrink, explode, vanish in smoke, fall off or rocket up.
- A character's text can play a melody: every letter is a note.
- Checkpoints can give a Mushroom, health or a Star the first time you touch them.
- Lakitu can throw 14 different things: mushrooms, coins, Goombas, Bob-ombs and more.
- Empty Koopa, Buzzy Beetle and Spiny shells that nobody climbs out of.
- Red cannons (faster) and red launchers (homing Bullet Bills, faster shots), a shot limit, and red homing Bullet Bills.
- Chargin' Chuck's balls last as long as the level says. The big axe. Shining Warp Zone text. Loops with their own flags.
- Custom enemies that fly now fly exactly like in Demo 2.1: straight, in waves, or back and forth with a soft turn. Some levels
  with flying custom enemies will look different, because in 1.0 some flew the wrong way.
- Note blocks show all four colours in areas that have them.
- An area can have its own crates (Cinnamon Timbers has its own pumpkins).

### LAN play

- Play co-op with 2 to 4 players on the same Wi-Fi, with no account and no server: Multiplayer > Host a room > Network: LAN, and Join LAN on the others. Windows, Linux and Android.
- The join screen lists every open game with the host's name and stage. Up to four more people can watch.
- After a network hiccup the controls stay quick. They used to stay late for the rest of the stage (online rooms too).
- Friend rooms only join players on the same game version, and say so when they differ. 1.0 and 2.0 cannot play together.
- Missing the host's stage, or have an older copy? The host sends it to you. It is checked first, stays in the room only, and never replaces your own files.
- LAN play is built together with **Grayski** (grayskidevlab): the idea and the stage sharing are theirs.

### Mac

- Online levels and theme downloads work on Mac. Fix by **Grayski** (grayskidevlab).

### Closer to the original
- **Giant Thwomps**: a Thwomp set to big is drawn and works at double size. It smashes bricks and keeps going; hard blocks stop it.
- Thwomps break bricks, hit ? blocks and press ON/OFF switches when they land, like in the original.
- An ON/OFF switch now changes every area of the level you have already been in. An area you enter for the first time starts as it was built.
- A shell sliding in a one-block gap breaks a brick at every bounce.

### Lost stages, rebuilt
neoarc's showcase video of February 2025 shows eight stages whose files are gone. With the makers' OK we rebuild them from the video.
- **Cinnamon Timbers** by TheLBcats: done. It lines up with the video, and it can be finished from start to goal.
- **Prehistoric Panic** by TheLBcats: done. Its dinosaurs, hatching eggs, swaying plants and butterflies are back, and it can be finished.
- **Peppermint Peak** by TheLBcats: done. The Christmas level, five areas with snowfall and candy canes, plus three themes for your own levels.
- **Shadow Puppets** by TheLBcats: done. Four rooms of pure silhouettes, ten coins, Boom Boom and the goal box, finished within its 800 time.
- **Malicious Mangrove** by TheLBcats: done. Wisps turn into stars, stars open the buds, and the red and blue walls trade places. It can be finished.
- **Gravity Insanity** by TheLBcats: done. Upside-down space rooms full of electric Amps. It can be finished.
- **Moonlit Maroon** by TheLBcats: done. Dark caves lit by moons, a tower climb and a boss you survive for nine counts. It can be finished.
- **Ventilation Venture** by TheLBcats: done. Press up at a vent to crawl into the dark side of every room. It can be finished.
- **Boney Badlands** by TheLBcats: done. A long desert of bones, with a clock of 800. It can be finished.
- **Entangled Citadel** by TheLBcats: done. Every upside-down vine marks a floor you can't see. Three red coins make the key to the goal. It can be finished.
- **Mirrored Mansion** by TheLBcats: done. Walk through two haunted houses in the light, then back in the dark, where every face block is the other way round. It can be finished.
- **Until Death Do Us Part** by TheLBcats: done. A crypt played with hearts: graves tell a joke, then blow up, and only a second heart gets you through. It can be finished.
- **Futuristic Frenzy, Caliente Cavern, Honeycomb Hustle & Buzzle** (TheLBcats), **Emerging Emergency, A Pane in the Glass** and
  **The Pit of 100** (SanS1m0n): playable best interpretations. The look and layout come from the video. The endings are ours,
  because the video never shows them. What is a guess is listed in `tools/showcase/README.md`.
- Their pictures are now crisp pixel art instead of blurry video pixels, and every jump works with normal moves. We added a few
  steps and ledges where Mario could not get on, and he starts with three hearts in four of them.

- **New themes from TheLBcats' worlds**, for your own levels: Badlands, Badlands Cave, Gravity Station and Gravity Shaft (Super Mario
  World style); Space Station, Castle Ruins, Haunted Mansion, Haunted Mansion Night, Crypt and Graveyard (Super Mario Bros. 3 style).

### Super Mario 64 style
- Real 3D courses: Bob-omb Battlefield and ten more, made from your own ROM. Pipes are round, blocks and ground have depth.

### In the editor
- **Creatures shelf:** 61 custom enemies from the rebuilt stages (dinosaurs, glass pokeys, lava columns, bees, laser beams and more).
  They sit next to "My library" in the enemy tab, and you can place them in any level and any style.
- **Stage tools** (Stage > Stage tools), after the right-click tools of the original's editor:
  - Check level: lists pipes and doors that lead nowhere, half a balanced lift, a missing goal or start, and takes you there.
  - Insert an empty page, add a balanced lift, put Piranha Plants on all pipes, turn Mushrooms into Mushroom/Flower.
  - Build a bonus room: select a pipe first and it leads there and back.
  - Copy a stage to a new sub-stage, remove all ground, clear a stage, delete a sub-stage.
- New level options: sky stage, entrance type, camera can go down, ground pattern and starting HP.
- New locks and hide switches: platforms, pixel art and rivers, one at a time.
- **NEW tag:** everything an update adds (enemies, styles, areas, creatures) says NEW until you point at it, pick it or reach it with a
  controller. New players see no tags.
- Level tags, a comment for the level, and your own starting style, theme and ability cards for new levels.
- A pictures window: favourites, and an easy way to pick the frames of an animation.
- A window for a style's settings (colours, music, power-ups, which objects it has, copy a theme), for your own copies of a style.

### Enemies that were never finished
Mario Multiverse has numbers and names for these, but no pictures and no code. Now they work, with the real art of the game they come from.
- **Super Mario World:** Blue Koopa, Yellow Koopa, Mechakoopa (stomp it and it lies stunned), Sumo Bro (lightning that turns into fire).
- **Super Mario Bros. 3:** Spike and its spiked ball, Fire Snake, Baby Blooper.
- A style only shows the ones it has art for, like every other object.

### New objects for level makers (Events tab)
The original only had their names, so how they work is our own idea.
- **Card game:** a character can offer it after talking. Stop three rows; a matching picture wins extra lives.
- **Teleporter:** touch it and you come out at the one with the matching number. Works both ways.
- **Environment Switcher:** an area with its own light and weather, for example a dark cave in the middle of a sunny level.
- BGM Areas can now be sized in the editor.

### Looks, sounds and movement, closer to the original
- More than 20 small effects are back: splashes, bubbles, lava sparks, breaking ice, stun sparks and more.
- Many enemies use the original's exact pictures and speeds, and look the right way: Heavy Bros, Magikoopa, Fish Bone, Eerie, Pokey,
  Banzai Bill, Rocky Wrench, Jumping Piranha Plant, red Cheep Cheeps.
- Wind carries leaves, more of them the stronger it blows. It was invisible before.
- Peach has her own physics. Helmets wobble while you run.
- The stage intro plays its sounds. Alternative music, and music that plays on when you retry a hard level (Options > Sound).
- The three best times of a stage after you finish it.
- 7 more languages: Estonian, Finnish, Hungarian, Polish, Russian, Serbian and Ukrainian.
- Areas the makers drew but never switched on: Super Mario Bros. 2 Inside Log and Warehouse, Odyssey Overworld Night and Seaside Kingdom.
- Wonder's Mountain sky has no cut clouds on 3DS, Wii, Wii U and PCs without live 3D either (needs the new Wonder pack).

### From comparing us with the original 7.8 again (2026-12-27)
- **7-4 from the 7.8 and 2019 versions can be finished.** Its two maze gates always sent you back, even on the right way. The 7-4 in
  Adventure was never affected.
- **Yoshi starts as an egg** and hatches when you reach him, in all styles. A new "Already out of the egg" setting skips it.
- **Clown Car:** its propeller is back, Mario's head looks out of it, and it no longer flips through its hurt and blinking faces.
- **Fire Clown Car** (new setting): tap Run for a fireball, hold it for a big one that breaks bricks. Fire Mario shoots three.
- **Bowser's axe:** taking it in the middle of a jump no longer drops Mario into the lava.
- **The end of a castle:** the view now follows Mario past the axe, and he walks to Toad, and the screen says "THANK YOU MARIO! BUT OUR PRINCESS IS IN ANOTHER CASTLE!". In 8-4 the princess herself waits (every style has its own), the quest is over and the ending song plays. The editor can set who waits and what is said. He used to walk out of the picture and no words came.
- The clock runs on when Mario goes through a pipe or a door. It used to start again at 300 in every sub-area, so long levels ran out of time (or never did).
- Levels made without a time limit really have none now. They used to get 300 seconds. A level that says nothing gets 400, like the original.
- Bowser's and Dry Bowser's flames point the way they fly.
- About 20 areas in old levels have the right theme again, for example Mario Arcade 3-3 and 4-4.
- A sideways pipe can have its mouth on the right. A character set to look around now does.
- **Challenge:** a "No HD styles" switch, and levels tagged Broken, Buggy or Automatic no longer come up.
- **Clock:** it adds 50 to the stage's time, like the original. It used to freeze the enemies instead.
- **One-Way Walls:** enemies and kicked shells now stop at the closed side too, not only Mario.

### In the browser version (already live)
- The phone controls no longer select the arrow text, and the D-pad does diagonals.

## What 8.3.2 has that we don't

**Yes, there are things left, but no missing game mode.** Every object you can place is in: 169 of 169, and all 210 editor
tiles. In total, 1,124 of the 1,307 things a script can count are in (86%). It counts names, not how well each one works. Many
of the other 183 are developer tools, settings for neoarc's old server, or small sounds and effects.

### 1. Options real levels use: done (2026-12-26)
All of them now work, and the editor has a row with a hint for each. They are listed under "In the game" above. One part is
simpler than the original: a talking character's voice plays the right melody, but always with our talk sound, not with the
instrument the level picked.

### 2. Editor tools, 3. sounds, 4. movement, 5. effects: done (2026-12-26)
They are listed above. What is left of them:
- One small effect: pipe debris. And the lava ball with wings.
- The "ready to fly" loop: not added on purpose, it plays all the time.
- Some numbers in our code are still a guess, mostly for Yoshi, bosses and custom enemies.
- Normal jumps are about 4 pixels higher than the original's (confirmed). Changing it could break levels made in 1.0, so it is still open.

### 6. Unfinished in 8.3.2 too
- **No official picture exists, so we leave them out:** Cooligan, Thunder Flower, Mini and Wide Mushroom, Item Block helmet, Nyle Luigi
  (only his small size is drawn).
- **Only a name:** Track and Custom Object. Nothing was ever built behind them and none of the old levels use them. We built our own
  Track (see above). Our custom enemies, blocks and items already cover Custom Object.
- **Unused backgrounds left out:** NSMB Retro Volcano Cave (no blocks were drawn for it) and Graya (the same as Gray).

### Left out on purpose
- The original camera: we keep ours.
- The original server, Discord login and developer test screens.

### Still to do before 2.0 is out
- Test it on 3DS, Wii U, Android and in the browser.
- Test the new themes with real levels, all objects and music.
- Get the Restored team's OK, then pack the themes for the server.

## Every version before

### 1.0.2: The Castle Fix (2026-12-27)

- The time limit counts for the whole level. It used to start again at 300 in every pipe and door.
- Levels made without a time limit have none now. They used to get 300 seconds.
- Taking the axe in the middle of a jump no longer drops Mario into the lava.
- At the end of a castle the view follows Mario to whoever waits there, with the original's words. In 8-4 that is the princess.
- The pipe maze in 8-4 works: the right pipes lead on, the wrong ones lead back.
- Castle 7-4 from the 7.8 and 2019 versions can be finished.
- Coming out of a bonus room puts you at the right pipe. In 1-1 the room skips ahead again.
- Doors and screen edges marked as the end finish the level.
- Cannon pipes shoot Mario out. They did nothing before.
- Landing on a bumper bounces you higher, and higher still with Jump held.
- After Mega Mario wears off you are safe for 4 seconds.
- About 20 areas in old levels have the right theme again.
- A sideways pipe can have its mouth on the right.
- Bowser's and Dry Bowser's flames point the way they fly.
- Wonder's far clouds drift slowly behind the castle, and the 3D background has no cut clouds.

### 1.0.1: The Piranha Plant Fix (2026-12-25)
- Piranha Plants stand on the middle of their pipe, and hide and come out with the original timing.
- Fire Piranha Plants turn to Mario and spit fireballs. In 1.0 they never did.
- Jumping Piranha Plants leap out of their pipe, and a ceiling stops them.
- A plant placed off a pipe stays out instead of sinking into the ground.
- Plants show properly in the editor.
- Goomba's Shoe, helmets and springs with nothing under them fall to the floor.
- Boulders, Rugby Balls and Pokeys move along the floor like in the original.
- Boom Boom falls, lands and stops at walls.
- Sledge Bros only shake the screen when they land.
- The New Super Mario Bros. R style no longer offers the Frog and Penguin suits, because their art was never finished.

### 1.0: The Wonder Update (2026-12-25)
- Super Mario Bros. Wonder is a full style now: its own worlds, blocks, enemies, items, sounds and on-screen display.
- Wonder's 19 backgrounds are real 3D worlds that move with the camera.
- 3DS, Wii, Wii U and older devices show the same Wonder worlds in layers, with real depth on the 3DS.
- Three new Wonder stages: Blossom Hill Hop, Puffshroom Canopy and Bowser's Ember Keep.
- Stickman has its own 3D world, Sketchbook Valley.
- An object a style has no version of now disappears in that style, and comes back when you switch back.
- Wall slides and wall jumps work again in every style.
- Magikoopa casts his real spell, not a small copy of himself.
- Items in low ceilings walk out instead of jumping sideways.
- Replays always start with a fresh Mario and a fresh timer.
- The Wii U version now also starts in the Cemu emulator, and menu text on Wii and Wii U has no yellow boxes.
- At small sizes, clicking an editor tab opens that tab and not the next one.

### 1.0 Beta 9.3: The Import Update (2026-12-23)
- Import levels on Android: the Import buttons now open your phone's file picker.
- Import a stage pack from a .zip on every platform.
- Export a level as an older .map for Mario Multiverse versions before Demo 2.1.
- Choose Original in Options > Video > Main menu for a picture grid like Demo 2.1's.
- A damaged sub-stage no longer closes the game.
- Objects hidden by one style no longer leak into the next level.
- Placed Cannon Balls wait until they are near the screen.
- What's new now appears after small updates too.

### 1.0 Beta 9.2: The Power-Up Update (2026-12-20)
- Drop a Propeller Mushroom onto a supported walker to give it a flying patrol.
- Use Up + Jump in the Propeller Suit to see the full lift and spin animation.
- Hold Down + Run in the Penguin Suit to slide low or glide underwater. Tap Jump to hop.
- Slide through bricks and hit switches at speed in Snowy Slide.
- Kick giant shells through hard bricks in Candy Nights Classic 3-3.
- Finish through end pipes and advance to the next course in a pack.
- Switch between Original and Revival editor layouts without losing unsaved edits.

### 1.0 Beta 9.1: The Challenge Update (2026-12-19)
- Launch into a mystery level in Challenge. Mario Core adds the space flight sequence.
- Challenge now shuffles in 24 Candy Nights courses without filling up My Levels.
- Place Rocky Wrench on a floor and send it flying with a stomp.
- Switch editor layouts without losing your open level, unsaved edits or undo history.
- See the pack name, percentage and verification result during theme downloads.
- Install required style music with shared packs. Extra picker tracks remain optional.
- See full and empty hearts for SMEW health.
- Use Up + Jump for more Propeller lift. Jump again in midair for a Cloud Flower puff.
- Slide to the top of raised flagpole bases and finish levels without a castle.

### 1.0 Beta 9: The Polish Pass (2026-12-19)
- Get themes takes you straight from the welcome screen to optional style downloads.
- Choose Cards or List in Options > Video > Main menu. Both open the same modes and keep the toolbar.
- Vote to retry a stage with friends and return to room setup after a disconnect.
- Jump between custom enemy settings with the section buttons or Tab and Shift+Tab.
- Drop a level onto the title screen or Levels on desktop to play or edit it. Drop several to add them to My Levels.
- Save & Play now checks the styles and costumes used in subareas, even when a search was active.
- When a supported style is unavailable, save a copy with a suggested replacement and keep the original.
- Fixed reversed brick and question block graphics in the Game Boy and Color Super Mario Land styles.
- Editable style copies keep linked artwork and background layers. On Windows you can open the new folder after copying.
- Dragging an editor panel now respects the release position and cancels safely if the window loses focus.
- The theme picker prepares shared tile and background images before drawing previews.

### 1.0 Beta 8: Play Together (2026-12-18)
- Pick a stage for local co-op or split-screen racing and choose each player's character.
- Try experimental friend rooms for two to four players on Windows and Android using a compatible self-hosted server.
- See required styles and optional costumes before playing a level.
- Browse grouped styles with faster previews and improved recovery when a preview fails.
- On Windows, import legacy theme folders and import or export images in the painters.
- Explore all 58 Object Generator choices and view ability cards from Pause.
- Vines respect solid blocks, swimming enemies avoid tile corners and one-way floors keep players grounded.

### 1.0 Beta 7: Make It Yours (2026-12-17)
- The base game has no Nintendo files: it comes with our own Candy Arcade (the default) and Stickman looks.
- Every Mario style is now a Theme Pack you install in the game, from themes.antonretro.com.
- Theme Packs are checked before they are used, and update on their own when a new version is out.
- Download one pack or all of them from the Theme Packs screen; coming from Beta 6, Welcome back offers the styles you had.
- Opening a level whose style you don't have asks to download it, and the editor's style picker lists styles you can download.
- Open a .mvrpack file with the game to install it.
- Built-in levels are now stage packs on the levels server, and Adventure is one of them.
- Android TV boxes are recognised as TVs: hints show remote buttons and every screen works with the remote.
- Editor tabs are cleaner, dock windows move live, and Classic is an editor look with readable icons.
- Editor size is a 50 to 200% setting, and full screen keeps your size.
- Mega Mario smashes blocks, big shells break whole columns, and Buzzy Beetles and Dry Bones are fireproof.
- Luigi and the Toads walk into the castle and slide down the flagpole in every style.
- Key Coins, skewers, Light Blocks, vines, music blocks and crates work like Demo 2.1.
- HD styles draw the Bros, Blooper, Cheep Cheep, Lakitu, Wiggler, Monty Mole, Rocky Wrench and Magikoopa with their real animations.
- New Demo 2.1 options: Controller helper, Simple title text, Rough movement, Limit sprite count, Object shadow.
- The title logo shadow and the 3DS menus are fixed.
- Upgrading from Beta 6 keeps your settings, and levels with odd theme settings load instead of failing.

### 1.0 Beta 6: Beyond the Pixels (2026-12-07)
- New style: Stickman, a pen-and-paper look with its own enemies, an apple power-up and a level to play.
- Camera zoom: the play view keeps the original's height at any window size, with a Zoom slider and the Original camera by default.
- The Mario font is used for menus, headers and Options.
- Menu page titles are bigger and the same size on every screen.
- The Discord levels list now makes a preview for levels that have no picture.
- New smooth loading spinner when music, themes, levels or previews take a moment.
- Level bot in the editor: ask if a level can be beaten, watch it play, and set what it can do.
- New Galoomba: stomp it and it is stunned upside down instead of squashed.
- Yoshi: ridden stomps, pits and animation now match Demo 2.1.
- Red Koopas turn at ledges like the original, and Bob-ombs bounce off walls.
- Bowser is drawn from the style's own Bowser sheet, not a jumble of pieces.
- Double, long and triple jump cards, a Slope Slide card and a Spin button.
- Dialogue boxes redone, with text effects (typewriter, wave, shake, rainbow and more).
- Striped headers, pill buttons and a Menu text (Pixel / HD) setting across the menus.
- Performance mode and an FPS overlay in Options.
- Pipes that lead back return you to the right stage; crates stay under Mario as they move.
- Fixes: Options and editor text at 400x240, the Music screen grey box, a rare crash on exit and the Bot panel layout.

### 1.0 Beta 5: Power Up! (2026-12-03)
- Ability cards: carry shells, ground pound, spin jump, air spin, super jump and an item box; levels can allow them and the editor has a card grid.
- Real run meter and Raccoon / Tanooki flight, as in Demo 2.1.
- Carry a POW block or a lit Bob-omb with Run, then kick, throw or put it down.
- The Adventure world map is now the Super Mario Bros. Deluxe map, with a Shop where coins buy extra lives and ability cards.
- The title screen icons work: Mail, Messages, Friends, Shop, Gallery and Help.
- MY LEVELS shows your own levels as cards; Open in Editor from the pause menu and level lists.
- Levels Online: version and works-in-Revival filters, grid or list view, and faster scrolling.
- New stage intro card with the hero, lives, level name and creator.
- Press to talk is the new default for dialogue (Automatic is still there).
- Report a bug from the pause menu (or Shift+F12) saves a zip with a screenshot and your level.
- Menus and Options in 11 languages, including Japanese, Chinese, Korean and Arabic.
- Options > UI size is a percentage slider; the editor starts smaller; the picture is sharper.
- Full gamepad support in menus and the editor, with an on-screen keyboard and the right button hints for each console.
- Wii support, and Wii U and 3DS fixes.
- Custom blocks, Pixel Art Wall, 3UP Moon, Angry Sun and a full set of generators.
- New costumes (including the Noob and Yumetaro), each with a short description.
- Real Yoshi art in every style (never a cloud), and Baby Yoshi from the level.
- Enemies walk up slopes and turn at walls, shells hit blocks, and Bowser Jr., Boom Boom and Goombrat act like the original.
- Saves keep a backup copy of the last good file.
- Fixes: pipes into other stages, black skies, water themes, camera boundaries, crates and the SMB Deluxe HUD hearts.

### 1.0 Beta 4: Adventure Awaits (2026-11-25)
- NEW GAME is now Classic Adventure: play the Classic pack world by world, 1-1 to 8-4.
- 3 save slots keep your name, avatar, world, lives, score, power-up, coins and time played.
- The game saves by itself after each level you clear.
- Continue, start a New game or Delete a save; pick any world you have reached.
- A short tutorial level teaches the basics. It is offered the first time you play; replay it from Options.
- Editor tips the first time you open the editor.
- This What's new screen (also in Options).
- Classic Adventure has a world map in the Super Mario Bros. Deluxe look.
- New style: Super Mario 64, with 20 course themes, 64 enemies, items, HUD and the real 64 music from your own ROM.
- New style: Super Mario Land 2 DX colour, plus the v7.25 theme pack (603 themes) and the ASMB style.
- Styles work like Super Mario Maker: objects a style has no art for are hidden, never drawn with another style's art.
- Switching style keeps your theme when the new style has it, and remembers it when you switch back.
- Music library: play your own OGG, MP3, WAV or MIDI songs in any level, with credits for every track.
- Live title screen with Mario playing behind the menu, and Mario Maker-style transitions.
- Pick a player icon (44 to choose from) and type your name; your icon shows on your online levels.
- Options > Display: Smooth or Retro pixel grid, 60 / monitor / unlimited frame rate, and VSync.
- Editor: Ctrl + / Ctrl - zoom, more shortcuts, an F1 cheat sheet and a theme picker panel (T).
- Editor themes: Dark, Light, Classic, High Contrast, Retro Orange and Midnight Blue.
- Hitboxes follow each character's sprite; small characters still fit through one-tile gaps.
- Slopes drawn from each theme's own ground, outlined text and HUD, and framed message boxes.
- Fullscreen fits the whole picture and the HUD is never cut off.
- New costume: Yumetaro, built from your own Gimmick! ROM.
- The game tells you when a new version is out.
- Lots of fixes: no invisible platforms, background art always behind blocks, no level plays without music.

### 1.0 Beta 3: Play Anywhere (2026-11-24)
- Online levels on Windows, Android and Wii U.
- Options > Server checks the level server.
- No black side bars: the view fills wide screens (Fill).
- Items no longer show under a block while they rise.
- Your profile (name and avatar) sits in the top-right corner.
- Custom Enemy runs every template field; template editor.

### 1.0 Beta 2: Share Your World (2026-11-24)
- Online levels at levels.antonretro.com: browse, search, download, like and report from the ONLINE tab.
- Upload your own levels from the editor after a clear check.
- Uploaded levels get a preview picture.
- Enemy fixes: Bowser Jr., Boo, Boom Boom, Monty Mole, Magikoopa, Chargin' Chuck, Dry Bowser, Pokey and more.

### 1.0 Beta: The Revival (2026-11-23)
- The first public build: over 600 levels from Demo 2.1, Classic 2019 and v7.8, with the level editor built in.
- Windows, Android (phones and TV boxes) and Wii U.
- Stage Pack and Challenge modes, the LEVELS hub and profiles.
