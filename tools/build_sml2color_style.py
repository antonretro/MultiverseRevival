#!/usr/bin/env python3
"""Build the playable 'SML2Color' game style from YOUR OWN Super Mario Land 2 DX (colour hack) ROM.

The grey SML2 style (Classic 2019 / v7.8 data) is the Game Boy look.  This one reads the colour hack's own
CGB data straight out of the ROM with a small decoder (no emulator):

    bank $00  $362a / $36aa   per-level tile pointers (bank, -, lo, hi) -> VRAM $8b00 (0x380) and $9200 (0x600)
    bank $00  $0763           common block tiles (bank 7) -> VRAM $8e80 (0x380): ? block, coins, pipes, GOAL
    bank $1b  $7000           more common tiles -> VRAM $8800 (0x300)
    bank $08  $4000 + L*$200  per-level 16x16 block table: 128 blocks x 4 tile ids (TL, TR, BL, BR)
    bank $21  $4000 + L*$100  per-level CGB attribute per tile id (palette in bits 0-2, flips in 5/6)
    bank $26  $4000 + L*$40   per-level BG palettes (8 x 4 BGR555); OBJ palettes at $5000 + L*$40
(found by tracing the level loader at $06c0, the DX hack's palette loader at 26:$7cd6 and its attribute-table copy
at 21:$732c; L is the level number in $a269.)

It writes, like build_sml1_style.py / build_sm64_style.py, a legacy style (ThemeVersion 1) into the play copy:

    Data/SML2Color/Resources/GameThemes/SML2Color/ThemeSettings.json
    Data/SML2Color/Resources/GameThemes/SML2Color/Sprite/Tile<Theme>.png         Demo SMB sheet + SML2 DX blocks
    Data/SML2Color/Resources/GameThemes/SML2Color/Sprite/FarBackground<Theme>.png
    Data/SML2Color/Resources/GameThemes/SML2Color/Sprite/Mario<Form>.png/.sprite  the grey SML2 Mario sheets in the
                                                                                  DX Mario palette (needs the grey
                                                                                  SML2 style in a data folder)
    Data/SML2Color/Resources/Map/SML2Color Test - 1-1.map
and puts Data\\SML2Color after Data\\Demo 2.1 in data_folders.txt.

Nintendo-derived: everything this writes stays out of git.  Only this script is in git.

Usage:
    python -I tools/build_sml2color_style.py
    python -I tools/build_sml2color_style.py --rom "<...>/Super Mario Land 2 DX (USA).gbc" --live "<play copy>"
    python -I tools/build_sml2color_style.py --sheets <folder>     # also dump every level's coloured blocks
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import sys
from pathlib import Path

from PIL import Image, ImageDraw

LIVE = Path(os.environ.get("USERPROFILE", "")) / "Downloads" / "Multiverse Revival"
ROM = Path(os.environ.get("USERPROFILE", "")) / "Downloads" / "Anton Retro PicoDS" / "SD_ROOT" / "GBC" / "Super Mario Land 2 DX (USA).gbc"
STYLE = "SML2Color"
FOLDER = "SML2Color"

# ---------------------------------------------------------------------------------------------------------------
# ROM decoder
# ---------------------------------------------------------------------------------------------------------------


class Sml2Dx:
    def __init__(self, data: bytes):
        if data[0x134:0x13E] != b"MARIOLAND2" or data[0x143] & 0x80 == 0:
            raise SystemExit("not a Super Mario Land 2 colour (CGB) ROM")
        self.d = data

    def rd(self, bank: int, addr: int, n: int) -> bytes:
        off = bank * 0x4000 + (addr - 0x4000) if addr >= 0x4000 else addr
        return self.d[off:off + n]

    def vram(self, level: int, sprite_set: int = 0) -> bytearray:
        """VRAM $8000-$97ff as the level loader at $06c0 fills it (bank 0 only)."""
        d, v = self.d, bytearray(0x1800)

        def put(addr: int, data: bytes) -> None:
            v[addr - 0x8000:addr - 0x8000 + len(data)] = data

        p = d[0x763 + sprite_set * 2] | d[0x764 + sprite_set * 2] << 8
        put(0x8E80, self.rd(7, p, 0x380))
        put(0x8800, self.rd(0x1B, 0x7000 + sprite_set * 0x300, 0x300))
        a = d[0x362A + level * 4:0x362A + level * 4 + 4]
        put(0x8B00, self.rd(a[0], a[2] | a[3] << 8, 0x380))
        b = d[0x36AA + level * 4:0x36AA + level * 4 + 4]
        put(0x9200, self.rd(b[0], b[2] | b[3] << 8, 0x600))
        return v

    @staticmethod
    def _col(v: int) -> tuple[int, int, int]:
        r, g, b = v & 31, (v >> 5) & 31, (v >> 10) & 31
        return (r * 255 // 31, g * 255 // 31, b * 255 // 31)

    def _pals(self, off: int) -> list[list[tuple[int, int, int]]]:
        d = self.d
        return [[self._col(d[off + p * 8 + c * 2] | d[off + p * 8 + c * 2 + 1] << 8) for c in range(4)] for p in range(8)]

    def bg_pals(self, level: int):
        return self._pals(0x98000 + level * 64)

    def obj_pals(self, level: int):
        return self._pals(0x99000 + level * 64)

    def attrs(self, level: int) -> bytes:
        return self.d[0x84000 + level * 256:0x84000 + level * 256 + 256]

    def block_table(self, level: int) -> bytes:
        return self.d[0x20000 + level * 0x200:0x20000 + level * 0x200 + 0x200]


class Level:
    """One level's decoded BG: coloured 8x8 tiles and 16x16 blocks."""

    def __init__(self, rom: Sml2Dx, level: int):
        self.n = level
        self.v = rom.vram(level)
        self.at = rom.attrs(level)
        self.pals = rom.bg_pals(level)
        self.blocks = rom.block_table(level)

    def tile(self, t: int) -> Image.Image:
        attr = self.at[t]
        base = (0x9000 + t * 16 if t < 0x80 else 0x8800 + (t - 0x80) * 16) - 0x8000
        pal = self.pals[attr & 7]
        im = Image.new("RGBA", (8, 8))
        px = im.load()
        for y in range(8):
            yy = 7 - y if attr & 0x40 else y
            lo, hi = self.v[base + 2 * yy], self.v[base + 2 * yy + 1]
            for x in range(8):
                xx = 7 - x if attr & 0x20 else x
                c = ((lo >> (7 - xx)) & 1) | (((hi >> (7 - xx)) & 1) << 1)
                px[x, y] = (*pal[c], 255)
        return im

    def block(self, i: int) -> Image.Image:
        b = self.blocks[i * 4:i * 4 + 4]
        im = Image.new("RGBA", (16, 16))
        for k, (x, y) in enumerate(((0, 0), (8, 0), (0, 8), (8, 8))):
            im.paste(self.tile(b[k]), (x, y))
        return im

    def sky(self) -> tuple[int, int, int]:
        """The backdrop: the blank block ($02, empty in every zone) - colour 0 of its first tile's palette."""
        t = self.blocks[0x02 * 4]
        return self.pals[self.at[t] & 7][0]


