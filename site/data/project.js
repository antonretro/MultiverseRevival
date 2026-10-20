// Multiverse Revival — site data. This file is the source of truth for the progress page.
// Plain JS (not JSON) so the site works when opened straight from disk (file://).
// Status values: "done" | "partial" | "todo".
window.MVR = {
  updated: "2026-10-20",

  builds: [
    { version: "5.22.0.4422", date: "2019-11-17", label: "2019 build", compiler: "VS2017 (14.16)", project: "MarioV3",
      shipsIn: "0.1.0, 0.1.1, 5.22, 7.8 packages", functions: 21691, classes: 559, status: "done",
      note: "Fully decompiled. Online layer intact (Firebase, glitch.me bots, updater)." },
    { version: "7.25.0.8512", date: "2023-09", label: "Seen in logs only", compiler: "?", project: "?",
      shipsIn: "not available", functions: null, classes: null, status: "todo",
      note: "Known from a bundled log: required the Discord desktop app." },
    { version: "7.8.0.6818", date: "2025-01", label: "Patched build", compiler: "?", project: "?",
      shipsIn: "made by the 5.22/7.8 patcher (not run)", functions: null, classes: null, status: "todo",
      note: "Known from a bundled log. HD rendering, light overlay." },
    { version: "8.3.2.101", date: "2025-08-31", label: "Demo 2.1", compiler: "VS2022 (14.44)", project: "SFMB-Demo",
      shipsIn: "SFMB-DEMO2.1", functions: 36194, classes: 1181, status: "partial",
      note: "Newest engine. Online layer compiled out. Ghidra analysis in progress." },
  ],

  // Recovery / rebuild progress, one row per subsystem.
  systems: [
    { area: "Recovery", name: "PE triage + toolchain",          status: "done",    doc: "../docs/phase1_toolchain.md" },
    { area: "Recovery", name: "Version comparison (2019 vs Demo 2.1)", status: "done", doc: "../docs/phase1b_demo2_comparison.md" },
    { area: "Recovery", name: "Ghidra: v5.22 functions + classes", status: "done",  doc: "../docs/subsystems_2019.md" },
    { area: "Recovery", name: "Ghidra: v8.3 functions + pseudocode (36,194; classes skipped)", status: "partial" },
    { area: "Recovery", name: "Online layer map (v5.22)",        status: "done",    doc: "../docs/network_2019.md" },
    { area: "Recovery", name: "PC/user data audit (v5.22)",      status: "done",    doc: "../docs/data_collection_2019.md" },
    { area: "Recovery", name: "Online layer + hidden strings (v8.3)", status: "partial", doc: "../docs/network_and_data_demo21.md" },
    { area: "Recovery", name: "Credits, versions, hidden content", status: "done",  doc: "../docs/credits_and_trivia.md" },

    { area: "Formats", name: "Levels .map (v0.9–v1.6: char-per-tile, hex, run-length, zlib; plain + encrypted)", status: "done" },
    { area: "Formats", name: "Levels .sfmb_map (bJson/MessagePack, v2.1–v2.4)", status: "done" },
    { area: "Formats", name: "Sprites .sprite (JSON frames)",    status: "done" },
    { area: "Formats", name: "Encrypted JSON (ThemeSettings, profiles)", status: "done" },
    { area: "Formats", name: "Replays (ReplayController)",       status: "todo" },
    { area: "Formats", name: "Themes / ThemeSettings (273 explicit, ~437 total)", status: "partial" },

    { area: "Rebuild", name: "Project layout + one-command build", status: "done", doc: "../docs/CONVENTIONS.md" },
    { area: "Rebuild", name: "Window 416×240, fixed 60 Hz loop, VSync", status: "done" },
    { area: "Rebuild", name: "Tile rendering + original ground auto-tiling", status: "done" },
    { area: "Rebuild", name: "Object sprites (enemies, items, map objects)", status: "todo" },
    { area: "Rebuild", name: "Level loading, all versions (290/290 v5.22, 94/94 v8.3)", status: "done" },
    { area: "Rebuild", name: "Player movement + physics",        status: "todo" },
    { area: "Rebuild", name: "Collision + map objects",          status: "todo" },
    { area: "Rebuild", name: "Enemies",                          status: "todo" },
    { area: "Rebuild", name: "Items + power-ups",                status: "todo" },
    { area: "Rebuild", name: "Game states (title, play, pause…)", status: "todo" },
    { area: "Rebuild", name: "Audio",                            status: "todo" },
    { area: "Rebuild", name: "Input (keyboard, gamepad, touch)", status: "todo" },
    { area: "Rebuild", name: "In-app level editor",              status: "todo" },
    { area: "Rebuild", name: "Revival server (stage sharing)",   status: "todo" },
    { area: "Rebuild", name: "macOS build",                      status: "todo" },
    { area: "Rebuild", name: "Android build",                    status: "todo" },
  ],

  // v5.22 code map (from docs/subsystems_2019.md).
  codeMap: [
    { name: "Enemies", classes: 47, functions: 768 },
    { name: "Map objects / blocks", classes: 61, functions: 505 },
    { name: "Game states", classes: 41, functions: 257 },
    { name: "Items / power-ups", classes: 23, functions: 234 },
    { name: "Core / game", classes: 15, functions: 195 },
    { name: "Effects", classes: 31, functions: 173 },
    { name: "Player / characters", classes: 14, functions: 151 },
    { name: "UI", classes: 20, functions: 150 },
    { name: "Vehicles", classes: 7, functions: 97 },
    { name: "Rendering", classes: 10, functions: 79 },
    { name: "Network / online", classes: 20, functions: 79 },
    { name: "Backgrounds / themes", classes: 16, functions: 58 },
    { name: "Projectiles", classes: 6, functions: 59 },
    { name: "Events / generators", classes: 4, functions: 53 },
    { name: "Input", classes: 4, functions: 27 },
    { name: "Audio", classes: 5, functions: 17 },
    { name: "Not yet assigned to a class", classes: 0, functions: 16786 },
  ],

  findings: [
    "Every \"0.1.x / 5.22 / 7.8\" download ships the same 2019 v5.22 exe. Higher versions exist only via the patcher or in logs.",
    "Demo 2.1 is engine v8.3 (Aug 2025), the newest build available, and a separate compile with online features removed.",
    "Custom C++ engine by neoarc (project started 2016-06-17), code name SFMB — Super Fan-made Mario Bros.",
    "The game runs at a 416×240 virtual resolution and a fixed 60 ticks per second.",
    "43 community levels from the dead online service survive in the packages' Download folders.",
    "Hidden: a developer TEST MENU, \"Horz/Vert God\" debug options, and four never-released internal tools.",
    "The official credits thank \"Someone who made 5.22/7.8 patcher\".",
  ],
};
