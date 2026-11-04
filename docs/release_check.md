# Release check

Every level of every data folder, loaded and auto-played headless: a run-right pass with periodic jumps (3600 ticks at 60 Hz = 60 s) and a standing-still pass (600 ticks). Each level runs in a guarded child process (crash filter + 40 s no-progress watchdog), the frame is drawn every 20 ticks. Tool: `tests/release_check.cpp`, run `build\mvr_release_check.exe <out> <data folders>` or `tools\ship.ps1 -ReleaseCheck`. Full list: `report.csv`. Run time 377 s.


> Full run of all 631 levels: 0 crashes, 0 hangs, 0 exceptions, 0 load errors, 0 NaN. Caveats: this report is from the first full run. Its 1327 CAMERA_OUT_OF_BOUNDS rows (2 levels: Demo neoarc_Invinsible!, v5.22 Download/-M9jdBCDGKRaYCXOysyz) are false positives: the checker compared against the main stage size while a sub-stage (wider) was active; the tool now reads the current stage size. UNKNOWN_OBJECT here means 'not in the editor palette' (many such ids, e.g. 1008, are handled by the game); the tool now also requires that no source file mentions the id. Both fixes are untested in a full rerun (a rerun takes about 35 min).

## Totals per version

| Version (data folder) | Levels run | Levels with a problem | CRASH | HANG | EXCEPTION | LOAD | ERROR_TEXT | NAN | CAMERA_OUT_OF_BOUNDS | PLAYER_OUT_OF_WORLD | SLOW_TICK | UNKNOWN_OBJECT | MISSING_SPRITE | MISSING_BGM | LOG | UNBUILT_OBJECT |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| SFMB-DEMO2.1 | 94 | 59 | 0 | 0 | 0 | 0 | 0 | 0 | 1093 | 0 | 0 | 105 | 28 | 0 | 31 | 203 |
| v7.8 | 247 | 162 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 239 | 23 | 8 | 24 | 336 |
| v5.22 | 290 | 190 | 0 | 0 | 0 | 0 | 0 | 0 | 234 | 0 | 0 | 270 | 26 | 15 | 27 | 446 |

Levels run: 631 of 631.

## CRASH (0)

none

## HANG (0)

none

## EXCEPTION (0)

none

## LOAD (0)

none

## ERROR_TEXT (0)

none

## NAN (0)

none

## CAMERA_OUT_OF_BOUNDS (1327)

- CAMERA_OUT_OF_BOUNDS: 1327 levels. First: [DEMO] neoarc_Invinsible!.sfmb_map (tick 146: run: camera 99,184 (level 512x1024)); [DEMO] neoarc_Invinsible!.sfmb_map (tick 147: run: camera 102,184 (level 512x1024)); [DEMO] neoarc_Invinsible!.sfmb_map (tick 148: run: camera 105,184 (level 512x1024)) ... full list in report.csv

## PLAYER_OUT_OF_WORLD (0)

none

## SLOW_TICK (0)

none

## UNKNOWN_OBJECT (614)