# ---------------------------------------------------------------------------------------------------------------
# Theme picks (block numbers in each level's own block table, chosen from the --sheets dump)
# ---------------------------------------------------------------------------------------------------------------
# Ground roles: TL T TR / L F R / BL B BR, S single tile, CT/CM pillar top/middle, PM one-high platform middle.
# Missing roles fall back (see ROLE_FALLBACK), so a zone with only a top and a fill still covers every shape.
THEMES = {
    # theme:      level, ground roles, blocks, (optional overrides)
    "Overworld":  (0x00, dict(TL=0x1D, T=0x27, TR=0x1E, L=0x21, F=0x2B, R=0x22, BL=0x1F, B=0x26, BR=0x20,
                              S=0x24, CT=0x23, CM=0x25)),
    "Underground": (0x02, dict(T=0x20, F=0x21)),
    "Castle":     (0x06, dict(T=0x29, F=0x26, B=0x2E), dict(hard=0x36)),
    "Underwater": (0x0F, dict(T=0x22, F=0x23, B=0x24)),
    "Ghosthouse": (0x09, dict(T=0x1D, F=0x18, B=0x1F)),
    "AirShip":    (0x0A, dict(T=0x39, F=0x3A)),
    "Snow":       (0x12, dict(T=0x27, F=0x1F)),
    "Athletic":   (0x0E, dict(T=0x1D, F=0x21)),
}
BLOCKS = dict(brick=0x00, question=0x01, used=0x07, hard=0x06,
              pipe_tl=0x08, pipe_tr=0x09, pipe_bl=0x19, pipe_br=0x1A)
ROLE_FALLBACK = {"TL": "T", "TR": "T", "L": "F", "R": "F", "BL": "B", "BR": "B", "B": "F",
                 "S": "T", "CT": "T", "CM": "F", "PM": "T"}

