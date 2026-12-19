#!/usr/bin/env python3
"""Build the SML1 (and SML1GB) playable style from the labeled asset pack.

The pack is a GameMaker-style set of loose ``spr_*`` strips.  The labeler in
``tools/asset_labeler`` records which strip is which; this script turns those
answers into the folder layout the engine already understands:

    Resources/GameThemes/SML1/Sprite/TileOverworld.png
    Resources/GameThemes/SML1/Sprite/FarBackgroundOverworld.png
    Resources/GameThemes/SML1/BGM/Overworld.ogg
    Resources/GameThemes/SML1/Sound/JumpSmall.ogg
    Resources/GameThemes/SML1/ThemeSettings.json

The style is deliberately a *legacy* style (``ThemeVersion`` 1): the eight
built-in theme names, ``Tile<Name>.png`` and ``FarBackground<Name>.png``.  The
engine's modern ThemeDefinition path is left alone.

Tile IDs are the engine's, confirmed from the Demo 2.1 data:

    1  brick          2  question block     3  used block       5  hard block
    14 pipe top-left  15 pipe top-right     30 pipe body-left   31 pipe body-right
    121 logical ground -> 184..254 shaped ground (GroundAutoTile)

The ground strip is a 95-frame sheet of edge/corner/highlight pieces.  The
mapping below is inferred from the Demo's GroundAutoTile rule table (which
neighbour is exposed) and then matched by eye to the pack's frames.  Frame 44
is the plain dark fill; frame 0 is the light-top surface; frame 2 the light
bottom; 1/3 the right/left edges; 8/9/10/11 the outer corners.

Usage:
    python tools/build_sml1_style.py
    python tools/build_sml1_style.py --install "C:/.../Data/SML1" --demo "C:/.../Data/Demo 2.1"
    python tools/build_sml1_style.py --no-gb --dry-run

Original art is Nintendo's and is never written into the repository; this
script only writes into the user's private play data folder.
"""
from __future__ import annotations

import argparse
import base64
import json
import os
import re
import shutil
import sys
import zlib
from pathlib import Path

try:
    from PIL import Image
except ImportError:  # pragma: no cover - the build machine has Pillow
    sys.exit("Pillow is required: python -m pip install pillow")

try:
    import msgpack
except ImportError:  # pragma: no cover - only needed for the test level
    msgpack = None

# ---------------------------------------------------------------------------
# Paths and names
# ---------------------------------------------------------------------------

HERE = Path(__file__).resolve().parent
REPO = HERE.parent
LABELS = HERE / "asset_labeler" / "labels.json"

DEFAULT_TEXTURES = Path(os.environ.get("LOCALAPPDATA", "")) / "Temp" / "sml-pack" / "textures"
DEFAULT_SOUNDS = Path(os.environ.get("LOCALAPPDATA", "")) / "Temp" / "sml-pack" / "style" / "SML1 Style" / "Sounds"
DEFAULT_LIVE = Path(os.environ.get("USERPROFILE", "")) / "Downloads" / "Multiverse Revival"
DEFAULT_DEMO = DEFAULT_LIVE / "Data" / "Demo 2.1"

# The engine's eight legacy theme names, in the order the original builder
# declares them.  The base tile sheet name on disk differs in case for a few
# themes, so keep the mapping explicit.
THEMES = ["Overworld", "Underground", "Castle", "Underwater", "Ghosthouse", "AirShip", "Snow", "Athletic"]

BASE_TILE = {
    "Overworld": "TileOverworld.png",
    "Underground": "TileUnderground.png",
    "Castle": "TileCastle.png",
    "Underwater": "TileUnderWater.png",
    "Ghosthouse": "TileGhostHouse.png",
    "AirShip": "TileAirShip.png",
    "Snow": "TileSnow.png",
    "Athletic": "TileAthletic.png",
}

