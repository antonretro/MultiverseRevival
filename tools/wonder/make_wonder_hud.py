"""Wonder HUD sheet (Hud.png / Hud@2x.png / Hud.sprite), all from YOUR OWN dump: the game's UI icons (UI/Tex/Icon), its HUD layouts'
pictures (Layout/*.blarc) and its UI font (VDL-GigaJr-Ultra). Frames 0-33 keep the standard numbers and rects (the Multiverse HUD
arrangement); 34-36 hearts, 25 / 40-43 faces, 44-73 the pieces of the real game's own arrangement (game/ui/StyleHud drawWonder)."""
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
K = 4                                                     # the HD sheet's scale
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


def ui_icon(name: str) -> Image.Image:
    """One of the game's own UI icons (UI/Tex/Icon), whole canvas."""
    import zstandard
    d = zstandard.ZstdDecompressor().decompress((RAW / "UI" / "Tex" / "Icon" / f"{name}.bntx.zs").read_bytes(), max_output_size=1 << 26)
    return next(iter(bntx.textures(d)))[1].convert("RGBA")


def layout_tex(archive: str, name: str) -> Image.Image:
    for k, v in sarc.read(RAW / "Layout" / f"{archive}.Nin_NX_NVN.blarc.zs").items():
        if k.endswith(".bntx"):
            for t in bntx.textures(v):
                if t[0].split("^")[0] == name:
                    return t[1].convert("RGBA")
    raise KeyError(name)


def mask(im: Image.Image, colour, alpha=1.0) -> Image.Image:
    """A one-channel layout picture in its pane's colour."""
    a = np.asarray(im.getchannel("R")).astype(float) * alpha
    out = np.zeros((im.height, im.width, 4), np.uint8)
    out[..., :3], out[..., 3] = colour, a
    return Image.fromarray(out, "RGBA")


CREAM = (255, 250, 227)                                   # the HUD's white
RIM = (14, 20, 14, 255)                                   # the dark rim round every icon
U = 240 / 1080                                            # one 1080p pixel in HUD units


def glyph(ch: str, line: float, w: int, h: int, left: int) -> Image.Image:
    """A character as the HUD writes it: `line` = its size in 1080p pixels (43 at text scale 1), rim included."""
    f = font(round(line * U * K * 4))
    big = Image.new("RGBA", (w * K * 4, h * K * 4))
    adv = f.getlength("0")
    b = f.getbbox("0")
    y = big.height / 2 - (b[1] + b[3]) / 2
    ImageDraw.Draw(big).text((left * K * 4 + (adv - f.getlength(ch)) / 2, y), ch, font=f, fill=CREAM + (255,),
                             stroke_width=round(6 * U * K * 4), stroke_fill=RIM)
    return big.resize((w * K, h * K), Image.LANCZOS)