# Engine ground tile ids (GroundAutoTile 184..254 and the variant() outputs) -> role.  Same shape choices as the
# owner-confirmed SML1 table in build_sml1_style.py (its frame numbers turned into roles).
GROUND_ROLE = {
    184: "TL", 185: "TR", 186: "R", 187: "L", 188: "BR", 189: "BL", 196: "F", 199: "B",
    208: "S", 209: "BL", 210: "PM", 211: "BR", 212: "S", 213: "CM", 214: "S",
    215: "BR", 216: "BL", 217: "TR", 218: "TL", 219: "B", 220: "PM", 221: "TR", 222: "TL", 223: "F",
    224: "TL", 225: "R", 226: "TL", 227: "R", 228: "TL", 229: "TR", 230: "B", 231: "B",
    242: "TL", 243: "T", 244: "TR", 248: "BR", 249: "B", 250: "BL",
    190: "PM", 191: "PM", 192: "PM", 193: "T", 194: "T", 195: "T", 200: "B", 201: "B",
}
for _t in list(range(232, 242)) + [245, 246, 247, 251, 252, 253, 254, 197, 198] + list(range(202, 208)):
    GROUND_ROLE[_t] = "F"

BASE_TILE = {"Overworld": "TileOverworld.png", "Underground": "TileUnderground.png", "Castle": "TileCastle.png",
             "Underwater": "TileUnderWater.png", "Ghosthouse": "TileGhostHouse.png", "AirShip": "TileAirShip.png",
             "Snow": "TileSnow.png", "Athletic": "TileAthletic.png"}
ALIASES = {"Ghosthouse": "TileGhostHouse", "Underwater": "TileUnderWater", "AirShip": "TileAirship"}

FORMS = ("Big", "Small", "Fire", "Ice", "Hammer", "Boomerang", "Raccoon", "Tanooki", "Frog", "Penguin",
         "Propeller", "Shell", "Cloud", "Weird")


def resolve(roles: dict, role: str) -> int:
    while role not in roles:
        role = ROLE_FALLBACK[role]
    return roles[role]


