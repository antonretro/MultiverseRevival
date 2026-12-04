# Building Multiverse Revival for any system

Every build is **code only**. To play it, add the **Graphics Pack** (one file, `MultiverseRevival.pak`):
[download it here](https://drive.google.com/file/d/1yDMqE9YnEiktQAHmmdvgMUzJaWqYM5JR/view?usp=sharing), unzip it, and put the pak next to the game.

## The easiest way: let GitHub build it (no tools needed)
1. Click **Fork** on the repo page (top right). You now have your own copy.
2. Make your change (edit files right on GitHub, or on your PC and push).
3. Open the **Actions** tab of your fork > **Build** > **Run workflow** > **Run workflow**.
4. Wait about 10-20 minutes. Open the finished run and download the system you want under **Artifacts**:
   `windows`, `linux`, `macos`, `android`, `3ds`, `wiiu`, `wii`.

Every push also builds Windows + Linux automatically, so you see straight away if something broke.

## Building on your own PC

| System | You need | Command | Result |
|---|---|---|---|
| Windows | MinGW-w64 (g++), CMake, Ninja | `build.bat` | `build\MultiverseRevival.exe` |
| Linux | g++ or clang, CMake, Ninja, SDL2's X11/Wayland/ALSA dev packages (list in `.github/workflows/build.yml`) | `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build` | `build/MultiverseRevival` |
| macOS | Xcode command line tools, CMake, Ninja (`brew install cmake ninja`) | same as Linux | `build/MultiverseRevival.app` |
| New 3DS | devkitPro (devkitARM, libctru) | `python tools/build_3ds.py --cia` | `.3dsx` + `.cia` |
| Wii U | devkitPro (devkitPPC, wut, SDL2 for Wii U) | `python tools/build_wiiu.py` | `build/wiiu/MultiverseRevival.wuhb` |
| Wii | devkitPro (devkitPPC, libogc, SDL2 for Wii) | `python tools/build_wii.py` | `build/wii/apps/...` (Homebrew Channel) |
| Android | Android SDK + NDK, Java 17, Gradle | see the `android` job in `.github/workflows/build.yml` | `.apk` |

SDL2, SDL_image, SDL_mixer and the JSON library are downloaded by CMake on the first build (needs internet once).

## Where to put the Graphics Pack

| System | Put `MultiverseRevival.pak` here |
|---|---|
| Windows / Linux | next to the exe (`build\` if you built it yourself) |
| macOS | inside the app: right-click `MultiverseRevival.app` > Show Package Contents > `Contents/MacOS/` |
| New 3DS | `sd:/3ds/MultiverseRevival/` (make a 3DS pak with `tools/make_3ds_data.py`: it leaves out the HD pictures) |

On Windows the game also checks Downloads, Desktop and Documents and offers to move the pak for you.
(Android, Wii and Wii U builds from GitHub can't read the separate pak yet. That's being worked on; until then use the
ready-made downloads from the project page.)

## Tests
After building, run every `build/mvr_*tests` program. They must all pass before a pull request is merged.

## Making a release (maintainers)
Push a tag like `v1.0-beta5.2`. GitHub builds every system and publishes a **Release** with all the programs attached and
the Graphics Pack link in its notes.
