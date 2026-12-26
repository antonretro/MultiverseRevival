#!/usr/bin/env python3
"""Enemies Mario Multiverse had numbers for but never finished, drawn from YOUR OWN Super Mario Bros. 3 (NES) and Super Mario World
(SNES) ROMs, into the SMB3 and SMW styles. Nothing it writes goes into git.

    python rom_creatures.py --smb3 <smb3.nes> --smw <smw.sfc> <GameThemes folder with SMB3 and SMW>

SMW:  Sprite/E_BlueKoopa, E_YellowKoopa   3062 / 3063, the pack's own red Koopa in the ROM's blue and yellow (SMW swaps the colours too)
      EnemyLibrary: Mechakoopa (3065), Sumo Bro (3055)
SMB3: EnemyLibrary: Spike (3057) and its ball (3058), Fire Snake (3066), Baby Blooper (3038)
The library ones are ready-made Custom Enemies (like Wonder's, tools/wonder/make_wonder_library.py): the level carries what it uses.
Not made, no such picture in any game: 3052 Cooligan.
[C] = read from the ROM; the timings of a Custom Enemy are GUESS unless noted.
"""
import argparse
import base64
import importlib.util
import json
import sys
import zlib
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
_s = importlib.util.spec_from_file_location("smwfont", HERE.parent / "build_smw_font.py")
smwfont = importlib.util.module_from_spec(_s)
_s.loader.exec_module(smwfont)
CLEAR = (0, 0, 0, 0)