- type 1006 (x1) is not in the palette: 41 levels. First: Classic/1-1.sfmb_map (tick 0: type 1006 (x1) is not in the palette); Classic/1-2.sfmb_map (tick 0: type 1006 (x1) is not in the palette); Classic/2-1.sfmb_map (tick 0: type 1006 (x1) is not in the palette) ... full list in report.csv
- `Classic/6-2.sfmb_map` tick 0: type 1006 (x3) is not in the palette
- `Classic/6-2.map` tick 0: type 1006 (x3) is not in the palette
- `Classic/6-2.map` tick 0: type 1006 (x3) is not in the palette
- `Classic/8-4.sfmb_map` tick 0: type 1006 (x4) is not in the palette
- `Classic/8-4.map` tick 0: type 1006 (x4) is not in the palette
- `Classic/8-4.map` tick 0: type 1006 (x4) is not in the palette
- type 1008 (x1) is not in the palette: 64 levels. First: Classic/1-1.sfmb_map (tick 0: type 1008 (x1) is not in the palette); Classic/1-2.sfmb_map (tick 0: type 1008 (x1) is not in the palette); Classic/1-3.sfmb_map (tick 0: type 1008 (x1) is not in the palette) ... full list in report.csv
- type 1009 (x1) is not in the palette: 39 levels. First: Classic/1-2.sfmb_map (tick 0: type 1009 (x1) is not in the palette); Classic/2-2.sfmb_map (tick 0: type 1009 (x1) is not in the palette); Classic/4-2.sfmb_map (tick 0: type 1009 (x1) is not in the palette) ... full list in report.csv
- type 1014 (x1) is not in the palette: 17 levels. First: SuperMarioRetroReturn/3-3.map (tick 0: type 1014 (x1) is not in the palette); SuperMarioRetroReturn/3-5.map (tick 0: type 1014 (x1) is not in the palette); SuperMarioRetroReturn/5-1.map (tick 0: type 1014 (x1) is not in the palette) ... full list in report.csv
- `SuperMarioRetroReturn/3-1.map` tick 0: type 1014 (x12) is not in the palette
- `SuperMarioRetroReturn/3-1.map` tick 0: type 1014 (x12) is not in the palette
- `Classic/3-1.map` tick 0: type 1014 (x2) is not in the palette
- `Classic/3-1.map` tick 0: type 1014 (x2) is not in the palette
- `DevelopmentShowcase/Showcase161102.map` tick 0: type 1014 (x3) is not in the palette
- type 1014 (x4) is not in the palette: 10 levels. First: Classic/1-4.map (tick 0: type 1014 (x4) is not in the palette); Classic/2-4.map (tick 0: type 1014 (x4) is not in the palette); Classic/5-4.map (tick 0: type 1014 (x4) is not in the palette) ... full list in report.csv
- `Classic/4-4.map` tick 0: type 1014 (x5) is not in the palette
- `Classic/4-4.map` tick 0: type 1014 (x5) is not in the palette
- type 1014 (x6) is not in the palette: 4 levels. First: Classic/3-4.map (tick 0: type 1014 (x6) is not in the palette); Classic/8-4.map (tick 0: type 1014 (x6) is not in the palette); Classic/3-4.map (tick 0: type 1014 (x6) is not in the palette) ... full list in report.csv
- type 1015 (x1) is not in the palette: 12 levels. First: Classic/2-1.sfmb_map (tick 0: type 1015 (x1) is not in the palette); Classic/3-1.sfmb_map (tick 0: type 1015 (x1) is not in the palette); Classic/5-2.sfmb_map (tick 0: type 1015 (x1) is not in the palette) ... full list in report.csv
- type 1020 (x1) is not in the palette: 42 levels. First: [DEMO] JDFRG - Spooky Large Mansion.sfmb_map (tick 0: type 1020 (x1) is not in the palette); [DEMO] JDFRG - Welcome to snow Luigi.sfmb_map (tick 0: type 1020 (x1) is not in the palette); CandyNights/2-3.map (tick 0: type 1020 (x1) is not in the palette) ... full list in report.csv
- type 1020 (x10) is not in the palette: 6 levels. First: CandyNights/2-1.map (tick 0: type 1020 (x10) is not in the palette); CandyNights/Classic3-1.map (tick 0: type 1020 (x10) is not in the palette); NSMBWiiSuperWorld/5-2.map (tick 0: type 1020 (x10) is not in the palette) ... full list in report.csv
- type 1020 (x12) is not in the palette: 4 levels. First: CandyNights/1-3.map (tick 0: type 1020 (x12) is not in the palette); NSMBWiiSuperWorld/2-4.map (tick 0: type 1020 (x12) is not in the palette); CandyNights/1-3.map (tick 0: type 1020 (x12) is not in the palette) ... full list in report.csv
- `CandyNights/Classic2-2.map` tick 0: type 1020 (x14) is not in the palette
- `CandyNights/Classic2-2.map` tick 0: type 1020 (x14) is not in the palette
- `NSMBWiiSuperWorld/4-4.map` tick 0: type 1020 (x15) is not in the palette
- `NSMBWiiSuperWorld/4-4.map` tick 0: type 1020 (x15) is not in the palette
- type 1020 (x2) is not in the palette: 22 levels. First: CandyNights/2-4.map (tick 0: type 1020 (x2) is not in the palette); CandyNights/Classic1-4.map (tick 0: type 1020 (x2) is not in the palette); CandyNights/Classic2-4.map (tick 0: type 1020 (x2) is not in the palette) ... full list in report.csv
- `Download/-Ly4PZmXIkD2OcLa9HVm.map` tick 0: type 1020 (x21) is not in the palette
- `CandyNights/Classic2-1.map` tick 0: type 1020 (x25) is not in the palette
- `CandyNights/Classic2-1.map` tick 0: type 1020 (x25) is not in the palette
- `NSMBWiiSuperWorld/4-5.map` tick 0: type 1020 (x252) is not in the palette
- `NSMBWiiSuperWorld/4-5.map` tick 0: type 1020 (x252) is not in the palette
- type 1020 (x3) is not in the palette: 18 levels. First: CandyNights/1-4.map (tick 0: type 1020 (x3) is not in the palette); CandyNights/Classic1-1.map (tick 0: type 1020 (x3) is not in the palette); NSMBWiiSuperWorld/1-1.map (tick 0: type 1020 (x3) is not in the palette) ... full list in report.csv
- type 1020 (x4) is not in the palette: 9 levels. First: [DEMO] Toad Wants to Jump Higher.sfmb_map (tick 0: type 1020 (x4) is not in the palette); CandyNights/3-3.map (tick 0: type 1020 (x4) is not in the palette); NSMBWiiSuperWorld/6-2.map (tick 0: type 1020 (x4) is not in the palette) ... full list in report.csv
- `NSMBWiiSuperWorld/6-1.map` tick 0: type 1020 (x5) is not in the palette
- `Download/-ME4FcqPAOvBTdbj9bWA.map` tick 0: type 1020 (x5) is not in the palette
- `NSMBWiiSuperWorld/6-1.map` tick 0: type 1020 (x5) is not in the palette
- `NSMBWiiSuperWorld/3-3.map` tick 0: type 1020 (x54) is not in the palette
- `NSMBWiiSuperWorld/3-3.map` tick 0: type 1020 (x54) is not in the palette
- type 1020 (x6) is not in the palette: 14 levels. First: CandyNights/1-1.map (tick 0: type 1020 (x6) is not in the palette); CandyNights/2-2.map (tick 0: type 1020 (x6) is not in the palette); CandyNights/Classic1-2.map (tick 0: type 1020 (x6) is not in the palette) ... full list in report.csv
- type 1020 (x7) is not in the palette: 7 levels. First: Classic/8-3.sfmb_map (tick 0: type 1020 (x7) is not in the palette); CandyNights/1-2.map (tick 0: type 1020 (x7) is not in the palette); CandyNights/3-2.map (tick 0: type 1020 (x7) is not in the palette) ... full list in report.csv
- type 1020 (x9) is not in the palette: 5 levels. First: CandyNights/3-1.map (tick 0: type 1020 (x9) is not in the palette); CandyNights/Classic1-3.map (tick 0: type 1020 (x9) is not in the palette); CandyNights/3-1.map (tick 0: type 1020 (x9) is not in the palette) ... full list in report.csv
- type 1023 (x1) is not in the palette: 10 levels. First: Renamed/DesertAdventure.map (tick 0: type 1023 (x1) is not in the palette); Renamed/PipesHill.map (tick 0: type 1023 (x1) is not in the palette); SuperMarioBrosMultiDemo/1-2.map (tick 0: type 1023 (x1) is not in the palette) ... full list in report.csv
- type 1023 (x10) is not in the palette: 6 levels. First: NSMBWiiSuperWorld/2-6.map (tick 0: type 1023 (x10) is not in the palette); NSMBWiiSuperWorld/3-1.map (tick 0: type 1023 (x10) is not in the palette); NSMBWiiSuperWorld/3-8.map (tick 0: type 1023 (x10) is not in the palette) ... full list in report.csv
- type 1023 (x11) is not in the palette: 10 levels. First: CandyNights/Classic1-3.map (tick 0: type 1023 (x11) is not in the palette); MarioArcade/4-1.map (tick 0: type 1023 (x11) is not in the palette); NSMBWiiSuperWorld/2-1.map (tick 0: type 1023 (x11) is not in the palette) ... full list in report.csv
- `NSMBWiiSuperWorld/1-5.map` tick 0: type 1023 (x14) is not in the palette
- `NSMBWiiSuperWorld/1-5.map` tick 0: type 1023 (x14) is not in the palette
- type 1023 (x2) is not in the palette: 10 levels. First: Classic/3-1.sfmb_map (tick 0: type 1023 (x2) is not in the palette); CandyNights/1-2.map (tick 0: type 1023 (x2) is not in the palette); CandyNights/Classic1-2.map (tick 0: type 1023 (x2) is not in the palette) ... full list in report.csv
- `NSMBWiiSuperWorld/4-2.map` tick 0: type 1023 (x21) is not in the palette
- `NSMBWiiSuperWorld/4-2.map` tick 0: type 1023 (x21) is not in the palette
- `NSMBWiiSuperWorld/8-3.map` tick 0: type 1023 (x3) is not in the palette
- `NSMBWiiSuperWorld/8-3.map` tick 0: type 1023 (x3) is not in the palette
- `NSMBWiiSuperWorld/3-4.map` tick 0: type 1023 (x30) is not in the palette
- `NSMBWiiSuperWorld/3-4.map` tick 0: type 1023 (x30) is not in the palette
- `Download/-M971QfXWs7gqgopM8f5.map` tick 0: type 1023 (x4) is not in the palette
- type 1023 (x5) is not in the palette: 7 levels. First: CandyNights/1-3.map (tick 0: type 1023 (x5) is not in the palette); NSMBWiiSuperWorld/1-6.map (tick 0: type 1023 (x5) is not in the palette); NSMBWiiSuperWorld/3-2.map (tick 0: type 1023 (x5) is not in the palette) ... full list in report.csv
- `NSMBWiiSuperWorld/7-6.map` tick 0: type 1023 (x81) is not in the palette
- `NSMBWiiSuperWorld/7-6.map` tick 0: type 1023 (x81) is not in the palette
- `NSMBWiiSuperWorld/3-5.map` tick 0: type 1023 (x9) is not in the palette
- `Download/-MEJqr3VOePrEsd0O7BS.map` tick 0: type 1023 (x9) is not in the palette
- `NSMBWiiSuperWorld/3-5.map` tick 0: type 1023 (x9) is not in the palette
- type 1024 (x1) is not in the palette: 7 levels. First: CandyNights/Classic1-1.map (tick 0: type 1024 (x1) is not in the palette); CandyNights/Classic3-2.map (tick 0: type 1024 (x1) is not in the palette); Renamed/BulletWalkway.map (tick 0: type 1024 (x1) is not in the palette) ... full list in report.csv
- `NSMBWiiSuperWorld/4-7.map` tick 0: type 1024 (x14) is not in the palette
- `NSMBWiiSuperWorld/4-7.map` tick 0: type 1024 (x14) is not in the palette
- type 1024 (x20) is not in the palette: 6 levels. First: NSMBWiiSuperWorld/4-6.map (tick 0: type 1024 (x20) is not in the palette); NSMBWiiSuperWorld/4-8.map (tick 0: type 1024 (x20) is not in the palette); NSMBWiiSuperWorld/8-13.map (tick 0: type 1024 (x20) is not in the palette) ... full list in report.csv
- `NSMBWiiSuperWorld/4-4.map` tick 0: type 1024 (x22) is not in the palette
- `NSMBWiiSuperWorld/4-4.map` tick 0: type 1024 (x22) is not in the palette
- type 1024 (x3) is not in the palette: 5 levels. First: [DEMO] Tower and Fall.sfmb_map (tick 0: type 1024 (x3) is not in the palette); Renamed/Mushroom Forest.map (tick 0: type 1024 (x3) is not in the palette); Download/-Luk4UjQf8-aYGbzUfj7.map (tick 0: type 1024 (x3) is not in the palette) ... full list in report.csv
- type 1024 (x4) is not in the palette: 4 levels. First: CandyNights/Classic2-3.map (tick 0: type 1024 (x4) is not in the palette); MarioArcade/4-3.map (tick 0: type 1024 (x4) is not in the palette); CandyNights/Classic2-3.map (tick 0: type 1024 (x4) is not in the palette) ... full list in report.csv
- `NSMBWiiSuperWorld/4-3.map` tick 0: type 1024 (x5) is not in the palette
- `NSMBWiiSuperWorld/4-3.map` tick 0: type 1024 (x5) is not in the palette
- `MarioArcade/4-4.map` tick 0: type 1024 (x6) is not in the palette
- `MarioArcade/4-4.map` tick 0: type 1024 (x6) is not in the palette
- `MarioArcade/4-4.map` tick 0: type 1025 (x1) is not in the palette
- `MarioArcade/4-4.map` tick 0: type 1025 (x1) is not in the palette
- `NSMBWiiSuperWorld/8-1.map` tick 0: type 1025 (x17) is not in the palette
- `NSMBWiiSuperWorld/8-1.map` tick 0: type 1025 (x17) is not in the palette
- `NSMBWiiSuperWorld/8-15.map` tick 0: type 1025 (x2) is not in the palette
- `Download/-LZLMGh2rsVD75AZZDjv.map` tick 0: type 1025 (x2) is not in the palette
- `NSMBWiiSuperWorld/8-15.map` tick 0: type 1025 (x2) is not in the palette
- `NSMBWiiSuperWorld/8-11.map` tick 0: type 1025 (x22) is not in the palette
- `NSMBWiiSuperWorld/8-11.map` tick 0: type 1025 (x22) is not in the palette
- `NSMBWiiSuperWorld/8-5.map` tick 0: type 1025 (x23) is not in the palette
- `NSMBWiiSuperWorld/8-5.map` tick 0: type 1025 (x23) is not in the palette
- type 1025 (x24) is not in the palette: 4 levels. First: NSMBWiiSuperWorld/8-2.map (tick 0: type 1025 (x24) is not in the palette); NSMBWiiSuperWorld/8-7.map (tick 0: type 1025 (x24) is not in the palette); NSMBWiiSuperWorld/8-2.map (tick 0: type 1025 (x24) is not in the palette) ... full list in report.csv
- `NSMBWiiSuperWorld/8-4.map` tick 0: type 1025 (x25) is not in the palette
- `NSMBWiiSuperWorld/8-4.map` tick 0: type 1025 (x25) is not in the palette
- type 1025 (x4) is not in the palette: 5 levels. First: Classic/1-4.sfmb_map (tick 0: type 1025 (x4) is not in the palette); Classic/2-4.sfmb_map (tick 0: type 1025 (x4) is not in the palette); Classic/5-4.sfmb_map (tick 0: type 1025 (x4) is not in the palette) ... full list in report.csv
- `NSMBWiiSuperWorld/8-9.map` tick 0: type 1025 (x41) is not in the palette
- `NSMBWiiSuperWorld/8-9.map` tick 0: type 1025 (x41) is not in the palette
- `Classic/4-4.sfmb_map` tick 0: type 1025 (x5) is not in the palette
- `Classic/3-4.sfmb_map` tick 0: type 1025 (x6) is not in the palette
- `Classic/8-4.sfmb_map` tick 0: type 1025 (x6) is not in the palette
- type 2017 (x1) is not in the palette: 24 levels. First: Classic/2-1.sfmb_map (tick 0: type 2017 (x1) is not in the palette); Classic/3-1.sfmb_map (tick 0: type 2017 (x1) is not in the palette); Classic/4-2.sfmb_map (tick 0: type 2017 (x1) is not in the palette) ... full list in report.csv
- `DevelopmentShowcase/Showcase161102.map` tick 0: type 2019 (x1) is not in the palette
- type 2811 (x1) is not in the palette: 4 levels. First: SuperMarioRetroReturn/4-5.map (tick 0: type 2811 (x1) is not in the palette); SuperMarioRetroReturn/5-4.map (tick 0: type 2811 (x1) is not in the palette); SuperMarioRetroReturn/4-5.map (tick 0: type 2811 (x1) is not in the palette) ... full list in report.csv
- `SuperMarioRetroReturn/PG-1.map` tick 0: type 2812 (x1) is not in the palette
- `SuperMarioRetroReturn/PG-1.map` tick 0: type 2812 (x1) is not in the palette
- `SuperMarioRetroReturn/C-2.map` tick 0: type 2822 (x1) is not in the palette
- `SuperMarioRetroReturn/C-2.map` tick 0: type 2822 (x1) is not in the palette
- `BeamysOneScreenPuzzles/Level 2 (Very Easy).map` tick 0: type 2908 (x1) is not in the palette
- `BeamysOneScreenPuzzles/Level 2 (Very Easy).map` tick 0: type 2908 (x1) is not in the palette
- `SuperMarioRetroReturn/C-1.map` tick 0: type 2959 (x1) is not in the palette
- `SuperMarioRetroReturn/C-1.map` tick 0: type 2959 (x1) is not in the palette
- type 3005 (x1) is not in the palette: 6 levels. First: Classic/3-3.sfmb_map (tick 0: type 3005 (x1) is not in the palette); Classic/4-3.sfmb_map (tick 0: type 3005 (x1) is not in the palette); Classic/3-3.map (tick 0: type 3005 (x1) is not in the palette) ... full list in report.csv
- type 3005 (x2) is not in the palette: 6 levels. First: Classic/1-3.sfmb_map (tick 0: type 3005 (x2) is not in the palette); Classic/5-3.sfmb_map (tick 0: type 3005 (x2) is not in the palette); Classic/1-3.map (tick 0: type 3005 (x2) is not in the palette) ... full list in report.csv
- `Classic/3-2.sfmb_map` tick 0: type 3009 (x1) is not in the palette
- `Classic/3-2.map` tick 0: type 3009 (x1) is not in the palette
- `Classic/3-2.map` tick 0: type 3009 (x1) is not in the palette
- `Classic/8-2.sfmb_map` tick 0: type 3009 (x12) is not in the palette
- `Classic/8-2.map` tick 0: type 3009 (x12) is not in the palette
- `Classic/8-2.map` tick 0: type 3009 (x12) is not in the palette
- type 3009 (x2) is not in the palette: 9 levels. First: Classic/2-1.sfmb_map (tick 0: type 3009 (x2) is not in the palette); Classic/6-2.sfmb_map (tick 0: type 3009 (x2) is not in the palette); Classic/8-3.sfmb_map (tick 0: type 3009 (x2) is not in the palette) ... full list in report.csv
- type 3009 (x3) is not in the palette: 6 levels. First: Classic/7-3.sfmb_map (tick 0: type 3009 (x3) is not in the palette); Classic/8-1.sfmb_map (tick 0: type 3009 (x3) is not in the palette); Classic/7-3.map (tick 0: type 3009 (x3) is not in the palette) ... full list in report.csv
- type 3009 (x4) is not in the palette: 9 levels. First: Classic/5-1.sfmb_map (tick 0: type 3009 (x4) is not in the palette); Classic/7-1.sfmb_map (tick 0: type 3009 (x4) is not in the palette); Classic/8-4.sfmb_map (tick 0: type 3009 (x4) is not in the palette) ... full list in report.csv
- type 3009 (x5) is not in the palette: 6 levels. First: Classic/3-1.sfmb_map (tick 0: type 3009 (x5) is not in the palette); Classic/5-2.sfmb_map (tick 0: type 3009 (x5) is not in the palette); Classic/3-1.map (tick 0: type 3009 (x5) is not in the palette) ... full list in report.csv
- `Download/-MBCtU7lgJKqr3UElShZ.map` tick 0: type 3027 (x1) is not in the palette
- `CandyNights/Classic3-1.map` tick 0: type 3027 (x10) is not in the palette
- `CandyNights/Classic3-1.map` tick 0: type 3027 (x10) is not in the palette
- type 3027 (x2) is not in the palette: 7 levels. First: Renamed/BulletWalkway.map (tick 0: type 3027 (x2) is not in the palette); Renamed/PipesHill.map (tick 0: type 3027 (x2) is not in the palette); DevelopmentShowcase/Showcase161102.map (tick 0: type 3027 (x2) is not in the palette) ... full list in report.csv
- `SuperMarioRetroReturn/3-6.map` tick 0: type 3027 (x3) is not in the palette
- `SuperMarioRetroReturn/3-6.map` tick 0: type 3027 (x3) is not in the palette
- `SuperMarioRetroReturn/8-5.map` tick 0: type 3027 (x4) is not in the palette
- `SuperMarioRetroReturn/8-5.map` tick 0: type 3027 (x4) is not in the palette
- type 6012 (x1) is not in the palette: 22 levels. First: Classic/5-3.sfmb_map (tick 0: type 6012 (x1) is not in the palette); Classic/6-3.sfmb_map (tick 0: type 6012 (x1) is not in the palette); Classic/7-3.sfmb_map (tick 0: type 6012 (x1) is not in the palette) ... full list in report.csv
- type 6012 (x2) is not in the palette: 14 levels. First: Classic/2-2.sfmb_map (tick 0: type 6012 (x2) is not in the palette); Classic/2-3.sfmb_map (tick 0: type 6012 (x2) is not in the palette); Classic/7-2.sfmb_map (tick 0: type 6012 (x2) is not in the palette) ... full list in report.csv
- `MarioArcade/4-2.map` tick 0: type 6012 (x9) is not in the palette
- `MarioArcade/4-2.map` tick 0: type 6012 (x9) is not in the palette
- type 6014 (x3) is not in the palette: 4 levels. First: Classic/4-4.map (tick 0: type 6014 (x3) is not in the palette); Classic/8-4.map (tick 0: type 6014 (x3) is not in the palette); Classic/4-4.map (tick 0: type 6014 (x3) is not in the palette) ... full list in report.csv
- type 6014 (x4) is not in the palette: 4 levels. First: Classic/4-4.sfmb_map (tick 0: type 6014 (x4) is not in the palette); Classic/7-4.sfmb_map (tick 0: type 6014 (x4) is not in the palette); Classic/7-4.map (tick 0: type 6014 (x4) is not in the palette) ... full list in report.csv
- `Classic/8-4.sfmb_map` tick 0: type 6014 (x9) is not in the palette
- `Classic/4-4.sfmb_map` tick 0: type 6015 (x1) is not in the palette
- `Classic/7-4.sfmb_map` tick 0: type 6015 (x6) is not in the palette
- `Classic/7-4.map` tick 0: type 6015 (x6) is not in the palette
- `Classic/7-4.map` tick 0: type 6015 (x6) is not in the palette
- type 6034 (x1) is not in the palette: 6 levels. First: BeamysOneScreenPuzzles/Level 2 (Very Easy).map (tick 0: type 6034 (x1) is not in the palette); BeamysOneScreenPuzzles/Level 3 (Easy).map (tick 0: type 6034 (x1) is not in the palette); CandyNights/Classic1-1.map (tick 0: type 6034 (x1) is not in the palette) ... full list in report.csv
- `MarioArcade/error qffckzfcizvxieughknch.map` tick 0: type 6034 (x8) is not in the palette
- `Download/-LWOif5hWS_AYv7AsuYr.map` tick 0: type 6036 (x2) is not in the palette
- `Classic/7-4.sfmb_map` tick 0: type 6060 (x7) is not in the palette

