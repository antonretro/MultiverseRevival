#!/usr/bin/env python3
"""Build the editable Frostcoil Foundry stage using Python 3 and msgpack.

Run from any directory. No game install, external art or audio files are read.
"""
import argparse
import base64
from pathlib import Path
import zlib

import msgpack

# Rows are authored top down. The map stores bottom-up RGBA and little-endian tiles.
PALETTE = {
    ".": "00000000", "K": "111633ff", "V": "2b2352ff", "P": "543772ff",
    "L": "a072bcff", "B": "264c83ff", "b": "3177acff", "T": "25b5c3ff",
    "M": "72f3eaff", "W": "f2fffeff", "Y": "fff3a1ff", "G": "ffb437ff",
    "O": "e56725ff", "R": "ab354bff", "F": "ff577cff", "D": "293c65ff",
}
RGBA = {key: bytes.fromhex(color) for key, color in PALETTE.items()}


def zipped(raw):
    return base64.b64encode(zlib.compress(raw, 9)).decode("ascii")


class Art:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.pixels = [["."] * w for _ in range(h)]

    def box(self, x, y, w, h, color):
        assert 0 <= x <= x + w <= self.w and 0 <= y <= y + h <= self.h
        for row in self.pixels[y:y+h]:
            row[x:x+w] = [color] * w

    def stamp(self, x, y, rows, mirror=False):
        for dy, row in enumerate(rows):
            for dx, c in enumerate(row[::-1] if mirror else row):
                if c != ".":
                    self.box(x+dx, y+dy, 1, 1, c)

    def texture(self, name):
        raw = b"".join(RGBA[c] for row in reversed(self.pixels) for c in row)
        return dict(ID=name, Width=self.w, Height=self.h,
                    DataType="ZippedBase64", Data=zipped(raw))


