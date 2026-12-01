"""Wonder HUD sheet (Hud.png / Hud@2x.png / Hud.sprite): the NSMBU sheet's frame layout (the engine reads frames by
number), with Wonder's own art pasted into the slots it has:
  0-9 digits, 10/21 dash, 26 'x'  - Wonder's UI font VDL-GigaJr-Ultra (Font.bfarc), white with a dark outline
  11 clock                         - Layout/LTimer IconTimerOutline
  12-14 coin                       - Layout/LCoin IconCoin (14: a little shine)
  20 reserve mushroom             - our Wonder Super Mushroom (item sheet frame 2)
  25 lives face                    - Mario's Wonder model, front, head and shoulders
  29-32 GAME OVER / TIME'S UP / COURSE CLEAR! / Hurry up!  - the same font, gradient fills in the NSMBU banner colours
Slots Wonder has no art for (pink-coin brackets, reserve box, arrows, slash) keep the NSMBU pictures."""
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import fonts  # noqa: E402
import sarc  # noqa: E402
import bntx  # noqa: E402

RAW = HERE / "cache" / "raw"
OUT = HERE / "cache" / "Wonder" / "Sprite"
FONT_DIR = HERE / "cache" / "fonts"
K = 2                                                     # the HD sheet's scale
OUTLINE = (24, 28, 52, 255)


def nsmbu_dir() -> Path:
    import os
    base = Path(os.environ["USERPROFILE"]) / "Downloads" / "Multiverse Revival" / "Data"
    for v in ("v7.8", "Classic 2019"):
        p = base / v / "Resources" / "GameThemes" / "NSMBU" / "Sprite"
        if (p / "Hud.sprite").exists():
            return p
    raise FileNotFoundError("NSMBU Hud.sprite")


def font(px: int) -> ImageFont.FreeTypeFont:
    if not (FONT_DIR / "VDL-GigaJr-Ultra.otf").exists():
        fonts.extract(RAW / "Font" / "Font.Nin_NX_NVN.bfarc.zs", FONT_DIR)
    return ImageFont.truetype(str(FONT_DIR / "VDL-GigaJr-Ultra.otf"), px)


def layout_icon(archive: str, name: str) -> Image.Image:
    for k, v in sarc.read(RAW / "Layout" / f"{archive}.Nin_NX_NVN.blarc.zs").items():
        if k.endswith(".bntx"):
            for t in bntx.textures(v):
                if t[0].split("^")[0] == name:
                    im = t[1].convert("RGBA")
                    return im.crop(im.getbbox())
    raise KeyError(name)