## MISSING_SPRITE (77)

- backdrop layer FarBackgroundCastle (SMB/Castle): 29 levels. First: BeginnerBrothers/4.sfmb_map (tick 0: backdrop layer FarBackgroundCastle (SMB/Castle)); Classic/1-4.sfmb_map (tick 0: backdrop layer FarBackgroundCastle (SMB/Castle)); Classic/2-4.sfmb_map (tick 0: backdrop layer FarBackgroundCastle (SMB/Castle)) ... full list in report.csv
- `[DEMO] Tower and Fall.sfmb_map` tick 0: backdrop layer FarBackgroundGhostHouse (SMB/GhostHouse)
- `Download/-Lz5MqLJ2rA8x5hPtOHX.map` tick 0: backdrop layer FarBackgroundOverworld1 (YoshiIsland/Overworld)
- backdrop layer FarBackgroundUnderground (SMB/Underground): 31 levels. First: Classic/1-2.sfmb_map (tick 0: backdrop layer FarBackgroundUnderground (SMB/Underground)); Classic/4-2.sfmb_map (tick 0: backdrop layer FarBackgroundUnderground (SMB/Underground)); Classic/Bonus1.sfmb_map (tick 0: backdrop layer FarBackgroundUnderground (SMB/Underground)) ... full list in report.csv
- backdrop layer FarBackgroundUnderwater (SMB/Underwater): 15 levels. First: Classic/2-2.sfmb_map (tick 0: backdrop layer FarBackgroundUnderwater (SMB/Underwater)); Classic/7-2.sfmb_map (tick 0: backdrop layer FarBackgroundUnderwater (SMB/Underwater)); Classic/8-4Underwater.sfmb_map (tick 0: backdrop layer FarBackgroundUnderwater (SMB/Underwater)) ... full list in report.csv

