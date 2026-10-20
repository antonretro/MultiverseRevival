# Conventions

## Layout (one folder per subsystem)

```
app/         main() — starts the app, picks Play / Editor / Settings mode
engine/      reusable, game-agnostic code
  core/      game loop, fixed 60 Hz timing, logging, config
  platform/  SDL2 window, files/paths, OS differences (Windows / macOS / Linux / Android)
  render/    sprite batching, textures, 416x240 virtual screen, scaling
  audio/     music + sound effects
  input/     keyboard / gamepad / touch → game actions
  assets/    loaders: .sprite (JSON), .map (JSON), .sfmb_map (bJson/MessagePack), themes
game/        Mario Multiverse rules
  objects/   GameObjectBase and every enemy / item / block / effect (one class per file)
  player/    Mario, Luigi, Peach, Toad, power-up forms
  physics/   movement, gravity, collision
  states/    GameState* (Title, Play, Pause, Die, Goal…), one per file
  ui/        HUD and menus
editor/      in-app level editor (and later the sprite editor)
tests/       automated checks (physics numbers vs the original, file format round-trips)
docs/        notes, reports, findings
recovery/    analysis tools; binaries, Ghidra output and logs stay local (git-ignored)
```

## Naming

- File names match the class: `game/objects/Goomba.cpp` holds `class Goomba`.
- Keep the original class names (from RTTI) so code maps 1:1 to the decompiled build.

## Tracing back to the original

Every reconstructed function carries a header comment:

```cpp
// Original: Goomba::Process @ 0x0051A2C0 (v5.22) / @ 0x00XXXXXX (v8.3)
// Status: confirmed | inferred | guess — one line on what's uncertain
```

- **confirmed**: behaviour checked against the original (constants, branches).
- **inferred**: structure clear from the decompile, details not yet verified in-game.
- **guess**: placeholder behaviour; must be revisited.
- Never paste Ghidra output into `engine/` or `game/`. Rewrite it as clean code.

## Building

One command, from the repo root:

- Windows: `build.bat` (or `build.bat run`)
- macOS / Linux: `./build.sh` (or `./build.sh run`)

Dependencies (SDL2, etc.) are fetched automatically by CMake into `build/` (git-ignored).

## Git

- Small commits, one topic each, message says what and why.
- Never commit original game files or assets (see `.gitignore`). Your own art may be force-added.
