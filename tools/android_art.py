"""TV banner (320x180) + launcher icons for the Android build, made from the play copy's TitleLogo.png.

Usage: python -I tools/android_art.py --logo "<play folder>/TitleLogo.png" --out build/android/res
The pictures come from game art, so they are written to build/ (git-ignored), never committed.
"""
import argparse
import os
import shutil

from PIL import Image, ImageDraw

BG_TOP = (24, 40, 104)
BG_BOTTOM = (8, 12, 40)


def gradient(w, h):
    img = Image.new('RGBA', (w, h))
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / max(1, h - 1)
        c = tuple(int(BG_TOP[i] + (BG_BOTTOM[i] - BG_TOP[i]) * t) for i in range(3))
        d.line([(0, y), (w, y)], fill=c + (255,))
    return img


def fit(logo, w, h):
    s = min(w / logo.width, h / logo.height)
    return logo.resize((max(1, int(logo.width * s)), max(1, int(logo.height * s))), Image.LANCZOS)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--logo', required=True)
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    # Discord-logo art from tools/make_icons.py (recovery/data/branding/android, git-ignored) wins when present.
    brand = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'recovery', 'data', 'branding', 'android')
    if os.path.exists(os.path.join(brand, 'banner.png')):
        shutil.copy(os.path.join(brand, 'banner.png'), os.path.join(a.out, 'drawable-xhdpi', 'banner.png')) if os.makedirs(os.path.join(a.out, 'drawable-xhdpi'), exist_ok=True) is None else None
        for d in os.listdir(brand):
            if d.startswith('mipmap-') or d == 'values':
                shutil.copytree(os.path.join(brand, d), os.path.join(a.out, d), dirs_exist_ok=True)
        print('android art (Discord logo) ->', a.out)
        return
    logo = Image.open(a.logo).convert('RGBA')
    bbox = logo.getbbox()
    if bbox:
        logo = logo.crop(bbox)

    os.makedirs(os.path.join(a.out, 'drawable-xhdpi'), exist_ok=True)
    banner = gradient(320, 180)
    l = fit(logo, 296, 156)
    banner.alpha_composite(l, ((320 - l.width) // 2, (180 - l.height) // 2))
    banner.convert('RGB').save(os.path.join(a.out, 'drawable-xhdpi', 'banner.png'))

    for name, size in (('mdpi', 48), ('hdpi', 72), ('xhdpi', 96), ('xxhdpi', 144), ('xxxhdpi', 192)):
        d = os.path.join(a.out, 'mipmap-' + name)
        os.makedirs(d, exist_ok=True)
        icon = gradient(size, size)
        l = fit(logo, size * 0.92, size * 0.92)
        icon.alpha_composite(l, ((size - l.width) // 2, (size - l.height) // 2))
        icon.save(os.path.join(d, 'ic_launcher.png'))
    print('android art ->', a.out)


if __name__ == '__main__':
    main()