## MISSING_BGM (23)

- `BeamysOneScreenPuzzles/Level 2 (Very Easy).map` tick 0: "3DWorld" (SMB3/3DWorld)
- `BeamysOneScreenPuzzles/Level 2 (Very Easy).map` tick 0: "3DWorld" (SMB3/3DWorld)
- `Download/-LZLMGh2rsVD75AZZDjv.map` tick 0: "3DWorld" (SMB3/3DWorld)
- "ClassicSnow" (SMB/ClassicSnow): 7 levels. First: Classic/7-1.map (tick 0: "ClassicSnow" (SMB/ClassicSnow)); Classic/3-1.map (tick 0: "ClassicSnow" (SMB/ClassicSnow)); Classic/3-2.map (tick 0: "ClassicSnow" (SMB/ClassicSnow)) ... full list in report.csv
- `SuperMarioRetroReturn/2-5.map` tick 0: "Gray" (SMBLL/Gray)
- `SuperMarioRetroReturn/2-5.map` tick 0: "Gray" (SMBLL/Gray)
- "IceLand" (SMA4/IceLand): 6 levels. First: SMB4/1-1.map (tick 0: "IceLand" (SMA4/IceLand)); SMB4/1-2.map (tick 0: "IceLand" (SMA4/IceLand)); SMB4/1-4.map (tick 0: "IceLand" (SMA4/IceLand)) ... full list in report.csv
- `SMB4/1-3.map` tick 0: "IceLand2" (SMA4/IceLand2)
- `SMB4/1-3.map` tick 0: "IceLand2" (SMA4/IceLand2)
- `MarioArcade/3-2.map` tick 0: "Mushroom" (MarioArcade/Mushroom)
- `MarioArcade/3-2.map` tick 0: "Mushroom" (MarioArcade/Mushroom)
- `Download/-MLKyB5rQC8oXOiF-5bx.map` tick 0: "Sky" (SMEW/Sky)