def owl(flying, frame, firing=False):
    """Copper clockwork owl. Feet alternate, wings spread and the lens shutters."""
    art = Art(60, 44)
    lift = [0, 1, 0, 1][frame] if not flying else [0, 2, 3, 1][frame]
    y = 5 - lift
    for right in (False, True):
        def arm(x, dy, rows):
            art.stamp(60 - x - len(rows[0]) if right else x, y + dy, rows, right)

        if flying:
            # A stepped wing hinge, with separate long and short flight feathers.
            for j, length in enumerate((16, 14, 11, 8)):
                x = 18-length
                for i in range(length):
                    dy = 13 + 4*j + (length-i)*[-3, -1, 2, 0][frame]//4
                    arm(x+i, dy, ["K", "W", "M", "T", "B", "K"])
            arm(10, 13, ["...KKKKK", ".KKMMMMK", "KMWTTTBK", "KMTBBTBK",
                         "KTTBVTBK", "KBTTTTBK", ".KBBBDKK", "..KKKK.."])
            arm(19, 29, ["KKKKKKK", "KBBBTBK", ".KTTTK.", ".KMWMK.", "..KMK..", "...K..."])
        else:
            foot = [0, 2, 0, -1][(frame + 2*right) % 4]
            arm(16+foot, 31, ["..KKKKKKKK", "..KBBBVVBK", "..KTBBVVBK", ".KKKKKKKKK",
                              "KYYYYYGOGK", "KGGOGGOORK", "KORRORRRRK", "KKKKKKKKKK"])
            arm(8, 15+foot, ["....KKKKK", "..KKYYGGK", ".KYGGOOOK", ".KGGOORRK",
                             "KKOOKKKKK", "KRRKMMTBK", "KVKMWMTBK", "KVKMTTBVK",
                             "KVKBBBVKK", "KKVKKKKVK", "KGGOOORRK", ".KOOORRKK", "..KKKKK.."])

    # Riveted shell, twin ears, wind-up crest, dark faceplate and bright glass eyes.
    for right in (False, True):
        for i, inset in enumerate([5, 3, 2, 1, 1] + [0]*19 + [1, 1, 2, 3, 4, 6, 8, 9]):
            width = 16-inset
            x = 30 if right else 30-width
            color = "K" if i in (0, 31) else "Y" if i < 3 else "G" if i < 19 else "O" if i < 26 else "R"
            art.box(x, y+3+i, width, 1, color)
            art.box(30+width-2 if right else x, y+3+i, 2, 1, "K")
        arm(14, 0, ["KKK.......", "KYKKK.....", "KYYGKKK...", "KYGGOOKKK.",
                    "KYGGOORKKK", ".KGOORRGGG", ".KORRKGYYY", "..KRKGYGGO"])
        arm(16, 9, ["..KKKKKKKKKKKK", ".KKDDDDDDKKKKK", "KKDBBBBBBDDKKK",
                    "KDBKKKKKKBBVDK", "KDBKKKKKKKKVVK", "KDBKKKKKKKKKVK",
                    "KDBKKKKKKKKKVK", "KDBKKKKKKKKKVK", "KVBKKKKKKKKKVK",
                    "KVVKKKKKKKKVVK", ".KVVKKKKKKVVKK", ".KKVVVVVVVVKKG",
                    "..KKKKKKKKKKGG"])
        if firing:
            arm(20, 12, ["..YYYY..", ".YWWWWY.", "YWWWWWWY", "YWWWWWWY", ".YWWWWY.", "..YYYY.."])
        elif flying:
            arm(20, 13, ["MM......", "WMMM....", "WWWWMM..", ".MWWWWM.", "..TMMM.."])
        elif frame == 3:
            arm(20, 15, [".MMMMM.", "MTTTTTM"])
        else:
            arm(20, 12, ["..MMM..", ".MWWWM.", ".MWWTM.", ".MMMTM.", "..TTT.."])
        arm(17, 23, ["KKKKKKKK", "KYGGGOGK", ".KOOOOOK", "..KRRRKK", "...KKKK."])
    art.stamp(25, y+1, ["...KKKK...", "..KMMMMK..", ".KMWTTTMK.", ".KMTBBTMK.",
                       "..KTTTTK..", "...KKKK..."])
    art.stamp(27, y+16, [".KKKK.", "KYYYYK", "KGGGGK", ".KOOK.", "..KK.."])
    art.stamp(25, y+23, ["...KKKK...", "..KBBBBK..", ".KBMMMMBK.", "KBMWYYWMBK",
                        "KBMWYYWMBK", ".KBMMMMBK.", "..KBBBBK..", "...KKKK..."])
    if flying:
        swap = dict(Y="W", G="M", O="T", R="B", M="F", T="R", B="P", D="V")
        art.pixels = [[swap.get(c, c) for c in row] for row in art.pixels]
    return art


def relay(armed, frame):
    art = Art(26, 20)
    art.stamp(0, 2-frame, ["..KKKK..............KKKK..", ".KMMMMKK..........KKMMMMK.",
                           "KBBTTTBKKKKKKKKKKBBTTTBBBK", ".KKBBKKKMMMMMMMMKKKBBKKKK.",
                           "...KKKMTTTTTTTTTTTTMKKK..."])
    art.stamp(4, 5, ["..KKKKKKKKKKKKKK..", ".KWWMMMMMMMMMMMMK.", "KMTTTTTTTTTTTTTTBK",
                     "KTBKKKKKKKKKKKKBTK", "KBKDDKKKKKKKKDDKBK", "KBKKKKKMMMMKKKKKBK",
                     "KBKKKKKMWMMKKKKKBK", "KVKKKKKMTTMKKKKKVK", ".KVKKKKKKKKKKKKVK.",
                     "..KKVVVVVVVVVVKK..", "...KKKKKKKKKKKK...", ".....KGGGGGGK.....",
                     "......KKKKKK......"])
    if armed:
        art.pixels = [[dict(M="Y", T="G", B="O", V="R").get(c, c) for c in row] for row in art.pixels]
    return art


def tile(ice):
    art = Art(16, 16)
    art.box(0, 0, 16, 16, "K")
    art.box(1, 1, 14, 14, "T" if ice else "P")
    art.box(2, 2, 12, 12, "B" if ice else "D")
    art.box(1, 1, 14, 2, "M" if ice else "L")
    art.box(2, 1, 8, 1, "W")
    if ice:
        art.stamp(3, 4, ["....MM....", "....WW....", "M...WW...M", ".MW.WW.WM.",
                         "..MWWWWM..", ".MW.WW.WM.", "M...WW...M", "....WW....", "....MM...."])
    else:
        for x in (2, 8):
            for j in range(4):
                art.box(x+j, 10-j, 3, 2, "G")
        art.box(1, 13, 14, 1, "V")
    return art