BACKGROUND_KEY = {
    "Overworld": "bg_overworld",
    "Underground": "bg_underground",
    "Castle": "bg_castle",
    "Underwater": "bg_underwater",
    "Ghosthouse": "bg_ghost",
    "AirShip": "bg_airship",
    "Snow": "bg_snow",
    "Athletic": "bg_athletic",
}

MUSIC_KEY = {
    "Overworld": "music_overworld",
    "Underground": "music_underground",
    "Castle": "music_castle",
    "Underwater": "music_underwater",
    "Ghosthouse": "music_ghost",
    "AirShip": "music_airship",
    "Snow": "music_snow",
    "Athletic": "music_athletic",
}

# Sound-library names the engine asks for, and the labeler answer that fills
# them.  Anything missing is simply not copied and the normal style -> SMB ->
# shared fallback supplies the original sound.
SFX = {
    "JumpSmall": "sfx_jump_small",
    "JumpBig": "sfx_jump_big",
    "PowerUp": "sfx_powerup",
    "ThrowFireball": "sfx_superball",
}

# GroundAutoTile returns 184..254 (and the variant() function rewrites a few
# of those to 190..207).  Every value in that range gets an art frame.
# Ground frames picked by the owner in tools/tile_painter.  These are the
# light-pink SML1 ground frames from spr_SMB_ground_Strip95.png (the dark
# maroon frames 0-13 are the SMB1 style and are not used here).
#
# Owner's terrain paint (confirmed):
#   top-left 17/19   top 21/34   top-right 22
#   left 18          fill 47     right 24/35
# The remaining shapes use the matching 4-bit edge pieces from the same
# light-pink set:
#   16/25/29 bottom-left   23/26/32 bottom-right   27/36 bottom
#   28/46/50 top+bottom (1-tile-high platform)     45 left+right (pillar)
#   44 single isolated tile
GROUND_FRAME = {
    # Outer corners and edges (from the pass-1 / pass-2 rules).
    184: 17,  # top + left
    185: 22,  # top + right
    186: 24,  # right
    187: 18,  # left
    188: 23,  # bottom + right
    189: 16,  # bottom + left
    196: 47,  # interior fill
    199: 27,  # bottom
    208: 44,  # one-tile floating block (all four sides)
    209: 16,  # left end of a one-tile-high platform
    210: 28,  # middle of a one-tile-high platform (top + bottom)
    211: 23,  # right end of a one-tile-high platform
    212: 44,  # top edge, both sides exposed (one-tile-wide top)
    213: 45,  # middle of a one-tile-wide pillar (left + right)
    214: 44,  # bottom edge, both sides exposed
    215: 23,  # bottom + right (with an inner top-left notch)
    216: 16,  # bottom + left
    217: 22,  # top + right
    218: 17,  # top + left
    219: 27,  # bottom
    220: 28,  # top + bottom (1-tile-high platform top)
    221: 22,  # right
    222: 17,  # left
    223: 47,  # plus-shaped / inner corners: plain fill for now
    224: 17,  # left
    225: 24,  # right
    226: 17,  # left
    227: 24,  # right
    228: 17,  # top-left notch
    229: 22,  # top-right notch
    230: 27,  # bottom
    231: 27,  # bottom
    232: 47, 233: 47, 234: 47, 235: 47, 236: 47, 237: 47,
    238: 47, 239: 47, 240: 47, 241: 47,
    242: 17,  # top-left (pass 2)
    243: 21,  # top
    244: 22,  # top-right (pass 2)
    245: 47, 246: 47, 247: 47,  # interior/pass-2 fill
    248: 23,  # bottom + right (pass 2)
    249: 27,  # bottom
    250: 16,  # bottom + left (pass 2)
    251: 47, 252: 47, 253: 47, 254: 47,
    # variant() outputs
    190: 28, 191: 28, 192: 28,  # variant of 210 (1-high platform middle)
    193: 21, 194: 21, 195: 21,  # variant of 243 (top)
    197: 47, 198: 47,            # variant of 246
    200: 27, 201: 27,            # variant of 249 (bottom)
    202: 47, 203: 47, 204: 47,  # variant of 245
    205: 47, 206: 47, 207: 47,  # variant of 247
}

