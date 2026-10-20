# Notes from neoarc's official SFMB wiki

Source: https://neoarc.github.io/wiki/sfmb_betatest/ (pages: Version History, Technologies, Roadmap; read 2026-10-20).
Summarised in our own words; read the wiki itself for the details.

## Version history: what each version added (useful to date features)

- 1.0 SMB1 clone · 2.0 custom game themes · 3.0 Stage World (sharing) · 3.2 far backgrounds · 3.6 Raccoon/Weird/Propeller
  · 3.7 helmets
- 4.0 enemies carry items · 4.2 new physics engine · 4.7 DirectInput gamepad, Galoomba, Stretch, Boo Buddies, Burner
  · 4.8 theme settings manager · 4.11 character selection
- 5.0 named animations · 5.1 PNG · 5.2–5.4 Discord · 5.6 joypad config · 5.13 custom BGM · 5.14 PixelArt
  · 5.15 light engine · 5.16 on/off blocks · 5.17 DirectX HD · 5.22 **avatar painter** (our 2019 build) · 5.23 extended
  enemy sprite · 5.24 DirectInput
- 6.0 new MapEditor UI · 6.1 speech points · 6.2 HP system · 6.3 theme settings improvements
- 7.0 network rework · 7.1 PixelArtX · 7.2 drawable liquid, lava sink · 7.3 shop & inventory · 7.4 avatar extended
  · 7.7 Challenge mode · **7.8 more display options** (the build found 2026-10-20) · 7.9 environments · 7.10 camera
  · 7.11 PixelArt NPC · 7.12 quick resize · 7.13 mini game · 7.15 alt menu BGM · 7.17 Banzai Bill · 7.18 super jump
  · 7.20 coloured variants · 7.21 live text editor · 7.23 death block · 7.24 Chargin' Chuck · 7.25 boundary warp
  · 7.26 stage intro v4 · 7.27 Mega Mario, Wario Land update, Mario Bros theme · 7.29 marimba blocks, Pokey, Heavy Bros
  · 7.30 protected stage packs, Sonic theme · 7.31 music block, NPC voice · 7.32 magnet
- 8.0 CustomEnemy, PixelArt tokens, custom scroll, GOOBERTOWN theme · 8.1 physics improvements · 8.3 performance
  (**Demo 2.1 is 8.3**)
- 9.0 GameTheme separation · 9.1 tile customisation (PixelArtBlock, CustomBlock) · 9.2 movable background objects
  · 9.3 CustomEnemy SFX · 9.4 SuperBall · 9.5 new PixelArt editor · 9.6 **slopes** · 9.7 Sidestepper
  → the live game went past every build we have; 9.x features exist nowhere in our files.

## Technologies (confirms / adds to our findings)

- C++17, Visual Studio 2015→2022; server and Discord bot in Node.js.
- Own core library "NaLib" ("Na" = NeoArc); bundled libs include msgpack, miniz, zlib, libpng, fmt, magic_enum,
  rapidjson, curl, catch2, Box2D (tried, unused), Discord SDK.
- Renderer: DirectX 9.1, later abstracted for OpenGL; letterboxing, pixel shaders (mostly colour conversion).
- **HD textures:** a file named `<texture>@2x` is loaded and drawn at 50% scale. (Todo for us.)
- Sprites drawn each frame sorted by Z-order.
- Joystick input is translated into keyboard input. FMOD for mp3/ogg/wav with loop points; BASS for MIDI music blocks.
- Scenes are a state machine. Map editor ribbon is built dynamically, with design-palette switching.
- A macOS build is listed under Application.

## Roadmap (ideas neoarc listed; good candidates for the "ultimate version")

World maps (SMB1 / SMB3 / SMW style + editor), online stage packs, ghost-run mode, galleries (themes, enemies,
users, PixelArt), Spike Top, frozen objects, tracks, shop/avatar extras, mini games, PixelArt-based custom objects,
enemies, blocks and costumes, playable Peach / Wario / Yoshi, aspect-ratio and borderless display options,
separate SFX channels.