def pine():
    art = Art(34, 54)
    art.box(14, 39, 6, 15, "V")
    art.box(15, 39, 2, 15, "P")
    for top, height in [(18, 29), (9, 24), (0, 19)]:
        for i in range(height):
            r = 1 + i*4//7
            for x in range(17-r, 17+r):
                dx = abs(2*x-33)//2
                band = i - dx//2 + (x//3)%2
                if i > height-5+dx//4 and dx < r-1:
                    continue
                stripe = min(4, max(0, (band-height//4)//3))
                art.box(x, top+i, 1, 1, ("WMTbB" if x < 17 else "MTbBD")[stripe])
    for x, y in [(14,12),(20,22),(9,29),(14,36),(24,39)]:
        art.box(x, y, 2, 2, "G")
        art.box(x, y, 1, 1, "Y")
    return art


def beacon(frame):
    art = Art(14, 32)
    art.box(5, 12, 4, 20, "K")
    art.box(6, 13, 1, 18, "b")
    art.box(3, 28, 8, 4, "D")
    art.box(2, 27, 10, 2, "K")
    art.stamp(0, 0, ["......KK......", ".....KGGK.....", "...KKKKKKKK...", "..KMTTTTTTTK..",
                     ".KWWMMMMMMMMK.", "KKKKKKKKKKKKKK", "..KOGGGGGGOK..", "..KGYYYYYYGK..",
                     "..KGYWWWWYGK..", "..KGYWWWWYGK..", "..KGYYYYYYGK..", "..KOGGGGGGOK..",
                     ".KKKKKKKKKKKK.", "..KBBTTTTBBK..", "...KKKKKKKK..."])
    if frame:
        art.box(4, 8, 6, 2, "Y")
        art.box(5, 7, 4, 2, "W")
    return art


def glacier():
    """Keep the waterline visible even when the style has no liquid sheet."""
    art = Art(56, 40)
    for x in range(56):
        top = (1, 1, 2, 2, 1, 1, 0, 0)[x % 8]
        art.box(x, top, 1, 2, "W")
        art.box(x, top+2, 1, 3, "M")
        art.box(x, top+5, 1, 35-top, "T")
        art.box(x, 17+(x%9)//3, 1, 14, "b")
        art.box(x, 29+(x%11)//4, 1, 11-(x%11)//4, "B")
    for x, y in [(2, 12), (10, 8), (23, 14), (41, 10), (32, 26), (7, 32)]:
        art.box(x, y, 5, 1, "M")
    return art


# Five rows per glyph keep the in-world signs readable at native scale.
GLYPHS = dict(zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789>",
                  ("25755 65656 34443 65556 74647 74644 34553 55755 72227 11152 "
                   "55655 44447 57755 57775 25552 65644 25573 65655 34216 72222 "
                   "55557 55552 55775 55255 55222 71247 75557 26227 71247 71217 "
                   "55711 74617 46757 71222 75757 75711 42124").split()))


def sign(text, hint=""):
    # Keep each two-line sign editable on the 64-pixel canvas.
    w = 4 * max(len(text), len(hint)) + 9
    h = 21 if hint else 13
    assert w <= 64
    art = Art(w, h)
    art.box(2, 0, w-4, h, "K")
    art.box(0, 2, w, h-4, "K")
    art.box(2, 1, w-4, 1, "G")
    art.box(2, h-2, w-4, 1, "O")
    for line, words in enumerate((text, hint)):
        left = (w - 4*len(words) + 1)//2
        for i, c in enumerate(words):
            for y, row in enumerate(GLYPHS.get(c, "")):
                for x in range(3):
                    if int(row) & (4 >> x):
                        color = "Y" if line or c.isdigit() or c == ">" else "W"
                        art.box(left+4*i+x, 4+8*line+y, 1, 1, color)
    return art


def make_stage(practice=False, stickman=False):
    width = 144
    textures, events, enemies, items, templates = [], [], [], [], []
    tiles = [[0] * width for _ in range(13)] + [[121] * width for _ in range(3)]
    objects = [dict(Type=1003, X=78 if practice else 3, Y=12)]

    def art(name, bitmap):
        textures.append(bitmap.texture(name))
        return name

    def event(kind, x, y, **params):
        events.append(dict(Type=kind, X=x*16, Y=y*16, **params))

    def enemy(kind, x, y, **params):
        enemies.append(dict(Type=kind, X=x*16, Y=y*16, **params))

    def item(x, y, kind=2001):
        items.append(dict(Type=kind, Index=y*width+x))

    def area(x, span, zoom):
        event(6991, x, 13, Width=span, Height=14, Zoom=zoom)

    def label(x, y, text, hint=""):
        pic = art("Sign" + text.replace(" ", "").replace(">", ""), sign(text, hint))
        event(6040, x, y, PixelArtID=pic, Scale=2, Layer=1)

    def frames(name, count, painter):
        return ",".join(art(name+str(i+1), painter(i)) for i in range(count))

    # 100 damage per hit. The first hit swaps the template before the second can kill it.
    for flying, name in enumerate(("Brass", "Aurora")):
        loop = frames(name, 4, lambda i: owl(flying, i))
        shot = frames(name+"Cast", 2, lambda i: owl(flying, i, True))
        stage = (dict(Behavior=3, FlyStyle=7, FlyAngle=90, FlyDistance=51, FlySpeed=1.45,
                      HP=150, Weapon=8, WeaponInterval=1, MVR_SoundShoot="ThrowFireball")
                 if flying else
                 dict(Behavior=2, WalkStyle=0, WalkSpeed=0.48, HP=200, Weapon=1, WeaponInterval=3,
                      MVR_SoundShoot="Hammer", TransformCondition=1, TransformConditionValue=100,
                      TransformDelay=0, TransformID="Aurora"))
        templates.append(dict(ID=name, PixelArtID=loop, **{"PixelArtID-Walk": loop, "PixelArtID-Throw": shot},
                              PixelArtDelay=7, HitBoxWidth=36, HitBoxHeight=38, ShowHPBar=True,
                              OnStomp=4, OnHitSpinJump=4, OnHitFireBall=0, WeaponChance=100,
                              MVR_SoundStomp="Pressed", MVR_SoundHit="HitBlock", MVR_SoundDie="Kicked", **stage))

    # A reusable jump switch. Ordinary attacks cannot defeat this solid-top drone.
    for armed, name in enumerate(("Scout", "Flare")):
        loop = frames(name, 2, lambda i: relay(armed, i))
        templates.append(dict(ID=name, Behavior=0, CanHurtPlayer=False, CanPlayerStandOn=True,
                              HitBoxWidth=22, HitBoxHeight=17, PixelArtID=loop, PixelArtDelay=8,
                              OnStomp=1, OnHitFireBall=3, OnHitIceBall=2, OnHitObject=3, OnHitShell=3,
                              Weapon=7 if armed else 0, WeaponInterval=1, WeaponChance=100,
                              TransformID="Scout" if armed else "Flare", TransformCondition=8 if armed else 7,
                              TransformConditionValue=16 if armed else 8, TransformDelay=95 if armed else 0,
                              MVR_SoundShoot="ThrowFireball"))

    blocks = [dict(Type=900, Name="Frost glass", PixelArtID=art("Frost", tile(True)), CollideWith=3),
              dict(Type=901, Name="Foundry plate", PixelArtID=art("Plate", tile(False)), CollideWith=3)]
    art("WinterPine", pine())
    for i, x in enumerate((1, 11, 17, 21, 27, 36, 43, 49, 56, 61, 64, 73, 75, 80, 95, 99, 110, 120, 125, 139, 141)):
        event(6040, x, 13, PixelArtID="WinterPine", Scale=1+i%2, Layer=1, MVROffsetX=5-i%4,
              MVROffsetY=2, FlipH=bool(i%2), Opacity=80 if i%2 else 95)

    lamps = frames("Beacon", 2, beacon)
    for x in (5, 18, 32, 48, 63, 74, 96, 104, 121, 131):
        event(6044, x, 13, PixelArtID=lamps, Scale=1, Delay=12)
    # The opening jet lifts the player above the ramp. The crab patrols the raised ledge.
    label(8, 6.25, "FROSTCOIL")
    item(6, 12, 2991)
    objects.append(dict(Type=1001, X=12, Y=11, Direction=1, Length=2, MVRBubbleJet=5))
    for x in range(9, 18):
        item(x, 5+abs(13-x)//2)
    area(13, 10, 125)
    for x in range(19, 31):
        h = min(x-18, 31-x, 3)
        for y in range(13-h, 13):
            tiles[y][x] = 121
        tiles[13-h][x] = 768 if x < 22 else 769 if x >= 28 else 900
    enemy(3991, 26, 10)
    label(24, 6, "NO SLIDE", "HOLD DOWN")

    # A shallow tile pool with a right-facing jet and an easy, flat exit.
    label(39, 6.75, "SWIM EXPERT", "UP OR DOWN")
    art("Glacier", glacier())
    for x in (36.5, 43.5):
        event(6040, x, 13, PixelArtID="Glacier", Scale=2, Layer=1, Opacity=78)
    for x in range(33, 47):
        for y in range(8, 13):
            tiles[y][x] = 85 if y == 8 else 101
        if x % 2:
            item(x, 9 if x % 4 == 1 else 11)
    objects.append(dict(Type=1009, X=34, Y=11, LeftToRight=False, Length=2, MVRBubbleJet=9))
    event(6050, 40, 14, Width=14, Height=16, BGM="Underwater")
    label(54, 6.5, "JUMP TO ARM")
    enemy(3068, 56, 11, TemplateID="Scout")
    for x in (52, 54, 56, 58, 60):
        item(x, 7)
    area(55, 11, 120)

    label(69, 6, "BOSS >")
    for x in range(64, 74):
        item(x, 10)
    objects.append(dict(Type=1008, X=77, Y=12))
    item(79, 12, 2991)
    item(94, 12, 2991)
    # Low stops confine the walking phase. Flight stays within reach of a jump.
    for x in (82, 93):
        tiles[12][x] = 901
    for x in range(82, 94):
        tiles[13][x] = 901
    label(88, 7.75, "OWL 1 > 2")
    area(87.5, 19, 135)
    event(6050, 88, 14, Width=22, Height=16, BGM="Castle")
    enemy(3068, 89, 13, TemplateID="Brass")
    # Keep the optional star inside a block past the arena so it cannot drift into the fight.
    label(110.5, 6.5, "MAGNET STAR", "HIT BLOCK")
    label(119, 6.5, "GET STAR", "PULL IN COINS")
    tiles[9][110] = 2
    item(110, 9, 2005)
    for x in range(113, 126):
        for y in (8, 10):
            item(x, y)
    enemy(3061, 121, 4, DelayUntilFirstDive=80, DelayBeforeDive=24, DiveDepth=142, DiveDuration=90)
    event(6001, 132, 13)
    event(6002, 137, 13)
    data = b"".join(v.to_bytes(2, "little") for row in tiles for v in row)
    return dict(MMR=dict(Format=1), Version="Neoarc's Mario Map v2.4", Creator="Multiverse Revival",
                Title="Frostcoil Foundry" + (" - Boss practice" if practice else ""),
                GameTheme="Stickman" if stickman else "SMW", Theme="Overworld" if stickman else "Snow",
                MaxPage=width//16, MaxVerticalPage=1,
                AbilityFlag=0x40000 | 0x80000 | 0x100000 | 0x1000, InitialHP=6, MaxHP=6,
                Time=500, MVRSnow=True, RestartBGMMethod=0, TileData=zipped(data),
                Texture=textures, MVRCustomBlocks=blocks, CustomEnemyTemplate=templates,
                MVRClearCondition=[dict(Type="DefeatType", Target=1, Object=3068)],
                MapObject=objects, EventObject=events, Enemy=enemies, Item=items)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--practice", action="store_true", help="Start near the owl with a fresh power-up")
    parser.add_argument("--stickman", action="store_true", help="Use the built-in style without a Graphics Pack")
    args = parser.parse_args()
    doc = make_stage(args.practice, args.stickman)
    args.output.write_bytes(b"Multiverse Revival Map|" + msgpack.packb(doc, use_bin_type=True))
