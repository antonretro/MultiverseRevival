#!/usr/bin/env python3
"""Put the real Super Mario Land (Game Boy) sprites into the SML1 and SML1GB styles, from YOUR OWN ROM.

build_sml1_style.py makes the SML1 tiles and backgrounds (from the labeled asset pack); this adds what the pack had not:
Mario, the HUD, the items, the enemies SML1 has and Mario's superball, all decoded from the ROM with our own reader.

ROM layout used (Super Mario Land (World), 64 KB; checked against the kaspermeerts/supermarioland disassembly):
    file $8032 (bank 2 $4032)   OBJ tiles copied to VRAM $8000 ($1000 bytes); worlds 2/3/4 put their own enemy tiles
                                at $8A00-$8DD0 (bank 1 $4032, bank 3 $4032, bank 1 $47F2)
    file $9032                  BG font ($9000): digits $00-$09, coin $2A, x $2B (charmap "$", "*")
    bank 3 $4C37                Mario frame table (anim byte $C203): -> (tile stream ptr, y base, x base); stream =
                                tile ids with $FF end, $FD palette toggle, $FE skip; offsets = (dy, dx) pairs
    bank 0 $30AB / $2FD9        enemy / item frame table (right / left facing): stream of command bytes (bit 7 clear:
                                attr = cmd<<1 with bit 4 clear, then bit3 y-8, bit2 y+8, bit1 x-8, bit0 x+8) and tiles
                                (bit 7 set) ended by $FF  (draw loop at $25B7)
    $FF47/$FF48 = $E4, $FF49 = $54 (set at $01A5)

SML1 art is small: small Mario is 12 px tall in a 16x16 frame, Super Mario 16 px, Chibibo/items 8x8. It is drawn at its
real size (no scaling) on the shared sheet layouts.

Writes into each style folder (Data/SML1/Resources/GameThemes/<SML1|SML1GB>/Sprite):
    MarioSmall / MarioBig / MarioFire .png + .sprite   our own frame strips and NamedAnimations
    Hud.png       the shared Hud.sprite layout with SML1's digits, coin, x and Mario head ("MvrOwnHud": true)
    ItemOverworld.png, EnemyOverworld.png, Bullet.png  the Demo sheets in the style's 4 shades with the SML1 art
                                                       pasted over coin, mushroom, heart 1-UP, flower, star, Chibibo,
                                                       Nokobon, Pakkun flower and the superball
    Background.png  empty: the Demo's SMB3 decorations (bushes, round trees) are hidden - SML1 has none
and in ThemeSettings.json: MvrOwnHud, SupportedPowerUps "" (no suits) and UnsupportedTypes (every enemy and item SML1
does not have: Mario Maker rule, hidden in the editor and skipped in play).

Nintendo-derived: everything this writes stays out of git. Only this script is in git.

Usage:
    python -I tools/build_sml1_sprites.py
    python -I tools/build_sml1_sprites.py --rom "<...>/Super Mario Land (World).gb" --live "<play copy>"
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import sys
from pathlib import Path

from PIL import Image

LIVE = Path(os.environ.get("USERPROFILE", "")) / "Downloads" / "Multiverse Revival"
ROM = Path(os.environ.get("USERPROFILE", "")) / "Downloads" / "Anton Retro PicoDS" / "SD_ROOT" / "GB" / "Super Mario Land (World).gb"
KNOWN_SHA1 = {
    "3a4ddb39b234a67ffb361ee7abc3d23e0a8b1c89": "Super Mario Land (World) - Anthony's copy (both SD folders)",
    "418203621b887caa090215d97e3f509b79affd3e": "Super Mario Land (World) - the disassembly's baserom.gb",
}

# Pixel scale of every sprite: the style's tiles (build_sml1_style) and backgrounds are the Game Boy's 8 px tiles drawn at 16 px,
# i.e. 2 x 2 screen pixels per Game Boy pixel, so Mario, items, enemies and the superball must be drawn at 2 x as well (Anthony:
# "Mario is not the same size as the blocks"). Small Mario (12 GB px tall) is then 24 px = 1.5 blocks tall, as in the real game.
SCALE = 2


def up(im: "Image.Image") -> "Image.Image":
    return im if SCALE == 1 else im.resize((im.width * SCALE, im.height * SCALE), Image.NEAREST)


# Shade 1..3 colours per style (shade 0 is transparent on OBJ, as on the Game Boy).
PALETTES = {
    "SML1GB": [(155, 188, 15), (139, 172, 15), (48, 98, 48), (15, 56, 15)],     # DMG greens (as build_sml1_style)
    "SML1": [(254, 238, 232), (207, 154, 159), (137, 108, 106), (93, 42, 54)],  # the SML1 pack's pinks
}


# ---------------------------------------------------------------------------------------------------------------
# ROM reader
# ---------------------------------------------------------------------------------------------------------------

class Sml1Rom:
    OBP = {0: 0xE4, 1: 0x54}

    def __init__(self, data: bytes):
        if data[0x134:0x143] != b"SUPER MARIOLAND":
            raise SystemExit("not a Super Mario Land ROM (header title)")
        self.d = data

    def obj_vram(self, world: int = 1) -> bytes:
        v = bytearray(self.d[0x8032:0x9032])
        src = {2: (1, 0x4032), 3: (3, 0x4032), 4: (1, 0x47F2)}.get(world)
        if src:
            off = src[0] * 0x4000 + src[1] - 0x4000
            n = 0x8DD0 - 0x8A00
            v[0xA00:0xA00 + n] = self.d[off:off + n]
        return bytes(v)

    def font(self) -> bytes:
        return self.d[0x9032:0x9032 + 0x800]

    # Mario: bank 3 frame table
    def _b3(self, addr: int) -> int:
        return self.d[0xC000 + addr - 0x4000]

    def mario_pieces(self, anim: int) -> list[tuple[int, int, int, int]]:
        p = self._b3(0x4C37 + anim * 2) | self._b3(0x4C38 + anim * 2) << 8
        hl = self._b3(p) | self._b3(p + 1) << 8
        yb, xb = (self._b3(p + 2) ^ 0x80) - 0x80, (self._b3(p + 3) ^ 0x80) - 0x80
        de = self._b3(hl) | self._b3(hl + 1) << 8
        hl += 2
        out, pal = [], 0
        while True:
            t = self._b3(hl)
            hl += 1
            if t == 0xFF:
                return out
            if t == 0xFD:
                pal ^= 1
                continue
            if t == 0xFE:
                de += 2
                continue
            dy, dx = (self._b3(de) ^ 0x80) - 0x80, (self._b3(de + 1) ^ 0x80) - 0x80
            de += 2
            out.append((yb + dy, xb + dx, t, 0x10 if pal else 0))

    # Enemies and items: bank 0 frame table
    def object_pieces(self, fid: int, table: int = 0x30AB) -> list[tuple[int, int, int, int]]:
        d = self.d
        p = d[table + fid * 2] | d[table + fid * 2 + 1] << 8
        y = x = attr = 0
        out = []
        while d[p] != 0xFF:
            c = d[p]
            p += 1
            if c & 0x80:
                out.append((y, x, c, attr))
                continue
            attr = ((c << 1) & 0xFF) & ~0x10
            y += (-8 if c & 8 else 0) + (8 if c & 4 else 0)
            x += (-8 if c & 2 else 0) + (8 if c & 1 else 0)
        return out


def tile(data: bytes, t: int, colours, obp: int = 0xE4, opaque0: bool = False) -> Image.Image:
    im = Image.new("RGBA", (8, 8))
    px = im.load()
    o = t * 16
    for y in range(8):
        lo, hi = data[o + 2 * y], data[o + 2 * y + 1]
        for x in range(8):
            c = ((lo >> (7 - x)) & 1) | (((hi >> (7 - x)) & 1) << 1)
            if c == 0 and not opaque0:
                continue
            px[x, y] = (*colours[(obp >> (c * 2)) & 3], 255)
    return im


def compose(data: bytes, pieces, colours) -> Image.Image:
    x0, y0 = min(p[1] for p in pieces), min(p[0] for p in pieces)
    x1, y1 = max(p[1] for p in pieces) + 8, max(p[0] for p in pieces) + 8
    im = Image.new("RGBA", (x1 - x0, y1 - y0))
    for y, x, t, a in pieces:
        ti = tile(data, t, colours, Sml1Rom.OBP[1 if a & 0x10 else 0])
        if a & 0x20:
            ti = ti.transpose(Image.FLIP_LEFT_RIGHT)
        if a & 0x40:
            ti = ti.transpose(Image.FLIP_TOP_BOTTOM)
        im.alpha_composite(ti, (x - x0, y - y0))
    return im


# ---------------------------------------------------------------------------------------------------------------
# Mario sheets
# ---------------------------------------------------------------------------------------------------------------
# Our animation name -> SML1 anim bytes ($C203). Small: $00 stand, $01-$03 walk, $04 air, $05 reverse (skid).
# Super = small + $10; $18 crouch, $19 superball throw. "die": the dying Mario from GameState_03 (tiles $0F/$1F, the
# right column X-flipped). Names the sheet has but SML1 has no pose for take the nearest pose.
SMALL = {"Idle": [0x00], "Walk": [0x01, 0x02, 0x03], "Run": [0x01, 0x02, 0x03], "RunMax": [0x01, 0x02, 0x03],
         "Jump": [0x04], "JumpDown": [0x04], "Skid": [0x05], "Crouch": [0x00], "Die": ["die"], "DieFreeze": ["die"]}
BIG = {"Idle": [0x10], "Walk": [0x11, 0x12, 0x13], "Run": [0x11, 0x12, 0x13], "RunMax": [0x11, 0x12, 0x13],
       "Jump": [0x14], "JumpDown": [0x14], "Skid": [0x15], "Crouch": [0x18], "ThrowFire": [0x19]}
NEAREST = {"CarryIdle": "Idle", "CarryRun": "Walk", "CarryJump": "Jump", "CarryCrouch": "Crouch", "CarryLookUp": "Idle",
           "CarrySwim": "Walk", "Swim": "Walk", "SwimIdle": "Idle", "Climb": "Idle", "ClimbIdle": "Idle",
           "ClimbBack": "Idle", "Kick": "Jump", "LookUp": "Idle", "Ride": "Idle", "RideCommand": "Idle",
           "SpinJump": "Jump", "WallSlide": "Jump", "AirSpin": "Jump", "GroundPound": "Jump", "Head": "Idle",
           "ToGiant": "Idle", "ThrowFire": "Jump", "Die": "Idle", "DieFreeze": "Idle"}


def mario_frame(rom: Sml1Rom, vram: bytes, anim, colours, scaled: bool = True) -> Image.Image:
    if anim == "die":
        pieces = [(-7, -8, 0x0F, 0), (-7, 0, 0x0F, 0x20), (1, -8, 0x1F, 0), (1, 0, 0x1F, 0x20)]
    else:
        pieces = rom.mario_pieces(anim)
    im = compose(vram, pieces, colours)
    return up(im) if scaled else im  # the HUD head is cut from the 1 x picture


def build_mario(rom: Sml1Rom, vram: bytes, colours, table: dict, demo_sheet: dict, out_png: Path) -> None:
    names = [a["Name"] for a in demo_sheet["NamedAnimations"]]
    anims: dict[str, list] = {}
    for n in names:
        k = n
        while k not in table:
            k = NEAREST.get(k, "Idle")
        anims[n] = table[k]
    order: list = []
    for seq in anims.values():
        for a in seq:
            if a not in order:
                order.append(a)
    # Sub-positions (helmet etc.) from the Demo frame that plays the same animation.
    demo_first = {a["Name"]: int(str(a["Frames"]).split(",")[0]) for a in demo_sheet["NamedAnimations"]}
    sub_for = {}
    for n, seq in anims.items():
        for a in seq:
            sub_for.setdefault(a, demo_sheet["Frames"][demo_first[n]].get("SubPositions", []))
    cell = 16 * SCALE
    strip = Image.new("RGBA", ((cell + 1) * len(order), cell + 1))
    frames = []
    for i, a in enumerate(order):
        im = mario_frame(rom, vram, a, colours)
        strip.alpha_composite(im, (i * (cell + 1), 1))
        frames.append({"FaceAngle": 0, "FaceDirection": 0, "Offset": f"{8 * SCALE} {16 * SCALE}",
                       "Rect": f"{i * (cell + 1)} 1 {i * (cell + 1) + cell} {cell + 1}", "SubPositions": sub_for.get(a, [])})
    sheet = {"Frames": frames,
             "NamedAnimations": [{"Name": n, "Frames": ",".join(str(order.index(a)) for a in seq)}
                                 for n, seq in anims.items()],
             "SubPositions": demo_sheet.get("SubPositions", []), "Version": demo_sheet.get("Version", "")}
    strip.save(out_png, optimize=True)
    out_png.with_suffix(".sprite").write_text(json.dumps(sheet, indent=1) + "\n", encoding="utf-8")


# ---------------------------------------------------------------------------------------------------------------
# Shared sheets (Demo layout, SML1 art pasted at the frame anchors)
# ---------------------------------------------------------------------------------------------------------------

def recolour(img: Image.Image, colours) -> Image.Image:
    """The whole Demo sheet in the style's four shades (frames SML1 has no art for are hidden anyway)."""
    src = img.convert("RGBA")
    out = Image.new("RGBA", src.size)
    sp, op = src.load(), out.load()
    for y in range(src.height):
        for x in range(src.width):
            r, g, b, a = sp[x, y]
            if a < 8:
                continue
            lum = (299 * r + 587 * g + 114 * b) // 1000
            op[x, y] = (*colours[0 if lum >= 192 else 1 if lum >= 128 else 2 if lum >= 64 else 3], a)
    return out


