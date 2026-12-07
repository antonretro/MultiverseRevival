#!/usr/bin/env python3
"""Build the playable 'Wonder' test game style (Super Mario Bros. Wonder, Ground theme only (W1 grassland, theme id Overworld)).

The art and audio come from YOUR OWN Wonder game card dump through tools/wonder/make_wonder_style.py (env WONDER_XCI,
WONDER_KEYS). This script puts that output into the folder layout the game reads, in the play copy's own data folder:

    Data/Wonder/Resources/GameThemes/Wonder/ThemeSettings.json   one theme, "Overworld" (the W1 grassland); NSMBU physics; BaseTheme NSMBU
    Data/Wonder/Resources/GameThemes/Wonder/Sprite/TileOverworld(.png|@2x.png), FarBackgroundOverworld(...)
    Data/Wonder/Resources/GameThemes/Wonder/BGM/*.ogg (+ Overworld.bgm loop points), Sound/*.wav
    Data/Wonder/Resources/Map/Wonder Test - 1-1.map              Classic 1-1 in the Wonder style
and puts Data\\Wonder after Data\\Demo 2.1 in data_folders.txt.

Mario (big / small / fire), the Goomba and the coin / mushroom / 1-up / fire flower are rendered from Wonder's 3D
models (tools/wonder/make_wonder_actors.py); every other form, enemy and item comes from the BaseTheme, New Super Mario
Bros. U (v7.8's HD sheets).

Nintendo-derived: everything written here stays out of git (the play copy, tools/wonder/cache/). Only code is in git.

    python -I tools/build_wonder_style.py                  # render (if needed) + install into the Downloads play copy
    python -I tools/build_wonder_style.py --render         # re-render first
    python -I tools/build_wonder_style.py --install <Data/Wonder> --demo <Data/Demo 2.1>
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ART = HERE / "wonder" / "cache" / "Wonder"
LIVE = Path(os.environ.get("USERPROFILE", "")) / "Downloads" / "Multiverse Revival"
STYLE = "Wonder"
THEME = "Overworld"   # W1 Pipe-Rock Plateau grassland = the game's Ground theme (Anthony, 2026-12-01)

# Style rules copied from v7.8's NSMBU ThemeSettings (the closest released style: HD, SMW physics); ours on top.
SETTINGS = {
    "FullName": "Super Mario Bros. Wonder",
    "Theme": STYLE,
    "DefaultTheme": THEME,
    "ThemeVersion": 2,
    "BaseTheme": "NSMBU",
    "MvrExperimental": True,      # Anthony 2026-12-01: Wonder is an experimental style, worked on after 1.0 (the
                                  # style picker doesn't read this yet: a small engine change shows the tag)
    "PhysicsMode": "smw",
    "EnemySpriteVersion": 2,
    "MarioSpriteVersion": 3,
    "ControllableObjectBigHeight": 32,
    "ControllableObjectSmallHeight": 16,
    "MarioMinimumSpeedForRun": 3.109999895095825,
    "MarioUsesSameSpeedForRunAnimation": True,
    "SupportedPowerUps": "Ice,Ice",
    "UnsupportedTypes": "2042,3049,3054,3064",
    "UseClimbBackForVine": True,
    "ObjectShadow": False,
    "HUDTextWidth": 10,
    "ColorSky": -12540680,          # 0xFF40A4F8, the W1 grassland sky top (ours)
    "ColorWater": -12566273,
    "ColorUnderground": -16777216,
    "ColorPoisonDust": -2008835,
    # The one theme (Mario Maker rule: a style shows only the themes it has). Drawn the 2019 way: Tile<Name> /
    # FarBackground<Name> ("MvrLegacy"); BGM "Overworld" = this style's BGM/Overworld.ogg (Wonder's grassland course).
    "GameThemeDefinitions": {"ThemeDefinition": [
        {"Name": THEME, "MvrLegacy": True, "Environment": 0, "BGM": "Overworld"}]},
    # Every other theme name (other styles' levels opened in this style) plays as the W1 grassland (Overworld).
    # Keyword (in the lower-case theme name of a level from another style) -> the Wonder theme that plays it.
    "MvrThemeMap": [["ghost", "GhostHouse"], ["airship", "AirShip"], ["castle", "Castle"], ["tower", "Tower"],
                    ["sunken", "Underwater"], ["water", "Underwater"], ["volcano", "Volcano"], ["lava", "Volcano"],
                    ["ice", "IceCave"], ["snow", "Snow"], ["desert", "Desert"], ["beach", "Beach"],
                    ["forest", "Forest"], ["mushroom", "Mushroom"], ["autumn", "Autumn"], ["sewer", "Sewer"],
                    ["pipe", "Underground"], ["cave", "Underground"], ["under", "Underground"], ["mountain", "Mountain"],
                    ["waterfall", "Mountain"], ["sky", "SkyLand"], ["space", "SkyLand"], ["athletic", "SkyLand"],
                    ["gray", "Castle"]],
    "MvrThemeDefault": THEME,
}


def render(force: bool) -> None:
    if force or not (ART / "Sprite" / f"Tile{THEME}.png").exists():
        subprocess.run([sys.executable, "-I", str(HERE / "wonder" / "make_wonder_style.py")], check=True)
    # Wonder Mario (big / small / fire), Goomba and items from the 3D models (slow: a few minutes)
    if force or not (ART / "themes.json").exists():
        subprocess.run([sys.executable, "-I", str(HERE / "wonder" / "make_wonder_themes.py")], check=True)
    if force or not (ART / "Sprite" / "MarioBig.sprite").exists():
        subprocess.run([sys.executable, "-I", str(HERE / "wonder" / "make_wonder_actors.py")], check=True)


def _settings() -> dict:
    """SETTINGS, plus the depth layers when the art has them: the theme becomes a layered one (Layers + one
    BgLayerDefinition per band, its ScrollRatio from its depth, anchored to the level bottom)."""
    st = json.loads(json.dumps(SETTINGS))
    lj = ART / "layers.json"
    if lj.exists():
        ratios = json.loads(lj.read_text())
        order = ["WonderSky", "WonderFar", "WonderMid", "WonderNear"]
        names = [n for n in order if n in ratios]
        theme = st["GameThemeDefinitions"]["ThemeDefinition"][0]
        theme.pop("MvrLegacy", None)
        theme.update({"Layers": ",".join(names), "Background": "Overworld"})
        st["GameThemeDefinitions"]["BgLayerDefinition"] = [
            {"Name": n, "ScrollRatio": ratios[n], "ScrollRatioY": ratios[n], "FixedTo": 1} for n in names]
    tj = ART / "themes.json"
    if tj.exists():     # the other worlds (tools/wonder/make_wonder_themes.py): one legacy Tile / FarBackground theme each
        st["GameThemeDefinitions"]["ThemeDefinition"] += json.loads(tj.read_text())
    return st


def grade(path: Path) -> None:
    """Wonder's colour grade, once per install (the cache stays ungraded, so rebuilding never stacks it): a gentle
    contrast lift, a touch more saturation and warmth. Ours, matched by eye to W1-1 screenshots."""
    from PIL import Image
    import numpy as np
    im = Image.open(path)
    if im.mode not in ("RGBA", "RGB"):
        im = im.convert("RGBA")
    a = np.asarray(im).astype(float) / 255.0
    rgb = a[..., :3]
    rgb = 0.5 + (rgb - 0.5) * 1.06                                       # contrast
    g = rgb.mean(-1, keepdims=True)
    rgb = g + (rgb - g) * 1.06                                           # saturation
    rgb = rgb * np.array([1.02, 1.0, 0.975])                             # warm
    a[..., :3] = rgb
    Image.fromarray((a.clip(0, 1) * 255).astype(np.uint8), im.mode).save(path, optimize=True)


def build(out: Path) -> None:
    style = out / "Resources" / "GameThemes" / STYLE
    for sub in ("Sprite", "BGM", "Sound"):
        dst = style / sub
        if dst.exists():
            shutil.rmtree(dst)
        shutil.copytree(ART / sub, dst)
    for png in (style / "Sprite").glob("*.png"):
        grade(png)
    (style / "ThemeSettings.json").write_text(json.dumps(_settings(), indent=2) + "\n", encoding="utf-8")
    print(f"  {STYLE}: {len(list((style / 'Sprite').glob('*.png')))} pictures, "
          f"{len(list((style / 'Sound').glob('*.wav')))} sounds, {len(list((style / 'BGM').glob('*.ogg')))} songs -> {style}")


# Test levels: Classic 1-1, 2-1 (Piranha Plants, Koopas) and the long 8-1 (62 enemies) in the Wonder style.
TEST_LEVELS = ("1-1", "2-1", "8-1")


def make_test_level(demo: Path, out: Path) -> None:
    try:
        import msgpack
    except ImportError:
        print("  ! msgpack not installed; skipping test levels")
        return
    for name in TEST_LEVELS:
        src = demo / "Resources" / "Map" / "Classic" / f"{name}.sfmb_map"
        if not src.exists():
            print(f"  ! no test level source at {src}")
            continue
        data = src.read_bytes()
        level = msgpack.unpackb(data[data.index(b"|") + 1:], raw=False)
        level.update({"GameTheme": STYLE, "Theme": THEME, "Title": f"{STYLE} Test - {name}",
                      "UniqueId": f"wonder-test-{name}"})
        dst = out / "Resources" / "Map" / f"{STYLE} Test - {name}.map"
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_text(json.dumps(level, indent=1, ensure_ascii=False), encoding="utf-8")
        print(f"  test level: {dst.name}")


def add_data_folder(live: Path) -> None:
    """Put Data\\Wonder after Data\\Demo 2.1 in data_folders.txt (idempotent, backup once)."""
    path = live / "data_folders.txt"
    if not path.exists():
        print(f"  ! no data_folders.txt at {path}")
        return
    text = path.read_text(encoding="utf-8-sig")
    if "Data\\Wonder" in text or "Data/Wonder" in text:
        return
    lines = text.splitlines()
    at = next((i + 1 for i, l in enumerate(lines) if l.strip() == "Data\\Demo 2.1"), len(lines))
    lines.insert(at, "Data\\Wonder")
    backup = path.with_suffix(".txt.bak")
    if not backup.exists():
        shutil.copy2(path, backup)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"  added Data\\Wonder to {path}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--render", action="store_true", help="re-render the Wonder art first")
    ap.add_argument("--live", type=Path, default=LIVE, help="play copy (has data_folders.txt)")
    ap.add_argument("--install", type=Path, help="style data folder (default <live>/Data/Wonder)")
    ap.add_argument("--demo", type=Path, help="Demo 2.1 data folder (default <live>/Data/Demo 2.1)")
    a = ap.parse_args()
    install = a.install or a.live / "Data" / STYLE
    demo = a.demo or a.live / "Data" / "Demo 2.1"
    if not demo.exists():
        sys.exit(f"Demo data folder not found: {demo}")
    os.environ.setdefault("MVR_DEMO", str(demo))
    render(a.render)
    print(f"building {STYLE} in {install}")
    build(install)
    make_test_level(demo, install)
    if a.install is None:
        add_data_folder(a.live)
    print("done")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
