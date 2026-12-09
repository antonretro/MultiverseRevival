"""Platform icons from the Discord server logo (neoarc OK'd it). LOCAL ONLY: the logo is the original game's art.

Usage: python -I tools/make_icons.py [icon.png]   (default: data/ours/icon/icon.png, else E:/mvr_tmp/discord_icon/icon.png)
Writes to recovery/data/branding/ (git-ignored): multiverse-revival.ico, android/, 3ds/, wii/, wiiu/, window_icon.png.
The build scripts copy from there when present and keep their old art when it is missing, so other people's builds still work.
"""
import os
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "recovery", "data", "branding")
CANDIDATES = [os.path.join(ROOT, "data", "ours", "icon", "icon.png"), "E:/mvr_tmp/discord_icon/icon.png"]
LOGO_BOX = (100, 325, 925, 705)  # the MARIO / MULTIVERSE lettering inside the 1024 square


def load(path):
    return Image.open(path).convert("RGBA")


def navy(im):
    return im.getpixel((2, 2))[:3]


def clean_bg(im, bg):
    """Drop the faint item icons: very dark pixels become the flat navy (outlines of the lettering are brighter)."""
    px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if max(r, g, b) < 46:
                px[x, y] = bg + (255,)
    return im


def square_tight(src, bg):
    cx, cy = (LOGO_BOX[0] + LOGO_BOX[2]) // 2, (LOGO_BOX[1] + LOGO_BOX[3]) // 2
    half = (LOGO_BOX[2] - LOGO_BOX[0]) // 2 + 14
    return clean_bg(src.crop((cx - half, cy - half, cx + half, cy + half)), bg)


def size_img(src, tight, n):
    base = tight if n <= 144 else src
    return base.resize((n, n), Image.LANCZOS)


def rounded(im, frac=0.20, circle=False):
    """Anti-aliased rounded corners (radius = frac of the size), transparent outside; 4x supersampled mask."""
    n = im.width
    k = 4
    m = Image.new("L", (n * k, n * k), 0)
    from PIL import ImageDraw
    r = n * k // 2 if circle else int(n * k * frac)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, n * k - 1, n * k - 1], radius=r, fill=255)
    out = im.convert("RGBA")
    out.putalpha(m.resize((n, n), Image.LANCZOS))
    return out


def mac_master(src, tight_img):
    """Apple macOS template: 1024 canvas, 824 squircle body (continuous corners, superellipse n=5, ~185 px corner feel),
    ~100 px transparent margin, soft shadow (10 px blur, 12 px down, black 30%)."""
    from PIL import ImageDraw, ImageFilter
    C, B, k = 1024, 824, 2
    # superellipse mask at 2x supersampling
    m = Image.new("L", (B * k, B * k), 0)
    px = m.load()
    h = B * k / 2.0
    for y in range(B * k):
        ny = abs((y + 0.5 - h) / h) ** 5
        for x in range(B * k):
            if abs((x + 0.5 - h) / h) ** 5 + ny <= 1.0:
                px[x, y] = 255
    m = m.resize((B, B), Image.LANCZOS)
    body = tight_img.resize((B, B), Image.LANCZOS).convert("RGBA")
    body.putalpha(m)
    canvas = Image.new("RGBA", (C, C), (0, 0, 0, 0))
    off = (C - B) // 2
    sh = Image.new("RGBA", (C, C), (0, 0, 0, 0))
    black = Image.new("RGBA", (B, B), (0, 0, 0, 255))
    black.putalpha(m.point(lambda v: int(v * 0.30)))
    sh.alpha_composite(black, (off, off + 12))
    canvas.alpha_composite(sh.filter(ImageFilter.GaussianBlur(5)))  # sigma 5 ~ 10 px blur
    canvas.alpha_composite(body, (off, off))
    return canvas


def pack_icns(path, master, small=None):
    import io
    import struct
    types = [(b"icp4", 16), (b"icp5", 32), (b"icp6", 64), (b"ic07", 128), (b"ic08", 256), (b"ic09", 512), (b"ic10", 1024),
             (b"ic11", 32), (b"ic12", 64), (b"ic13", 256), (b"ic14", 512)]
    body = b""
    for t, n in types:
        buf = io.BytesIO()
        (small if small is not None and n <= 64 else master).resize((n, n), Image.LANCZOS).save(buf, "PNG")
        d = buf.getvalue()
        body += t + struct.pack(">I", len(d) + 8) + d
    open(path, "wb").write(b"icns" + struct.pack(">I", len(body) + 8) + body)