def build(out=None) -> None:
    out = Path(out or OUT)
    src = nsmbu_dir()                                     # the frame numbers and rects only: every picture is Wonder's
    meta = json.loads((src / "Hud.sprite").read_text())
    frames = meta["Frames"][:33]
    rects = [tuple(map(int, f["Rect"].split())) for f in frames]
    art = {}
    for i, ch in enumerate("0123456789"):
        art[i] = text(ch, 80)
    art[10] = art[21] = text("-", 80)
    art[26], art[28] = text("x", 60), text("/", 80)
    coin = layout_tex("LCoin", "IconCoin")
    tip, blank = layout_tex("LWonderTip", "IconWonderTip"), mask(layout_tex("LWonderTip", "IconWonderTipBlank"), CREAM)
    timer = layout_tex("LTimer", "IconTimerOutline")
    timer = Image.fromarray(np.dstack([np.asarray(timer)[..., :3] / 255.0 * np.array(CREAM), np.asarray(timer)[..., 3]]).astype(np.uint8), "RGBA")
    trim = lambda im: im.crop(im.getbbox())
    art[11] = trim(timer)
    art[12] = art[13] = art[14] = trim(coin)
    art[16], art[17] = trim(tip), trim(blank)             # the counting bar: tokens taken and missing, no brackets
    art[20] = trim(ui_icon("IconItemKinoko"))
    circle = Image.alpha_composite(mask(layout_tex("LItemStock", "ItemStockBGNoKey"), (20, 26, 40), 0.55),
                                   mask(layout_tex("LItemStock", "ItemStockBGNoKeyEdge"), CREAM))
    art[27] = circle
    for i, c in ((23, CREAM), (24, (255, 60, 40))):       # the run meter's arrows
        im = Image.new("RGBA", (64, 64))
        ImageDraw.Draw(im).polygon(((14, 8), (54, 32), (14, 56)), fill=c + (255,), outline=RIM, width=6)
        art[i] = im
    for i, s in ((29, "GAME OVER"), (30, "TIME'S UP!"), (31, "COURSE CLEAR!"), (32, "HURRY UP!")):
        art[i] = text(s, 80, CREAM, CREAM, stroke=11)
    faces = {25: "IconPlayer", 40: "IconPlayerLuigi", 41: "IconPlayerKinopioBlue", 43: "IconPlayerPeach"}
    # past the standard frames: a new sheet area under the old one
    row = max(r[3] for r in rects) + 2
    width = max(r[2] for r in rects)
    pen = [0, row, 0]

    def add(i, w, h, im, ox, oy):
        while len(frames) <= i:
            frames.append({"Offset": "0.0 0.0", "Rect": f"0 {row} 1 {row + 1}"})
            rects.append((0, row, 1, row + 1))
        if pen[0] + w > width:
            pen[0], pen[1], pen[2] = 0, pen[1] + pen[2] + 2, 0
        rects[i] = (pen[0], pen[1] + 2, pen[0] + w, pen[1] + 2 + h)
        frames[i] = {"Offset": f"{ox:.1f} {oy:.1f}", "Rect": " ".join(map(str, rects[i]))}
        art[i] = im
        pen[0] += w + 2
        pen[2] = max(pen[2], h)
    heart = trim(layout_tex("GameDisplayOverlay", "IconMMPMono"))
    for i, c, a in ((34, (250, 60, 45), 1.0), (35, (60, 60, 70), 0.9), (36, (20, 24, 34), 0.5)):
        add(i, 11, 11, mask(heart, c, a), 5, 5)
    # (the look draws the faces at their centre: 80 px panes = 18 units)
    for i, n in faces.items():
        add(i, 18, 18, ui_icon(n), 9, 9)
    add(42, 18, 18, trim(text("?", 80)), 9, 9)
    add(44, 18, 18, coin, 9, 9)
    add(45, 18, 18, layout_tex("LCoinRandom", "IconCoinRandom"), 9, 9)
    add(46, 25, 25, circle, 12, 12)
    add(47, 18, 18, timer, 9, 9)
    add(48, 18, 18, tip, 9, 9)
    add(49, 18, 18, blank, 9, 9)
    for n, ch in enumerate("0123456789/-"):
        add(50 + n, 10, 10, glyph(ch, 43 * 0.8, 10, 10, 2), 2, 5)
    for n, ch in enumerate("0123456789-"):
        add(62 + n, 12, 12, glyph(ch, 43, 12, 12, 2), 2, 6)
    try:
        from make_wonder_gizmos import actor, shot
        key = shot(actor("ObjectKeyColor", "KeyRed"), 18, 18, sit="mid")
    except Exception as e:
        print("  HUD key:", e)
        key = Image.new("RGBA", (18, 18))
    add(73, 18, 18, key, 9, 9)
    height = max(r[3] for r in rects) + 2
    sheet = Image.new("RGBA", (width * K, height * K))
    small = Image.new("RGBA", (width, height))
    for i, im in art.items():
        x0, y0, x1, y1 = rects[i]
        w, h = (x1 - x0) * K, (y1 - y0) * K
        im = im if im.size == (w, h) else im.resize((w, h), Image.LANCZOS) if im.width * h == im.height * w else fit_up(im, w, h)
        sheet.paste(im, (x0 * K, y0 * K))
        small.paste(im.resize((x1 - x0, y1 - y0), Image.BOX), (x0, y0))
    meta["Frames"] = frames
    out.mkdir(parents=True, exist_ok=True)
    sheet.save(out / "Hud@2x.png", optimize=True)
    small.save(out / "Hud.png", optimize=True)
    (out / "Hud.sprite").write_text(json.dumps(meta, indent="\t"), encoding="utf-8")
    print(f"  HUD: {len(art)} Wonder pictures, {len(rects)} frames, {small.size}")


def fit_up(im: Image.Image, w: int, h: int) -> Image.Image:
    s = min(w / im.width, h / im.height)
    im = im.resize((max(1, round(im.width * s)), max(1, round(im.height * s))), Image.LANCZOS)
    cell = Image.new("RGBA", (w, h))
    cell.alpha_composite(im, ((w - im.width) // 2, (h - im.height) // 2))
    return cell


if __name__ == "__main__":
    build(sys.argv[1] if len(sys.argv) > 1 else None)
