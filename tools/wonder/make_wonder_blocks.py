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
    old = Image.open(src / "TileOverworld@2x.png").convert("RGBA")       # the pipes and the extra rows are the same in every world
    k = old.width // 256
    sheet = old.resize((old.width * 4 // k, old.height * 4 // k), Image.LANCZOS)
    pics = PICS or PICS.update({w: BLOCKS[w]() for w in set(KIND.values())}) or PICS
    ids = KIND

    def put(i, im):
        sheet.paste(im, (i % 16 * CELL, i // 16 * CELL))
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
    wonder_only(sheet)
    save(sheet, name, out)


def save(sheet, name, out):
    sheet.save(out / f"Tile{name}@2x.png")
    sheet.resize((256, sheet.height // 4), Image.BOX).save(out / f"Tile{name}.png")
    print(name, sheet.size)


# ---- nothing in the sheet may come from another game: what Wonder has no block for repeats one of Wonder's own, or stays empty
def three(m, cols):
    """A mask picture's shade -> its material's colours (0.5 = const_color1, 0 = const_color2, 1 = const_color0)."""
    c0, c1, c2 = (np.array(c[:3], np.float32) for c in cols)
    return np.where(m > 0.5, c1 + (c0 - c1) * (m - 0.5) * 2, c2 + (c1 - c2) * m * 2)


def tex_of(model):
    d = bntx.load(RAW / "Model" / f"{model}.bfres.zs")
    return d, {n: im for n, im, _ in bntx.textures(d)}, material_params.params(d)


def bridge(page):
    """The wooden bridge (UnitHashiKiA): rope and planks, half a tile high; the ends are the pages where the rope starts and stops."""
    d, _, par = tex_of("UnitHashiKiA")
    k = "UnitHashiKiAMat"
    alb, nrm, op = (bntx.pages(d, f"{k}_{t}")[page] for t in ("Alb", "Nrm", "OP"))
    m = np.asarray(alb.convert("RGB")).astype(np.float32)[..., :1] / 255
    dif, sp = light(normal(nrm.resize(alb.size)), spec=0.05)
    return picture(three(m, [par[k][f"const_color{i}"] for i in range(3)]) * dif + sp, np.asarray(op.resize(alb.size).getchannel(0)) / 255.0)


def bikkuri():
    """The ! block: grey card = const_color0 (orange), the mark stays white."""
    rgb, t = card("BlockBikkuri", "BlockBikkuriMat", alb="_Alb.0")
    m = lin(np.asarray(t["BlockBikkuriMat_Alb.0"].convert("RGB")) / 255.0)[..., :1]
    c = np.array(tex_of("ObjectBlockBikkuri")[2]["BlockBikkuriMat"]["const_color0"][:3])
    k = np.clip((m - 0.3) / 0.5, 0, 1)
    return chamfer(picture(rgb / np.maximum(m, 0.05) * (c * (1 - k) + k)))


def switch_part(kind, colour):
    """The blocks an ON/OFF switch turns solid (BlockRed) or leaves as an outline (BlockDottedLine), in the switch's own colour."""
    mat = {"solid": "BlockRedMat", "line": "BlockDottedLineMat"}[kind]
    return flat("BlockDottedLine", mat, "BlockRed" if kind == "solid" else None, colour=colour)


def push_ice():
    """The ice block: no colour map, const_color0 with its relief, a light rim and the bubbles in it."""
    _, t, par = tex_of("ObjectBlockPushIce")
    n = normal(t["FrontMat_Nrm"])
    dif, sp = light(n, amb=0.75, gain=1.25, spec=0.35)
    rgb = np.array(par["FrontMat"]["const_color0"][:3]) * dif + sp
    rgb = rgb + lin(np.asarray(t["FrontMat_Emi"].convert("RGB")) / 255.0) * 0.25
    y, x = np.mgrid[0:rgb.shape[0], 0:rgb.shape[1]] / (rgb.shape[0] - 1.0)
    edge = np.minimum(np.minimum(x, 1 - x), np.minimum(y, 1 - y))
    return chamfer(picture(rgb + (np.clip(1 - edge / 0.09, 0, 1) ** 1.5)[..., None] * np.array((0.25, 0.42, 0.5))))


def model_card(model, part, size=CELL):
    import actors
    actors.RAW = RAW
    a = actors.Actor(model, yaw=0)
    a.shapes = [m for m in a.shapes if m["model"] == part]
    p = np.concatenate([q[0] for q in a.parts({})[0]])
    lo, hi = p.min(0), p.max(0)
    s = max(hi[0] - lo[0], hi[1] - lo[1])
    cx, cy = (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2
    return a.shot(None, 0, (cx - s / 2, cy - s / 2, cx + s / 2, cy + s / 2), size * 4 / s).convert("RGBA").resize((size, size), Image.LANCZOS)


def turned(im, h):                       # the turn block seen part of the way round
    out = Image.new("RGBA", im.size)
    out.paste(im.resize((im.width, h), Image.LANCZOS), (0, (im.height - h) // 2))
    return out


FLUID = {"water": ("SystemWaterDefault", "SystemWaterDefaultMat", "SystemWaterDefaultMat01_Alb", "SystemWaterDefaultMat02_Alb", 1.0, 0.45),
         "poison": ("SystemFluidPoisonousSwamp", "SystemFluidPoisonousSwampMat", "SystemFluidPoisonousSwampMat_01_Alb", "SystemFluidPoisonousSwampMat_02_Alb", 0.6, 0.94),
         "lava": ("SystemFluidLava", "SystemFluidLavaMat", "SystemDefaultLavaMat_01_Alb", "SystemDefaultLavaMat_02_Alb", 0.27, 1.0)}


def fluid(kind):
    """Four tiles of surface over four of the body. The two maps and the three colours are the game's; how they mix, the exposure
    and the waves' height are ours (its shader is not in the file)."""
    model, mat, t1, t2, expo, alpha = FLUID[kind]
    _, t, par = tex_of(model)
    W, H = 4 * CELL, 2 * CELL
    g = lambda im, w, h: np.asarray(im.convert("L").resize((w, h), Image.BICUBIC)).astype(np.float32) / 255
    top = np.tile(g(t[t1], W // 2, CELL), (1, 2))
    blob = g(t[t2], W, H)
    f = np.linspace(0, 1, H)[:, None]
    blob = np.where(f > 0.5, blob * (2 - 2 * f) + np.roll(blob, H // 2, 0) * (2 * f - 1), blob)
    x = np.arange(W)
    line = 4.0 * CELL / 16 + 1.6 * CELL / 16 * np.cos(x / (W / 2) * 2 * np.pi)              # low where the first map dips
    y = np.arange(H)[:, None]
    dep = np.clip((y - line[None]) / CELL, 0, 4)                                          # tiles below the surface
    iy = np.clip(dep * CELL, 0, CELL - 1).astype(int)
    v1 = np.where(dep < 1, top[iy, np.broadcast_to(x, iy.shape)], 0)
    fade = np.clip((CELL - 1 - y) / (0.45 * CELL), 0, 1)                                  # the row's foot meets the body's even colour
    v = np.clip(np.maximum(v1, 0.0) * fade + (0.27 + 0.6 * (blob - 0.5) * fade) * np.clip(dep * 1.6, 0, 1), 0, 1)
    cols = [np.array(par[mat][f"const_color{i}"][:3], np.float32) for i in range(3)]
    if kind == "water":
        rgb = three(v[..., None], cols) + np.clip(1 - np.abs(dep - 0.05) / 0.07, 0, 1)[..., None] * np.array(par[mat]["const_color3"][:3]) * 0.6
    else:
        rgb = three(v[..., None], cols)
    rgb = 1 - np.exp(-rgb * expo * 1.4)
    a = np.clip((y - line[None]) + 0.5, 0, 1) * (alpha + (1 - alpha) * np.clip(1 - dep / 0.22, 0, 1))
    img = Image.fromarray((np.dstack([srgb(rgb), a]) * 255).round().astype(np.uint8), "RGBA")
    surf = img.crop((0, 0, W, CELL))
    mean = (np.append(srgb(1 - np.exp(-three(np.full((1, 1, 1), 0.27, np.float32), cols)[0, 0] * expo * 1.4)), alpha) * 255).round()
    return surf, Image.new("RGBA", (CELL, CELL), tuple(int(c) for c in mean))


def liquid_sheet(out):
    """Liquid.png in the game's layout: rows of 16, water from 0, poison from 32, lava from 64; 1-4 the surface, 16 the still body,
    17-20 the moving one. Each column of a pool shows the next frame, so the four frames are four neighbouring tiles of one wave."""
    S = Image.new("RGBA", (1024, 1024))
    for base, kind in ((0, "water"), (32, "poison"), (64, "lava")):
        surf, still = fluid(kind)
        at = lambda i: (i % 16 * CELL, i // 16 * CELL)
        S.paste(surf.crop((0, 0, CELL, CELL)), at(base))
        S.paste(still, at(base + 16))
        for j in range(4):
            box = (j * CELL, 0, (j + 1) * CELL, CELL)
            S.paste(surf.crop(box), at(base + 1 + j))
            S.paste(still, at(base + 17 + j))
    S.save(out / "Liquid@2x.png")
    S.resize((256, 256), Image.BOX).save(out / "Liquid.png")


OWN = {}


def own_cells():
    if OWN:
        return OWN
    c = lambda name, k: np.asarray(BLOCKS[name]().convert("RGB")).astype(np.float32)[4:16, 20:44].mean((0, 1)) / 255
    red, blue = lin(c("on", 0)), lin(c("off", 0))
    turn = model_card("ObjectBlockTurnAround", "BlockTurnAroundOnly")
    OWN.update({7: model_card("ObjectCoin", "Coin"), 19: flat("BlockDottedLine", "BlockDottedLineMat"), 20: bikkuri(), 120: push_ice(),
                48: bridge(1), 49: bridge(0), 50: bridge(16), 178: switch_part("solid", red), 179: switch_part("line", red),
                182: switch_part("solid", blue), 183: switch_part("line", blue),
                152: turn, 153: turned(turn, 36), 154: turned(turn, 10), 155: turned(turn, 40)})
    hard = BLOCKS["hard"]()
    OWN.update({i: hard for i in (8, 9, 10, 24, 25, 26, 40, 41, 42, 80, 138, 139)})
    for kind, top, first in (("poison", 82, 131), ("lava", 83, 147), ("water", 85, 115)):
        surf, still = fluid(kind)
        OWN[top], OWN[top + 16] = surf.crop((0, 0, CELL, CELL)), still
        for j in range(4):
            OWN[first + j] = surf.crop((j * CELL, 0, (j + 1) * CELL, CELL))
    return OWN


def wonder_only(sheet):
    cell = lambda i: (i % 16 * CELL, i // 16 * CELL, i % 16 * CELL + CELL, i // 16 * CELL + CELL)
    own = dict(own_cells())
    for row in range(4):                     # the third semi-solid look: the first one again
        for j in range(3):
            own[61 + row * 16 + j] = sheet.crop(cell(55 + row * 16 + j))
    own[113], own[114] = sheet.crop(cell(72)), sheet.crop(cell(88))
    line = Image.new("RGBA", (CELL, CELL))
    line.paste((255, 255, 255, 255), (CELL // 2 - 4, 0, CELL // 2 + 4, CELL))
    own[145] = line
    keep = set(KIND) | PIPES | {2, 160, 161, 162, 163, 121, 119, 135, 151, 22, 23, 38, 39, 54, 70} | {r + j for r in (35, 51, 67) for j in range(3)} \
        | {f + r * 16 + j for f in (55, 58) for r in range(4) for j in range(3)}
    for i in range(184):
        if i in own or i not in keep:
            sheet.paste(own.get(i, Image.new("RGBA", (CELL, CELL))), cell(i)[:2])


if __name__ == "__main__":
    from make_wonder_ground import UNITS
    if sys.argv[1] == "--patch":             # the sheets that already have Wonder's ground: only the borrowed cells change
        src, out = Path(sys.argv[2]), Path(sys.argv[3])
        liquid_sheet(out)
        for theme in sys.argv[4:]:
            im = Image.open(src / f"Tile{theme}@2x.png").convert("RGBA")
            k = 1024 // im.width
            im = im.resize((1024, im.height * k), Image.LANCZOS) if k > 1 else im
            wonder_only(im)
            save(im, theme, out)
        sys.exit()
    for theme in sys.argv[3:] or UNITS:
        apply(theme, Path(sys.argv[1]), Path(sys.argv[2]))