def wide(src, tight_logo, w, h, bg, fill=0.94):
    """Logo (cropped to its lettering) centred on flat navy, not stretched."""
    lg = tight_logo
    s = min(w * fill / lg.width, h * fill / lg.height)
    lg = lg.resize((max(1, int(lg.width * s)), max(1, int(lg.height * s))), Image.LANCZOS)
    im = Image.new("RGBA", (w, h), bg + (255,))
    im.alpha_composite(lg, ((w - lg.width) // 2, (h - lg.height) // 2))
    return im


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else next((p for p in CANDIDATES if os.path.exists(p)), None)
    if not path:
        sys.exit("icon.png not found")
    src = load(path)
    bg = navy(src)
    tight = square_tight(src, bg)
    logo_only = clean_bg(src.crop(LOGO_BOX), bg)
    os.makedirs(OUT, exist_ok=True)
    out = {}

    def save(rel, im):
        p = os.path.join(OUT, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        im.save(p)
        out[rel] = im.size

    # Windows .ico, each size from its own render
    sizes = [16, 24, 32, 48, 64, 128, 256]
    imgs = [rounded(size_img(src, tight, n)) for n in sizes]
    sq = {n: size_img(src, tight, n) for n in sizes}
    imgs[-1].save(os.path.join(OUT, "multiverse-revival.ico"), sizes=[(n, n) for n in sizes], append_images=imgs[:-1])
    out["multiverse-revival.ico"] = sizes
    save("window_icon.png", imgs[-1])
    save("square/window_icon.png", sq[256])
    for n, im in sq.items():
        save("square/ico_%d.png" % n, im)
    master = mac_master(src, src)
    master_small = mac_master(src, tight)  # tighter crop for the tiny sizes
    master.save(os.path.join(OUT, "macos_master_1024.png"))
    for n in (16, 32, 128, 256, 512):
        save("macos/iconset/icon_%dx%d.png" % (n, n), (master_small if n <= 64 else master).resize((n, n), Image.LANCZOS))
        save("macos/iconset/icon_%dx%d@2x.png" % (n, n), (master_small if n * 2 <= 64 else master).resize((n * 2, n * 2), Image.LANCZOS))
    pack_icns(os.path.join(OUT, "multiverse-revival.icns"), master, master_small)
    out["multiverse-revival.icns"] = "16..1024 (+@2x)"
    # Android
    for name, n in (("mdpi", 48), ("hdpi", 72), ("xhdpi", 96), ("xxhdpi", 144), ("xxxhdpi", 192)):
        save("android/mipmap-%s/ic_launcher.png" % name, rounded(size_img(src, tight, n)))
        save("android/mipmap-%s/ic_launcher_round.png" % name, rounded(size_img(src, tight, n), circle=True))
        save("square/android_%s.png" % name, size_img(src, tight, n))
        # adaptive foreground: 108dp full-bleed square, art inside the 66dp safe zone (the launcher masks it itself)
        fg_n = n * 108 // 48
        fg = Image.new("RGBA", (fg_n, fg_n), bg + (255,))
        inner = int(fg_n * 66 / 108)
        fg.alpha_composite(size_img(src, tight, inner), ((fg_n - inner) // 2, (fg_n - inner) // 2))
        save("android/mipmap-%s/ic_launcher_foreground.png" % name, fg)
    xml = os.path.join(OUT, "android", "mipmap-anydpi-v26")
    os.makedirs(xml, exist_ok=True)
    nl = chr(10)
    open(os.path.join(xml, "ic_launcher.xml"), "w").write(nl.join([
        '<?xml version="1.0" encoding="utf-8"?>',
        '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">',
        '    <background android:drawable="@color/ic_launcher_background"/>',
        '    <foreground android:drawable="@mipmap/ic_launcher_foreground"/>',
        '</adaptive-icon>', '']))
    os.makedirs(os.path.join(OUT, "android", "values"), exist_ok=True)
    open(os.path.join(OUT, "android", "values", "ic_launcher_background.xml"), "w").write(nl.join([
        '<?xml version="1.0" encoding="utf-8"?>', '<resources>',
        '    <color name="ic_launcher_background">#%02X%02X%02X</color>' % bg, '</resources>', '']))
    save("android/banner.png", wide(src, logo_only, 320, 180, bg).convert("RGB"))
    # 3DS
    save("3ds/icon.png", size_img(src, tight, 48).convert("RGB"))
    save("3ds/icon_small.png", size_img(src, tight, 24).convert("RGB"))
    save("3ds/banner.png", wide(src, logo_only, 256, 128, bg).convert("RGB"))
    # Wii (Homebrew Channel 128x48)
    save("wii/icon.png", wide(src, logo_only, 128, 48, bg, 0.96))
    # Wii U
    save("wiiu/icon.png", size_img(src, tight, 128))
    save("wiiu/tv.png", wide(src, logo_only, 1280, 720, bg, 0.7).convert("RGB"))
    save("wiiu/drc.png", wide(src, logo_only, 854, 480, bg, 0.7).convert("RGB"))
    for k, v in out.items():
        print(k, v)


if __name__ == "__main__":
    main()