## LOG (82)

- `Classic/Bonus5.sfmb_map` tick 0: Stage 'Exit' not found next to C:\Users\Anthony\Downloads\SFMB-DEMO2.1\Resources\Map\Classic\Bonus5.sfmb_map
- `Classic/Bonus5.map` tick 0: Stage 'Exit' not found next to recovery\data\v5.22\Resources\Map\Classic\Bonus5.map
- `Classic/Bonus5.map` tick 0: Stage 'Exit' not found next to recovery\data\v7.8\Resources\Map\Classic\Bonus5.map
- Texture not found: FarBackgroundCastle: 29 levels. First: BeginnerBrothers/4.sfmb_map (tick 0: Texture not found: FarBackgroundCastle); Classic/1-4.sfmb_map (tick 0: Texture not found: FarBackgroundCastle); Classic/2-4.sfmb_map (tick 0: Texture not found: FarBackgroundCastle) ... full list in report.csv
- `[DEMO] Tower and Fall.sfmb_map` tick 0: Texture not found: FarBackgroundGhostHouse
- `Download/-Lz5MqLJ2rA8x5hPtOHX.map` tick 0: Texture not found: FarBackgroundOverworld1
- Texture not found: FarBackgroundUnderground: 33 levels. First: Classic/1-2.sfmb_map (tick 0: Texture not found: FarBackgroundUnderground); Classic/4-2.sfmb_map (tick 0: Texture not found: FarBackgroundUnderground); Classic/Bonus1.sfmb_map (tick 0: Texture not found: FarBackgroundUnderground) ... full list in report.csv
- Texture not found: FarBackgroundUnderwater: 15 levels. First: Classic/2-2.sfmb_map (tick 0: Texture not found: FarBackgroundUnderwater); Classic/7-2.sfmb_map (tick 0: Texture not found: FarBackgroundUnderwater); Classic/8-4Underwater.sfmb_map (tick 0: Texture not found: FarBackgroundUnderwater) ... full list in report.csv