def frame_box(sheet: dict, i: int):
    x1, y1, x2, y2 = map(int, sheet["Frames"][i]["Rect"].split())
    ox, oy = (float(v) for v in sheet["Frames"][i]["Offset"].split())
    return x1, y1, x2, y2, ox, oy


def paste_at(png: Image.Image, sheet: dict, i: int, art: Image.Image, bottom: bool = True, small: Image.Image = None) -> None:
    """Clear frame i and draw art centred on its anchor (feet on the anchor when bottom, else centred). An art that does not fit
    the frame (a scaled sprite taller than the Demo's cell) falls back to `small`, the 1 x picture."""
    x1, y1, x2, y2, ox, oy = frame_box(sheet, i)
    if small is not None and (art.width > x2 - x1 or art.height > y2 - y1):
        art = small
    png.paste((0, 0, 0, 0), (x1, y1, x2, y2))
    ax = x1 + round(ox) - art.width // 2
    ay = y1 + round(oy) - (art.height if bottom else art.height // 2)
    ax = max(x1, min(ax, x2 - art.width))
    ay = max(y1, min(ay, y2 - art.height))
    png.alpha_composite(art.crop((0, 0, min(art.width, x2 - x1), min(art.height, y2 - y1))), (ax, ay))


# SML1 object frame ids (bank 0 $30AB) -> Demo frame indices.
ITEMS = {1: 0x1C, 13: 0x1D, 14: 0x1E,          # coin (turning)
         2: 0x16,                              # mushroom
         3: 0x17,                              # 1-UP = heart
         4: 0x1A, 5: 0x1B, 6: 0x1A, 7: 0x1B,   # flower
         8: 0x18, 9: 0x19, 10: 0x18, 15: 0x19}  # star (blinking)
ENEMIES = {0: 0x00, 1: 0x01, 3: 0x00, 4: 0x01,  # Chibibo walk (flip)
           2: 0x02,                             # Chibibo flattened
           5: 0x06, 6: 0x07,                    # Nokobon walk
           7: 0x08, 8: 0x08, 9: 0x08, 10: 0x08, 11: 0x08, 12: 0x08,  # Nokobon's shell (the bomb)
           45: 0x04, 46: 0x04, 47: 0x05}        # Pakkun flower shut / open
ITEM_TYPES_KEPT = {2001, 2002, 2003, 2004, 2005, 2023, 2036} | set(range(2006, 2017))
ENEMY_TYPES_KEPT = {3001, 3002, 3003, 3070}


def unsupported_types() -> str:
    ids = [i for i in range(3001, 3086) if i not in ENEMY_TYPES_KEPT]
    ids += [i for i in range(2001, 2053) if i not in ITEM_TYPES_KEPT]
    return ",".join(str(i) for i in ids)


def save_all(img: Image.Image, demo_sprite: Path, sprite: Path, prefix: str) -> None:
    """Save under every <prefix><Theme>.png name the Demo has, so no theme falls back to the Demo's SMB sheet."""
    names = {p.name for p in demo_sprite.glob(f"{prefix}*.png")} | {f"{prefix}Overworld.png"}
    for n in sorted(names):
        img.save(sprite / n, optimize=True)


def build_style(rom: Sml1Rom, demo_sprite: Path, style_dir: Path, colours) -> None:
    sprite = style_dir / "Sprite"
    sprite.mkdir(parents=True, exist_ok=True)
    vram = rom.obj_vram(1)
    load = lambda n: json.loads((demo_sprite / f"{n}.sprite").read_text(encoding="utf-8-sig"))

    small = load("MarioSmall")
    build_mario(rom, vram, colours, SMALL, small, sprite / "MarioSmall.png")
    big_table = dict(BIG)
    build_mario(rom, vram, colours, {k: v for k, v in big_table.items() if k != "ThrowFire"}, load("MarioBig"),
                sprite / "MarioBig.png")
    build_mario(rom, vram, colours, big_table, load("MarioFire"), sprite / "MarioFire.png")

    # HUD: digits, coin, x and the head from the BG font / small Mario.
    hud_sheet = load("Hud")
    hud = recolour(Image.open(demo_sprite / "Hud.png"), colours)
    font = rom.font()
    for n in range(10):
        paste_at(hud, hud_sheet, n, tile(font, n, colours).crop((0, 0, 7, 7)), bottom=False)
    coin = tile(font, 0x2A, colours)
    for i in (12, 13, 14):
        x1, y1, x2, y2, *_ = frame_box(hud_sheet, i)
        hud.paste((0, 0, 0, 0), (x1, y1, x2, y2))
        art = coin.crop(((8 - (x2 - x1)) // 2, 0, (8 - (x2 - x1)) // 2 + (x2 - x1), 8))
        hud.alpha_composite(art, (x1, y1))
    x1, y1, x2, y2, *_ = frame_box(hud_sheet, 26)
    hud.paste((0, 0, 0, 0), (x1, y1, x2, y2))
    hud.alpha_composite(tile(font, 0x2B, colours).crop((0, 0, x2 - x1, y2 - y1)), (x1, y1))
    head = mario_frame(rom, vram, 0x00, colours, scaled=False).crop((2, 3, 14, 15))
    x1, y1, x2, y2, *_ = frame_box(hud_sheet, 25)
    hud.paste((0, 0, 0, 0), (x1, y1, x2, y2))
    hud.alpha_composite(head, (x1, y1))
    hud.save(sprite / "Hud.png", optimize=True)

    def obj(fid: int) -> Image.Image:
        return up(compose(vram, rom.object_pieces(fid), colours))

    def obj1(fid: int) -> Image.Image:
        return compose(vram, rom.object_pieces(fid), colours)

    item_sheet = load("Item")
    item = recolour(Image.open(demo_sprite / "ItemOverworld.png"), colours)
    for i, f in ITEMS.items():
        paste_at(item, item_sheet, i, obj(f), small=obj1(f))
    save_all(item, demo_sprite, sprite, "Item")

    enemy_sheet = load("Enemy")
    enemy = recolour(Image.open(demo_sprite / "EnemyOverworld.png"), colours)
    for i, f in ENEMIES.items():
        paste_at(enemy, enemy_sheet, i, obj(f), small=obj1(f))
    save_all(enemy, demo_sprite, sprite, "Enemy")

    bullet_sheet = load("Bullet")
    bullet = recolour(Image.open(demo_sprite / "Bullet.png"), colours)
    ball = up(compose(vram, rom.mario_pieces(0x0F), colours))  # the superball ($0F, tile $62), at the common scale
    for i in range(4):
        paste_at(bullet, bullet_sheet, i, ball, bottom=False)
    bullet.save(sprite / "Bullet.png", optimize=True)

    # The Demo's decoration sheet (SMB3 bushes, round trees, fences): SML1 has none of them, so they are hidden
    # (Mario Maker rule) with an empty sheet of the same size instead of showing another game's art.
    bg = Image.open(demo_sprite / "Background.png")
    Image.new("RGBA", bg.size).save(sprite / "Background.png", optimize=True)

    ts = style_dir / "ThemeSettings.json"
    settings = json.loads(ts.read_text(encoding="utf-8-sig")) if ts.exists() else {"ThemeVersion": 1}
    settings.update({"MvrOwnHud": True, "SupportedPowerUps": "", "UnsupportedTypes": unsupported_types()})
    ts.write_text(json.dumps(settings, indent=2) + "\n", encoding="utf-8")
    sys.path.insert(0, str(Path(__file__).resolve().parent))  # the original game only reads ThemeSettings.sfmb_theme
    import orig_theme_io
    orig_theme_io.write_sfmb_theme(style_dir, settings)
    print(f"  {style_dir.name}: Mario (small/super/fire), HUD, items, enemies, superball -> {sprite}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rom", type=Path, default=Path(os.environ.get("SML1_ROM", ROM)))
    ap.add_argument("--live", type=Path, default=LIVE, help="play copy")
    ap.add_argument("--install", type=Path, help="SML1 data folder (default <live>/Data/SML1)")
    ap.add_argument("--demo", type=Path, help="Demo 2.1 data folder (default <live>/Data/Demo 2.1)")
    a = ap.parse_args()
    if not a.rom.exists():
        sys.exit(f"ROM not found: {a.rom} (pass --rom or set SML1_ROM)")
    data = a.rom.read_bytes()
    sha = hashlib.sha1(data).hexdigest()
    print(f"ROM {a.rom.name}: SHA1 {sha} ({KNOWN_SHA1.get(sha, 'unknown revision - addresses may differ')})")
    rom = Sml1Rom(data)
    install = a.install or a.live / "Data" / "SML1"
    demo = (a.demo or a.live / "Data" / "Demo 2.1") / "Resources" / "Sprite"
    if not demo.exists():
        sys.exit(f"Demo sprite folder not found: {demo}")
    for style, colours in PALETTES.items():
        style_dir = install / "Resources" / "GameThemes" / style
        if not style_dir.exists():
            print(f"  ! {style_dir} missing (run build_sml1_style.py first); skipped")
            continue
        build_style(rom, demo, style_dir, colours)
    print("done")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