def text(s: str, h: int, top=(255, 255, 255), bottom=None, stroke=None) -> Image.Image:
    """Text at about h px tall (cap height), gradient top->bottom, dark outline."""
    f = font(int(h * 1.45))
    sw = stroke if stroke is not None else max(1, h // 7)
    l, t, r, b = f.getbbox(s, stroke_width=sw)
    im = Image.new("RGBA", (r - l + 2, b - t + 2))
    d = ImageDraw.Draw(im)
    d.text((1 - l, 1 - t), s, font=f, fill=(255, 255, 255, 255), stroke_width=sw, stroke_fill=OUTLINE)
    fill = Image.new("RGBA", (r - l + 2, b - t + 2))
    d2 = ImageDraw.Draw(fill)
    d2.text((1 - l, 1 - t), s, font=f, fill=(255, 255, 255, 255))
    mask = np.asarray(fill)[..., 3:] / 255.0
    g = np.linspace(0, 1, im.height)[:, None, None]
    col = np.array(top, float) * (1 - g) + np.array(bottom or top, float) * g
    a = np.asarray(im).astype(float)
    a[..., :3] = a[..., :3] * (1 - mask) + col * mask
    return Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA").crop(im.getbbox())


def mario_face(px: int, model: str = "PlayerMarioSuper") -> Image.Image:
    """Head and shoulders of a player model, front (a little turn), for the lives counter."""
    import actors
    actors.RAW = RAW
    a = actors.Actor(model, yaw=-15, pitch=1)
    anim = "Wait"
    try:
        h, y0 = a.height(anim)
    except Exception:                                      # Luigi's file has only his extras: bind pose
        anim = None
        h, y0 = a.height(None)
    top = y0 + h
    side = (0.72 if "Kinopio" in model else 0.42) * h      # Toad's head is most of his height
    ppu = px * 2 / side
    im = a.shot(anim, 0, (-side / 2, top - side * 0.98, side / 2, top + side * 0.02), ppu)
    im = im.convert("RGBA").resize((px, px), Image.LANCZOS)
    return im.crop(im.getbbox())


def fit(art: Image.Image, w: int, h: int, pad=0) -> Image.Image:
    art = art.copy()
    art.thumbnail((w - 2 * pad, h - 2 * pad), Image.LANCZOS)
    cell = Image.new("RGBA", (w, h))
    cell.alpha_composite(art, ((w - art.width) // 2, (h - art.height) // 2))
    return cell


def build() -> None:
    src = nsmbu_dir()
    meta = json.loads((src / "Hud.sprite").read_text())
    rects = [tuple(map(int, f["Rect"].split())) for f in meta["Frames"]]
    sheet = Image.open(src / "Hud@2x.png").convert("RGBA")
    art = {}
    for i, ch in enumerate("0123456789"):
        art[i] = text(ch, 40)
    art[10] = art[21] = text("-", 40)
    art[26] = text("x", 30)
    art[11] = layout_icon("LTimer", "IconTimerOutline")
    coin = layout_icon("LCoin", "IconCoin")
    art[12] = art[13] = coin
    shine = np.asarray(coin).astype(float)
    shine[..., :3] = shine[..., :3] * 0.85 + 255 * 0.15
    art[14] = Image.fromarray(shine.clip(0, 255).astype(np.uint8), "RGBA")
    art[25] = mario_face(160)
    item_meta = OUT / "Item.sprite"                       # 20 reserve mushroom: our Wonder Super Mushroom (item frame 2)
    if item_meta.exists():
        x0, y0, x1, y1 = map(int, json.loads(item_meta.read_text())["Frames"][2]["Rect"].split())
        it = Image.open(OUT / "ItemOverworld@2x.png").convert("RGBA")
        kk = it.width // Image.open(OUT / "ItemOverworld.png").width
        m = it.crop((x0 * kk, y0 * kk, x1 * kk, y1 * kk))
        art[20] = m.crop(m.getbbox())
    banners = {29: ("GAME OVER!", (120, 230, 255), (40, 150, 210)),
               30: ("TIME'S UP!", (255, 170, 220), (235, 70, 150)),
               31: ("COURSE CLEAR!", (255, 236, 90), (255, 140, 20)),
               32: ("Hurry up!", (190, 255, 140), (70, 200, 60))}
    for i, (s, t, b) in banners.items():
        art[i] = text(s, 80, t, b, stroke=10)
    # Frames 33-43 (past the NSMBU sheet): the lives faces of the other characters (StyleHud kHeadFrame: Luigi 40,
    # Toad 41, Unknown 42, Peach 43), on a new row under the sheet; 33-39 are empty.
    fx0, fy0, fx1, fy1 = rects[25]
    fw, fh = fx1 - fx0, fy1 - fy0
    row = sheet.height // K
    grown = Image.new("RGBA", (sheet.width, (row + fh + 2) * K))
    grown.alpha_composite(sheet)
    sheet = grown
    rects = rects[:33]
    for i in range(33, 40):
        rects.append((0, row, 1, row + 1))
    faces = {40: "PlayerLuigiSuper", 41: "PlayerKinopioSuper", 43: "PlayerPeachSuper"}
    x = 0
    for i in (40, 41, 42, 43):
        rects.append(None)
    for i in (40, 41, 42, 43):
        rects[i] = (x, row + 1, x + fw, row + 1 + fh)
        x += fw + 2
        if i in faces and (RAW / "Model" / f"{faces[i]}.bfres.zs").exists():
            try:
                art[i] = mario_face(160, faces[i])
            except Exception as e:                         # no face: the slot stays empty (the shared HUD draws a name)
                print(f"  HUD face {faces[i]}: {e}")
        elif i == 42:
            art[i] = text("?", 40, (255, 255, 255))
    meta["Frames"] = meta["Frames"][:33] + [dict(meta["Frames"][25], Rect=" ".join(map(str, r))) for r in rects[33:]]
    for i, im in art.items():
        x0, y0, x1, y1 = rects[i]
        w, h = (x1 - x0) * K, (y1 - y0) * K
        sheet.paste(Image.new("RGBA", (w, h)), (x0 * K, y0 * K))
        sheet.alpha_composite(fit(im, w, h), (x0 * K, y0 * K))
    OUT.mkdir(parents=True, exist_ok=True)
    sheet.save(OUT / "Hud@2x.png", optimize=True)
    small = Image.new("RGBA", (sheet.width // K, sheet.height // K))
    base1 = Image.open(src / "Hud.png").convert("RGBA")
    small.alpha_composite(base1)
    for i in art:
        x0, y0, x1, y1 = rects[i]
        cell = sheet.crop((x0 * K, y0 * K, x1 * K, y1 * K)).resize((x1 - x0, y1 - y0), Image.LANCZOS)
        small.paste(cell, (x0, y0))
    small.save(OUT / "Hud.png", optimize=True)
    (OUT / "Hud.sprite").write_text(json.dumps(meta, indent="	"), encoding="utf-8")
    print(f"  HUD: {len(art)} Wonder frames of {len(rects)}")


if __name__ == "__main__":
    build()
