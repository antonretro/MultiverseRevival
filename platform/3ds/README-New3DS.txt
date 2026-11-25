MULTIVERSE REVIVAL 1.0 BETA 4 - NEW NINTENDO 3DS
================================================

Made for the New 3DS / New 3DS XL / New 2DS XL. An old 3DS / 2DS starts it but has too little memory for most
styles and runs slowly: use a New model.

WHAT YOU NEED
- A New 3DS with custom firmware (Luma3DS) and FBI, or the Homebrew Launcher.
- A microSD card with about 2.5 GB free.
- The two release files:
    MultiverseRevival-1.0-Beta4-New3DS.cia     the app (HOME Menu icon)
    MultiverseRevival-1.0-Beta4-3DS.zip        the SD card folder: game data, music and the same app as .cia / .3dsx

INSTALL
1. Turn the 3DS off and put its SD card in your PC.
2. Unzip MultiverseRevival-1.0-Beta4-3DS.zip to the ROOT of the SD card. Keep the folders as they are. You get:
       SD:/3ds/MultiverseRevival/MultiverseRevival.3dsx
       SD:/3ds/MultiverseRevival/data_folders.txt
       SD:/3ds/MultiverseRevival/Data/...      (the game styles and levels)
       SD:/3ds/MultiverseRevival/Music/...     (the music library)
       SD:/3ds/MultiverseRevival/Ours/...
       SD:/cias/MultiverseRevival.cia
   If Windows asks, choose "Replace": an update keeps your config.json, saves and MyLevels.
3. Put the SD card back and turn the 3DS on.
4. HOME Menu icon: open FBI > SD > cias > MultiverseRevival.cia > Install CIA. Then start "Multiverse Revival" from the
   HOME Menu. (Or, without installing: Homebrew Launcher > Multiverse Revival.)
   The CIA uses the New 3DS fast mode (804 MHz, L2 cache) and the larger memory mode; the .3dsx gets less memory.

Your settings, profile, Adventure saves and your own levels are written to SD:/3ds/MultiverseRevival/.
The game reads its data from there, never from the cartridge or the internet.

CONTROLS
  Circle Pad / D-Pad   move (menus: choose)
  A                    jump / OK
  B or X               run / fire (menus: back)
  START                pause
  SELECT               back
  L / R                editor: switch ribbon tabs
  ZL / ZR              editor: zoom out / in
Change them in Options > Controls > GAMEPAD. The game uses the real buttons; there are no on-screen buttons.

SCREENS
  Top screen      the game, 1:1 pixels (the original's 416-pixel-wide view loses 8 pixels on each side).
  Bottom screen   in a level: the HUD (score, coins, time, lives) and a small speed / memory line.
                  in the EDITOR: an 80% copy of the top screen. Touch it with the stylus to click, place and drag,
                  just like the mouse on PC (palette, tools and the level itself).

3D
Slide the 3D slider up: the backgrounds sit far back, the level at the screen and Mario a little in front.
Options > 3D effect (On / Off) and 3D depth (1-5). With the slider down the game draws in 2D (a bit faster).
In the busiest levels the game turns 3D off for a while by itself rather than slow down.

ONLINE
LEVELS > ONLINE and the editor's Upload use the 3DS's own Wi-Fi and secure connection (set up Wi-Fi in System
Settings first). If the connection fails you see the offline message; the reason is in Options > "Server" (tap it to
test). Level codes and files work without the internet.

MEMORY
The New 3DS has far less memory than a PC, so the 3DS data leaves out the HD @2x pictures and stores the few very
large background pictures at a smaller size. If a style still runs out of texture memory, the game shows the picture
at lower detail instead of stopping.

IF SOMETHING GOES WRONG
- Black screen / back to HOME at start: check the folder is SD:/3ds/MultiverseRevival/ with data_folders.txt and
  Data/ inside (not an extra folder level from unzipping).
- Then send SD:/3ds/MultiverseRevival/log.txt (what the game was doing, and the error if it stopped).
- Speed test for bug reports: put a text file perf_run.txt in that folder with the lines
      ticks=600
      online
      1-1
  start the game: it plays those levels on its own, writes the results to perf.txt and quits. Delete perf_run.txt
  to play normally again.
- An old 3DS: expect slowdowns and missing pictures in the big styles.

Multiverse Revival is a fan rebuild of neoarc's Mario Multiverse. Not affiliated with Nintendo.