# DMG four-shade palette (light -> dark).
GB_PALETTE = [(155, 188, 15), (139, 172, 15), (48, 98, 48), (15, 56, 15)]


# ---------------------------------------------------------------------------
# Small image helpers
# ---------------------------------------------------------------------------

def frame(strip: Image.Image, index: int, fw: int, fh: int) -> Image.Image:
    """Crop one frame from a horizontal strip."""
    return strip.crop((index * fw, 0, index * fw + fw, fh))


def paste_tile(sheet: Image.Image, tile_id: int, tile: Image.Image) -> None:
    """Paste a 16x16 tile at the engine's id -> (id % 16, id // 16) position."""
    if tile.size != (16, 16):
        tile = tile.resize((16, 16), Image.NEAREST)
    x, y = (tile_id % 16) * 16, (tile_id // 16) * 16
    if x + 16 > sheet.width or y + 16 > sheet.height:
        raise ValueError(f"tile {tile_id} is outside a {sheet.width}x{sheet.height} sheet")
    sheet.paste(tile, (x, y))


def remap_gb(img: Image.Image) -> Image.Image:
    """Map an RGBA image onto the four DMG greens, keeping transparency."""
    rgba = img.convert("RGBA")
    px = rgba.load()
    out = Image.new("RGBA", rgba.size)
    op = out.load()
    for y in range(rgba.height):
        for x in range(rgba.width):
            r, g, b, a = px[x, y]
            if a < 8:
                op[x, y] = (0, 0, 0, 0)
                continue
            lum = (299 * r + 587 * g + 114 * b) // 1000
            if lum < 64:
                c = GB_PALETTE[3]
            elif lum < 128:
                c = GB_PALETTE[2]
            elif lum < 192:
                c = GB_PALETTE[1]
            else:
                c = GB_PALETTE[0]
            op[x, y] = (*c, a)
    return out


def save_png(img: Image.Image, path: Path, gb: bool) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    (remap_gb(img) if gb else img).save(path, optimize=True)


# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------

def load_answers(path: Path) -> dict:
    data = json.loads(path.read_text(encoding="utf-8"))
    answers = data.get("answers", {})
    # Defensive fallbacks: the labeler's guided answers are the source of
    # truth, but a missing key should not stop the whole build.
    defaults = {
        "brick": "spr_SMB_block_Strip4.png",
        "question": "spr_SMB_qblock_Strip6.png",
        "used": "spr_SMB_empty_block_Strip5.png",
        "pipe": "spr_SMB_pipes_Strip4.png",
        "ground": "spr_SMB_ground_Strip95.png",
    }
    for key, value in defaults.items():
        answers.setdefault(key, value)
    if (answers["brick"], answers["question"]) == (defaults["question"], defaults["brick"]):
        answers.update(brick=defaults["brick"], question=defaults["question"])
    return answers


def build_style(name: str, answers: dict, textures: Path, sounds: Path, demo: Path, out: Path, gb: bool) -> None:
    style_dir = out / "Resources" / "GameThemes" / name
    sprite_dir = style_dir / "Sprite"
    bgm_dir = style_dir / "BGM"
    sound_dir = style_dir / "Sound"
    for d in (sprite_dir, bgm_dir, sound_dir):
        d.mkdir(parents=True, exist_ok=True)

    # --- tiles -------------------------------------------------------------
    ground_strip = Image.open(textures / answers["ground"]).convert("RGBA")
    brick = frame(Image.open(textures / answers["brick"]).convert("RGBA"), 0, 16, 16)
    question = frame(Image.open(textures / answers["question"]).convert("RGBA"), 0, 16, 16)
    used = frame(Image.open(textures / answers["used"]).convert("RGBA"), 0, 16, 16)
    rock_path = textures / "spr_SMB_block_rock_Strip6.png"
    rock = frame(Image.open(rock_path).convert("RGBA"), 0, 16, 16) if rock_path.exists() else used

    pipe_strip = Image.open(textures / answers["pipe"]).convert("RGBA")
    pipe_top_left = frame(pipe_strip, 0, 32, 32).crop((0, 0, 16, 16))
    pipe_top_right = frame(pipe_strip, 0, 32, 32).crop((16, 0, 32, 16))
    pipe_body_left = frame(pipe_strip, 0, 32, 32).crop((0, 16, 16, 32))
    pipe_body_right = frame(pipe_strip, 0, 32, 32).crop((16, 16, 32, 32))

    for theme in THEMES:
        base_name = BASE_TILE[theme]
        base_path = demo / "Resources" / "Sprite" / base_name
        if not base_path.exists():
            base_path = demo / "Resources" / "Sprite" / "TileOverworld.png"
        sheet = Image.open(base_path).convert("RGBA").copy()
        for tile_id, frame_id in GROUND_FRAME.items():
            paste_tile(sheet, tile_id, frame(ground_strip, frame_id, 16, 16))
        paste_tile(sheet, 1, brick)
        paste_tile(sheet, 2, question)
        paste_tile(sheet, 3, used)
        paste_tile(sheet, 5, rock)
        paste_tile(sheet, 14, pipe_top_left)
        paste_tile(sheet, 15, pipe_top_right)
        paste_tile(sheet, 30, pipe_body_left)
        paste_tile(sheet, 31, pipe_body_right)
        save_png(sheet, sprite_dir / f"Tile{theme}.png", gb)
        # The legacy builder also discovers themes from Tile<Name> files.  The
        # few historical spellings are harmless aliases and avoid case games.
        if theme == "Ghosthouse":
            save_png(sheet, sprite_dir / "TileGhostHouse.png", gb)
        elif theme == "Underwater":
            save_png(sheet, sprite_dir / "TileUnderWater.png", gb)
        elif theme == "AirShip":
            save_png(sheet, sprite_dir / "TileAirship.png", gb)

        # --- background ---------------------------------------------------
        bg_key = BACKGROUND_KEY[theme]
        bg_path = textures / answers[bg_key]
        if not bg_path.exists():
            print(f"  ! missing background {bg_path.name} for {theme}; skipping")
        else:
            save_png(Image.open(bg_path).convert("RGBA"),
                     sprite_dir / f"FarBackground{theme}.png", gb)

    # --- ThemeSettings -----------------------------------------------------
    settings = {
        "DefaultTheme": "Overworld",
        "ThemeVersion": 1,
        "ColorSky": 0x9BBC0F if gb else 0x708BFF,
        "ColorWater": 0x306230 if gb else 0x4040FF,
        "ColorUnderground": 0x0F380F if gb else 0x000000,
    }
    (style_dir / "ThemeSettings.json").write_text(json.dumps(settings, indent=2) + "\n", encoding="utf-8")
    sys.path.insert(0, str(Path(__file__).resolve().parent))  # the original game only reads ThemeSettings.sfmb_theme
    import orig_theme_io  # noqa: E402
    orig_theme_io.write_sfmb_theme(style_dir, settings)

    # --- music -------------------------------------------------------------
    for theme in THEMES:
        key = MUSIC_KEY[theme]
        src = sounds / answers[key]
        if src.exists():
            shutil.copy2(src, bgm_dir / f"{theme}.ogg")
        else:
            print(f"  ! missing music {src.name} for {theme}")
    for target, key in (("LevelComplete", "jingle_clear"), ("CastleComplete", "jingle_clear"), ("Death", "sfx_death")):
        src = sounds / answers[key]
        if src.exists():
            shutil.copy2(src, bgm_dir / f"{target}.ogg")

    # --- sound effects -----------------------------------------------------
    for target, key in SFX.items():
        src = sounds / answers[key]
        if src.exists():
            shutil.copy2(src, sound_dir / f"{target}.ogg")
        else:
            print(f"  ! missing SFX {src.name} for {target}")

    print(f"  {name}: {len(list(sprite_dir.glob('Tile*.png')))} tile sheets, "
          f"{len(list(sprite_dir.glob('FarBackground*.png')))} backgrounds, "
          f"{len(list(bgm_dir.glob('*.ogg')))} BGM, {len(list(sound_dir.glob('*.ogg')))} SFX")


def make_test_level(demo: Path, out: Path, style: str) -> Path | None:
    """Copy Classic 1-1 into the SML data folder as a plain-JSON test level."""
    if msgpack is None:
        print("  ! msgpack not installed; skipping test level")
        return None
    src = demo / "Resources" / "Map" / "Classic" / "1-1.sfmb_map"
    if not src.exists():
        print(f"  ! no test level source at {src}")
        return None
    data = src.read_bytes()
    bar = data.index(b"|")
    level = msgpack.unpackb(data[bar + 1:], raw=False)
    level["GameTheme"] = style
    level["Theme"] = "Overworld"
    level["Title"] = f"{style} Test - 1-1"
    level["UniqueId"] = f"{style.lower()}-test-1-1"
    dst = out / "Resources" / "Map" / f"{style} Test - 1-1.map"
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_text(json.dumps(level, indent=1, ensure_ascii=False), encoding="utf-8")
    print(f"  test level: {dst}")
    return dst


def add_data_folder(live: Path) -> None:
    """Put Data\\SML1 after Demo 2.1 in data_folders.txt (idempotent)."""
    path = live / "data_folders.txt"
    if not path.exists():
        print(f"  ! no data_folders.txt at {path}")
        return
    text = path.read_text(encoding="utf-8")
    if "Data\\SML1" in text or "Data/SML1" in text:
        return
    lines = text.splitlines()
    insert = 0
    for i, line in enumerate(lines):
        if line.strip() == "Data\\Demo 2.1":
            insert = i + 1
            break
    lines.insert(insert, "Data\\SML1")
    backup = path.with_suffix(".txt.bak")
    if not backup.exists():
        shutil.copy2(path, backup)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"  added Data\\SML1 to {path} (backup {backup.name})")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--labels", type=Path, default=LABELS)
    ap.add_argument("--textures", type=Path, default=DEFAULT_TEXTURES)
    ap.add_argument("--sounds", type=Path, default=DEFAULT_SOUNDS)
    ap.add_argument("--demo", type=Path, default=DEFAULT_DEMO)
    ap.add_argument("--install", type=Path, default=DEFAULT_LIVE / "Data" / "SML1")
    ap.add_argument("--no-gb", action="store_true", help="do not build the SML1GB variant")
    ap.add_argument("--dry-run", action="store_true", help="print what would be built")
    args = ap.parse_args()

    answers = load_answers(args.labels)
    if args.dry_run:
        print("answers:")
        for k in sorted(answers):
            print(f"  {k}: {answers[k]}")
        print(f"textures: {args.textures}")
        print(f"sounds:   {args.sounds}")
        print(f"demo:     {args.demo}")
        print(f"install:  {args.install}")
        print(f"themes:   {', '.join(THEMES)}")
        return 0

    if not args.textures.exists():
        sys.exit(f"texture folder not found: {args.textures}")
    if not args.sounds.exists():
        sys.exit(f"sound folder not found: {args.sounds}")
    if not args.demo.exists():
        sys.exit(f"Demo data folder not found: {args.demo}")

    print(f"building SML1 in {args.install}")
    args.install.mkdir(parents=True, exist_ok=True)
    build_style("SML1", answers, args.textures, args.sounds, args.demo, args.install, gb=False)
    if not args.no_gb:
        print("building SML1GB")
        build_style("SML1GB", answers, args.textures, args.sounds, args.demo, args.install, gb=True)

    make_test_level(args.demo, args.install, "SML1")
    make_test_level(args.demo, args.install, "SML1GB")
    add_data_folder(args.install.parent.parent)
    print("done")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