# ---- the two consoles' tiles --------------------------------------------------------------------------------------------------------
class Snes:
    def __init__(self, path):
        self.rom, self.pages = Path(path).read_bytes(), {}

    def palette(self, row):  # sprite rows 8-D, colours 2-7: $00B280 [C]; scaled by 8 like the pack's own pictures
        def col(a):
            v = self.rom[a] | self.rom[a + 1] << 8
            return tuple((v >> s & 31) * 8 for s in (0, 5, 10)) + (255,)
        return [CLEAR, (255, 255, 255, 255)] + [col(smwfont.lo(0x00B280) + row * 12 + c * 2) for c in range(6)]

    def tile(self, page, n, row, size=8):
        d = self.pages.setdefault(page, smwfont.gfx_file(self.rom, page))
        pal, im = self.palette(row), Image.new("RGBA", (size, size))
        for ty in range(size // 8):
            for tx in range(size // 8):
                o = (n + ty * 16 + tx) * 24
                for y in range(8):
                    for x in range(8):
                        b = 7 - x
                        im.putpixel((tx * 8 + x, ty * 8 + y), pal[d[o + 2 * y] >> b & 1 | (d[o + 2 * y + 1] >> b & 1) << 1 | (d[o + 16 + y] >> b & 1) << 2])
        return im


class Nes:
    BLACK, TAN, WHITE = (31, 31, 31, 255), (255, 217, 178, 255), (255, 255, 255, 255)  # the colours of the SMB3 pack's own sheet
    RED, GREEN = (247, 57, 16, 255), (33, 173, 16, 255)

    def __init__(self, path):
        b = Path(path).read_bytes()
        prg = b[4] * 16384
        self.chr = b[16 + prg:16 + prg + b[5] * 8192]

    def column(self, bank, n, pal, flip=False):  # 8 x 16, the way the NES draws SMB3's things
        im = Image.new("RGBA", (8, 16))
        for h in range(2):
            t = self.chr[(bank * 64 + n + h) * 16:][:16]
            for y in range(8):
                for x in range(8):
                    im.putpixel((x, h * 8 + y), ((CLEAR,) + pal)[t[y] >> (7 - x) & 1 | (t[y + 8] >> (7 - x) & 1) << 1])
        return im.transpose(Image.FLIP_LEFT_RIGHT) if flip else im

    def body(self, bank, n, pal, mirror=False):  # 16 x 16: two columns, or one and its mirror
        im = Image.new("RGBA", (16, 16))
        im.paste(self.column(bank, n, pal), (0, 0))
        im.paste(self.column(bank, n if mirror else n + 2, pal, mirror), (8, 0))
        return im


def put(size, *parts):
    im = Image.new("RGBA", size)
    for p, at in parts:
        im.alpha_composite(p, at)
    return im


def right(im):  # every enemy picture faces right (Enemy.h)
    return im.transpose(Image.FLIP_LEFT_RIGHT)


# ---- the enemies --------------------------------------------------------------------------------------------------------------------
STAND, WALK, FLY, STATIC = 1, 2, 3, 0
HURT, PARA, SQUASH, DAMAGE, FLIP = 1, 2, 3, 4, 6
IMMUNE = 3


def smw_enemies(s):
    # Mechakoopa: tiles $03:B32F, places $03:B2FF / $03:B307, page GFX24, green [C]. 24 x 24 plus its key behind it.
    def mecha(tiles, ys, key):
        big = zip(tiles, (-8, 8, -8, 0), ys, (16, 8, 8, 16))
        return right(put((32, 24), *[(s.tile(0x24, t, 5, z), (x + 8, y + 8)) for t, x, y, z in big], (s.tile(0x24, key, 5), (23, 8))))
    keys = (0x70, 0x71, 0x72, 0x71)
    walk = [mecha((0x40, 0x42, 0x60, leg), (y, y, y + 16, 0), k) for leg, y, k in zip((0x51, 0x0A, 0x0C, 0x0E), (-8, -7, -8, -7), keys)]
    down = [mecha((0x00, 0x02, 0x10, 0x01), (y, 0, y + 8, 0), k) for y, k in ((0, 0x70), (-3, 0x71))]
    yield "Mechakoopa", [
        dict(ID="Mechakoopa", box=(15, 16), Walk=walk, PixelArtDelay=6, Behavior=WALK, WalkStyle=2, WalkSpeed=.5, HP=200, OnStomp=DAMAGE,
             TransformCondition=1, TransformConditionValue=100, TransformID="Mechakoopa (Stunned)", OnHitFireBall=IMMUNE),
        dict(ID="Mechakoopa (Stunned)", box=(15, 14), pics=[down[0]] * 6 + down * 4, PixelArtDelay=18, Behavior=STAND, CanHurtPlayer=False, HP=100,
             OnStomp=FLIP, TransformCondition=2, TransformConditionValue=255, TransformID="Mechakoopa", OnHitFireBall=IMMUNE)]   # $FF ticks [C]
    # Sumo Bro: tiles $02:DE0E, places $02:DDC6 / $02:DDF6, page GFX09, yellow; tile 66 is on the page before [C].
    def sumo(tiles, xs, ys, z):
        parts = [(s.tile(0x09 if t != 0x66 else 0x13, t & 0x7F, 2, n), (x + 12, y + 8)) for t, x, y, n in zip(tiles, xs, ys, z)]
        return right(put((40, 24), *reversed(parts)))
    up, small = (-8, -8, 0, 0), (8, 8, 16, 16)
    a = sumo((0x98, 0x99, 0xA7, 0xA8), (-1, 7, -4, 4), up, small)
    b = sumo((0x98, 0x99, 0xAA, 0xAB), (-1, 7, -4, 4), up, small)
    legs = sumo((0xEE, 0xEE, 0xC5, 0xC6), (-1, -1, -4, 4), up, (16,) * 4)
    kick = [sumo((0x80, 0x80, 0xC1, 0xC3), (2, 2, -12, 4), (-8, -8, y, 0), (16,) * 4) for y in (1, -1)]
    bolt = [s.tile(0x09, t, 2, 16) for t in (0x48, 0x4A)]
    flame = [put((16, 32), (s.tile(0x09, 0x4C, 2, 16), (0, 0)), (s.tile(0x09, 0x6C, 2, 16), (0, 16)))]
    flame.append(right(flame[0]))
    yield "Sumo Bro", [
        dict(ID="Sumo Bro", box=(15, 22), pics=[a], Walk=[a, b], Throw=[legs, legs] + kick, PixelArtDelay=8, Behavior=WALK, WalkStyle=1,
             WalkSpeed=.4, Weapon=1, WeaponInterval=3, MVR_Shot="Sumo Bro (Lightning)", OnStomp=FLIP),
        dict(ID="Sumo Bro (Lightning)", box=(12, 16), pics=bolt, PixelArtDelay=4, Behavior=WALK, WalkSpeed=1.0, OnStomp=HURT, TransformCondition=2,
             TransformConditionValue=30, TransformID="Sumo Bro (Fire)", immune=True),
        dict(ID="Sumo Bro (Fire)", box=(12, 24), pics=flame, PixelArtDelay=4, Behavior=STAND, OnStomp=HURT, MVR_Life=120, immune=True)]


def smb3_enemies(n):
    # Object 29 Spike: bank 0A, palette 2 (the green Koopa's) [C]: two steps, mouth, mouth full; the ball = one column and its mirror.
    green, red, white = (n.BLACK, n.TAN, n.GREEN), (n.BLACK, n.TAN, n.RED), (n.BLACK, n.WHITE, n.WHITE)
    step, gulp = [right(n.body(0x0A, t, green)) for t in (0x00, 0x04)], [right(n.body(0x0A, t, green)) for t in (0x08, 0x0C)]
    ball = n.body(0x0A, 0x14, green, mirror=True)
    lift = [put((16, 32), (g, (0, 16)), (ball, (0, y))) for g, y in ((gulp[0], 8), (gulp[1], 4), (gulp[1], 1))]
    yield "Spike", [
        dict(ID="Spike", box=(14, 15), pics=step, Walk=step, Throw=lift, PixelArtDelay=8, Behavior=WALK, WalkStyle=1, WalkSpeed=.3, Weapon=1,
             WeaponInterval=3, MVR_Shot="Spike (Ball)", OnStomp=SQUASH),
        dict(ID="Spike (Ball)", box=(14, 14), pics=[ball], PixelArtDelay=8, Behavior=WALK, WalkSpeed=1.0, RollingStyle=2, OnStomp=HURT, immune=True)]
    # Fire Snake: bank 0E, 20 / 24 the head, 08 and 0A the flames that follow it, red [C]. It hops after Mario; the tail lies behind.
    heads, tails = [n.body(0x0E, t, red) for t in (0x20, 0x24)], [n.column(0x0E, t, red) for t in (0x08, 0x0A)]
    snake = [put((80, 16), *[(tails[(i + k) % 2], (24 - 8 * i, 0)) for i in range(3)], (heads[k], (32, 0))) for k in range(2)]
    yield "Fire Snake", [
        dict(ID="Fire Snake", box=(12, 14), pics=snake, PixelArtDelay=5, Behavior=WALK, WalkStyle=2, WalkSpeed=.5, JumpStyle=1, JumpSpeed=2.0,
             OnStomp=HURT, immune=True)]
    # The Blooper Nanny's little ones: bank 1A, columns 34 and 36, one baby each [C].
    baby = [n.column(0x1A, t, white).crop((0, 0, 8, 10)) for t in (0x34, 0x36)]
    yield "Baby Blooper", [
        dict(ID="Baby Blooper", box=(8, 9), pics=baby, PixelArtDelay=12, Behavior=FLY, FlyStyle=3, FlySpeed=.6, OnStomp=HURT)]


# ---- writing ------------------------------------------------------------------------------------------------------------------------
def library(folder, name, states):
    pics, templates = [], []

    def ids(ims):
        out = ""
        for im in ims:
            if not any(im is p for p in pics):
                pics.append(im)
            out += f"{name}_{next(i for i, p in enumerate(pics) if p is im)},"
        return out
    for st in states:
        st = dict(st)
        w, h = st.pop("box")
        t = {"ID": st.pop("ID"), "Maker": "Nintendo", "HitBoxWidth": w, "HitBoxHeight": h}
        if st.pop("immune", False):
            t |= dict(OnHitFireBall=IMMUNE, OnHitShell=IMMUNE, OnHitBoomerang=IMMUNE, OnHitObject=IMMUNE)
        for k, key in (("pics", "PixelArtID"), ("Walk", "PixelArtID-Walk"), ("Throw", "PixelArtID-Throw")):
            if k in st:
                t[key] = ids(st.pop(k))
        templates.append(t | st | {"AbleToFlip": True})
    textures = []
    for i, p in enumerate(pics):  # rows bottom to top, like the editor's own pictures
        data = base64.b64encode(zlib.compress(p.transpose(Image.FLIP_TOP_BOTTOM).tobytes(), 9)).decode()
        textures.append({"ID": f"{name}_{i}", "Width": p.width, "Height": p.height, "DataType": "ZippedBase64", "Data": data})
    folder.mkdir(parents=True, exist_ok=True)
    (folder / f"{name}.json").write_text(json.dumps({"Maker": "Nintendo", "Templates": templates, "Texture": textures}), encoding="utf-8")
    return pics[0]


def shelf(style, enemies):
    faces = {name: library(style / "EnemyLibrary", name, states) for name, states in enemies}
    names, size = sorted(faces), 32
    icons = Image.new("RGBA", (8 * size, size))
    for k, n in enumerate(names):
        im = faces[n].crop(faces[n].getbbox())
        im = im.crop((max(0, im.width - 32), 0, im.width, im.height))
        icons.paste(im, (k * size + (size - im.width) // 2, size - im.height - (size - im.height) // 2))
    icons.save(style / "Sprite" / "RomIcons.png")
    (style / "EnemyLibrary" / "index.json").write_text(json.dumps({"Icons": "RomIcons", "Size": size, "Enemies": names}), encoding="utf-8")
    print(style.name, names)


def koopas(style, s):
    j = json.loads((style / "Sprite" / "Enemy.sprite").read_text(encoding="utf-8-sig"))
    im = Image.open(style / "Sprite" / "EnemyOverworld.png").convert("RGBA")
    red = {c: i for i, c in enumerate(s.palette(4)) if 3 <= i <= 5}  # the shell's three shades
    red_seen = [(248, 0, 0, 255), (184, 0, 0, 255), (136, 0, 0, 255)]
    pics = [im.crop(tuple(map(int, j["Frames"][n]["Rect"].split()))) for n in (13, 14, 17, 18, 19, 20)]
    for key, row in (("E_BlueKoopa", 3), ("E_YellowKoopa", 2)):
        swap = {c: s.palette(row)[red[c]] for c in red_seen if c in red}
        if len(swap) != 3:
            sys.exit(f"the red shell's colours are not where they should be: {red}")
        sheet, frames, x = Image.new("RGBA", (6 * 18, 28)), [], 0
        for p in pics:
            q = p.copy()
            q.putdata([swap.get(c, c) for c in p.getdata()])
            sheet.paste(q, (x, 0))
            frames.append({"Offset": f"8.0 {p.height}.0", "Rect": f"{x} 0 {x + p.width} {p.height}"})
            x += 18
        sheet.save(style / "Sprite" / f"{key}.png")
        anim = [("Walk", "0,1", 8), ("ShellSpin", "2,3,4,5", 4), ("Die", "2", 8)]
        (style / "Sprite" / f"{key}.sprite").write_text(json.dumps({"Frames": frames, "Image": key, "NamedAnimations": [
            {"Name": n, "Frames": f, "Delay": d} for n, f, d in anim], "Version": "Neoarc's Sprite v2.0"}, indent=1), encoding="utf-8")


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--smb3")
    a.add_argument("--smw")
    a.add_argument("out", type=Path)
    a = a.parse_args()
    if a.smw:
        s = Snes(a.smw)
        koopas(a.out / "SMW", s)
        shelf(a.out / "SMW", smw_enemies(s))
    if a.smb3:
        shelf(a.out / "SMB3", smb3_enemies(Nes(a.smb3)))


if __name__ == "__main__":
    main()