## UNBUILT_OBJECT (objects placed in real levels whose behaviour is not built yet)

| Object | Levels using it |
|---|---|
| type 1019 Mushroom Island | 142 |
| type 6032 NPC | 84 |
| type 1013 Island | 74 |
| type 6025 OneWay Wall | 44 |
| type 3030 Fire Bro | 39 |
| type 3029 Boomerang Bro | 37 |
| type 3039 Wiggler | 34 |
| type 6024 Cannon | 32 |
| type 6035 Object Generator | 29 |
| type 6041 Light Block | 27 |
| type 1017 Enemy Stop | 26 |
| type 6028 Goal Box | 26 |
| type 3016 Lakitu | 23 |
| type 8001 Yoshi | 23 |
| type 6004 Bowser Fire Generator | 22 |
| type 3010 Blooper | 21 |
| type 3012 Red Cheep Cheep | 21 |
| type 3011 Cheep Cheep | 20 |
| type 6030 Conveyor Belt | 20 |
| type 6026 POW Block | 18 |
| type 6053 Camera Boundary | 18 |
| type 3022 Bob-omb | 17 |
| type 3045 Skewer | 16 |
| type 3023 Sledge Bro | 14 |
| type 1022 Message Block | 12 |
| type 3032 Bowser Jr. | 11 |
| type 6044 Animated Pixel Art | 11 |
| type 3033 Boo | 10 |
| type 8004 Shoe | 10 |
| type 1026 Wall | 8 |
| type 3042 Boom Boom | 8 |
| type 3060 Goombrat | 8 |
| type 6033 Burner | 8 |
| type 3035 Monty Mole | 7 |
| type 3041 Magikoopa | 7 |
| type 3034 Fish Bone | 6 |
| type 3036 Rocky Wrench | 6 |
| type 3044 Stretch | 5 |
| type 3051 Aggressive Piranha Plant | 4 |
| type 3083 Rex | 4 |
| type 6052 NPC (PixelArt) | 4 |
| type 3074 Goombud | 3 |
| type 3078 Heavy Fire Bro | 3 |
| type 6059 Magnet | 3 |
| type 3031 Chargin' Chuck | 2 |
| type 3068 Custom Enemy | 2 |
| type 6038 Wind | 2 |
| type 6039 Rain | 2 |
| type 6047 Red Pow Block | 2 |
| type 6062 On/Off Button | 2 |
| type 6063 Pixel Art Wall | 2 |
| type 6065 Crate | 2 |
| type 3075 Boulder | 1 |
| type 3082 Dry Bowser | 1 |
| type 3084 Jumping Piranha Plant | 1 |
| type 8006 Yoshi (Yellow) | 1 |
