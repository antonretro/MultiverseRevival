#!/usr/bin/env python3
"""Wonder's blocks for the Tile<Theme> sheets, from YOUR OWN dump. A block's model is a flat card: its look is the colour map (or a
grey mask times the material's const_color0), the relief map and the occlusion in the combined map, lit like the ground
(make_wonder_ground). `card` gives one block picture; `apply` puts them over the cells of an existing sheet that show the same block.

    python -I make_wonder_blocks.py <tiles in> <out dir> [Theme ...]
"""
import os
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import bntx  # noqa: E402
import material_params  # noqa: E402
from make_wonder_ground import LIGHT, RAW, lin, normal, occlusion, srgb  # noqa: E402

CELL = 64


def light(n, amb=0.55, gain=1.0, spec=0.0):
    d = np.clip(n @ LIGHT, 0, 1) / LIGHT[2]
    h = LIGHT + np.array([0, 0, 1.0])
    h = h / np.linalg.norm(h)
    return (amb + (1 - amb) * d)[..., None] * gain, spec * (np.clip(n @ h, 0, 1) ** 24)[..., None]


def card(model, mat, part=None, alb="_Alb", nrm="_Nrm", colour=None, gain=1.0, spec=0.06):
    d = bntx.load(RAW / "Model" / f"Object{model}.bfres.zs")
    t = {n: im for n, im, _ in bntx.textures(d)}
    a = lin(np.asarray(t[mat + alb].convert("RGB")) / 255.0)
    size = t[mat + alb].size
    if colour is not None:
        a = a * np.array(colour)
    n = normal(t[mat + nrm].resize(size))
    mix = next((im for k, im in t.items() if k.endswith(mat + "__mix0") and max(im.size) > 8 and (part is None or f"_{part}_" in k)), None)
    dif, sp = light(n, gain=gain, spec=spec)
    return a * dif * occlusion(mix, size) + sp, t


def picture(rgb, alpha=None, size=CELL):
    a = np.ones(rgb.shape[:2]) if alpha is None else alpha
    im = Image.fromarray((np.dstack([srgb(rgb), a]) * 255).round().astype(np.uint8), "RGBA")
    return im.resize((size, size), Image.LANCZOS)


def question(empty=False):
    par = material_params.params(bntx.load(RAW / "Model" / "ObjectBlockHatena.bfres.zs"))["BlockHatenaAMat"]
    c0, side = np.array(par["const_color0"][:3]), np.array(par["const_color3"][:3])
    body, t = card("BlockHatena", "BlockHatenaAMat", "BlockHatena", nrm="_Nrm.0", colour=c0, gain=1.15)
    return body, side, t


def alpha_of(model, mat, alb="_Alb"):
    im = {n: im for n, im, _ in bntx.textures(bntx.load(RAW / "Model" / f"{model}.bfres.zs"))}[mat + alb]
    return np.asarray(im.getchannel(3)).astype(np.float32) / 255


def flat(model, mat, part=None, alb="_Alb", colour=None, gain=1.0, size=CELL):
    rgb, _ = card(model, mat, part, alb, colour=colour, gain=gain)
    return picture(rgb, alpha_of(f"Object{model}", mat, alb), size)


def sound(stripe):
    """The music block: its picture is a grey mask, BlockSoundMat_C_Ex holds the four real colours (red, green, blue, orange).
    How mask and colour mix is ours (GUESS): the note stays dark, the rest takes the colour, the stripes lighter."""
    rgb, t = card("BlockSound", "BlockSoundMat")
    ex = lin(np.asarray(t["BlockSoundMat_C_Ex"].convert("RGB")) / 255.0)[256, 64 + 128 * stripe]
    m = lin(np.asarray(t["BlockSoundMat_Alb"].convert("RGB")) / 255.0)[..., :1]
    k = np.clip((m - 0.5) / 0.5, 0, 1) * 0.35
    return picture(np.where(m > 0.08, rgb / np.maximum(m, 0.05) * (ex * (1 - k) + k) * np.clip(m * 1.8, 0, 1), rgb), alpha_of("ObjectBlockSound", "BlockSoundMat"))


def spikes():
    d = bntx.load(RAW / "Model" / "MapObjTogeAllDirection.bfres.zs")
    t = {n: im for n, im, _ in bntx.textures(d)}
    im = t["MapObjTogeAllDirectionMat_Alb"].crop((0, 0, 128, 128))          # 2048 x 128: sixteen steps of its turn
    return im.resize((CELL, CELL), Image.LANCZOS)


