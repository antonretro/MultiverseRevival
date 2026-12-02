# Release README template for tools/make_release.ps1. Lines starting with '#' are dropped.
# {VERSION} = app/Version.h's MVR_VERSION, {TAG} = the file-name form (1.0-Beta4).
# The script writes the title, "What's new in {VERSION}" (from data/ours/changelog.json) above this text and
# "Changelog" (every version) below it. Edit the changes in changelog.json, not here.
What it is
----------
A rebuild of neoarc's Mario Multiverse (the Super Mario Bros. level maker and
player) in C++/SDL2, so it runs on Windows, Android phones, Android TV boxes and
the Wii U. It plays the Demo 2.1 levels, the 2019 "Classic" levels and the v7.8
levels (over 600 levels), and has the level editor built in.

Credits
-------
- Mario Multiverse, its levels and its game data: neoarc.
  This is the new official version of Mario Multiverse.
- Rebuilt by Anthony (AntonRetro).
- Super Mario Bros. and its characters belong to Nintendo. This is a free,
  non-commercial fan project. Don't sell it.

Guest characters & costumes
- Yumetaro, from Gimmick! (c) Sunsoft.
- Hotel Mario, from Hotel Mario (c) Philips Interactive Media / Fantasy Factory;
  Mario (c) Nintendo.
- The Noob, a Roblox-style character; Roblox (c) Roblox Corporation.
- Tomataro, from Paintra by Anthony (AntonRetro).
All trademarks belong to their respective owners; this is a non-commercial fan project.

Files
-----
MultiverseRevival-{TAG}-Windows.zip   Windows 10/11, 64-bit (the exe with the game data inside, plus
                                      MultiverseRevival.Wonder.pak: the Wonder style, keep it next to the exe)
MultiverseRevival-{TAG}-Android.apk   Android 5.0+ phones, tablets and TV boxes
MultiverseRevival-{TAG}-WiiU.zip      Wii U with the Aroma homebrew environment

Install
-------
Windows
  1. Unzip into any folder you can write to (Desktop, Documents, a USB stick).
  2. Double-click MultiverseRevival.exe.
     If Windows SmartScreen says "Windows protected your PC", click
     "More info" then "Run anyway" (the exe isn't code-signed).
  Your levels and settings are saved next to the exe (or in
  %APPDATA%\MultiverseRevival if that folder is read-only).

Android (phone, tablet or TV box)
  1. Copy the .apk to the device (or download it there).
  2. Open it. Allow "Install unknown apps" for your file manager or browser
     when Android asks.
  3. TV box: it shows up in the apps list and on the Android TV home row.
  The APK is large (all the game data is inside it): you need about 2 GB free.
  If you installed an older test build, uninstall it first (a different signature).

Wii U (Aroma)
  1. Unzip MultiverseRevival-{TAG}-WiiU.zip to the ROOT of your SD card,
     so you end up with:
        SD:\wiiu\apps\MultiverseRevival.wuhb
        SD:\wiiu\apps\multiverse\MultiverseRevival.pak         (the game data, one file)
        SD:\wiiu\apps\multiverse\MultiverseRevival.Wonder.pak  (the Wonder style)
     If an older version left a Data folder and data_folders.txt in
     SD:\wiiu\apps\multiverse\, you can delete them: the pak replaces them.
  2. Put the SD card back in, boot Aroma, and start "Mario Multiverse" from
     the Wii U Menu.
  A log is written to SD:\wiiu\apps\multiverse\log.txt if something goes wrong.

Controls
--------
Windows - keyboard (change them in Options > Controls)
  Menus   arrows, Enter or Z = choose, Esc or X = back
  Level   arrows = move, Z = jump, X = run / fire, Enter or Esc = pause
          R = respawn, Tab = free camera
  Gamepads (Xbox / PlayStation / Switch pads) work too, see below.

Gamepad (Windows, Android TV boxes, Wii U)
  D-pad or left stick = move, A = jump, B or X = run / fire,
  Start (or Back / Select) = pause. Menus: D-pad + A = choose, B = back.
  Wii U: the GamePad and Pro Controller work like a gamepad.

Android TV remote
  D-pad = move / choose, OK = choose, Back = back / pause.
  A cheap Bluetooth or USB pad is much better for playing levels.

Android phone / tablet (touch)
  An on-screen d-pad (left), Jump (big) and Run / Fire buttons (right),
  Start top-right, Back top-left. Tap menus directly. The buttons fade
  after a few seconds without a touch and come back when you touch.

Known gaps (this is a beta)
---------------------------
- 23 of the 50 enemies only appear and animate: they don't have their full
  behaviour yet (e.g. Boo, Monty Mole, Rex, Pokey, Magikoopa, Chargin' Chuck,
  Bowser Jr., Boom Boom, Dry Bowser).
- Yoshi, the Shoe, the Clown Car and the shell helmets appear but can't be ridden.
- Some blocks (donut, flip, ice, on/off, P block) are solid only.
- Luigi, Toad and Peach are costumes; they play like Mario.
- Many rules are worked out from the original game and may feel a bit
  different from it in places.
- The Wii U build hasn't been tested on a real console yet. The touch
  controls haven't been tested on many phones yet.
- No Mac build yet (see below).

Every one of the 631 included levels loads and auto-plays without crashing.

Mac (planned, not built)
------------------------
The code already builds with CMake + SDL2, which work on macOS. To make a Mac build:
  Option A: build it on a Mac (a borrowed one is fine): install Xcode tools +
            Homebrew SDL2, run CMake, then pack the data into the .app bundle.
  Option B: GitHub Actions macOS runner: push the code to a PRIVATE GitHub
            repository (only Anthony can do this; the game data must stay out
            of the repo and be added in the build from a private download),
            and a workflow builds a universal .app and zips it.
Either way it would need a test on a real Mac before release.