def paste_tile(sheet: Image.Image, tile_id: int, tile: Image.Image) -> None:
    sheet.paste(tile, ((tile_id % 16) * 16, (tile_id // 16) * 16))


def far_background(lv: Level, theme: str) -> Image.Image:
    """SML2 has no far backdrop layer: the zone's plain backdrop colour."""
    return Image.new("RGBA", (256, 256), (*lv.sky(), 255))


def build(rom: Sml2Dx, demo: Path, out: Path, grey_sml2: Path | None) -> None:
    style = out / "Resources" / "GameThemes" / STYLE
    sprite = style / "Sprite"
    sprite.mkdir(parents=True, exist_ok=True)
    skies = {}
    for theme, spec in THEMES.items():
        level, roles = spec[0], spec[1]
        picks = dict(BLOCKS, **(spec[2] if len(spec) > 2 else {}))
        lv = Level(rom, level)
        base = demo / "Resources" / "Sprite" / BASE_TILE[theme]
        if not base.exists():
            base = demo / "Resources" / "Sprite" / "TileOverworld.png"
        sheet = Image.open(base).convert("RGBA").copy()
        for tid, role in GROUND_ROLE.items():
            paste_tile(sheet, tid, lv.block(resolve(roles, role)))
        paste_tile(sheet, 1, lv.block(picks["brick"]))
        paste_tile(sheet, 2, lv.block(picks["question"]))
        paste_tile(sheet, 5, lv.block(picks["used"]))
        paste_tile(sheet, 6, lv.block(picks["hard"]))
        paste_tile(sheet, 14, lv.block(picks["pipe_tl"]))
        paste_tile(sheet, 15, lv.block(picks["pipe_tr"]))
        paste_tile(sheet, 30, lv.block(picks["pipe_bl"]))
        paste_tile(sheet, 31, lv.block(picks["pipe_br"]))
        sheet.save(sprite / f"Tile{theme}.png", optimize=True)
        if theme in ALIASES:
            sheet.save(sprite / f"{ALIASES[theme]}.png", optimize=True)
        far_background(lv, theme).save(sprite / f"FarBackground{theme}.png", optimize=True)
        skies[theme] = lv.sky()

    # Mario: the grey SML2 sheets (same frames and .sprite boxes) in the DX hack's Mario OBJ palette 0.
    mario = 0
    if grey_sml2 and (grey_sml2 / "MarioBig.png").exists():
        white, red, black = rom.obj_pals(0)[0][1], rom.obj_pals(0)[0][2], rom.obj_pals(0)[0][3]
        remap = {(248, 248, 248): white, (168, 168, 168): red, (0, 0, 0): black}
        for form in FORMS:
            src = grey_sml2 / f"Mario{form}.png"
            if not src.exists():
                continue
            im = Image.open(src).convert("RGBA")
            px = im.load()
            for y in range(im.height):
                for x in range(im.width):
                    r, g, b, a = px[x, y]
                    if a:
                        px[x, y] = (*remap.get((r, g, b), (r, g, b)), a)
            im.save(sprite / f"Mario{form}.png", optimize=True)
            for ext in (".sprite", "Mask.png"):
                if (grey_sml2 / f"Mario{form}{ext}").exists():
                    shutil.copy2(grey_sml2 / f"Mario{form}{ext}", sprite / f"Mario{form}{ext}")
            mario += 1
    else:
        print("  ! grey SML2 style not found: no Mario sheets (the SMB Mario is used)")

    hexcol = lambda c: (c[0] << 16) | (c[1] << 8) | c[2]
    settings = {
        "FullName": "Super Mario Land 2 DX",
        "DefaultTheme": "Overworld",
        "ThemeVersion": 1,
        "BaseTheme": "SMB",
        "ColorSky": hexcol(skies["Overworld"]),
        "ColorWater": hexcol(skies["Underwater"]),
        "ColorUnderground": hexcol(skies["Underground"]),
    }
    (style / "ThemeSettings.json").write_text(json.dumps(settings, indent=2) + "\n", encoding="utf-8")
    sys.path.insert(0, str(Path(__file__).resolve().parent))  # the original game only reads ThemeSettings.sfmb_theme
    import orig_theme_io  # noqa: E402
    orig_theme_io.write_sfmb_theme(style, settings)
    print(f"  {STYLE}: {len(THEMES)} themes, {mario} Mario sheets -> {style}")


def dump_sheets(rom: Sml2Dx, folder: Path) -> None:
    """Every level's 128 coloured blocks, numbered: for choosing THEMES picks."""
    folder.mkdir(parents=True, exist_ok=True)
    for level in range(0x1D):
        lv = Level(rom, level)
        cell = 16 * 3 + 12
        im = Image.new("RGB", (16 * cell, 8 * cell), (60, 60, 60))
        dr = ImageDraw.Draw(im)
        for i in range(128):
            im.paste(lv.block(i).resize((48, 48), Image.NEAREST), ((i % 16) * cell, (i // 16) * cell + 11))
            dr.text(((i % 16) * cell, (i // 16) * cell), f"{i:02x}", fill=(255, 255, 0))
        im.save(folder / f"level{level:02x}.png")
    print(f"  block sheets -> {folder}")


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
    """Put Data\\SML2Color after Data\\Demo 2.1 in data_folders.txt (idempotent, backup once)."""
    path = live / "data_folders.txt"
    if not path.exists():
        print(f"  ! no data_folders.txt at {path}")
        return
    text = path.read_text(encoding="utf-8-sig")
    entry = f"Data\\{FOLDER}"
    if any(l.strip() in (entry, f"Data/{FOLDER}") for l in text.splitlines()):
        return
    lines = text.splitlines()
    at = next((i + 1 for i, l in enumerate(lines) if l.strip() == "Data\\Demo 2.1"), len(lines))
    lines.insert(at, entry)
    backup = path.with_suffix(".txt.bak")
    if not backup.exists():
        shutil.copy2(path, backup)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"  added {entry} to {path}")


def find_grey_sml2(live: Path) -> Path | None:
    for folder in ("Classic 2019", "v7.8"):
        p = live / "Data" / folder / "Resources" / "GameThemes" / "SML2" / "Sprite"
        if (p / "MarioBig.png").exists():
            return p
    return None


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rom", type=Path, default=Path(os.environ.get("SML2DX_ROM", ROM)))
    ap.add_argument("--live", type=Path, default=LIVE, help="play copy (has data_folders.txt)")
    ap.add_argument("--install", type=Path, help=f"style data folder (default <live>/Data/{FOLDER})")
    ap.add_argument("--demo", type=Path, help="Demo 2.1 data folder (default <live>/Data/Demo 2.1)")
    ap.add_argument("--sheets", type=Path, help="also write every level's numbered block sheet here")
    a = ap.parse_args()
    if not a.rom.exists():
        sys.exit(f"ROM not found: {a.rom} (pass --rom or set SML2DX_ROM)")
    rom = Sml2Dx(a.rom.read_bytes())
    install = a.install or a.live / "Data" / FOLDER
    demo = a.demo or a.live / "Data" / "Demo 2.1"
    if not demo.exists():
        sys.exit(f"Demo data folder not found: {demo}")
    if a.sheets:
        dump_sheets(rom, a.sheets)
    print(f"building {STYLE} in {install}")
    build(rom, demo, install, find_grey_sml2(a.live))
    make_test_level(demo, install)
    if a.install is None:
        add_data_folder(a.live)
    print("done")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