def cap(side, order=(0, 1, 2)):
    """A mushroom platform's cap (left, middle, right tile). Wonder only has red ones; the other two colours the game has are
    the same picture with its colour channels moved (ours)."""
    rgb, t = card("KinokoAshiba", f"KinokoAshibaKasa_{side}")
    red = np.clip((rgb[..., :1] - rgb[..., 1:2]) / np.maximum(rgb[..., :1], 1e-3) * 1.6 - 0.6, 0, 1)
    if order != (0, 1, 2):
        c = rgb[..., :1] * np.array((1.0, 0.33, 0.02) if order == "orange" else (0.05, 0.5, 0.06))
        rgb = rgb * (1 - red) + c * red
    return picture(rgb, alpha_of("ObjectKinokoAshiba", f"KinokoAshibaKasa_{side}"))


def cannon():
    import actors
    actors.RAW = RAW
    a = actors.Actor("EnemyKillerHodai", yaw=0)
    a.shapes = [m for m in a.shapes if "Mark" not in m["material"]]
    return a.shot("Wait", 0, (-0.64, 0, 0.64, 3.05), CELL).convert("RGBA").resize((CELL, CELL * 3), Image.LANCZOS)


BLOCKS = {
    "brick": lambda: picture(card("BlockRenga", "BlockRengaBaseMat")[0]),
    "used": lambda: flat("BlockFix", "ObjectBlockFixMat"),
    "hard": lambda: picture(card("BlockHard", "ObjectBlockHardMat", "ObjectBlockHard", colour=(0.16, 0.11, 0.58), gain=1.6)[0]),
    "cloud": lambda: flat("BlockCloud", "BlockCloudMat"),
    "donut": lambda: flat("BlockChikuwa", "BlockChikuwaMat", "BlockChikuwa"),
    "donut2": lambda: flat("BlockChikuwa", "BlockChikuwaMat", "BlockChikuwa", colour=(1.0, 0.25, 0.1)),   # about to fall (colour: ours)
    "ki": lambda: picture(card("BlockHardBreakable", "HardBlockBreakableKiMat")[0]),
    "ishi": lambda: picture(card("BlockHardBreakable", "ObjectBlockHardBreakableIshiMat")[0]),
    "nature": lambda: picture(card("BlockHard", "ObjectBlockHardNatureMat")[0]),
    "chika": lambda: picture(card("BlockRengaChika", "BlockRengaChikaBaseMat")[0]),
    "snow": lambda: picture(card("BlockSnow", "ObjectBlockSnowMat")[0]),
    "note": lambda: sound(2), "music": lambda: sound(3), "spikes": spikes,
    "on": lambda: flat("BlockOnOff", "BlockOnBodyMat"), "on1": lambda: flat("BlockOnOff", "BlockOnBodyMat", alb="_Alb.1"),
    "off": lambda: flat("BlockOnOff", "BlockOffBodyMat"), "off1": lambda: flat("BlockOnOff", "BlockOffBodyMat", alb="_Alb.1"),
}


def chamfer(im, cut=0.085):              # the card's cut-off corners (the ? block and the empty block)
    y, x = np.mgrid[0:im.height, 0:im.width]
    n = im.width
    dx, dy = np.minimum(x, n - 1 - x), np.minimum(y, n - 1 - y)
    a = np.asarray(im).copy()
    a[..., 3] = (a[..., 3] * np.clip(dx + dy - cut * n + 0.5, 0, 1)).astype(np.uint8)
    return Image.fromarray(a, "RGBA")


def q_block(shine=1.0):
    body, side, t = question()
    n = 512
    b = \
        np.dstack([np.asarray(Image.fromarray(body[..., c].astype(np.float32)).resize((n, n), Image.BICUBIC)) for c in range(3)])
    q = np.asarray(t["BlockHatenaAMat_Alb.1"]).astype(np.float32) / 255              # the "?": white face, black side, alpha outside
    a, face = q[..., 3:], lin(q[..., :3])
    dif, _ = light(normal(t["BlockHatenaAMat_Nrm.1"].resize((n, n))))
    glyph = face * dif + (1 - face) * side
    return chamfer(picture((b * (1 - a) + glyph * a) * shine))


KIND = {1: "brick", 5: "used", 21: "used", 6: "hard", 64: "donut", 65: "donut2", 66: "spikes", 84: "spikes", 102: "cloud",
        4: "note", 164: "note", 165: "note", 166: "note", 167: "note", 86: "music", 168: "music", 169: "music", 170: "music", 171: "music",
        172: "brick", 173: "brick", 174: "brick", 175: "brick", 176: "on", 177: "on1", 180: "off", 181: "off1"}
PIPES = {11, 12, 13, 14, 15, 27, 28, 29, 30, 31, 46, 47, 143, 159}


PICS = {}


