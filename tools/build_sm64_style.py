#!/usr/bin/env python3
"""Build the playable 'SM64' game style (Super Mario 64 Mario, power meter, item-box ? blocks, 64 sounds).

The art is rendered from YOUR OWN Super Mario 64 US ROM and an n64decomp/sm64 checkout by tools/sm64/make_sm64_style.py
(env SM64_ROM, SM64_DECOMP; from branch feature/sm64-style, first made for the Multiverse Mayhem video). This script
turns that output into the folder layout the game reads, in the play copy's own data folder:

    Data/SM64/Resources/GameThemes/SM64/ThemeSettings.json     ThemeVersion 2: one theme per 64 course, "PowerMeter": 8
    Data/SM64/Resources/GameThemes/SM64/Sprite/Mario<Form>.png + .sprite (+ @2x)   the 64 Mario, every form the same
    Data/SM64/Resources/GameThemes/SM64/Sprite/Tile<Course>.png (+ @2x)            Demo tiles + the course's 64 tiles
    Data/SM64/Resources/GameThemes/SM64/Sprite/FarBackground<Course>.png (+ @2x)   the course's skybox (or wall)
    Data/SM64/Resources/GameThemes/SM64/Sprite/PowerMeter0..8.png                  the HUD power meter
    Data/SM64/Resources/GameThemes/SM64/Sprite/E_<Enemy>.png + .sprite (+ @2x)     64 enemies (make_sm64_enemies.py)
    Data/SM64/Resources/GameThemes/SM64/Sound/*.wav                                64's sound effects + voice
    Data/SM64/Resources/Map/SM64 Test - 1-1.map                                    Classic 1-1 in the SM64 style
and puts Data\\SM64 after Data\\Demo 2.1 in data_folders.txt.

Nintendo-derived: everything written here stays out of git (the play copy, tools/sm64/cache/). Only code is in git.

Usage:
    python -I tools/build_sm64_style.py                      # render (if needed) + install into the Downloads play copy
    python -I tools/build_sm64_style.py --render             # re-render the 64 art first (slow: ~46 animations)
    python -I tools/build_sm64_style.py --art <folder>       # use an existing render (e.g. the video kit's art/themes/SM64)
    python -I tools/build_sm64_style.py --install <Data/SM64> --demo <Data/Demo 2.1>
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "sm64"))
from make_sm64_style import DEFAULT_THEME, THEME_MAP, THEMES  # noqa: E402  (the course table)
ART = HERE / "sm64" / "cache" / "SM64"
LIVE = Path(os.environ.get("USERPROFILE", "")) / "Downloads" / "Multiverse Revival"
STYLE = "SM64"
# Every Mario form gets the same 64 Mario (he never shrinks or changes outfit; hits cost power-meter wedges).
FORMS = ("Big", "Small", "Fire", "Ice", "Hammer", "Boomerang", "Raccoon", "Tanooki", "Frog", "Penguin",
         "Propeller", "Shell", "Cloud", "Weird")
# Game sound name -> the rendered 64 sound it uses (rendered names are the game's own; these add the aliases).
SOUND_ALIAS = {"Stomp": "Pressed", "PowerDown": "HPLose", "HPGet": "Coin", "HPMaxGet": "1UP"}


def render(art: Path) -> None:
    env = dict(os.environ, SM64_OUT=str(art))
    subprocess.run([sys.executable, "-I", str(HERE / "sm64" / "make_sm64_style.py")], check=True, env=env)


def over_base(base: Path, top: Path, scale: int) -> Image.Image:
    """64's tiles over the Demo's SMB sheet: tiles the 64 sheet leaves empty keep the SMB art (pipes, coins, …)."""
    sheet = Image.open(base).convert("RGBA")
    if scale != 1:
        sheet = sheet.resize((sheet.width * scale, sheet.height * scale), Image.NEAREST)
    t = Image.open(top).convert("RGBA")
    out = sheet.copy()
    out.alpha_composite(t.crop((0, 0, min(t.width, out.width), min(t.height, out.height))))
    return out


# Enemy type -> its E_ sheet name (game/objects/Enemy.cpp Enemy::sheetKey); types sharing a sheet are listed together.
ENEMY_SHEETS = {3001: "Goomba", 3002: "Koopa", 3004: "RedKoopa", 3022: "Bobomb", 3003: "PiranhaPlant",
                3021: "ChainChomp", 3024: "Thwomp", 3033: "Boo", 3019: "BulletBill"}


def unsupported_enemies(sprite: Path) -> list[int]:
    """Every enemy type in the editor palette (30xx in game/editor/PaletteData.cpp) without a 64 E_ sheet here."""
    src = HERE.parent / "game" / "editor" / "PaletteData.cpp"
    if not src.exists():
        return []
    import re
    types = sorted({int(t) for t in re.findall(r"\{(30\d\d), \"", src.read_text(encoding="utf-8"))})
    have = {t for t, n in ENEMY_SHEETS.items() if (sprite / f"E_{n}.sprite").exists()}
    return [t for t in types if t not in have]


def build(art: Path, demo: Path, out: Path) -> None:
    style = out / "Resources" / "GameThemes" / STYLE
    sprite, sound = style / "Sprite", style / "Sound"
    for d in (sprite, sound):
        d.mkdir(parents=True, exist_ok=True)

    for form in FORMS:
        for ext in (".png", ".sprite", "@2x.png"):
            src = art / f"MarioBig{ext}"
            if src.exists():
                shutil.copy2(src, sprite / f"Mario{form}{ext}")
    for n in range(9):
        shutil.copy2(art / f"PowerMeter{n}.png", sprite / f"PowerMeter{n}.png")
    for f in art.glob("E_*"):  # 64 enemies (tools/sm64/make_sm64_enemies.py): the game's per-enemy E_<Name> sheets
        shutil.copy2(f, sprite / f.name)

    for old in list(sprite.glob("Tile*.png")) + list(sprite.glob("FarBackground*.png")):
        old.unlink()  # an earlier install's themes (e.g. the first TileOverworld) would show up as extra themes
    for name, th in THEMES.items():
        # under the 64 tiles: the Demo sheet of the built-in theme it plays like (pipes etc. until those get 64 art)
        base = demo / "Resources" / "Sprite" / f"Tile{th['music']}.png"
        if not base.exists():
            base = demo / "Resources" / "Sprite" / "TileOverworld.png"
        over_base(base, art / f"Tile{name}.png", 1).save(sprite / f"Tile{name}.png", optimize=True)
        if (art / f"Tile{name}@2x.png").exists():
            over_base(base, art / f"Tile{name}@2x.png", 2).save(sprite / f"Tile{name}@2x.png", optimize=True)
        for f in (f"FarBackground{name}.png", f"FarBackground{name}@2x.png"):
            if (art / f).exists():
                shutil.copy2(art / f, sprite / f)

    for w in (art / "Sound").glob("*.wav"):
        shutil.copy2(w, sound / w.name)
    for name, src in SOUND_ALIAS.items():
        if (sound / f"{src}.wav").exists() and not (sound / f"{name}.wav").exists():
            shutil.copy2(sound / f"{src}.wav", sound / f"{name}.wav")

    settings = {
        "FullName": "Super Mario 64",
        "DefaultTheme": DEFAULT_THEME,
        # One theme per 64 course, drawn the 2019 way (Tile<Name> / FarBackground<Name>, "MvrLegacy"); Environment 1 =
        # water physics, BGM = the base style's music for it (engine/assets/Theme.cpp, ours).
        "ThemeVersion": 2,
        "GameThemeDefinitions": {"ThemeDefinition": [
            {"Name": n, "MvrLegacy": True, "Environment": th.get("env", 0), "BGM": th["music"]} for n, th in THEMES.items()]},
        # Themes this style lacks map to its closest course (engine/assets/StyleCatalog.cpp canonical, ours).
        "MvrThemeMap": [list(kv) for kv in THEME_MAP],
        "MvrThemeDefault": DEFAULT_THEME,
        "BaseTheme": "SMB",
        "ColorSky": 0x5C94FC,
        "ColorWater": 0x2038EC,
        "ColorUnderground": 0x000000,
        # Ours: 64's power meter instead of power-up sizes - HP mode with 8 wedges, a hit costs one, Mario never shrinks.
        "PowerMeter": 8,
    }
    # Never SMB art in this style (Anthony): enemies with no 64 sheet are hidden from the editor palette.
    unsupported = unsupported_enemies(sprite)
    if unsupported:
        settings["UnsupportedTypes"] = ",".join(map(str, unsupported))
    (style / "ThemeSettings.json").write_text(json.dumps(settings, indent=2) + "\n", encoding="utf-8")
    print(f"  {STYLE}: {len(list(sprite.glob('*.png')))} pictures, {len(list(sound.glob('*.wav')))} sounds -> {style}")


def make_test_level(demo: Path, out: Path) -> None:
    try:
        import msgpack
    except ImportError:
        print("  ! msgpack not installed; skipping test level")
        return
    src = demo / "Resources" / "Map" / "Classic" / "1-1.sfmb_map"
    if not src.exists():
        print(f"  ! no test level source at {src}")
        return
    data = src.read_bytes()
    level = msgpack.unpackb(data[data.index(b"|") + 1:], raw=False)
    level.update({"GameTheme": STYLE, "Theme": "Overworld", "Title": f"{STYLE} Test - 1-1",
                  "UniqueId": f"{STYLE.lower()}-test-1-1"})
    dst = out / "Resources" / "Map" / f"{STYLE} Test - 1-1.map"
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_text(json.dumps(level, indent=1, ensure_ascii=False), encoding="utf-8")
    print(f"  test level: {dst}")


def add_data_folder(live: Path) -> None:
    """Put Data\\SM64 after Data\\Demo 2.1 in data_folders.txt (idempotent, backup once)."""
    path = live / "data_folders.txt"
    if not path.exists():
        print(f"  ! no data_folders.txt at {path}")
        return
    text = path.read_text(encoding="utf-8-sig")
    if "Data\\SM64" in text or "Data/SM64" in text:
        return
    lines = text.splitlines()
    at = next((i + 1 for i, l in enumerate(lines) if l.strip() == "Data\\Demo 2.1"), len(lines))
    lines.insert(at, "Data\\SM64")
    backup = path.with_suffix(".txt.bak")
    if not backup.exists():
        shutil.copy2(path, backup)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"  added Data\\SM64 to {path}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--art", type=Path, default=ART, help="rendered 64 art (make_sm64_style.py output)")
    ap.add_argument("--render", action="store_true", help="re-render the 64 art first")
    ap.add_argument("--live", type=Path, default=LIVE, help="play copy (has data_folders.txt)")
    ap.add_argument("--install", type=Path, help="style data folder (default <live>/Data/SM64)")
    ap.add_argument("--demo", type=Path, help="Demo 2.1 data folder (default <live>/Data/Demo 2.1)")
    a = ap.parse_args()
    install = a.install or a.live / "Data" / STYLE
    demo = a.demo or a.live / "Data" / "Demo 2.1"
    if a.render or not (a.art / "MarioBig.png").exists():
        print(f"rendering the 64 art into {a.art} (your own ROM: SM64_ROM / SM64_DECOMP)")
        render(a.art)
    if a.render or not any(a.art.glob("E_*.sprite")):
        env = dict(os.environ, SM64_OUT=str(a.art))
        subprocess.run([sys.executable, "-I", str(HERE / "sm64" / "make_sm64_enemies.py")], check=True, env=env)
    if not demo.exists():
        sys.exit(f"Demo data folder not found: {demo}")
    print(f"building {STYLE} in {install}")
    build(a.art, demo, install)
    make_test_level(demo, install)
    if a.install is None:
        add_data_folder(a.live)
    print("done")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