def apply(name, src: Path, out: Path):
    """The sheet at 64 px a tile (its @2x partner), the old pictures enlarged, the blocks and the ground's own shapes redrawn."""
    import make_wonder_ground as G
    import make_wonder_style as M
    if not M.KIT.exists():                       # run from a copy of the tools: the repo's kit
        M.KIT = Path(os.environ["MVR_KIT"])
    old = Image.open(src / f"Tile{name}@2x.png").convert("RGBA")
    k = old.width // 256
    sheet = old.resize((old.width * 4 // k, old.height * 4 // k), Image.LANCZOS)
    base = Image.open(G.NSMBU / "TileOverworld@2x.png").convert("RGBA")
    base = base.resize((1024, base.height * 1024 // base.width), Image.LANCZOS)
    pics = PICS or PICS.update({w: BLOCKS[w]() for w in set(KIND.values())}) or PICS
    ids = KIND

    def put(i, im):
        sheet.paste(im, (i % 16 * CELL, i // 16 * CELL))
    for i in range(184):                         # no Wonder block of that kind: the base style's real one, not a stand-in
        c = base.crop((i % 16 * CELL, i // 16 * CELL, i % 16 * CELL + CELL, i // 16 * CELL + CELL))
        if i not in PIPES and i != 121 and i != 3 and c.getbbox():
            put(i, c)
    for i in (112, 114, 128, 129, 130, 144):     # not used by the base style
        pass
    for i, w in ids.items():
        put(i, pics[w])
    for i, s in zip((2, 160, 161, 162, 163), (1, 1, 1.08, 1.15, 1.08)):
        put(i, q_block(s))
    g, inset = G.Ground(G.UNITS[name]), 12
    for row, order in ((35, (0, 1, 2)), (51, "orange"), (67, "green")):
        for j, side in enumerate("LMR"):
            put(row + j, cap(side, order))
    up, mid = flat("KinokoAshiba", "KinokoAshibaKuki1m_Up"), flat("KinokoAshiba", "KinokoAshibaKuki1m_M")
    put(54, up), put(70, mid)
    for i, stem in ((22, up), (38, mid)):        # the same stem under the middle of an even cap: half in each cell
        two = Image.new("RGBA", (2 * CELL, CELL))
        two.paste(stem, (CELL // 2, 0))
        put(i, two.crop((0, 0, CELL, CELL))), put(i + 1, two.crop((CELL, 0, 2 * CELL, CELL)))
    gun = cannon()
    for j, i in enumerate((119, 135, 151)):
        put(i, gun.crop((0, j * CELL, CELL, (j + 1) * CELL)))
    h2 = G.half(G.UNITS[name])
    for first, wall in ((55, h2.wall if h2 else g.wall), (58, g.wall)):   # one-way platforms: the engine draws them from Ground<Theme>
        for ry in range(4):
            for rx in range(3):
                cell = wall.crop((rx * CELL, ry * CELL, rx * CELL + CELL, ry * CELL + CELL)).convert("RGBA")
                if ry == 0 and h2:
                    cell.alpha_composite(h2.pages[(1, 0, 2)[rx]])
                put(first + ry * 16 + rx, cell)
    for i, role in {**M.roles(), 121: {"top"}}.items():
        x, y = i % 8 * CELL, i // 8 % 8 * CELL
        L, R, U, B = (r in role for r in ("left", "right", "top", "bottom"))
        cell = Image.new("RGBA", (CELL, CELL))
        w = g.wall.crop((x, y, x + CELL, y + CELL)).convert("RGBA")
        box = (inset * L, inset * U, CELL - inset * R, CELL - inset * B)
        cell.paste(w.crop(box), box[:2])
        h = CELL // 2
        for gx in ((0, 1) if L and R else (None,)):
            for gy in ((0, 1) if U and B else (None,)):
                l, r, u, b = L and gx != 1, R and gx != 0, U and gy != 1, B and gy != 0
                p = (1 if l else 2 if r else 7) if u else (3 if l else 4 if r else 8) if b else 5 if l else 6 if r else 0
                part = (h * (gx or 0), h * (gy or 0), h * (gx or 0) + (h if gx is not None else CELL), h * (gy or 0) + (h if gy is not None else CELL))
                cell.alpha_composite(g.pages[p].crop(part), part[:2])
        put(i, cell)
    sheet.save(out / f"Tile{name}@2x.png")
    sheet.resize((256, sheet.height // 4), Image.BOX).save(out / f"Tile{name}.png")
    print(name, sheet.size)


if __name__ == "__main__":
    from make_wonder_ground import UNITS
    for theme in sys.argv[3:] or UNITS:
        apply(theme, Path(sys.argv[1]), Path(sys.argv[2]))
